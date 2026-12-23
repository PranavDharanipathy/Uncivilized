#include "gfx.h"
#include <d3d11_4.h>
#include <DirectXPackedVector.h>
#include <mutex>
#include "shaders.gen.h"
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "dxguid.lib")

Node scene; std::vector<PointSet*> pointSets; PointSet rainLines; double rainOpacity = 0; FrameParams FP;
int gfxW = 1, gfxH = 1; double gfxDpr = 1; std::string gfxAdapter; Tex* texArt = nullptr;

static ComPtr<ID3D11Device> dev; static ComPtr<ID3D11DeviceContext> ctx; static ComPtr<IDXGISwapChain1> swap; static ComPtr<ID2D1Device> d2dDev;
  static ComPtr<ID2D1DeviceContext> d2dCtx;
static bool tearing = false; static int Qual = 2, samples = 4; static double rScale = 1; static int rw = 1, rh = 1;

struct Target { ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11ShaderResourceView> srv; int w = 0, h = 0; };
static Target msColor, color, fx, blurA, blurB, depthR; static ComPtr<ID3D11Texture2D> msDepth, backTex; static ComPtr<ID3D11DepthStencilView> dsv;
  static ComPtr<ID3D11ShaderResourceView> depthSrv; static ComPtr<ID3D11RenderTargetView> backRtv; static ComPtr<ID2D1Bitmap1> d2dBack, d2dBlur;
struct Shadow { ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11DepthStencilView> dsv; ComPtr<ID3D11ShaderResourceView> srv; int size = 0; }; static Shadow shd[2];
static ComPtr<ID3D11VertexShader> vsMesh, vsDepth, vsPoints, vsStars, vsLine, vsSky, vsWater, vsPost;
static ComPtr<ID3D11ShaderResourceView> cloudSrv, flexSrv, reliefSrv, ripSrv, soilSrv; static ComPtr<ID3D11Texture2D> ripTex, soilTex;
static float soilBox[4]; static ComPtr<ID3D11Buffer> flexBuf; static size_t flexCap = 0;
static ComPtr<ID3D11PixelShader> psGround, psStd, psBasic, psPoints, psFly, psStars, psLine, psSky, psWater, psDepthRes, psFx, psPost, psPostFx, psDown, psBlurH, psBlurV;
static ComPtr<ID3D11InputLayout> ilMesh, ilPoint, ilLine; static ComPtr<ID3D11Buffer> cbFrame, cbMat, ringBuf; static UINT ringPos = 0; constexpr UINT RING = 4096;
static bool Photo = false, flexMoved = false; static ComPtr<ID3D11Buffer> poolKeep;
static bool photoReady(); static void photoTargets(); static void photoDrop(); static void poolGive(InstSet* s);   // photo.inl
// the water: its waves, two squares of them summed on the card, and the shaders that cut its sheet finer near the eye
static ComPtr<ID3D11HullShader> hsWater; static ComPtr<ID3D11DomainShader> dsWater; static ComPtr<ID3D11PixelShader> psChop, psFine, psDome; static Target chopT, fineT, domeT;
static ComPtr<ID3D11Texture2D> lullTex; static ComPtr<ID3D11ShaderResourceView> lullSrv;
static ComPtr<ID3D11Buffer> cbSea; constexpr int SEA_ROWS = 132;
static ComPtr<ID3D11SamplerState> smpRep, smpPoint, smpLin; static ComPtr<ID3D11RasterizerState> rsBack, rsNone, rsShFront, rsShNone;
  static ComPtr<ID3D11DepthStencilState> dsRW, dsR, dsOff, dsShadow; static ComPtr<ID3D11BlendState> blAlpha, blAdd, blOff; static ComPtr<ID3D11ShaderResourceView> whiteSrv;

struct CBFrame { float viewProj[16], shadowM[2][16], camPos[4], camFwd[4], camRight[4], camUp[4], sunDir[4], sunCol[4], hemiSky[4], hemiGnd[4], fogCol[4], proj[4], skySun[4],
  moonDir[4], skyParams[4], skySunCol[4], skyAmb[4], wSunCol[4], wSkyCol[4], wHorCol[4];
  float wind[4], air[4], cloud[4], moonUp[4], counts[4], lampP[8][4], lampC[8][4], caveP[32][4], caveR[32][4], push[4], ripple[4], sigma[4], soilMap[4], pond[4], flow[4],
    blown[4]; };
struct CBMat { float color[4], emissive[4], prm[4], uvs[4], misc[4], wat[4], misc2[4], rel[4], fade[4], lod[4]; };
static void f4(float* d, double a, double b, double c, double w) { d[0] = (float)a; d[1] = (float)b; d[2] = (float)c; d[3] = (float)w; }
static void f4(float* d, const V& v, double w) { f4(d, v.x, v.y, v.z, w); }
static void f4(float* d, const Color& v, double w) { f4(d, v.r, v.g, v.b, w); }
static void fm(float* d, const M4& m) { for (int k = 0; k < 16; k++) d[k] = (float)m.e[k]; }
static void chk(HRESULT hr, const char* what) { if (FAILED(hr)) { char b[256]; HRESULT rr = dev ? dev->GetDeviceRemovedReason() : 0;
  snprintf(b, sizeof b, "%s failed (0x%08X, device 0x%08X)", what, (unsigned)hr, (unsigned)rr); logf("%s", b); throw std::runtime_error(b); } }

// ---- what is held on the graphics card, by purpose. Each resource carries a tag that takes its bytes off again when Direct3D destroys it.
enum Held { HMesh, HInst, HTarget, HShadow, HTexture, HOther, HN }; static const char* const HELD[] = {"meshes", "instances", "targets", "shadows", "textures", "other"};
static std::atomic<long long> held[HN];
struct HeldTag final : IUnknown { std::atomic<ULONG> n{1}; int kind; long long bytes; HeldTag(int k, long long b) : kind(k), bytes(b) { held[k] += b; }
  ULONG STDMETHODCALLTYPE AddRef() override { return ++n; } ULONG STDMETHODCALLTYPE Release() override { const ULONG r = --n; if (!r) { held[kind] -= bytes; delete this; }
    return r; }
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** o) override { if (id == __uuidof(IUnknown)) { *o = this; AddRef(); return S_OK; } *o = nullptr; return E_NOINTERFACE;
    } };
static const GUID HELD_ID = {0x6f1d2c3a, 0x51b7, 0x4e0c, {0x9a, 0x33, 0x1c, 0x5e, 0x77, 0x02, 0xd4, 0x19}};
static void holds(ID3D11Buffer* b, int kind) { D3D11_BUFFER_DESC d; b->GetDesc(&d); HeldTag* t = new HeldTag(kind, d.ByteWidth); b->SetPrivateDataInterface(HELD_ID, t);
  t->Release(); }
static void holds(ID3D11Texture2D* x, int kind) {   // 4 bytes a texel, or 8 for the water's; mip chains add a third
  D3D11_TEXTURE2D_DESC d; x->GetDesc(&d); const bool wide = d.Format == DXGI_FORMAT_R16G16B16A16_FLOAT || d.Format == DXGI_FORMAT_R32G32_FLOAT;
    const long long top = (wide ? 8LL : 4LL) * d.Width * d.Height * d.ArraySize * d.SampleDesc.Count;
    HeldTag* t = new HeldTag(kind, d.MipLevels == 1 ? top : top * 4 / 3);
  x->SetPrivateDataInterface(HELD_ID, t); t->Release(); }
std::string gfxHeld() { std::string s = "{"; char b[64]; for (int k = 0; k < HN; k++) { snprintf(b, sizeof b, "%s\"%s\":%.1f", k ? "," : "", HELD[k], held[k] / 1048576.0); s += b;
  } return s + "}"; }
static ComPtr<ID3D11Buffer> makeBuf(const void* d, size_t bytes, UINT bind, bool dyn, int kind = HInst) {
  D3D11_BUFFER_DESC bd{}; bd.ByteWidth = (UINT)bytes; bd.BindFlags = bind; bd.Usage = dyn ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE;
    bd.CPUAccessFlags = dyn ? D3D11_CPU_ACCESS_WRITE : 0; D3D11_SUBRESOURCE_DATA sd{d}; ComPtr<ID3D11Buffer> b; chk(dev->CreateBuffer(&bd, d ? &sd : nullptr, &b), "CreateBuffer");
    holds(b.Get(), bind == D3D11_BIND_CONSTANT_BUFFER ? HOther : kind); return b;
}
static void mapWrite(ID3D11Buffer* b, const void* d, size_t n) { D3D11_MAPPED_SUBRESOURCE m; if (SUCCEEDED(ctx->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
  memcpy(m.pData, d, n); ctx->Unmap(b, 0); } }
struct CardV { float p[3]; int8_t n[4]; float uv[2]; uint16_t c[4]; float ex[4]; };   // a vertex as the card stores it
void Geo::upload() {
  if (vb || !dev) return; count = (UINT)i.size(); for (auto& q : v) rad = std::max(rad, (float)sqrt(q.p[0] * q.p[0] + q.p[1] * q.p[1] + q.p[2] * q.p[2]));
  // On the card a vertex is 48 bytes, not 60: the normal as four signed bytes (a quarter of a degree) and the colour as half floats. Indices are 16 bits wherever they fit.
  std::vector<CardV> cv(v.size()); for (size_t k = 0; k < v.size(); k++) { const Vtx& q = v[k]; CardV& o = cv[k]; memcpy(o.p, q.p, 12); memcpy(o.uv, q.uv, 8);
    memcpy(o.ex, q.ex, 16);
    const float big = std::max({1.0f, fabsf(q.n[0]), fabsf(q.n[1]), fabsf(q.n[2])}); for (int a = 0; a < 3; a++) { o.n[a] = (int8_t)lroundf(q.n[a] / big * 127);
      o.c[a] = DirectX::PackedVector::XMConvertFloatToHalf(q.c[a]); } o.n[3] = 0; o.c[3] = 0; }
  vb = makeBuf(cv.data(), cv.size() * sizeof(CardV), D3D11_BIND_VERTEX_BUFFER, false, HMesh); wide = v.size() > 65536;
  if (wide) ib = makeBuf(i.data(), i.size() * 4, D3D11_BIND_INDEX_BUFFER, false, HMesh);
    else { std::vector<uint16_t> s(i.begin(), i.end()); ib = makeBuf(s.data(), s.size() * 2, D3D11_BIND_INDEX_BUFFER, false, HMesh); }
  v.clear();
    v.shrink_to_fit(); i.clear(); i.shrink_to_fit();
}
static ID3D11ShaderResourceView* texSrv(Tex* t) {
  if (!t) return whiteSrv.Get(); auto& slot = t->srv; if (slot) return slot.Get();
  std::vector<std::vector<uint8_t>> mips{t->px}; std::vector<D3D11_SUBRESOURCE_DATA> sd; int w = t->w, h = t->h; std::vector<int> ws{w};
  while (w > 1 || h > 1) { int nw = std::max(1, w / 2), nh = std::max(1, h / 2); auto& s = mips.back(); std::vector<uint8_t> d(nw * nh * 4); for (int y = 0; y < nh;
    y++) for (int x = 0; x < nw; x++) for (int c = 0; c < 4; c++) { int x0 = std::min(x * 2, w - 1), x1 = std::min(x * 2 + 1, w - 1), y0 = std::min(y * 2, h - 1),
    y1 = std::min(y * 2 + 1, h - 1); d[(y * nw + x) * 4 + c] = (uint8_t)((s[(y0 * w + x0) * 4 + c] + s[(y0 * w + x1) * 4 + c] + s[(y1 * w + x0) * 4 + c] + s[(y1 * w + x1) * 4 + c] + 2) / 4); } mips.push_back(std::move(d)); w = nw; h = nh; ws.push_back(w); }
  for (size_t k = 0; k < mips.size(); k++) sd.push_back({mips[k].data(), (UINT)ws[k] * 4, 0});
  D3D11_TEXTURE2D_DESC td{}; td.Width = t->w; td.Height = t->h; td.MipLevels = (UINT)mips.size(); td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  ComPtr<ID3D11Texture2D> x; chk(dev->CreateTexture2D(&td, sd.data(), &x), "CreateTexture2D"); holds(x.Get(), HTexture);
    chk(dev->CreateShaderResourceView(x.Get(), nullptr, &slot), "SRV"); std::vector<uint8_t>().swap(t->px);   // the card has it now
    return slot.Get();
}
void gfxKeep(Tex* t) { if (dev) texSrv(t); }
static Target makeTarget(int w, int h, DXGI_FORMAT f, int smp = 1, int mips = 1) {
  Target t; t.w = std::max(w, 1); t.h = std::max(h, 1); D3D11_TEXTURE2D_DESC td{}; td.Width = t.w; td.Height = t.h; td.MipLevels = mips; td.ArraySize = 1; td.Format = f;
    td.SampleDesc.Count = smp; td.BindFlags = D3D11_BIND_RENDER_TARGET | (smp == 1 ? D3D11_BIND_SHADER_RESOURCE : 0);
    td.MiscFlags = mips != 1 ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;
  chk(dev->CreateTexture2D(&td, nullptr, &t.tex), "target"); holds(t.tex.Get(), HTarget); chk(dev->CreateRenderTargetView(t.tex.Get(), nullptr, &t.rtv), "rtv");
    if (smp == 1) chk(dev->CreateShaderResourceView(t.tex.Get(), nullptr, &t.srv), "srv"); return t;
}
void gfxWaste() { static Target t = makeTarget(4096, 4096, DXGI_FORMAT_R8G8B8A8_UNORM); }
static void makeSceneTargets() {
  /* every level mirrors the sky in these waves, the photographic one too: made before it goes its own way, or a game begun at that level has a sea without a ripple */
  const int sq_ = Qual ? 256 : 128; if (chopT.w != sq_ && !(Photo && FAULT == Fault::FlatSea)) for (Target* t : {&chopT, &fineT}) *t = makeTarget(sq_, sq_,
    DXGI_FORMAT_R16G16B16A16_FLOAT, 1, 0);
  if (!domeT.w || (domeT.w == 128) != (Qual == 0)) domeT = makeTarget(Qual ? 256 : 128, Qual ? 64 : 32, DXGI_FORMAT_R16G16B16A16_FLOAT, 1, 0);
  if (Photo) { msColor = {}; color = {}; fx = {}; depthR = {}; msDepth.Reset(); dsv.Reset(); depthSrv.Reset(); photoTargets(); return; }
  rw = std::max(16, (int)(gfxW * rScale + 0.5)); rh = std::max(16, (int)(gfxH * rScale + 0.5)); samples = Qual >= 1 ? 4 : 2; if (Qual == 2 && (double)rw * rh > 6.5e6) samples = 4;
  for (UINT q = 0; samples > 1; samples /= 2) if (SUCCEEDED(dev->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, samples, &q)) && q > 0) break;
  msColor = {}; color = {}; fx = {}; depthR = {}; msDepth.Reset(); dsv.Reset(); depthSrv.Reset();
  msColor = makeTarget(rw, rh, DXGI_FORMAT_R8G8B8A8_UNORM, samples); color = makeTarget(rw, rh, DXGI_FORMAT_R8G8B8A8_UNORM, 1, 0);
  D3D11_TEXTURE2D_DESC td{}; td.Width = rw; td.Height = rh; td.MipLevels = 1; td.ArraySize = 1; td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = samples;
    td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE; chk(dev->CreateTexture2D(&td, nullptr, &msDepth), "depth"); holds(msDepth.Get(), HTarget);
  D3D11_DEPTH_STENCIL_VIEW_DESC dd{}; dd.Format = DXGI_FORMAT_D32_FLOAT; dd.ViewDimension = samples > 1 ? D3D11_DSV_DIMENSION_TEXTURE2DMS : D3D11_DSV_DIMENSION_TEXTURE2D;
    chk(dev->CreateDepthStencilView(msDepth.Get(), &dd, &dsv), "dsv");
  D3D11_SHADER_RESOURCE_VIEW_DESC sd{}; sd.Format = DXGI_FORMAT_R32_FLOAT; sd.ViewDimension = samples > 1 ? D3D11_SRV_DIMENSION_TEXTURE2DMS : D3D11_SRV_DIMENSION_TEXTURE2D;
    sd.Texture2D.MipLevels = 1; chk(dev->CreateShaderResourceView(msDepth.Get(), &sd, &depthSrv), "depth srv");
  depthR = makeTarget(rw, rh, DXGI_FORMAT_R32_FLOAT); if (Qual == 2) { fx = makeTarget(rw / 2, rh / 2, DXGI_FORMAT_R8G8B8A8_UNORM); }
}
static void makeBack() {
  chk(swap->GetBuffer(0, IID_PPV_ARGS(&backTex)), "GetBuffer"); chk(dev->CreateRenderTargetView(backTex.Get(), nullptr, &backRtv), "back rtv"); ComPtr<IDXGISurface> sf;
    backTex.As(&sf);
  auto bp = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
    chk(d2dCtx->CreateBitmapFromDxgiSurface(sf.Get(), &bp, &d2dBack), "d2d back");
  int bw = std::max(8, (int)(gfxW / (4 * gfxDpr))), bh = std::max(8, (int)(gfxH / (4 * gfxDpr))); blurA = makeTarget(bw, bh, DXGI_FORMAT_B8G8R8A8_UNORM);
    blurB = makeTarget(bw, bh, DXGI_FORMAT_B8G8R8A8_UNORM); blurA.tex.As(&sf);
  bp = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
    chk(d2dCtx->CreateBitmapFromDxgiSurface(sf.Get(), &bp, &d2dBlur), "d2d blur");
}
static void makeShadows() {
  for (int k = 0; k < 2; k++) {
    int sz = Qual == 0 || Photo ? 0 : k == 0 ? (Qual == 2 ? 4096 : 2048) : Qual == 2 ? 2048 : 0; shd[k] = {}; shd[k].size = sz; if (!sz) continue;
    D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = sz; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = 1;
      td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE; chk(dev->CreateTexture2D(&td, nullptr, &shd[k].tex), "shadow"); holds(shd[k].tex.Get(), HShadow);
    D3D11_DEPTH_STENCIL_VIEW_DESC dd{}; dd.Format = DXGI_FORMAT_D32_FLOAT; dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
      chk(dev->CreateDepthStencilView(shd[k].tex.Get(), &dd, &shd[k].dsv), "shadow dsv"); D3D11_SHADER_RESOURCE_VIEW_DESC sd{}; sd.Format = DXGI_FORMAT_R32_FLOAT;
      sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1; chk(dev->CreateShaderResourceView(shd[k].tex.Get(), &sd, &shd[k].srv), "shadow srv");
  }
}
// A tiling block of noise for the clouds. r: billowy value noise, g: inverted cell noise for the cauliflower edges.
static void makeCloudNoise() {
  const int N = 64; std::vector<uint8_t> px(N * N * N * 2); auto rnd3 = [](int x, int y, int z, int s) { return hash2(x * 157 + y * 311 + s, z * 113 - y * 71 + s * 7); };
  auto value = [&](double x, double y, double z, int per) {
    const int i = (int)floor(x), j = (int)floor(y), k = (int)floor(z); double f[3] = {x - i, y - j, z - k}; for (double& q : f) q = q * q * (3 - 2 * q); double s = 0;
    for (int c = 0; c < 8; c++) { const int a = c & 1, b = c >> 1 & 1, d = c >> 2; s += (a ? f[0] : 1 - f[0]) * (b ? f[1] : 1 - f[1]) * (d ? f[2] : 1 - f[2]) * rnd3((i + a) % per,
      (j + b) % per, (k + d) % per, per); }
    return s; };
  auto cells = [&](double x, double y, double z, int per) {
    const int i = (int)floor(x), j = (int)floor(y), k = (int)floor(z); double best = 9;
    for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) for (int d = -1; d <= 1; d++) {
      const int u = (i + a + per) % per, v = (j + b + per) % per, w = (k + d + per) % per; const double p = i + a + rnd3(u, v, w, 1) - x, q = j + b + rnd3(u, v, w, 2) - y,
        r = k + d + rnd3(u, v, w, 3) - z; best = std::min(best, p * p + q * q + r * r); }
    return 1 - std::min(1.0, sqrt(best)); };
  for (int z = 0; z < N; z++) for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    const double u = (double)x / N, v = (double)y / N, w = (double)z / N; uint8_t* p = &px[((z * N + y) * N + x) * 2];
    p[0] = (uint8_t)(255 * (value(u * 4, v * 4, w * 4, 4) * 0.55 + value(u * 8, v * 8, w * 8, 8) * 0.3 + value(u * 16, v * 16, w * 16, 16) * 0.15));
      p[1] = (uint8_t)(255 * (cells(u * 6, v * 6, w * 6, 6) * 0.65 + cells(u * 12, v * 12, w * 12, 12) * 0.35)); }
  D3D11_TEXTURE3D_DESC td{}; td.Width = td.Height = td.Depth = N; td.MipLevels = 1; td.Format = DXGI_FORMAT_R8G8_UNORM; td.Usage = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  const D3D11_SUBRESOURCE_DATA sd{px.data(), (UINT)N * 2, (UINT)N * N * 2}; ComPtr<ID3D11Texture3D> t; chk(dev->CreateTexture3D(&td, &sd, &t), "cloud noise");
    chk(dev->CreateShaderResourceView(t.Get(), nullptr, &cloudSrv), "cloud noise");
}
void gfxSoilMap(const std::vector<uint8_t>& px, int n, double x0, double z0, double size) {
  if (!dev) return;
  D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = n; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE; D3D11_SUBRESOURCE_DATA sd{px.data(), (UINT)n * 4, 0}; soilTex.Reset(); soilSrv.Reset();
  chk(dev->CreateTexture2D(&td, &sd, &soilTex), "soil map"); holds(soilTex.Get(), HTexture); chk(dev->CreateShaderResourceView(soilTex.Get(), nullptr, &soilSrv), "soil map");
    soilBox[0] = (float)x0; soilBox[1] = (float)z0; soilBox[2] = (float)(1 / size); soilBox[3] = 1;
}
void gfxLull(const float* h, int n) {   // how much of the wind reaches the water round the player
  if (!lullTex) { D3D11_TEXTURE2D_DESC td{(UINT)n, (UINT)n, 1, 1, DXGI_FORMAT_R32_FLOAT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE};
    chk(dev->CreateTexture2D(&td, nullptr, &lullTex), "lull"); holds(lullTex.Get(), HTexture); chk(dev->CreateShaderResourceView(lullTex.Get(), nullptr, &lullSrv), "lull"); }
  ctx->UpdateSubresource(lullTex.Get(), 0, nullptr, h, n * 4, 0);
}
void gfxRipples(const float* h, int n) {   // height and foam of the water near the player
  if (!dev) return;
  if (!ripTex) { D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = n; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R32G32_FLOAT; td.SampleDesc.Count = 1;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    chk(dev->CreateTexture2D(&td, nullptr, &ripTex), "ripples"); holds(ripTex.Get(), HTexture); chk(dev->CreateShaderResourceView(ripTex.Get(), nullptr, &ripSrv), "ripples"); }
  ctx->UpdateSubresource(ripTex.Get(), 0, nullptr, h, n * 8, 0);
}
void gfxReliefs(const std::vector<std::vector<uint8_t>>& layers, int size) {
  std::vector<std::vector<uint8_t>> store; std::vector<D3D11_SUBRESOURCE_DATA> sd; int levels = 1; for (int s = size; s > 1; s /= 2) levels++;
    store.reserve(layers.size() * levels);
  for (auto& top : layers) {
    store.push_back(top); sd.push_back({store.back().data(), (UINT)size * 4, 0});
    for (int s = size / 2; s >= 1; s /= 2) {
      const auto& a = store.back(); std::vector<uint8_t> b((size_t)s * s * 4); const int w = s * 2;
      for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) for (int c = 0; c < 4; c++) {
        auto at = [&](int i, int j) { return (int)a[((size_t)(y * 2 + j) * w + x * 2 + i) * 4 + c]; };
          b[((size_t)y * s + x) * 4 + c] = (uint8_t)((at(0, 0) + at(1, 0) + at(0, 1) + at(1, 1) + 2) / 4); }
      store.push_back(std::move(b)); sd.push_back({store.back().data(), (UINT)s * 4, 0});
    }
  }
  D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = size; td.MipLevels = levels; td.ArraySize = (UINT)layers.size(); td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE;
  td.BindFlags = D3D11_BIND_SHADER_RESOURCE; ComPtr<ID3D11Texture2D> t; chk(dev->CreateTexture2D(&td, sd.data(), &t), "reliefs"); holds(t.Get(), HTexture);
    chk(dev->CreateShaderResourceView(t.Get(), nullptr, &reliefSrv), "reliefs");
}
void gfxFlex(const std::vector<float>& all, std::vector<std::pair<int, int>>& changed) {
  if (!dev || all.empty()) return; flexMoved = flexMoved || !changed.empty();
  if (all.size() > flexCap) {
    flexCap = all.size() * 2; std::vector<float> d = all; d.resize(flexCap, 0); D3D11_BUFFER_DESC bd{}; bd.ByteWidth = (UINT)(flexCap * 4);
      bd.BindFlags = D3D11_BIND_SHADER_RESOURCE; const D3D11_SUBRESOURCE_DATA sd{d.data()};
    flexBuf.Reset(); flexSrv.Reset(); chk(dev->CreateBuffer(&bd, &sd, &flexBuf), "flex"); holds(flexBuf.Get(), HOther); D3D11_SHADER_RESOURCE_VIEW_DESC vd{};
      vd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
      vd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER; vd.Buffer.NumElements = (UINT)(flexCap / 4);
    chk(dev->CreateShaderResourceView(flexBuf.Get(), &vd, &flexSrv), "flex view");
  } else for (auto [first, n] : changed) { const D3D11_BOX b{(UINT)first * 32, 0, 0, (UINT)(first + n) * 32, 1, 1};
    ctx->UpdateSubresource(flexBuf.Get(), 0, &b, &all[(size_t)first * 8], 0, 0); }
  changed.clear();
}
void gfxInit(HWND hwnd, int w, int h, int quality) {
  Qual = std::min(quality, 2); gfxW = w; gfxH = h; ComPtr<IDXGIFactory6> fac; chk(CreateDXGIFactory2(0, IID_PPV_ARGS(&fac)), "DXGI factory"); BOOL te = FALSE;
    fac->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &te, sizeof te); tearing = te;
  UINT fl = D3D11_CREATE_DEVICE_BGRA_SUPPORT; const D3D_FEATURE_LEVEL lv[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0}; HRESULT hr = E_FAIL; ComPtr<IDXGIAdapter1> ad;
  for (UINT k = 0; FAILED(hr) && SUCCEEDED(fac->EnumAdapterByGpuPreference(k, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&ad))); k++) { DXGI_ADAPTER_DESC1 d;
    ad->GetDesc1(&d); if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue; hr = D3D11CreateDevice(ad.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, fl, lv, 2, D3D11_SDK_VERSION, &dev,
    nullptr, &ctx); if (SUCCEEDED(hr)) { char b[128]; WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, b, 128, nullptr, nullptr); gfxAdapter = b; } }
  if (FAILED(hr)) { gfxAdapter = "Software renderer (WARP)"; chk(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, fl, lv, 2, D3D11_SDK_VERSION, &dev, nullptr, &ctx),
    "Creating a Direct3D 11 device"); }
  ComPtr<ID3D11Multithread> mt; if (SUCCEEDED(ctx.As(&mt))) mt->SetMultithreadProtected(TRUE); ComPtr<IDXGIDevice1> dx; dev.As(&dx); dx->SetMaximumFrameLatency(1);
  DXGI_SWAP_CHAIN_DESC1 sd{}; sd.Width = w; sd.Height = h; sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM; sd.SampleDesc.Count = 1; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE; sd.Flags = tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
  chk(fac->CreateSwapChainForHwnd(dev.Get(), hwnd, &sd, nullptr, nullptr, &swap), "CreateSwapChain");
    fac->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
  chk(d2dFactory()->CreateDevice(dx.Get(), &d2dDev), "D2D device"); chk(d2dDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &d2dCtx), "D2D context");
#define VS(n) chk(dev->CreateVertexShader(g_VS_##n, sizeof g_VS_##n, nullptr, &vs##n), "shader VS_" #n)
#define PS(n, b) chk(dev->CreatePixelShader(g_##b, sizeof g_##b, nullptr, &ps##n), "shader " #b)
  VS(Mesh); VS(Depth); VS(Points); VS(Stars); VS(Line); VS(Sky); VS(Water); VS(Post); PS(Ground, PS_Ground); PS(Std, PS_Std); PS(Basic, PS_Basic); PS(Points, PS_Points);
    PS(Fly, PS_Fly); PS(Stars, PS_Stars); PS(Line, PS_Line); PS(Sky, PS_Sky); PS(Water, PS_Water); PS(DepthRes, PS_DepthResolve); PS(Fx, PS_Fx); PS(Post, PS_Post);
    chk(dev->CreateHullShader(g_HS_Water, sizeof g_HS_Water, nullptr, &hsWater), "shader HS_Water"); PS(Chop, PS_Chop); PS(Fine, PS_Fine); PS(Dome, PS_Dome);
    chk(dev->CreateDomainShader(g_DS_Water, sizeof g_DS_Water, nullptr, &dsWater), "shader DS_Water"); cbSea = makeBuf(nullptr, SEA_ROWS * 16, D3D11_BIND_CONSTANT_BUFFER, true);
    PS(PostFx, PS_PostFx); PS(Down, PS_Down); PS(BlurH, PS_BlurH); PS(BlurV, PS_BlurV);
  const auto F3 = DXGI_FORMAT_R32G32B32_FLOAT, F4 = DXGI_FORMAT_R32G32B32A32_FLOAT, F2 = DXGI_FORMAT_R32G32_FLOAT, F1 = DXGI_FORMAT_R32_FLOAT;
    const auto VD = D3D11_INPUT_PER_VERTEX_DATA, ID = D3D11_INPUT_PER_INSTANCE_DATA;
  D3D11_INPUT_ELEMENT_DESC im[] = {{"POSITION", 0, F3, 0, 0, VD, 0}, {"NORMAL", 0, DXGI_FORMAT_R8G8B8A8_SNORM, 0, 12, VD, 0}, {"TEXCOORD", 0, F2, 0, 16, VD, 0},
    {"COLOR", 0, DXGI_FORMAT_R16G16B16A16_FLOAT, 0, 24, VD, 0}, {"TEXCOORD", 1, F4, 0, 32, VD, 0}, {"I", 0, F4, 1, 0, ID, 1}, {"I", 1, F4, 1, 16, ID, 1}, {"I", 2, F4, 1, 32, ID,
      1}, {"I", 3, F4, 1, 48, ID, 1}, {"I", 4, F4, 1, 64, ID, 1}};
  chk(dev->CreateInputLayout(im, 10, g_VS_Mesh, sizeof g_VS_Mesh, &ilMesh), "layout"); D3D11_INPUT_ELEMENT_DESC ip[] = {{"POSITION", 0, F3, 0, 0, ID, 1}, {"PSIZE", 0, F1, 0, 12,
    ID, 1}, {"COLOR", 0, F4, 0, 16, ID, 1}}; chk(dev->CreateInputLayout(ip, 3, g_VS_Points, sizeof g_VS_Points, &ilPoint), "layout"); for (auto& e : ip) { e.InputSlotClass = VD;
    e.InstanceDataStepRate = 0; } chk(dev->CreateInputLayout(ip, 3, g_VS_Line, sizeof g_VS_Line, &ilLine), "layout");
  cbFrame = makeBuf(nullptr, sizeof(CBFrame), D3D11_BIND_CONSTANT_BUFFER, true); cbMat = makeBuf(nullptr, sizeof(CBMat), D3D11_BIND_CONSTANT_BUFFER, true);
    ringBuf = makeBuf(nullptr, RING * sizeof(Inst), D3D11_BIND_VERTEX_BUFFER, true);
  auto smp = [&](D3D11_FILTER f, D3D11_TEXTURE_ADDRESS_MODE a, ComPtr<ID3D11SamplerState>& o) { D3D11_SAMPLER_DESC d{}; d.Filter = f; d.AddressU = d.AddressV = d.AddressW = a;
    d.MaxAnisotropy = 16; d.MaxLOD = D3D11_FLOAT32_MAX; dev->CreateSamplerState(&d, &o); }; smp(D3D11_FILTER_ANISOTROPIC, D3D11_TEXTURE_ADDRESS_WRAP, smpRep);
    smp(D3D11_FILTER_MIN_MAG_MIP_POINT, D3D11_TEXTURE_ADDRESS_CLAMP, smpPoint); smp(D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_CLAMP, smpLin);
  auto rs = [&](D3D11_CULL_MODE c, bool clip, ComPtr<ID3D11RasterizerState>& o) { D3D11_RASTERIZER_DESC d{}; d.FillMode = D3D11_FILL_SOLID; d.CullMode = c;
    d.FrontCounterClockwise = TRUE; d.DepthClipEnable = clip; d.MultisampleEnable = TRUE; dev->CreateRasterizerState(&d, &o); }; rs(D3D11_CULL_BACK, true, rsBack);
    rs(D3D11_CULL_NONE, true, rsNone); rs(D3D11_CULL_FRONT, false, rsShFront); rs(D3D11_CULL_NONE, false, rsShNone);
  auto ds = [&](bool t, bool wr, D3D11_COMPARISON_FUNC f, ComPtr<ID3D11DepthStencilState>& o) { D3D11_DEPTH_STENCIL_DESC d{}; d.DepthEnable = t;
    d.DepthWriteMask = wr ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO; d.DepthFunc = f; dev->CreateDepthStencilState(&d, &o); };
    ds(true, true, D3D11_COMPARISON_GREATER_EQUAL, dsRW); ds(true, false, D3D11_COMPARISON_GREATER_EQUAL, dsR); ds(false, false, D3D11_COMPARISON_ALWAYS, dsOff);
    ds(true, true, D3D11_COMPARISON_LESS_EQUAL, dsShadow);
  auto bl = [&](bool on, D3D11_BLEND dst, ComPtr<ID3D11BlendState>& o) { D3D11_BLEND_DESC d{}; auto& r = d.RenderTarget[0]; r.BlendEnable = on; r.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    r.DestBlend = dst; r.BlendOp = r.BlendOpAlpha = D3D11_BLEND_OP_ADD; r.SrcBlendAlpha = D3D11_BLEND_ZERO; r.DestBlendAlpha = D3D11_BLEND_ONE; r.RenderTargetWriteMask = 15;
    dev->CreateBlendState(&d, &o); }; bl(true, D3D11_BLEND_INV_SRC_ALPHA, blAlpha); bl(true, D3D11_BLEND_ONE, blAdd); bl(false, D3D11_BLEND_ZERO, blOff);
  static Tex white; white.w = white.h = 1; white.px = {255, 255, 255, 255}; whiteSrv = texSrv(&white); makeCloudNoise(); makeBack();
  Photo = quality == 3 && photoReady(); makeSceneTargets(); makeShadows();
    logf("GPU: %s, %dx%d, dpr %.2f, %dx MSAA", gfxAdapter.c_str(), w, h, gfxDpr, samples);
}
void gfxQuality(int q) { if (q == (Photo ? 3 : Qual)) return; if (Photo) { Photo = false; photoDrop(); } Qual = std::min(q, 2);
  Photo = q == 3 && photoReady(); makeSceneTargets(); makeShadows(); }
void gfxRenderScale(double s) { if (fabs(s - rScale) < 1e-4) return; rScale = s; makeSceneTargets(); }
void gfxResize(int w, int h) {
  if (!swap || w < 1 || h < 1 || (w == gfxW && h == gfxH)) return; gfxW = w; gfxH = h; d2dCtx->SetTarget(nullptr); d2dBack.Reset(); d2dBlur.Reset(); backRtv.Reset();
    backTex.Reset(); blurA = {}; blurB = {}; ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->ClearState(); ctx->Flush();
  chk(swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0), "ResizeBuffers"); makeBack(); makeSceneTargets();
}

// ================================================================= instances
static void packM(float* o, const M4& m) { for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) o[r * 4 + c] = (float)m.e[c * 4 + r]; }
void InstSet::set(int i, const V& p, const Q& q, const V& s) { M4 m; m.compose(p, q, s); packM(d[i].m, m); }
void InstSet::buildCells(double gr, double CS) {
  std::map<std::pair<int, int>, std::vector<Inst>> m; int n = count < 0 ? (int)d.size() : count; for (int k = 0; k < n;
    k++) m[{(int)floor(d[k].m[3] / CS), (int)floor(d[k].m[11] / CS)}].push_back(d[k]);
  d.clear(); cells.clear(); for (auto& [key, v] : m) { V lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9}; for (auto& q : v) { double s = 0; for (int c = 0; c < 3;
    c++) s = std::max(s, sqrt((double)q.m[c] * q.m[c] + (double)q.m[4 + c] * q.m[4 + c] + (double)q.m[8 + c] * q.m[8 + c])); double r = s * gr + 0.3; for (int a = 0; a < 3; a++) {
    double p = q.m[a * 4 + 3]; double &l = a == 0 ? lo.x : a == 1 ? lo.y : lo.z, &h = a == 0 ? hi.x : a == 1 ? hi.y : hi.z; l = std::min(l, p - r); h = std::max(h, p + r); } }
    V c = lo.clone().add(hi).multiplyScalar(0.5); cells.push_back({(int)d.size(), (int)v.size(), c, c.distanceTo(hi)}); d.insert(d.end(), v.begin(), v.end()); }
    count = (int)d.size();
}

// ================================================================= drawing
struct Item3 { Node* n; double z; }; static std::vector<Item3> opaque, transp; struct Plane { V n; double d; }; using Frustum = std::vector<Plane>;
static Frustum frustumOf(const M4& m, bool reversedInf) { Frustum f; const double* e = m.e; auto row = [&](int r, double s) {
  Plane p{{e[3] + s * e[r], e[7] + s * e[4 + r], e[11] + s * e[8 + r]}, e[15] + s * e[12 + r]}; double l = p.n.length(); p.n.divideScalar(l); p.d /= l; f.push_back(p); };
  row(0, 1); row(0, -1); row(1, 1); row(1, -1); (void)reversedInf; return f; }
static bool visible(const Frustum& f, const V& c, double r) { for (auto& p : f) if (p.n.dot(c) + p.d < -r) return false; return true; }
static Frustum viewFr, lightFr; static bool lightOn = false;
static void gather(Node* n, const M4& pw) { if (!n->visible || n->minQuality > Qual) return;
  if (n->reach > 0 && !visible(viewFr, n->pos, n->reach) && !(lightOn && n->cast && visible(lightFr, n->pos, n->reach))) return; M4 l; l.compose(n->pos, n->q, n->scale);
    n->world = M4::mul(pw, l); if (n->geo) { V p{n->world.e[12], n->world.e[13], n->world.e[14]}; (n->mat->transparent ? transp : opaque).push_back({n, p.distanceTo(FP.camPos)});
    } for (Node* k : n->kids) gather(k, n->world); }
static double fadeAt = 1e9;   // where the node being drawn stops
static double gfxDetailScale() { return Qual == 2 ? 1 : Qual == 1 ? 0.76 : 0.52; }
static CBMat cbNow; bool gfxFinest = false, gfxMorph = true;
// gfxMorph off: shapes change places at once, as they did before they slid (so a tool can show what the sliding is worth).
// gfxFinest: draw the finest shape of everything, everywhere (the picture a tool compares the real one with)
// The shape about to be drawn shows only the instances between lo and hi metres away, and slides its vertices onto the next coarser shape between from and to.
static void lodWindow(double lo, double hi, double from, double to) { f4(cbNow.lod, lo, hi, from, to); mapWrite(cbMat.Get(), &cbNow, sizeof cbNow); }
static void setMat(const Mat& m, bool receive) {
  CBMat& c = cbNow; f4(c.lod, 0, 0, 0, 0); f4(c.color, m.color, m.opacity); f4(c.emissive, m.emissive, m.rough);
  f4(c.prm, m.metal, (double)(int)m.leafy, m.map != nullptr, receive);
    f4(c.uvs, m.ru, m.rv, m.flat, m.dbl); f4(c.misc, m.srgb, m.tone, m.wind, m.anim); f4(c.wat, m.tint, m.kAbs); f4(c.misc2, m.ocean, m.vcol, m.fishLen, m.type == Shade::Ground);
      f4(c.rel, (double)(int)m.relief, m.perMetre, m.depth, m.byUv); f4(c.fade, m.fadeLen > 0 ? fadeAt : 1e9, std::max(m.fadeLen, 1.0), 0, 0);
    mapWrite(cbMat.Get(), &c, sizeof c); ID3D11ShaderResourceView* s = texSrv(m.map); ctx->PSSetShaderResources(0, 1, &s);
}
GfxCount gfxCount; std::map<const Geo*, double> gfxTris;
static const Geo* drawing = nullptr; static void counted(UINT idx, UINT inst, UINT first) { gfxCount.draws++; gfxCount.tris += idx / 3.0 * inst;
  gfxTris[drawing] += idx / 3.0 * inst; ctx->DrawIndexedInstanced(idx, inst, 0, 0, first); }
static void drawNode(Node* n, const Frustum& fr, int shadow = -1) {   // shadow: which shadow map is being drawn, or -1
  Geo& g = *n->geo; g.upload(); UINT st[2] = {sizeof(CardV), sizeof(Inst)}, of[2] = {0, 0}; ID3D11Buffer* vb[2] = {g.vb.Get(), nullptr};
    ctx->IASetIndexBuffer(g.ib.Get(), g.wide ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0);
  if (InstSet* s = n->inst) {
    int cnt = s->count < 0 ? (int)s->d.size() : s->count; if (!cnt) return; if (s->buf && s->dynamic && s->cap < s->d.size()) s->buf.Reset();
    if (!s->buf && s->slot.first >= 0) poolGive(s); if (!s->buf) { s->cap = s->d.size();
      s->buf = makeBuf(s->dynamic ? nullptr : s->d.data(), s->d.size() * sizeof(Inst), D3D11_BIND_VERTEX_BUFFER, s->dynamic); s->dirty = s->dynamic;
      if (s->lean && !s->dynamic) { s->count = cnt; std::vector<Inst>().swap(s->d); } }
      if (s->dirty && s->dynamic) { mapWrite(s->buf.Get(), s->d.data(), cnt * sizeof(Inst)); s->dirty = false; }
    /* shadows are cast by the same shapes either way: a shadow map cannot show a single leaf */ const bool finest = gfxFinest && shadow < 0, mo = n->morph && !finest && gfxMorph;
    if (mo && !n->farGeo) lodWindow(n->win[0], n->win[1], n->win[2], n->win[3]);
    vb[1] = s->buf.Get(); ctx->IASetVertexBuffers(0, 2, vb, st, of); if (s->cells.empty()) { drawing = &g; counted(g.count, cnt, 0); return; }
    // close cells use the detailed shape, the rest the simple one
    auto runs = [&](UINT indices, auto&& want) {
      int first = -1, run = 0; auto flush = [&] { if (first >= 0) counted(indices, run, first); first = -1; run = 0; };
      for (auto& c : s->cells) { if (visible(fr, c.c, c.r) && want(c)) { if (first < 0) first = c.first; run += c.n; } else flush(); } flush();
    };
    drawing = &g; if (!n->farGeo) { runs(g.count, [](auto&) { return true; }); return; }
    const double nearD = n->lodDist * (Qual == 2 ? 1 : Qual == 1 ? 0.7 : 0.35), vastD = n->vastGeo ? n->vastDist * (Qual == 2 ? 1 : Qual == 1 ? 0.8 : 0.45) : 1e9,
      farD = Qual == 0 ? n->farDist * 0.6 : n->farDist; auto away = [](const InstSet::Cell& c) { return c.c.distanceTo(FP.camPos) - c.r; };
    if (finest) { runs(g.count, [&](auto& c) { return away(c) < farD; }); return; }
    if (mo) {   // each instance is drawn by exactly one shape: the card hides it from the others, so a cell near a boundary is simply sent with both
      struct Lv { Geo* g; double lo, hi, from, to; }; const double E = n->morphEnd * gfxDetailScale(), e1 = std::max(E, nearD + 1), e2 = std::max(E, vastD + 1);
      Lv lv[3] = {{&g, 0, nearD, nearD * 0.65, nearD}, {n->farGeo, nearD, vastD, std::max(nearD, vastD * 0.65), vastD}, {n->vastGeo, vastD, 1e9, vastD + (e2 - vastD) * 0.3, e2}};
      if (!n->vastGeo) lv[1] = {n->farGeo, nearD, 1e9, nearD + (e1 - nearD) * 0.3, e1}; if (shadow > 0) lv[1].lo = 0;   /* the wide shadow map does without the finest shape */
      for (int j = shadow > 0 ? 1 : 0; j < 3 && lv[j].g; j++) { Lv& L = lv[j]; L.g->upload(); ID3D11Buffer* lb[2] = {L.g->vb.Get(), s->buf.Get()};
        ctx->IASetVertexBuffers(0, 2, lb, st, of); ctx->IASetIndexBuffer(L.g->ib.Get(), L.g->wide ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0);
        lodWindow(L.lo, L.hi, L.from, L.to); drawing = L.g;
        runs(L.g->count, [&](auto& c) { const double d = c.c.distanceTo(FP.camPos); return d - c.r < std::min(L.hi, farD) && d + c.r >= L.lo; }); }
      return; }
    const double fineD = shadow < 0 ? nearD : shadow == 0 ? 5.0 : -1.0; if (shadow <= 0) runs(g.count, [&](auto& c) { return away(c) < fineD; });
      /* a shadow does not need every leaf */ Geo& fg = *n->farGeo; fg.upload(); ID3D11Buffer* fb[2] = {fg.vb.Get(), s->buf.Get()}; ctx->IASetVertexBuffers(0, 2, fb, st, of);
      ctx->IASetIndexBuffer(fg.ib.Get(), fg.wide ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0);
    drawing = &fg; runs(fg.count, [&](auto& c) { const double d = away(c); return d >= fineD && d < farD && d < (shadow > 0 ? 30.0 : vastD); }); if (!n->vastGeo) return;
    Geo& hg = *n->vastGeo; hg.upload(); fb[0] = hg.vb.Get(); ctx->IASetVertexBuffers(0, 2, fb, st, of);
      ctx->IASetIndexBuffer(hg.ib.Get(), hg.wide ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0);
    drawing = &hg; runs(hg.count, [&](auto& c) { const double d = away(c); return d >= (shadow > 0 ? 30.0 : vastD) && d < farD; });
  } else {
    double sc = 0; for (int c = 0; c < 3; c++) sc = std::max(sc, V{n->world.e[c * 4], n->world.e[c * 4 + 1], n->world.e[c * 4 + 2]}.length());
      if (n->mat->type != Shade::Water && !visible(fr, {n->world.e[12], n->world.e[13], n->world.e[14]}, g.rad * sc + 0.5)) return;
    Inst i{}; packM(i.m, n->world); i.c[0] = i.c[1] = i.c[2] = 1; if (ringPos >= RING) ringPos = 0; D3D11_MAPPED_SUBRESOURCE m;
      if (FAILED(ctx->Map(ringBuf.Get(), 0, ringPos == 0 ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE, 0, &m))) return; memcpy((Inst*)m.pData + ringPos, &i, sizeof i);
      ctx->Unmap(ringBuf.Get(), 0);
    vb[1] = ringBuf.Get(); ctx->IASetVertexBuffers(0, 2, vb, st, of); drawing = &g; counted(g.count, 1, ringPos++);
  }
}
// ---- what each pass costs the card. Off until somebody asks (`probe passes`), so a player pays nothing for it. The answers arrive a few frames late: waiting for
// them would stall the card and spoil the measurement, so four frames' worth of questions are kept in flight and a frame whose answer is not back is left out.
struct Clock { static const int N = 40; ComPtr<ID3D11Query> dis, at[N]; const char* name[N]; double tris[N]; int n = 0, draws[N]; bool asked = false; };
static Clock clocks[4]; static int clockAt = -1; static bool clockOn = false, clockOpen = false; struct Pass { const char* name; double ms = 0, tris = 0, draws = 0; };
static std::vector<Pass> passes; static int passFrames = 0;
static void mark(const char* name) { if (!clockOpen) return; Clock& c = clocks[clockAt]; if (c.n >= Clock::N) return;
  if (!c.at[c.n]) { D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP, 0};
    if (FAILED(dev->CreateQuery(&q, &c.at[c.n]))) return; } c.name[c.n] = name; c.tris[c.n] = gfxCount.tris; c.draws[c.n] = gfxCount.draws; ctx->End(c.at[c.n++].Get()); }
static void clockRead(Clock& c) { c.asked = false; D3D11_QUERY_DATA_TIMESTAMP_DISJOINT d; UINT64 t[Clock::N];
  if (ctx->GetData(c.dis.Get(), &d, sizeof d, 0) != S_OK || d.Disjoint) return; for (int k = 0; k < c.n; k++) if (ctx->GetData(c.at[k].Get(), &t[k], 8, 0) != S_OK) return;
  passFrames++; for (int k = 1; k < c.n; k++) { Pass* p = nullptr; for (auto& q : passes) if (!strcmp(q.name, c.name[k])) p = &q;
    if (!p) { passes.push_back({c.name[k]}); p = &passes.back(); }
    p->ms += (double)(t[k] - t[k - 1]) * 1e3 / (double)d.Frequency; p->tris += c.tris[k] - c.tris[k - 1]; p->draws += c.draws[k] - c.draws[k - 1]; } }
static void clockBegin() { if (!clockOn) return; clockAt = (clockAt + 1) % 4; Clock& c = clocks[clockAt]; if (c.asked) clockRead(c); if (!c.dis) {
    D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; if (FAILED(dev->CreateQuery(&q, &c.dis))) return; } c.n = 0; ctx->Begin(c.dis.Get()); clockOpen = true; mark("start"); }
static void clockEnd() { if (!clockOpen) return; clockOpen = false; Clock& c = clocks[clockAt]; ctx->End(c.dis.Get()); c.asked = true; }
std::string gfxPasses() {   // average milliseconds on the card, millions of triangles and draw calls per pass since the last time this was asked
  clockOn = true; std::string s = "{\"card\":\"" + gfxAdapter + "\""; char b[200]; double sum = 0; const double n = std::max(1, passFrames);
  for (auto& p : passes) { snprintf(b, sizeof b, ",\"%s\":[%.3f,%.2f,%.0f]", p.name, p.ms / n, p.tris / n / 1e6, p.draws / n); s += b; sum += p.ms / n; }
  snprintf(b, sizeof b, ",\"total\":%.3f,\"frames\":%d}", sum, passFrames); passes.clear(); passFrames = 0; return s + b; }
static void viewport(int w, int h) { D3D11_VIEWPORT v{0, 0, (float)w, (float)h, 0, 1}; ctx->RSSetViewports(1, &v); }
static void fullscreen(ID3D11PixelShader* ps, ID3D11RenderTargetView* t, int w, int h, std::initializer_list<ID3D11ShaderResourceView*> srv) {
  ID3D11ShaderResourceView* no[4] = {}; ctx->PSSetShaderResources(0, 4, no); ctx->OMSetRenderTargets(1, &t, nullptr); viewport(w, h); ctx->VSSetShader(vsPost.Get(), nullptr, 0);
  ctx->PSSetShader(ps, nullptr, 0); ctx->PSSetShaderResources(0, (UINT)srv.size(), srv.begin()); ctx->IASetInputLayout(nullptr); ctx->RSSetState(rsNone.Get());
  ctx->OMSetBlendState(blOff.Get(), nullptr, ~0u); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 4, no); }
static void drawWaves() {   // sum the short waves into their two squares, and hand the rest of the sea to every shader that needs it
  if (!FP.water || FP.waterN < SEA_ROWS * 4) return; static float f[SEA_ROWS * 4]; memcpy(f, FP.water, sizeof f); f[12] = (float)FP.mist; f[13] = (float)FP.mistBase;
  f[14] = (float)FP.mistTop; mapWrite(cbSea.Get(), f, sizeof f); ID3D11ShaderResourceView* no[3] = {}; ctx->PSSetShaderResources(28, 3, no); ctx->DSSetShaderResources(28, 2, no);
  ID3D11Buffer* b = cbSea.Get(); ctx->PSSetConstantBuffers(4, 1, &b); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  fullscreen(psChop.Get(), chopT.rtv.Get(), chopT.w, chopT.h, {}); fullscreen(psFine.Get(), fineT.rtv.Get(), fineT.w, fineT.h, {});
    fullscreen(psDome.Get(), domeT.rtv.Get(), domeT.w, domeT.h, {});
  ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->GenerateMips(domeT.srv.Get()); ctx->GenerateMips(chopT.srv.Get()); ctx->GenerateMips(fineT.srv.Get());
    ID3D11ShaderResourceView* sq[4] = {chopT.srv.Get(), fineT.srv.Get(), domeT.srv.Get(),
    lullSrv.Get()}; ctx->PSSetShaderResources(28, 4, sq);
  ctx->DSSetShaderResources(28, 2, sq); ctx->DSSetShaderResources(9, 1, ripSrv.GetAddressOf());
}
static void sheet(bool on) {   // water is drawn as patches that the card cuts up; everything else as plain triangles
  ctx->HSSetShader(on ? hsWater.Get() : nullptr, nullptr, 0); ctx->DSSetShader(on ? dsWater.Get() : nullptr, nullptr, 0);
  ctx->IASetPrimitiveTopology(on ? D3D11_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST : D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  if (on) { ID3D11Buffer *b[2] = {cbFrame.Get(), cbMat.Get()}, *s4 = cbSea.Get(); ctx->DSSetConstantBuffers(0, 2, b); ctx->DSSetConstantBuffers(4, 1, &s4);
    ctx->HSSetConstantBuffers(0, 2, b); ctx->HSSetConstantBuffers(4, 1, &s4);
    ID3D11SamplerState* s[3] = {smpRep.Get(), smpPoint.Get(), smpLin.Get()}; ctx->DSSetSamplers(0, 3, s); }
}
// An orthographic light camera, moved in whole texels so that edges do not crawl when the body walks. The grid hangs on the spot where the map was last centred, not on
// the middle of the world: the sun turns the grid a little every frame, and a grid turned about a point a kilometre off jumps by several texels each time.
static M4 shadowMatrix(const V& ctr, const V& dir, double ext, int size, V& hook) {
  V z = dir.clone().normalize(), x, y; x.crossVectors({0, 1, 0}, z); if (x.lengthSq() < 1e-8) x.set(1, 0, 0); x.normalize(); y.crossVectors(z, x);
    double tx = 2 * ext / size, hx = hook.dot(x), hy = hook.dot(y), cx = hx + floor((ctr.dot(x) - hx) / tx + 0.5) * tx, cy = hy + floor((ctr.dot(y) - hy) / tx + 0.5) * tx,
      cz = ctr.dot(z) + 120, nr = ext > 40 ? -200 : 1,
    fr = ext > 40 ? 480 : 260;
  if (FAULT != Fault::ShadowHops) hook = ctr.clone().addScaledVector(x, cx - ctr.dot(x)).addScaledVector(y, cy - ctr.dot(y));
  M4 m; double* e = m.e; e[0] = x.x / ext; e[4] = x.y / ext; e[8] = x.z / ext; e[12] = -cx / ext; e[1] = y.x / ext; e[5] = y.y / ext; e[9] = y.z / ext; e[13] = -cy / ext;
    e[2] = -z.x / (fr - nr); e[6] = -z.y / (fr - nr); e[10] = -z.z / (fr - nr); e[14] = (cz - nr) / (fr - nr); e[3] = e[7] = e[11] = 0; e[15] = 1; return m;
}
#include "photo.inl"
void gfxScene(bool wantBlur) {
  gfxCount = {}; gfxTris.clear(); opaque.clear(); transp.clear(); const FrameParams& F = FP; V f = V{0, 0, -1}.applyQuaternion(F.camQ), r = V{1, 0, 0}.applyQuaternion(F.camQ),
    u = V{0, 1, 0}.applyQuaternion(F.camQ); const double nearZ = 0.035, p11 = 1 / tan(F.fov * D2R / 2), p00 = p11 * gfxH / gfxW;
  // reversed, infinite far plane
  M4 vp; double* e = vp.e; auto row = [&](int k, const V& a, double s, double o) { e[k] = a.x * s; e[4 + k] = a.y * s; e[8 + k] = a.z * s; e[12 + k] = -a.dot(F.camPos) * s + o; };
    row(0, r, p00, 0); row(1, u, p11, 0); row(2, {0, 0, 0}, 0, nearZ); row(3, f, 1, 0);
  CBFrame c{}; fm(c.viewProj, vp); bool shOn = shd[0].size > 0 && F.sunDir.y > 0.02 && std::max({F.sunCol.r, F.sunCol.g, F.sunCol.b}) > 0.002; M4 sm[2];
    const double ext[2] = {30, 130};
  for (int k = 0; k < 2; k++) if (shOn && shd[k].size) { static V hook[2]; sm[k] = shadowMatrix(F.shadowCenter, F.sunDir, ext[k], shd[k].size, hook[k]); M4 bias; bias.e[0] = 0.5;
    bias.e[5] = -0.5;
    bias.e[12] = bias.e[13] = 0.5; fm(c.shadowM[k], M4::mul(bias, sm[k])); }
  f4(c.camPos, F.camPos, F.time); f4(c.camFwd, f, F.exposure); f4(c.camRight, r, rh); f4(c.camUp, u, gfxDpr * rScale); f4(c.sunDir, F.sunDir, F.fogDensity);
    f4(c.sunCol, F.sunCol, shOn); f4(c.hemiSky, F.hemiSky, Qual == 2 ? 1 : 0); f4(c.hemiGnd, F.hemiGnd, shd[0].size ? 1.0 / shd[0].size : 0);
    f4(c.fogCol, F.fog, shOn && shd[1].size ? 1.0 / shd[1].size : 0); f4(c.proj, p00, p11, nearZ, F.under > 0); f4(c.skySun, F.skySun, F.moonVis);
    f4(c.moonDir, F.moonDir, F.skyTime); f4(c.skyParams, 1.6, F.turbidity, F.cover, 0.42); f4(c.skySunCol, F.skySunCol, 0); f4(c.skyAmb, F.skyAmb, 0);
    f4(c.wSunCol, F.wSun, F.wLight); f4(c.wSkyCol, F.wSky, 0); f4(c.wHorCol, F.wHor, 0);
  viewFr = frustumOf(vp, true); lightOn = shOn; if (shOn) lightFr = frustumOf(shd[1].size ? sm[1] : sm[0], false); if (Photo) photoAim(); gather(&scene, M4());
  f4(c.push, F.pushAt, F.pushR); f4(c.ripple, F.ripX, F.ripZ, F.ripSize, F.seaState); f4(c.sigma, F.sigma, F.waterY); f4(c.wind, F.wind, F.snow);
    f4(c.air, F.wet, F.yearCos, F.rain, Qual); f4(c.cloud, F.cloudX, F.cloudZ, F.cloudBase, F.storm); f4(c.moonUp, F.moonUp, F.moonBright);
    const int nl = std::min(8, (int)F.lamps.size()), nc = std::min(32, (int)F.hollows.size());
      f4(c.counts, nl, nc, FAULT == Fault::DarkSeam ? 1 : FAULT == Fault::BlueHills ? 2 : FAULT == Fault::LeafSpecks ? 3 : FAULT == Fault::CutRings ? 4
        : FAULT == Fault::ClockWind ? 5 : 0, 0);
    f4(c.blown, F.blown.x, 0, F.blown.z, 0);
    memcpy(c.soilMap, soilBox, sizeof soilBox); for (int k = 0; k < 4; k++) { c.pond[k] = (float)F.pond[k]; c.flow[k] = (float)F.flow[k]; }
  for (int k = 0; k < nl; k++) { f4(c.lampP[k], F.lamps[k].p, F.lamps[k].r); f4(c.lampC[k], F.lamps[k].c, 0); } for (int k = 0; k < nc; k++) { const auto& q = F.hollows[k];
    f4(c.caveP[k], q.p, q.depth); f4(c.caveR[k], q.r, std::max(0, q.from), 0, 0); }
  ctx->VSSetShaderResources(4, 1, flexSrv.GetAddressOf()); ctx->PSSetShaderResources(5, 1, cloudSrv.GetAddressOf()); ctx->PSSetShaderResources(6, 1, reliefSrv.GetAddressOf());
    ctx->VSSetShaderResources(6, 1, reliefSrv.GetAddressOf());
  ctx->PSSetShaderResources(10, 1, soilSrv.GetAddressOf()); ctx->PSSetShaderResources(9, 1, ripSrv.GetAddressOf()); ctx->VSSetShaderResources(9, 1, ripSrv.GetAddressOf());
  ID3D11Buffer* cbs[2] = {cbFrame.Get(), cbMat.Get()}; ctx->VSSetConstantBuffers(0, 2, cbs); ctx->PSSetConstantBuffers(0, 2, cbs);
    ID3D11SamplerState* ss[3] = {smpRep.Get(), smpPoint.Get(), smpLin.Get()}; ctx->PSSetSamplers(0, 3, ss); ctx->VSSetSamplers(0, 3, ss); drawWaves();
      ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11ShaderResourceView* no[4] = {}; ctx->PSSetShaderResources(0, 4, no); ctx->IASetInputLayout(ilMesh.Get());
  if (Photo) { photoScene(c, vp, wantBlur); return; }
  clockBegin();
  // ---- shadow maps
  if (shOn) for (int k = 0; k < 2; k++) { if (!shd[k].size) continue; CBFrame sc = c; fm(sc.viewProj, sm[k]); mapWrite(cbFrame.Get(), &sc, sizeof sc);
    ctx->OMSetRenderTargets(0, nullptr, shd[k].dsv.Get()); ctx->ClearDepthStencilView(shd[k].dsv.Get(), D3D11_CLEAR_DEPTH, 1, 0); viewport(shd[k].size, shd[k].size);
    ctx->OMSetDepthStencilState(dsShadow.Get(), 0); ctx->VSSetShader(vsDepth.Get(), nullptr, 0); Frustum fr = frustumOf(sm[k], false);
      for (auto& it : opaque) { Node* n = it.n; if (!n->cast) continue; const Mat& m = *n->mat; fadeAt = Qual == 0 ? n->farDist * 0.6 : n->farDist; setMat(m, false);
        ctx->RSSetState(m.dbl ? rsShNone.Get() : rsShFront.Get());
        ctx->PSSetShader(nullptr, nullptr, 0); drawNode(n, fr, k); } mark(k ? "shadow far" : "shadow near"); }
  // ---- opaque
  mapWrite(cbFrame.Get(), &c, sizeof c); ID3D11RenderTargetView* rt = msColor.rtv.Get(); ctx->OMSetRenderTargets(1, &rt, dsv.Get());
    ctx->ClearDepthStencilView(dsv.Get(), D3D11_CLEAR_DEPTH, 0, 0); const float blk[4] = {0, 0, 0, 1}; ctx->ClearRenderTargetView(rt, blk); viewport(rw, rh);
    ID3D11ShaderResourceView* sh[2] = {shd[0].srv.Get(), shd[1].srv.Get()}; ctx->PSSetShaderResources(1, 2, sh); ctx->OMSetBlendState(blOff.Get(), nullptr, ~0u);
    Frustum fr = frustumOf(vp, true);
  ctx->OMSetDepthStencilState(dsRW.Get(), 0); ctx->VSSetShader(vsMesh.Get(), nullptr, 0);
  auto drawMesh = [&](Node* n) { const Mat& m = *n->mat; fadeAt = Qual == 0 ? n->farDist * 0.6 : n->farDist; setMat(m, n->receive);
    ctx->RSSetState(m.dbl ? rsNone.Get() : rsBack.Get());
    ctx->VSSetShader(m.type == Shade::Water ? vsWater.Get() : vsMesh.Get(), nullptr, 0);
    ctx->PSSetShader(m.type == Shade::Water ? psWater.Get() : m.type == Shade::Basic ? psBasic.Get() : m.type == Shade::Ground ? psGround.Get() : psStd.Get(), nullptr, 0);
    if (m.type == Shade::Water) { sheet(true); drawNode(n, fr); sheet(false); } else drawNode(n, fr); }; for (auto& it : opaque) if (!it.n->shadowOnly) drawMesh(it.n);
  mark("solid");
  // ---- sky behind everything
  ctx->IASetInputLayout(nullptr); ctx->OMSetDepthStencilState(dsR.Get(), 0); ctx->RSSetState(rsNone.Get()); ctx->VSSetShader(vsSky.Get(), nullptr, 0);
    ctx->PSSetShader(psSky.Get(), nullptr, 0); ctx->Draw(3, 0);
  mark("sky");
  // ---- a copy of what is behind the water, so that the water can bend, dim and colour it
  ctx->OMSetRenderTargets(0, nullptr, nullptr); if (samples > 1) ctx->ResolveSubresource(color.tex.Get(), 0, msColor.tex.Get(), 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    else ctx->CopySubresourceRegion(color.tex.Get(), 0, 0, 0, 0, msColor.tex.Get(), 0, nullptr);
  if (samples > 1) fullscreen(psDepthRes.Get(), depthR.rtv.Get(), rw, rh, {nullptr, nullptr, nullptr, depthSrv.Get()}); else ctx->CopyResource(depthR.tex.Get(), msDepth.Get());
  if (Qual >= 1) ctx->GenerateMips(color.srv.Get());   // rough water mirrors a blurred world
  ctx->OMSetRenderTargets(1, &rt, dsv.Get()); viewport(rw, rh); ctx->PSSetShaderResources(1, 2, sh); ID3D11ShaderResourceView* behind[2] = {color.srv.Get(), depthR.srv.Get()};
    ctx->PSSetShaderResources(7, 2, behind); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->VSSetShader(vsMesh.Get(), nullptr, 0);
  mark("copy");
  // ---- transparent: stars, meshes back to front, particles, rain
  auto points = [&](PointSet* s) { if (!s->visible || s->d.empty()) return; if (!s->buf || s->cap < s->d.size()) { s->cap = s->d.size();
    s->buf = makeBuf(nullptr, s->cap * sizeof(PointV), D3D11_BIND_VERTEX_BUFFER, true); } mapWrite(s->buf.Get(), s->d.data(), s->d.size() * sizeof(PointV));
    UINT st = sizeof(PointV), of = 0; ctx->IASetVertexBuffers(0, 1, s->buf.GetAddressOf(), &st, &of); };
  ctx->OMSetBlendState(blAlpha.Get(), nullptr, ~0u); auto drawPts = [&](PointKind only, bool inv) { ctx->IASetInputLayout(ilPoint.Get());
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); ctx->RSSetState(rsNone.Get()); for (auto* s : pointSets) {
    if ((s->kind == only) == inv || !s->visible || s->d.empty()) continue; points(s); ctx->OMSetBlendState(s->additive ? blAdd.Get() : blAlpha.Get(), nullptr, ~0u);
    ctx->VSSetShader(s->kind == PointKind::Stars ? vsStars.Get() : vsPoints.Get(), nullptr, 0);
    ctx->PSSetShader(s->kind == PointKind::Stars ? psStars.Get() : s->kind == PointKind::Fly ? psFly.Get() : psPoints.Get(), nullptr, 0);
    ctx->DrawInstanced(4, (UINT)s->d.size(), 0, 0); } ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); }; drawPts(PointKind::Stars, false);
  std::stable_sort(transp.begin(), transp.end(), [](auto& a, auto& b) { return a.n->order != b.n->order ? a.n->order < b.n->order : a.z > b.z; }); bool ptsDone = false;
    auto meshState = [&] { ctx->IASetInputLayout(ilMesh.Get()); };
  meshState(); for (auto& it : transp) { if (!ptsDone && it.n->order > 2) { drawPts(PointKind::Stars, true); ptsDone = true; meshState(); } const Mat& m = *it.n->mat;
    ctx->OMSetBlendState(m.additive ? blAdd.Get() : blAlpha.Get(), nullptr, ~0u); ctx->OMSetDepthStencilState(!m.depthTest ? dsOff.Get() : m.depthWrite ? dsRW.Get() : dsR.Get(),
    0); drawMesh(it.n); ctx->OMSetDepthStencilState(dsR.Get(), 0); } if (!ptsDone) drawPts(PointKind::Stars, true);
  if (rainOpacity > 0.01 && !rainLines.d.empty()) { points(&rainLines); Mat rm; rm.color = C(0xaabbcc); rm.opacity = rainOpacity; setMat(rm, false);
    ctx->OMSetBlendState(blAlpha.Get(), nullptr, ~0u); ctx->IASetInputLayout(ilLine.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    ctx->VSSetShader(vsLine.Get(), nullptr, 0); ctx->PSSetShader(psLine.Get(), nullptr, 0); ctx->Draw((UINT)rainLines.d.size(), 0);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); }
  mark("clear things");
  // ---- resolve & post
  ID3D11ShaderResourceView* none2[2] = {}; ctx->PSSetShaderResources(7, 2, none2);
  ctx->OMSetRenderTargets(0, nullptr, nullptr); if (samples > 1) ctx->ResolveSubresource(color.tex.Get(), 0, msColor.tex.Get(), 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    else ctx->CopySubresourceRegion(color.tex.Get(), 0, 0, 0, 0, msColor.tex.Get(), 0, nullptr);
  ctx->PSSetShaderResources(0, 4, no); if (Qual == 2 || wantBlur) ctx->GenerateMips(color.srv.Get());
  if (Qual == 2) { fullscreen(psFx.Get(), fx.rtv.Get(), fx.w, fx.h, {nullptr, depthR.srv.Get()});
    fullscreen(psPostFx.Get(), backRtv.Get(), gfxW, gfxH, {color.srv.Get(), depthR.srv.Get(), fx.srv.Get()}); }
    else fullscreen(psPost.Get(), backRtv.Get(), gfxW, gfxH, {color.srv.Get()});
  if (wantBlur) { c.camUp[3] = (float)std::max(0.0, log2((double)color.w / blurA.w) - 0.5); mapWrite(cbFrame.Get(), &c, sizeof c);
    fullscreen(psDown.Get(), blurA.rtv.Get(), blurA.w, blurA.h, {color.srv.Get()}); fullscreen(psBlurH.Get(), blurB.rtv.Get(), blurB.w, blurB.h, {blurA.srv.Get()});
    fullscreen(psBlurV.Get(), blurA.rtv.Get(), blurA.w, blurA.h, {blurB.srv.Get()}); }
  ctx->OMSetRenderTargets(0, nullptr, nullptr); mark("post"); clockEnd();
}
ID2D1DeviceContext* gfxBeginUI() { ctx->OMSetRenderTargets(0, nullptr, nullptr); d2dCtx->SetTarget(d2dBack.Get()); d2dCtx->SetDpi((float)(96 * gfxDpr), (float)(96 * gfxDpr));
  d2dCtx->BeginDraw(); d2dCtx->SetTransform(D2D1::Matrix3x2F::Identity()); return d2dCtx.Get(); }
void gfxEndUI() { HRESULT hr = d2dCtx->EndDraw(); if (FAILED(hr)) logf("D2D EndDraw 0x%08X", (unsigned)hr); d2dCtx->SetTarget(nullptr); }
ID2D1Bitmap1* gfxBlur() { return d2dBlur.Get(); }
// Every frame still waiting for the card keeps its own copy of what it is drawn from, in the driver's memory: 32 MB blocks, kept for good. Showing a frame
// holds that queue short. Frames drawn and never shown, as the tests' steps are, piled up over twenty deep (2026-12-23, Low: 518 to 533 MB, against 476 to 483 with this wait).
int gfxMostWaiting = 0;
void gfxPace() { constexpr int N = 32; static ComPtr<ID3D11Query> q[N]; static int first = 0, waiting = 0; const int most = FAULT == Fault::NoPace ? N - 1 : 2; if (!ctx) return;
  auto& mine = q[(first + waiting) % N]; const D3D11_QUERY_DESC d{D3D11_QUERY_EVENT, 0}; if (!mine && FAILED(dev->CreateQuery(&d, &mine))) return;
  ctx->End(mine.Get()); ctx->Flush(); waiting++;
  for (const ULONGLONG t0 = GetTickCount64(); waiting;) { const bool busy = ctx->GetData(q[first].Get(), nullptr, 0, 0) == S_FALSE && GetTickCount64() - t0 < 1000;
    if (!busy) { first = (first + 1) % N; waiting--; } else if (waiting > most) Sleep(1); else break; }
  gfxMostWaiting = std::max(gfxMostWaiting, waiting); }
bool gfxPresent(bool vsync) { HRESULT hr = swap->Present(vsync ? 1 : 0, !vsync && tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);
  if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) chk(hr, "The graphics device was reset"); return hr != DXGI_STATUS_OCCLUDED; }
std::vector<uint8_t> gfxReadback(int& w, int& h) {
  w = gfxW; h = gfxH; D3D11_TEXTURE2D_DESC td; backTex->GetDesc(&td); td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.MiscFlags = 0;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ; ComPtr<ID3D11Texture2D> t; chk(dev->CreateTexture2D(&td, nullptr, &t), "staging"); ctx->CopyResource(t.Get(), backTex.Get());
    D3D11_MAPPED_SUBRESOURCE m; chk(ctx->Map(t.Get(), 0, D3D11_MAP_READ, 0, &m), "map"); std::vector<uint8_t> o(w * h * 4);
  for (int y = 0; y < h; y++) { const uint8_t* s = (uint8_t*)m.pData + y * m.RowPitch; for (int x = 0; x < w; x++) { uint8_t* d = &o[(y * w + x) * 4]; d[0] = s[x * 4 + 2];
    d[1] = s[x * 4 + 1]; d[2] = s[x * 4]; d[3] = 255; } } ctx->Unmap(t.Get(), 0); return o;
}

double gfxVideoMemoryMB() {   // local segment: memory on the card itself (or the share of main memory an integrated chip uses as its own)
  ComPtr<IDXGIDevice> dx; ComPtr<IDXGIAdapter> ad; ComPtr<IDXGIAdapter3> a3; DXGI_QUERY_VIDEO_MEMORY_INFO info{};
  if (!dev || FAILED(dev.As(&dx)) || FAILED(dx->GetAdapter(&ad)) || FAILED(ad.As(&a3)) || FAILED(a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info))) return -1;
  return info.CurrentUsage / 1048576.0;
}
