// What the photographic level puts in place of parts of shaders.hlsl, which includes this file only when PHOTO is defined (photo.hlsl does so). The other levels never see it.
// Everything here works in one unit of light: 1 is a white, matt surface lit by an irradiance of pi. The sun outside the air is SUN_E (photo.cpp); all else follows from it.
cbuffer Photo : register(b2) {
  float4x4 vpNow, vpWas;   // without jitter: this frame's and the last one's
  float4x4 shadowFar;      // the third and widest shadow map
  float4 jit;       // jitter in clip space x y, frame number, 1 if last frame's picture can be used
  float4 wasCam;    // last frame's camera, w its time
  float4 wasWind, wasPush;
  float4 size;      // inner width and height, outer width and height
  float4 srcSun;    // the sun outside the air, already dimmed by thick cloud; w 1 while the sun (not the moon) throws the shadows
  float4 srcMoon;   // the moon, the same; w how bright starlight and airglow are
  float4 cascade;   // half width in metres of the three shadow maps, w one over their size in texels
  float4 cascadeZ;  // metres from the near to the far end of the three shadow maps
  float4 haze;      // extinction of the haze per metre, its height scale, extra fog per metre, the fog's height scale
  float4 dirt;      // seconds since the last frame, engine exposure, fault flags, unused
};
cbuffer Was : register(b3) { float4 was[3]; float4 wasOn; };   // where a single moving thing stood last frame
StructuredBuffer<float4> env : register(t11);   // light worked out on the card this frame; the entries are named below
ByteAddressBuffer pool : register(t12);         // every standing plant, stone and limb, 80 bytes each
Buffer<float4> flexWas : register(t13); Texture2D skyTab : register(t14); Texture2D envMap : register(t15); Texture3D hazeT : register(t16);
  Texture2D<float> shadow2 : register(t23);
static const int E_SUN = 0, E_CLOUDSUN = 1, E_AMB = 2, E_WSUN = 3, E_WSKY = 4, E_WHOR = 5, E_FOG = 6, E_EYE = 7, E_SH = 8;   // E_EYE: exposure, engine scale, log light, sun up

// The game's own shaders for water, points and clouds ask for these colours by name. Here they come from the sky that was just worked out, so that one sun lights everything.
static const float4 rawFog = fogCol;
#define skySunCol env[E_CLOUDSUN]
#define skyAmb env[E_AMB]
#define wSunCol env[E_WSUN]
#define wSkyCol env[E_WSKY]
#define wHorCol env[E_WHOR]
#define fogCol env[E_FOG]
// Every vertex is worked out twice: where it is, and where it was a frame ago, so that a leaf in the wind can be followed from picture to picture.
static float4 camNow = camPos, windNow = wind, pushNow = push; static bool before = false;
struct FlexBoth { float4 Load(int i) { return before ? flexWas.Load(i) : flex.Load(i); } }; static FlexBoth flexBoth;
#define camPos camNow
#define wind windNow
#define push pushNow
#define flex flexBoth
void lastFrame() { camNow = float4(camNow.xyz, wasCam.w); windNow = wasWind; pushNow = wasPush; before = true; }

float2 octa(float3 n) { n /= abs(n.x) + abs(n.y) + abs(n.z); float2 e = n.y >= 0 ? n.xz : (1 - abs(n.zx)) * (n.xz >= 0 ? 1.0 : -1.0); return e * 0.5 + 0.5; }
float3 unocta(float2 e) { e = e * 2 - 1; float3 n = float3(e.x, 1 - abs(e.x) - abs(e.y), e.y); if (n.y < 0) n.xz = (1 - abs(n.zx)) * (n.xz >= 0 ? 1.0 : -1.0);
  return normalize(n); }
// interleaved gradient noise (Jimenez 2014)
float ign(float2 p, float k) { p += 5.588238 * fmod(k, 64); return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }
static const float TAU_ = 6.283185307;
float2 skyUV(float3 d) {   // azimuth across; height with most rows spent near the horizon
  float a = abs(d.xz).x + abs(d.xz).y < 1e-6 ? 0 : atan2(d.z, d.x) / TAU_, l = asin(clamp(d.y, -1, 1)) / 1.5707963; return float2(a, 0.5 + 0.5 * sign(l) * sqrt(abs(l))); }
float3 skyDir(float2 uv) { float l = uv.y * 2 - 1; l = sign(l) * l * l * 1.5707963; float a = uv.x * TAU_; return float3(cos(a) * cos(l), sin(l), sin(a) * cos(l)); }
float3 skySeen(float3 d) { return envMap.SampleLevel(sLin, octa(normalize(float3(d.x, max(d.y, 0.01), d.z))), 0).rgb; }   // sky and clouds as a mirror sees them
float3 shLight(float3 n) {   // light on a matt surface from the whole sky, from nine numbers (Ramamoorthi and Hanrahan 2001), divided by pi
  float3 c = env[E_SH].rgb * 0.282095 + 0.488603 * (env[E_SH + 1].rgb * n.y + env[E_SH + 2].rgb * n.z + env[E_SH + 3].rgb * n.x) * 0.6666667
    + 0.25 * (1.092548 * (env[E_SH + 4].rgb * n.x * n.y + env[E_SH + 5].rgb * n.y * n.z + env[E_SH + 7].rgb * n.x * n.z) + 0.315392 * env[E_SH + 6].rgb * (3 * n.z * n.z - 1)
    + 0.546274 * env[E_SH + 8].rgb * (n.x * n.x - n.y * n.y)); return max(c, 0); }
static const float HAZE_NEAR = 0.5, HAZE_FAR = 12000;
float hazeW(float z) { return saturate(log(max(z, HAZE_NEAR) / HAZE_NEAR) / log(HAZE_FAR / HAZE_NEAR)); }
float3 hazed(float3 c, float3 wp) {   // the air between here and there: what it swallows and what it adds
  float4 q = mul(vpNow, float4(wp, 1)); if (q.w <= 0) return c; float4 h = hazeT.SampleLevel(sLin, float3(q.x / q.w * 0.5 + 0.5, 0.5 - q.y / q.w * 0.5, hazeW(q.w)), 0);
  return c * h.a + h.rgb; }
