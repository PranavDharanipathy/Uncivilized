// The photographic level: the drawing half of docs/architecture.md, "The photographic level". It is part of gfx.cpp, which includes it, and uses that file's buffers and helpers.
// What it takes from GPUI, the interface system of the Zed editor (which is written in Rust and is not used here), is its idea and not its code: everything stays on the card,
// things of one kind are drawn together in one go, and only what changed is sent again. The rest is our own.
static const double SUN_E = 3.1;        // the sun outside the air, in the shaders' unit of light (1 = a white matt surface lit by an irradiance of pi)
static const double MOON_E = SUN_E / 1500;   // the moon is really 400,000 times dimmer; the rest is the eye getting used to the dark, folded in here
static const int PH_SHADOW = 2048, CH = 64; static const double PH_EXT[3] = {22, 95, 420}, PH_BACK[3] = {150, 300, 900}, PH_AHEAD[3] = {120, 320, 1400};
  static const int PH_EVERY[3] = {1, 3, 12};
struct CBPhoto { float vpNow[16], vpWas[16], shadowFar[16], jit[4], wasCam[4], wasWind[4], wasPush[4], size[4], srcSun[4], srcMoon[4], cascade[4], cascadeZ[4], haze[4],
  dirt[4]; };
struct CBWas { float was[12], on[4]; }; struct CBCull { float planes[6][4], from[4]; };
struct Want { float rad, lo, hi, farD; UINT base, arg; float pad[2]; }; struct Chunk { UINT first, n, draw, pad; };
struct Board { ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11Texture3D> vol; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11ShaderResourceView> srv;
  ComPtr<ID3D11UnorderedAccessView> uav; int w = 0, h = 0; };
struct CardBuf { ComPtr<ID3D11Buffer> b; ComPtr<ID3D11ShaderResourceView> srv; ComPtr<ID3D11UnorderedAccessView> uav; UINT n = 0; };
struct Batch { Geo* g; const Mat* m; float lo, hi, from, to, farD; bool receive; UINT n, base, arg; double closest; int next; };
struct Lot { int first, count; UINT chunk0, chunks; };   // the batches and chunks of one view
struct PhotoRig {
  ComPtr<ID3D11VertexShader> vMesh, vMeshP, vDepthP; ComPtr<ID3D11PixelShader> pGround, pStd, pBasic, pStdClear, pBasicClear, pWater, pStars, pPoints, pFly, pLine,
    pSky, pLight, pAo, pAoSoft, pFilm, pPane;
  ComPtr<ID3D11ComputeShader> cTrans, cMulti, cSkyTab, cEnvSun, cEnvMap, cEnv, cHaze, cHazeSum, cSteady, cBins, cEye, cDown, cUp, cCull;
    ComPtr<ID3D11InputLayout> ilPool; ComPtr<ID3D11BlendState> blOne, blTwo, blClear;
  ComPtr<ID3D11Buffer> cbPhoto, cbWas, cbCull; CardBuf env, bins, pool, wants, chunks, args, chosen, flexOld; ComPtr<ID3D11Buffer> argsBack[4]; UINT argsN[4]{};
    int argsLots[4][4]{};
  Board trans, multi, skyTab, envMap, hdr, behind, alb, nrm, mov, ext, dep, depBehind, ao, aoRaw, past[2], haze[2], hazeSum, down[6], up[5];
    ComPtr<ID3D11DepthStencilView> depD; Shadow sh[3]; M4 shM[3]; V shAt[3], shDir[3]; int shWhen[3]{-999, -999, -999};
  int iw = 0, ih = 0, flip = 0, still = 0; long frame = 0; M4 vpWas; V camWas; double timeWas = -1e9; V windWas, pushWas; double pushRWas = 0;
    bool usable = false, lit = false, moonKey = false; float hazeWas = -1;
  std::vector<Batch> batches; std::vector<Chunk> list; std::vector<Want> want; std::vector<UINT> arg; std::vector<int> order; int heads[1024]; Lot lots[4];
};
static std::unique_ptr<PhotoRig> P;
static std::mutex poolLock; static std::map<int, int> poolFree; static int poolUsed = 0;   // free runs of the pool, by where they start
PoolSlot::~PoolSlot() { if (first < 0) return; std::lock_guard<std::mutex> l(poolLock); poolUsed -= n; auto it = poolFree.emplace(first, n).first; auto nx = std::next(it);
  if (nx != poolFree.end() && it->first + it->second == nx->first) { it->second += nx->second; poolFree.erase(nx); }
  if (it != poolFree.begin()) { auto pv = std::prev(it); if (pv->first + pv->second == it->first) { pv->second += it->second; poolFree.erase(it); } } }

static void holdsBytes(ID3D11DeviceChild* x, int kind, long long bytes) { HeldTag* t = new HeldTag(kind, bytes); x->SetPrivateDataInterface(HELD_ID, t); t->Release(); }
static int texel(DXGI_FORMAT f) { return f == DXGI_FORMAT_R16G16B16A16_FLOAT ? 8 : 4; }
static Board makeBoard(int w, int h, DXGI_FORMAT f, bool target, bool write, bool mips = false) { Board b; b.w = std::max(1, w); b.h = std::max(1, h); D3D11_TEXTURE2D_DESC d{};
  d.Width = b.w; d.Height = b.h; d.MipLevels = mips ? 0 : 1; d.ArraySize = 1; d.Format = f; d.MiscFlags = mips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;
  d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | (target ? D3D11_BIND_RENDER_TARGET : 0) | (write ? D3D11_BIND_UNORDERED_ACCESS : 0);
    chk(dev->CreateTexture2D(&d, nullptr, &b.tex), "photo texture");
  holdsBytes(b.tex.Get(), HTarget, (long long)texel(f) * b.w * b.h * (mips ? 4 : 3) / 3); chk(dev->CreateShaderResourceView(b.tex.Get(), nullptr, &b.srv), "photo view");
    if (target) chk(dev->CreateRenderTargetView(b.tex.Get(), nullptr, &b.rtv), "photo target");
  if (write) chk(dev->CreateUnorderedAccessView(b.tex.Get(), nullptr, &b.uav), "photo writable"); return b; }
static Board makeVolume(int w, int h, int z) { Board b; b.w = w; b.h = h; D3D11_TEXTURE3D_DESC d{}; d.Width = w; d.Height = h; d.Depth = z; d.MipLevels = 1;
  d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
  d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS; chk(dev->CreateTexture3D(&d, nullptr, &b.vol), "photo volume");
    holdsBytes(b.vol.Get(), HTarget, 8LL * w * h * z);
  chk(dev->CreateShaderResourceView(b.vol.Get(), nullptr, &b.srv), "photo view"); chk(dev->CreateUnorderedAccessView(b.vol.Get(), nullptr, &b.uav), "photo writable");
    return b; }
enum BufKind { Structured, StructuredWrite, Raw, RawVertex, RawArgs };
static CardBuf makeCard(UINT n, UINT stride, BufKind k) {   // n entries of stride bytes
  CardBuf c; c.n = n; D3D11_BUFFER_DESC d{}; d.ByteWidth = n * stride; const bool raw = k >= Raw, wr = k == StructuredWrite || k >= RawVertex;
    d.StructureByteStride = raw ? 0 : stride;
  d.Usage = k == Structured ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT; d.CPUAccessFlags = k == Structured ? D3D11_CPU_ACCESS_WRITE : 0;
    d.MiscFlags = raw ? D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS : D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
  if (k == RawArgs) d.MiscFlags |= D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;
    d.BindFlags = (k <= Raw ? D3D11_BIND_SHADER_RESOURCE : 0) | (wr ? D3D11_BIND_UNORDERED_ACCESS : 0) | (k == RawVertex ? D3D11_BIND_VERTEX_BUFFER : 0);
  chk(dev->CreateBuffer(&d, nullptr, &c.b), "photo buffer"); holds(c.b.Get(), k == Raw ? HInst : HOther);
  if (k <= Raw) { D3D11_SHADER_RESOURCE_VIEW_DESC v{}; if (raw) { v.Format = DXGI_FORMAT_R32_TYPELESS; v.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
    v.BufferEx.NumElements = d.ByteWidth / 4; v.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW; }
    else { v.ViewDimension = D3D11_SRV_DIMENSION_BUFFER; v.Buffer.NumElements = n; } chk(dev->CreateShaderResourceView(c.b.Get(), &v, &c.srv), "photo view"); }
  if (wr) { D3D11_UNORDERED_ACCESS_VIEW_DESC v{}; v.ViewDimension = D3D11_UAV_DIMENSION_BUFFER; if (raw) { v.Format = DXGI_FORMAT_R32_TYPELESS;
    v.Buffer.NumElements = d.ByteWidth / 4; v.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_RAW; }
    else v.Buffer.NumElements = n; chk(dev->CreateUnorderedAccessView(c.b.Get(), &v, &c.uav), "photo writable"); }
  return c; }

static void photoTargets() {
  PhotoRig& p = *P; const auto H = DXGI_FORMAT_R11G11B10_FLOAT, W = DXGI_FORMAT_R16G16B16A16_FLOAT; const double in = 2.0 / 3 * rScale; p.usable = false; p.still = 0;
  rw = p.iw = std::max(32, (int)(gfxW * in + 0.5)) & ~1; rh = p.ih = std::max(32, (int)(gfxH * in + 0.5)) & ~1;
    for (Board* b : {&p.hdr, &p.behind, &p.alb, &p.nrm, &p.mov, &p.ext, &p.dep, &p.depBehind, &p.ao, &p.aoRaw}) *b = {}; p.depD.Reset();
  p.hdr = makeBoard(rw, rh, H, true, false); p.behind = makeBoard(rw, rh, H, true, false, true); p.alb = makeBoard(rw, rh, DXGI_FORMAT_R8G8B8A8_UNORM, true, false);
    p.nrm = makeBoard(rw, rh, DXGI_FORMAT_R10G10B10A2_UNORM, true, false);
  p.mov = makeBoard(rw, rh, DXGI_FORMAT_R16G16_FLOAT, true, false); p.ext = makeBoard(rw, rh, DXGI_FORMAT_R8G8B8A8_UNORM, true, false);
    p.ao = makeBoard(rw / 2, rh / 2, W, true, false); p.aoRaw = makeBoard(rw / 2, rh / 2, W, true, false);
  for (Board* b : {&p.dep, &p.depBehind}) { D3D11_TEXTURE2D_DESC d{}; d.Width = b->w = rw; d.Height = b->h = rh; d.MipLevels = d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R32_TYPELESS; d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE; chk(dev->CreateTexture2D(&d, nullptr, &b->tex), "photo depth"); holds(b->tex.Get(), HTarget);
      D3D11_SHADER_RESOURCE_VIEW_DESC v{};
    v.Format = DXGI_FORMAT_R32_FLOAT; v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; v.Texture2D.MipLevels = 1;
      chk(dev->CreateShaderResourceView(b->tex.Get(), &v, &b->srv), "photo depth view"); }
  D3D11_DEPTH_STENCIL_VIEW_DESC dd{}; dd.Format = DXGI_FORMAT_D32_FLOAT; dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    chk(dev->CreateDepthStencilView(p.dep.tex.Get(), &dd, &p.depD), "photo depth target");
  if (p.past[0].w != gfxW || p.past[0].h != gfxH) { for (auto& b : p.past) { b = {}; b = makeBoard(gfxW, gfxH, W, false, true); } int w = gfxW, h = gfxH;
    for (int k = 0; k < 6; k++) { w = std::max(4, w / 2); h = std::max(4, h / 2);
      p.down[k] = {}; p.down[k] = makeBoard(w, h, H, false, true); if (k < 5) { p.up[k] = {}; p.up[k] = makeBoard(w, h, H, false, true); } } }
  if (!p.sh[0].size) for (auto& s : p.sh) { s.size = PH_SHADOW; D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = PH_SHADOW; d.MipLevels = d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R32_TYPELESS; d.SampleDesc.Count = 1;
      d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE; chk(dev->CreateTexture2D(&d, nullptr, &s.tex), "photo shadow"); holds(s.tex.Get(), HShadow);
        chk(dev->CreateDepthStencilView(s.tex.Get(), &dd, &s.dsv), "photo shadow target");
      D3D11_SHADER_RESOURCE_VIEW_DESC v{}; v.Format = DXGI_FORMAT_R32_FLOAT; v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; v.Texture2D.MipLevels = 1;
        chk(dev->CreateShaderResourceView(s.tex.Get(), &v, &s.srv), "photo shadow view"); }
}
static bool photoReady() {   // everything the level needs, or false: then the game goes on with Ultra
  try { if (FAULT == Fault::NoPhoto) throw std::runtime_error("refused by the test"); P = std::make_unique<PhotoRig>(); PhotoRig& p = *P;
    const auto W = DXGI_FORMAT_R16G16B16A16_FLOAT;
#define PV(o, n) chk(dev->CreateVertexShader(g_##n, sizeof g_##n, nullptr, &p.o), "shader " #n)
#define PP(o, n) chk(dev->CreatePixelShader(g_##n, sizeof g_##n, nullptr, &p.o), "shader " #n)
#define PC(o, n) chk(dev->CreateComputeShader(g_##n, sizeof g_##n, nullptr, &p.o), "shader " #n)
    PV(vMesh, PV_Mesh); PV(vMeshP, PV_MeshP); PV(vDepthP, PV_DepthP); PP(pGround, PP_Ground); PP(pStd, PP_Std); PP(pBasic, PP_Basic); PP(pStdClear, PP_StdClear);
      PP(pBasicClear, PP_BasicClear); PP(pWater, PP_Water); PP(pStars, PP_Stars);
    PP(pPoints, PP_Points); PP(pFly, PP_Fly); PP(pLine, PP_Line); PP(pSky, PP_Sky); PP(pLight, PP_Light); PP(pAo, PP_Ao); PP(pAoSoft, PP_AoSoft); PP(pFilm, PP_Film);
      PP(pPane, PP_Pane);
    PC(cTrans, CS_Trans); PC(cMulti, CS_Multi); PC(cSkyTab, CS_SkyTab); PC(cEnvSun, CS_EnvSun); PC(cEnvMap, CS_EnvMap); PC(cEnv, CS_Env); PC(cHaze, CS_Haze);
      PC(cHazeSum, CS_HazeSum); PC(cSteady, CS_Steady); PC(cBins, CS_Bins); PC(cEye, CS_Eye);
    PC(cDown, CS_Down); PC(cUp, CS_Up); PC(cCull, CS_Cull); const auto VD = D3D11_INPUT_PER_VERTEX_DATA;
    const D3D11_INPUT_ELEMENT_DESC il[] = {{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, VD, 0}, {"NORMAL", 0, DXGI_FORMAT_R8G8B8A8_SNORM, 0, 12, VD, 0},
      {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, VD, 0},
      {"COLOR", 0, DXGI_FORMAT_R16G16B16A16_FLOAT, 0, 24, VD, 0}, {"TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32, VD, 0}, {"J", 0, DXGI_FORMAT_R32_UINT, 1, 0,
        D3D11_INPUT_PER_INSTANCE_DATA, 1}};
    chk(dev->CreateInputLayout(il, 6, g_PV_MeshP, sizeof g_PV_MeshP, &p.ilPool), "photo layout");
    auto bl = [&](bool two, bool on, ComPtr<ID3D11BlendState>& o) { D3D11_BLEND_DESC d{}; d.IndependentBlendEnable = TRUE; auto& r = d.RenderTarget[0];
      r.BlendEnable = TRUE; r.SrcBlend = D3D11_BLEND_SRC_ALPHA;
      r.DestBlend = on ? D3D11_BLEND_ONE : D3D11_BLEND_INV_SRC_ALPHA; r.BlendOp = r.BlendOpAlpha = D3D11_BLEND_OP_ADD; r.SrcBlendAlpha = D3D11_BLEND_ZERO;
        r.DestBlendAlpha = D3D11_BLEND_ONE; r.RenderTargetWriteMask = 15; d.RenderTarget[1] = r;
      d.RenderTarget[1].BlendEnable = FALSE; d.RenderTarget[1].RenderTargetWriteMask = two ? 15 : 0; chk(dev->CreateBlendState(&d, &o), "photo blend"); };
        bl(false, true, p.blOne); bl(true, false, p.blTwo); bl(false, false, p.blClear);
    p.cbPhoto = makeBuf(nullptr, sizeof(CBPhoto), D3D11_BIND_CONSTANT_BUFFER, true); p.cbWas = makeBuf(nullptr, sizeof(CBWas), D3D11_BIND_CONSTANT_BUFFER, true);
      p.cbCull = makeBuf(nullptr, sizeof(CBCull), D3D11_BIND_CONSTANT_BUFFER, true);
    const CBWas zero{}; mapWrite(p.cbWas.Get(), &zero, sizeof zero); p.env = makeCard(17, 16, StructuredWrite); p.bins = makeCard(256, 4, StructuredWrite);
      const UINT nil[4] = {}; ctx->ClearUnorderedAccessViewUint(p.env.uav.Get(), nil);
    ctx->ClearUnorderedAccessViewUint(p.bins.uav.Get(), nil); D3D11_SHADER_RESOURCE_VIEW_DESC v{}; v.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
      v.Buffer.NumElements = 17; chk(dev->CreateShaderResourceView(p.env.b.Get(), &v, &p.env.srv), "photo view");
    p.trans = makeBoard(256, 64, W, false, true); p.multi = makeBoard(32, 32, W, false, true); p.skyTab = makeBoard(192, 108, W, false, true);
      p.envMap = makeBoard(128, 128, W, false, true);
    for (auto& b : p.haze) b = makeVolume(128, 72, 64); p.hazeSum = makeVolume(128, 72, 64); return true;
  } catch (const std::exception& e) { logf("The photographic level cannot run here (%s); using Ultra", e.what()); P.reset(); return false; } }

// ---- the pool: every standing plant, stone and limb in one buffer, so that one draw call can take them from anywhere
static void poolGrow(int need) { PhotoRig& p = *P; const int was = (int)p.pool.n, now = std::max({was + need, was * 3 / 2, 200000});
  CardBuf b = makeCard(now, sizeof(Inst), Raw);
  if (was) { const D3D11_BOX x{0, 0, 0, (UINT)was * (UINT)sizeof(Inst), 1, 1}; ctx->CopySubresourceRegion(b.b.Get(), 0, 0, 0, 0, p.pool.b.Get(), 0, &x); }
    p.pool = std::move(b); PoolSlot s; s.first = was; s.n = now - was; poolUsed += s.n; }
static void poolTake(InstSet* s, int cnt) {
  int at = -1; for (int go = 0; at < 0; go++) { { std::lock_guard<std::mutex> l(poolLock);
    for (auto it = poolFree.begin(); it != poolFree.end(); ++it) if (it->second >= cnt) { at = it->first; const int left = it->second - cnt; poolFree.erase(it);
        if (left) poolFree.emplace(at + cnt, left); poolUsed += cnt; break; } } if (at < 0) poolGrow(cnt); }
  s->slot.first = at; s->slot.n = cnt; s->count = cnt; const UINT z = sizeof(Inst); if (!s->d.empty()) { const D3D11_BOX x{at * z, 0, 0, (at + cnt) * z, 1, 1};
    ctx->UpdateSubresource(P->pool.b.Get(), 0, &x, s->d.data(), 0, 0); if (s->lean) std::vector<Inst>().swap(s->d); }
  else if (s->buf) { const D3D11_BOX x{0, 0, 0, cnt * z, 1, 1}; ctx->CopySubresourceRegion(P->pool.b.Get(), 0, at * z, 0, 0, s->buf.Get(), 0, &x); } s->buf.Reset(); }
static void poolGive(InstSet* s) {   // the player went back to another level: this set needs a buffer of its own again
  D3D11_BUFFER_DESC d{}; d.ByteWidth = s->slot.n * (UINT)sizeof(Inst); d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    chk(dev->CreateBuffer(&d, nullptr, &s->buf), "CreateBuffer"); holds(s->buf.Get(), HInst); s->cap = s->slot.n; const UINT z = sizeof(Inst);
  const D3D11_BOX x{s->slot.first * z, 0, 0, (s->slot.first + s->slot.n) * z, 1, 1}; ctx->CopySubresourceRegion(s->buf.Get(), 0, 0, 0, 0, poolKeep.Get(), 0, &x);
    s->slot = {}; std::lock_guard<std::mutex> l(poolLock); if (poolUsed <= 0) { poolKeep.Reset(); poolFree.clear(); } }
static void photoDrop() { if (P) { poolKeep = P->pool.b; if (poolUsed <= 0) { poolKeep.Reset(); poolFree.clear(); } } P.reset(); }

// ---- the plan: which cells might be seen, in which shape. The card then looks at each plant in them (CS_Cull).
static int batchOf(int first, Geo* g, const Node* n, double lo, double hi, double from, double to, double farD) { PhotoRig& p = *P;
  const size_t h = ((size_t)g / 64 * 31 + (size_t)n->mat / 16 + (size_t)lo * 7 + (size_t)hi) & 1023;
  for (int k = p.heads[h]; k >= 0; k = p.batches[k].next) { const Batch& b = p.batches[k];
    if (b.g == g && b.m == n->mat && b.lo == (float)lo && b.hi == (float)hi && b.farD == (float)farD && b.from == (float)from && b.to == (float)to &&
    b.receive == n->receive) return k; }
  p.batches.push_back({g, n->mat, (float)lo, (float)hi, (float)from, (float)to, (float)farD, n->receive, 0, 0, 0, 1e9, p.heads[h]}); (void)first;
    return p.heads[h] = (int)p.batches.size() - 1; }
static bool pooled(const Node* n) { return n->inst && !n->inst->dynamic; }
static void planView(int slot, const Frustum& fr, int shadow) {   // shadow: which shadow map, or -1
  PhotoRig& p = *P; Lot& L = p.lots[slot]; L.first = (int)p.batches.size(); L.chunk0 = (UINT)p.list.size(); std::fill(p.heads, p.heads + 1024, -1);
  for (auto& it : opaque) { Node* n = it.n; if (!pooled(n) || (shadow >= 0 ? !n->cast : n->shadowOnly)) continue; InstSet* s = n->inst;
    const int cnt = s->count < 0 ? (int)s->d.size() : s->count; if (!cnt) continue; if (s->slot.first < 0) poolTake(s, cnt);
    struct Lv { Geo* g; double lo, hi, from, to; bool slide; } lv[3]; int nl = 0; const bool mo = n->morph && gfxMorph && !(gfxFinest && shadow < 0);
      const double farD = n->farDist, nearD = n->lodDist, vastD = n->vastGeo ? n->vastDist : 1e9;
    if (!n->farGeo || (gfxFinest && shadow < 0)) lv[nl++] = mo ? Lv{n->geo, n->win[0], n->win[1], n->win[2], n->win[3], true} : Lv{n->geo, 0, 0, 0, 0, false};
    else if (mo) { const double E = n->morphEnd, e1 = std::max(E, nearD + 1), e2 = std::max(E, vastD + 1);
      if (shadow < 1) lv[nl++] = {n->geo, 0, nearD, nearD * 0.65, nearD, true}; const double lo = shadow < 1 ? nearD : 0;
      if (!n->vastGeo) lv[nl++] = {n->farGeo, lo, 1e9, nearD + (e1 - nearD) * 0.3, e1, true}; else {
        if (shadow < 2) lv[nl++] = {n->farGeo, lo, vastD, std::max(nearD, vastD * 0.65), vastD, true};
        lv[nl++] = {n->vastGeo, shadow < 2 ? vastD : 0, 1e9, vastD + (e2 - vastD) * 0.3, e2, true}; } }
    else { const double fine = shadow < 0 ? nearD : shadow == 0 ? 5.0 : 0, vast = !n->vastGeo ? 1e9 : shadow == 1 ? 30.0 : shadow == 2 ? 0 : vastD;
      if (fine > 0) lv[nl++] = {n->geo, 0, fine, 0, 0, false}; if (vast > fine) lv[nl++] = {n->farGeo, fine, vast, 0, 0, false};
      if (n->vastGeo) lv[nl++] = {n->vastGeo, std::max(vast, fine), 1e9, 0, 0, false}; }
    int at[3]; for (int j = 0; j < nl; j++) at[j] = -1; const InstSet::Cell whole{0, cnt, {}, 1e9}; const bool cells = !s->cells.empty();
      const size_t nc = cells ? s->cells.size() : 1;
    for (size_t k = 0; k < nc; k++) { const auto& c = cells ? s->cells[k] : whole; if (cells && !visible(fr, c.c, c.r)) continue;
      const double d = cells ? c.c.distanceTo(FP.camPos) : 0; if (d - c.r > farD) continue;
      for (int j = 0; j < nl; j++) { const Lv& q = lv[j]; if (cells && q.hi > 0 && (d - c.r >= q.hi || d + c.r < q.lo)) continue;
        if (at[j] < 0) at[j] = batchOf(L.first, q.g, n, q.lo, q.hi, q.slide ? q.from : -1, q.to, farD);
        Batch& b = p.batches[at[j]]; b.closest = std::min(b.closest, d - c.r); b.n += c.n;
          for (int i = 0; i < c.n; i += CH) p.list.push_back({(UINT)(s->slot.first + c.first + i), (UINT)std::min(CH, c.n - i), (UINT)at[j], 0}); } } }
  L.count = (int)p.batches.size() - L.first; L.chunks = (UINT)p.list.size() - L.chunk0; }
static void photoCull(const Frustum* fr) {   // hand the plan to the card and let it choose
  PhotoRig& p = *P; UINT base = 0; p.want.clear(); p.arg.clear(); const int nb = (int)p.batches.size(); if (!nb) return;
  for (int k = 0; k < nb; k++) { Batch& b = p.batches[k]; b.g->upload(); b.base = base; b.arg = k; base += b.n;
    p.want.push_back({(float)b.g->rad, b.lo, b.hi, b.farD, b.base, b.arg, {}}); for (UINT v : {(UINT)b.g->count, 0u, 0u, 0u, b.base}) p.arg.push_back(v); }
  auto room = [&](CardBuf& c, UINT n, UINT stride, BufKind kind) { if (c.n < n) { c = {}; c = makeCard(n + n / 2 + 256, stride, kind); } };
    room(p.wants, nb, sizeof(Want), Structured); room(p.chunks, (UINT)p.list.size(), sizeof(Chunk), Structured);
  room(p.args, nb, 20, RawArgs); room(p.chosen, base, 4, RawVertex); mapWrite(p.wants.b.Get(), p.want.data(), p.want.size() * sizeof(Want));
    mapWrite(p.chunks.b.Get(), p.list.data(), p.list.size() * sizeof(Chunk));
  const D3D11_BOX x{0, 0, 0, (UINT)nb * 20, 1, 1}; ctx->UpdateSubresource(p.args.b.Get(), 0, &x, p.arg.data(), 0, 0);
    ID3D11ShaderResourceView* s[2] = {p.wants.srv.Get(), p.chunks.srv.Get()}; ctx->CSSetShaderResources(0, 2, s);
  ctx->CSSetShaderResources(12, 1, p.pool.srv.GetAddressOf()); ID3D11UnorderedAccessView* u[2] = {p.args.uav.Get(), p.chosen.uav.Get()};
    ctx->CSSetUnorderedAccessViews(0, 2, u, nullptr); ctx->CSSetShader(p.cCull.Get(), nullptr, 0);
  ctx->CSSetConstantBuffers(1, 1, p.cbCull.GetAddressOf());
  for (int v = 0; v < 4; v++) { const Lot& L = p.lots[v]; for (UINT done = 0; done < L.chunks; done += 65535) { CBCull c{};
    for (int k = 0; k < 6; k++) if (k < (int)fr[v].size()) f4(c.planes[k], fr[v][k].n, fr[v][k].d); else f4(c.planes[k], 0, 0, 0, 1e9);
      f4(c.from, FP.camPos, L.chunk0 + done); mapWrite(p.cbCull.Get(), &c, sizeof c); ctx->Dispatch(std::min(65535u, L.chunks - done), 1, 1); } }
  ID3D11UnorderedAccessView* nu[2] = {}; ctx->CSSetUnorderedAccessViews(0, 2, nu, nullptr); }
static void drawLot(int slot, const std::function<void(const Mat&)>& state) { PhotoRig& p = *P; const Lot& L = p.lots[slot]; if (!L.count) return;
  ctx->IASetInputLayout(p.ilPool.Get()); p.order.clear();
  for (int k = 0; k < L.count; k++) p.order.push_back(L.first + k);
    std::sort(p.order.begin(), p.order.end(), [&](int a, int b) { return p.batches[a].closest != p.batches[b].closest ? p.batches[a].closest < p.batches[b].closest : a < b; });
  const UINT st[2] = {sizeof(CardV), 4}, of[2] = {0, 0}; for (int k : p.order) { const Batch& b = p.batches[k]; fadeAt = b.farD; setMat(*b.m, b.receive);
    if (b.from >= 0 && b.hi > 0) lodWindow(b.lo, b.hi, b.from, b.to); state(*b.m);
    ID3D11Buffer* vb[2] = {b.g->vb.Get(), p.chosen.b.Get()}; ctx->IASetVertexBuffers(0, 2, vb, st, of);
      ctx->IASetIndexBuffer(b.g->ib.Get(), b.g->wide ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0); gfxCount.draws++;
    ctx->DrawIndexedInstancedIndirect(p.args.b.Get(), b.arg * 20); } }
static void countBack() {   // how many triangles the card chose to draw: read back only while somebody is timing the passes, two frames late
  PhotoRig& p = *P; if (!clockOpen || p.batches.empty()) return; const int k = p.frame & 3; const UINT nb = (UINT)p.batches.size(); if (p.argsBack[k]) {
    D3D11_MAPPED_SUBRESOURCE m; if (p.argsN[k] && SUCCEEDED(ctx->Map(p.argsBack[k].Get(), 0, D3D11_MAP_READ, 0, &m))) {
      const UINT* a = (const UINT*)m.pData; double sum[4] = {}; for (UINT i = 0; i < p.argsN[k]; i++) { int v = 3; while (v > 0 && (int)i < p.argsLots[k][v]) v--;
        sum[v] += a[i * 5] / 3.0 * a[i * 5 + 1]; } ctx->Unmap(p.argsBack[k].Get(), 0);
      for (auto& q : passes) { if (!strcmp(q.name, "shadows")) q.tris += sum[0] + sum[1] + sum[2]; if (!strcmp(q.name, "solid")) q.tris += sum[3]; }
        for (double v : sum) gfxCount.tris += v; } }
  D3D11_BUFFER_DESC d{}; if (p.argsBack[k]) p.argsBack[k]->GetDesc(&d); if (d.ByteWidth < nb * 20) { p.argsBack[k].Reset(); d = {}; d.ByteWidth = p.args.n * 20;
    d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    chk(dev->CreateBuffer(&d, nullptr, &p.argsBack[k]), "photo readback"); holds(p.argsBack[k].Get(), HOther); } const D3D11_BOX x{0, 0, 0, nb * 20, 1, 1};
      ctx->CopySubresourceRegion(p.argsBack[k].Get(), 0, 0, 0, 0, p.args.b.Get(), 0, &x);
  p.argsN[k] = nb; for (int v = 0; v < 4; v++) p.argsLots[k][v] = p.lots[v].first; }

// ---- the frame
static M4 photoShadow(int k) {   // as shadowMatrix, with room for hills at the widest
  const double ext = PH_EXT[k]; V z = FP.sunDir.clone().normalize(), x, y; x.crossVectors({0, 1, 0}, z); if (x.lengthSq() < 1e-8) x.set(1, 0, 0); x.normalize();
    y.crossVectors(z, x); const V& c = FP.shadowCenter; const double t = 2 * ext / PH_SHADOW,
    cx = floor(c.dot(x) / t + 0.5) * t, cy = floor(c.dot(y) / t + 0.5) * t, cz = c.dot(z) + PH_BACK[k], len = PH_BACK[k] + PH_AHEAD[k]; M4 m; double* e = m.e;
      e[0] = x.x / ext; e[4] = x.y / ext; e[8] = x.z / ext; e[12] = -cx / ext; e[1] = y.x / ext; e[5] = y.y / ext;
  e[9] = y.z / ext; e[13] = -cy / ext; e[2] = -z.x / len; e[6] = -z.y / len; e[10] = -z.z / len; e[14] = cz / len; e[3] = e[7] = e[11] = 0; e[15] = 1; return m; }
static bool shNow[3];
static void photoAim() {   // which shadow maps are drawn this frame: the closest always, the wider ones now and then, each keeping the place it was drawn for
  PhotoRig& p = *P; const FrameParams& F = FP; p.frame++; p.usable = p.usable && fabs(F.time - p.timeWas) < 0.3 && F.camPos.distanceTo(p.camWas) < 4;
    if (FAULT == Fault::NoHistory) p.usable = false; p.still = p.usable ? p.still + 1 : 0;
  p.lit = F.sunDir.y > 0.02 && std::max({F.sunCol.r, F.sunCol.g, F.sunCol.b}) > 0.002; p.moonKey = F.sunDir.dot(F.skySun) < 0.9999; lightOn = p.lit; double widest = -1;
    M4 wide;
  for (int k = 0; k < 3; k++) { shNow[k] = false; if (!p.lit) continue;
    const bool old = !p.usable || p.frame - p.shWhen[k] >= PH_EVERY[k] || p.shAt[k].distanceTo(F.shadowCenter) > PH_EXT[k] * 0.12 || p.shDir[k].dot(F.sunDir) < 0.99999;
    if (!old) continue;
    shNow[k] = true; p.shWhen[k] = p.frame; p.shAt[k] = F.shadowCenter; p.shDir[k] = F.sunDir; p.shM[k] = photoShadow(k); if (PH_EXT[k] > widest) { widest = PH_EXT[k];
      wide = p.shM[k]; } }
  if (!p.lit) for (int& w : p.shWhen) w = -999; else if (widest > 0) lightFr = frustumOf(wide, false); }
int gfxSettle() { return Photo ? 32 : 1; }   // how many frames a still picture needs before it is finished
int gfxLevel() { return Photo ? 3 : Qual; }
std::string gfxLight() {   // read back from the card, which makes it wait: for the tests only
  std::string s = "{\"level\":" + std::to_string(gfxLevel()); char t[90];
  snprintf(t, sizeof t, ",\"dir\":[%.5f,%.5f,%.5f]", FP.sunDir.x, FP.sunDir.y, FP.sunDir.z); s += t; if (!Photo || !P || !P->env.b) return s + "}";
  D3D11_BUFFER_DESC d; P->env.b->GetDesc(&d); d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0;
  ComPtr<ID3D11Buffer> b; if (FAILED(dev->CreateBuffer(&d, nullptr, &b))) return s + "}"; ctx->CopyResource(b.Get(), P->env.b.Get());
  D3D11_MAPPED_SUBRESOURCE m; if (FAILED(ctx->Map(b.Get(), 0, D3D11_MAP_READ, 0, &m))) return s + "}"; const float* f = (const float*)m.pData;
  const char* name[] = {"sun", "cloudSun", "sky", "waterSun", "waterSky", "waterRim", "fog", "eye"};
  for (int k = 0; k < 8; k++) { snprintf(t, sizeof t, ",\"%s\":[%.5g,%.5g,%.5g,%.5g]", name[k], f[k * 4], f[k * 4 + 1], f[k * 4 + 2], f[k * 4 + 3]); s += t; }
  ctx->Unmap(b.Get(), 0); return s + "}"; }
static void onAll(UINT slot, ID3D11ShaderResourceView* s) { ctx->PSSetShaderResources(slot, 1, &s); ctx->CSSetShaderResources(slot, 1, &s); }
static void run(ID3D11ComputeShader* cs, UINT slot, std::initializer_list<ID3D11UnorderedAccessView*> u, UINT x, UINT y, UINT z = 1) { ctx->CSSetShader(cs, nullptr, 0);
  ctx->CSSetUnorderedAccessViews(slot, (UINT)u.size(), u.begin(), nullptr); ctx->Dispatch(x, y, z);
  ID3D11UnorderedAccessView* no[4] = {}; ctx->CSSetUnorderedAccessViews(slot, (UINT)u.size(), no, nullptr); }
static void photoScene(CBFrame& c, const M4& vp, bool wantBlur) {
  PhotoRig& p = *P; const FrameParams& F = FP; const double nearZ = 0.035; auto halton = [](int i, int b) { double f = 1, r = 0; for (; i > 0; i /= b) { f /= b;
    r += f * (i % b); } return r; }; const int hk = (int)(p.frame % 16) + 1;
  const double jx = (halton(hk, 2) - 0.5) * 2 / rw, jy = (halton(hk, 3) - 0.5) * 2 / rh, dt = p.timeWas < -1e8 ? 10 : std::max(0.0, F.time - p.timeWas); M4 jv = vp;
    for (int k = 0; k < 4; k++) { jv.e[k * 4] += jx * vp.e[k * 4 + 3]; jv.e[k * 4 + 1] += jy * vp.e[k * 4 + 3]; }
  M4 bias; bias.e[0] = 0.5; bias.e[5] = -0.5; bias.e[12] = bias.e[13] = 0.5; CBPhoto q{}; fm(q.vpNow, vp); fm(q.vpWas, p.usable ? p.vpWas : vp);
    for (int k = 0; k < 2; k++) fm(c.shadowM[k], M4::mul(bias, p.shM[k])); fm(q.shadowFar, M4::mul(bias, p.shM[2]));
  const double thick = 1 - 0.65 * smooth(0.62, 0.97, F.cover); f4(q.jit, jx, jy, (double)(p.frame % 4096), p.usable);
    f4(q.wasCam, p.camWas, p.usable ? p.timeWas : F.time); f4(q.wasWind, p.usable ? p.windWas : F.wind, F.snow); f4(q.wasPush, p.usable ? p.pushWas : F.pushAt, p.pushRWas);
  f4(q.size, rw, rh, gfxW, gfxH); f4(q.srcSun, SUN_E * thick, SUN_E * thick, SUN_E * thick, !p.moonKey); const double mb = MOON_E * F.moonBright * thick;
    f4(q.srcMoon, mb * 0.95, mb, mb * 1.05, MOON_E * 0.004); f4(q.cascade, PH_EXT[0], PH_EXT[1], PH_EXT[2], 1.0 / PH_SHADOW);
  f4(q.cascadeZ, PH_BACK[0] + PH_AHEAD[0], PH_BACK[1] + PH_AHEAD[1], PH_BACK[2] + PH_AHEAD[2], 0);
    f4(q.haze, 1.45e-4 * (F.turbidity / 3.2), 1200, 0.83 * std::max(0.0, F.fogDensity - 0.00055), 90);
  f4(q.dirt, dt, F.exposure, (FAULT == Fault::HardShadows ? 1 : 0) + (FAULT == Fault::NoMotion ? 2 : 0) + (FAULT == Fault::NoHistory ? 4 : 0) +
    (FAULT == Fault::BlackSea ? 8 : 0), 0);
    mapWrite(p.cbPhoto.Get(), &q, sizeof q); c.sunCol[3] = p.lit; c.hemiSky[3] = 0; fm(c.viewProj, jv); c.camRight[3] = (float)rh;
  c.camUp[3] = (float)(gfxDpr * rw / gfxW);
  // ---- bind what every pass shares
  ctx->CSSetShaderResources(5, 1, cloudSrv.GetAddressOf()); ID3D11Buffer* cb0[1] = {cbFrame.Get()}; ID3D11Buffer* cb2[2] = {p.cbPhoto.Get(), p.cbWas.Get()};
    ctx->CSSetConstantBuffers(0, 1, cb0); ctx->CSSetConstantBuffers(4, 1, cbSea.GetAddressOf()); ctx->CSSetConstantBuffers(2, 1, cb2); ctx->VSSetConstantBuffers(2, 2, cb2);
  ctx->PSSetConstantBuffers(2, 1, cb2); ID3D11SamplerState* ss[3] = {smpRep.Get(), smpPoint.Get(), smpLin.Get()}; ctx->CSSetSamplers(0, 3, ss); clockBegin();
  // ---- the air and the sky
  mapWrite(cbFrame.Get(), &c, sizeof c); if (p.hazeWas != q.haze[0]) { run(p.cTrans.Get(), 0, {p.trans.uav.Get()}, 32, 8); onAll(24, p.trans.srv.Get());
    run(p.cMulti.Get(), 0, {p.multi.uav.Get()}, 4, 4); p.hazeWas = q.haze[0]; }
  onAll(24, p.trans.srv.Get()); onAll(25, p.multi.srv.Get()); run(p.cSkyTab.Get(), 0, {p.skyTab.uav.Get()}, 24, 14); onAll(14, p.skyTab.srv.Get());
    ctx->VSSetShaderResources(11, 1, whiteSrv.GetAddressOf()); onAll(11, nullptr);
  run(p.cEnvSun.Get(), 1, {p.env.uav.Get()}, 1, 1); onAll(11, p.env.srv.Get()); run(p.cEnvMap.Get(), 0, {p.envMap.uav.Get()}, 16, 16); onAll(15, p.envMap.srv.Get());
    onAll(11, nullptr); run(p.cEnv.Get(), 1, {p.env.uav.Get()}, 1, 1);
  onAll(11, p.env.srv.Get()); ctx->VSSetShaderResources(11, 1, p.env.srv.GetAddressOf()); mark("sky tables");
  // ---- choose what to draw
  Frustum fr[4]; p.batches.clear(); p.list.clear(); for (int k = 0; k < 3; k++) { p.lots[k] = {(int)p.batches.size(), 0, (UINT)p.list.size(), 0}; if (shNow[k]) {
    fr[k] = frustumOf(p.shM[k], false); planView(k, fr[k], k); } } fr[3] = frustumOf(vp, true); planView(3, fr[3], -1); photoCull(fr); mark("choose");
  ctx->VSSetShaderResources(12, 1, p.pool.srv.GetAddressOf()); ctx->VSSetShaderResources(13, 1, p.flexOld.srv ? p.flexOld.srv.GetAddressOf() : flexSrv.GetAddressOf());
    ID3D11ShaderResourceView* no[4] = {};
  // ---- shadows
  for (int k = 0; k < 3; k++) if (shNow[k]) { onAll(k == 2 ? 23 : k + 1, nullptr); CBFrame sc = c; fm(sc.viewProj, p.shM[k]); mapWrite(cbFrame.Get(), &sc, sizeof sc);
    ctx->OMSetRenderTargets(0, nullptr, p.sh[k].dsv.Get()); ctx->ClearDepthStencilView(p.sh[k].dsv.Get(), D3D11_CLEAR_DEPTH, 1, 0);
      viewport(PH_SHADOW, PH_SHADOW); ctx->OMSetDepthStencilState(dsShadow.Get(), 0); ctx->PSSetShader(nullptr, nullptr, 0);
        ctx->VSSetShader(vsDepth.Get(), nullptr, 0); ctx->IASetInputLayout(ilMesh.Get());
      for (auto& it : opaque) { Node* n = it.n; if (!n->cast || pooled(n)) continue; const Mat& m = *n->mat; fadeAt = n->farDist; setMat(m, false);
        ctx->RSSetState(m.dbl ? rsShNone.Get() : rsShFront.Get()); drawNode(n, fr[k], k ? 1 : 0); }
      ctx->VSSetShader(p.vDepthP.Get(), nullptr, 0); drawLot(k, [](const Mat& m) { ctx->RSSetState(m.dbl ? rsShNone.Get() : rsShFront.Get()); }); }
  ctx->OMSetRenderTargets(0, nullptr, nullptr); for (int k = 0; k < 3; k++) onAll(k == 2 ? 23 : k + 1, p.sh[k].srv.Get()); mark("shadows");
  // ---- write the surfaces down
  mapWrite(cbFrame.Get(), &c, sizeof c); ID3D11RenderTargetView* pages[5] = {p.hdr.rtv.Get(), p.alb.rtv.Get(), p.nrm.rtv.Get(), p.mov.rtv.Get(), p.ext.rtv.Get()};
    for (UINT k = 17; k <= 21; k++) onAll(k, nullptr); ctx->OMSetRenderTargets(5, pages, p.depD.Get()); const float blk[4] = {};
  for (int k : {0, 2, 3}) ctx->ClearRenderTargetView(pages[k], blk); ctx->ClearDepthStencilView(p.depD.Get(), D3D11_CLEAR_DEPTH, 0, 0); viewport(rw, rh);
    ctx->OMSetBlendState(blOff.Get(), nullptr, ~0u); ctx->OMSetDepthStencilState(dsRW.Get(), 0); bool wasLive = false;
  auto psFor = [&](const Mat& m) { ctx->RSSetState(m.dbl ? rsNone.Get() : rsBack.Get());
    ctx->PSSetShader(m.type == Shade::Basic ? p.pBasic.Get() : m.type == Shade::Ground ? p.pGround.Get() : p.pStd.Get(), nullptr, 0); };
  auto track = [&](Node* n) {   // a single thing that moved since the last frame tells the card where it was
    bool live = false; if (!n->inst) { float now[12]; packM(now, n->world); live = p.usable && n->wasAt == p.frame - 1 && memcmp(now, n->was, sizeof now);
      if (live || wasLive) { CBWas w{}; memcpy(w.was, n->was, sizeof w.was); w.on[0] = live; mapWrite(p.cbWas.Get(), &w, sizeof w); }
      memcpy(n->was, now, sizeof now); n->wasAt = p.frame; } else if (wasLive) { const CBWas w{}; mapWrite(p.cbWas.Get(), &w, sizeof w); } wasLive = live; };
  ctx->IASetInputLayout(ilMesh.Get()); ctx->VSSetShader(p.vMesh.Get(), nullptr, 0); for (auto& it : opaque) { Node* n = it.n; if (n->shadowOnly || pooled(n)) continue;
    fadeAt = n->farDist; setMat(*n->mat, n->receive); psFor(*n->mat); track(n); drawNode(n, fr[3]); }
  if (wasLive) { const CBWas w{}; mapWrite(p.cbWas.Get(), &w, sizeof w); wasLive = false; } ctx->VSSetShader(p.vMeshP.Get(), nullptr, 0); drawLot(3, psFor); mark("solid");
  // ---- the dark of corners, then light everything once
  ctx->OMSetRenderTargets(0, nullptr, nullptr); onAll(17, p.alb.srv.Get()); onAll(18, p.nrm.srv.Get()); onAll(19, p.mov.srv.Get()); onAll(20, p.ext.srv.Get());
    onAll(21, p.dep.srv.Get()); Board &now = p.past[p.flip], &old = p.past[1 - p.flip]; onAll(24, old.srv.Get()); onAll(22, nullptr); onAll(25, nullptr);
  // materials use the same two places
  auto shadowsOn = [&] { ctx->PSSetShaderResources(1, 1, p.sh[0].srv.GetAddressOf()); ctx->PSSetShaderResources(2, 1, p.sh[1].srv.GetAddressOf()); };
  fullscreen(p.pAo.Get(), p.aoRaw.rtv.Get(), rw / 2, rh / 2, {nullptr, p.sh[0].srv.Get(), p.sh[1].srv.Get()}); ctx->OMSetRenderTargets(0, nullptr, nullptr);
    onAll(25, p.aoRaw.srv.Get()); fullscreen(p.pAoSoft.Get(), p.ao.rtv.Get(), rw / 2, rh / 2, {}); ctx->OMSetRenderTargets(0, nullptr, nullptr);
    onAll(22, p.ao.srv.Get()); mark("corners");
  onAll(16, nullptr); Board &hz = p.haze[p.flip], &hw = p.haze[1 - p.flip]; ctx->CSSetShaderResources(1, 1, p.sh[0].srv.GetAddressOf());
    ctx->CSSetShaderResources(2, 1, p.sh[1].srv.GetAddressOf()); onAll(27, hw.srv.Get()); run(p.cHaze.Get(), 0, {hz.uav.Get()}, 32, 18, 16); onAll(27, hz.srv.Get());
  run(p.cHazeSum.Get(), 0, {p.hazeSum.uav.Get()}, 16, 9); onAll(16, p.hazeSum.srv.Get()); mark("haze");
  { ID3D11RenderTargetView* t = p.hdr.rtv.Get(); ctx->OMSetRenderTargets(1, &t, nullptr); shadowsOn(); viewport(rw, rh); ctx->IASetInputLayout(nullptr);
    ctx->VSSetShader(vsPost.Get(), nullptr, 0); ctx->PSSetShader(p.pLight.Get(), nullptr, 0); ctx->RSSetState(rsNone.Get());
    ctx->OMSetBlendState(p.blOne.Get(), nullptr, ~0u); ctx->OMSetDepthStencilState(dsOff.Get(), 0); ctx->Draw(3, 0); } mark("light");
  // ---- sky and clouds where nothing stands
  onAll(24, p.trans.srv.Get()); onAll(19, nullptr); onAll(21, nullptr); ID3D11RenderTargetView* two[2] = {p.hdr.rtv.Get(), p.mov.rtv.Get()};
    ctx->OMSetRenderTargets(2, two, p.depD.Get()); ctx->OMSetBlendState(blOff.Get(), nullptr, ~0u); ctx->OMSetDepthStencilState(dsR.Get(), 0);
  ctx->VSSetShader(vsSky.Get(), nullptr, 0); ctx->PSSetShader(p.pSky.Get(), nullptr, 0); ctx->Draw(3, 0); mark("sky");
  // ---- clear things: stars, water, spray, rain
  bool water = false; for (auto& it : transp) water |= it.n->mat->type == Shade::Water; if (water) { ctx->OMSetRenderTargets(0, nullptr, nullptr);
    ctx->CopySubresourceRegion(p.behind.tex.Get(), 0, 0, 0, 0, p.hdr.tex.Get(), 0, nullptr);
    ctx->GenerateMips(p.behind.srv.Get()); ctx->CopyResource(p.depBehind.tex.Get(), p.dep.tex.Get()); ctx->OMSetRenderTargets(2, two, p.depD.Get()); }
  onAll(21, p.depBehind.srv.Get()); ID3D11ShaderResourceView* behind[2] = {p.behind.srv.Get(), p.depBehind.srv.Get()}; ctx->PSSetShaderResources(7, 2, behind);
    auto points = [&](PointSet* s) { if (!s->buf || s->cap < s->d.size()) { s->cap = s->d.size(); s->buf = makeBuf(nullptr, s->cap * sizeof(PointV),
    D3D11_BIND_VERTEX_BUFFER, true); } mapWrite(s->buf.Get(), s->d.data(), s->d.size() * sizeof(PointV)); UINT st = sizeof(PointV), of = 0; ctx->IASetVertexBuffers(0,
      1, s->buf.GetAddressOf(), &st, &of); };
  auto drawPts = [&](bool stars) { ctx->IASetInputLayout(ilPoint.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    ctx->RSSetState(rsNone.Get()); for (auto* s : pointSets) { if ((s->kind == PointKind::Stars) != stars || !s->visible || s->d.empty()) continue; points(s);
      ctx->OMSetBlendState(s->additive ? p.blOne.Get() : p.blClear.Get(), nullptr, ~0u); ctx->VSSetShader(stars ? vsStars.Get() : vsPoints.Get(), nullptr, 0);
        ctx->PSSetShader(stars ? p.pStars.Get() : s->kind == PointKind::Fly ? p.pFly.Get() : p.pPoints.Get(), nullptr, 0);
      ctx->DrawInstanced(4, (UINT)s->d.size(), 0, 0); } ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->IASetInputLayout(ilMesh.Get()); };
        drawPts(true);
  std::stable_sort(transp.begin(), transp.end(), [](auto& a, auto& b) { return a.n->order != b.n->order ? a.n->order < b.n->order : a.z > b.z; }); bool ptsDone = false;
    ctx->IASetInputLayout(ilMesh.Get());
  for (auto& it : transp) { Node* n = it.n; if (!ptsDone && n->order > 2) { drawPts(false); ptsDone = true; } const Mat& m = *n->mat;
    const bool w = m.type == Shade::Water; ctx->OMSetBlendState(w ? p.blTwo.Get() : m.additive ? p.blOne.Get() : p.blClear.Get(), nullptr, ~0u);
    ctx->OMSetDepthStencilState(!m.depthTest ? dsOff.Get() : m.depthWrite ? dsRW.Get() : dsR.Get(), 0); fadeAt = n->farDist; setMat(m, n->receive);
      ctx->RSSetState(m.dbl ? rsNone.Get() : rsBack.Get()); ctx->VSSetShader(w ? vsWater.Get() : p.vMesh.Get(), nullptr, 0);
    ctx->PSSetShader(w ? p.pWater.Get() : m.type == Shade::Basic ? p.pBasicClear.Get() : p.pStdClear.Get(), nullptr, 0); track(n); if (w) sheet(true); drawNode(n, fr[3]);
      if (w) sheet(false);
      ctx->OMSetDepthStencilState(dsR.Get(), 0); } if (!ptsDone) drawPts(false);
  if (rainOpacity > 0.01 && !rainLines.d.empty()) { points(&rainLines); Mat rm; rm.color = C(0xaabbcc); rm.opacity = rainOpacity; setMat(rm, false);
    ctx->OMSetBlendState(p.blClear.Get(), nullptr, ~0u); ctx->IASetInputLayout(ilLine.Get());
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST); ctx->VSSetShader(vsLine.Get(), nullptr, 0); ctx->PSSetShader(p.pLine.Get(), nullptr, 0);
      ctx->Draw((UINT)rainLines.d.size(), 0); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); }
  ID3D11ShaderResourceView* none2[2] = {}; ctx->PSSetShaderResources(7, 2, none2); ctx->OMSetRenderTargets(0, nullptr, nullptr); mark("clear things");
  // ---- one steady picture, the eye, the glow and the film
  onAll(19, p.mov.srv.Get()); onAll(21, p.dep.srv.Get()); onAll(24, p.hdr.srv.Get()); onAll(25, old.srv.Get());
    run(p.cSteady.Get(), 0, {now.uav.Get()}, (gfxW + 7) / 8, (gfxH + 7) / 8); mark("steady");
  run(p.cBins.Get(), 2, {p.bins.uav.Get()}, (rw / 2 + 7) / 8, (rh / 2 + 7) / 8); onAll(11, nullptr); ctx->CSSetShader(p.cEye.Get(), nullptr, 0); {
    ID3D11UnorderedAccessView* u[2] = {p.env.uav.Get(), p.bins.uav.Get()}; run(p.cEye.Get(), 1, {u[0], u[1]}, 1, 1); } onAll(11, p.env.srv.Get()); mark("eye");
  for (int k = 0; k < 6; k++) { onAll(24, k ? p.down[k - 1].srv.Get() : now.srv.Get());
    run(p.cDown.Get(), 0, {p.down[k].uav.Get()}, (p.down[k].w + 7) / 8, (p.down[k].h + 7) / 8); }
  for (int k = 4; k >= 0; k--) { onAll(24, p.down[k].srv.Get()); onAll(25, k == 4 ? p.down[5].srv.Get() : p.up[k + 1].srv.Get());
    run(p.cUp.Get(), 0, {p.up[k].uav.Get()}, (p.up[k].w + 7) / 8, (p.up[k].h + 7) / 8); }
  onAll(24, now.srv.Get()); onAll(25, p.up[0].srv.Get()); fullscreen(p.pFilm.Get(), backRtv.Get(), gfxW, gfxH, {}); mark("film");
  if (wantBlur) { onAll(24, p.down[1].srv.Get()); fullscreen(p.pPane.Get(), blurA.rtv.Get(), blurA.w, blurA.h, {});
    fullscreen(psBlurH.Get(), blurB.rtv.Get(), blurB.w, blurB.h, {blurA.srv.Get()}); fullscreen(psBlurV.Get(), blurA.rtv.Get(), blurA.w, blurA.h, {blurB.srv.Get()}); }
  for (UINT k = 11; k <= 27; k++) onAll(k, nullptr); ID3D11ShaderResourceView* nv[3] = {}; ctx->VSSetShaderResources(11, 3, nv); ctx->PSSetShaderResources(0, 4, no);
    ctx->CSSetShaderResources(0, 3, no); ctx->OMSetRenderTargets(0, nullptr, nullptr); mark("panes"); countBack(); clockEnd();
  // ---- remember this frame for the next one
  if (flexBuf) { D3D11_BUFFER_DESC d; flexBuf->GetDesc(&d); if (p.flexOld.n != d.ByteWidth) { p.flexOld = {}; p.flexOld.n = d.ByteWidth; D3D11_BUFFER_DESC b{};
    b.ByteWidth = d.ByteWidth; b.BindFlags = D3D11_BIND_SHADER_RESOURCE; chk(dev->CreateBuffer(&b, nullptr, &p.flexOld.b), "photo flex");
      holds(p.flexOld.b.Get(), HOther); D3D11_SHADER_RESOURCE_VIEW_DESC v{}; v.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; v.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        v.Buffer.NumElements = d.ByteWidth / 16; chk(dev->CreateShaderResourceView(p.flexOld.b.Get(), &v, &p.flexOld.srv), "photo flex view"); flexMoved = true; }
    if (flexMoved) ctx->CopyResource(p.flexOld.b.Get(), flexBuf.Get()); flexMoved = false; }
  p.vpWas = vp; p.camWas = F.camPos; p.timeWas = F.time; p.windWas = F.wind; p.pushWas = F.pushAt; p.pushRWas = F.pushR; p.usable = true; p.flip = 1 - p.flip;
}
