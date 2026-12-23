// The photographic level (docs/architecture.md, "The photographic level"). It uses the game's own surfaces and water from shaders.hlsl, but keeps their light in physical
// proportion from the sun to the screen: the sky is worked out from the air, the sky lights the ground, and one exposure and one film curve come at the very end.
#define PHOTO 1
#include "shaders.hlsl"
Texture2D gAlb : register(t17); Texture2D gNrm : register(t18); Texture2D gMov : register(t19); Texture2D gExt : register(t20); Texture2D<float> gDep : register(t21);
Texture2D aoT : register(t22); Texture2D tA : register(t24); Texture2D tB : register(t25); Texture2D tC : register(t26); Texture3D hazeWas : register(t27);
RWTexture2D<float4> out2 : register(u0); RWTexture3D<float4> out3 : register(u0); RWStructuredBuffer<float4> envOut : register(u1);
  RWStructuredBuffer<uint> bins : register(u2);

// ---------------------------------------------------------------- the air: transmittance, many-times scattered light and the sky (Hillaire 2020)
static const float R_G = 6360e3, R_T = 6460e3; static const float3 RAY = float3(5.802, 13.558, 33.1) * 1e-6, OZONE = float3(0.650, 1.881, 0.085) * 1e-6,
  AERO = float3(0.757, 1, 1.294);
void airAt(float h, out float3 sR, out float3 sM, out float3 ext) {   // what a cubic metre h metres up scatters, and all it takes away
  h = max(h, 0); sR = RAY * exp(-h / 8000); float3 m = AERO * haze.x * exp(-h / haze.y); sM = m * 0.93; ext = sR + m + OZONE * max(0, 1 - abs(h - 25000) / 15000); }
float toShell(float r, float mu, float R) { float d = r * r * (mu * mu - 1) + R * R; return d < 0 ? -1 : -r * mu + (R > r ? 1 : -1) * sqrt(d); }
float2 transUV(float r, float mu) { float H = sqrt(R_T * R_T - R_G * R_G), rho = sqrt(max(r * r - R_G * R_G, 0)), d = max(toShell(r, mu, R_T), 0), lo = R_T - r, hi = rho + H;
  return float2((d - lo) / (hi - lo), rho / H); }
float3 passed(Texture2D t, float r, float mu) { float g = toShell(r, mu, R_G); if (mu < 0 && r * r * (mu * mu - 1) + R_G * R_G > 0 && g > 0) return 0;
  return t.SampleLevel(sLin, transUV(r, mu) * float2(255.0 / 256, 63.0 / 64) + float2(0.5 / 256, 0.5 / 64), 0).rgb; }
[numthreads(8, 8, 1)] void CS_Trans(uint3 id : SV_DispatchThreadID) {
  float2 uv = id.xy / float2(255, 63); float H = sqrt(R_T * R_T - R_G * R_G), rho = H * uv.y, r = sqrt(rho * rho + R_G * R_G), lo = R_T - r, d = lo + uv.x * (rho + H - lo),
    mu = d <= 0 ? 1 : clamp((H * H - rho * rho - d * d) / (2 * r * d), -1, 1); float3 od = 0; const int N = 40;
  for (int k = 0; k < N; k++) { float t = d * (k + 0.5) / N; float3 a, b, e; airAt(sqrt(r * r + t * t + 2 * r * mu * t) - R_G, a, b, e); od += e * d / N; }
  out2[id.xy] = float4(exp(-od), 1); }
[numthreads(8, 8, 1)] void CS_Multi(uint3 id : SV_DispatchThreadID) {   // light that has been scattered twice and more, as if equal from all sides
  float2 uv = (id.xy + 0.5) / 32; float muS = uv.x * 2 - 1, r = R_G + 10 + uv.y * uv.y * (R_T - R_G - 20);
    float3 S = float3(sqrt(1 - muS * muS), muS, 0), L2 = 0, f = 0; const int D = 8;
  for (int a = 0; a < D; a++) for (int b = 0; b < D; b++) { float cy = 1 - 2 * (a + 0.5) / D, sy = sqrt(1 - cy * cy), ph = TAU_ * (b + 0.5) / D;
    float3 dir = float3(cos(ph) * sy, cy, sin(ph) * sy);
    float g = toShell(r, dir.y, R_G); bool hit = dir.y < 0 && r * r * (dir.y * dir.y - 1) + R_G * R_G > 0; float end = hit ? g : toShell(r, dir.y, R_T); float3 T = 1;
      const int N = 20;
    for (int k = 0; k < N; k++) { float dt = end / N, t = (k + 0.5) * dt, q = sqrt(r * r + t * t + 2 * r * dir.y * t); float3 sR, sM, e; airAt(q - R_G, sR, sM, e);
      float3 s = exp(-e * dt), w = (1 - s) / max(e, 1e-12) * T; float m = (r * S.y + t * dot(dir, S)) / q; L2 += w * (sR + sM) * passed(tA, q, m) / (4 * PI);
        f += w * (sR + sM); T *= s; }
    if (hit) { float m = (r * S.y + end * dot(dir, S)) / R_G; L2 += T * passed(tA, R_G + 1, m) * saturate(m) * 0.15 / PI; } }
  L2 /= D * D; f /= D * D; out2[id.xy] = float4(L2 / (1 - f), 1); }
float rayPhase(float c) { return 0.0596831 * (1 + c * c); }
float mieP(float c) { const float g = 0.78; return 0.1193662 * (1 - g * g) / (2 + g * g) * (1 + c * c) / pow(max(1 + g * g - 2 * g * c, 1e-3), 1.5); }
float3 skyLight(float3 dir, float3 S, float3 E) {   // E: light per square metre outside the air; a: transmittance table, b: many-times scattered light
  float r = R_G + clamp(camPos.y, 2, 4000), hitR = r * r * (dir.y * dir.y - 1) + R_G * R_G; bool hit = dir.y < 0 && hitR > 0;
    float end = hit ? toShell(r, dir.y, R_G) : toShell(r, dir.y, R_T);
  float c = dot(dir, S), pR = rayPhase(c), pM = mieP(c), was_ = 0; float3 L = 0, T = 1; const int N = 32;
  for (int k = 1; k <= N; k++) { float u = (float)k / N, t1 = end * u * u, dt = t1 - was_, t = was_ + dt * 0.4; was_ = t1; float q = sqrt(r * r + t * t + 2 * r * dir.y * t);
    float3 sR, sM, e; airAt(q - R_G, sR, sM, e); float m = (r * S.y + t * c) / q; float3 s = exp(-e * dt);
    float3 many = tB.SampleLevel(sLin, float2(m * 0.5 + 0.5, sqrt(saturate((q - R_G) / (R_T - R_G)))), 0).rgb;
    L += T * (1 - s) / max(e, 1e-12) * (passed(tA, q, m) * (sR * pR + sM * pM) + many * (sR + sM)); T *= s; }
  return L * E; }
[numthreads(8, 8, 1)] void CS_SkyTab(uint3 id : SV_DispatchThreadID) {
  float3 d = skyDir((id.xy + 0.5) / float2(192, 108)); d.y = max(d.y, 0.0005); d = normalize(d); float3 L = skyLight(d, normalize(skySun.xyz), srcSun.rgb * PI);
  if (moonUp.w > 0.001) L += skyLight(d, normalize(moonDir.xyz), srcMoon.rgb * PI); out2[id.xy] = float4(L + srcMoon.w * float3(0.8, 0.95, 1.2), 1); }
float3 skyIn_(float3 d) { float2 uv = skyUV(d); uv.y = clamp(uv.y, 0.5 + 0.6 / 108, 1 - 0.5 / 108); return skyTab.SampleLevel(sRep, uv, 0).rgb; }

// What lights the land this frame. First the sun as it arrives here and at the clouds, then (once the sky map is drawn) the whole sky boiled down to nine numbers.
[numthreads(1, 1, 1)] void CS_EnvSun(uint3 id : SV_DispatchThreadID) {
  float r = R_G + clamp(camPos.y, 2, 4000), rc = R_G + cloud.z + 500; float3 S = normalize(skySun.xyz), M = normalize(moonDir.xyz);
  float3 sun = srcSun.rgb * passed(tA, r, S.y), moon = srcMoon.rgb * passed(tA, r, M.y); bool isSun = srcSun.w > 0.5; float3 key = isSun ? sun : moon;
  envOut[E_SUN] = float4(key * sunCol.w, 1); envOut[E_CLOUDSUN] = float4(isSun ? srcSun.rgb * passed(tA, rc, S.y) : srcMoon.rgb * passed(tA, rc, M.y), 0);
  envOut[E_WSUN] = float4(key * sunCol.w, 1); if (jit.w == 0 && !(envOut[E_EYE].x > 0)) envOut[E_EYE] = float4(1, dirt.y, 0, 0);
    envOut[E_EYE].y = dirt.y / max(envOut[E_EYE].x, 1e-6);
  float3 a = 0; for (int k = 0; k < 32; k++) { float y = (k + 0.5) / 32, s = sqrt(1 - y * y), p = k * 2.399963; a += skyIn_(float3(cos(p) * s, y, sin(p) * s)) / 32; }
    envOut[E_AMB] = float4(a, 1); }
[numthreads(8, 8, 1)] void CS_EnvMap(uint3 id : SV_DispatchThreadID) {   // the sky with its clouds, over the average ground, on an unfolded octahedron
  float3 d = unocta((id.xy + 0.5) / 128); float3 c = skyIn_(float3(d.x, max(d.y, 0.002), d.z)); if (d.y > 0.012) {
    float4 k = cloudsAlong(d, id.xy, normalize(srcSun.w > 0.5 ? skySun.xyz : moonDir.xyz));
    c = c * k.a + k.rgb; }
  if (d.y < 0) { float3 g = float3(0.115, 0.115, 0.06) * (env[E_SUN].rgb * saturate(sunDir.y) * 0.6 + env[E_AMB].rgb); c = lerp(c, g, saturate(-d.y * 12)); }
    out2[id.xy] = float4(c, 1); }
[numthreads(1, 1, 1)] void CS_Env(uint3 id : SV_DispatchThreadID) {
  float3 s[9]; float3 up = 0, hor = 0; int k; for (k = 0; k < 9; k++) s[k] = 0; const int N = 512; float hw = 0;
  for (k = 0; k < N; k++) { float y = 1 - 2 * (k + 0.5) / N, q = sqrt(1 - y * y), p = k * 2.399963;
    float3 n = float3(cos(p) * q, y, sin(p) * q), L = min(envMap.SampleLevel(sLin, octa(n), 0).rgb, 50) * 4 * PI / N;
    s[0] += L * 0.282095; s[1] += L * 0.488603 * n.y; s[2] += L * 0.488603 * n.z; s[3] += L * 0.488603 * n.x; s[4] += L * 1.092548 * n.x * n.y;
      s[5] += L * 1.092548 * n.y * n.z;
    s[6] += L * 0.315392 * (3 * n.z * n.z - 1); s[7] += L * 1.092548 * n.x * n.z; s[8] += L * 0.546274 * (n.x * n.x - n.y * n.y); if (y > 0) up += L * y / PI;
      if (y > 0 && y < 0.12) { hor += L; hw += 4 * PI / N; } }
  for (k = 0; k < 9; k++) envOut[E_SH + k] = float4(s[k], 0); envOut[E_WSKY] = float4(up, 0); envOut[E_WHOR] = float4(hor / max(hw, 1e-5), 0);
  envOut[E_FOG] = float4(proj.w > 0 ? rawFog.rgb * 0.5 * (up + env[E_SUN].rgb * saturate(sunDir.y)) : hor / max(hw, 1e-5), rawFog.w); }

// ---------------------------------------------------------------- shadows: sharp where they touch what casts them, softer with distance, as the size of the sun makes them
static const float SUN_R = 0.00465;   // half the angle of the sun, in radians
float2 spin(int k, int n, float a) { float r = sqrt((k + 0.5) / n), t = k * 2.399963 + a; return float2(cos(t), sin(t)) * r; }
float shTap(int c, float2 uv) { return c == 0 ? shadow0.SampleLevel(sPoint, uv, 0) : c == 1 ? shadow1.SampleLevel(sPoint, uv, 0) : shadow2.SampleLevel(sPoint, uv, 0); }
float4x4 shMat(int c) { return c == 0 ? shadowM[0] : c == 1 ? shadowM[1] : shadowFar; }
int shFind(float3 wp, out float3 s) { for (int c = 0; c < 3; c++) { s = mul(shMat(c), float4(wp, 1)).xyz; float m = c == 2 ? 0.002 : 0.02;
  if (all(s.xy > m) && all(s.xy < 1 - m) && s.z < 1) return c; } return -1; }
float shFast(float3 wp) { if (sunCol.w == 0) return 1; float3 s; int c = shFind(wp, s); return c < 0 ? 1 : step(s.z - 0.0005, shTap(c, s.xy)); }
float sunSeen(float3 wp, float3 N, float noise) {
  if (sunCol.w == 0) return 1; float3 s; int c = shFind(wp, s); if (c < 0) return 1; float half_ = cascade[c], tx = cascade.w, len = cascadeZ[c], cell = 2 * half_ * tx;
  float nl = dot(N, sunDir.xyz); s = mul(shMat(c), float4(wp + N * cell * (1.2 + 1.5 * (1 - saturate(nl))) , 1)).xyz; float a = noise * TAU_, z = s.z - cell * 1.0 / len;
  float reach = min(60 * SUN_R, 0.35) / (2 * half_); reach = max(reach, 2 * tx); float sum = 0, n = 0; int k;
  for (k = 0; k < 8; k++) { float b = shTap(c, s.xy + spin(k, 8, a) * reach); if (b < z) { sum += b; n++; } } if (n == 0) return 1;
  float gap = max(z - sum / n, 0) * len, w = max(gap * SUN_R / (2 * half_), 0.75 * tx); if ((int)dirt.z & 1) w = 1.5 * tx; float lit = 0;
  for (k = 0; k < 12; k++) lit += step(z, shTap(c, s.xy + spin(k, 12, a) * w)); return lit / 12; }
float zAt(float2 uv) { float d = gDep.SampleLevel(sPoint, uv, 0); return d <= 0 ? 1e5 : proj.z / d; }
float touching(float3 wp, float dist, float noise) {   // the last hand's breadth, finer than a shadow map can hold: walk toward the sun across the picture
  if (dist > 40 || sunCol.w == 0) return 1; float len = 0.05 + dist * 0.014; for (int k = 0; k < 8; k++) { float3 q = wp + sunDir.xyz * len * (k + noise) / 8;
    float4 c = mul(viewProj, float4(q, 1));
    // what touches shades fully, what stands off a little less
    if (c.w < 0.03) return 1; float2 uv = float2(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5); if (any(uv < 0) || any(uv > 1)) return 1; float g = c.w - zAt(uv);
      if (g > 0.004 + dist * 0.0012 && g < 0.012 + len * 0.3) return (float)k / 8; }
  return 1; }

// ---------------------------------------------------------------- surfaces: written down first, lit once per pixel afterwards
struct Surf { float3 d, N; float rough, metal, through, sun, open, day; }; static Surf seen_;
float4 light(float3 d, float alpha, float3 N, float rough, float metal, float through, VO i) {
  if (through > 0 && d.g > d.r) {   // a living leaf: chlorophyll leaves red at about half of green and blue at about a third (measured spectra; ledger: leafRed, leafBlue)
    d.r = max(d.r, d.g * 0.52); d.b = clamp(d.b, d.g * 0.22, d.g * 0.40); }
  // bumps too fine to see roughen it
  float3 nx = ddx(N), ny = ddy(N); float a = rough * rough, v = min(0.3183 * (dot(nx, nx) + dot(ny, ny)), 0.18); rough = pow(saturate(a * a + v), 0.25);
  seen_.d = d; seen_.N = N; seen_.rough = rough; seen_.metal = metal; seen_.through = through; seen_.sun = prm.w == 0 ? 1 : selfShadow; seen_.open = hollow;
    seen_.day = daylight(i.wp); return float4(0, 0, 0, alpha); }
float3 lit(Surf s, float3 wp, float vis, float ao, float3 bounce) {
  float3 V = normalize(camPos.xyz - wp), L = sunDir.xyz, H = normalize(V + L), sunL = env[E_SUN].rgb * vis * cloudShadow(wp) * s.day * s.sun, skyT = 1;
    float under = min(sigma.w - wp.y, 30);
  if (under > 0 && dot(wp.xz - camPos.xz, wp.xz - camPos.xz) < 8100) { float3 k = exp(-sigma.xyz * under / max(L.y, 0.25));
    sunL *= k * lerp(1, caustic(wp.xz, camPos.w) * 0.9, smoothstep(0, 1.4, under)); skyT = exp(-sigma.xyz * under * 1.4); }
  float3 diff = s.d * (1 - s.metal), f0 = lerp(0.04, s.d, s.metal);
    float nl = saturate(dot(s.N, L)), nv = saturate(abs(dot(s.N, V)) + 1e-4), nh = saturate(dot(s.N, H)), lh = saturate(dot(L, H));
  float a2 = pow(s.rough, 4), den = nh * nh * (a2 - 1) + 1, D = a2 / (PI * den * den), G = 0.5 / max(nl * sqrt(a2 + (1 - a2) * nv * nv) +
    nv * sqrt(a2 + (1 - a2) * nl * nl), 1e-6);
  float3 F = f0 + (1 - f0) * pow(1 - lh, 5), c = sunL * nl * (diff * (1 - F) + PI * F * min(D * G, 200));
  // a film of water lies over the surface: its own sharp glint, and a little less light for what is beneath
  float wet = air.x * saturate(s.N.y * 0.8 + 0.45) * s.open * (under > 0 ? 0 : 1);
  if (wet > 0.02) { float aw = 0.0225, dw = nh * nh * (aw - 1) + 1, fw = (0.02 + 0.98 * pow(1 - lh, 5)) * wet;
    c = c * (1 - fw) + sunL * nl * PI * fw * min(aw / (PI * dw * dw) * 0.25 / max(lh * lh, 0.01), 60); }
  // light that bounces about in a crease takes its colour (Jimenez 2016)
  float3 mb = max(ao, ((ao * (2.0404 * s.d - 0.3324) + (-4.7951 * s.d + 0.6417)) * ao + (2.7552 * s.d + 0.6903)) * ao);
  float3 amb = shLight(s.N) * skyT * s.day; float occ = s.open; c += diff * (amb * mb * occ + bounce);
  if (s.through > 0) {   // light coming through a leaf is yellower than light off it, and strongest when you look toward the sun
    float3 t = s.d * float3(1.25, 1.35, 0.42) * s.through; float back = saturate(dot(-s.N, L)), ahead = pow(saturate(dot(-V, L)), 4);
    c += sunL * t * (back * 0.85 + ahead * 0.55 * (0.25 + back)); c += t * shLight(-s.N) * skyT * s.day * ao * occ * 0.55; }
  float3 R = reflect(-V, s.N); 
  // Karis 2013
  float4 r4 = s.rough * float4(-1, -0.0275, -0.572, 0.022) + float4(1, 0.0425, 1.04, -0.04); float a004 = min(r4.x * r4.x, exp2(-9.28 * nv)) * r4.x + r4.y;
    float2 ab = float2(-1.04, 1.04) * a004 + r4.zw;
  float3 env_ = lerp(skySeen(R), shLight(R), saturate(s.rough * 2.2 - 0.35)); if (R.y < 0) env_ = lerp(env_, shLight(R), saturate(-R.y * 5));
    c += env_ * (f0 * ab.x + ab.y) * ao * ao * occ * skyT * s.day;
  if (wet > 0.02) c += skySeen(R) * (0.02 + 0.98 * pow(1 - nv, 5)) * wet * ao * ao * occ * s.day;
  if (counts.x > 0) c += lampLight(wp, s.N) * s.d * occ * env[E_EYE].y; return c; }
float3 throughAir(float3 c, float3 wp) { if (proj.w > 0) { float3 s = wp - camPos.xyz; float d = length(s);
  float3 T = exp(-sigma.xyz * d); return c * T + fogCol.rgb * depths(s / max(d, 1e-3), d) * (1 - T); } return hazed(c, wp); }

struct VOP { VO v; float3 now : TEXCOORD7; float3 old : TEXCOORD8; }; struct Pages { float4 hdr : SV_Target0, alb : SV_Target1, nrm : SV_Target2;
  float2 mov : SV_Target3; float4 ext : SV_Target4; };
VOP bothMesh(VI v) { VOP o; o.v = VS_Mesh(v); float3 p = o.v.wp; float4 c = mul(vpNow, float4(p, 1)); o.now = c.xyw;
  if (wasOn.x > 0) p = float3(dot(was[0], float4(v.p, 1)), dot(was[1], float4(v.p, 1)), dot(was[2], float4(v.p, 1)));   // a single thing that moved: only its place differs
  else if (misc.z > 0 && c.w < 40 && p.y > -5000) { lastFrame(); float3 n, b; p = worldPos(v, n, b); if (p.y < -5000) p = o.v.wp; }
  c = mul(vpWas, float4(p, 1)); o.old = c.xyw; return o; }
VI fetch(uint id, float3 p, float3 n, float2 uv, float3 c, float4 ex) { VI v = (VI)0; v.p = p; v.n = n; v.uv = uv; v.c = c; v.ex = ex; uint a = id * 80;
  v.m0 = asfloat(pool.Load4(a));
  v.m1 = asfloat(pool.Load4(a + 16)); v.m2 = asfloat(pool.Load4(a + 32)); v.ic = asfloat(pool.Load4(a + 48)); v.aux = asfloat(pool.Load4(a + 64)); return v; }
struct VIP { float3 p : POSITION, n : NORMAL; float2 uv : TEXCOORD0; float3 c : COLOR0; float4 ex : TEXCOORD1; uint j : J0; };
VOP PV_Mesh(VI v) { return bothMesh(v); }
VOP PV_MeshP(VIP i) { return bothMesh(fetch(i.j, i.p, i.n, i.uv, i.c, i.ex)); }
float4 PV_DepthP(VIP i) : SV_Position { VI v = fetch(i.j, i.p, i.n, i.uv, i.c, i.ex); float3 n, b; return mul(viewProj, float4(worldPos(v, n, b), 1)); }
float2 moved(float3 a, float3 b) { return b.z <= 0 ? 0 : (b.xy / b.z - a.xy / a.z) * float2(0.5, -0.5); }
Pages write(VOP i, float4 hdr, bool lit_) { Pages o; o.hdr = hdr; o.alb = float4(sqrt(saturate(seen_.d)), seen_.through);
  o.nrm = float4(octa(seen_.N), seen_.rough, lit_ ? 1 : 0); o.mov = moved(i.now, i.old);
  o.ext = float4(seen_.sun, seen_.open, seen_.day, seen_.metal); return o; }
Pages PP_Ground(VOP i) { PS_Ground(i.v); return write(i, float4(emissive.rgb * env[E_EYE].y, 1), true); }
Pages PP_Std(VOP i, bool f : SV_IsFrontFace) { PS_Std(i.v, f); return write(i, float4(emissive.rgb * env[E_EYE].y, 1), true); }
Pages PP_Basic(VOP i) { seen_ = (Surf)0; seen_.N = float3(0, 1, 0); return write(i, float4(PS_Basic(i.v).rgb, 1), false); }
float4 PP_StdClear(VOP i, bool f : SV_IsFrontFace) : SV_Target { float4 c = PS_Std(i.v, f); float n = ign(i.v.pos.xy, jit.z);
  return float4(throughAir(lit(seen_, i.v.wp, sunSeen(i.v.wp, seen_.N, n), 1, 0) + emissive.rgb * env[E_EYE].y, i.v.wp), c.a); }
float4 PP_Points(PO i) : SV_Target { return PS_Points(i); } float4 PP_Fly(PO i) : SV_Target { return PS_Fly(i); } float4 PP_Line(LO i) : SV_Target { return PS_Line(i); }
float4 PP_BasicClear(VOP i) : SV_Target { return PS_Basic(i.v); }
struct Two { float4 c : SV_Target0; float2 m : SV_Target1; };
Two PP_Water(WO i) { Two o; o.c = PS_Water(i); float4 a = mul(vpNow, float4(i.w, 1)), b = mul(vpWas, float4(i.w, 1));
  o.m = moved(a.xyw, b.xyw); return o; }
float4 PP_Stars(PO i) : SV_Target { float4 c = PS_Stars(i); return float4(c.rgb * 1.4 / env[E_EYE].x, c.a); }
Two PP_Sky(SO i) {
  float2 q = i.ndc - jit.xy; float3 dir = normalize(camFwd.xyz + camRight.xyz * q.x / proj.x + camUp.xyz * q.y / proj.y), S = normalize(skySun.xyz); Two o;
    float4 a = mul(vpNow, float4(dir, 0)), b = mul(vpWas, float4(dir, 0));
  o.m = moved(a.xyw, b.xyw); if (proj.w > 0) { o.c = float4(fogCol.rgb * depths(dir, 60), 1); return o; } float3 c = skyIn_(dir), m = 0; if (dir.y > -0.01) { m = moonAt(dir, c);
    m = min(m * 1.5, 2.5 / env[E_EYE].x); }
  float cs = dot(dir, S), an = acos(min(cs, 1)); if (cs > 0.99 && srcSun.w > 0.5) c += srcSun.rgb * PI / 6.79e-5 * passed(tA, R_G + clamp(camPos.y, 2, 4000),
    dir.y) * smoothstep(SUN_R * 1.08, SUN_R * 0.94, an) * (0.4 + 0.6 * sqrt(saturate(1 - an * an / (SUN_R * SUN_R)))) * step(0, dir.y);
  c += m; if (dir.y > 0.006) { float4 k = cloudsAlong(dir, i.pos.xy + fmod(jit.z, 16) * 5.588, normalize(srcSun.w > 0.5 ? skySun.xyz : moonDir.xyz)); c = c * k.a + k.rgb; }
  float od = haze.z * haze.w / max(dir.y, 0.02); c = lerp(env[E_WHOR].rgb * 0.5 + env[E_WSKY].rgb * 0.5, c, exp(-od)); o.c = float4(min(c, 30000), 1); return o; }

// ---------------------------------------------------------------- light the land
float3 placeOf(float2 uv, float z) { float2 n = float2(uv.x * 2 - 1, 1 - uv.y * 2) - jit.xy;
  return camPos.xyz + (camFwd.xyz + camRight.xyz * n.x / proj.x + camUp.xyz * n.y / proj.y) * z; }
float4 PP_Light(SO i) : SV_Target {
  int3 p = int3(i.pos.xy, 0); float d = gDep.Load(p); float4 nr = gNrm.Load(p); if (d <= 0 || nr.a < 0.2) return 0; float z = proj.z / d; float3 wp = placeOf(i.ndc, z);
    float4 al = gAlb.Load(p), ex = gExt.Load(p);
  Surf s; s.d = al.rgb * al.rgb; s.through = al.a; s.N = unocta(nr.xy); s.rough = nr.z; s.sun = ex.x; s.open = ex.y; s.day = ex.z; s.metal = ex.w;
    float n = ign(i.pos.xy, jit.z);
  // the half-size occlusion, taken only from neighbours at this depth
  float2 hs = size.xy * 0.5, h = i.ndc * hs - 0.5, b = floor(h), f = h - b; float4 ao = 0; float w = 1e-5;
  for (int k = 0; k < 4; k++) { int2 o = int2(k & 1, k >> 1); int2 q = clamp(int2(b) + o, 0, int2(hs) - 1); float zq = proj.z / max(gDep.Load(int3(q * 2, 0)), 1e-7);
    float2 g = o ? f : 1 - f; float ww = (g.x * g.y + 0.02) * exp(-abs(zq - z) / (0.03 * z + 0.02) * 2); ao += aoT.Load(int3(q, 0)) * ww; w += ww; } ao /= w;
    if (w < 1e-4) ao = float4(0, 0, 0, 1);
  bool back = dot(s.N, sunDir.xyz) <= 0 && s.through <= 0; float vis = back ? 0 : sunSeen(wp, s.N, n);
    if (vis > 0 && !((int)dirt.z & 1)) vis *= s.through > 0 ? lerp(1, touching(wp, length(wp - camPos.xyz), n), 0.6) : touching(wp, length(wp - camPos.xyz), n);
  return float4(throughAir(lit(s, wp, vis, ao.a, ao.rgb), wp), 1); }

// ---------------------------------------------------------------- how much of the sky each spot sees, and the light its neighbours throw on it (visibility bitmask, Therrien 2023)
static const float CANOPY = 16;   // metres: about the height of a crown, so half the sky is seen through what stands this close
float4 PP_Ao(SO i) : SV_Target {
  int2 p = int2(i.pos.xy) * 2; float d = gDep.Load(int3(p, 0)); float4 nr = gNrm.Load(int3(p, 0)); if (d <= 0) return float4(0, 0, 0, 1); float z = proj.z / d;
    float2 uv = (p + 0.5) / size.xy;
  float3 P = placeOf(uv, z) - camPos.xyz, V = -normalize(P), N = unocta(nr.xy); P += N * (0.002 + z * 0.0015);
    float n1 = ign(i.pos.xy, jit.z), n2 = frac(n1 * 7.13 + jit.z * 0.618034), R = 2.2, thick = 0.12 + z * 0.01;
  float2 px = R * float2(proj.x, proj.y) / z * 0.5; px *= min(1, 0.35 / max(px.x, px.y)); uint bits = 0; float3 col = 0; float phi = n1 * PI;
    float2 dir = float2(cos(phi), sin(phi));
  float3 D = camRight.xyz * dir.x + camUp.xyz * dir.y, ax = normalize(cross(D, V)), T = cross(V, ax), pN = N - ax * dot(N, ax);
    float ln = length(pN), cn = clamp(dot(pN, V) / max(ln, 1e-4), -1, 1), an = sign(dot(pN, T)) * acos(cn);
  for (int side = 0; side < 2; side++) for (int k = 0; k < 7; k++) { float s = (k + n2) / 7; s = s * s + 0.004;
    float2 u = uv + (side ? 1 : -1) * float2(dir.x, -dir.y) * px * s; if (any(u < 0) || any(u > 1)) continue; float zs = zAt(u);
    if (zs > 9e4) continue; float3 q = placeOf(u, zs) - camPos.xyz - P, bk = q - V * thick; float l = length(q); float sg = side ? 1 : -1;
    float2 h = float2(acos(clamp(dot(q / l, V), -1, 1)), acos(clamp(dot(normalize(bk), V), -1, 1))); h = saturate((sg * h - an + PI / 2) / PI); if (h.x > h.y) h = h.yx;
    uint a = (uint)min(h.x * 32, 31), c = (uint)ceil((h.y - h.x) * 32); uint m = c == 0 ? 0 : (0xFFFFFFFFu >> (32 - min(c, 32u))) << a, fresh = m & ~bits; bits |= m;
    if (fresh && jit.w > 0) { float4 w = mul(vpWas, float4(camPos.xyz + P + q, 1)); float2 o = float2(w.x / w.w * 0.5 + 0.5, 0.5 - w.y / w.w * 0.5);
      float3 Ns = unocta(gNrm.SampleLevel(sPoint, u, 0).xy);
      if (w.w > 0 && all(o > 0) && all(o < 1)) col += min(tA.SampleLevel(sLin, o, 0).rgb,
        8 * env[E_WSKY].g + 2 * env[E_SUN].g) * (countbits(fresh) / 32.0) * saturate(dot(N, q / l)) * saturate(dot(Ns, -q / l) * 1.2 + 0.1); } }
  float ao = 1 - countbits(bits) / 32.0, open_ = 1; float3 wp = camPos.xyz + P;
  if (sunCol.w > 0) { float sum = 0; for (int k = 0; k < 8; k++) { float2 q = spin(k, 8, n2 * TAU_) * CANOPY; sum += shFast(wp + float3(q.x, 0.6 + 0.2 * length(q), q.y)); }
    open_ = lerp(0.16, 1, sum / 8); }   // under trees most of the sky is leaves: the gaps toward the sun over a tree's height all round stand for the gaps in every direction
  return float4(col * 1.6, ao * open_); }
float4 PP_AoSoft(SO i) : SV_Target { int2 p = int2(i.pos.xy); float z = proj.z / max(gDep.Load(int3(p * 2, 0)), 1e-7); float4 s = tB.Load(int3(p, 0)); float w = 1;
  int2 m = int2(size.xy * 0.5) - 1;
  for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { if (!x && !y) continue; int2 q = clamp(p + int2(x, y), 0, m);
    float zq = proj.z / max(gDep.Load(int3(q * 2, 0)), 1e-7), ww = exp(-abs(zq - z) / (0.02 * z + 0.01) - (x * x + y * y) * 0.12); s += tB.Load(int3(q, 0)) * ww; w += ww; }
  return s / w; }

// ---------------------------------------------------------------- haze: light and shade in the air itself, in 128 x 72 x 64 cells that grow with distance
static const float3 CELLS = float3(128, 72, 64); float cellZ(float w) { return HAZE_NEAR * pow(HAZE_FAR / HAZE_NEAR, w); }
[numthreads(4, 4, 4)] void CS_Haze(uint3 id : SV_DispatchThreadID) {
  float n = ign(id.xy + id.z * 3.7, jit.z), z = cellZ((id.z + n) / CELLS.z); float2 q = float2((id.x + 0.5) / CELLS.x * 2 - 1, 1 - (id.y + 0.5) / CELLS.y * 2);
    float3 ray = camFwd.xyz + camRight.xyz * q.x / proj.x + camUp.xyz * q.y / proj.y, wp = camPos.xyz + ray * z, dir = normalize(ray);
  float3 sR, sM, e; airAt(wp.y, sR, sM, e); float fog = haze.z * exp(-max(wp.y - camPos.y, -10) / haze.w);
    if (mist.x > 0) fog += mist.x * exp(-max((wp.y - mist.y) / mist.z, -2)); sM += fog * 0.98; e += fog; float c = dot(dir, sunDir.xyz);
  // air under a closed canopy sees little sky: one probe a frame, gathered over time
  float2 at = spin((int)(n * 8), 8, n * 40) * CANOPY; float under = shFast(wp + float3(at.x, 1, at.y));
  float3 L = env[E_SUN].rgb * PI * shFast(wp) * cloudShadow(wp) * (sR * rayPhase(c) + sM * mieP(c));
  L += (sR + sM) * (env[E_SH].rgb * 0.282095) * lerp(0.16, 1, under); float4 v = float4(L, dot(e, 1.0 / 3));
  float zc = cellZ((id.z + 0.5) / CELLS.z); float4 w = mul(vpWas, float4(camPos.xyz + ray * zc, 1));
    float3 u = float3(w.x / w.w * 0.5 + 0.5, 0.5 - w.y / w.w * 0.5, hazeW(w.w));
    if (jit.w > 0 && w.w > 0 && all(u > 0) && all(u < 1)) v = lerp(hazeWas.SampleLevel(sLin, u, 0), v, 0.08);
  out3[id] = v; }
[numthreads(8, 8, 1)] void CS_HazeSum(uint3 id : SV_DispatchThreadID) {
  float2 q = float2((id.x + 0.5) / CELLS.x * 2 - 1, 1 - (id.y + 0.5) / CELLS.y * 2); float k = length(float3(q.x / proj.x, q.y / proj.y, 1)), T = 1, was_ = 0; float3 L = 0;
  for (int j = 0; j < 64; j++) { float z = cellZ((j + 1) / CELLS.z), dt = (z - was_) * k; was_ = z; float4 v = hazeWas.Load(int4(id.xy, j, 0));
    float s = exp(-v.a * dt); L += T * v.rgb * (v.a > 1e-9 ? (1 - s) / v.a : dt); T *= s; out3[uint3(id.xy, j)] = float4(L, T); } }

// ---------------------------------------------------------------- one steady picture out of many: temporal upscaling
float3 ycc(float3 c) { return float3(dot(c, float3(0.25, 0.5, 0.25)), dot(c, float3(0.5, 0, -0.5)), dot(c, float3(-0.25, 0.5, -0.25))); } float3 rgb_(float3 c) {
  float t = c.x - c.z; return float3(t + c.y, c.x + c.z, t - c.y); }
float3 squash(float3 c) { c *= env[E_EYE].x; return c / (1 + max(c.r, max(c.g, c.b))); } float3 unsquash(float3 c) {
  return c / max(1 - max(c.r, max(c.g, c.b)), 1e-4) / env[E_EYE].x; }
float3 past(float2 uv) {   // Catmull-Rom in five reads (Jimenez 2016)
  float2 p = uv * size.zw, c = floor(p - 0.5) + 0.5, f = p - c, f2 = f * f, f3 = f2 * f, w0 = f2 - 0.5 * (f3 + f), w1 = 1.5 * f3 - 2.5 * f2 + 1, w3 = 0.5 * (f3 - f2),
    w2 = 1 - w0 - w1 - w3, w12 = w1 + w2, a = (c - 1) / size.zw, b = (c + w2 / w12) / size.zw, d = (c + 2) / size.zw;
  float4 s = float4(tB.SampleLevel(sLin, float2(b.x, a.y), 0).rgb, 1) * w12.x * w0.y + float4(tB.SampleLevel(sLin, float2(a.x, b.y), 0).rgb,
    1) * w0.x * w12.y + float4(tB.SampleLevel(sLin, b, 0).rgb, 1) * w12.x * w12.y
    + float4(tB.SampleLevel(sLin, float2(d.x, b.y), 0).rgb, 1) * w3.x * w12.y + float4(tB.SampleLevel(sLin, float2(b.x, d.y), 0).rgb, 1) * w12.x * w3.y;
      return max(s.rgb / s.a, 0); }
[numthreads(8, 8, 1)] void CS_Steady(uint3 id : SV_DispatchThreadID) {
  if (any(id.xy >= (uint2)size.zw)) return; float2 uv = (id.xy + 0.5) / size.zw, at = (uv + jit.xy * float2(0.5, -0.5)) * size.xy, c = floor(at);
    int2 m = int2(size.xy) - 1; float3 sum = 0, m1 = 0, m2 = 0; float ws = 0, best = -1, wm = 0; int2 bp = int2(c);
  for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { int2 p = clamp(int2(c) + int2(x, y), 0, m); float3 s = ycc(squash(tA.Load(int3(p, 0)).rgb));
    float2 dl = (p + 0.5 - at) * (size.z / size.x); float w = exp(-1.6 * dot(dl, dl)); sum += s * w; ws += w; m1 += s; m2 += s * s; wm = max(wm, w);
    float dd = gDep.Load(int3(p, 0)); if (dd > best) { best = dd; bp = p; } }
  /* a wider ring too: far leaves are smaller than a pixel, and nine reads of them differ so much from frame to frame that the clip would tear the past into blocks */
  const float3 n1_ = m1 / 9, n2_ = m2 / 9;
  static const int2 RING[8] = {int2(-3, 0), int2(3, 0), int2(0, -3), int2(0, 3), int2(-2, -2), int2(2, -2), int2(-2, 2), int2(2, 2)};
  for (int r = 0; r < 8; r++) { float3 s = ycc(squash(tA.Load(int3(clamp(int2(c) + RING[r], 0, m), 0)).rgb)); m1 += s; m2 += s * s; }
  float2 mv = gMov.Load(int3(bp, 0)).xy, pu = uv + mv; if ((int)dirt.z & 2) pu = uv; float speed = length(mv * size.zw), quick = saturate(speed / 6);
  m1 = lerp(m1 / 17, n1_, quick); float3 sd = sqrt(max(lerp(m2 / 17, n2_, quick) - m1 * m1, 0)), now = ws > 1e-3 ? sum / ws : m1;   // on the move, only the nearest nine
  float3 o = now; float cnt = 1; if (jit.w > 0 && all(pu > 0) && all(pu < 1)) { float3 h = ycc(squash(past(pu))); float age = tB.SampleLevel(sLin, pu, 0).a;
    float g = lerp(2.2, 1.0, quick); if ((int)dirt.z & 2) g = 1e3;
    float3 e = max(sd * g, 0.0015), v = (h - m1) / e; float k = max(abs(v.x), max(abs(v.y), abs(v.z))); if (k > 1) h = m1 + (h - m1) / k;
      cnt = min(age + 1, lerp(24, 10, saturate(speed / 20))); if (k > lerp(2.5, 1.5, quick)) cnt = min(cnt, lerp(6, 3, quick));
    float a = saturate(max(1 / cnt, 0.03) * lerp(0.35, 1, wm)); a = max(a, 1 / (cnt + 1) * 0.5); if ((int)dirt.z & 4) a = 1;
    o = lerp(h, now, a); }
  /* what has only just come into sight has no past to steady it: show it a little soft for two or three frames rather than as loose grains */
  if (cnt < 4 && !((int)dirt.z & 4)) o = lerp(o, n1_, (4 - cnt) / 3 * 0.85);
  out2[id.xy] = float4(unsquash(clamp(rgb_(o), 0, 0.9998)), cnt); }

// ---------------------------------------------------------------- the eye, the glow of the lens and the film
static const float3 LUMA = float3(0.2126, 0.7152, 0.0722);
[numthreads(8, 8, 1)] void CS_Bins(uint3 id : SV_DispatchThreadID) { uint2 p = id.xy * 2 + 1; if (any(p >= (uint2)size.xy)) return;
  float l = dot(tA.Load(int3(p, 0)).rgb, LUMA); uint b = l < 1e-6 ? 0 : (uint)clamp((log2(l) + 16) / 30 * 254 + 1, 1, 255);
  float2 c = (p / size.xy - 0.5) * 2; uint o; InterlockedAdd(bins[b], (uint)(16 * exp(-dot(c, c) * 0.8)) + 1, o); }   // what lies ahead counts more than the edge of sight
[numthreads(1, 1, 1)] void CS_Eye(uint3 id : SV_DispatchThreadID) {
  uint n = 0, k; for (k = 1; k < 256; k++) n += bins[k]; float lo = n * 0.35, hi = n * 0.95, at = 0, sum = 0, w = 0; for (k = 1; k < 256; k++) {
    float c = bins[k], a = max(at, lo), b = min(at + c, hi); if (b > a) { sum += (b - a) * ((k - 0.5) / 254 * 30 - 16); w += b - a; } at += c; }
  for (k = 0; k < 256; k++) bins[k] = 0; float l = w > 0 ? sum / w : -3, was_ = envOut[E_EYE].z; if (jit.w == 0) was_ = l;
    else was_ += (l - was_) * (1 - exp(-dirt.x * (l > was_ ? 2.5 : 0.9)));
  // the eye does not make night into day
  float ev = 0.52 * exp2(-was_) * exp2(0.36 * max(was_ + 1.5, 0) + 0.14 * min(was_ + 1.5, 0) + 0.36 * min(was_ + 4, 0));
    envOut[E_EYE] = float4(clamp(ev, 0.12, 400), dirt.y / clamp(ev, 0.12, 400), was_, srcSun.w); }
[numthreads(8, 8, 1)] void CS_Down(uint3 id : SV_DispatchThreadID) {   // 13 reads (Jimenez 2014)
  float2 d, s; out2.GetDimensions(d.x, d.y); tA.GetDimensions(s.x, s.y); float2 u = (id.xy + 0.5) / d, t = 1 / s; float3 c = tA.SampleLevel(sLin, u, 0).rgb * 0.125;
    for (int k = 0; k < 4; k++) { float2 o = float2(k & 1 ? 1 : -1, k & 2 ? 1 : -1);
    c += tA.SampleLevel(sLin, u + o * t, 0).rgb * 0.125 + tA.SampleLevel(sLin, u + o * t * 2, 0).rgb * 0.03125; }
      c += (tA.SampleLevel(sLin, u + float2(2, 0) * t, 0).rgb + tA.SampleLevel(sLin, u - float2(2, 0) * t, 0).rgb + tA.SampleLevel(sLin, u + float2(0, 2) * t,
      0).rgb + tA.SampleLevel(sLin, u - float2(0, 2) * t, 0).rgb) * 0.0625;
  out2[id.xy] = float4(min(c, 3000 / env[E_EYE].x), 1); }
[numthreads(8, 8, 1)] void CS_Up(uint3 id : SV_DispatchThreadID) { float2 d, s; out2.GetDimensions(d.x, d.y); tB.GetDimensions(s.x, s.y);
  float2 u = (id.xy + 0.5) / d, t = 1 / s; float3 c = 0;
  for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) c += tB.SampleLevel(sLin, u + float2(x, y) * t, 0).rgb * (2 - abs(x)) * (2 - abs(y)) / 16;
    out2[id.xy] = float4(lerp(tA.Load(int3(id.xy, 0)).rgb, c, 0.55), 1); }
float3 film(float3 c) {   // AgX (Sobotka), the short form by Wrensch: bright colours pass to white as film does, instead of clipping
  c = float3(dot(c, float3(0.842479, 0.0784336, 0.0792237)), dot(c, float3(0.0423282, 0.878469, 0.0791661)), dot(c, float3(0.0423757, 0.0784336, 0.879143)));
    c = saturate((log2(max(c, 1e-10)) + 12.47393) / 16.5);
  // a little of the contrast a print has
  float3 a = c * c, b = a * a; c = 15.5 * b * a - 40.14 * b * c + 31.96 * b - 6.868 * a * c + 0.4298 * a + 0.1191 * c - 0.00232; float l = dot(c, LUMA);
    c = pow(max(c, 0), 1.46); l = pow(l, 1.46); c = l + (c - l) * 1.12;
  return saturate(float3(dot(c, float3(1.196879, -0.0980209, -0.0990297)), dot(c, float3(-0.0528969, 1.151903, -0.0989612)), dot(c, float3(-0.0529716, -0.0980435,
    1.151074)))); }
float4 PP_Film(SO i) : SV_Target { int3 p = int3(i.pos.xy, 0); float e = env[E_EYE].x;
  float3 c = squash(tA.Load(p).rgb), a = squash(tA.Load(p, int2(1, 0)).rgb), b = squash(tA.Load(p, int2(-1, 0)).rgb), u = squash(tA.Load(p, int2(0, 1)).rgb),
  v = squash(tA.Load(p, int2(0, -1)).rgb);
  c = clamp(c + (c - (a + b + u + v) * 0.25) * 0.35, min(c, min(min(a, b), min(u, v))), max(c, max(max(a, b), max(u, v)))); c = unsquash(c);
  float3 glow = tB.SampleLevel(sLin, i.ndc, 0).rgb; c = lerp(c, glow, 0.045) * e;
  // the eye also settles spot by spot: a shaded place is seen a little brighter, a glaring one a little darker
  float mid = exp2(env[E_EYE].z), here = max(dot(glow, LUMA), 1e-6) / mid;
  c *= here < 1 ? min(pow(here, -0.17), 1.9) : max(pow(here, -0.15), 0.6);
  // by moonlight the eye sees almost without colour, and bluish (Purkinje)
  float rods = saturate((-5 - env[E_EYE].z) / 4), y = dot(c, float3(0.12, 0.55, 0.33)); c = lerp(c, y * float3(0.80, 0.98, 1.25), rods * 0.7);
  float n = ign(i.pos.xy, jit.z) - 0.5; return float4(film(c) + n / 255, 1); }
float4 PP_Pane(SO i) : SV_Target { return float4(film(tA.SampleLevel(sLin, i.ndc, 0).rgb * env[E_EYE].x), 1); }   // what the glass panels of the interface blur

// ---------------------------------------------------------------- which plants to draw is decided on the card (docs/architecture.md)
struct Want { float rad, lo, hi, far_; uint base, arg; float2 pad; }; struct Chunk { uint first, n, draw, pad; };
StructuredBuffer<Want> wants : register(t0); StructuredBuffer<Chunk> chunks : register(t1); RWByteAddressBuffer args : register(u0); RWByteAddressBuffer chosen : register(u1);
cbuffer Cull : register(b1) { float4 planes[6]; float4 from_; };   // from_: the player's eye, which decides the shape even in a shadow map, and the first chunk
[numthreads(64, 1, 1)] void CS_Cull(uint3 g : SV_GroupID, uint t : SV_GroupIndex) {
  Chunk c = chunks[g.x + (uint)from_.w]; if (t >= c.n) return; Want w = wants[c.draw]; uint id = c.first + t, a = id * 80;
    float4 x = asfloat(pool.Load4(a)), y = asfloat(pool.Load4(a + 16)), z = asfloat(pool.Load4(a + 32)); float3 o = float3(x.w, y.w, z.w);
  float d = length(o - from_.xyz); if ((w.hi > 0 && (d < w.lo || d >= w.hi)) || d > w.far_) return;
    float s = sqrt(max(x.x * x.x + y.x * y.x + z.x * z.x, max(x.y * x.y + y.y * y.y + z.y * z.y, x.z * x.z + y.z * y.z + z.z * z.z))); if (s <= 0) return;
  float r = w.rad * s * 1.08 + 0.35; for (int k = 0; k < 6; k++) if (dot(planes[k].xyz, o) + planes[k].w < -r) return; uint at;
    args.InterlockedAdd(w.arg * 20 + 4, 1, at); chosen.Store((w.base + at) * 4, id); }
