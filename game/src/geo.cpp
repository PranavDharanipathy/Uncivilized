// Geometry builders (vertex layout, winding and UVs follow three.js) and the Direct2D-backed texture canvas.
#include "gfx.h"

uint32_t Geo::vert(double x, double y, double z, double nx, double ny, double nz, double u, double w) {
  Vtx q{{(float)x, (float)y, (float)z}, {(float)nx, (float)ny, (float)nz}, {(float)u, (float)w}, {1, 1, 1}, {0, 0, 0, 0}}; v.push_back(q); return (uint32_t)v.size() - 1;
}
Geo& Geo::each(const std::function<void(Vtx&)>& f) { for (auto& q : v) f(q); return *this; }
Geo& Geo::translate(double x, double y, double z) { return each([=](Vtx& q) { q.p[0] += (float)x; q.p[1] += (float)y; q.p[2] += (float)z; }); }
Geo& Geo::scale(double x, double y, double z) {
  return each([=](Vtx& q) { q.p[0] *= (float)x; q.p[1] *= (float)y; q.p[2] *= (float)z; V n{q.n[0] / x, q.n[1] / y, q.n[2] / z}; n.normalize(); q.n[0] = (float)n.x;
    q.n[1] = (float)n.y; q.n[2] = (float)n.z; });
}
static void rot2(float& a, float& b, double c, double s) { float A = a, B = b; a = (float)(c * A - s * B); b = (float)(s * A + c * B); }
Geo& Geo::rotX(double a) { double c = cos(a), s = sin(a); return each([=](Vtx& q) { rot2(q.p[1], q.p[2], c, s); rot2(q.n[1], q.n[2], c, s); }); }
Geo& Geo::rotY(double a) { double c = cos(a), s = sin(a); return each([=](Vtx& q) { rot2(q.p[2], q.p[0], c, s); rot2(q.n[2], q.n[0], c, s); }); }
Geo& Geo::rotZ(double a) { double c = cos(a), s = sin(a); return each([=](Vtx& q) { rot2(q.p[0], q.p[1], c, s); rot2(q.n[0], q.n[1], c, s); }); }
Geo& Geo::tint(const Color& c) { return each([&](Vtx& q) { q.c[0] = (float)c.r; q.c[1] = (float)c.g; q.c[2] = (float)c.b; }); }
Geo& Geo::append(const Geo& g) { uint32_t o = (uint32_t)v.size(); v.insert(v.end(), g.v.begin(), g.v.end()); for (auto k : g.i) i.push_back(k + o); return *this; }
Geo& Geo::normals() {
  std::vector<V> n(v.size()); auto P = [&](uint32_t k) { return V{v[k].p[0], v[k].p[1], v[k].p[2]}; };
  for (size_t k = 0; k + 2 < i.size(); k += 3) { V a = P(i[k]), b = P(i[k + 1]), c = P(i[k + 2]), cb, ab, f; cb.subVectors(c, b); ab.subVectors(a, b); f.crossVectors(cb, ab);
    n[i[k]].add(f); n[i[k + 1]].add(f); n[i[k + 2]].add(f); }
  for (size_t k = 0; k < v.size(); k++) { n[k].normalize(); v[k].n[0] = (float)n[k].x; v[k].n[1] = (float)n[k].y; v[k].n[2] = (float)n[k].z; } return *this;
}
Geo gSphere(double r, int ws, int hs, double p0, double pL, double t0, double tL) {
  Geo g; const double tEnd = std::min(t0 + tL, PI);
  for (int y = 0; y <= hs; y++) { double w = (double)y / hs, uo = y == 0 && t0 == 0 ? 0.5 / ws : y == hs && tEnd == PI ? -0.5 / ws : 0;
    for (int x = 0; x <= ws; x++) { double u = (double)x / ws, X = -cos(p0 + u * pL) * sin(t0 + w * tL), Y = cos(t0 + w * tL), Z = sin(p0 + u * pL) * sin(t0 + w * tL);
      g.vert(r * X, r * Y, r * Z, X, Y, Z, u + uo, 1 - w); } }
  for (int y = 0; y < hs; y++) for (int x = 0; x < ws; x++) { uint32_t a = y * (ws + 1) + x + 1, b = a - 1, c = b + ws + 1, d = c + 1; if (y != 0 || t0 > 0) g.tri(a, b, d);
    if (y != hs - 1 || tEnd < PI) g.tri(b, c, d); }
  return g;
}
Geo gCylinder(double rt, double rb, double h, int rs, int hs, bool open) {
  Geo g; const double sl = (rb - rt) / h;
  for (int y = 0; y <= hs; y++) { double w = (double)y / hs, r = w * (rb - rt) + rt; for (int x = 0; x <= rs; x++) {
    double u = (double)x / rs, t = u * TAU, s = sin(t), c = cos(t); V n = V{s, sl, c}.normalize(); g.vert(r * s, -w * h + h / 2, r * c, n.x, n.y, n.z, u, 1 - w); } }
  for (int x = 0; x < rs; x++) for (int y = 0; y < hs; y++) { uint32_t a = y * (rs + 1) + x, b = a + rs + 1, c = b + 1, d = a + 1; g.tri(a, b, d); g.tri(b, c, d); }
  if (!open) for (int top = 1; top >= 0; top--) { double r = top ? rt : rb, sg = top ? 1 : -1; if (r <= 0) continue;
    uint32_t ctr = g.vert(0, h / 2 * sg, 0, 0, sg, 0, 0.5, 0.5), o = ctr + 1;
      for (int x = 0; x <= rs; x++) { double t = (double)x / rs * TAU, c = cos(t), s = sin(t); g.vert(r * s, h / 2 * sg, r * c, 0, sg, 0, c * 0.5 + 0.5, s * 0.5 * sg + 0.5); }
      for (int x = 0; x < rs; x++) if (top) g.tri(o + x, o + x + 1, ctr); else g.tri(o + x + 1, o + x, ctr); }
  return g;
}
Geo gPlane(double w, double h, int ws, int hs) {
  Geo g; for (int y = 0; y <= hs; y++) for (int x = 0; x <= ws; x++) g.vert(x * w / ws - w / 2, -(y * h / hs - h / 2), 0, 0, 0, 1, (double)x / ws, 1 - (double)y / hs);
  for (int y = 0; y < hs; y++) for (int x = 0; x < ws; x++) { uint32_t a = x + (ws + 1) * y, b = a + ws + 1, c = b + 1, d = a + 1; g.tri(a, b, d); g.tri(b, c, d); } return g;
}
Geo gTorus(double r, double t, int rs, int ts, double arc) {
  Geo g; for (int j = 0; j <= rs; j++) for (int i = 0; i <= ts; i++) { double u = (double)i / ts * arc, w = (double)j / rs * TAU, x = (r + t * cos(w)) * cos(u),
    y = (r + t * cos(w)) * sin(u), z = t * sin(w); V n = V{x - r * cos(u), y - r * sin(u), z}.normalize(); g.vert(x, y, z, n.x, n.y, n.z, (double)i / ts, (double)j / rs); }
  for (int j = 1; j <= rs; j++) for (int i = 1; i <= ts; i++) { uint32_t a = (ts + 1) * j + i - 1, b = (ts + 1) * (j - 1) + i - 1, c = b + 1, d = a + 1; g.tri(a, b, d);
    g.tri(b, c, d); } return g;
}
Geo gIco(int detail) {
  const double t = (1 + sqrt(5.0)) / 2; const V P[12] = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1},
    {-t, 0, -1}, {-t, 0, 1}};
  const int F[60] = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4,
    11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
  Geo g; auto put = [&](V p) { p.normalize(); g.i.push_back(g.vert(p.x, p.y, p.z, p.x, p.y, p.z)); }; const int cols = detail + 1;
  for (int f = 0; f < 60; f += 3) { V a = P[F[f]], b = P[F[f + 1]], c = P[F[f + 2]]; std::vector<std::vector<V>> m(cols + 1);
    for (int i = 0; i <= cols; i++) { V aj = a.clone().lerp(c, (double)i / cols), bj = b.clone().lerp(c, (double)i / cols); int rows = cols - i; for (int j = 0; j <= rows;
      j++) m[i].push_back(j == 0 && i == cols ? aj : aj.clone().lerp(bj, (double)j / rows)); }
    for (int i = 0; i < cols; i++) for (int j = 0; j < 2 * (cols - i) - 1; j++) { int k = j / 2; if (j % 2 == 0) { put(m[i][k + 1]); put(m[i + 1][k]); put(m[i][k]); } else {
      put(m[i][k + 1]); put(m[i + 1][k + 1]); put(m[i + 1][k]); } } }
  return g;
}
Geo gCircle(double r, int n) { Geo g; g.vert(0, 0, 0, 0, 0, 1, 0.5, 0.5); for (int s = 0; s <= n; s++) { double a = (double)s / n * TAU;
  g.vert(r * cos(a), r * sin(a), 0, 0, 0, 1, cos(a) / 2 + 0.5, sin(a) / 2 + 0.5); } for (int k = 1; k <= n; k++) g.tri(k, k + 1, 0); return g; }
Geo gBox(double w, double h, double d) {
  Geo g; auto face = [&](Geo f) { g.append(f); }; face(gPlane(w, h).translate(0, 0, d / 2)); face(gPlane(w, h).rotY(PI).translate(0, 0, -d / 2));
    face(gPlane(d, h).rotY(PI / 2).translate(w / 2, 0, 0)); face(gPlane(d, h).rotY(-PI / 2).translate(-w / 2, 0, 0)); face(gPlane(w, d).rotX(-PI / 2).translate(0, h / 2, 0));
    face(gPlane(w, d).rotX(PI / 2).translate(0, -h / 2, 0)); return g;
}

// ================================================================= canvas
ID2D1Factory1* d2dFactory() { static ComPtr<ID2D1Factory1> f = [] { ComPtr<ID2D1Factory1> q; D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, q.GetAddressOf()); return q; }();
  return f.Get(); }
IDWriteFactory5* dwFactory() { static ComPtr<IDWriteFactory5> f = [] { ComPtr<IDWriteFactory5> q;
  DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5), (IUnknown**)q.GetAddressOf()); return q; }(); return f.Get(); }
IWICImagingFactory* wicFactory() { static ComPtr<IWICImagingFactory> f = [] { ComPtr<IWICImagingFactory> q;
  CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&q)); return q; }(); return f.Get(); }
Canvas::Canvas(int W, int H_) : w(W), h(H_) {
  wicFactory()->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp); d2dFactory()->CreateWicBitmapRenderTarget(bmp.Get(), D2D1::RenderTargetProperties(),
    &rt); rt->CreateSolidColorBrush(D2D1::ColorF(0, 1), &br); rt->BeginDraw(); rt->Clear(D2D1::ColorF(0, 0));
}
static D2D1_COLOR_F cf(Ink c) { return {c.r, c.g, c.b, c.a}; }
void Canvas::fill(double x, double y, double ww, double hh, Ink c) { br->SetColor(cf(c)); rt->FillRectangle(D2D1::RectF((float)x, (float)y, (float)(x + ww), (float)(y + hh)),
  br.Get()); }
void Canvas::erase(double x, double y, double ww, double hh) { if (ww < 0) { x += ww; ww = -ww; }
  rt->PushAxisAlignedClip(D2D1::RectF((float)x, (float)y, (float)(x + ww), (float)(y + hh)), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); rt->Clear(D2D1::ColorF(0, 0));
  rt->PopAxisAlignedClip(); }
void Canvas::xform(double tx, double ty, double r) { rt->SetTransform(D2D1::Matrix3x2F::Rotation((float)(r / D2R)) * D2D1::Matrix3x2F::Translation((float)tx, (float)ty)); }
void Canvas::resetXform() { rt->SetTransform(D2D1::Matrix3x2F::Identity()); }
void Canvas::ellipse(double x, double y, double rx, double ry, Ink c, double) { br->SetColor(cf(c));
  rt->FillEllipse(D2D1::Ellipse({(float)x, (float)y}, (float)rx, (float)ry), br.Get()); }
void Canvas::stroke(const std::vector<D2D1_POINT_2F>& p, double lw, Ink c, bool quad) {
  ComPtr<ID2D1PathGeometry> g; d2dFactory()->CreatePathGeometry(&g); ComPtr<ID2D1GeometrySink> s; g->Open(&s); s->BeginFigure(p[0], D2D1_FIGURE_BEGIN_HOLLOW);
  if (quad) for (size_t k = 1; k + 1 < p.size(); k += 2) s->AddQuadraticBezier({p[k], p[k + 1]}); else s->AddLines(p.data() + 1, (UINT32)p.size() - 1);
  s->EndFigure(D2D1_FIGURE_END_OPEN); s->Close(); br->SetColor(cf(c)); rt->DrawGeometry(g.Get(), br.Get(), (float)lw);
}
std::vector<uint8_t> Canvas::finish() {
  rt->EndDraw(); std::vector<uint8_t> o(w * h * 4); bmp->CopyPixels(nullptr, w * 4, (UINT)o.size(), o.data());
  for (size_t k = 0; k < o.size(); k += 4) { int a = o[k + 3]; auto un = [&](int c) { return (uint8_t)(a ? std::min(255, (c * 255 + a / 2) / a) : 0); };
    uint8_t b = un(o[k]), g = un(o[k + 1]), r = un(o[k + 2]); o[k] = r; o[k + 1] = g; o[k + 2] = b; }
  return o;
}
Tex* makeTex(int w, int h, const std::function<void(Canvas&)>& draw) {
  Canvas c(w, h); draw(c); Tex* t = new Tex; t->w = w; t->h = h; auto px = c.finish(); t->px.resize(px.size());
  for (int y = 0; y < h; y++) memcpy(&t->px[y * w * 4], &px[(h - 1 - y) * w * 4], w * 4);   // v = 0 is the bottom row, as in WebGL
  return t;
}
std::vector<uint8_t> encodePng(int w, int h, const std::vector<uint8_t>& px) {
  ComPtr<IStream> st; CreateStreamOnHGlobal(nullptr, TRUE, &st); ComPtr<IWICBitmapEncoder> e; wicFactory()->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e);
    e->Initialize(st.Get(), WICBitmapEncoderNoCache);
  ComPtr<IWICBitmapFrameEncode> f; ComPtr<IPropertyBag2> pb; e->CreateNewFrame(&f, &pb); f->Initialize(pb.Get()); f->SetSize(w, h);
    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA; f->SetPixelFormat(&pf);
  std::vector<uint8_t> b = px; for (size_t k = 0; k < b.size(); k += 4) std::swap(b[k], b[k + 2]); f->WritePixels(h, w * 4, (UINT)b.size(), b.data()); f->Commit(); e->Commit();
  STATSTG ss; st->Stat(&ss, STATFLAG_NONAME); std::vector<uint8_t> o((size_t)ss.cbSize.QuadPart); LARGE_INTEGER z{}; st->Seek(z, STREAM_SEEK_SET, nullptr); ULONG rd = 0;
    st->Read(o.data(), (ULONG)o.size(), &rd); return o;
}
bool savePng(const std::wstring& path, int w, int h, const std::vector<uint8_t>& px) { auto o = encodePng(w, h, px); FILE* f = _wfopen(path.c_str(), L"wb"); if (!f) return false;
  fwrite(o.data(), 1, o.size(), f); fclose(f); return true; }
