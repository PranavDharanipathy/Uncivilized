#include "gfx.h"
#include <d3d11_4.h>
#include <DirectXPackedVector.h>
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
static ComPtr<ID3D11ShaderResourceView> cloudSrv, flexSrv, reliefSrv, ripSrv; static ComPtr<ID3D11Texture2D> ripTex; static ComPtr<ID3D11Buffer> flexBuf; static size_t flexCap = 0;
static ComPtr<ID3D11PixelShader> psGround, psStd, psBasic, psPoints, psFly, psStars, psLine, psSky, psWater, psDepthRes, psFx, psPost, psPostFx, psDown, psBlurH, psBlurV;
static ComPtr<ID3D11InputLayout> ilMesh, ilPoint, ilLine; static ComPtr<ID3D11Buffer> cbFrame, cbMat, ringBuf; static UINT ringPos = 0; constexpr UINT RING = 4096;
static ComPtr<ID3D11SamplerState> smpRep, smpPoint, smpLin; static ComPtr<ID3D11RasterizerState> rsBack, rsNone, rsShFront, rsShNone;
  static ComPtr<ID3D11DepthStencilState> dsRW, dsR, dsOff, dsShadow; static ComPtr<ID3D11BlendState> blAlpha, blAdd, blOff; static ComPtr<ID3D11ShaderResourceView> whiteSrv;

struct CBFrame { float viewProj[16], shadowM[2][16], camPos[4], camFwd[4], camRight[4], camUp[4], sunDir[4], sunCol[4], hemiSky[4], hemiGnd[4], fogCol[4], proj[4], skySun[4],
  moonDir[4], skyParams[4], skySunCol[4], skyAmb[4], wSunCol[4], wSkyCol[4], wHorCol[4];
  float wind[4], air[4], cloud[4], moonUp[4], counts[4], lampP[8][4], lampC[8][4], caveP[32][4], caveR[32][4], push[4], ripple[4], sigma[4]; };
struct CBMat { float color[4], emissive[4], prm[4], uvs[4], misc[4], wat[4], misc2[4], rel[4], fade[4]; };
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
static void holds(ID3D11Texture2D* x, int kind) {   // every one here is 4 bytes a texel; mip chains add a third
  D3D11_TEXTURE2D_DESC d; x->GetDesc(&d); const long long top = 4LL * d.Width * d.Height * d.ArraySize * d.SampleDesc.Count;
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
  if (vb) return; count = (UINT)i.size(); for (auto& q : v) rad = std::max(rad, (float)sqrt(q.p[0] * q.p[0] + q.p[1] * q.p[1] + q.p[2] * q.p[2]));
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
    chk(dev->CreateShaderResourceView(x.Get(), nullptr, &slot), "SRV");
    return slot.Get();
}
static Target makeTarget(int w, int h, DXGI_FORMAT f, int smp = 1, int mips = 1) {
  Target t; t.w = std::max(w, 1); t.h = std::max(h, 1); D3D11_TEXTURE2D_DESC td{}; td.Width = t.w; td.Height = t.h; td.MipLevels = mips; td.ArraySize = 1; td.Format = f;
    td.SampleDesc.Count = smp; td.BindFlags = D3D11_BIND_RENDER_TARGET | (smp == 1 ? D3D11_BIND_SHADER_RESOURCE : 0);
    td.MiscFlags = mips != 1 ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;
  chk(dev->CreateTexture2D(&td, nullptr, &t.tex), "target"); holds(t.tex.Get(), HTarget); chk(dev->CreateRenderTargetView(t.tex.Get(), nullptr, &t.rtv), "rtv");
    if (smp == 1) chk(dev->CreateShaderResourceView(t.tex.Get(), nullptr, &t.srv), "srv"); return t;
}
void gfxWaste() { static Target t = makeTarget(4096, 4096, DXGI_FORMAT_R8G8B8A8_UNORM); }
static void makeSceneTargets() {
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
    int sz = Qual == 0 ? 0 : k == 0 ? (Qual == 2 ? 4096 : 2048) : Qual == 2 ? 2048 : 0; shd[k] = {}; shd[k].size = sz; if (!sz) continue;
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
void gfxRipples(const std::vector<float>& h, int n) {
  if (!dev) return;
  if (!ripTex) { D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = n; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R32_FLOAT; td.SampleDesc.Count = 1;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    chk(dev->CreateTexture2D(&td, nullptr, &ripTex), "ripples"); holds(ripTex.Get(), HTexture); chk(dev->CreateShaderResourceView(ripTex.Get(), nullptr, &ripSrv), "ripples"); }
  ctx->UpdateSubresource(ripTex.Get(), 0, nullptr, h.data(), n * 4, 0);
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
  if (!dev || all.empty()) return;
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
  Qual = quality; gfxW = w; gfxH = h; ComPtr<IDXGIFactory6> fac; chk(CreateDXGIFactory2(0, IID_PPV_ARGS(&fac)), "DXGI factory"); BOOL te = FALSE;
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
  static Tex white; white.w = white.h = 1; white.px = {255, 255, 255, 255}; whiteSrv = texSrv(&white); makeCloudNoise(); makeBack(); makeSceneTargets(); makeShadows();
    logf("GPU: %s, %dx%d, dpr %.2f, %dx MSAA", gfxAdapter.c_str(), w, h, gfxDpr, samples);
}
void gfxQuality(int q) { if (q == Qual) return; Qual = q; makeSceneTargets(); makeShadows(); }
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
static void setMat(const Mat& m, bool receive) {
  CBMat c; f4(c.color, m.color, m.opacity); f4(c.emissive, m.emissive, m.rough); f4(c.prm, m.metal, (double)(int)m.leafy, m.map != nullptr, receive);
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
    int cnt = s->count < 0 ? (int)s->d.size() : s->count; if (!cnt) return; if (s->buf && s->dynamic && s->cap < s->d.size()) s->buf.Reset(); if (!s->buf) { s->cap = s->d.size();
      s->buf = makeBuf(s->dynamic ? nullptr : s->d.data(), s->d.size() * sizeof(Inst), D3D11_BIND_VERTEX_BUFFER, s->dynamic); s->dirty = s->dynamic;
      if (s->lean && !s->dynamic) { s->count = cnt; std::vector<Inst>().swap(s->d); } }
      if (s->dirty && s->dynamic) { mapWrite(s->buf.Get(), s->d.data(), cnt * sizeof(Inst)); s->dirty = false; }
    vb[1] = s->buf.Get(); ctx->IASetVertexBuffers(0, 2, vb, st, of); if (s->cells.empty()) { drawing = &g; counted(g.count, cnt, 0); return; }
    // close cells use the detailed shape, the rest the simple one
    auto runs = [&](UINT indices, auto&& want) {
      int first = -1, run = 0; auto flush = [&] { if (first >= 0) counted(indices, run, first); first = -1; run = 0; };
      for (auto& c : s->cells) { if (visible(fr, c.c, c.r) && want(c)) { if (first < 0) first = c.first; run += c.n; } else flush(); } flush();
    };
    drawing = &g; if (!n->farGeo) { runs(g.count, [](auto&) { return true; }); return; }
    const double nearD = n->lodDist * (Qual == 2 ? 1 : Qual == 1 ? 0.7 : 0.35), vastD = n->vastGeo ? n->vastDist * (Qual == 2 ? 1 : Qual == 1 ? 0.8 : 0.45) : 1e9,
      farD = Qual == 0 ? n->farDist * 0.6 : n->farDist; auto away = [](const InstSet::Cell& c) { return c.c.distanceTo(FP.camPos) - c.r; };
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
static void viewport(int w, int h) { D3D11_VIEWPORT v{0, 0, (float)w, (float)h, 0, 1}; ctx->RSSetViewports(1, &v); }
static void fullscreen(ID3D11PixelShader* ps, ID3D11RenderTargetView* t, int w, int h, std::initializer_list<ID3D11ShaderResourceView*> srv) {
  ID3D11ShaderResourceView* no[4] = {}; ctx->PSSetShaderResources(0, 4, no); ctx->OMSetRenderTargets(1, &t, nullptr); viewport(w, h); ctx->VSSetShader(vsPost.Get(), nullptr, 0);
  ctx->PSSetShader(ps, nullptr, 0); ctx->PSSetShaderResources(0, (UINT)srv.size(), srv.begin()); ctx->IASetInputLayout(nullptr); ctx->RSSetState(rsNone.Get());
  ctx->OMSetBlendState(blOff.Get(), nullptr, ~0u); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 4, no); }
static M4 shadowMatrix(const V& ctr, const V& dir, double ext, int size) {   // orthographic light camera, snapped to texels so edges don't crawl
  V z = dir.clone().normalize(), x, y; x.crossVectors({0, 1, 0}, z); if (x.lengthSq() < 1e-8) x.set(1, 0, 0); x.normalize(); y.crossVectors(z, x);
    double tx = 2 * ext / size, cx = floor(ctr.dot(x) / tx + 0.5) * tx, cy = floor(ctr.dot(y) / tx + 0.5) * tx, cz = ctr.dot(z) + 120, nr = ext > 40 ? -200 : 1,
    fr = ext > 40 ? 480 : 260;
  M4 m; double* e = m.e; e[0] = x.x / ext; e[4] = x.y / ext; e[8] = x.z / ext; e[12] = -cx / ext; e[1] = y.x / ext; e[5] = y.y / ext; e[9] = y.z / ext; e[13] = -cy / ext;
    e[2] = -z.x / (fr - nr); e[6] = -z.y / (fr - nr); e[10] = -z.z / (fr - nr); e[14] = (cz - nr) / (fr - nr); e[3] = e[7] = e[11] = 0; e[15] = 1; return m;
}
void gfxScene(bool wantBlur) {
  gfxCount = {}; gfxTris.clear(); opaque.clear(); transp.clear(); const FrameParams& F = FP; V f = V{0, 0, -1}.applyQuaternion(F.camQ), r = V{1, 0, 0}.applyQuaternion(F.camQ),
    u = V{0, 1, 0}.applyQuaternion(F.camQ); const double nearZ = 0.035, p11 = 1 / tan(F.fov * D2R / 2), p00 = p11 * gfxH / gfxW;
  // reversed, infinite far plane
  M4 vp; double* e = vp.e; auto row = [&](int k, const V& a, double s, double o) { e[k] = a.x * s; e[4 + k] = a.y * s; e[8 + k] = a.z * s; e[12 + k] = -a.dot(F.camPos) * s + o; };
    row(0, r, p00, 0); row(1, u, p11, 0); row(2, {0, 0, 0}, 0, nearZ); row(3, f, 1, 0);
  CBFrame c{}; fm(c.viewProj, vp); bool shOn = shd[0].size > 0 && F.sunDir.y > 0.02 && std::max({F.sunCol.r, F.sunCol.g, F.sunCol.b}) > 0.002; M4 sm[2];
    const double ext[2] = {30, 130};
  for (int k = 0; k < 2; k++) if (shOn && shd[k].size) { sm[k] = shadowMatrix(F.shadowCenter, F.sunDir, ext[k], shd[k].size); M4 bias; bias.e[0] = 0.5; bias.e[5] = -0.5;
    bias.e[12] = bias.e[13] = 0.5; fm(c.shadowM[k], M4::mul(bias, sm[k])); }
  f4(c.camPos, F.camPos, F.time); f4(c.camFwd, f, F.exposure); f4(c.camRight, r, rh); f4(c.camUp, u, gfxDpr * rScale); f4(c.sunDir, F.sunDir, F.fogDensity);
    f4(c.sunCol, F.sunCol, shOn); f4(c.hemiSky, F.hemiSky, Qual == 2 ? 1 : 0); f4(c.hemiGnd, F.hemiGnd, shd[0].size ? 1.0 / shd[0].size : 0);
    f4(c.fogCol, F.fog, shOn && shd[1].size ? 1.0 / shd[1].size : 0); f4(c.proj, p00, p11, nearZ, F.under > 0); f4(c.skySun, F.skySun, F.moonVis);
    f4(c.moonDir, F.moonDir, F.skyTime); f4(c.skyParams, 1.6, F.turbidity, F.cover, 0.42); f4(c.skySunCol, F.skySunCol, 0); f4(c.skyAmb, F.skyAmb, 0);
    f4(c.wSunCol, F.wSun, F.wLight); f4(c.wSkyCol, F.wSky, 0); f4(c.wHorCol, F.wHor, 0);
  viewFr = frustumOf(vp, true); lightOn = shOn; if (shOn) lightFr = frustumOf(shd[1].size ? sm[1] : sm[0], false); gather(&scene, M4());
  f4(c.push, F.pushAt, F.pushR); f4(c.ripple, F.ripX, F.ripZ, F.ripSize, F.seaState); f4(c.sigma, F.sigma, F.waterY); f4(c.wind, F.wind, F.snow);
    f4(c.air, F.wet, F.yearCos, F.rain, Qual); f4(c.cloud, F.cloudX, F.cloudZ, F.cloudBase, F.storm); f4(c.moonUp, F.moonUp, F.moonBright);
    const int nl = std::min(8, (int)F.lamps.size()), nc = std::min(32, (int)F.hollows.size()); f4(c.counts, nl, nc, 0, 0);
  for (int k = 0; k < nl; k++) { f4(c.lampP[k], F.lamps[k].p, F.lamps[k].r); f4(c.lampC[k], F.lamps[k].c, 0); } for (int k = 0; k < nc; k++) { const auto& q = F.hollows[k];
    f4(c.caveP[k], q.p, q.depth); f4(c.caveR[k], q.r, std::max(0, q.from), 0, 0); }
  ctx->VSSetShaderResources(4, 1, flexSrv.GetAddressOf()); ctx->PSSetShaderResources(5, 1, cloudSrv.GetAddressOf()); ctx->PSSetShaderResources(6, 1, reliefSrv.GetAddressOf());
    ctx->VSSetShaderResources(6, 1, reliefSrv.GetAddressOf());
  ctx->PSSetShaderResources(9, 1, ripSrv.GetAddressOf()); ctx->VSSetShaderResources(9, 1, ripSrv.GetAddressOf());
  ID3D11Buffer* cbs[2] = {cbFrame.Get(), cbMat.Get()}; ctx->VSSetConstantBuffers(0, 2, cbs); ctx->PSSetConstantBuffers(0, 2, cbs);
    ID3D11SamplerState* ss[3] = {smpRep.Get(), smpPoint.Get(), smpLin.Get()}; ctx->PSSetSamplers(0, 3, ss); ctx->VSSetSamplers(0, 3, ss);
      ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11ShaderResourceView* no[4] = {}; ctx->PSSetShaderResources(0, 4, no); ctx->IASetInputLayout(ilMesh.Get());
  // ---- shadow maps
  if (shOn) for (int k = 0; k < 2; k++) { if (!shd[k].size) continue; CBFrame sc = c; fm(sc.viewProj, sm[k]); mapWrite(cbFrame.Get(), &sc, sizeof sc);
    ctx->OMSetRenderTargets(0, nullptr, shd[k].dsv.Get()); ctx->ClearDepthStencilView(shd[k].dsv.Get(), D3D11_CLEAR_DEPTH, 1, 0); viewport(shd[k].size, shd[k].size);
    ctx->OMSetDepthStencilState(dsShadow.Get(), 0); ctx->VSSetShader(vsDepth.Get(), nullptr, 0); Frustum fr = frustumOf(sm[k], false);
      for (auto& it : opaque) { Node* n = it.n; if (!n->cast) continue; const Mat& m = *n->mat; setMat(m, false); ctx->RSSetState(m.dbl ? rsShNone.Get() : rsShFront.Get());
        ctx->PSSetShader(nullptr, nullptr, 0); drawNode(n, fr, k); } }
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
    drawNode(n, fr); }; for (auto& it : opaque) if (!it.n->shadowOnly) drawMesh(it.n);
  // ---- sky behind everything
  ctx->IASetInputLayout(nullptr); ctx->OMSetDepthStencilState(dsR.Get(), 0); ctx->RSSetState(rsNone.Get()); ctx->VSSetShader(vsSky.Get(), nullptr, 0);
    ctx->PSSetShader(psSky.Get(), nullptr, 0); ctx->Draw(3, 0);
  // ---- a copy of what is behind the water, so that the water can bend, dim and colour it
  ctx->OMSetRenderTargets(0, nullptr, nullptr); if (samples > 1) ctx->ResolveSubresource(color.tex.Get(), 0, msColor.tex.Get(), 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    else ctx->CopySubresourceRegion(color.tex.Get(), 0, 0, 0, 0, msColor.tex.Get(), 0, nullptr);
  if (samples > 1) fullscreen(psDepthRes.Get(), depthR.rtv.Get(), rw, rh, {nullptr, nullptr, nullptr, depthSrv.Get()}); else ctx->CopyResource(depthR.tex.Get(), msDepth.Get());
  ctx->OMSetRenderTargets(1, &rt, dsv.Get()); viewport(rw, rh); ctx->PSSetShaderResources(1, 2, sh); ID3D11ShaderResourceView* behind[2] = {color.srv.Get(), depthR.srv.Get()};
    ctx->PSSetShaderResources(7, 2, behind); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->VSSetShader(vsMesh.Get(), nullptr, 0);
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
  ctx->OMSetRenderTargets(0, nullptr, nullptr);
}
ID2D1DeviceContext* gfxBeginUI() { ctx->OMSetRenderTargets(0, nullptr, nullptr); d2dCtx->SetTarget(d2dBack.Get()); d2dCtx->SetDpi((float)(96 * gfxDpr), (float)(96 * gfxDpr));
  d2dCtx->BeginDraw(); d2dCtx->SetTransform(D2D1::Matrix3x2F::Identity()); return d2dCtx.Get(); }
void gfxEndUI() { HRESULT hr = d2dCtx->EndDraw(); if (FAILED(hr)) logf("D2D EndDraw 0x%08X", (unsigned)hr); d2dCtx->SetTarget(nullptr); }
ID2D1Bitmap1* gfxBlur() { return d2dBlur.Get(); }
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
