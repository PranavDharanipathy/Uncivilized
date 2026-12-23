#include "audio.h"
#include <windows.h>
#include <audioclient.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <atomic>
#include <mutex>
#include <thread>
#pragma comment(lib, "avrt.lib")
#pragma comment(lib, "ole32.lib")
using Microsoft::WRL::ComPtr;
Audio AU;

// ================================================================= synth (48 kHz)
static constexpr double SR = 48000; static std::vector<float> brown, white;
struct Biquad {   // same coefficient formulas as a WebAudio BiquadFilterNode
  double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  void set(Filt t, double f, double q) {
    f = clamp(f, 10, SR * 0.49); double w = TAU * f / SR, c = cos(w), s = sin(w), al = t == Filt::Band ? s / (2 * std::max(q, 1e-3)) : s / (2 * pow(10, q / 20)), a0 = 1 + al;
    if (t == Filt::Low) { b1 = 1 - c; b0 = b2 = b1 / 2; } else if (t == Filt::High) { b0 = b2 = (1 + c) / 2; b1 = -(1 + c); } else { b0 = al; b1 = 0; b2 = -al; }
    b0 /= a0; b1 /= a0; b2 /= a0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
  }
  double run(double x) { double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y + 1e-20; return y; }
};
// lp: how much treble survives the distance
struct Voice { bool osc = true, filt = false, linF = false, linA = false; Wave w = Wave::Sine; const std::vector<float>* nz = nullptr;
  double f = 440, f2 = 0, d = 0.1, g = 0.1, atk = 0.012, ff = 0, ff2 = 0, q = 1, gl = 1, gr = 1; Filt ft = Filt::Low; double t = 0, ph = 0; size_t pos = 0; Biquad bq;
  double lp = 1, lz = 0; };
static std::mutex mx; static std::vector<Voice> voices, incoming; static std::atomic<bool> stopFlag{false}, ready{false}, deaf{true}; static std::thread th;
  static std::atomic<float> volT{0.7f}, muteT{1};
struct Loop { const std::vector<float>* buf; Biquad bq; Filt t; std::atomic<float> f, gT, tau; double q, g = 0, fc = 0; size_t pos = 0; bool am = false; };
static Loop amb, wind, rainL, water, cic, leafL, surfL, leafRain, caveL; static std::atomic<float> lpT{20000}, echoT{0};
static Loop* const LOOPS[] = {&amb, &wind, &rainL, &water, &cic, &leafL, &surfL, &leafRain, &caveL};
// the echo of a cave: four combs of different lengths, each losing treble on every pass
struct Comb { std::vector<double> b; size_t i = 0; double z = 0; double run(double x) { const double o = b[i]; z += (o - z) * 0.35; b[i] = x + z * 0.78;
  if (++i >= b.size()) i = 0; return o; } };
static double echo(double x, int side) { static Comb c[2][4]; static const int LEN[] = {2205, 2689, 3163, 3727}; double s = 0; for (int k = 0; k < 4; k++) { auto& q = c[side][k];
  if (q.b.empty()) q.b.assign((size_t)LEN[k] + side * 37, 0); s += q.run(x); } return s * 0.25; }

static double blep(double p, double dp) { if (p < dp) { p /= dp; return p + p - p * p - 1; } if (p > 1 - dp) { p = (p - 1) / dp; return p * p + p + p + 1; } return 0; }
static double wave(Wave w, double p, double dp) {
  switch (w) { case Wave::Sine: return sin(p * TAU); case Wave::Triangle: return p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4; case Wave::Saw: { double q = p + 0.5;
    if (q >= 1) q -= 1; return 2 * q - 1 - blep(q, dp); } default: { double h = p + 0.5; if (h >= 1) h -= 1; return (p < 0.5 ? 1 : -1) + blep(p, dp) - blep(h, dp); } }
}
static double compGain(double lvl) {   // soft-knee compressor: -14 dB threshold, 12 dB knee, 6:1
  double db = 20 * log10(std::max(lvl, 1e-6)), o; if (db < -14) o = db; else if (db < -2) { double x = db + 14; o = db + (1 / 6.0 - 1) * x * x / 24; }
    else o = -14 + (db + 14) / 6 - 1.0; return pow(10, (o - db) / 20);
}
static void mix(float* out, int n) {
  static double vol = 0.7, mute = 1, env = 0, amPh = 0, lpc = 20000; static Biquad lpL, lpR; static const double makeup = pow(1 / compGain(1), 0.6);
  { std::lock_guard<std::mutex> l(mx); voices.insert(voices.end(), incoming.begin(), incoming.end()); incoming.clear(); }
    if (voices.size() > 160) voices.erase(voices.begin(), voices.end() - 160);
  for (Loop* l : LOOPS) { l->fc += (l->f - l->fc) * 0.1; l->bq.set(l->t, l->fc, l->q); } lpc += (lpT - lpc) * 0.2; lpL.set(Filt::Low, lpc, 1); { auto s = lpR; lpR = lpL;
    lpR.x1 = s.x1; lpR.x2 = s.x2; lpR.y1 = s.y1; lpR.y2 = s.y2; }
  std::vector<double> L(n, 0), R_(n, 0);
  for (Loop* l : LOOPS) { double k = 1 - exp(-1 / (SR * l->tau)); for (int i = 0; i < n; i++) { l->g += (l->gT - l->g) * k; double v = l->bq.run((*l->buf)[l->pos]) * l->g;
    if (++l->pos >= l->buf->size()) l->pos = 0; if (l->am) v *= 0.5 + 0.5 * sin((amPh + i / SR) * 23 * TAU); L[i] += v; R_[i] += v; } } amPh += n / SR;
  for (auto& v : voices) for (int i = 0; i < n; i++, v.t += 1 / SR) {
      if (v.t < 0) continue; if (v.t > v.d + 0.02) break; const double p = std::min(v.t / v.d, 1.0); double s, a;
      if (v.osc) { double f = v.f2 ? (v.linF ? v.f + (v.f2 - v.f) * p : v.f * pow(v.f2 / v.f, p)) : v.f, dp = f / SR; s = wave(v.w, v.ph, dp); v.ph += dp;
        if (v.ph >= 1) v.ph -= 1; } else { s = (*v.nz)[v.pos]; if (++v.pos >= v.nz->size()) v.pos = 0; }
      if (v.filt) { if ((i & 31) == 0) v.bq.set(v.ft, v.ff2 ? v.ff * pow(v.ff2 / v.ff, p) : v.ff, v.q); s = v.bq.run(s); }
      if (v.t < v.atk) a = v.linA ? v.g * v.t / v.atk : 0.0001 * pow(v.g / 0.0001, v.t / v.atk);
        else a = v.g * pow(0.0001 / v.g, std::min(1.0, (v.t - v.atk) / std::max(v.d - v.atk, 1e-4))); if (v.t > v.d) a = 0; if (v.lp < 1) { v.lz += (s - v.lz) * v.lp; s = v.lz; }
        L[i] += s * a * v.gl; R_[i] += s * a * v.gr;
    }
  voices.erase(std::remove_if(voices.begin(), voices.end(), [](Voice& v) { return v.t > v.d + 0.02; }), voices.end());
  static double wetE = 0; for (int i = 0; i < n; i++) { wetE += (echoT - wetE) * 0.0005; if (wetE < 1e-4 && echoT <= 0) break; const double l = echo(L[i], 0), r = echo(R_[i], 1);
    L[i] += l * wetE; R_[i] += r * wetE; }
  for (int i = 0; i < n; i++) { vol += (volT - vol) * 0.002; mute += (muteT - mute) * 0.0015; double l = lpL.run(L[i] * vol * mute), r = lpR.run(R_[i] * vol * mute),
    lv = std::max(fabs(l), fabs(r)); env += (lv - env) * (lv > env ? 1 - exp(-1 / (SR * 0.003)) : 1 - exp(-1 / (SR * 0.25))); double g = compGain(env) * makeup;
    out[i * 2] = (float)clamp(l * g, -1, 1); out[i * 2 + 1] = (float)clamp(r * g, -1, 1); }
}
static void audioThread() {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED); DWORD ti = 0; AvSetMmThreadCharacteristicsW(L"Pro Audio", &ti); HANDLE evt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  while (!stopFlag) {   // (re)open the default device; loops again if it is unplugged or changed
    ComPtr<IMMDeviceEnumerator> en; ComPtr<IMMDevice> dev; ComPtr<IAudioClient> ac; ComPtr<IAudioRenderClient> rc; WAVEFORMATEXTENSIBLE wf{};
      wf.Format = {WAVE_FORMAT_IEEE_FLOAT, 2, (DWORD)SR, (DWORD)SR * 8, 8, 32, 0}; UINT32 frames = 0;
    bool ok = SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en))) && SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole,
      &dev)) && SUCCEEDED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)ac.GetAddressOf()))
      && SUCCEEDED(ac->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
        300000, 0, &wf.Format, nullptr)) && SUCCEEDED(ac->SetEventHandle(evt)) && SUCCEEDED(ac->GetBufferSize(&frames)) && SUCCEEDED(ac->GetService(IID_PPV_ARGS(&rc)))
        && SUCCEEDED(ac->Start());
    if (!ok) { ready = false; for (int k = 0; k < 20 && !stopFlag; k++) Sleep(100); continue; } ready = true;
    while (!stopFlag) { WaitForSingleObject(evt, 200); UINT32 pad = 0; if (FAILED(ac->GetCurrentPadding(&pad))) break; UINT32 n = frames - pad; if (!n) continue;
      BYTE* b = nullptr; if (FAILED(rc->GetBuffer(n, &b))) break; mix((float*)b, (int)n); rc->ReleaseBuffer(n, 0); } ac->Stop();
  }
  CloseHandle(evt); CoUninitialize();
}
static void loopInit(Loop& l, const std::vector<float>& b, Filt t, float f, float g, double q, float tau, bool am = false) { l.buf = &b; l.t = t; l.f = f; l.fc = f; l.gT = g;
  l.q = q; l.tau = tau; l.am = am; }
// The noise has its own dice, so that a game that is listened to rolls exactly the same numbers as one that is not.
static void prepare() {
  if (!brown.empty()) return; uint64_t s = 0x9E3779B97F4A7C15ull; auto dice = [&] { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (double)(s >> 11) / 9007199254740992.0; };
  const int len = (int)SR * 2; double b = 0; for (int i = 0; i < len; i++) { b = (b + 0.02 * (dice() * 2 - 1)) / 1.02; brown.push_back((float)(b * 3.5));
    } for (int i = 0; i < len; i++) white.push_back((float)(dice() * 2 - 1));
  loopInit(amb, brown, Filt::Low, 420, 0.06f, 1, 1); loopInit(wind, brown, Filt::Band, 900, 0, 1, 0.1f); loopInit(rainL, white, Filt::High, 2500, 0, 1, 0.5f);
    loopInit(water, brown, Filt::Band, 500, 0, 1, 0.4f); loopInit(cic, white, Filt::Band, 5200, 0, 9, 0.8f, true); loopInit(leafL, white, Filt::Band, 3400, 0, 0.7, 0.25f);
    loopInit(surfL, brown, Filt::Low, 700, 0, 1, 0.7f);
  loopInit(leafRain, white, Filt::Band, 4200, 0, 0.8, 0.6f); loopInit(caveL, brown, Filt::Low, 140, 0, 1, 1.0f); deaf = false;
}
void Audio::init() { if (th.joinable()) return; prepare(); th = std::thread(audioThread); }
void Audio::offline() { prepare(); }
void Audio::render(int n, std::vector<float>& out) { if (deaf || th.joinable()) return; const size_t at = out.size(); out.resize(at + (size_t)n * 2); mix(out.data() + at, n); }
void Audio::shutdown() { stopFlag = true; if (th.joinable()) th.join(); }
void Audio::volume(double v) { volT = (float)v; }
void Audio::mute(bool m) { muteT = m ? 0.f : 1.f; }
bool Audio::running() { return ready; }

// ================================================================= primitives
struct Spot { double gain = 1, pan = 0, delay = 0, lp = 1; }; static Spot waiting, now; static bool hasSpot = false; static V earAt, earR{1, 0, 0};
// lasts for one effect, with everything it is made of
struct Placed { bool mine; Placed() : mine(hasSpot) { if (mine) { now = waiting; hasSpot = false; } } ~Placed() { if (mine) now = Spot{}; } };
void Audio::listen(const V& h, const V& r) { earAt = h; earR = r; }
Audio& Audio::at(const V& p, double g) {
  // sound takes its time, and the air eats the high notes first
  V d = p.clone().sub(earAt); const double L = std::max(0.4, d.length()); waiting.gain = g * std::min(1.6, 2.2 / (1 + L * 0.55)) * exp(-L * 0.006);
    waiting.pan = clamp(d.dot(earR) / L, -1, 1) * 0.85 * smooth(0.3, 2, L); waiting.delay = L / 343; waiting.lp = clamp(exp(-L * 0.022), 0.03, 1); hasSpot = true; return *this;
}
static void play(Voice v, double delay, double pan) { v.g *= now.gain; if (v.g < 0.0004) return; pan = clamp(pan + now.pan, -1, 1); v.lp = now.lp; v.t = -delay - now.delay;
  if (pan != 0) { double a = (clamp(pan, -1, 1) + 1) / 2 * PI / 2; v.gl = cos(a); v.gr = sin(a); } if (!v.osc) v.pos = (size_t)(rnd() * 0.75 * v.nz->size());
  std::lock_guard<std::mutex> l(mx); if (!deaf && incoming.size() < 400) incoming.push_back(v); }
static void tone(double f, double d, Wave w, double g, double f2 = 0, double delay = 0, double pan = 0) { Voice v; v.f = f; v.d = d; v.w = w; v.g = std::max(g, 0.0002); v.f2 = f2;
  play(v, delay, pan); }
static void burst(double d, double f, double g, Filt t = Filt::Low, bool wh = false) { Voice v; v.osc = false; v.filt = true; v.nz = wh ? &white : &brown; v.d = d; v.ff = f;
  v.g = std::max(g, 0.0002); v.ft = t; v.atk = 0; play(v, 0, 0); }
static void nz(double d, Filt t, double f, double q, double g, double f2 = 0, double delay = 0, double pan = 0) { Voice v; v.osc = false; v.filt = true;
  v.nz = t == Filt::High || f > 2000 ? &white : &brown; v.d = d; v.ff = f; v.ff2 = f2; v.q = q; v.g = std::max(g, 0.0002); v.ft = t; v.atk = std::min(0.012, d * 0.2);
  play(v, delay, pan); }
#define CNT counts[__func__]++; const Placed placed_
const Wave SI = Wave::Sine, TR_ = Wave::Triangle, SQ = Wave::Square, SA = Wave::Saw; const Filt LO = Filt::Low, HI = Filt::High, BA = Filt::Band;

// ================================================================= effects
void Audio::grip(K k, double f) {
  CNT; f = clamp(f, 0.3, 1.4); double r = rnd();
  switch (k) {
    case K::Rock: case K::Cliff: nz(0.06, HI, 3200, 0.8, 0.16 * f); tone(360 + r * 80, 0.035, TR_, 0.05 * f); break;
    case K::Vine: nz(0.28, BA, 3800, 0.6, 0.07 * f); creak(0.05 * f, 95 + r * 30, 0.35); break;
    case K::Palm: nz(0.09, BA, 1100, 1.4, 0.2 * f); tone(170, 0.06, SI, 0.08 * f, 120); break;
    case K::Stem: nz(0.16, BA, 2600, 0.8, 0.12 * f); break;
    default: tone(150 + r * 40, 0.1, SI, 0.16 * f, 90); nz(0.05, BA, 1500, 1, 0.18 * f); nz(0.22, BA, 4300, 0.6, 0.05 * f, 0, 0.03);
  }
}
void Audio::creak(double g, double f, double d) { CNT; Voice v; v.w = SA; v.f = f; v.f2 = f * 0.78; v.linF = true; v.filt = true; v.ft = BA; v.ff = f * 7; v.q = 7; v.g = g;
  v.d = d; v.atk = d * 0.3; v.linA = true; play(v, 0, 0); }
void Audio::release() { CNT; nz(0.08, BA, 2800, 0.8, 0.04); }
void Audio::step(K k, double sp, double pan) {
  CNT; double g = clamp(0.05 + sp * 0.025, 0.05, 0.2), r = rnd();
  switch (k) {
    case K::Rock: nz(0.035, BA, 2400 + r * 900, 1.2, g * 0.8, 0, 0, pan); tone(250 + r * 80, 0.04, TR_, g * 0.25, 180, 0, pan); break;
    case K::Wood: case K::Branch: tone(185 + r * 40, 0.07, TR_, g * 0.55, 140, 0, pan); nz(0.05, BA, 900, 2, g * 0.4, 0, 0, pan); break;
    case K::Sand: nz(0.1, HI, 2600, 0.7, g * 0.55, 0, 0, pan); break;
    case K::Mud: nz(0.13, LO, 520, 1, g * 0.9, 0, 0, pan); tone(85, 0.09, SI, g * 0.3, 60, 0, pan); break;
    case K::Water: nz(0.16, BA, 1300, 0.8, g, 700, 0, pan); break;
    // the grains crunch one after another
    case K::Snow: for (int i = 0; i < 4; i++) nz(0.05, BA, 1500 + rnd() * 900, 2.2, g * (0.5 - i * 0.07), 0, i * 0.028 + rnd() * 0.01, pan); break;
    case K::Canopy: nz(0.15, BA, 3600 + r * 800, 0.7, g * 0.7, 2400, 0, pan); tone(150 + r * 60, 0.06, TR_, g * 0.2, 110, 0.02, pan); break;
    default: nz(0.06, LO, 380, 1, g, 0, 0, pan); nz(0.09, BA, 3300, 0.8, g * 0.3, 0, 0, pan);
  }
}
void Audio::whoosh(double sp) { CNT; double g = clamp((sp - 2) * 0.04, 0, 0.22); if (g > 0.01) nz(0.42, BA, 380, 1.4, g, 1300); }
void Audio::hup() { CNT; tone(590, 0.08, TR_, 0.05, 800); nz(0.06, BA, 1900, 1, 0.035); }
void Audio::call() { CNT; double b = 400 + rnd() * 90; for (int i = 0; i < 3; i++) tone(b * (1 + i * 0.06), 0.17, SI, 0.07, b * 1.3, i * 0.2); }
void Audio::chatter() { CNT; for (int i = 0; i < 5; i++) tone(1500 + rnd() * 700, 0.04, SQ, 0.018, 0, i * 0.06); }
void Audio::paddle(bool u) { CNT; nz(u ? 0.25 : 0.18, BA, u ? 380 : 720, 0.8, u ? 0.07 : 0.12, u ? 220 : 420); }
void Audio::bubble() { CNT; tone(280 + rnd() * 500, 0.06, SI, 0.045, 900 + rnd() * 700); }
void Audio::gasp() { CNT; nz(0.38, BA, 800, 1, 0.12, 2300); }
void Audio::pick(K what) { CNT; if (what == K::Palm) { tone(165, 0.11, SI, 0.2, 115); nz(0.05, LO, 800, 1, 0.18); } else if (what == K::Stem) { nz(0.03, HI, 2600, 1, 0.22);
  tone(880, 0.03, SQ, 0.03); } else nz(0.06, BA, 1500, 1, 0.1); }
void Audio::throwS() { CNT; nz(0.25, BA, 600, 1.4, 0.12, 1800); }
void Audio::flutter(double p) { CNT; for (int i = 0; i < 7; i++) nz(0.035, BA, 1100 + rnd() * 300, 1, 0.06, 0, i * 0.045, p); }
void Audio::heartbeat() { CNT; tone(56, 0.13, SI, 0.28, 44); tone(50, 0.12, SI, 0.2, 40, 0.2); }
void Audio::thunder() { CNT; nz(3.2, LO, 260, 0.7, 0.5, 70, 0.2); nz(0.5, LO, 900, 0.7, 0.25, 200); }
void Audio::frog(double p) { CNT; double f = 230 + rnd() * 80; tone(f, 0.09, SQ, 0.02, f * 0.8, 0, p); tone(f, 0.09, SQ, 0.02, f * 0.8, 0.16, p); }
void Audio::leap() { CNT; burst(0.3, 800, 0.2, BA); }
void Audio::crack() { CNT; burst(0.06, 3000, 0.5, HI, true); tone(220, 0.09, SQ, 0.08, 120); }
void Audio::breakNut() { CNT; burst(0.18, 2200, 0.6, HI, true); burst(0.5, 700, 0.35, BA, true); }
void Audio::thud(double s) { CNT; burst(0.14, 240, std::min(0.7, 0.1 + s * 0.05)); tone(110, 0.1, SI, std::min(0.3, s * 0.03), 60); }
void Audio::splash(double s) { CNT; burst(0.5 + s * 0.05, 1200, std::min(0.7, 0.15 + s * 0.06), BA, true); }
void Audio::eat() { CNT; for (int i = 0; i < 3; i++) nz(0.05, BA, 1800 + i, 1, 0.18, 0, i * 0.11); tone(300, 0.06, TR_, 0.05, 0, 0.2); }
void Audio::drink() { CNT; for (int i = 0; i < 4; i++) tone(420 + i * 30, 0.07, SI, 0.08, 300, i * 0.18); }
void Audio::slip() { CNT; tone(900, 0.25, SA, 0.07, 200); burst(0.3, 300, 0.4); }
void Audio::hurt() { CNT; tone(520, 0.18, SA, 0.12, 260); tone(700, 0.14, SQ, 0.05, 400, 0.05); }
void Audio::growl() { CNT; tone(70, 0.9, SA, 0.12, 55); burst(0.9, 200, 0.25); }
void Audio::screech() { CNT; tone(2600, 0.5, SA, 0.07, 1700); }
void Audio::croc() { CNT; burst(0.25, 150, 0.5); tone(60, 0.3, SQ, 0.1, 40); }
void Audio::banana() { CNT; tone(880, 0.12, TR_, 0.18); tone(1320, 0.22, TR_, 0.18, 0, 0.09); }
void Audio::ring() { CNT; tone(660, 0.15, TR_, 0.15); tone(990, 0.25, TR_, 0.15, 0, 0.07); }
void Audio::ui() { CNT; tone(560, 0.05, SI, 0.06); }
void Audio::sel() { CNT; tone(860, 0.08, TR_, 0.11); }
void Audio::land(double s, K k) { CNT; thud(s); if (k == K::Rock || k == K::Cliff) nz(0.05, HI, 3000, 0.8, std::min(0.3, s * 0.025));
  else if (k == K::Wood || k == K::Branch) tone(170, 0.09, TR_, std::min(0.25, s * 0.02), 120); else if (k == K::Sand) nz(0.14, HI, 2400, 0.7, std::min(0.25, s * 0.02));
  else if (k == K::Water) splash(s * 0.4); }
void Audio::win() { CNT; int i = 0; for (double f : {523.0, 659.0, 784.0, 1046.0}) tone(f, 0.28, TR_, 0.16, 0, i++ * 0.11); }
void Audio::fail() { CNT; tone(320, 0.5, SA, 0.07, 140); }
void Audio::birdAlarm() { CNT; tone(1500 + rnd() * 800, 0.12, SA, 0.04, 900); }

void Audio::buzz(double hz) { CNT; Voice v; v.w = SA; v.f = hz * (0.95 + rnd() * 0.1); v.f2 = v.f * (0.9 + rnd() * 0.2); v.filt = true; v.ft = BA; v.ff = hz * 5; v.q = 1.5;
  v.g = 0.018; v.d = 0.28; v.atk = 0.08; v.linA = true; play(v, 0, 0); }
void Audio::drip(const V& p, bool w) { at(p, 0.8); CNT; const double f = 900 + rnd() * 900; if (w) { tone(f, 0.05, SI, 0.06, f * 1.9);
  tone(f * 0.6, 0.09, SI, 0.03, f * 1.1, 0.03); } else nz(0.03, BA, 2600 + rnd() * 1500, 1.5, 0.06); }
void Audio::rustle(double s) { CNT; for (int i = 0; i < 3; i++) nz(0.12 + rnd() * 0.1, BA, 2800 + rnd() * 2200, 0.8, std::min(0.2, 0.05 + s * 0.04), 0, i * 0.05 * rnd()); }
void Audio::snap(double r) { CNT; burst(0.05, 2400, std::min(0.9, 0.3 + r * 3), HI, true); for (int i = 0; i < 5;
  i++) nz(0.04 + rnd() * 0.05, BA, 700 + rnd() * 1600, 1.6, 0.3, 0, 0.02 + i * 0.045 * rnd()); tone(140 / (1 + r * 3), 0.25, SA, 0.2, 60); }
static void breath(double f, double f2, double d, double g, double q = 2, double delay = 0) { nz(d, BA, f, q, g, f2, delay); }
static void throat(double f, double f2, double d, double g, double form, double delay = 0) { Voice v; v.w = SA; v.f = f; v.f2 = f2; v.filt = true; v.ft = BA; v.ff = form;
  v.ff2 = form * 0.7; v.q = 1.6; v.g = g; v.d = d; v.atk = d * 0.2; v.linA = true; play(v, delay, 0); }
void Audio::beast(Beast who, Cry what, const V& p) {
  at(p, what == Cry::Attack ? 2.2 : what == Cry::Idle ? 1.6 : 1.9); CNT; const double r = 0.93 + rnd() * 0.14;
  switch (who) {
    // the sawing call, like wood being cut
    case Beast::Jaguar: if (what == Cry::Idle) for (int i = 0; i < 6; i++) { throat(88 * r, 62 * r, 0.22, 0.34, 520, i * 0.36); breath(700, 420, 0.16, 0.12, 1.2, i * 0.36 + 0.19);
      }
      else if (what == Cry::Attack) { throat(130 * r, 70, 0.8, 0.6, 900); breath(1300, 500, 0.7, 0.4, 0.8); } else if (what == Cry::Pain) throat(320 * r, 140, 0.45, 0.4, 1300);
        else { throat(64 * r, 52, 1.3, 0.4, 330); breath(300, 180, 1.2, 0.2, 1); } break;
    case Beast::Panther: if (what == Cry::Idle) breath(520, 300, 1.1, 0.12, 0.9); else if (what == Cry::Pain) throat(380 * r, 170, 0.4, 0.4, 1500); else {
      throat((what == Cry::Attack ? 150 : 74) * r, 58, what == Cry::Attack ? 0.7 : 1.1, 0.42, what == Cry::Attack ? 1100 : 380); breath(2300, 900, 0.5, 0.16, 0.8); } break;
    // almost silent until it is on you
    case Beast::Leopard: if (what == Cry::Idle) breath(1500, 900, 0.25, 0.02, 1.5); else if (what == Cry::Pain) throat(520 * r, 240, 0.35, 0.35, 1900); else {
      breath(3000, 1400, 0.45, 0.3, 0.8); throat(190 * r, 110, 0.45, 0.26, 1400); } break;
    case Beast::Eagle: for (int i = 0; i < (what == Cry::Idle ? 2 : 4); i++) tone(2250 * r, 0.16, TR_, 0.12, 1750, i * 0.24); break;
    case Beast::Hawk: tone(2950 * r, 1.0, SA, 0.045, 1900); nz(0.9, BA, 3100, 4, 0.1, 2100); break;   // one long falling scream
    case Beast::Vulture: breath(1900 * r, 800, what == Cry::Idle ? 0.7 : 0.4, 0.22, 1.1); throat(95, 70, 0.3, 0.14, 700, 0.1); break;   // no voice, only hisses and grunts
    case Beast::Croc: throat(46 * r, 34, what == Cry::Attack ? 0.5 : 1.6, 0.5, 220); if (what == Cry::Attack) burst(0.2, 300, 0.6); break;
    case Beast::Shark: if (what != Cry::Idle) burst(0.5, 500, 0.5, BA); break;
    case Beast::Deer: if (what == Cry::Idle) tone(620 * r, 0.22, TR_, 0.05, 480); else { throat(760 * r, 420, 0.22, 0.4, 1500); breath(1800, 900, 0.15, 0.2); } break;
    case Beast::Capybara: for (int i = 0; i < (what == Cry::Idle ? 3 : 1); i++) { if (what == Cry::Idle) tone(1500 * r, 0.07, SI, 0.05, 1900, i * 0.13);
      else throat(300 * r, 190, 0.16, 0.5, 900); } break;
  }
}

// ================================================================= ambience: wind, rain, water, cicadas, birds, crickets, frogs, thunder
void Audio::update(double dt, const AudioScene& x) {
  static double t = 0, bird = 1, bug = 2, frogT = 3, thund = 20, beat = 0, bub = 0; t += dt;
  wind.gT = (float)std::min(0.45, std::max(0.0, x.speed - 2.5) * 0.055 + clamp(x.alt - 4, 0, 40) * 0.0025);
    wind.gT = (float)std::min(0.5, wind.gT + std::max(0.0, x.windHere - 1.2) * 0.02); wind.f = (float)(420 + x.speed * 130 + x.windHere * 35);
    cic.gT = (float)(!x.night && !x.under && x.rain <= 0 && x.temp > 17 ? 0.022 * x.jungle * (1 - x.cave) : 0); rainL.gT = (float)(x.rain * 0.12 * (1 - x.cave));
    water.gT = (float)(x.waterNear * (0.035 + 0.05 * std::min(4.0, x.flow))); water.f = (float)(420 + 160 * std::min(4.0, x.flow));
  leafL.gT = (float)(std::min(0.16, x.leaves * 0.10) * (1 - x.cave)); leafL.f = (float)(2900 + 900 * std::min(1.0, x.leaves));
    surfL.gT = (float)(x.surf * (0.075 + 0.05 * sin(t * 0.62) + 0.02 * sin(t * 1.7))); surfL.f = (float)(520 + 260 * sin(t * 0.62)); leafRain.gT = (float)(x.leafRain * 0.10);
    caveL.gT = (float)(x.cave * 0.10); amb.gT = (float)(0.06 * (1 - x.snow * 0.6)); echoT = (float)(x.cave * 0.75);
  static double cr = 4; if (x.creak > 0.05 && t > cr) { cr = t + 0.8 + rnd() * 3.5 / (0.3 + x.creak);
    creak(std::min(0.09, 0.02 + x.creak * 0.05), 48 + rnd() * 50, 0.5 + rnd() * 0.6); } lpT = x.under ? 600.f : 20000.f;
  if (x.under && t > bub) { bub = t + 0.15 + rnd() * 0.6; bubble(); } if (x.night && x.waterNear > 0.2 && t > frogT) { frogT = t + 0.6 + rnd() * 2.5; frog(rnd() * 1.6 - 0.8); }
    if (x.rain > 0.7 && t > thund) { thund = t + 15 + rnd() * 40; thunder(); } if (x.health < 0.3 && t > beat) { beat = t + (x.health < 0.15 ? 0.55 : 0.8); heartbeat(); }
  if (t > bird && !x.night && x.cave < 0.4 && x.rain < 0.6 && rnd() > x.snow * 0.7) { bird = t + 1.4 + rnd() * 4.6; double b = 1800 + rnd() * 2400, p = rnd() * 1.6 - 0.8;
    int n = 2 + (int)(rnd() * 4); for (int i = 0; i < n; i++) tone(b * (1 + rnd() * 0.15), 0.06 + rnd() * 0.06, SI, 0.03, b * (1.25 + rnd() * 0.3), i * 0.1, p); }
  if (t > bug && x.night && x.temp > 11 && x.cave < 0.5) { bug = t + 0.25 + rnd() * 0.5; tone(4200 + rnd() * 600, 0.04, SQ, 0.012, 0, 0, rnd() * 2 - 1); }
}
