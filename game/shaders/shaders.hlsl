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
  float4 counts;    // lamps, cave nodes, z a deliberate fault (tests only)
  float4 lampP[8], lampC[8], caveP[32], caveR[32];
  float4 push;      // a body the foliage gives way to, w its radius
  float4 ripple;    // origin x z and size of the ripple patch, w how rough the sea is
  float4 sigma;     // how fast the water near the camera absorbs red, green and blue per metre, w its surface height
  float4 soilMap;   // origin x z of the soil map, one over its size, w 1 once it exists
  float4 pond, flow;   // rain standing on, and running off: clay, loam, sand, forest floor
  float4 blown;     // x z how far the air has travelled: the gusts ride on it
};
cbuffer Mat : register(b1) {
  float4 color;     // w opacity
  float4 emissive;  // w roughness
  float4 prm;       // metalness, kind (1 leaf, 2 bark, 3 rock), hasMap, receiveShadow
  float4 uvs;       // uv scale, flat, doubleSided
  float4 misc;      // sRGB map, toneMapped, wind mode, anim (1 fish, 2 flapping sheet, 3 flag, 4 grass, 5 bird, 6 insect)
  float4 wat;       // tint, kAbs
  float4 misc2;     // ocean, vertexColors, fishLen, is ground
  float4 rel;       // relief layer + 1, tiles per metre, depth in metres
  float4 fade;      // distance where it is no longer drawn, and how far before that it starts to sink away
  float4 lod;       // this shape shows only instances from x to y metres away; from z to w its vertices slide by ex.xyz onto the next coarser shape. y = 0: off
};
// The waves and the gusts, as waterCard() in water.cpp lays them out. Sizes of the two squares that repeat: CHOP_M and FINE_M in water.h.
cbuffer Sea : register(b4) {
  float4 seaA;      // height of all the waves, of those the wind raises here, share of it that a lake carries, 1 near the sea
  float4 seaB;      // variance of the slopes of the chop and of the finest waves, wind m/s
  float4 seaC;      // which way the wind blows
  float4 mist;      // how thick the mist is per metre at the bottom, the height of its bottom, how fast it thins upwards (m)
  float4 swellA[8], swellB[8], gustW[8], chopW[32], fineW[72];
};
static const float CHOP_M = 48, FINE_M = 4.2;
Texture2D<float4> chopT : register(t28), fineT : register(t29), domeT : register(t30);   // domeT: the whole sky, for mirroring
Texture2D<float> lullT : register(t31);   // how much of the wind reaches the water round the player: banks and forest shelter it
static const float LULL_M = 240;
Buffer<float4> flex : register(t4); Texture2D sceneC : register(t7); Texture2D<float> sceneZ : register(t8); Texture2D<float2> ripT : register(t9); Texture2D soilT : register(t10);
Texture3D<float2> billow : register(t5); Texture2DArray<float4> reliefT : register(t6);
Texture2D map : register(t0); Texture2D<float> shadow0 : register(t1); Texture2D<float> shadow1 : register(t2);
SamplerState sRep : register(s0); SamplerState sPoint : register(s1); SamplerState sLin : register(s2);
#ifdef PHOTO
#include "photo_head.hlsl"
#endif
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
// What water sends back along a line of sight of this length, over what it would send if it were lit alike everywhere. Light is lost on the way down, so the water glows above
// and is dark below, and the ripples gather it into shafts. The light's own loss with depth is 0.6 of a level ray's: it comes down scattered, over a wide angle.
float caustic(float2 p, float depth);
float3 depths(float3 dir, float len) {
  float3 a = sigma.xyz * (1 - 0.6 * dir.y), whole = max(1 - exp(-sigma.xyz * len), 1e-4), g = sigma.xyz / a * (1 - exp(-a * len)) / whole; if (sunDir.y < 0.02) return g;
  float beam = 0, ig = frac(sin(dot(dir.xyz, float3(1271.9, 3117.3, 743.1))) * 4375.85), far_ = min(len, 0.7 / sigma.y);
    float3 L = normalize(float3(sunDir.x, max(sunDir.y, 0.35), sunDir.z));
  for (int j = 0; j < 6; j++) { float3 p = camPos.xyz + dir * far_ * (j + ig) / 6; float d = clamp(sigma.w - p.y, 0.05, 12); beam += caustic(p.xz + L.xz / L.y * d * 0.7, d) / 6; }
  beam = lerp(beam, 1, smoothstep(9, 14, sigma.w - camPos.y));
  return g * max(0.35, 1 + (beam - 0.9) * (0.7 + 1.1 * pow(saturate(dot(dir, L)), 6)));   /* silt throws most of the light onward, so the shafts are brightest toward the sun */
}
#ifdef PHOTO   // the photographic level keeps true light until the very end, so nothing is toned or encoded on the way
float3 toSRGB(float3 v) { return v; }
float3 aces(float3 c) { return c; }
float3 finish(float3 c, float3 wp, bool tone) {   // for what brings its own colour: it was chosen for the engine's exposure, so it is turned into light by that
  c = tone ? c * env[E_EYE].y : c / env[E_EYE].x; if (proj.w > 0) { float3 s_ = wp - camPos.xyz; float d_ = length(s_);
    float3 T = exp(-sigma.xyz * d_); return c * T + fogCol.rgb * depths(s_ / max(d_, 1e-3), d_) * (1 - T); } return hazed(c, wp); }
#else
float3 toSRGB(float3 v) { return lerp(pow(max(v, 0), 0.41666) * 1.055 - 0.055, v * 12.92, (float3)(v <= 0.0031308)); }
float3 aces(float3 c) {
  c *= camFwd.w / 0.6;
  c = float3(dot(c, float3(0.59719, 0.35458, 0.04823)), dot(c, float3(0.07600, 0.90834, 0.01566)), dot(c, float3(0.02840, 0.13383, 0.83777)));
  c = (c * (c + 0.0245786) - 0.000090537) / (c * (0.983729 * c + 0.4329510) + 0.238081);
  return saturate(float3(dot(c, float3(1.60475, -0.53108, -0.07367)), dot(c, float3(-0.10208, 1.10813, -0.00605)), dot(c, float3(-0.00327, -0.07276, 1.07602))));
}
float mistTo(float3 wp) {   // mist lies in the hollows and thins with height: its thickness summed along the line of sight
  if (mist.x <= 0) return 0; float a = (camPos.y - mist.y) / mist.z, d = (wp.y - camPos.y) / mist.z; float mean = abs(d) < 1e-3 ? 1 : (1 - exp(-clamp(d, -30, 30))) / d;
  return mist.x * length(wp - camPos.xyz) * min(exp(-max(a, -2)) * mean, 8); }
float3 finish(float3 c, float3 wp, bool tone) {
  if (proj.w > 0) {   // seen through water: each colour is swallowed at its own rate, and what the water scatters takes its place
    float d = length(wp - camPos.xyz); float3 T = exp(-sigma.xyz * d);
      return toSRGB((tone ? aces(c) : c) * T + aces(fogCol.rgb * depths((wp - camPos.xyz) / max(d, 1e-3), d)) * (1 - T)); }
  if (tone) c = aces(c);
  // the original mixes linear fog into sRGB output; ultra mixes like with like. The original's island ended long before the haze closed: beyond it, on the mainland,
  // that mix drew the mountains as flat slabs of bright blue, so there every level mixes like with like
  c = toSRGB(c); float d = dot(wp - camPos.xyz, camFwd.xyz); float3 fg = toSRGB(aces(fogCol.rgb));
    if (hemiSky.w <= 0) fg = lerp(fogCol.rgb, fg, counts.z == 2 ? 0 : smoothstep(350, 1100, d));
  return lerp(c, fg, 1 - exp(-sunDir.w * sunDir.w * d * d - mistTo(wp)));
}
#endif

// ---------------------------------------------------------------- meshes (everything is instanced)
struct VI {
  float3 p : POSITION; float3 n : NORMAL; float2 uv : TEXCOORD0; float3 c : COLOR0; float4 ex : TEXCOORD1;
  float4 m0 : I0; float4 m1 : I1; float4 m2 : I2; float4 ic : I3; float4 aux : I4;
};
struct VO { float4 pos : SV_Position; float3 wp : TEXCOORD0; float3 n : NORMAL; float2 uv : TEXCOORD1; float3 c : COLOR0; float3 s0 : TEXCOORD2; float3 s1 : TEXCOORD3;
  float4 k : TEXCOORD4; float3 lp : TEXCOORD5; float3 ln : TEXCOORD6;    // lp, ln: place and facing on the object itself, in metres
  // the place seen from the eye. Four kilometres out a world place is good to half a millimetre, wider than a pixel at arm's length, so slopes come from this
  float3 rp : TEXCOORD14; };
float3 slopeAt(VO i) { return counts.z == 3 ? i.wp : i.rp; }
// whole tiles round the trunk, so that there is no seam
float barkLayer(float kind) { return kind > 3.5 ? 13 : kind > 2.5 ? 1 : kind > 1.5 ? 14 : kind > 0.5 ? 13 : rel.x - 1; }   // fissured, smooth or flaky bark: the tree's own
float2 barkUV(float2 uv, float r, float len) { return uv * float2(max(1, round(6.2832 * r * rel.y)), max(0.25, len * rel.y)); }
// How far an instance has slid towards its next coarser shape. Both shapes work this out from the same numbers, so where one stops the other starts exactly.
float away(VI v) { return length(float3(v.m0.w, v.m1.w, v.m2.w) - camPos.xyz); }
float slid(VI v) { return lod.y > 0 ? saturate((away(v) - lod.z) / max(lod.w - lod.z, 0.01)) : 0; }
// ---- Wood is grown, not glued (docs/architecture.md). One instance is one length of a limb. It carries its two ends, the way the limb heads at each end (shared with
// the length before and the length after, so that a limb is one curve and not a row of sticks), how thick it is at each end, and how it is rooted: in the ground,
// where the foot spreads into roots, or in a thicker limb, where a collar swells round it. limbThick() in wild.cpp is the same sum for the trees that are baked
// whole: change the two together.
float limbFoot(float code, float r0, float L) { return code < 0 && code > -1500 ? min(code < -500 ? 0.5 : 0.34,
  (code < -500 ? 4.5 * r0 + (-1000 - code) / 100 : 3.6 * r0 - code) / L) : 1.0 / 3; }
float limbT(float tt, float foot) { return tt < 1.0 / 3 ? tt * 3 * foot : lerp(foot, 1, (tt - 1.0 / 3) * 1.5); }   // the rings crowd to the foot, where the shape changes
float limbR(float t, float L, float r0, float r1, float code, float ang, float ph) {
  float s = t * L, r = lerp(r0, r1, 0.3 * t + 0.7 * smoothstep(0.55, 1, t));   // wood thins where it forks, and only a little between forks
  float on = 1 - smoothstep(0.45, 1, t);   // the swelling is over where the next length begins, or the two would not meet and a dark ring would show
  if (code < -500) { float lobe = 0.5 + 0.3 * cos(ang * 3 + ph) + 0.2 * cos(ang * 5 + ph * 2.3);
    if (code > -1500) r *= 1 + 0.7 * exp(-max(s - (-1000 - code) / 100, 0) / (1.5 * r0)) * (0.5 + 0.8 * lobe * lobe) * on; }
  else if (code < 0) r *= 1 + 0.5 * exp(-max(s + code, 0) / (1.2 * r0)) * on;
  return r;
}
float3 limbPos(VI v, out float3 N, out float3 bark) {   // bark: where on the bark this is (in tiles), and how far along the length
  float3 mid = float3(v.m0.w, v.m1.w, v.m2.w), ax = float3(v.m0.y, v.m1.y, v.m2.y), e0 = float3(v.m0.x, v.m1.x, v.m2.x), e1 = float3(v.m0.z, v.m1.z, v.m2.z);
  float L = length(ax), r0 = length(e0), r1 = length(e1), code = v.ic.a, tt = saturate(v.p.y + 0.5), t = limbT(tt, limbFoot(code, r0, L)), rm = 0.5 * min(r0, r1);
  float3 d = ax / L, T0 = e0 / r0, T1 = e1 / r1;
  // the body touches the straight length, so the drawn one may not leave it by more than half its thickness: a sharper turn is made nearer the joint
  float3 U0 = T0 * min(1, rm / (0.15 * L * length(T0 - d) + 1e-5)) - d, U1 = T1 * min(1, rm / (0.15 * L * length(T1 - d) + 1e-5)) - d; float t2 = t * t, t3 = t2 * t;
  float3 c = mid + ax * (t - 0.5) + L * ((t3 - 2 * t2 + t) * U0 + (t3 - t2) * U1), T = normalize(d + (3 * t2 - 4 * t + 1) * U0 + (3 * t2 - 2 * t) * U1);
  float e = 1 / (1 + max(T.y, -0.999)); float3 X = float3(1 - T.x * T.x * e, -T.x, -T.x * T.z * e), Z = float3(-T.x * T.z * e, -T.z, 1 - T.z * T.z * e);
  bool end = abs(v.n.y) > 0.9; if (end) v.uv.x = frac(atan2(v.p.x, v.p.z) / 6.2832);   // the disc that closes an end is furrowed at its rim like the bark it meets
  float ang = v.uv.x * 6.2832, ph = mid.x * 3.1 + mid.z * 1.7, r = limbR(t, L, r0, r1, code, ang, ph), dr = (limbR(t + 0.02, L, r0, r1, code, ang, ph) - r) / (0.02 * L);
  bark = float3(v.uv.x * max(1, round((code < -1500 ? 4 * (-2000 - code) : 6.2832 * v.aux.y) * rel.y)), (max(code, 0) + t * L) * rel.y, t); float2 q = v.p.xz / lerp(1, 0.72, tt);
  float3 o = X * q.x + Z * q.y, on = o;
  if (code < -1500) {   // a rail of a plank root: a thin wall of wood standing on edge, tall at the trunk and running down into the ground
    float3 up = float3(0, 1, 0) - T * T.y; up /= max(length(up), 1e-3); float3 u = up * dot(o, up), sd = o - u;
    float k = lerp(1, (-2000 - code) / r0, t), a = min(length(sd) * 2.5, 1);
    sd /= max(length(sd), 1e-4); on = sd * a + up * sign(dot(o, up)) * (1.02 - a); o = u * k + sd * a;   // flat sides, so that the rails of one wall make one face
    float3 P = c + o * r; bark.xy = float2(dot(P.xz, normalize(ax.xz + 1e-5)), P.y) * rel.y; }
  if (rel.x > 0) {   // the furrows of a trunk are in its outline too, not only in its shading
    float h = reliefT.SampleLevel(sRep, float3(bark.xy, barkLayer(v.aux.z)), 2).b;
      r *= 1 + (h - 1) * min(rel.z * 1.3 / max(r, 0.02), 0.22) * saturate(2 - length(c - camPos.xyz) / 18) * (end && counts.z == 4 ? 0 : 1); }
  N = end ? T * sign(v.n.y) : normalize(normalize(on) - T * dr); return c + o * r;
}
// No two grass plants are the same plant. Each blade, stem and flowering stalk of the one shape carries a number of its own (ex.z) and where it is rooted (ex.xy);
// with the place the plant stands, that gives each its own four numbers on every plant.
float4 plantHash(VI v) { float2 b = float2(v.m0.w, v.m2.w) * 40 + v.ex.z * float2(977, 3319);
  return float4(h21(b), h21(b + float2(57.25, 11.5)), h21(b + float2(-23.75, 91.125)), h21(b + float2(131.5, -47.375))); }
float2 plainUV(float2 uv) { return uv.x >= 4096 ? float2(frac((uv.x - 4096) * 0.5) * 2, uv.y) : uv; }   // without the leaf number addLeaf packs above 4096
// ---- Birds and insects (birds.cpp and insects.cpp build them). Every feather, wing and leg is modelled in one position, and carries where it is in a second one (ex.xyz)
// and the angle it turns through on the way (ex.w). Between the two it swings on a true arc, so a feather keeps its length and its shape while the wing closes.
float2 swing(float2 p, float2 q, float turn, float f) { float k = abs(turn) < 1e-3 ? f : sin(f * turn * 0.5) / sin(turn * 0.5), a = (f - 1) * turn * 0.5; float2 d = q - p;
  return p + float2(d.x * cos(a) - d.y * sin(a), d.x * sin(a) + d.y * cos(a)) * k; }
float2 spin(float2 p, float a) { return float2(p.x * cos(a) - p.y * sin(a), p.x * sin(a) + p.y * cos(a)); }
// uv: which part this is (tens) and how high its joint is; and where the joint is along or across the body. Part 1 = wing, 2 = leg, 3 = head and neck, 4 = tail.
// The pose of a bird: aux = {wing raised, wing closed, wing curved, wing twisted}, colour = {legs and neck in flight, head turned, head raised, tail spread + 2 x raised}
void birdPose(VI v, inout float3 p, inout float3 n) {
  float part = round(v.uv.x * 0.1), y0 = v.uv.x - part * 10; float3 q = v.ex.xyz;
  if (part == 1) { float f = v.aux.y, s = v.uv.y < 0 ? -1 : 1, z0 = abs(v.uv.y); p.xz = swing(p.xz, q.xz, v.ex.w, f); p.y = lerp(p.y, q.y, f); n.xz = spin(n.xz, v.ex.w * f);
    float z = p.z * s - z0, y = p.y - y0 + p.x * v.aux.w * max(z, 0), a = v.aux.x + v.aux.z * z * 0.5; p.y = y0 + y * cos(a) + z * sin(a); p.z = s * (z0 + z * cos(a) - y * sin(a));
    a += v.aux.z * z * 0.5; float nz = n.z * s; n = float3(n.x, n.y * cos(a) + nz * sin(a), s * (nz * cos(a) - n.y * sin(a))); }
  else if (part == 2) { float f = v.ic.r; p.xy = swing(p.xy, q.xy, v.ex.w, f); p.z = lerp(p.z, q.z, f); n.xy = spin(n.xy, v.ex.w * f);
    // wings closed: aux.w is a walking stride
    if (v.aux.y > 0.9) { float a = v.aux.w * (v.p.z < 0 ? -1 : 1); float2 o = float2(v.uv.y, y0); p.xy = spin(p.xy - o, a) + o; n.xy = spin(n.xy, a); } }
  else if (part == 3) { float k = round(v.uv.y * 0.1), w = k * 0.01, f = v.ic.r; float3 o = float3(v.uv.y - k * 10, y0, 0); p.xy = swing(p.xy, q.xy, v.ex.w, f);
    n.xy = spin(n.xy, v.ex.w * f);
    p -= o; p.xy = spin(p.xy, v.ic.b * w); n.xy = spin(n.xy, v.ic.b * w); p.xz = spin(p.xz, v.ic.g * w); n.xz = spin(n.xz, v.ic.g * w); p += o; }
  else if (part == 4) { float up = floor(v.ic.a * 0.5), f = v.ic.a - 2 * up; float2 o = float2(v.uv.y, y0); p.xz = swing(p.xz, q.xz, v.ex.w, f); p.y = lerp(p.y, q.y, f);
    n.xz = spin(n.xz, v.ex.w * f); p.xy = spin(p.xy - o, -up * 0.01) + o; n.xy = spin(n.xy, -up * 0.01); }
}
// The pose of an insect: aux = {front wings raised, swept back, pitched, legs drawn in (above 1: lantern lit)}, colour = the same three for the hind wings, and the smear of
// a beat too fast to see (or, below 0, how far the hind wings are pleated shut). uv.x = part x 10 + 1 + sheen x 8; ex.xyz = the wing's hinge, or the drawn-in leg.
void insectPose(VI v, inout float3 p, inout float3 n) {
  float part = floor(v.uv.x * 0.1 + 0.01); if (part == 4) p = lerp(p, v.ex.xyz, saturate(v.aux.w)); if (part != 1 && part != 2) return;
  float3 a = part == 1 ? v.aux.xyz : v.ic.rgb, d = p - v.ex.xyz; float s = v.ex.z < 0 ? -1 : 1; d.z *= s; n.z *= s;
    if (part == 2 && v.ic.a < 0) d.xz *= float2(1 + v.ic.a, 1 + v.ic.a * 0.62);
  a.x += max(v.ic.a, 0) * v.uv.y; d.xy = spin(d.xy, a.z); n.xy = spin(n.xy, a.z); d.xz = spin(d.xz, a.y); n.xz = spin(n.xz, a.y);
  if (a.y > 1.3 && v.ic.a < 0 && v.ic.a > -0.5) { d.xy = spin(d.xy, -v.ic.a); n.xy = spin(n.xy, -v.ic.a); }   // a cicada's long wings slope down along its back like a roof
  d.zy = spin(d.zy, a.x); n.zy = spin(n.zy, a.x);
  d.z *= s; n.z *= s; p = v.ex.xyz + d;
}
float3 worldPos(VI v, out float3 N, out float3 bark) {
  float3 p = v.p, n = v.n, w; bark = 0; if (lod.y > 0) p += v.ex.xyz * slid(v);
  if (misc.w == 1) { float L = misc2.z, u = clamp(0.5 - p.x / L, 0, 1.4); p.z += v.aux.y * L * 0.16 * u * u * sin(v.aux.x - u * 5.5); }
  else if (misc.w == 2 && v.ex.x > 0.001) { float a = v.aux.x; p.y = v.p.y * cos(a) + abs(v.p.z) * sin(a); p.z = sign(v.p.z) * abs(v.p.z) * cos(a); }
  else if (misc.w == 5) birdPose(v, p, n);
  else if (misc.w == 6) insectPose(v, p, n);
  else if (misc.w == 3) p.z = sin(p.x * 5 - camPos.w * 6) * 0.08 * p.x;   // flag cloth
  else if (misc.w == 4 && v.ex.z > 0) {   // a grass plant: how full its crown is (aux.x) and how much of it is in flower (aux.y) say which blades and stalks are there
    float4 h = plantHash(v); float3 root = float3(v.ex.x, 0, v.ex.y); bool stalk = v.ex.w > 0.25;
    if (h.x > (stalk ? v.aux.y : v.aux.x)) p = root; else {   // and each is its own length, leans its own way and stands turned by its own angle
      float3 q = (p - root) * (stalk ? lerp(0.8, 1.15, h.y) : lerp(0.55, 1.3, h.y)); float a = h.w * 6.2832;
      q.xz += float2(cos(a), sin(a)) * q.y * min(q.y, 0.6) * (stalk ? 0.12 : 0.4) * frac(h.y * 13.7); p = root + q; }
    float tu = (h.z - 0.5) * 2.4, co = cos(tu), si = sin(tu); p.xz = float2(p.x * co - p.z * si, p.x * si + p.z * co); n.xz = float2(n.x * co - n.z * si, n.x * si + n.z * co); }
  float3 c0 = float3(v.m0.x, v.m1.x, v.m2.x), c1 = float3(v.m0.y, v.m1.y, v.m2.y), c2 = float3(v.m0.z, v.m1.z, v.m2.z);
  if (misc.z == 5) w = limbPos(v, N, bark); else {
    n /= max(float3(dot(c0, c0), dot(c1, c1), dot(c2, c2)), 1e-12); N = normalize(c0 * n.x + c1 * n.y + c2 * n.z);
    w = float3(dot(v.m0, float4(p, 1)), dot(v.m1, float4(p, 1)), dot(v.m2, float4(p, 1))); }
  if (lod.y > 0) { float dI = away(v); if (dI < lod.x || dI >= lod.y) return float3(0, -9999, 0); }   // another shape draws this one
  // 4 = leaves, 5 = wood carried by a bending branch, 7 = wood that rides on one point of a branch: both ends of the branch have moved, and this point lies between them
  if (misc.z >= 4 && misc.z < 8 && misc.z != 6) {   // 8 = dead leaves lying on the ground: no branch carries them
    float4 A = flex.Load(int(v.aux.x) * 2), B = flex.Load(int(v.aux.x) * 2 + 1); if (B.w > 0.5) return float3(0, -9999, 0);   // broken off
    w += lerp(A.xyz, B.xyz, misc.z == 5 ? bark.z : v.aux.y);
  }
  if (push.w > 0 && (misc.z == 1 || misc.z == 2 || misc.z == 4)) {   // pushed aside by a body moving through it
    float3 off = w - push.xyz; float d = length(off), give = misc.z == 1 ? saturate(v.p.y * 1.2) : 1; float r = push.w + (misc.z == 1 ? 0.15 : 0.3);
    if (d < r) { off.y = misc.z == 1 ? max(off.y, 0) * 0.3 : off.y * 0.6; w += normalize(off + 1e-4) * (r - d) * give * 0.85; if (misc.z == 1) w.y -= (r - d) * give * 0.5; } }
  if (fade.x < 1e8) { float d = length(w - camPos.xyz), k = saturate((fade.x - d) / fade.y); w = lerp(float3(v.m0.w, v.m1.w, v.m2.w), w, k); }
  float speed = length(wind.xz);
  // the nearest leaves each bend, fold and flutter on their own stalk; fades out before the next level
  if (v.uv.x >= 4096 && (misc.z == 2 || misc.z == 4) && (lod.y <= 0 || lod.x <= 0)) {
    float k = floor((v.uv.x - 4096) * 0.5), id = fmod(k, 64), L = (k - id) / 64 * 0.005 * length(c1) * (lod.y > 0 ? 1 - slid(v) : 1);
    float x = (v.uv.x - 4096 - 2 * k) * 2 - 1, y = v.uv.y, t = camPos.w; float2 b = float2(v.m0.w, v.m2.w) * 40 + id * float2(13.7, 29.3);
    float4 h = float4(h21(b), h21(b + float2(57.25, 11.5)), h21(b + float2(-23.75, 91.125)), h21(b + float2(131.5, -47.375)));
    float u = min(speed, 16) * 0.5 * (0.45 + 0.95 * vn((w.xz - (counts.z == 5 ? wind.xz * t : blown.xz)) * 0.05)), go = saturate((u - 0.6) / 3), press = u * u / (u * u + 40);
    float tw = go * 0.6 * sin(t * 6.2832 * (5 + 2 * h.x) + h.y * 6.2832) * (0.6 + 0.4 * sin(t * 1.7 + h.z * 6.2832));
    float bob = (0.03 + 0.12 * go) * sin(t * (5 + 6 * h.z) + h.w * 6.2832), fold = 0.08 + 0.45 * h.x * h.x + 0.35 * press;
    float3 sd = normalize(cross(N, float3(h.y - 0.5, 0.35, h.z - 0.5)) + 1e-4);
    w += N * L * (y * bob + 0.22 * x * tw * y + 0.22 * x * x * fold); w.y -= L * y * y * 0.3 * h.w;
    if (speed > 0.01) w += float3(wind.x, 0, wind.z) / speed * L * y * y * 0.5 * press;
    N = normalize(N + sd * (tw * 0.5 + x * fold * 0.6)); }
  if (misc.z > 0 && misc.z != 5 && misc.z < 7 && speed > 0.01) {   // 1 = rooted at local y 0, 2 and 4 = a mass of leaves, 3 = long frond, 6 = a whole distant tree
    float t = camPos.w, s = min(speed, 16); float2 dir = wind.xz / speed, gp = (w.xz - (counts.z == 5 ? wind.xz * t : blown.xz)) * 0.05;
    float gust = 0.45 + 0.95 * vn(gp) + 0.4 * vn(gp * 3.1), bend = misc.z == 1 ? v.p.y * v.p.y * length(c1) * 0.075 : misc.z == 3 ? v.p.y * v.p.y * 0.0085 : misc.z == 6
      ? p.y * p.y * 0.00007 * saturate(away(v) / 75 - 1) : 0;   // a far tree leans with the wind only where no near, simulated tree stands beside it to disagree
    // twigs stay on their branch
    float ph = w.x * 1.9 + w.z * 2.3 + w.y * 1.3, amp = misc.z == 6 ? 0.05 : misc.z >= 2 && misc.z != 3 ? (0.035 + 0.5 * dot(p,
      p) * 0.05) * (misc.z == 4 ? saturate(length(p - float3(0, -0.55, 0)) * 1.6) : 1) : bend * 0.6;
    w.xz += dir * bend * s * gust; w.y -= bend * s * gust * (misc.z == 1 ? 0.25 : 0.1);
    // a plant swings at the rate its own stiffness and weight give it, whatever the wind: more wind swings it further, not faster.
    // Gusts keep nudging it, so the swing swells, dies and shifts
    float quick = (misc.z == 6 ? 2.2 : misc.z == 3 ? 4.5 : 7) * (0.75 + 0.5 * h21(float2(v.m0.w, v.m2.w))), shake = min(1.6, 0.18 + s * 0.11) * gust * amp;
    float3 a = t * quick * float3(1, 1.13, 0.91) + ph * float3(1, 1.7, 0.8), swing3 = 0.6 * sin(a) + 0.5 * sin(a * 1.27 + 2.1) + 0.4 * sin(a * 0.71 + 4.4);
    if (counts.z == 5) { quick = 2.4 + s * 0.55; swing3 = float3(sin(t * quick + ph), sin(t * quick * 1.31 + ph * 1.7), cos(t * quick * 0.87 + ph * 0.8)); }
    w += swing3 * float3(1, 0.7, 1) * shake;
  }
  return w;
}
VO VS_Mesh(VI v) {
  VO o; float3 bark; o.wp = worldPos(v, o.n, bark); o.rp = o.wp - camPos.xyz; o.k = misc2.w > 0.5 ? v.ex : float4(v.aux.zw, v.p.y, v.ex.w > 1.5 ? 1 : 0);
  o.pos = mul(viewProj, float4(o.wp, 1)); o.uv = plainUV(v.uv) * uvs.xy;
    o.c = (v.ex.w > 1.5 || misc.w > 4.5 ? 1 : v.ic.rgb) * (misc2.y > 0 ? v.c : 1); if (lod.y > 0 && v.ex.w < 1.5) o.c *= 1 + v.ex.w * slid(v);   // and its colour slides too
  if (misc.w == 4 && v.ex.z > 0) { float4 h = plantHash(v); float lum = dot(o.c, float3(0.3, 0.55, 0.15));   // a cured blade is straw; every blade its own shade
    if (v.ex.w < 0.25 && v.ex.w * 5 + (h.z - 0.5) * 0.35 > 1 - v.aux.z) o.c = lerp(o.c, float3(1.5, 1.15, 0.5) * lum, 0.85);   /* from the old leaves inwards */
    o.c *= 0.82 + 0.36 * h.w; }
  float3 sz = float3(length(float3(v.m0.x, v.m1.x, v.m2.x)), length(float3(v.m0.y, v.m1.y, v.m2.y)), length(float3(v.m0.z, v.m1.z, v.m2.z))); o.lp = v.p * sz;
    o.ln = v.n / max(sz, 1e-4);
  if (rel.x > 0 && rel.w > 0.5) o.uv = barkUV(v.uv, sz.x, sz.y);
  // the foot of a tree is damp: k.w says how near the ground this is, for the moss and the soil splashed up it
  if (misc.z == 5) { o.uv = bark.xy; o.lp = float3(v.p.x * sz.x, (bark.z - 0.5) * sz.y, v.p.z * sz.x); o.ln = v.n / max(sz.xyx, 1e-4);
    o.k.w = v.ic.a < -1500 ? 0.55 : v.ic.a < -500 ? exp(-bark.z * sz.y / 0.9) : 0; }
  // light shines through a leaf from either side, so its own shadow must not fall on it whichever way it faces
  float3 off = prm.y == 1 && misc.z != 8 && counts.z != 3 ? sunDir.xyz : o.n;
  float3 sp = o.wp + off * 0.045; o.s0 = mul(shadowM[0], float4(sp, 1)).xyz; o.s1 = mul(shadowM[1], float4(o.wp + off * 0.22, 1)).xyz; return o;
}
struct DO { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
DO VS_Depth(VI v) { DO o; float3 n, b; o.pos = mul(viewProj, float4(worldPos(v, n, b), 1)); o.uv = plainUV(v.uv) * uvs.xy; return o; }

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
  // the ribs of a leaf stand a fraction of a millimetre proud: too little to see round, and searching for it only made speckles
  float near_ = layer == 7 && counts.z != 3 ? 0 : saturate(2 - dist / (4 + depth * 130)); float2 at = uv; float3 V = normalize(camPos.xyz - wp);
    float nv = max(dot(V, N), 0.2), h = 1;
  if (near_ > 0 && air.w > 0.5) {   // follow the line of sight down into the surface until it meets it
    float3 slide = -(V - N * dot(V, N)) / nv * depth * near_; float2 way = float2(dot(gu, slide), dot(gv, slide)); int n = (int)lerp(26, 9, nv); float prev = 0, gap0 = 0;
    for (int k = 0; k <= n; k++) { float t = (float)k / n; h = reliefT.SampleGrad(sRep, float3(uv + way * t, layer), da, db).b; float gap = h - (1 - t); if (gap >= 0) {
      float m = k ? gap0 / (gap0 - gap + 1e-5) : 0; at = uv + way * lerp(prev, t, saturate(m)); break; } gap0 = gap; prev = t; at = uv + way * t; }
  }
  float4 s = reliefT.SampleGrad(sRep, float3(at, layer), da, db); Cut c; c.h = s.b; c.cav = s.a; float2 slope = (s.rg * 2 - 1) * 48;
    float3 g = depth * (slope.x * gu + slope.y * gv); float close = layer == 7 && counts.z != 3 ? 0 : saturate(1.6 - dist * 0.8);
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
static float3 ember = 0;   // light a firefly makes itself
static float plume = 0;    // feathers are thin and pale at the root: light comes through a wing or a tail, and is passed on between feathers
static float underD = 0;   // how deep under water this point is
// Ripples are weak lenses. A ray that enters where the surface leans by s lands a quarter of the depth times s further on (Snell, small angles), so the light on the bed is as
// much brighter as the patch it came from has shrunk: one over the determinant of that shift. The deeper, the longer the waves that still focus.
float caustic(float2 p, float depth) {
  float k = 0.25 * depth, lod = clamp(log2(depth * 7), 0, 5), e = 0.035 * exp2(lod) / FINE_M * 0.5; float2 q = p / FINE_M;
  for (int j = 0; j < 2; j++) q = p / FINE_M + k * fineT.SampleLevel(sRep, q, lod).yz / FINE_M;
  float2 dx = (fineT.SampleLevel(sRep, q + float2(e, 0), lod).yz - fineT.SampleLevel(sRep, q - float2(e, 0), lod).yz) / (2 * e * FINE_M),
    dz = (fineT.SampleLevel(sRep, q + float2(0, e), lod).yz - fineT.SampleLevel(sRep, q - float2(0, e), lod).yz) / (2 * e * FINE_M);
  float det = (1 - k * dx.x) * (1 - k * dz.y) - k * k * dx.y * dz.x; return min(1 / max(abs(det), 0.2), 4) * 0.8;
}
#ifdef PHOTO
float4 light(float3 d, float alpha, float3 N, float rough, float metal, float through, VO i);   // in photo.hlsl: writes the surface down, to be lit once per pixel
float sunSeen(float3 wp, float3 N, float noise);
#else
float4 light(float3 d, float alpha, float3 N, float rough, float metal, float through, VO i) {
  if (underD <= 0 && sigma.w > -1e3 && i.wp.y < sigma.w - 0.03 && length(i.wp.xz - camPos.xz) < 90) underD = sigma.w - i.wp.y;
  float3 Vd = normalize(camPos.xyz - i.wp), L = sunDir.xyz, Hd = normalize(L + Vd), diff = d * (1 - metal), spec = lerp(0.04, d, metal);
  float nl = saturate(dot(N, L)), nv = saturate(dot(N, Vd)), nh = saturate(dot(N, Hd)), lh = saturate(dot(L, Hd)), day = counts.y > 0 ? daylight(i.wp) : 1;
  float3 lightC = sunCol.rgb * shadowAt(i.s0, i.s1) * cloudShadow(i.wp) * day * selfShadow; float3 skyIn = 1;
  if (underD > 0) { lightC *= exp(-sigma.xyz * underD / max(L.y, 0.25)) * caustic(i.wp.xz + L.xz / max(L.y, 0.35) * underD * 0.7, underD);
    skyIn = exp(-sigma.xyz * underD * 1.4); }
  float a = rough * rough, a2 = a * a;
  spec *= underD > 0 ? 0.09 : 1;   /* a wet stone hardly shines under water: the step from water to stone is a tenth of the step from air */
    float3 F = (1 - spec) * exp2((-5.55473 * lh - 6.98316) * lh) + spec;
  float vis = 0.5 / max(nl * sqrt(a2 + (1 - a2) * nv * nv) + nv * sqrt(a2 + (1 - a2) * nl * nl), 1e-6), den = nh * nh * (a2 - 1) + 1, D = a2 / (PI * den * den);
  float3 col = nl * lightC * (diff + PI * F * min(vis * D, 8)) + lerp(hemiGnd.rgb, hemiSky.rgb, 0.5 * N.y + 0.5) * diff * day * hollow * skyIn + emissive.rgb;
  // sunlight coming through a leaf
  if (through > 0) col += lightC * diff * float3(1.15, 1.25, 0.45) * through * (saturate(dot(-N, L)) * 0.75 + 0.5 * pow(saturate(dot(-Vd, L)), 4));
  col += ember; if (plume > 0) col += (lightC * saturate(dot(-N, L)) * 0.45 + hemiSky.rgb * day * 0.30) * diff * plume;
  if (counts.x > 0) col += lampLight(i.wp, N) * diff * hollow;
  // light scattered about inside the crown
  if (through <= 0) col += hemiSky.rgb * pow(1 - nv, 5) * pow(1 - rough, 2) * 0.6 * day; else col += diff * hemiSky.rgb * 0.55 * day * hollow;
  return float4(finish(col, i.wp, misc.y > 0), alpha);
}
#endif
float snowOn(float3 wp, float3 N, float cover) { return cover <= 0 ? 0 : saturate((N.y - 0.95 + cover * 1.15 + (vn(wp.xz * 1.7) - 0.5) * 0.35) * 5) * saturate(cover * 3); }
static const float3 SNOW = float3(0.80, 0.85, 0.92);
// Wind packs snow into the lee of every rise and strips the crests, and it slides off what is steep: a snowfield is blue-grey hollows, bright backs and bare rock.
float drifted(float3 wp, float3 N) { return smoothstep(0.60, 0.80, N.y + (fb(wp.xz * 0.06 + wp.y * 0.03) - 0.5) * 0.45); }
float4 natural(VO i, bool front) {   // leaves, bark and rock: they get wet, carry snow and let light through
  float3 d = color.rgb * i.c, N = normalize(i.n); if (prm.z > 0) d *= toLinear(map.Sample(sRep, i.uv).rgb); if (uvs.w > 0 && !front) N = -N;
  float rough = emissive.w, through = 0, dist = length(camPos.xyz - i.wp), wet = air.x; float3 rp = slopeAt(i), wa = ddx(rp), wb = ddy(rp), la = ddx(i.lp), lb = ddy(i.lp);
    float2 ua = ddx(i.uv), ub = ddy(i.uv); float3 N1 = N;
  // A blade of grass has no net of veins: fine ribs run along it. It is thin, so it is nearly as bright from behind as from the front.
  if (rel.x > 0 && misc.w != 4 && dist < (prm.y == 1 ? 26 : 70)) { float layer = prm.y == 2 ? barkLayer(i.k.x) : rel.x - 1;
    // finer bark on thin limbs is shallower too
    Cut c; if (prm.y == 3 || (prm.y == 2 && misc.z != 5 && rel.w < 0.5)) c = carveAround(layer, i.lp, i.ln, la, lb, wa, wb, i.wp, N, rel.y, rel.z, dist); else {
      float tight = (length(ua) + length(ub)) / max(length(wa) + length(wb), 1e-6); c = carve(layer, i.uv, ua, ub, wa, wb, i.wp, N, prm.y == 1 ? rel.z * min(1, 7 /
      max(tight, 1e-4)) : rel.z * min(1, rel.y * 1.4 / max(tight, 1e-4)), dist, true); }   /* where a leaf narrows its ribs run together and sink */
    float k = saturate(2 - dist / (prm.y == 1 ? 13 : 35)) * (layer == 13 ? 0.45 : 1); N = normalize(lerp(N, c.N, k));   // thin bark is shallow
    // light that reaches the eye through a leaf was not stopped by the ribs on the side we see: only light falling on this side is
    if (prm.y == 1 && counts.z != 3) selfShadow = lerp(1, selfShadow, saturate(dot(N1, sunDir.xyz) * 3));
    selfShadow = lerp(1, selfShadow, k); hollow = lerp(1, hollow, prm.y == 1 ? k * 0.4 : k);
    // the veins of a leaf are paler
    d *= lerp(1, prm.y == 1 ? 0.78 + 0.42 * c.h : (0.42 + 0.85 * c.h) * (0.55 + 0.6 * c.cav), k);
      if (prm.y == 1 && misc.z != 8) d = lerp(d, d * float3(1.9, 1.55, 1.1), smoothstep(0.42, 0.2, c.h) * k);
    if (prm.y == 2 && i.k.x > 3.5) {   // birch: pores drawn out sideways as the trunk grew, and black where the white skin has split
      float pore = vn(i.uv * float2(11, 95) / rel.y), split = vn(i.uv * float2(2.6, 5.5) / rel.y + 7) * 0.75 + vn(i.uv * float2(13, 21) / rel.y) * 0.25;
      d *= lerp(1, 0.22, smoothstep(0.76, 0.84, pore) * saturate(2 - dist / 9)); d = lerp(d, float3(0.035, 0.03, 0.027), smoothstep(0.70, 0.78, split)); }
    if (prm.y == 2 && i.k.x > 0.5 && i.k.x < 1.5) {   // smooth tropical bark carries crusts of pale lichen
      float3 f = N1 * N1, wp = i.wp * 2.7; wp += (float3(vn(wp.yz * 3.7 + 9), vn(wp.zx * 3.7 + 21), vn(wp.xy * 3.7 + 33)) - 0.5) * 0.5;   /* rounded, ragged crusts */
      // in patches that sit on the bark whichever way it faces, not in stripes across the world
      wp = float3(wp.x * 0.8 + wp.y * 0.6, wp.y * 0.8 - wp.x * 0.6 + wp.z * 0.5, wp.z * 0.86 - wp.y * 0.4);
      float lich = (vn(wp.zy) * f.x + vn(wp.xz) * f.y + vn(wp.xy) * f.z) * 0.7 + (vn(wp.zy * 6.3) * f.x + vn(wp.xz * 6.3) * f.y + vn(wp.xy * 6.3) * f.z) * 0.22
        + (vn(wp.zy * 23) * f.x + vn(wp.xz * 23) * f.y + vn(wp.xy * 23) * f.z) * 0.08;
        d = lerp(d, float3(0.17, 0.19, 0.155) * (0.8 + 0.4 * c.h), smoothstep(0.62, 0.76, lich) * 0.42); }
  }
  // the wood of a distant tree is in one mesh with its leaves (k.w marks it): it is shaded as the bark it is, as it will be once the tree is drawn limb by limb
  if (prm.y == 1 && !(misc.z == 6 && i.k.w > 0.5)) { through = misc.z == 8 ? 0 : 0.75; rough = lerp(0.82, 0.35, wet);
    if (misc.z == 8) d *= 1 - 0.42 * wet;   /* a dead leaf on the ground has only ground behind it, so no light comes through; soaked, it darkens like the soil */
    d *= 0.9 + 0.2 * vn(i.wp.xz * 2.3 + i.wp.y);
    float far_ = smoothstep(26, 60, dist) * 0.8; if (misc.z == 6) far_ = max(far_, smoothstep(60, 130, dist));
    // from afar single leaves merge, but not the light and shade between them
    if (far_ > 0) { float c = dist > 160 ? 0.55 : 1.3; float2 a = (i.wp.xz + i.wp.y * float2(0.7, -0.4)) * c, b = (i.wp.zy + i.wp.x * 0.3) * c * 2.3;
      float n1 = vn(a), n2 = vn(b), n3 = vn(a * 3.1 + 5); d *= lerp(1, 0.28 + 1.0 * n1 * n2 * 2 + 0.35 * n3, far_);
      N = normalize(N + float3(n2 - 0.5, (n3 - 0.5) * 0.6, n1 - 0.5) * 1.5 * far_); } }
  else {
    float2 q = prm.y != 3 ? float2(atan2(N.z, N.x) * 1.6, i.wp.y * 0.9) : i.wp.xz + i.wp.y * 0.7;
      float moss = smoothstep(0.52, 0.72, fb(q * 1.3 + 3)) * saturate(N.y * 0.6 + 0.55); d *= 0.82 + 0.36 * fb(q * float2(2, 1));
      d = lerp(d, float3(0.05, 0.11, 0.025), moss * 0.6);
    if (prm.y == 2) d *= 0.72 + 0.56 * vn(i.wp.xz * 0.13 + 31);   // no two stands of trees are one colour: darker where the ground is damp and the air still
    // the foot of a tree stays damp: darker, with a film of algae
    if (prm.y == 2 && misc.z == 5) { d *= 1 - 0.4 * i.k.w; d = lerp(d, float3(0.04, 0.07, 0.028), i.k.w * 0.5 * fb(q * 2.1 + 7)); }
    d *= 1 - 0.45 * wet; rough = lerp(rough, 0.45, wet);
    // water running down
    if (wet > 0.15 && dist < 25) { float run = vn(float2(q.x * 9, i.wp.y * 2.2 + camPos.w * 2.6)) * vn(float2(q.x * 21, i.wp.y * 0.8 + camPos.w * 1.2));
      rough = lerp(rough, 0.12, smoothstep(0.42, 0.6, run) * wet * saturate(air.z * 2 + 0.3)); }
  }
  float s = snowOn(i.wp, normalize(N + N1), i.k.y); d = lerp(d, SNOW, s); selfShadow = lerp(selfShadow, 1, s * 0.7); rough = lerp(rough, 0.8, s);
    return light(d, 1, N, clamp(rough, 0.08, 1), 0, through * (1 - s), i);
}
// The ground: what it is made of follows from its steepness, its climate (carried by the mesh) and the season.
// Rings on standing water where drops land: each cell of two grids is struck again and again, and each strike's ring widens and dies (C85).
float2 rainRings(float2 p, float t) { float2 o = 0;
  for (int k = 0; k < 2; k++) { float2 q = p * (k ? 8.3 : 5.7) + k * 17.5, c = floor(q); float h = h21(c * 0.125 + k * 40), age = frac(t * (1.7 + h) + h * 7);
    float2 dl = q - c - 0.5 - (float2(h21(c * 0.125 + 3.5), h21(c * 0.125 + 9.25)) - 0.5) * 0.4; float r = length(dl), e = r - age * 0.34;
    o += dl / max(r, 1e-3) * sin(e * 46) * smoothstep(0.07, 0, abs(e)) * (1 - age); }
  return o;
}
// Water running off a slope keeps to lanes that stay where they are, and moves down them. The lanes lie along one of eight headings, since a pattern turned to
// follow the slope exactly would shear wherever the slope bends. x: the lane; y: the water passing.
float2 rill(float2 p, float2 dir, float t, float slow, float bend) { float u = dot(p, float2(-dir.y, dir.x)), v = dot(p, dir);
  return float2(vn(float2(u * 2.3 + bend * 4, v * 0.1)) * 0.55 + vn(float2(u * 8.5 + 3, v * 0.3)) * 0.45, lerp(vn(float2(u * 9, v * 1.4 - t * 0.84)), vn(float2(u * 9,
    v * 1.4 - t * 0.07)), slow)); }   // 0.6 m/s and 0.05 m/s
// Soil breaks into pieces. For a point: how far it is from the nearest crack, a number that is the piece's own, and the way to the piece's middle.
float4 pieces(float2 p) { float2 n = floor(p), f = p - n, mg = 0, mr = 0; float md = 9;
  [unroll] for (int j = -1; j <= 1; j++) [unroll] for (int i = -1; i <= 1; i++) { float2 g = float2(i, j), r = g + 0.12 + 0.76 * float2(h21(n + g), h21(n + g + 57)) - f;
    float d = dot(r, r);
    if (d < md) { md = d; mr = r; mg = g; } }
  float e = 9; [unroll] for (int k = -1; k <= 1; k++) [unroll] for (int l = -1; l <= 1;
    l++) { float2 g = mg + float2(l, k), r = g + 0.12 + 0.76 * float2(h21(n + g), h21(n + g + 57)) - f;
    float2 a = r - mr; if (dot(a, a) > 1e-4) e = min(e, dot(0.5 * (mr + r), normalize(a))); }
  return float4(e, h21(n + mg + 91), mr); }
float4 PS_Ground(VO i) : SV_Target {
  float3 N0 = normalize(i.n), N = N0, d = i.c; float dist = length(camPos.xyz - i.wp), near_ = saturate(1.15 - dist / 60), t = camPos.w, wet = i.k.z, rh = 0.5;
    float2 p = i.wp.xz; float3 rp = slopeAt(i), wa = ddx(rp), wb = ddy(rp); float grassy = saturate(i.uv.x), wy = i.uv.y; if (wy > -1e3 && i.wp.y < wy - 0.02) underD = wy - i.wp.y;
  if (wy < i.wp.y - 3 && counts.z != 1) wy = -1e4;   /* between a corner that knows of water and one that does not the level runs through every number: that drew a dashed line */
  if (wy < -1e3 && i.wp.y < 1.2) wy = 0;   /* land as low as this lies at the sea */
  // The strip the water has wetted, and the bed under it. Surf climbs a sea beach; a pond or a stream wets only a narrow strip (fresh water lies above y = 1.5).
  float above = i.wp.y - wy, fresh = wy > 1.5 ? 1 : 0, bank = wy > -1e3 ? smoothstep(fresh > 0.5 ? 0.45 : 0.7, fresh > 0.5 ? 0.0 : 0.3, above) : 0;
  // The wrack line: dead leaves and sticks left by the last high water, about 0.3 m above the level, wandering and broken (research note, C67).
  float wrack = fresh * smoothstep(0.075, 0.02, abs(above - 0.27 - 0.1 * vn(p * 0.31 + 5))) * smoothstep(0.3, 0.55, vn(p * 0.17 + 23));
  float n1 = fb(p * 0.23), rock = smoothstep(0.80, 0.69, N0.y + (n1 - 0.5) * 0.16);
  // steep faces are measured along the face, or they streak
  bool alongX = abs(N0.z) > abs(N0.x); bool tilted = N0.y < 0.82; float2 face2 = tilted ? (alongX ? i.wp.xy : i.wp.zy) : p; float n2 = fb(face2 * 1.7 + 4), n3 = vn(face2 * 9);
  float dry = max(i.k.w, 0), shade = saturate(-i.k.w / 0.6);   // open, dry ground; or ground under a closed canopy, where dead leaves lie everywhere
  // The soil is the country's own (research note 2026-12-21-grass-soil-rain, C44 to C57): red clay under rainforest, rusty laterite under monsoon forest and savanna,
  // black peat in cloud forest, brown loam in temperate woods, needle humus over ash-grey sand in the taiga. The map holds its colour and which way it leans.
  float4 sm = soilMap.w > 0 ? soilT.SampleLevel(sLin, saturate((p - soilMap.xy) * soilMap.z), 0) : float4(0.34, 0.29, 0.22, 0.5); float3 soil = sm.rgb * sm.rgb;
    float lean = sm.a * 2 - 1, level = smoothstep(0.97, 0.995, N0.y + (n1 - 0.5) * 0.02);
  float clay = saturate(lean * 1.5) * level * smoothstep(0.46, 0.6, vn(p * 0.011 + 61));   // savanna flats: dark grey cracking clay (C47)
  float ash = saturate(-lean * 1.5) * smoothstep(0.55, 0.72, n2);                            // taiga: the bleached sand under the humus, where it is scuffed bare (C51)
  soil = lerp(lerp(soil, float3(0.05, 0.045, 0.04), clay), float3(0.30, 0.27, 0.22), ash * 0.7);
  float beach = smoothstep(2.9, 2.1, i.wp.y) * (1 - i.k.z) * (1 - fresh) * (1 - rock);   // clean sand the sea and the wind have sorted: no soil lies on it
  float bare = smoothstep(0.50, 0.68, n1 + dry * 0.3 - shade * 0.12) * (1 - rock) * (1 - 0.7 * grassy) * (1 - beach); d = lerp(d, soil * (0.8 + 0.5 * n2), bare * 0.62);
    d *= lerp(1, 0.62 + 0.5 * n2 + 0.28 * n3, lerp(0.5, 1, near_) * (1 - 0.75 * beach));
  if (dist < 22) {   // litter: crumbs of soil, bits of dead leaf and pebbles
    float k = saturate(1.3 - dist / 17) * (1 - rock), g4 = vn(p * 46), g5 = vn(p * 19 + 7), leafy = smoothstep(0.66, 0.74, g5) * smoothstep(0.35, 0.6, n2);
      d *= lerp(1, 0.68 + 0.62 * g4, k * (1 - 0.7 * beach)); d = lerp(d, float3(0.17, 0.10, 0.045) * (0.6 + 0.8 * g4), leafy * k * 0.75 * (1 - dry) * (1 - beach)); }
  if (rock > 0) {   // layered stone, darker in its cracks
    float strata = vn(float2(i.wp.y * 1.3 + n1 * 3, 2.5)) * 0.5 + vn(float2(i.wp.y * 5 + n2, 7)) * 0.25, face = fb(float2(dot(p, float2(0.8, 0.6)) * 0.9, i.wp.y * 1.4));
      float3 st = lerp(float3(0.17, 0.155, 0.135), float3(0.34, 0.32, 0.285), strata + face * 0.45);
      st *= 0.6 + 0.8 * smoothstep(0.2, 0.5, fb(float2(dot(p, float2(0.6, -0.8)) * 2.6, i.wp.y * 2.2)));
    d = lerp(d, lerp(st, float3(0.07, 0.11, 0.035), smoothstep(0.55, 0.75, n1) * saturate(N0.y * 1.6 - 0.4) * 0.7), rock);
  }
  float cover = smoothstep(2.0, -3.5, i.k.x + i.k.y * air.y), s = snowOn(i.wp, N0, cover) * (wy > -1e3 ? smoothstep(-0.02, 0.16, above) : 1);   /* none lies under water */
  float thatch = 0; if (dist < 80) {   // what lies here, and how deep it goes: stone, snow, sand, leaf litter or bare crumbs of earth
    float sandy = smoothstep(2.9, 2.1, i.wp.y) * (1 - i.k.z), leafy = smoothstep(0.42, 0.58, n2 + 0.5 * shade) * (1 - bare) * (1 - dry), pick = h21(floor(i.pos.xy)) * 0.3 - 0.15;
      float layer = 3, tiles = 2.4, deep = 0.02;
    // Dry sand is blown into low ripples, but only where the wind reaches it and nobody has trodden: in patches. What the waves have washed is packed flat.
    float blown = smoothstep(0.42, 0.62, vn(p * 0.13 + 71) * 0.7 + 0.3 * vn(p * 0.6)) * smoothstep(0.5, 1.1, above);
    // Fresh water sorts its bank: washed gravel only where the ripples break, at the waterline; fine silt on the bed below; mud, then the wrack line, above.
    // Sheltered water sorts little: gravel shows only in patches of the margin, and the rest is mud, soaked and smooth, with few dead leaves left lying on it:
    // the leaf litter of the forest floor stops short of the water, and what the water lifts it leaves along the wrack line.
    float mud = fresh * smoothstep(0.15, 0.04, above) * (0.75 + 0.5 * n2) * (1 - rock);
    float washed = fresh * smoothstep(0.06, 0.0, above) * smoothstep(-0.35, -0.1, above) * smoothstep(0.52, 0.66, vn(p * 0.09 + 41));
    if (washed + pick > 0.6 && rock < 0.5) { layer = 16; tiles = 0.9; deep = 0.045; } else if (fresh > 0.5 && above < -0.2 && rock < 0.5) {
      /* waves only ripple the bed they reach, and only where it is sand; below that lie mud and sunken leaves */
      float calm_ = above + 0.9 + 1.2 * (vn(p * 0.21 + 13) - 0.5) + pick; layer = calm_ > 0 ? 5 : vn(p * 0.5 + 27) + pick > 0.6 ? 4 : 3;
      tiles = layer == 5 ? 0.55 : layer == 4 ? 1.1 : 2.4; deep = layer == 5 ? 0.02 : 0.012; }
    else if (wrack + pick > 0.5 && rock < 0.5) { layer = 4; tiles = 0.75; deep = 0.05; } else if (mud + pick > 0.55) { layer = 3; tiles = 2.4; deep = 0.008; }
    else if (grassy - pick > 0.45 && s < 0.5 && rock < 0.5) { layer = 15; tiles = 1.7; deep = 0.012; }
    else if (rock + pick > 0.5) { layer = 2; tiles = 0.34; deep = 0.16; } else if (s + pick > 0.5) { layer = 6; tiles = 0.42; deep = 0.075; } else if (sandy + pick > 0.5) {
      layer = 5;
      tiles = 0.55; deep = lerp(0.03, 0.002 + 0.014 * blown, beach); } else if (leafy + pick > 0.5) { layer = 4; tiles = 1.35; deep = 0.01; }
    float2 gx = wa.xz, gy = wb.xz, uv = p; if (tilted) { uv = face2; gx = alongX ? wa.xy : wa.zy; gy = alongX ? wb.xy : wb.zy; }
    Cut c = carve(layer, uv * tiles, gx * tiles, gy * tiles, wa, wb, i.wp, N0, deep, dist, true); float k = saturate(2 - dist / 40); N = normalize(lerp(N0, c.N, k));
      selfShadow = lerp(1, selfShadow, k); hollow = lerp(1, hollow, layer == 15 ? k * 0.45 : k);
    d *= lerp(1, layer == 6 ? 1 : layer == 15 ? 0.85 + 0.3 * c.h : (0.5 + 0.75 * c.h) * (0.6 + 0.55 * c.cav), k * (layer == 5 ? 1 - beach * (0.9 - 0.45 * blown) : 1));
    rh = lerp(0.5, c.h, k);
    // Under grass the ground is not green. Between the tufts lie soil and the straw of old blades: most of the area, even in a sward that looks closed from the
    // side (C36). Looking down you see it; looking along the ground the blades hide it.
    if (layer == 15) { float down_ = saturate(dot(normalize(camPos.xyz - i.wp), N0) * 1.6);
      thatch = saturate(smoothstep(0.35, 0.7, c.h) * (0.45 + 0.4 * dry + 0.3 * vn(p * 2.3 + 17))) * smoothstep(0.38 - 0.3 * grassy, 0.62 - 0.25 * grassy,
        vn(p * 0.8 + 5) * 0.55 + n1 * 0.6);
      d = lerp(d, lerp(soil * (0.55 + 0.5 * c.h), float3(0.20, 0.16, 0.085) * (0.5 + 0.7 * c.h), thatch) * (0.75 + 0.5 * n2), (0.3 + 0.5 * down_) * k); }
    if (layer == 16) d = lerp(d, lerp(float3(0.09, 0.08, 0.065), float3(0.30, 0.28, 0.24), c.h) * (0.6 + 0.8 * n3), 0.75 * k);   // gravel and pebbles
    // The old litter is pressed flat, a leaf or two deep (the loose leaves on top of it are real ones, drawn apart). Dead leaves are not one colour:
    // bleached, tan or red-brown, darker where they have rotted, and each leaf its own shade, which its height in the pile tells apart.
    if (layer == 4) { float lf = 0.3 * vn(uv * 13 + 3) + 0.7 * (0.5 + 0.5 * sin(c.h * 23 + 1));
      float3 top = lerp(lerp(float3(0.25, 0.19, 0.10), float3(0.19, 0.12, 0.055), smoothstep(0.15, 0.4, lf)), float3(0.12, 0.06, 0.03), smoothstep(0.55, 0.8, lf));
      d = lerp(d, lerp(float3(0.07, 0.046, 0.026), top, c.h) * (0.55 + 0.9 * n2), (0.7 + 0.15 * shade) * k); }
  }
  // The soil itself (research notes 2026-12-21-grass-soil-rain and -tree-forms-bark-soil). Roots and worms bind loam into crumbs a few millimetres across, and those
  // into clods; clay shrinks as it dries and cracks into plates, whose cracks close again when it is wetted; sand has no pieces, only grains.
  float open_ = (1 - rock) * (1 - s) * (1 - thatch * 0.85) * (1 - shade * 0.75) * (1 - 0.55 * grassy) * (1 - bank) * smoothstep(2.1, 2.9, i.wp.y);
  if (dist < 26 && open_ > 0.03) { float nearS = saturate(2 - dist / 13), fine = saturate(2 - dist / 5), sand = saturate(-lean * 1.5), dry_ = saturate(1.15 - wet - air.x * 1.3);
    float2 pw = p + (float2(vn(p * 3.1), vn(p * 3.1 + 19)) - 0.5) * 0.16; float3 pit = 0;
    if (clay > 0.04) { float4 a = pieces(pw * 3.6), b = pieces(pw * 11 + 5);
      float gape = 0.075 * dry_ * clay, crack = smoothstep(gape + 0.02, gape * 0.35, a.x) * saturate(gape * 40);
      float hair = smoothstep(0.05, 0.015, b.x) * 0.45 * dry_; pit.x = max(crack, hair) * clay; float curl = smoothstep(0.32, 0.05, a.x) * dry_;
          /* a drying plate curls up at its rim */
      N = normalize(N + float3(-a.z, 0, -a.w) * (0.18 * curl) * clay * nearS); d *= lerp(1, (0.86 + 0.28 * a.y) * (1 + 0.18 * curl), clay * open_ * nearS); }
    float loam = (1 - clay) * (1 - 0.8 * sand);
    if (loam > 0.04) { float4 a = pieces(pw * 13), b = fine > 0 ? pieces(pw * 52 + 7) : 0.3;
      float worked = smoothstep(0.42, 0.62, vn(p * 0.9 + 71) * 0.6 + n1 * 0.4), big = worked * loam;
      N = normalize(N + (float3(-a.z, 0, -a.w) * 0.75 * big + float3(-b.z, 0, -b.w) * 0.6 * fine * loam) * nearS * open_);
      pit.y = smoothstep(0.13, 0.0, a.x) * 0.6 * big; pit.z = fine > 0 ? smoothstep(0.16, 0.0, b.x) * 0.5 * fine * loam : 0;
        d *= lerp(1, (0.8 + 0.4 * a.y) * (0.86 + 0.28 * b.y), loam * open_ * nearS); }
    float hole = saturate(max(pit.x, max(pit.y, pit.z))) * open_ * nearS; d *= 1 - 0.78 * hole; hollow *= 1 - 0.6 * hole; rh = lerp(rh, 0.1, hole); }
  // A cut bank shows the soil in its layers: dark with humus at the top, then the redder or paler subsoil, then broken rock.
  if (fresh > 0.5 && N0.y < 0.86 && dist < 70) { float up = above + (n2 - 0.5) * 0.35, cutF = smoothstep(0.86, 0.72, N0.y) * (1 - s) * smoothstep(0.05, 0.25, above);
    float3 top = soil * 0.42, sub = soil * float3(1.12, 1.0, 0.9), deepC = lerp(soil, float3(0.21, 0.185, 0.15), 0.55);
      float lay = smoothstep(0.75, 1.0, up), low = smoothstep(0.42, 0.3, up);
    d = lerp(d, lerp(lerp(sub, deepC, low), top, lay) * (0.65 + 0.7 * n3), cutF * 0.8); }
  d = lerp(d, float3(0.085, 0.06, 0.036) * (0.7 + 0.6 * n2), wrack * 0.55 * (1 - s));
  d = lerp(d, float3(0.105, 0.085, 0.062) * (0.8 + 0.4 * n3), fresh * smoothstep(0.15, 0.04, above) * smoothstep(-0.6, -0.2, above) * 0.6 * (1 - rock) * (1 - s));
  // Rain wets soil in spots that join. Damp, wet and soaked are then nearly one dark tone, and only standing water shines (C65, C71). It dries from the top:
  // the high points pale first, hollows and shade last (C70).
  float spot = dist < 30 ? vn(p * 41) * 0.6 + vn(p * 97 + 3) * 0.4 : 0.5, lvl = air.x * (4 - (air.z > 0.02 ? 0 : (rh - 0.5) * 3 - shade * 1.5));
  float rough = lerp(0.95, 0.85, rock); wet = max(max(wet, smoothstep(1 - lvl, 1.15 - lvl, spot)), bank * 0.9); d *= 1 - 0.42 * wet * (1 - s);
    d = lerp(d, d * float3(0.85, 0.95, 0.9), grassy * 0.3); rough = lerp(rough, 0.78, wet); rough = lerp(rough, 0.6, bank * 0.9);
  // the lapping edge
  if (bank > 0 && i.wp.y > wy - 0.05) { float film = smoothstep(0.25, 0.0, i.wp.y - wy) * (0.6 + 0.4 * sin(camPos.w * 0.9 + p.x * 0.7)); rough = lerp(rough, 0.08, film);
    N = normalize(lerp(N, N0, film * 0.7)); }
  // Rain on the ground (research note 2026-12-21-grass-soil-rain). Soil takes water only so fast: clay and rock hardly at all, loam slowly, sand and the forest
  // floor faster than rain falls (C100 to C104). The weather keeps that account and hands over how full the hollows stand (pond) and how much runs off (flow) on
  // each, so in one shower a clay pan stands in puddles and runs while the leaf litter beside it only darkens (C108).
  if (dist < 60 && s < 0.5 && pond.x + pond.y + flow.x + flow.y > 0.002) {
    float bareG = (1 - rock) * (1 - shade), ws = bareG * (1 - clay) * saturate(-lean * 1.5), wf = (1 - rock) * shade; float4 kind = float4(rock + bareG * clay, 0, ws, wf);
      kind.y = 1 - kind.x - ws - wf; float pondH = dot(pond, kind), flowH = dot(flow, kind), nearK = saturate(3 - dist / 20), tilt = length(N0.xz);
    // puddles: the hollows fill from the bottom and join as the water rises; the crumbs of the surface stand out of the shallow edge
    float2 bq = float2(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8) * 0.5 + (n1 - 0.5) * 2.5;   /* turned and bent, or the hollows come out square */
    float basin = fb(bq + 11) * 0.92 + (1 - rh) * 0.1, brim = lerp(0.2, 0.44, pondH) - grassy * 0.06;   /* a slope holds a film at most */
    float pool = smoothstep(brim, brim - 0.035, basin) * saturate(pondH * 6) * smoothstep(0.86, 0.98, N0.y) * nearK, depth = saturate((brim - basin) * 9) * pool;
    float2 rg = 0; if (air.z > 0.03 && dist < 25 && pool > 0.01) rg = rainRings(p, t) * saturate(air.z * 3);
    N = normalize(lerp(N, float3(rg.x * 0.45, 1, rg.y * 0.45), pool * 0.95)); rough = lerp(rough, 0.035, pool);
      d = lerp(d * (1 - 0.3 * pool), soil * 0.5 + 0.008, depth * 0.65);   // standing rainwater is the soil's own colour (C112)
    if (flowH > 0.01 && tilt > 0.03) {   // runoff: about 0.6 m/s over bare ground, a crawl through grass (C111)
      float2 dn = N0.xz / tilt, d0, d1; float a = atan2(dn.y, dn.x) * 1.2732395 + 8, a0 = floor(a); sincos(a0 * 0.78539816, d0.y, d0.x);
        float2 pw = p + (float2(vn(p * 0.31 + 31), vn(p * 0.31 + 47)) - 0.5) * 2.4 + (float2(vn(p * 1.3 + 5), vn(p * 1.3 + 23)) - 0.5) * 0.5;   /* water wanders round every clod */
        sincos((a0 + 1) * 0.78539816, d1.y, d1.x); float2 r = lerp(rill(pw, d0, t, grassy, n1), rill(pw, d1, t, grassy, n1), smoothstep(0.25, 0.75, a - a0));
      float gate = 0.7 - 0.14 * flowH, run = smoothstep(gate, gate + 0.04, r.x) * saturate(tilt * 5) * saturate(flowH * 5) * (1 - pool) * nearK, glint = run * (0.5 + 0.5 * r.y);
      N = normalize(lerp(N, N0 + float3(d0.x, 0, d0.y) * (r.y - 0.5) * 0.3, run * 0.85)); rough = lerp(rough, 0.05, glint); d = lerp(d, soil * 0.6 + 0.01, run * 0.4);
    }
  }
  if (s > 0) { float3 Ns = normalize(N0 + float3(vn(p * 1.1) - 0.5, 0, vn(p * 1.1 + 9) - 0.5) * 0.16); N = normalize(lerp(N, N + Ns * 0.6, s));
    s *= drifted(i.wp, N0);
    d = lerp(d, SNOW * (0.94 + 0.1 * n2) * lerp(1, 0.72 + 0.4 * fb(float2(i.wp.x * 0.9 + i.wp.z * 0.5, i.wp.z * 0.9 - i.wp.x * 0.5) * float2(0.012, 0.045)), saturate(dist / 60)),
      s);
    rough = lerp(rough, 0.62, s); float g = h21(floor(p * 55)); if (g > 0.992 && dist < 16) rough = lerp(rough, 0.12, s); }
  return light(d, 1, N, rough, 0, 0, i);
}
float4 standard(VO i, bool front) {
  if (prm.y > 0) return natural(i, front); float4 d = float4(color.rgb * i.c, color.w);
  if (prm.z > 0) { float4 t = map.Sample(sRep, i.uv); if (misc.x > 0) t.rgb = toLinear(t.rgb); d *= t; }
  float3 N, rp = slopeAt(i); if (uvs.z > 0) N = normalize(cross(ddy(rp), ddx(rp))); else { N = normalize(i.n); if (uvs.w > 0 && !front) N = -N; }
  float3 dxy = max(abs(ddx(N)), abs(ddy(N))), wa = ddx(rp), wb = ddy(rp), la = ddx(i.lp), lb = ddy(i.lp); float2 ua = ddx(i.uv), ub = ddy(i.uv);
    float dist = length(camPos.xyz - i.wp);
  if (rel.x > 0 && dist < 60) {
    Cut c; if (rel.w > 0.5) c = carve(rel.x - 1, i.uv, ua, ub, wa, wb, i.wp, N, rel.z, dist, true);
      else c = carveAround(rel.x - 1, i.lp, i.ln, la, lb, wa, wb, i.wp, N, rel.y, rel.z, dist);
    float k = saturate(2 - dist / 30); N = normalize(lerp(N, c.N, k)); selfShadow = lerp(1, selfShadow, k); hollow = lerp(1, hollow, k);
      d.rgb *= lerp(1, (0.55 + 0.65 * c.h) * (0.6 + 0.55 * c.cav), k);
  }
  if (misc.w == 6) {   // thin wings pass light on. Sheen: colour made by fine ridges in the scales, brightest seen square on, turning violet and dark at a slant
    float part = floor(i.uv.x * 0.1), sheen = saturate((i.uv.x - part * 10 - 1) / 8), nv = abs(dot(N, normalize(camPos.xyz - i.wp))); plume = part == 1 || part == 2 ? 0.8 : 0.2;
    d.rgb *= lerp(1, float3(1.15 - 0.3 * nv, 0.35 + 0.75 * nv, 1.1) * (0.45 + 0.9 * nv), sheen); if (part == 5) ember = d.rgb * saturate(i.k.y - 1) * float3(3.0, 3.4, 0.6);
    float4 lit = light(d.rgb, d.a, N, max(lerp(emissive.w, sheen > 0.5 && part < 3 && part > 0 ? 0.55 : 0.28, saturate(sheen * 6)), 0.1), sheen > 0.5 ? 0.45 : 0, 0, i);
      if (d.a < 1) lit.a = saturate(d.a + 0.5 * pow(1 - nv, 3)); return lit; }
  if (misc.w == 5) plume = (i.uv.x > 5 && i.uv.x < 15) || i.uv.x > 35 ? 1 : 0.35;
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
PO VS_Points(PI_ v) { float z = dot(v.p - camPos.xyz, camFwd.xyz); float px = z > 0 ? v.size * camRight.w * 0.5 / z : 0;
  return pointV(v, v.size < 0.02 ? min(px, camRight.w * 0.0045) : px); }   // a drop is drawn larger than life to be seen from afar; close by it is the bead it is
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
float3 skyIn(float3 dir, float2 px, float disc) {   // disc: 1 with the sun's own disc, 0 without
  float3 S = normalize(skySun.xyz), up = float3(0, 1, 0);
  float sunE = 1000 * max(0, 1 - pow(2.718281828, -((1.6110731556870734 - acos(clamp(S.y, -1, 1))) / 1.5))), sunfade = 1 - clamp(1 - exp(S.y), 0, 1),
    rc = skyParams.x - (1 - sunfade);
  float3 bRt = float3(5.804542996261093E-6, 1.3562911419845635E-5, 3.0265902468824876E-5) * rc, bMt = 0.434 * (0.2 * skyParams.y) * 10E-18 * float3(1.8399918514433978E14,
    2.7798023919660528E14, 4.0790479543861094E14) * 0.005;
  float3 d2 = dir; d2.y = max(d2.y, 0); d2 = normalize(d2 + up * 0.0001); float za = acos(max(0, d2.y)), inv = 1 / (cos(za) + 0.15 * pow(93.885 - za * 180 / PI, -1.253));
  float3 Fex = exp(-(bRt * 8.4E3 * inv + bMt * 1.25E3 * inv)); float ct = dot(d2, S), c5 = ct * 0.5 + 0.5, g = 0.8;
  float3 bR = bRt * 0.0596831 * (1 + c5 * c5), bM = bMt * 0.0795775 * ((1 - g * g) / pow(1 - 2 * g * ct + g * g, 1.5));
  float3 Lin = pow(max(sunE * ((bR + bM) / (bRt + bMt)) * (1 - Fex), 0), 1.5); Lin *= lerp(1, pow(max(sunE * ((bR + bM) / (bRt + bMt)) * Fex, 0), 0.5), clamp(pow(1 - S.y, 5), 0,
    1));
  float ctr = dot(dir, S); float3 L0 = 0.1 * Fex + disc * sunE * 19000 * Fex * smoothstep(0.99995667694, 0.99997667694, ctr) * step(0, dir.y);
  float3 col = (Lin + L0) * 0.04 + float3(0, 0.0003, 0.00075); col = pow(max(col, 0), 1 / (1.2 + 1.2 * sunfade)) * skyParams.w;
  col += float3(0.004, 0.007, 0.016) * (1 + 2 * pow(max(0, 1 - dir.y), 3));
  float md = dot(dir, normalize(moonDir.xyz)); col += moonAt(dir, col) + float3(0.15, 0.17, 0.25) * (pow(max(md, 0), 300) * 0.2 + pow(max(md, 0),
    4000) * 0.35) * skySun.w * moonUp.w;
  if (dir.y > 0.012 && air.w > 0.5) { float4 c = cloudsAlong(dir, px, S); col = col * c.a + c.rgb * 0.62; }
  else if (dir.y > 0.005) {
    float2 uv = dir.xz / (dir.y + 0.06) * 0.9 + float2(moonDir.w * 0.004, moonDir.w * 0.0015); float cover = skyParams.z, n = fb(uv * 1.3), cl = smoothstep(1 - cover,
      1 - cover + 0.32, n) * smoothstep(0.005, 0.12, dir.y);
    float lit = 0.55 + 0.45 * clamp(ctr * 0.5 + 0.5, 0, 1); float3 cc = skyAmb.rgb * 0.9 + skySunCol.rgb * lit * 0.75 * smoothstep(-0.05, 0.1, S.y);
      cc *= lerp(1, 0.55, smoothstep(0.55, 0.95, cover)); col = lerp(col, cc, cl * 0.92);
  }
  return col;
}
// The whole sky once more, small, with the height above the horizon squeezed so that the low sky, which water mirrors most, gets the most room.
float4 PS_Dome(SO i) : SV_Target { float az = i.ndc.x * 2 * PI, y = max(i.ndc.y * i.ndc.y, 0.013), c = sqrt(max(0, 1 - y * y));
  return float4(aces(skyIn(float3(cos(az) * c, y, sin(az) * c), i.pos.xy, 0)), 1); }
float4 PS_Sky(SO i) : SV_Target {
  float3 dir = normalize(camFwd.xyz + camRight.xyz * i.ndc.x / proj.x + camUp.xyz * i.ndc.y / proj.y), col = skyIn(dir, i.pos.xy, 1);
  if (hemiSky.w > 0 && proj.w > 0) return float4(toSRGB(aces(fogCol.rgb * depths(dir, 60))), 1);   // under water there is no sky, only murk
  if (dir.y < 0) col = lerp(col, skyAmb.rgb * 0.35, clamp(-dir.y * 6, 0, 1));
  float veil = mist.x > 0 ? 1 - exp(-min(mist.x * mist.z * exp(-max((camPos.y - mist.y) / mist.z, -2)) / max(dir.y, 0.004), 20)) : 0;
  return float4(lerp(toSRGB(aces(col)), toSRGB(aces(fogCol.rgb)), veil), 1);
}

// ---------------------------------------------------------------- water: light bent, dimmed and coloured on its way through, and the world mirrored in it
// The body floats on the same waves: wavesAt() in water.cpp is this sum for one point. Change the two together.
struct WC { float3 w : TEXCOORD0; float4 ex : TEXCOORD1; };                                                       // a corner of the sheet, at rest
struct WP { float e[3] : SV_TessFactor; float i : SV_InsideTessFactor; };
struct WO { float4 pos : SV_Position; float3 w : TEXCOORD0; float d : TEXCOORD1; float3 f : TEXCOORD2; };         // d depth here and now; f flow x z, depth at rest
bool isSea() { return misc2.x > 0.5; }
float2 rip(float2 xz) { float2 uv = (xz - ripple.xy) / ripple.z, e = min(uv, 1 - uv); return min(e.x, e.y) < 0 ? 0 : ripT.SampleLevel(sLin, uv, 0) * saturate(min(e.x, e.y) * 12); }
float share(float2 flow) { return isSea() ? 1 : dot(flow, flow) > 1e-4 || misc2.z > 1.5 ? 0 : seaA.z; }           // a stream or a pool in a cave raises no waves
float limited(float sh, float depth) { float hs = seaA.x * sh / (0.78 * depth); return sh / sqrt(1 + hs * hs); }  // no wave stands higher than its share of the depth
float swellAt(float2 p, float depth, float lim, out float2 s, out float rise) {   // slows, steepens and turns to face the shore as the bed rises
  float y = 0; s = 0; rise = 0;
  for (int k = 0; k < 8; k++) { float4 q = swellA[k], r = swellB[k]; float kd = r.x * depth, th = tanh(kd), lag = kd < 1 ? 1 - sqrt(kd) : 0, sn, cs;
    float a = q.z * lim * min(1.5, pow(th, -0.25)), peak = 0.5 * a * r.x / max(0.35, th); sincos(dot(q.xy, p) - q.w + r.z * lag * lag * 8, sn, cs);
    y += a * (cs + peak * (2 * cs * cs - 1)); s -= a * q.xy * (sn + 4 * peak * sn * cs); rise += a * sn * r.z; }
  return y;
}
// Waves that stand still over the bed of a fast stream, 2 pi u u / g long: standing() in water.cpp is this same sum.
float standing(float2 p, float2 u, float depth, out float2 s, out float size) {
  s = 0; size = 0; float U = length(u), d = max(depth, 0.1), up = smoothstep(0.35, 0.9, U / sqrt(9.81 * d)), y = 0; if (up <= 0 || depth <= 0.05) return 0;
  float L = clamp(2 * PI * U * U / 9.81, 0.8, 17.1), at = log(L / 0.8) / 0.43825, n0 = floor(at); size = min(0.03 * L, 0.15 * d) * up;
  for (int j = -1; j < 3; j++) { float n = n0 + j, w = 0.53 * exp(-0.9 * (n - at) * (n - at)), k = 2 * PI / (0.8 * exp(0.43825 * n)); for (int m = 0; m < 4; m++) {
    float2 q; sincos(n * 1.1 + m * 0.785398, q.y, q.x); float c = dot(q, u) / U, b = size * w * c * c * c * c, sn, cs; sincos(dot(q, p) * k + n * 2.3 + m * 1.9, sn, cs);
    y += b * cs; s -= b * k * q * sn; } }
  return y;
}
float gustAt(float2 p) { float g = 0; for (int k = 0; k < 8; k++) g += gustW[k].w * cos(dot(gustW[k].xy, p) - gustW[k].z); return g; }
float grain() { return air.w >= 1.5 ? 0.018 : air.w >= 0.5 ? 0.03 : 0.05; }   // how big a triangle may look
WC VS_Water(VI v) { WC o; float4 q = float4(v.p, 1); o.w = float3(dot(v.m0, q), dot(v.m1, q), dot(v.m2, q)); o.ex = v.ex; return o; }
float cuts(float3 a, float3 b) { return clamp(distance(a, b) / max(air.w >= 0.5 ? 0.1 : 0.3, distance(camPos.xyz, (a + b) * 0.5) * grain()), 1, 64); }
WP HS_Sheet(InputPatch<WC, 3> c) {
  WP o; float4 a = mul(viewProj, float4(c[0].w, 1)), b = mul(viewProj, float4(c[1].w, 1)), d = mul(viewProj, float4(c[2].w, 1)); float4 lo = 1e9; float3 m = 3;   // waves reach out
  float4 A = float4(a.w + a.x, a.w - a.x, a.w + a.y, a.w - a.y), B = float4(b.w + b.x, b.w - b.x, b.w + b.y, b.w - b.y), D = float4(d.w + d.x, d.w - d.x, d.w + d.y, d.w - d.y);
  bool off = any(max(A, max(B, D)) < -4) || max(c[0].ex.x, max(c[1].ex.x, c[2].ex.x)) < -3;
  o.e[0] = cuts(c[1].w, c[2].w); o.e[1] = cuts(c[2].w, c[0].w); o.e[2] = cuts(c[0].w, c[1].w); o.i = max(o.e[0], max(o.e[1], o.e[2]));
  if (off) { o.e[0] = o.e[1] = o.e[2] = o.i = 0; } return o;
}
[domain("tri")] [partitioning("fractional_odd")] [outputtopology("triangle_ccw")] [outputcontrolpoints(3)] [patchconstantfunc("HS_Sheet")] [maxtessfactor(64)]
WC HS_Water(InputPatch<WC, 3> c, uint k : SV_OutputControlPointID) { return c[k]; }
[domain("tri")] WO DS_Water(WP q, float3 b : SV_DomainLocation, const OutputPatch<WC, 3> c) {
  WO o; float3 w = c[0].w * b.x + c[1].w * b.y + c[2].w * b.z; float4 ex = c[0].ex * b.x + c[1].ex * b.y + c[2].ex * b.z; float sh = share(ex.yz), y = 0, up; float2 s;
  if (sh > 0) { float deep = isSea() ? max(0.4, ex.x) : 1e3, lim = limited(sh, deep), size = max(0.1, distance(camPos.xyz, w) * grain());
    y = chopT.SampleLevel(sRep, w.xz / CHOP_M, max(0, log2(size / 0.19))).x * lim; if (isSea()) y += swellAt(w.xz, deep, lim, s, up); }
  else if (dot(ex.yz, ex.yz) > 0.06) { float z; y = standing(w.xz, ex.yz, ex.x, s, z); }
  y += rip(w.xz).x; w.y += y; o.w = w; o.d = ex.x + y; o.f = float3(ex.yz, ex.x); o.pos = mul(viewProj, float4(w, 1)); return o;
}
// The waves near and small are summed once a frame into two squares that close on themselves: r height, gb slope, a slope squared (so that its mips keep the roughness
// that a distant pixel can no longer show as shape).
float4 PS_Chop(SO i) : SV_Target { float3 s = 0; for (int k = 0; k < 32; k++) { float sn, cs; float2 m = chopW[k].xy * (2 * PI); sincos(dot(m, i.ndc) - chopW[k].w, sn, cs);
  s += chopW[k].z * float3(cs, -sn * m / CHOP_M); } return float4(s, dot(s.yz, s.yz)); }
float4 PS_Fine(SO i) : SV_Target { float3 s = 0; for (int k = 0; k < 72; k++) { float sn, cs; float2 m = fineW[k].xy * (2 * PI); sincos(dot(m, i.ndc) - fineW[k].w, sn, cs);
  s += fineW[k].z * float3(cs, -sn * m / FINE_M); } return float4(s, dot(s.yz, s.yz)); }
static const float2x2 TURN = float2x2(0.7986, -0.6018, 0.6018, 0.7986);   // the second layer lies at 37 degrees and another size, so that the squares never line up
// Close to the eye one point of the stored waves covers many points of the picture. Straight blending between them leaves creases that a glint shows up,
// so there the slopes are blended with a cubic B-spline instead (four reads).
float4 waves4(Texture2D<float4> T, float2 uv) {
  float4 c = T.Sample(sRep, uv); float big = saturate(-T.CalculateLevelOfDetailUnclamped(sRep, uv)); if (big <= 0 || air.w < 0.5) return c;
  float2 dim; T.GetDimensions(dim.x, dim.y);
    float2 q = uv * dim - 0.5, f = frac(q), i = q - f, f2 = f * f, f3 = f2 * f, w0 = (1 - 3 * f + 3 * f2 - f3) / 6, w1 = (4 - 6 * f2 + 3 * f3) / 6,
    w3 = f3 / 6, w2 = 1 - w0 - w1 - w3, ga = w0 + w1, gb = w2 + w3, ha = (i - 0.5 + w1 / ga) / dim, hb = (i + 1.5 + w3 / gb) / dim;
  float4 m = (T.SampleLevel(sRep, ha, 0) * ga.x + T.SampleLevel(sRep, float2(hb.x, ha.y), 0) * gb.x) * ga.y
    + (T.SampleLevel(sRep, float2(ha.x, hb.y), 0) * ga.x + T.SampleLevel(sRep, hb, 0) * gb.x) * gb.y; return lerp(c, m, big);
}
float2 sparks(float2 p, float t) { float2 q = p * 31, d = float2(0.23, 0) * t * 31;
  return float2(vn(q + d) + vn(q.yx * 1.9 - d.yx + 7) - 1, vn(q + d.yx + 41) + vn(q.yx * 1.9 + d + 77) - 1); }
float3 ruffle(float2 p, float2 flow, float speed) {   // slope of the smallest waves, and what of them is too small to see from here
  float2 pa = p / FINE_M, pb = mul(TURN, p) * (0.79 / FINE_M); float wa = 0.7071, wb = 0.7071;
  if (speed > 0.02) {   // carried by the stream: two copies, each let go afresh while the other one shows
    const float T = 2.2; float c = camPos.w / T + vn(p * 0.21) * 2, ta = frac(c), tb = frac(c + 0.5); wa = 1 - abs(1 - 2 * ta); wb = 1 - wa; float n = 1 / sqrt(wa * wa + wb * wb);
      wa *= n;
      wb *= n; pa = (p - flow * (ta - 0.5) * T) / FINE_M; pb = mul(TURN, p - flow * (tb - 0.5) * T) * (0.79 / FINE_M) + 0.37; }
  float4 a = waves4(fineT, pa), b = waves4(fineT, pb); float2 sb = mul(b.yz, TURN);
  return float3(a.yz * wa + sb * wb, max(0, a.w - dot(a.yz, a.yz)) * wa * wa + max(0, b.w - dot(b.yz, b.yz)) * wb * wb);
}
// Foam is a raft of bubbles that drains and opens: round holes of every size grow in it until only threads are left between them.
float holes(float2 p, float open) {   // 1 foam, 0 a hole, for holes about one unit apart
  float2 id = floor(p), f = p - id; float o = 1; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { float2 g = float2(i, j), c = id + g;
    float a = h21(c), b = h21(c + 57.3);
    float r = open * (0.25 + 0.95 * b * b) - 0.1; o = min(o, smoothstep(-0.12, 0.12, length(g + float2(a, frac(a * 7.13 + b * 3.7)) - f) - r)); } return o; }
float lace(float2 p, float2 drift, float much, float dist) {   // how much of this spot is foam; much: 0 none, 1 a closed blanket
  float2 q = p - drift; q += (float2(vn(q * 1.7), vn(q * 1.7 + 31)) - 0.5) * 0.7 + (float2(vn(q * 6.1), vn(q * 6.1 + 13)) - 0.5) * 0.12;
  float m = saturate(much * 1.45 - (vn(q * 0.6 + 7) * 0.6 + vn(q * 2.1 + 3) * 0.4) * 0.8); if (m <= 0.01) return 0; float open = 1.15 - m, o = holes(q * 1.9, open * 0.95);
  o *= lerp(holes(q * 6.7 + 5, open * 0.9), 1 - 0.55 * open, smoothstep(8, 22, dist));
    if (dist < 9 && air.w >= 0.5) o *= lerp(1, 0.45 + 0.55 * holes(q * 27 + 9, 0.35 + 0.5 * open),
    smoothstep(9, 4, dist)); return o * smoothstep(0, 0.2, m) * (0.55 + 0.45 * m); }
// White water: bubbles beaten in where a wave falls over, drawn out along the stream and torn into streaks by it.
float churn(float2 p, float2 along, float2 drift, float much, float dist) {
  float2 q = p - drift; q += (float2(vn(q * 1.3 + 3), vn(q * 1.3 + 19)) - 0.5) * 0.5; float n = 0, fine = saturate(1.3 - dist / 18);
  for (int k = 0; k < 6; k++) { float2 c = q - along * (k * 0.13); n += vn(c * 2.7) * 0.42 + vn(c * 7.9 + 5) * 0.33 + lerp(0.5, vn(c * 21 + 11), fine) * 0.25; } n /= 6;
  float o = smoothstep(-0.09, 0.13, n - lerp(0.74, 0.3, much)), close_ = smoothstep(9, 3, dist); if (o < 0.01 || close_ <= 0) return o;
  /* close by it is bubbles: a closed froth in the thick of it, rafts and single bubbles where it thins, never a soft cloud */
  float froth = holes(q * 13 + 3, 1.25 - 1.15 * o) * (0.4 + 0.6 * holes(q * 41 + 9, 1.1 - 0.8 * o)); return lerp(o, saturate(froth * (0.35 + 0.8 * o)), close_);
}
float behindZ(float2 uv) { float d = sceneZ.SampleLevel(sPoint, uv, 0); return d <= 0 ? 1e5 : proj.z / d; }
#ifdef PHOTO   // true light, not yet a picture
float3 behind(float2 uv, float lod = 0) { return sceneC.SampleLevel(sLin, uv, lod).rgb; }
float3 skyFrom(float3 R, float spread) { return skySeen(R); }
#else
float3 behind(float2 uv, float lod = 0) { return toLinear(sceneC.SampleLevel(sLin, uv, air.w >= 0.5 ? lod : 0).rgb); }   // display-linear: already lit and tone-mapped
float3 skyFrom(float3 R, float spread) {   // the sky in a direction the picture does not show, blurred by how rough the mirror is
  float2 dim; domeT.GetDimensions(dim.x, dim.y);
    return domeT.SampleLevel(sRep, float2(atan2(R.z, R.x) / (2 * PI), clamp(sqrt(max(R.y, 0)), 0.02, 0.97)), clamp(log2(spread * dim.x / 5),
    0, 4)).rgb;
}
#endif
float2 onScreen(float4 c) { return float2(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5); }
// Follow the mirrored ray across the picture until it passes behind something drawn there. The steps are even on the screen, so that a far tree is not stepped over, and
// the crossing is then halved down to a point, so that what is mirrored stays whole.
float3 mirror(float3 wp, float3 R, float spread, float foot) {   // foot: how many points of the picture one point of the water has to show
  float4 a = mul(viewProj, float4(wp, 1)), b = mul(viewProj, float4(R, 0)); float reach = 900; if (b.w < 0) reach = min(reach, (a.w - 0.06) / -b.w);
  float4 edge = float4(a.w - a.x, a.w + a.x, a.w - a.y, a.w + a.y) / float4(b.x - b.w, -b.x - b.w, b.y - b.w, -b.y - b.w);   // where it leaves the picture at each side
  for (int j = 0; j < 4; j++) if (edge[j] > 0) reach = min(reach, edge[j]);
  float w0 = a.w, w1 = a.w + reach * b.w, last = 0; int N = air.w >= 1.5 ? 48 : air.w >= 0.5 ? 26 : 14; float3 sky = proj.w > 0 ? aces(fogCol.rgb) : skyFrom(R, spread);
  // Beyond the edge of the picture: where something tall stands at the edge it goes on, else it is sky.
  if (proj.w <= 0) { float2 u = saturate(onScreen(a + b * reach * 0.995)), n = float2(u.x * 2 - 1, 1 - u.y * 2);
    float3 way = camFwd.xyz + camRight.xyz * n.x / proj.x + camUp.xyz * n.y / proj.y;
    float zb = behindZ(u); if (reach < 899 && zb < 9e4) sky = lerp(sky, behind(u, 4), 0.8 * smoothstep(0.5, 1, zb / w1) * smoothstep(0.75, 0.3, R.y) * smoothstep(0.0, 0.05,
      way.y)); }
  // The far world hardly shifts between the eye and the water, so its picture in this direction nearly does; three steps of guessing how far it stands bring it right.
  if (b.w > 1e-3 && proj.w <= 0) { float s = 1e4, zb = 0; float2 u = 0; 
    // what is far away that way, trees and gaps blurred together
    u = onScreen(b); float2 e0 = min(u, 1 - u); if (min(e0.x, e0.y) > 0) sky = lerp(sky, behind(u, 4), saturate(min(e0.x, e0.y) * 8));
    for (int j = 0; j < 4; j++) { u = onScreen(a + b * s); zb = behindZ(saturate(u)); s = clamp((zb - w0) / b.w, 0.5, 1e4); }
    float2 e = min(u, 1 - u); if (min(e.x, e.y) > 0 && ((zb > 9e4 && spread < 0.1) || (zb < 9e4 && zb > w0 * 1.3 + 3)))
      sky = lerp(sky, behind(u, clamp(max(spread * 12, log2(max(foot, 1)) + 0.5), zb > 9e4 ? 3 : 1.5, 4.5)), saturate(min(e.x, e.y) * 8)); }
  if (reach < 0.05) return sky; float zl = w0, hid = 0; float2 hu = 0;
  for (int k = 1; k <= N; k++) {
    float t = k / (float)N, s = reach * t * w0 / (w1 * (1 - t) + t * w0), z = w0 + s * b.w, zb = behindZ(onScreen(a + b * s));
    if (zb < z && zb > min(zl, z) - 0.25 - 0.06 * z) {
      float lo = last, hi = s; for (int j = 0; j < 5; j++) { float m = 0.5 * (lo + hi), zm = w0 + m * b.w; if (behindZ(onScreen(a + b * m)) < zm) hi = m; else lo = m; }
      float2 u = onScreen(a + b * hi), e = min(u, 1 - u); float zh = max(w0 + hi * b.w, 0.1), blur = spread * hi / zh * proj.x * camRight.w;
      if (abs(behindZ(u) - zh) < 0.3 + 0.05 * zh)   /* else it only slipped past the edge of something nearer */
        return lerp(sky, behind(u, clamp(log2(max(max(blur, foot), 1)) + 0.5, 1.2, 5)), saturate(min(e.x, min(u.y * 3, 1)) * 10)); }
    if (zb < z && zb > w0 * 1.1 + 1) { hid += 1; hu = onScreen(a + b * s); }   // it went behind something standing beyond the water, where the picture knows nothing
    last = s; zl = z;
  }
  /* behind a tree of a wood is more wood, not the open sky: without this, single points of sky glitter all over a mirrored forest */
  return hid > 0 ? lerp(sky, behind(saturate(hu), 3.5), min(hid * 0.45, 0.9)) : sky;
}
#ifdef PHOTO
#define W_SUN wSunCol
#define W_SKY wSkyCol
#else
#define W_SUN sunCol
#define W_SKY hemiSky
#endif
float4 PS_Water(WO i) : SV_Target {
  clip(i.d + (isSea() || dot(i.f.xy, i.f.xy) > 4e-4 ? 0.4 : 0.02));
      /* the ground itself cuts the sea off, at every grain of sand; the depth here is only that of the coarse sheet */
  float t = camPos.w, light = wSunCol.w, dist = length(camPos.xyz - i.w), speed = length(i.f.xy), sh = share(i.f.xy); float2 p = i.w.xz; bool below = proj.w > 0;
  float deep = isSea() ? max(0.4, i.f.z) : 1e3, lim = limited(sh, deep), gust = air.w >= 0.5 ? gustAt(p) : 0, crest = 0, foam = 0, swell = 0, rise = 0; float2 s = 0, sw;
  if (isSea()) { crest = swell = swellAt(p, deep, lim, sw, rise); s += sw; }
  // the smallest waves answer the wind within seconds, so a gust shows as a dark, ruffled patch that runs over the water; a stream is roughened by its bed instead
  float calm = lerp(lullT.SampleLevel(sRep, p / LULL_M, 0), 0.9, smoothstep(70, 115, dist)); calm = smoothstep(0.05, 0.75, calm) * 0.88 + 0.12;
  float gain = speed > 0.02 ? sqrt((0.003 + 0.012 * min(speed * speed, 5)) / max(seaB.y, 1e-4)) : max(sh, 0.3) * calm * max(0.25, 1 + 0.45 * gust);
    gain *= smoothstep(-0.02, 0.12, i.d) * 0.7 + 0.3;
  float3 r = ruffle(p, i.f.xy, speed); s += r.xy * gain; float var = r.z * gain * gain;
  if (sh > 0) { float4 c = waves4(chopT, p / CHOP_M); s += c.yz * lim; var += max(0, c.w - dot(c.yz, c.yz)) * lim * lim; crest += c.x * lim; }
  float2 lo = i.f.xy / max(speed, 1e-3); float hump = 0, lump = 0; if (speed > 0.25) { hump = standing(p, i.f.xy, i.f.z, sw, lump); s += sw; }
  if (speed > 0.25) {   // waves that stand still over the stones of the bed, as long as the stream is fast: 2 pi u u / g
    const float e = 0.07; float2 al = i.f.xy / speed; float k = smoothstep(0.25, 1.2, speed), h0 = 0; float2 g = 0;
    for (int j = 0; j < 2; j++) { float f = j ? 2.3 : 1.1, a = (j ? 0.022 : 0.05) * k * min(speed, 2.4); float2 q = p * f + j * 7.7; h0 = vn(q);
      g += float2(vn(q + float2(e * f, 0)) - h0,
      vn(q + float2(0, e * f)) - h0) / e * a; } s += g; }
  float rE = ripple.z / 128; float2 rh = rip(p); s += float2(rip(p + float2(rE, 0)).x - rip(p - float2(rE, 0)).x, rip(p + float2(0, rE)).x - rip(p - float2(0, rE)).x) / (2 * rE);
  if (air.z > 0.05 && dist < 40) {   // rings where the drops land
    float2 c = p * 2.2, id = floor(c), f = frac(c) - 0.5; float born = h21(id + floor(t * 1.3 + h21(id))), age = frac(t * 1.3 + h21(id)), rr = length(f - (float2(h21(id + born),
      h21(id - born)) - 0.5) * 0.5) - age * 0.45;
        s -= f * exp(-rr * rr * 900) * (1 - age) * 5 * smoothstep(0.5, 0.38, max(abs(f.x), abs(f.y))) * step(born, air.z) * saturate(2 - dist / 20); }
  if (dist < 7 && !below) {   /* close by, the finest ripples are seen one by one, so the sun breaks up into sparks on them instead of one soft patch */
    float k = 0.8 * smoothstep(7, 2.5, dist), z = sqrt(var * 0.5 * k) * 3.3; const float T = 2.2; float c = t / T + vn(p * 0.21) * 2, ta = frac(c), wb = abs(1 - 2 * ta);
    s += speed > 0.02 ? z * (sparks(p - i.f.xy * (ta - 0.5) * T, t) * (1 - wb) + sparks(p - i.f.xy * (frac(c + 0.5) - 0.5) * T + 5.3,
      t) * wb) / sqrt(wb * wb + (1 - wb) * (1 - wb)) : z * sparks(p, t);
    var *= 1 - k; }
  float3 n = normalize(float3(-s.x, 1, -s.y)), V = (camPos.xyz - i.w) / max(dist, 1e-4), N = below ? -n : n, L = sunDir.xyz; float cv = max(dot(N, V), 0.001);
#ifdef PHOTO   // its shadow maps are its own; the other levels' have no size there
  float lit_ = sunSeen(i.w, float3(0, 1, 0), ign(i.pos.xy, jit.z)); if ((int)dirt.z & 8) lit_ = shadowAt(mul(shadowM[0], float4(i.w, 1)).xyz, mul(shadowM[1], float4(i.w, 1)).xyz);
#else
  float lit_ = shadowAt(mul(shadowM[0], float4(i.w, 1)).xyz, mul(shadowM[1], float4(i.w, 1)).xyz);
#endif
  float sun = lit_ * cloudShadow(i.w) * (counts.y > 0 ? daylight(i.w) : 1);
  // what is dissolved and suspended in it, on top of pure water: it swallows the colours that this water does not have
  float3 sig = float3(0.34, 0.0565, 0.0092) + wat.w * (1.15 - wat.rgb / max(wat.r, max(wat.g, wat.b)));
  // little light comes back out of deep water
  float3 scatter = aces(wat.rgb * (wSkyCol.rgb * 0.55 + wSunCol.rgb * (0.12 + 0.23 * sun) * saturate(skySun.y + 0.2)) * light * 0.45);
  float2 dim; sceneZ.GetDimensions(dim.x, dim.y); float2 uv = i.pos.xy / dim; float zS = proj.z / max(i.pos.z, 1e-7); float3 col;
  // how brightly the sun flashes from the slopes too small to see: the share of them that happens to face it (Cox and Munk)
  float3 H = normalize(V + L); float2 want = -H.xz / max(abs(H.y), 0.05) - s; float2 sx_ = ddx(s), sy_ = ddy(s);
    float v1 = var * 0.5 + 0.00012 + min(0.12 * (dot(sx_, sx_) + dot(sy_, sy_)), 0.02); float glint = exp(-dot(want, want) / (2 * v1)) / (2 * PI * v1);
  // foam: what the splashes left, crests that fall over in the shallows and the lace they leave behind, crests the wind tears, and rapids
  float zBed = behindZ(uv), thin = below ? 9 : max(0, (zBed - zS) * dist / max(zS, 1e-3) * abs(V.y)); foam = rh.y;
  if (isSea()) {   // the roller tumbles down the front of the crest; behind it the foam it made opens and fades until the next one comes
    float hs = max(seaA.x * lim, 0.02) * 0.36, br = smoothstep(0.55, 1, seaA.x * 0.78 / deep) * smoothstep(0.35, 0.8, vn(p * 0.09 + t * 0.03) + 0.35), up = rise / hs,
      c = swell / hs;
    // Only the falling front is a closed blanket of white. What it leaves is a thin sheet of bubbles that opens into lace within a second or two, and the water shows through.
    float ragged = (vn(p * 0.45 + t * 0.2) - 0.5) * 1.1 + (vn(p * 1.7 - t * 0.4) - 0.5) * 0.6, front = br * smoothstep(1.15, 2.0, c + 0.9 * up + ragged);
    foam += 0.95 * front + br * (0.1 + 0.3 * smoothstep(-0.9, 1.3, c - 0.9 * up + ragged)); foam = min(foam, 0.4 + 0.55 * front);
      foam += 0.4 * smoothstep(0.06, 0.0, thin) * smoothstep(0.2, 0.6, vn(p * 0.8 - t * 0.1)); }
  if (sh > 0.5) foam += smoothstep(6, 16, seaB.z * (1 + 0.17 * gust)) * smoothstep(0.3, 0.6, crest / max(seaA.x, 0.02)) * 0.7;
  float torn = smoothstep(1.7, 3.6, speed), white_ = 0; if (torn > 0 && lump > 0.01) {   /* where a standing wave falls over, and downstream of it */
    float z, far_ = 0.16 * speed * speed; float2 d2; white_ = max(hump, 0.8 * standing(p - lo * min(far_, 2.5), i.f.xy, i.f.z, d2, z)) / lump;
      white_ = torn * smoothstep(0.1, 1.5, white_); }
  float net = 0;
  if (foam > 0.03) { foam = saturate(foam); if (speed > 0.02) { float ta = frac(t / 3), tb = frac(ta + 0.5), w = abs(1 - 2 * ta);
    net = lerp(lace(p, i.f.xy * (ta - 0.5) * 3, foam, dist),
      lace(p + 9.1, i.f.xy * (tb - 0.5) * 3, foam, dist), w); } else net = lace(p, 0, foam, dist);
  }
  if (white_ > 0.02) { float ta = frac(t / 1.6 + vn(p * 0.3)), tb = frac(ta + 0.5); net = max(net, 0.85 * lerp(churn(p, lo, i.f.xy * (ta - 0.5) * 1.6, white_, dist),
    churn(p + 9.1, lo, i.f.xy * (tb - 0.5) * 1.6, white_, dist), abs(1 - 2 * ta))); }
  foam = net;
  if (!below) {
    // Light bends where it enters. For small angles (Snell) the bed seems to shift by about a quarter of the depth times the tilt of the surface, so the
    // shallows hardly waver and the water's edge is clear. The depth is this pixel's own, read from what lies behind it. Past 4 m the shift grows no more.
    float deepHere = min(thin, 4); float3 side = float3(-s.x, 0, -s.y); float2 lean = float2(dot(side, camRight.xyz), -dot(side, camUp.xyz));
    float2 bend = lean * proj.xy * 0.125 * deepHere / max(zS, 0.4), uvR = saturate(uv + bend); float zB = behindZ(uvR); if (zB < zS) { uvR = uv; zB = behindZ(uv); }
    float path = clamp((zB - zS) * dist / max(zS, 1e-3), 0, 400); float3 T = exp(-sig * path), inner = behind(uvR) * T + scatter * (1 - T);
    // Seen at a slant, the slopes that face the eye fill most of the view, so a rough surface mirrors a higher piece of the sky and mirrors less of it.
    float rough = sqrt(var), tilt = var / max(cv, 0.12) * 0.7; float3 Nr = normalize(n + V * tilt), R = reflect(-V, Nr); R.y = max(abs(R.y), 0.004); R = normalize(R);
        /* a ray thrown down meets the next wave, and goes up from there */
    if (speed > 0.02) {   // down and up are those of a stream's own slope: a level ray would run into the bed further up, which is drawn dry
      float3 g = normalize(cross(ddx(i.w), ddy(i.w))); g *= g.y < 0 ? -1 : 1; float up = dot(R, g); R = normalize(R + g * (max(abs(up), 0.09) - up)); }
    float cr = max(dot(Nr, V), 0.001), cF = sqrt(cr * cr + var * 0.8), F = 0.0201 + 0.9799 * pow(1 - min(cF, 1), 5);   // Fresnel for n = 1.33
    float3 refl = mirror(i.w, R, rough * 1.2, max(length(ddx(R)), length(ddy(R))) * proj.x * dim.x);
    float2 odd = 0.5 - frac(floor(i.pos.xy) * 0.5) * 2; refl += ddx_fine(refl) * odd.x; refl += ddy_fine(refl) * odd.y;
        /* the four points of a square share what they found: no lone dots along an edge */
    col = lerp(inner, refl, F);
    float day_ = smoothstep(-0.06, 0.02, skySun.y);   /* the moon's light on the land is drawn brighter than it is; its mirror image may not outshine the moon */
    float FH = 0.0201 + 0.9799 * pow(1 - saturate(dot(H, V)), 5); float3 fire = W_SUN.rgb * sun * step(0.01, L.y) * FH * glint * PI / (4 * max(cv, 0.1) * pow(max(H.y, 0.1), 4));
#ifdef PHOTO
    col += min(fire, 300);
#else
    col = 1 - (1 - col) * (1 - aces(min(fire * lerp(0.2, 1, day_), lerp(1.6, 30, day_))));
#endif
    /* foam is a heap of bubbles: thick heaps are white, a film of them is grey-green with the water behind it, and it has shape of its own */
    float heap = vn(p * 5.3 + 2) * 0.7 + vn(p * 17.0) * 0.3, lump_ = net * (0.6 + 0.55 * heap); if (net > 0.02 && dist < 60) {
      float2 e = L.xz / max(length(L.xz), 0.1) * 0.05; float lee = vn((p + e) * 5.3 + 2) * 0.7 + vn((p + e) * 17.0) * 0.3 - heap;
        lump_ *= saturate(1 - 2.4 * lee * smoothstep(60, 25, dist)); } float3 white = aces((0.30 + 0.42 * lump_) * (W_SUN.rgb * sun * saturate(dot(n, L)) + W_SKY.rgb * 0.9) );
          col = lerp(col, white, saturate(foam * 1.1) * 0.92);
#ifdef PHOTO
    return float4(hazed(col, i.w), 1);
#endif
  } else {   // from below: the world above shows only through Snell's window; outside it the surface is a mirror of the water itself
    float sinT2 = 1.769 * (1 - cv * cv), T_ = sinT2 < 1 ? 1 - (0.0201 + 0.9799 * pow(1 - sqrt(1 - sinT2), 5)) : 0; float3 up = refract(-V, N, 1.33), R = reflect(-V, N);
    float3 above = 0; if (sinT2 < 1) { float4 c = mul(viewProj, float4(i.w + up * 6, 1)); above = skyFrom(up, 0.02); if (c.w > 0.05) { float2 u = onScreen(c), e = min(u, 1 - u);
      /* the picture up there is already drowned in the water's own colour: only the shapes of what stands on the bank are taken from it */
      above = lerp(above, wSkyCol.rgb * light * float3(0.07, 0.10, 0.05), saturate(min(e.x, e.y) * 8) * smoothstep(9e4, 5e4, behindZ(saturate(u)))); } }
    float3 murk = aces(fogCol.rgb * depths(R, 20)), here_ = aces(fogCol.rgb * depths(-V, dist)), back = R.y < 0 ? mirror(i.w, R, 0.02, 2) : murk; float dR = isSea() ? 14 : 5;
      back = lerp(murk, back, exp(-sigma.y * dR));
    col = lerp(back, above, T_ * smoothstep(1, 0.97, sinT2)); col += aces(W_SUN.rgb * sun * pow(max(dot(up, L), 0), 300) * 6) * T_; col *= 1 - foam * 0.6;
    float3 Tu = exp(-sigma.xyz * dist); col = col * Tu + here_ * (1 - Tu); return float4(toSRGB(col), 1);
  }
#ifndef PHOTO
  float3 fg = toSRGB(aces(fogCol.rgb)); return float4(lerp(toSRGB(col), fg, 1 - exp(-sunDir.w * sunDir.w * dist * dist - mistTo(i.w))), 1);
#else
  return 0;
#endif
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
