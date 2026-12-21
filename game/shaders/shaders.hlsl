// All shaders. Surface maths follows three.js r128 (MeshStandardMaterial, PCFSoft shadows, ACES, sRGB output, exp2 fog applied last)
// so the picture matches the web original; the "ultra" extras (wind, far shadows, AO, light shafts, bloom) sit on top.
cbuffer Frame : register(b0) {
  float4x4 viewProj, shadowM[2];
  float4 camPos;    // w time
  float4 camFwd;    // w exposure
  float4 camRight;  // w viewport height (px)
  float4 camUp;     // w css-pixel scale
  float4 sunDir;    // w fog density
  float4 sunCol;    // w shadows on
  float4 hemiSky;   // w wind amount
  float4 hemiGnd;   // w shadow texel 0
  float4 fogCol;    // w far cascade texel (0 = off)
  float4 proj;      // p00, p11, near, underwater
  float4 skySun;    // w moon visibility
  float4 moonDir;   // w sky time
  float4 skyParams; // rayleigh, turbidity, cover, skyGain
  float4 skySunCol, skyAmb;
  float4 wSunCol, wSkyCol, wHorCol;  // wSunCol.w light
  float4 wind;      // velocity, w local snow
  float4 air;       // wetness, cos(time of year), rain, quality
  float4 cloud;     // drift x z, base height, storm
  float4 moonUp;    // w moon brightness
  float4 counts;    // lamps, cave nodes
  float4 lampP[8], lampC[8], caveP[32], caveR[32];
  float4 push;      // a body the foliage gives way to, w its radius
  float4 ripple;    // origin x z and size of the ripple patch, w how rough the sea is
  float4 sigma;     // how fast the water near the camera absorbs red, green and blue per metre, w its surface height
};
cbuffer Mat : register(b1) {
  float4 color;     // w opacity
  float4 emissive;  // w roughness
  float4 prm;       // metalness, kind (1 leaf, 2 bark, 3 rock), hasMap, receiveShadow
  float4 uvs;       // uv scale, flat, doubleSided
  float4 misc;      // sRGB map, toneMapped, wind mode, anim (1 fish, 2 bird, 3 flag)
  float4 wat;       // tint, kAbs
  float4 misc2;     // ocean, vertexColors, fishLen, is ground
  float4 rel;       // relief layer + 1, tiles per metre, depth in metres
  float4 fade;      // distance where it is no longer drawn, and how far before that it starts to sink away
};
Buffer<float4> flex : register(t4); Texture2D sceneC : register(t7); Texture2D<float> sceneZ : register(t8); Texture2D<float> ripT : register(t9);
Texture3D<float2> billow : register(t5); Texture2DArray<float4> reliefT : register(t6);
Texture2D map : register(t0); Texture2D<float> shadow0 : register(t1); Texture2D<float> shadow1 : register(t2);
SamplerState sRep : register(s0); SamplerState sPoint : register(s1); SamplerState sLin : register(s2);
static const float PI = 3.141592653589793;

// ---------------------------------------------------------------- noise
float h21(float2 p) {   // an integer hash, so that it is as good ten kilometres out as it is at the origin
  uint2 q = uint2(int2(floor(p * 8 + 0.5))) * uint2(1597334673u, 3812015801u); uint n = (q.x ^ q.y) * 1597334673u; n = (n ^ n >> 15) * 2246822519u;
    return float(n ^ n >> 13) * (1.0 / 4294967295.0);
}
float vn(float2 p) {
  float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
  return lerp(lerp(h21(i), h21(i + float2(1, 0)), f.x), lerp(h21(i + float2(0, 1)), h21(i + float2(1, 1)), f.x), f.y);
}
float fb(float2 p) { float s = 0, a = 0.5; for (int i = 0; i < 5; i++) { s += a * vn(p); p = p * 2.03 + float2(1.7, 9.2); a *= 0.5; } return s; }

// ---------------------------------------------------------------- clouds: a layer of drifting, billowing water droplets
static const float CLOUD_DEEP = 1150;
float cloudLow(float2 q) { return billow.SampleLevel(sRep, float3(q.x * 0.00011, 0.37, q.y * 0.00011), 0).r; }   // where the air is rising
float cloudDens(float3 p, bool fine) {
  float h = (p.y - cloud.z) / CLOUD_DEEP; if (h < 0 || h > 1) return 0;
  float3 q = p; q.xz -= cloud.xy; float cover = skyParams.z, tall = lerp(0.35, 0.95, saturate(cover * 1.1)), low = cloudLow(q.xz);
  float body = billow.SampleLevel(sRep, q * 0.00047, 0).r, d = low * 0.55 + body * 0.45, shape = smoothstep(0, 0.1, h) * smoothstep(1, 0.25, h / tall);
  d = saturate((d - lerp(0.66, 0.28, cover)) * 5) * shape;
  if (fine && d > 0) d = saturate(d - billow.SampleLevel(sRep, q * 0.0029 + float3(0, camPos.w * 0.0006, 0), 0).g * 0.42 * (1 - d * 0.6));
  return d;
}
float cloudShadow(float3 wp) {   // the shade of the clouds slides over the land with them
  if (air.w < 0.5 || skySun.y < 0.06) return 1; float3 p = wp + skySun.xyz * ((cloud.z + 260 - wp.y) / skySun.y);
    return 1 - 0.72 * smoothstep(0.02, 0.5, cloudDens(p, false)) * saturate(skySun.y * 6);
}

// ---------------------------------------------------------------- colour
float3 toLinear(float3 v) { return lerp(pow(max(v * 0.9478672986 + 0.0521327014, 0), 2.4), v * 0.0773993808, (float3)(v <= 0.04045)); }
float3 toSRGB(float3 v) { return lerp(pow(max(v, 0), 0.41666) * 1.055 - 0.055, v * 12.92, (float3)(v <= 0.0031308)); }
float3 aces(float3 c) {
  c *= camFwd.w / 0.6;
  c = float3(dot(c, float3(0.59719, 0.35458, 0.04823)), dot(c, float3(0.07600, 0.90834, 0.01566)), dot(c, float3(0.02840, 0.13383, 0.83777)));
  c = (c * (c + 0.0245786) - 0.000090537) / (c * (0.983729 * c + 0.4329510) + 0.238081);
  return saturate(float3(dot(c, float3(1.60475, -0.53108, -0.07367)), dot(c, float3(-0.10208, 1.10813, -0.00605)), dot(c, float3(-0.00327, -0.07276, 1.07602))));
}
float3 finish(float3 c, float3 wp, bool tone) {
  if (proj.w > 0) {   // seen through water: each colour is swallowed at its own rate, and what the water scatters takes its place
    float d = length(wp - camPos.xyz); float3 T = exp(-sigma.xyz * d); return toSRGB((tone ? aces(c) : c) * T + aces(fogCol.rgb) * (1 - T)); }
  if (tone) c = aces(c);
  // the original mixes linear fog into sRGB output; ultra mixes like with like
  c = toSRGB(c); float d = dot(wp - camPos.xyz, camFwd.xyz); float3 fg = hemiSky.w > 0 ? toSRGB(aces(fogCol.rgb)) : fogCol.rgb;
  return lerp(c, fg, 1 - exp(-sunDir.w * sunDir.w * d * d));
}

// ---------------------------------------------------------------- meshes (everything is instanced)
struct VI {
  float3 p : POSITION; float3 n : NORMAL; float2 uv : TEXCOORD0; float3 c : COLOR0; float4 ex : TEXCOORD1;
  float4 m0 : I0; float4 m1 : I1; float4 m2 : I2; float4 ic : I3; float4 aux : I4;
};
struct VO { float4 pos : SV_Position; float3 wp : TEXCOORD0; float3 n : NORMAL; float2 uv : TEXCOORD1; float3 c : COLOR0; float3 s0 : TEXCOORD2; float3 s1 : TEXCOORD3;
  float4 k : TEXCOORD4; float3 lp : TEXCOORD5; float3 ln : TEXCOORD6; };   // lp, ln: place and facing on the object itself, in metres
// whole tiles round the trunk, so that there is no seam
float barkLayer(float kind) { return kind > 1.5 ? 14 : kind > 0.5 ? 13 : rel.x - 1; }   // fissured, smooth or flaky bark: the tree's own
float2 barkUV(float2 uv, float r, float len) { return uv * float2(max(1, round(6.2832 * r * rel.y)), max(0.25, len * rel.y)); }
float3 worldPos(VI v, out float3 N) {
  float3 p = v.p, n = v.n;
  if (misc.z == 5 && rel.x > 0 && abs(v.n.y) < 0.9) {   // the furrows of a trunk are in its outline too, not only in its shading
    float r = length(float3(v.m0.x, v.m1.x, v.m2.x)), len = length(float3(v.m0.y, v.m1.y, v.m2.y)), far_ = length(float3(v.m0.w, v.m1.w, v.m2.w) - camPos.xyz);
    float h = reliefT.SampleLevel(sRep, float3(barkUV(v.uv, r, len), barkLayer(v.aux.z)), 2).b;
      p.xz *= 1 + (h - 1) * min(rel.z * 1.3 / max(r, 0.02), 0.22) * saturate(2 - far_ / 18); }
  if (misc.w == 1) { float L = misc2.z, u = clamp(0.5 - p.x / L, 0, 1.4); p.z += v.aux.y * L * 0.16 * u * u * sin(v.aux.x - u * 5.5); }
  else if (misc.w == 2 && v.ex.x > 0.001) { float a = v.aux.x; p.y = v.p.y * cos(a) + abs(v.p.z) * sin(a); p.z = sign(v.p.z) * abs(v.p.z) * cos(a); }
  else if (misc.w == 3) p.z = sin(p.x * 5 - camPos.w * 6) * 0.08 * p.x;   // flag cloth
  float3 c0 = float3(v.m0.x, v.m1.x, v.m2.x), c1 = float3(v.m0.y, v.m1.y, v.m2.y), c2 = float3(v.m0.z, v.m1.z, v.m2.z);
  n /= max(float3(dot(c0, c0), dot(c1, c1), dot(c2, c2)), 1e-12); N = normalize(c0 * n.x + c1 * n.y + c2 * n.z);
  float3 w = float3(dot(v.m0, float4(p, 1)), dot(v.m1, float4(p, 1)), dot(v.m2, float4(p, 1)));
  // 4 = leaves, 5 = wood carried by a bending branch, 7 = wood that rides on one point of a branch: both ends of the branch have moved, and this point lies between them
  if (misc.z >= 4 && misc.z != 6) {
    float4 A = flex.Load(int(v.aux.x) * 2), B = flex.Load(int(v.aux.x) * 2 + 1); if (B.w > 0.5) return float3(0, -9999, 0);   // broken off
    w += lerp(A.xyz, B.xyz, misc.z == 5 ? saturate(v.p.y + 0.5) : v.aux.y);
  }
  if (push.w > 0 && (misc.z == 1 || misc.z == 2 || misc.z == 4)) {   // pushed aside by a body moving through it
    float3 off = w - push.xyz; float d = length(off), give = misc.z == 1 ? saturate(v.p.y * 1.2) : 1; float r = push.w + (misc.z == 1 ? 0.15 : 0.3);
    if (d < r) { off.y = misc.z == 1 ? max(off.y, 0) * 0.3 : off.y * 0.6; w += normalize(off + 1e-4) * (r - d) * give * 0.85; if (misc.z == 1) w.y -= (r - d) * give * 0.5; } }
  if (fade.x < 1e8) { float d = length(w - camPos.xyz), k = saturate((fade.x - d) / fade.y); w = lerp(float3(v.m0.w, v.m1.w, v.m2.w), w, k); }
  float speed = length(wind.xz);
  if (misc.z > 0 && misc.z != 5 && misc.z != 7 && speed > 0.01) {   // 1 = rooted at local y 0, 2 and 4 = a mass of leaves, 3 = long frond, 6 = a whole distant tree
    float t = camPos.w, s = min(speed, 16); float2 dir = wind.xz / speed, gp = (w.xz - wind.xz * t) * 0.05;
    float gust = 0.45 + 0.95 * vn(gp) + 0.4 * vn(gp * 3.1), bend = misc.z == 1 ? v.p.y * v.p.y * length(c1) * 0.075 : misc.z == 3 ? v.p.y * v.p.y * 0.0085 : misc.z == 6
      ? v.p.y * v.p.y * 0.00007 : 0;
    // twigs stay on their branch
    float ph = w.x * 1.9 + w.z * 2.3 + w.y * 1.3, quick = 2.4 + s * 0.55, amp = misc.z == 6 ? 0.05 : misc.z >= 2 && misc.z != 3 ? (0.035 + 0.5 * dot(v.p,
      v.p) * 0.05) * (misc.z == 4 ? saturate(length(v.p - float3(0, -0.55, 0)) * 1.6) : 1) : bend * 0.6;
    w.xz += dir * bend * s * gust; w.y -= bend * s * gust * (misc.z == 1 ? 0.25 : 0.1);
    float shake = min(1.6, 0.18 + s * 0.11) * gust * amp; w += float3(sin(t * quick + ph), sin(t * quick * 1.31 + ph * 1.7) * 0.7, cos(t * quick * 0.87 + ph * 0.8)) * shake;
  }
  return w;
}
VO VS_Mesh(VI v) {
  VO o; o.wp = worldPos(v, o.n); o.k = misc2.w > 0.5 ? v.ex : float4(v.aux.zw, v.p.y, 0); o.pos = mul(viewProj, float4(o.wp, 1)); o.uv = v.uv * uvs.xy;
    o.c = (v.ex.w > 1.5 ? 1 : v.ic.rgb) * (misc2.y > 0 ? v.c : 1);
  float3 sz = float3(length(float3(v.m0.x, v.m1.x, v.m2.x)), length(float3(v.m0.y, v.m1.y, v.m2.y)), length(float3(v.m0.z, v.m1.z, v.m2.z))); o.lp = v.p * sz;
    o.ln = v.n / max(sz, 1e-4);
  if (rel.x > 0 && (misc.z == 5 || rel.w > 0.5)) o.uv = barkUV(v.uv, sz.x, sz.y);
  float3 sp = o.wp + o.n * 0.045; o.s0 = mul(shadowM[0], float4(sp, 1)).xyz; o.s1 = mul(shadowM[1], float4(o.wp + o.n * 0.22, 1)).xyz; return o;
}
struct DO { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
DO VS_Depth(VI v) { DO o; float3 n; o.pos = mul(viewProj, float4(worldPos(v, n), 1)); o.uv = v.uv * uvs.xy; return o; }

float sh(Texture2D<float> t, float2 uv, float z) { return step(z, t.SampleLevel(sPoint, uv, 0)); }
float pcfSoft(Texture2D<float> t, float3 c, float tx) {
  float2 d = tx, f = frac(c.xy / tx + 0.5), uv = c.xy - f * tx; float z = c.z;
  float s = sh(t, uv, z) + sh(t, uv + float2(tx, 0), z) + sh(t, uv + float2(0, tx), z) + sh(t, uv + d, z)
    + lerp(sh(t, uv + float2(-tx, 0), z), sh(t, uv + float2(2 * tx, 0), z), f.x) + lerp(sh(t, uv + float2(-tx, tx), z), sh(t, uv + float2(2 * tx, tx), z), f.x)
    + lerp(sh(t, uv + float2(0, -tx), z), sh(t, uv + float2(0, 2 * tx), z), f.y) + lerp(sh(t, uv + float2(tx, -tx), z), sh(t, uv + float2(tx, 2 * tx), z), f.y)
    + lerp(lerp(sh(t, uv + float2(-tx, -tx), z), sh(t, uv + float2(2 * tx, -tx), z), f.x), lerp(sh(t, uv + float2(-tx, 2 * tx), z), sh(t, uv + float2(2 * tx, 2 * tx), z), f.x),
      f.y);
  return s / 9;
}
float shadowAt(float3 s0, float3 s1) {
  if (sunCol.w == 0 || prm.w == 0) return 1;
  float far_ = 1;
  if (fogCol.w > 0 && all(s1.xy > 0.005) && all(s1.xy < 0.995) && s1.z <= 1) { float2 e = min(s1.xy, 1 - s1.xy);
    far_ = lerp(1, pcfSoft(shadow1, float3(s1.xy, s1.z - 0.0006), fogCol.w), saturate(min(e.x, e.y) * 12)); }
  if (any(s0.xy < 0) || any(s0.xy > 1) || s0.z - 0.0004 > 1) return far_;
  float near_ = pcfSoft(shadow0, float3(s0.xy, s0.z - 0.0004), hemiGnd.w); if (fogCol.w == 0) return near_;
  float2 e = min(s0.xy, 1 - s0.xy); return lerp(far_, near_, saturate(min(e.x, e.y) * 14));
}
// How much daylight reaches a point: all of it outside, less with every metre walked into a cave.
float daylight(float3 p) {
  float best = 1e9, depth = 0; int n = (int)counts.y;
  for (int k = 1; k < n; k++) {
    float3 a = caveP[(int)caveR[k].y].xyz, ab = caveP[k].xyz - a, ap = p - a; float t = saturate(dot(ap, ab) / max(dot(ab, ab), 1e-4)), r = lerp(caveR[(int)caveR[k].y].x,
      caveR[k].x, t), d = length(ap - ab * t) - r;
    if (d < best) { best = d; depth = lerp(caveP[(int)caveR[k].y].w, caveP[k].w, t); }
  }
  return best > 1.6 ? 1 : lerp(exp(-max(0, depth - 2) / 6.5), 1, smoothstep(0.9, 1.6, best));
}
float3 lampLight(float3 p, float3 N) {   // glowing crystals
  float3 s = 0; for (int k = 0; k < (int)counts.x; k++) { float3 d = lampP[k].xyz - p; float l2 = dot(d, d), r = lampP[k].w;
    s += lampC[k].rgb * saturate(dot(N, d) / sqrt(l2 + 1e-4) * 0.75 + 0.25) / (1.1 + l2) * saturate(1 - l2 / (r * r)); }
  return s;
}
// ---------------------------------------------------------------- relief: surfaces with depth
static float selfShadow = 1, hollow = 1;   // set by carve: how much of the sun the surface's own bumps let through, and how open each spot is to the sky
struct Cut { float3 N; float h, cav; };
Cut carve(float layer, float2 uv, float2 da, float2 db, float3 a, float3 b, float3 wp, float3 N, float depth, float dist, bool shade) {
  // gu, gv: how fast u and v change per metre along the surface, worked out from neighbouring pixels
  float3 r1 = cross(b, N), r2 = cross(N, a); float det = dot(a, r1), inv = (det < 0 ? -1 : 1) / max(abs(det), 1e-14);
    float3 gu = (r1 * da.x + r2 * db.x) * inv, gv = (r1 * da.y + r2 * db.y) * inv;
  float near_ = saturate(2 - dist / (4 + depth * 130)); float2 at = uv; float3 V = normalize(camPos.xyz - wp); float nv = max(dot(V, N), 0.2), h = 1;
  if (near_ > 0 && air.w > 0.5) {   // follow the line of sight down into the surface until it meets it
    float3 slide = -(V - N * dot(V, N)) / nv * depth * near_; float2 way = float2(dot(gu, slide), dot(gv, slide)); int n = (int)lerp(26, 9, nv); float prev = 0, gap0 = 0;
    for (int k = 0; k <= n; k++) { float t = (float)k / n; h = reliefT.SampleGrad(sRep, float3(uv + way * t, layer), da, db).b; float gap = h - (1 - t); if (gap >= 0) {
      float m = k ? gap0 / (gap0 - gap + 1e-5) : 0; at = uv + way * lerp(prev, t, saturate(m)); break; } gap0 = gap; prev = t; at = uv + way * t; }
  }
  float4 s = reliefT.SampleGrad(sRep, float3(at, layer), da, db); Cut c; c.h = s.b; c.cav = s.a; float2 slope = (s.rg * 2 - 1) * 48;
    float3 g = depth * (slope.x * gu + slope.y * gv); float close = saturate(1.6 - dist * 0.8);
  if (close > 0) {   // with your face against it there is a finer grain still
    float4 f = reliefT.SampleGrad(sRep, float3(at * 5.3 + 0.37, layer), da * 5.3, db * 5.3); float2 fs = (f.rg * 2 - 1) * 48; g += depth * 0.55 * close * (fs.x * gu + fs.y * gv);
      c.h = lerp(c.h, c.h * (0.55 + 0.7 * f.b), close * 0.7); c.cav = lerp(c.cav, c.cav * (0.6 + 0.5 * f.a), close * 0.6); }
  float steep = length(g); if (steep > 2.2) g *= 2.2 / steep; c.N = normalize(N - g);
  if (shade) {
    hollow = lerp(1, saturate(s.a * 1.25), 0.85); selfShadow = 1;
    if (near_ > 0 && air.w > 0.5 && dot(N, sunDir.xyz) > 0.02) {   // and from there, look toward the sun
      float3 L = sunDir.xyz, climb = (L - N * dot(L, N)) / max(dot(L, N), 0.16) * depth * (1 - s.b); float2 way = float2(dot(gu, climb), dot(gv, climb)); float hide = 0;
      for (int k = 1; k <= 7; k++) { float t = k / 7.5; hide = max(hide, reliefT.SampleGrad(sRep, float3(at + way * t, layer), da, db).b - lerp(s.b, 1, t) - 0.015); }
        selfShadow = lerp(1, 1 - saturate(hide * 7), near_); }
  }
  return c;
}
// wrapped round any shape: seen from three sides and blended
Cut carveAround(float layer, float3 lp, float3 ln, float3 dlx, float3 dly, float3 a, float3 b, float3 wp, float3 N, float tiles, float depth, float dist) {
  float3 w = pow(abs(normalize(ln)), 5); w /= w.x + w.y + w.z; lp *= tiles; dlx *= tiles; dly *= tiles; Cut o; o.N = 0; o.h = 0; o.cav = 0;
    float top = max(w.x, max(w.y, w.z)), sh = 1, ho = 1;
  if (w.x > 0.04) { Cut c = carve(layer, lp.zy, dlx.zy, dly.zy, a, b, wp, N, depth, dist, w.x == top); o.N += c.N * w.x; o.h += c.h * w.x; o.cav += c.cav * w.x; if (w.x == top) {
    sh = selfShadow; ho = hollow; } }
  if (w.y > 0.04) { Cut c = carve(layer, lp.xz, dlx.xz, dly.xz, a, b, wp, N, depth, dist, w.y == top); o.N += c.N * w.y; o.h += c.h * w.y; o.cav += c.cav * w.y; if (w.y == top) {
    sh = selfShadow; ho = hollow; } }
  if (w.z > 0.04) { Cut c = carve(layer, lp.xy, dlx.xy, dly.xy, a, b, wp, N, depth, dist, w.z == top); o.N += c.N * w.z; o.h += c.h * w.z; o.cav += c.cav * w.z; if (w.z == top) {
    sh = selfShadow; ho = hollow; } }
  selfShadow = sh; hollow = ho; o.N = normalize(o.N); return o;
}
static float underD = 0;   // how deep under water this point is
float caustic(float2 p, float t) {   // light focused into bright threads by the waves overhead
  float2 q = p * 1.6; float a = vn(q + float2(t * 0.31, t * 0.17)), b = vn(q * 1.43 - float2(t * 0.23, -t * 0.29) + 5.3), c = vn(q * 2.9 + float2(t * 0.5, t * 0.1) + 9.1);
  return 0.45 + 2.2 * pow(saturate(1 - abs(a - b) * 2.6), 7) + 0.8 * pow(saturate(1 - abs(b - c) * 3), 9);
}
float4 light(float3 d, float alpha, float3 N, float rough, float metal, float through, VO i) {
  if (underD <= 0 && sigma.w > -1e3 && i.wp.y < sigma.w - 0.03 && length(i.wp.xz - camPos.xz) < 90) underD = sigma.w - i.wp.y;
  float3 Vd = normalize(camPos.xyz - i.wp), L = sunDir.xyz, Hd = normalize(L + Vd), diff = d * (1 - metal), spec = lerp(0.04, d, metal);
  float nl = saturate(dot(N, L)), nv = saturate(dot(N, Vd)), nh = saturate(dot(N, Hd)), lh = saturate(dot(L, Hd)), day = counts.y > 0 ? daylight(i.wp) : 1;
  float3 lightC = sunCol.rgb * shadowAt(i.s0, i.s1) * cloudShadow(i.wp) * day * selfShadow; float3 skyIn = 1;
  if (underD > 0) { lightC *= exp(-sigma.xyz * underD / max(L.y, 0.25)) * caustic(i.wp.xz, camPos.w) * 0.9; skyIn = exp(-sigma.xyz * underD * 1.4); }
  float a = rough * rough, a2 = a * a;
    float3 F = (1 - spec) * exp2((-5.55473 * lh - 6.98316) * lh) + spec;
  float vis = 0.5 / max(nl * sqrt(a2 + (1 - a2) * nv * nv) + nv * sqrt(a2 + (1 - a2) * nl * nl), 1e-6), den = nh * nh * (a2 - 1) + 1, D = a2 / (PI * den * den);
  float3 col = nl * lightC * (diff + PI * F * min(vis * D, 8)) + lerp(hemiGnd.rgb, hemiSky.rgb, 0.5 * N.y + 0.5) * diff * day * hollow * skyIn + emissive.rgb;
  // sunlight coming through a leaf
  if (through > 0) col += lightC * diff * float3(1.15, 1.25, 0.45) * through * (saturate(dot(-N, L)) * 0.75 + 0.5 * pow(saturate(dot(-Vd, L)), 4));
  if (counts.x > 0) col += lampLight(i.wp, N) * diff * hollow;
  // light scattered about inside the crown
  if (through <= 0) col += hemiSky.rgb * pow(1 - nv, 5) * pow(1 - rough, 2) * 0.6 * day; else col += diff * hemiSky.rgb * 0.55 * day * hollow;
  return float4(finish(col, i.wp, misc.y > 0), alpha);
}
float snowOn(float3 wp, float3 N, float cover) { return cover <= 0 ? 0 : saturate((N.y - 0.95 + cover * 1.15 + (vn(wp.xz * 1.7) - 0.5) * 0.35) * 5) * saturate(cover * 3); }
static const float3 SNOW = float3(0.80, 0.85, 0.92);
float4 natural(VO i, bool front) {   // leaves, bark and rock: they get wet, carry snow and let light through
  float3 d = color.rgb * i.c, N = normalize(i.n); if (prm.z > 0) d *= toLinear(map.Sample(sRep, i.uv).rgb); if (uvs.w > 0 && !front) N = -N;
  float rough = emissive.w, through = 0, dist = length(camPos.xyz - i.wp), wet = air.x; float3 wa = ddx(i.wp), wb = ddy(i.wp), la = ddx(i.lp), lb = ddy(i.lp);
    float2 ua = ddx(i.uv), ub = ddy(i.uv); float3 N1 = N;
  if (rel.x > 0 && dist < (prm.y == 1 ? 26 : 70)) { float layer = prm.y == 2 ? barkLayer(i.k.x) : rel.x - 1;
    // finer bark on thin limbs is shallower too
    Cut c; if (prm.y == 3 || (prm.y == 2 && misc.z != 5 && rel.w < 0.5)) c = carveAround(layer, i.lp, i.ln, la, lb, wa, wb, i.wp, N, rel.y, rel.z, dist); else {
      float tight = (length(ua) + length(ub)) / max(length(wa) + length(wb), 1e-6); c = carve(layer, i.uv, ua, ub, wa, wb, i.wp, N, prm.y == 1 ? rel.z : rel.z * min(1,
      rel.y * 1.4 / max(tight, 1e-4)), dist, true); }
    // thin bark is shallow selfShadow = lerp(1, selfShadow, k); hollow = lerp(1, hollow, k);
    float k = saturate(2 - dist / (prm.y == 1 ? 13 : 35)) * (layer == 13 ? 0.45 : 1); N = normalize(lerp(N, c.N, k));
    // the veins of a leaf are paler
    d *= lerp(1, prm.y == 1 ? 0.78 + 0.42 * c.h : (0.42 + 0.85 * c.h) * (0.55 + 0.6 * c.cav), k);
      if (prm.y == 1) d = lerp(d, d * float3(1.35, 1.2, 0.85), saturate(0.35 - c.h) * 1.6 * k);
    if (prm.y == 2 && i.k.x > 0.5 && i.k.x < 1.5) {   // smooth tropical bark carries crusts of pale lichen
      float2 q2 = i.wp.xz * 2.1 + i.wp.y * 1.3; float lich = smoothstep(0.58, 0.66, vn(q2) * 0.7 + vn(q2 * 3.7) * 0.3);
        d = lerp(d, float3(0.36, 0.38, 0.30) * (0.8 + 0.4 * c.h), lich * 0.75); }
  }
  if (prm.y == 1) { through = 0.75; rough = lerp(0.82, 0.35, wet); d *= 0.9 + 0.2 * vn(i.wp.xz * 2.3 + i.wp.y);
    float far_ = misc.z == 6 ? 1 : smoothstep(26, 60, dist) * 0.8;   // from afar single leaves merge, but not the light and shade between them
    if (far_ > 0) { float c = dist > 160 ? 0.55 : 1.3; float2 a = (i.wp.xz + i.wp.y * float2(0.7, -0.4)) * c, b = (i.wp.zy + i.wp.x * 0.3) * c * 2.3;
      float n1 = vn(a), n2 = vn(b), n3 = vn(a * 3.1 + 5); d *= lerp(1, 0.28 + 1.0 * n1 * n2 * 2 + 0.35 * n3, far_);
      N = normalize(N + float3(n2 - 0.5, (n3 - 0.5) * 0.6, n1 - 0.5) * 1.5 * far_); } }
  else {
    float2 q = prm.y == 2 ? float2(atan2(N.z, N.x) * 1.6, i.wp.y * 0.9) : i.wp.xz + i.wp.y * 0.7;
      float moss = smoothstep(0.52, 0.72, fb(q * 1.3 + 3)) * saturate(N.y * 0.6 + 0.55); d *= 0.82 + 0.36 * fb(q * float2(2, 1));
      d = lerp(d, float3(0.05, 0.11, 0.025), moss * 0.6);
    d *= 1 - 0.45 * wet; rough = lerp(rough, 0.45, wet);
    // water running down
    if (wet > 0.15 && dist < 25) { float run = vn(float2(q.x * 9, i.wp.y * 2.2 + camPos.w * 2.6)) * vn(float2(q.x * 21, i.wp.y * 0.8 + camPos.w * 1.2));
      rough = lerp(rough, 0.12, smoothstep(0.42, 0.6, run) * wet * saturate(air.z * 2 + 0.3)); }
  }
  float s = snowOn(i.wp, normalize(N + N1), i.k.y); d = lerp(d, SNOW, s); selfShadow = lerp(selfShadow, 1, s * 0.7); rough = lerp(rough, 0.8, s);
    return light(d, 1, N, clamp(rough, 0.08, 1), 0, through * (1 - s), i);
}
// The ground: what it is made of follows from its steepness, its climate (carried by the mesh) and the season.
float4 PS_Ground(VO i) : SV_Target {
  float3 N0 = normalize(i.n), N = N0, d = i.c; float dist = length(camPos.xyz - i.wp), near_ = saturate(1.15 - dist / 60), t = camPos.w, wet = saturate(air.x * 0.9 + i.k.z);
    float2 p = i.wp.xz; float3 wa = ddx(i.wp), wb = ddy(i.wp); float grassy = saturate(i.uv.x), wy = i.uv.y; if (wy > -1e3 && i.wp.y < wy - 0.02) underD = wy - i.wp.y;
  float bank = wy > -1e3 ? smoothstep(0.9, 0.0, i.wp.y - wy) : 0;   // the strip the water has wetted, and the bed under it
  float n1 = fb(p * 0.23), rock = smoothstep(0.80, 0.69, N0.y + (n1 - 0.5) * 0.16);
  // steep faces are measured along the face, or they streak
  bool alongX = abs(N0.z) > abs(N0.x); bool tilted = N0.y < 0.82; float2 face2 = tilted ? (alongX ? i.wp.xy : i.wp.zy) : p; float n2 = fb(face2 * 1.7 + 4), n3 = vn(face2 * 9);
  float3 soil = float3(0.115, 0.082, 0.05); float bare = smoothstep(0.50, 0.68, n1 + i.k.w * 0.3) * (1 - rock); d = lerp(d, soil * (0.8 + 0.5 * n2), bare * 0.55);
    d *= lerp(1, 0.62 + 0.5 * n2 + 0.28 * n3, lerp(0.5, 1, near_));
  if (dist < 22) {   // litter: crumbs of soil, bits of dead leaf and pebbles
    float k = saturate(1.3 - dist / 17) * (1 - rock), g4 = vn(p * 46), g5 = vn(p * 19 + 7), leafy = smoothstep(0.66, 0.74, g5) * smoothstep(0.35, 0.6, n2);
      d *= lerp(1, 0.68 + 0.62 * g4, k); d = lerp(d, float3(0.17, 0.10, 0.045) * (0.6 + 0.8 * g4), leafy * k * 0.75 * (1 - i.k.w)); }
  if (rock > 0) {   // layered stone, darker in its cracks
    float strata = vn(float2(i.wp.y * 1.3 + n1 * 3, 2.5)) * 0.5 + vn(float2(i.wp.y * 5 + n2, 7)) * 0.25, face = fb(float2(dot(p, float2(0.8, 0.6)) * 0.9, i.wp.y * 1.4));
      float3 st = lerp(float3(0.17, 0.155, 0.135), float3(0.34, 0.32, 0.285), strata + face * 0.45);
      st *= 0.6 + 0.8 * smoothstep(0.2, 0.5, fb(float2(dot(p, float2(0.6, -0.8)) * 2.6, i.wp.y * 2.2)));
    d = lerp(d, lerp(st, float3(0.07, 0.11, 0.035), smoothstep(0.55, 0.75, n1) * saturate(N0.y * 1.6 - 0.4) * 0.7), rock);
  }
  float cover = smoothstep(2.0, -3.5, i.k.x + i.k.y * air.y), s = snowOn(i.wp, N0, cover);
  if (dist < 80) {   // what lies here, and how deep it goes: stone, snow, sand, leaf litter or bare crumbs of earth
    float sandy = smoothstep(2.9, 2.1, i.wp.y) * (1 - i.k.z), leafy = smoothstep(0.42, 0.58, n2) * (1 - bare) * (1 - i.k.w), pick = h21(floor(i.pos.xy)) * 0.3 - 0.15;
      float layer = 3, tiles = 2.4, deep = 0.02;
    if (bank + pick > 0.6 && wy > 1.5 && rock < 0.5) { layer = 16; tiles = 0.9; deep = 0.045; } else if (grassy - pick > 0.45 && s < 0.5 && rock < 0.5) { layer = 15; tiles = 1.7;
      deep = 0.012; }
    else if (rock + pick > 0.5) { layer = 2; tiles = 0.34; deep = 0.16; } else if (s + pick > 0.5) { layer = 6; tiles = 0.42; deep = 0.075; } else if (sandy + pick > 0.5) {
      layer = 5;
      tiles = 0.55; deep = 0.03; } else if (leafy + pick > 0.5) { layer = 4; tiles = 0.75; deep = 0.04; }
    float2 gx = ddx(p), gy = ddy(p), uv = p; if (tilted) { uv = face2; gx = alongX ? wa.xy : wa.zy; gy = alongX ? wb.xy : wb.zy; }
    Cut c = carve(layer, uv * tiles, gx * tiles, gy * tiles, wa, wb, i.wp, N0, deep, dist, true); float k = saturate(2 - dist / 40); N = normalize(lerp(N0, c.N, k));
      selfShadow = lerp(1, selfShadow, k); hollow = lerp(1, hollow, k);
    d *= lerp(1, layer == 6 ? 1 : layer == 15 ? 0.85 + 0.3 * c.h : (0.5 + 0.75 * c.h) * (0.6 + 0.55 * c.cav), k);
    if (layer == 15) d = lerp(d, lerp(float3(0.045, 0.06, 0.02), float3(0.11, 0.13, 0.045), c.h) * (0.75 + 0.5 * n2), 0.55 * k);   // under grass: matted old blades and roots
    if (layer == 16) d = lerp(d, lerp(float3(0.09, 0.08, 0.065), float3(0.30, 0.28, 0.24), c.h) * (0.6 + 0.8 * n3), 0.75 * k);   // gravel and pebbles
    if (layer == 4) d = lerp(d, lerp(float3(0.10, 0.062, 0.03), float3(0.24, 0.15, 0.065),
      c.h) * (0.75 + 0.5 * n2), 0.45 * k);
  }
  float rough = lerp(0.95, 0.85, rock); wet = max(wet, bank * 0.9); d *= 1 - 0.42 * wet * (1 - s); d = lerp(d, d * float3(0.85, 0.95, 0.9), grassy * 0.3);
    rough = lerp(rough, 0.6, wet);
  // the lapping edge
  if (bank > 0 && i.wp.y > wy - 0.05) { float film = smoothstep(0.25, 0.0, i.wp.y - wy) * (0.6 + 0.4 * sin(camPos.w * 0.9 + p.x * 0.7)); rough = lerp(rough, 0.08, film);
    N = normalize(lerp(N, N0, film * 0.7)); }
  if (air.z > 0.05 && s < 0.5 && dist < 45) {   // rain gathers into rivulets that run down the slope, and stands in the hollows
    float2 down = N0.xz / max(length(N0.xz), 1e-3), side = float2(-down.y, down.x); float steep = saturate(length(N0.xz) * 4), w = vn(float2(dot(p, side) * 4 + n1 * 5, dot(p,
      down) * 0.5 - t * 1.6)); float run = smoothstep(0.62, 0.8, w) * steep, pool = smoothstep(0.60, 0.68, n1 * 0.7 + n2 * 0.3) * smoothstep(0.985, 0.998, N0.y);
    float ring = pool > 0 ? sin(vn(p * 7 + floor(t * 7)) * 30) * 0.06 : 0; float k = saturate(run * 0.8 + pool) * saturate(air.z * 2);
      N = normalize(lerp(N, float3(ring, 1, -ring), k * 0.9)); rough = lerp(rough, 0.07, k); d *= 1 - 0.35 * k;
  }
  if (s > 0) { float3 Ns = normalize(N0 + float3(vn(p * 1.1) - 0.5, 0, vn(p * 1.1 + 9) - 0.5) * 0.16); N = normalize(lerp(N, N + Ns * 0.6, s));
    d = lerp(d, SNOW * (0.94 + 0.1 * n2), s);
    rough = lerp(rough, 0.62, s); float g = h21(floor(p * 55)); if (g > 0.992 && dist < 16) rough = lerp(rough, 0.12, s); }
  return light(d, 1, N, rough, 0, 0, i);
}
float4 standard(VO i, bool front) {
  if (prm.y > 0) return natural(i, front); float4 d = float4(color.rgb * i.c, color.w);
  if (prm.z > 0) { float4 t = map.Sample(sRep, i.uv); if (misc.x > 0) t.rgb = toLinear(t.rgb); d *= t; }
  float3 N; if (uvs.z > 0) N = normalize(cross(ddy(i.wp), ddx(i.wp))); else { N = normalize(i.n); if (uvs.w > 0 && !front) N = -N; }
  float3 dxy = max(abs(ddx(N)), abs(ddy(N))), wa = ddx(i.wp), wb = ddy(i.wp), la = ddx(i.lp), lb = ddy(i.lp); float2 ua = ddx(i.uv), ub = ddy(i.uv);
    float dist = length(camPos.xyz - i.wp);
  if (rel.x > 0 && dist < 60) {
    Cut c; if (rel.w > 0.5) c = carve(rel.x - 1, i.uv, ua, ub, wa, wb, i.wp, N, rel.z, dist, true);
      else c = carveAround(rel.x - 1, i.lp, i.ln, la, lb, wa, wb, i.wp, N, rel.y, rel.z, dist);
    float k = saturate(2 - dist / 30); N = normalize(lerp(N, c.N, k)); selfShadow = lerp(1, selfShadow, k); hollow = lerp(1, hollow, k);
      d.rgb *= lerp(1, (0.55 + 0.65 * c.h) * (0.6 + 0.55 * c.cav), k);
  }
  return light(d.rgb, d.a, N, min(max(emissive.w, 0.0525) + max(max(dxy.x, dxy.y), dxy.z), 1), prm.x, 0, i);
}
float4 PS_Std(VO i, bool f : SV_IsFrontFace) : SV_Target { return standard(i, f); }
float4 PS_Basic(VO i) : SV_Target { float4 d = float4(color.rgb * i.c, color.w); if (prm.z > 0) d *= map.Sample(sRep, i.uv); return float4(finish(d.rgb, i.wp, misc.y > 0), d.a); }

// ---------------------------------------------------------------- points (camera-facing quads) and rain
struct PI_ { float3 p : POSITION; float size : PSIZE; float4 c : COLOR0; uint vid : SV_VertexID; };
struct PO { float4 pos : SV_Position; float2 q : TEXCOORD0; float4 c : COLOR0; float3 wp : TEXCOORD1; };
PO pointV(PI_ v, float px) {
  PO o; float2 q = float2(v.vid & 1, v.vid >> 1); o.q = q; o.c = v.c; o.wp = v.p; o.pos = mul(viewProj, float4(v.p, 1));
  o.pos.xy += (q * 2 - 1) * px / camRight.w * float2(proj.x / proj.y, 1) * o.pos.w; return o;
}
PO VS_Points(PI_ v) { float z = dot(v.p - camPos.xyz, camFwd.xyz); return pointV(v, z > 0 ? v.size * camRight.w * 0.5 / z : 0); }
PO VS_Stars(PI_ v) { if (dot(normalize(v.p), normalize(moonDir.xyz)) > 0.99996) v.c.a = 0; v.p += camPos.xyz;
  v.c.a *= 0.65 + 0.35 * sin(camPos.w * 3 + (v.p.x - camPos.x) * 0.37 + (v.p.z - camPos.z) * 0.11); PO o = pointV(v, v.size * camUp.w); o.pos.z = 0; return o; }
float4 PS_Points(PO i) : SV_Target { float a = saturate(1 - length(i.q - 0.5) * 2); return float4(finish(i.c.rgb, i.wp, true), i.c.a * a); }
float4 PS_Fly(PO i) : SV_Target { float r = length(i.q - 0.5) * 2, a = r < 0.3 ? lerp(1, 0.6, r / 0.3) : 0.6 * saturate((1 - r) / 0.7);
  return float4(finish(i.c.rgb, i.wp, true), i.c.a * a); }
float4 PS_Stars(PO i) : SV_Target { return float4(1, 0.97, 0.92, i.c.a * (1 - smoothstep(0, 0.5, length(i.q - 0.5)))); }
struct LO { float4 pos : SV_Position; float3 wp : TEXCOORD0; };
LO VS_Line(float3 p : POSITION, float size : PSIZE, float4 c : COLOR0) { LO o; o.wp = p; o.pos = mul(viewProj, float4(p, 1)); return o; }
float4 PS_Line(LO i) : SV_Target { return float4(finish(color.rgb, i.wp, true), color.w); }

// ---------------------------------------------------------------- the moon: a sphere lit by the sun, so its phase is whatever the geometry makes it
static const float MOON_R = 0.0078;   // radians; the real one is 0.0045
float3 moonAt(float3 dir, inout float3 col) {
  float3 M = normalize(moonDir.xyz), R = normalize(cross(moonUp.xyz, M)), U = cross(M, R); float2 q = float2(dot(dir, R), dot(dir, U)) / MOON_R; float r2 = dot(q, q);
    if (dot(dir, M) < 0 || r2 > 1.1) return 0;
  float3 n = R * q.x + U * q.y - M * sqrt(saturate(1 - r2)); float lit = smoothstep(-0.02, 0.22, dot(n, normalize(skySun.xyz))), mare = smoothstep(0.40, 0.56,
    fb(q * 1.5 + 7.3)) * smoothstep(1.0, 0.75, length(q + float2(0.12, -0.15)));
  float alb = lerp(1, 0.5, mare) * (0.85 + 0.3 * fb(q * 9)); for (int k = 0; k < 7; k++) { float2 c = (float2(h21(float2(k, 3)), h21(float2(k, 8))) * 2 - 1) * 0.72;
    float d = length(q - c) / (0.05 + 0.08 * h21(float2(k, 5))); alb += 0.22 * smoothstep(1.25, 1, d) * smoothstep(0.75, 1, d) + 0.1 * smoothstep(5, 1, d) * vn(atan2(q.y - c.y,
    q.x - c.x) * 3 + k); }
  float edge = smoothstep(1.05, 0.95, r2), night = skySun.w; col = lerp(col, col * lerp(1, 0.25, night), edge * (1 - lit) * night);
    return (lit * alb * lerp(0.16, 0.30, night) * float3(1, 0.97, 0.9) + float3(0.004, 0.005, 0.007) * night) * edge;
}
float4 cloudsAlong(float3 dir, float2 px, float3 S) {   // rgb light, a what still shows through
  int steps = air.w > 1.5 ? 40 : 22; float t0 = max(0, (cloud.z - camPos.y) / dir.y), t1 = (cloud.z + CLOUD_DEEP - camPos.y) / dir.y;
    if (t1 <= 0 || t0 > 26000) return float4(0, 0, 0, 1); t1 = min(t1, t0 + 5200);
  float dt = (t1 - t0) / steps, t = t0 + dt * frac(52.9829189 * frac(dot(px, float2(0.06711056, 0.00583715)))), T = 1, mu = dot(dir, S); float3 sum = 0, L = skySunCol.rgb;
    float3 toL = normalize(S.y > 0.02 ? S : float3(S.x, 0.15, S.z));
  float phase = lerp(0.36 / pow(max(1.36 - 1.2 * mu, 0.02), 1.5), 0.91 / pow(1.09 + 0.6 * mu, 1.5), 0.5) * 0.6 + 0.35, up = smoothstep(-0.08, 0.1, S.y);
  for (int k = 0; k < steps && T > 0.02; k++, t += dt) {
    float3 p = camPos.xyz + dir * t; float d = cloudDens(p, true); if (d <= 0.004) continue; float od = 0, s = 55; for (int j = 0; j < 4; j++) {
      od += cloudDens(p + toL * s, false) * s; s *= 1.9; }
    float h = (p.y - cloud.z) / CLOUD_DEEP, sh = exp(-od * 0.011) * 0.85 + exp(-od * 0.0025) * 0.15; float3 amb = skyAmb.rgb * lerp(0.42, 1.0, h) * lerp(1, 0.5, cloud.w);
    float3 c = L * up * sh * (1 - 0.6 * exp(-d * 9)) * phase * 1.25 + amb * 0.8 + float3(0.05, 0.06, 0.08) * moonUp.w * (0.4 + 0.6 * h); float a = exp(-d * dt * 0.017);
      sum += T * (1 - a) * c; T *= a;
  }
  float far_ = exp(-t0 / 11000); return float4(sum * far_, lerp(1, T, far_));
}

// ---------------------------------------------------------------- sky (Preetham analytic daylight, after zz85 / Upitis / Wallner, three.js MIT)
struct SO { float4 pos : SV_Position; float2 ndc : TEXCOORD0; };
SO VS_Sky(uint id : SV_VertexID) { SO o; o.ndc = float2((id << 1) & 2, id & 2) * 2 - 1; o.pos = float4(o.ndc, 0, 1); return o; }
float4 PS_Sky(SO i) : SV_Target {
  float3 dir = normalize(camFwd.xyz + camRight.xyz * i.ndc.x / proj.x + camUp.xyz * i.ndc.y / proj.y), S = normalize(skySun.xyz), up = float3(0, 1, 0);
  float sunE = 1000 * max(0, 1 - pow(2.718281828, -((1.6110731556870734 - acos(clamp(S.y, -1, 1))) / 1.5))), sunfade = 1 - clamp(1 - exp(S.y), 0, 1),
    rc = skyParams.x - (1 - sunfade);
  float3 bRt = float3(5.804542996261093E-6, 1.3562911419845635E-5, 3.0265902468824876E-5) * rc, bMt = 0.434 * (0.2 * skyParams.y) * 10E-18 * float3(1.8399918514433978E14,
    2.7798023919660528E14, 4.0790479543861094E14) * 0.005;
  float3 d2 = dir; d2.y = max(d2.y, 0); d2 = normalize(d2 + up * 0.0001); float za = acos(max(0, d2.y)), inv = 1 / (cos(za) + 0.15 * pow(93.885 - za * 180 / PI, -1.253));
  float3 Fex = exp(-(bRt * 8.4E3 * inv + bMt * 1.25E3 * inv)); float ct = dot(d2, S), c5 = ct * 0.5 + 0.5, g = 0.8;
  float3 bR = bRt * 0.0596831 * (1 + c5 * c5), bM = bMt * 0.0795775 * ((1 - g * g) / pow(1 - 2 * g * ct + g * g, 1.5));
  float3 Lin = pow(max(sunE * ((bR + bM) / (bRt + bMt)) * (1 - Fex), 0), 1.5); Lin *= lerp(1, pow(max(sunE * ((bR + bM) / (bRt + bMt)) * Fex, 0), 0.5), clamp(pow(1 - S.y, 5), 0,
    1));
  float ctr = dot(dir, S); float3 L0 = 0.1 * Fex + sunE * 19000 * Fex * smoothstep(0.99995667694, 0.99997667694, ctr) * step(0, dir.y);
  float3 col = (Lin + L0) * 0.04 + float3(0, 0.0003, 0.00075); col = pow(max(col, 0), 1 / (1.2 + 1.2 * sunfade)) * skyParams.w;
  col += float3(0.004, 0.007, 0.016) * (1 + 2 * pow(max(0, 1 - dir.y), 3));
  float md = dot(dir, normalize(moonDir.xyz)); col += moonAt(dir, col) + float3(0.15, 0.17, 0.25) * (pow(max(md, 0), 300) * 0.2 + pow(max(md, 0),
    4000) * 0.35) * skySun.w * moonUp.w;
  if (dir.y > 0.012 && air.w > 0.5) { float4 c = cloudsAlong(dir, i.pos.xy, S); col = col * c.a + c.rgb * 0.62; }
  else if (dir.y > 0.005) {
    float2 uv = dir.xz / (dir.y + 0.06) * 0.9 + float2(moonDir.w * 0.004, moonDir.w * 0.0015); float cover = skyParams.z, n = fb(uv * 1.3), cl = smoothstep(1 - cover,
      1 - cover + 0.32, n) * smoothstep(0.005, 0.12, dir.y);
    float lit = 0.55 + 0.45 * clamp(ctr * 0.5 + 0.5, 0, 1); float3 cc = skyAmb.rgb * 0.9 + skySunCol.rgb * lit * 0.75 * smoothstep(-0.05, 0.1, S.y);
      cc *= lerp(1, 0.55, smoothstep(0.55, 0.95, cover)); col = lerp(col, cc, cl * 0.92);
  }
  if (hemiSky.w > 0 && proj.w > 0) return float4(toSRGB(aces(fogCol.rgb)), 1);   // under water there is no sky, only murk
  if (dir.y < 0) col = lerp(col, skyAmb.rgb * 0.35, clamp(-dir.y * 6, 0, 1));
  return float4(toSRGB(aces(col)), 1);
}

// ---------------------------------------------------------------- water: light bent, dimmed and coloured on its way through, and the world mirrored in it
struct WO { float4 pos : SV_Position; float3 w : TEXCOORD0; float d : TEXCOORD1; float3 f : TEXCOORD2; };
float rippleH(float2 xz) { float2 uv = (xz - ripple.xy) / ripple.z; float2 e = min(uv, 1 - uv);
  return min(e.x, e.y) < 0 ? 0 : ripT.SampleLevel(sLin, uv, 0) * saturate(min(e.x, e.y) * 12); }
float seaH(float2 p, float t) { return ripple.w * (0.16 * sin(p.x * 0.09 + t * 1.1) + 0.11 * sin(p.y * 0.13 - t * 0.9 + 1.3) + 0.06 * sin((p.x + p.y) * 0.31 + t * 1.9)); }
WO VS_Water(VI v) {
  WO o; float4 q = float4(v.p, 1); float3 p = float3(dot(v.m0, q), dot(v.m1, q), dot(v.m2, q)); float base = p.y, t = camPos.w;
  if (misc2.x > 0.5) p.y += seaH(p.xz, t); p.y += rippleH(p.xz); o.w = p; o.d = v.ex.x + (p.y - base); o.f = v.ex.yzw; o.pos = mul(viewProj, float4(p, 1)); return o;
}
float hgt(float2 p, float2 fl, float t) { fl *= t; return vn(p * 0.9 - fl * 0.9 + float2(t * 0.15, 0)) * 0.5 + vn(p * 2.3 - fl * 1.2 + float2(0,
  t * 0.23)) * 0.25 + vn(p * 5.1 - fl * 1.6 - t * 0.31) * 0.12; }
float behindZ(float2 uv) { float d = sceneZ.SampleLevel(sPoint, uv, 0); return d <= 0 ? 1e5 : proj.z / d; }
float3 behind(float2 uv) { return toLinear(sceneC.SampleLevel(sLin, uv, 0).rgb); }   // display-linear: already lit and tone-mapped
float3 mirror(float3 wp, float3 R, out float hit) {   // follow the reflected ray across the screen until it passes behind something drawn there
  hit = 0; float step_ = 0.35; float3 q = wp + R * 0.15;
  for (int k = 0; k < 22; k++) {
    q += R * step_; step_ *= 1.22; float4 c = mul(viewProj, float4(q, 1)); if (c.w <= 0.05) break; float2 u = float2(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5);
    if (any(u < 0) || any(u > 1)) break; float zb = behindZ(u);
    if (zb < c.w - 0.02 && c.w - zb < step_ * 3 + 0.3) { float2 e = min(u, 1 - u); hit = saturate(min(e.x, e.y) * 9) * saturate(1.3 - k / 22.0); return behind(u); }
  }
  return 0;
}
float4 PS_Water(WO i, bool front : SV_IsFrontFace) : SV_Target {
  clip(i.d + 0.02); float t = camPos.w, e = 0.08, light = wSunCol.w, dist = length(camPos.xyz - i.w); float2 p = i.w.xz;
  float h0 = hgt(p, i.f.xy, t), hx = hgt(p + float2(e, 0), i.f.xy, t), hz = hgt(p + float2(0, e), i.f.xy, t), amp = (0.18 + min(i.f.z, 4) * 0.25) * (misc2.x > 0.5 ? ripple.w : 1);
    float3 n = normalize(float3(-(hx - h0) / e * amp, 1, -(hz - h0) / e * amp));
  if (misc2.x > 0.5) { float eg = 0.5; n = normalize(n + float3(-(seaH(p + float2(eg, 0), t) - seaH(p, t)) / eg, 0, -(seaH(p + float2(0, eg), t) - seaH(p, t)) / eg)); }
  float rE = ripple.z / 128; n = normalize(n + float3(-(rippleH(p + float2(rE, 0)) - rippleH(p - float2(rE, 0))), 0, -(rippleH(p + float2(0, rE)) - rippleH(p - float2(0,
    rE)))) / (2 * rE));
  if (air.z > 0.05 && dist < 40) {   // rings where the drops land
    float2 c = p * 2.2, id = floor(c), f = frac(c) - 0.5; float born = h21(id + floor(t * 1.3 + h21(id))), age = frac(t * 1.3 + h21(id)), rr = length(f - (float2(h21(id + born),
      h21(id - born)) - 0.5) * 0.5) - age * 0.45;
    n = normalize(n + float3(f.x, 0, f.y) * exp(-rr * rr * 900) * (1 - age) * 5 * step(born, air.z)); }
  float3 V = normalize(camPos.xyz - i.w); bool below = camPos.y < i.w.y; float3 N = below ? -n : n; float cv = saturate(dot(N, V));
  float3 sig = float3(0.317, 0.0448, 0.0285) + wat.w * 0.45 * float3(1, 0.78, 0.86);   // pure water, then what is suspended in it
  float3 scatter = aces(wat.rgb * (wSkyCol.rgb * 0.55 + wSunCol.rgb * 0.35 * saturate(skySun.y + 0.2)) * light * 0.9);   // only a little light comes back out of deep water
  float2 dim; sceneZ.GetDimensions(dim.x, dim.y); float2 uv = i.pos.xy / dim; float zS = proj.z / max(i.pos.z, 1e-7);
  float foam = (1 - smoothstep(0, 0.3, i.d)) * smoothstep(0.4, 0.75, vn(p * 3 + t * 0.5)) + smoothstep(2.2, 4, i.f.z) * smoothstep(0.55, 0.8, vn(p * float2(1.5,
    4) - i.f.xy * t * 2)) + saturate(abs(rippleH(p)) * 18 - 0.6);
  float3 col;
  if (!below) {
    // light bends where it enters
    float2 bend = N.xz * 0.55 / max(zS, 0.6) * saturate(i.d * 1.5 + 0.2), uvR = saturate(uv + bend); float zB = behindZ(uvR); if (zB < zS) { uvR = uv; zB = behindZ(uv); }
    float path = clamp((zB - zS) * dist / max(zS, 1e-3), 0, 400); float3 T = exp(-sig * path), inner = behind(uvR) * T + scatter * (1 - T);
    float3 R = reflect(-V, N); R.y = max(R.y, 0.02); float sd = max(dot(R, skySun.xyz), 0); float3 sky = lerp(wHorCol.rgb, wSkyCol.rgb, smoothstep(0, 0.45, R.y));
    float hit; float3 seen = mirror(i.w, normalize(R), hit), refl = lerp(aces(sky), seen, hit) + aces(wSunCol.rgb * (pow(sd, 900) * 18 + pow(sd, 120) * 0.7) * step(0, skySun.y));
    float F = 0.0201 + 0.9799 * pow(1 - cv, 5);   // Fresnel for n = 1.33
    col = lerp(inner, refl, F); col = lerp(col, aces(0.95 * light * (wSkyCol.rgb * 0.6 + 0.5)), saturate(foam) * 0.85);
  } else {   // from below: the world above shows only through Snell's window; outside it the surface is a mirror of the water itself
    float sinT2 = 1.769 * (1 - cv * cv), T_ = sinT2 < 1 ? 1 - (0.0201 + 0.9799 * pow(1 - sqrt(1 - sinT2), 5)) : 0; float2 uvR = saturate(uv - N.xz * 0.06);
    col = lerp(scatter, behind(uvR), T_ * smoothstep(1, 0.92, sinT2)); col += aces(wSunCol.rgb * pow(max(dot(-V, skySun.xyz), 0), 60) * 2) * T_;
    float3 Tu = exp(-sigma.xyz * dist); col = col * Tu + aces(fogCol.rgb) * (1 - Tu); return float4(toSRGB(col), 1);
  }
  float3 fg = toSRGB(aces(fogCol.rgb)); return float4(lerp(toSRGB(col), fg, 1 - exp(-sunDir.w * sunDir.w * dist * dist)), 1);
}

// ---------------------------------------------------------------- post: ambient occlusion, light shafts, bloom, upscale
Texture2D scene : register(t0); Texture2D<float> depthT : register(t1); Texture2D fxT : register(t2);
#ifdef MSAA
Texture2DMS<float> depthMS : register(t3);
#endif
SO VS_Post(uint id : SV_VertexID) { SO o; float2 q = float2((id << 1) & 2, id & 2); o.ndc = float2(q.x, q.y); o.pos = float4(q.x * 2 - 1, 1 - q.y * 2, 0, 1); return o; }
#ifdef MSAA
float PS_DepthResolve(SO i) : SV_Target { return depthMS.Load(int2(i.pos.xy), 0); }
#endif
float viewZ(float2 uv) { float d = depthT.SampleLevel(sPoint, uv, 0); return d <= 0 ? 1e5 : proj.z / d; }
float3 viewP(float2 uv, float z) { return float3((uv.x * 2 - 1) / proj.x, (1 - uv.y * 2) / proj.y, 1) * z; }
// r: occlusion, g: light shafts   (half resolution)
float4 PS_Fx(SO i) : SV_Target {
  float2 uv = i.ndc; float z = viewZ(uv), ao = 0; float noise = frac(52.9829189 * frac(dot(i.pos.xy, float2(0.06711056, 0.00583715))));
  if (z < 90) {
    float3 P = viewP(uv, z); float2 px; depthT.GetDimensions(px.x, px.y); px = 2 / px;
    float3 R = viewP(uv + float2(px.x, 0), viewZ(uv + float2(px.x, 0))) - P, L = P - viewP(uv - float2(px.x, 0), viewZ(uv - float2(px.x, 0))), U = viewP(uv - float2(0, px.y),
      viewZ(uv - float2(0, px.y))) - P, D = P - viewP(uv + float2(0, px.y), viewZ(uv + float2(0, px.y)));
    float3 dx = abs(R.z) < abs(L.z) ? R : L, dy = abs(U.z) < abs(D.z) ? U : D, N = normalize(cross(dy, dx)); if (dot(N, P) > 0) N = -N;
    float rad = min(0.55, z * 0.25); float2 sr = rad * float2(proj.x, proj.y) / z * 0.5;
    for (int k = 0; k < 14; k++) { float f = (k + 0.5) / 14, an = (k * 2.399963 + noise * 6.2832); float2 u2 = uv + float2(cos(an), sin(an)) * sqrt(f) * sr;
      float3 d = viewP(u2, viewZ(u2)) - P; float l2 = dot(d, d); ao += saturate(dot(N, d) / sqrt(l2 + 1e-5) - 0.12) * saturate(1 - l2 / (rad * rad)); }
    ao = saturate(ao / 14 * 2.6) * saturate(1 - z / 90);
  }
  float shaft = 0; float3 S = skySun.xyz; float sz = dot(S, camFwd.xyz);
  if (sz > 0.05 && S.y > 0) {
    float2 sp = float2(dot(S, camRight.xyz) * proj.x, -dot(S, camUp.xyz) * proj.y) / sz * 0.5 + 0.5, dl = (sp - uv) / 24 * min(1, 0.7 / max(length(sp - uv), 1e-3));
      float2 u = uv + dl * noise; float w = 1;
    for (int k = 0; k < 24; k++) { float2 q = saturate(u); shaft += w * (viewZ(q) > 900 ? saturate(1 - length(q - sp) * 1.1) : 0); w *= 0.95; u += dl; }
      shaft = shaft / 14 * saturate(sz * 1.5);
  }
  return float4(ao, shaft, 0, 1);
}
float4 PS_Post(SO i) : SV_Target {
  float2 uv = i.ndc; float3 c = scene.SampleLevel(sLin, uv, 0).rgb;
#ifdef FX
  float w, h; fxT.GetDimensions(w, h); float2 px = 1 / float2(w, h); float z0 = viewZ(uv), sum = 0, ao = 0, sf = 0;
  for (int y = -2; y <= 1; y++) for (int x = -2; x <= 1; x++) { float2 u = uv + (float2(x, y) + 0.5) * px; float k = exp(-abs(viewZ(u) - z0) / (0.04 * z0 + 0.05)) + 1e-4;
    float2 f = fxT.SampleLevel(sLin, u, 0).rg; ao += f.r * k; sum += k; sf += f.g; }
  float fogK = exp(-sunDir.w * sunDir.w * z0 * z0); c *= 1 - ao / sum * 0.62 * fogK;
  float3 bl = max(scene.SampleLevel(sLin, uv, 3.5).rgb - 0.72, 0) + max(scene.SampleLevel(sLin, uv, 5).rgb - 0.68, 0); c = 1 - (1 - c) * (1 - saturate(bl * 0.22));
  float3 warm = skySunCol.rgb / max(max(skySunCol.r, skySunCol.g), max(skySunCol.b, 0.02));
    c = 1 - (1 - c) * (1 - saturate(sf / 16 * 0.30 * warm * saturate(skySunCol.g * 1.6) * (1 - proj.w)));
  c += (frac(52.9829189 * frac(dot(i.pos.xy, float2(0.06711056, 0.00583715)))) - 0.5) / 255;   // dither
#endif
  return float4(c, 1);
}
float4 blur(float2 uv, float2 d) { float w, h; scene.GetDimensions(w, h); d /= float2(w, h); float4 s = 0; float t = 0; for (int k = -8; k <= 8; k++) {
  float g = exp(-k * k / (2 * 2.5 * 2.5)); s += scene.SampleLevel(sLin, uv + d * k, 0) * g; t += g; } return s / t; }
float4 PS_Down(SO i) : SV_Target { return float4(scene.SampleLevel(sLin, i.ndc, camUp.w).rgb, 1); }
float4 PS_BlurH(SO i) : SV_Target { return float4(blur(i.ndc, float2(1, 0)).rgb, 1); }
float4 PS_BlurV(SO i) : SV_Target { return float4(blur(i.ndc, float2(0, 1)).rgb, 1); }
