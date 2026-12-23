// Direct3D 11 renderer with a tiny scene graph, three.js-compatible geometry builders, and a Direct2D canvas for textures and UI.
#pragma once
#include "core.h"
#include <windows.h>
#include <d2d1_1.h>
#include <d3d11_1.h>
#include <dwrite_3.h>
#include <dxgi1_6.h>
#include <wincodec.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

// ---------------------------------------------------------------- geometry
struct Vtx { float p[3], n[3], uv[2], c[3], ex[4]; };
struct Geo {
  std::vector<Vtx> v; std::vector<uint32_t> i; ComPtr<ID3D11Buffer> vb, ib; UINT count = 0; float rad = 0; bool wide = false;   /* wide: 32-bit indices */
  Geo& translate(double x, double y, double z); Geo& scale(double x, double y, double z); Geo& rotX(double a); Geo& rotY(double a); Geo& rotZ(double a);
  Geo& normals(); Geo& tint(const Color& c); Geo& append(const Geo& g); Geo& each(const std::function<void(Vtx&)>& f);
  void tri(uint32_t a, uint32_t b, uint32_t c) { i.push_back(a); i.push_back(b); i.push_back(c); }
  uint32_t vert(double x, double y, double z, double nx = 0, double ny = 1, double nz = 0, double u = 0, double w = 0);
  void upload();
};
Geo gSphere(double r, int ws, int hs, double phi0 = 0, double phiL = TAU, double th0 = 0, double thL = PI);
Geo gCylinder(double rt, double rb, double h, int rs, int hs = 1, bool open = false);
inline Geo gCone(double r, double h, int rs) { return gCylinder(0, r, h, rs); }
Geo gPlane(double w, double h, int ws = 1, int hs = 1);
Geo gTorus(double r, double t, int rs, int ts, double arc = TAU);
Geo gIco(int detail);
Geo gCircle(double r, int segs);
Geo gBox(double w, double h, double d);

// ---------------------------------------------------------------- textures & the 2D canvas they are painted on
struct Tex { int w = 0, h = 0; std::vector<uint8_t> px; ComPtr<ID3D11ShaderResourceView> srv; };
struct Ink { float r, g, b, a; };
inline Ink rgba(double r, double g, double b, double a = 1) { return {(float)(r / 255), (float)(g / 255), (float)(b / 255), (float)a}; }
inline Ink hex(uint32_t h, double a = 1) { return rgba(h >> 16 & 255, h >> 8 & 255, h & 255, a); }
inline Ink hsl(double h, double s, double l, double a = 1) { Color c; c.setHSL(h / 360, s / 100, l / 100); return {(float)c.r, (float)c.g, (float)c.b, (float)a}; }
struct Canvas {
  int w, h; ComPtr<IWICBitmap> bmp; ComPtr<ID2D1RenderTarget> rt; ComPtr<ID2D1SolidColorBrush> br;
  Canvas(int w, int h);
  void fill(double x, double y, double ww, double hh, Ink c); void erase(double x, double y, double ww, double hh);
  void ellipse(double x, double y, double rx, double ry, Ink c, double rot = 0);
  void stroke(const std::vector<D2D1_POINT_2F>& pts, double lw, Ink c, bool quad = false);   // quad: p0, control, p1
  void xform(double tx, double ty, double rot); void resetXform();
  std::vector<uint8_t> finish();   // straight-alpha RGBA
};
Tex* makeTex(int w, int h, const std::function<void(Canvas&)>& draw);
bool savePng(const std::wstring& path, int w, int h, const std::vector<uint8_t>& rgba_);
std::vector<uint8_t> encodePng(int w, int h, const std::vector<uint8_t>& rgba_);

// ---------------------------------------------------------------- materials & nodes
enum class Shade { Std, Basic, Water, Ground };
// The fine shape of a surface (relief.cpp): real depth that hides what is behind it and throws its own shadow. Same order as in buildReliefs.
enum class Relief { None, Bark, PalmBark, Stone, Soil, Litter, Sand, Snow, Leaf, Fur, Husk, Scales, Rind, Plumage, SmoothBark, FlakyBark, Thatch, Pebbles };
enum class Leafy { No, Leaf, Bark, Rock };   // how rain, snow and light through it behave
struct Mat {
  Shade type = Shade::Std; Color color{1, 1, 1}, emissive{0, 0, 0}; double opacity = 1, rough = 1, metal = 0; Tex* map = nullptr; double ru = 1, rv = 1; bool srgb = true;
  bool flat = false, dbl = false, vcol = false, transparent = false, depthWrite = true, depthTest = true, additive = false, tone = true; int wind = 0, anim = 0; double fishLen = 1;
  bool ocean = false; V tint; double kAbs = 0; Leafy leafy = Leafy::No; double fadeLen = 0;   // fadeLen: over the last metres before it stops being drawn, it sinks away
  Relief relief = Relief::None; bool byUv = false; double perMetre = 4, depth = 0.01;   // how many tiles of it fit in a metre, and how deep it is in metres
  Mat* carve(Relief r, double tiles, double deep, bool uv = false) { relief = r; perMetre = tiles; depth = deep; byUv = uv; return this; }   // uv: round a stem
};
struct Inst { float m[12]; float c[4]; float aux[4]; };
struct PoolSlot { int first = -1, n = 0; PoolSlot() = default; ~PoolSlot(); PoolSlot(const PoolSlot&) {}   // a set's place in the photographic level's pool (photo.inl)
  PoolSlot& operator=(PoolSlot o) { std::swap(first, o.first); std::swap(n, o.n); return *this; } };
struct InstSet {
  PoolSlot slot;
  std::vector<Inst> d; int count = -1; bool dirty = true, dynamic = false, lean = false;   /* lean: nothing reads d again once it is on the card */ ComPtr<ID3D11Buffer> buf;
    size_t cap = 0; struct Cell { int first, n; V c; double r; };
    std::vector<Cell> cells;
  explicit InstSet(int n = 0) : d(n) { for (auto& i : d) { memset(&i, 0, sizeof i); i.c[0] = i.c[1] = i.c[2] = 1; } }
  void set(int i, const V& p, const Q& q, const V& s); void color(int i, const Color& c) { d[i].c[0] = (float)c.r; d[i].c[1] = (float)c.g; d[i].c[2] = (float)c.b; }
  void zero(int i) { memset(d[i].m, 0, sizeof d[i].m); }
  void buildCells(double geoRad, double cell = 24);   // sort static instances into spatial cells for culling (changes their order)
};
struct Node {
  V pos, scale{1, 1, 1}; Q q; std::vector<Node*> kids; Geo *geo = nullptr, *farGeo = nullptr, *vastGeo = nullptr; double lodDist = 0, vastDist = 1e9, farDist = 1e9, reach = 0;
  // morph: its shapes slide into one another instead of being swapped (see "Detail that does not pop" in docs/architecture.md). morphEnd: where the coarsest shape has
  // finished sliding onto whatever replaces it. win: for a single shape, {no nearer than, no farther than, slides from, slides until}.
  bool morph = false; double morphEnd = 1e9, win[4] = {0, 0, 0, 0};
    /* for culling, if known */ Mat* mat = nullptr; InstSet* inst = nullptr; bool visible = true, cast = false, receive = false, shadowOnly = false; int order = 0, minQuality = 0;
      M4 world; float was[12]; long wasAt = -9;   /* where the photographic level last drew it, and in which frame */
  Node() {} Node(Geo* g, Mat* m, bool castS = false, bool recvS = false) : geo(g), mat(m), cast(castS), receive(recvS) {}
  Node* add(Node* n) { kids.push_back(n); return n; } void remove(Node* n) { kids.erase(std::remove(kids.begin(), kids.end(), n), kids.end()); }
  Node* at(double x, double y, double z) { pos.set(x, y, z); return this; } Node* rot(double x, double y, double z) { q.setXYZ(x, y, z); return this; }
};
extern Node scene;
inline Geo* own(Geo g) { return new Geo(std::move(g)); }
inline Mat* mat(const Color& c, double rough = 1) { Mat* m = new Mat; m->color = c; m->rough = rough; return m; }

struct PointV { float p[3], size, c[4]; };
enum class PointKind { Soft, Fly, Stars };
struct PointSet { std::vector<PointV> d; bool additive = false; bool visible = true; PointKind kind = PointKind::Soft; ComPtr<ID3D11Buffer> buf; size_t cap = 0; };
extern std::vector<PointSet*> pointSets; extern PointSet rainLines; extern double rainOpacity;

struct FrameParams {
  V camPos; Q camQ; double fov = 78, time = 0, exposure = 1; V sunDir{0, 1, 0}; Color sunCol, hemiSky, hemiGnd, fog; double fogDensity = 0.005; V shadowCenter; V skySun, moonDir;
    double moonVis = 0, skyTime = 0, turbidity = 3.2, cover = 0.45; Color skySunCol, skyAmb, wSun, wSky, wHor; double wLight = 1; double under = 0;
  V pushAt{0, -1e4, 0}; double pushR = 0;                    // a body that foliage gives way to
  double ripX = 0, ripZ = 0, ripSize = 16, seaState = 1;      // the patch of simulated ripples, and how rough the sea is
  Color sigma{0.3, 0.05, 0.03}, murk{0.02, 0.16, 0.18}; double waterY = -1e4;          // how fast the water near the camera swallows each colour, and its surface
  double pond[4]{}, flow[4]{};   // rain standing on, and running off, clay, loam, sand and forest floor: 0..1 each
  const float* water = nullptr; int waterN = 0;               // the waves (water.cpp)
  double mist = 0, mistBase = 0, mistTop = 4;                 // how thick the mist lies (1/m), from what height, and how fast it thins upward (m)
  V wind, blown; /* how far the air has travelled so far */ double wet = 0, snow = 0, yearCos = 0, rain = 0, cloudBase = 900, cloudX = 0, cloudZ = 0, storm = 0, moonBright = 0;
    V moonUp{0, 1, 0}; float stars = 0;
  struct Lamp { V p; Color c; double r; }; std::vector<Lamp> lamps;
  struct Hollow { V p; double depth, r; int from; }; std::vector<Hollow> hollows;   // the cave around the camera: daylight fades along it
};
extern FrameParams FP;

// ---------------------------------------------------------------- device
struct GfxCfg { int quality = 2; bool vsync = true; };   // 0 low, 1 high, 2 ultra, 3 photographic
void gfxInit(HWND hwnd, int w, int h, int quality);
void gfxQuality(int quality); void gfxKeep(Tex* t);   // gfxKeep: put it on the card now and free the copy in main memory
void gfxResize(int w, int h);
std::string gfxLight();   // the level in force and, on the photographic one, the light it worked out (for the tests)
int gfxSettle(); int gfxLevel();   // how many frames a still picture takes to finish; the level really in force (3 falls back to 2 where it cannot run)
void gfxRenderScale(double s);
void gfxScene(bool wantBlur);                 // draw the world into the back buffer
void gfxLull(const float* h, int n);      // a square that repeats every 240 m: how much of the wind reaches the water
void gfxRipples(const float* h, int n);   // the ripple patch: height and foam of each cell
void gfxSoilMap(const std::vector<uint8_t>& px, int n, double x0, double z0, double size);   // the soil of the whole land: square-rooted colour, and which way it leans
void gfxReliefs(const std::vector<std::vector<uint8_t>>& layers, int size); void buildReliefs(); double barkHeight(int kind, double u, double v);
void gfxFlex(const std::vector<float>& all, std::vector<std::pair<int, int>>& changed);   // where bending branches are: 8 floats a slot, and which slots changed
ID2D1DeviceContext* gfxBeginUI(); void gfxEndUI();
ID2D1Bitmap1* gfxBlur();
void gfxPace();   // after a frame that is drawn but not shown: waits while more than two are still with the card
extern int gfxMostWaiting;
bool gfxPresent(bool vsync);
std::vector<uint8_t> gfxReadback(int& w, int& h);
void gfxWaste();                // fault: holds 64 MB on the card for nothing
std::string gfxPasses();       // milliseconds on the card, triangles and draw calls of every pass, as JSON; the first time it is asked it starts counting
std::string gfxHeld();         // megabytes held on the card by purpose, as JSON
double gfxVideoMemoryMB();   // what this process holds on the graphics card right now, as Windows counts it
struct GfxCount { int draws = 0; double tris = 0; }; extern GfxCount gfxCount; extern bool gfxFinest, gfxMorph;   // what the last frame drew
extern std::map<const Geo*, double> gfxTris; extern int gfxW, gfxH; extern double gfxDpr; extern std::string gfxAdapter;
ID2D1Factory1* d2dFactory(); IDWriteFactory5* dwFactory(); IWICImagingFactory* wicFactory();
extern Tex* texArt;
