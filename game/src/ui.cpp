// HUD, menus and the loading screen, drawn with Direct2D / DirectWrite. All sizes are CSS pixels taken from the original stylesheet.
#include "forest.h"
#include "game.h"
#include "resource.h"
#include "audio.h"
#include <d2d1helper.h>
std::vector<MenuItem> menuItems; int focusI = 0;
static ID2D1DeviceContext* g; static ComPtr<ID2D1SolidColorBrush> br; static ComPtr<IDWriteFontCollection1> fonts; static double W, H_, T; static float alphaMul = 1;
using RF = D2D1_RECT_F; static RF box(double x, double y, double w, double h) { return {(float)x, (float)y, (float)(x + w), (float)(y + h)}; }
static const Ink TXT = hex(0xf6f2e7), MUT = hex(0xa9b6a2), ACC = hex(0xffc83d), ACC2 = hex(0x8fe37c), BAD = hex(0xff6b5b), LINE = rgba(255, 255, 255, 0.12),
    GLASS = rgba(10, 18, 12, 0.56), GLASS2 = rgba(10, 18, 12, 0.82), WHITE = hex(0xffffff), DARK = hex(0x241a00);
static Ink fade(Ink c, double a) { c.a *= (float)a; return c; }
static ID2D1SolidColorBrush* B(Ink c) { br->SetColor({c.r, c.g, c.b, c.a * alphaMul}); return br.Get(); }

// ================================================================= fonts
static std::vector<std::vector<uint8_t>> fontData;
static void loadFonts() {
  ComPtr<IDWriteInMemoryFontFileLoader> ld; dwFactory()->CreateInMemoryFontFileLoader(&ld); dwFactory()->RegisterFontFileLoader(ld.Get());
    ComPtr<IDWriteFontSetBuilder1> sb; dwFactory()->CreateFontSetBuilder(&sb);
  for (int id = IDR_FONT0; id < IDR_FONT0 + FONT_COUNT; id++) {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA); if (!r) continue; const void* p = LockResource(LoadResource(nullptr, r));
      DWORD n = SizeofResource(nullptr, r); ComPtr<IDWriteFontFileStream> st; if (FAILED(dwFactory()->UnpackFontFile(DWRITE_CONTAINER_TYPE_WOFF2, p, n, &st))) {
      logf("font %d could not be unpacked", id); continue; }
    UINT64 sz = 0; st->GetFileSize(&sz); const void* fr; void* cx; std::vector<uint8_t> d((size_t)sz); if (SUCCEEDED(st->ReadFileFragment(&fr, 0, sz, &cx))) {
      memcpy(d.data(), fr, (size_t)sz); st->ReleaseFileFragment(cx); } fontData.push_back(std::move(d)); ComPtr<IDWriteFontFile> f;
      ld->CreateInMemoryFontFileReference(dwFactory(), fontData.back().data(), (UINT32)sz, nullptr, &f); sb->AddFontFile(f.Get());
  }
  ComPtr<IDWriteFontSet> fs; sb->CreateFontSet(&fs); dwFactory()->CreateFontCollectionFromFontSet(fs.Get(), &fonts);
}
bool exportFonts(const std::wstring& dir) {
  if (fontData.empty()) loadFonts(); static const wchar_t* n[] = {L"Baloo2-SemiBold", L"Baloo2-Bold", L"Baloo2-ExtraBold", L"PlusJakartaSans-Regular", L"PlusJakartaSans-Medium",
      L"PlusJakartaSans-SemiBold", L"PlusJakartaSans-Bold", L"JetBrainsMono-Medium", L"JetBrainsMono-Bold"};
  for (size_t i = 0; i < fontData.size(); i++) { FILE* f = _wfopen((dir + L"\\" + n[i] + L".ttf").c_str(), L"wb"); if (!f) return false;
    fwrite(fontData[i].data(), 1, fontData[i].size(), f); fclose(f); } return fontData.size() == FONT_COUNT;
}
enum Face { Baloo, Jakarta, Mono }; struct Font { Face f; int wt; double sz, ls = 0; };
static std::wstring wide(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0); std::wstring w(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n); return w; }
static std::unordered_map<std::string, ComPtr<IDWriteTextLayout>> cache;
static IDWriteTextLayout* lay(const std::string& s, const Font& f) {
  char k[64]; snprintf(k, sizeof k, "%d|%d|%.2f|%.2f|", f.f, f.wt, f.sz, f.ls); std::string key = k + s; auto it = cache.find(key);
    if (it != cache.end()) return it->second.Get(); if (cache.size() > 900) cache.clear();
  static const wchar_t* fam[] = {L"Baloo 2", L"Plus Jakarta Sans", L"JetBrains Mono"}; ComPtr<IDWriteTextFormat> tf;
    dwFactory()->CreateTextFormat(fam[f.f], fonts.Get(), (DWRITE_FONT_WEIGHT)f.wt, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, (float)f.sz, L"en-us", &tf);
    tf->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  std::wstring w = wide(s); ComPtr<IDWriteTextLayout> l; dwFactory()->CreateTextLayout(w.c_str(), (UINT32)w.size(), tf.Get(), 8192, 1000, &l); if (f.ls) {
    ComPtr<IDWriteTextLayout1> l1; l.As(&l1); l1->SetCharacterSpacing(0, (float)f.ls, 0, {0, (UINT32)w.size()}); } return (cache[key] = l).Get();
}
static double textW(const std::string& s, const Font& f) { DWRITE_TEXT_METRICS m; lay(s, f)->GetMetrics(&m); return m.widthIncludingTrailingWhitespace; }
static void text(const std::string& s, double x, double yc, const Font& f, Ink c, double al = 0, double sh = 0) {   // yc: centre of the line; al: 0 left, 0.5 centre, 1 right
  auto* l = lay(s, f); DWRITE_TEXT_METRICS m; l->GetMetrics(&m); D2D1_POINT_2F p{(float)(x - (m.widthIncludingTrailingWhitespace - f.ls) * al), (float)(yc - m.height / 2)};
  if (sh > 0) for (int k = 0; k < 8; k++) { double a = k / 8.0 * TAU, r = sh * 0.45;
    g->DrawTextLayout({p.x + (float)(cos(a) * r), p.y + (float)(sin(a) * r + sh * 0.3)}, l, B(rgba(0, 0, 0, 0.12))); }
  g->DrawTextLayout(p, l, B(c), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
}
static void title(double x, double yc, const Font& f, double al) {   // the game's name: UN in white, CIVILIZED in the accent colour
  const double a = textW("UN", f), w = a + textW("CIVILIZED", f), x0 = x - w * al; text("UN", x0, yc, f, TXT, 0, 14); text("CIVILIZED", x0 + a, yc, f, ACC, 0, 14);
}
static std::string upper(std::string s) { for (char& c : s) if ((unsigned char)c < 128) c = (char)toupper(c); return s; }

// ================================================================= shapes
static void fillR(const RF& r, double rad, Ink c) { g->FillRoundedRectangle({r, (float)rad, (float)rad}, B(c)); }
static void lineR(const RF& r, double rad, Ink c, double w = 1) {
  RF q{(float)(r.left + w / 2), (float)(r.top + w / 2), (float)(r.right - w / 2), (float)(r.bottom - w / 2)};
  g->DrawRoundedRectangle({q, (float)rad, (float)rad}, B(c), (float)w); }
static void blurFill(const RF& r, double rad, double op = 1) {
  ID2D1Bitmap1* bm = gfxBlur(); if (!bm) return; auto sz = bm->GetSize(); ComPtr<ID2D1BitmapBrush1> bb;
    D2D1_BITMAP_BRUSH_PROPERTIES1 bp{D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_INTERPOLATION_MODE_LINEAR};
    D2D1_BRUSH_PROPERTIES p{(float)op * alphaMul, D2D1::Matrix3x2F::Scale((float)(W / sz.width), (float)(H_ / sz.height))}; D2D1_MATRIX_3X2_F cur; g->GetTransform(&cur);
    D2D1::Matrix3x2F inv = *D2D1::Matrix3x2F::ReinterpretBaseType(&cur); inv.Invert(); p.transform = *D2D1::Matrix3x2F::ReinterpretBaseType(&p.transform) * inv;
  g->CreateBitmapBrush(bm, &bp, &p, &bb); if (bb) g->FillRoundedRectangle({r, (float)rad, (float)rad}, bb.Get());
}
static void glass(const RF& r, double rad = 14, Ink c = GLASS) { blurFill(r, rad); fillR(r, rad, c); lineR(r, rad, LINE); }
static void radial(double cx, double cy, double rx, double ry, std::vector<std::pair<double, Ink>> st) {
  std::vector<D2D1_GRADIENT_STOP> s; for (auto& [p, c] : st) s.push_back({(float)p, {c.r, c.g, c.b, c.a * alphaMul}}); ComPtr<ID2D1GradientStopCollection> sc;
    static_cast<ID2D1RenderTarget*>(g)->CreateGradientStopCollection(s.data(), (UINT32)s.size(), &sc); ComPtr<ID2D1RadialGradientBrush> b;
    g->CreateRadialGradientBrush({{(float)cx, (float)cy}, {0, 0}, (float)rx, (float)ry}, sc.Get(), &b); if (b) g->FillRectangle(box(0, 0, W, H_), b.Get());
}
static void linear(const RF& r, double x0, double x1, std::vector<std::pair<double, Ink>> st) {
  std::vector<D2D1_GRADIENT_STOP> s; for (auto& [p, c] : st) s.push_back({(float)p, {c.r, c.g, c.b, c.a}}); ComPtr<ID2D1GradientStopCollection> sc;
    static_cast<ID2D1RenderTarget*>(g)->CreateGradientStopCollection(s.data(), (UINT32)s.size(), &sc); ComPtr<ID2D1LinearGradientBrush> b;
    g->CreateLinearGradientBrush({{(float)x0, 0}, {(float)x1, 0}}, sc.Get(), &b); if (b) g->FillRectangle(r, b.Get());
}
static void poly(std::initializer_list<D2D1_POINT_2F> p, Ink c) { ComPtr<ID2D1PathGeometry> pg; d2dFactory()->CreatePathGeometry(&pg); ComPtr<ID2D1GeometrySink> s;
  pg->Open(&s); s->BeginFigure(*p.begin(), D2D1_FIGURE_BEGIN_FILLED); for (auto it = p.begin() + 1; it != p.end(); ++it) s->AddLine(*it);
  s->EndFigure(D2D1_FIGURE_END_CLOSED); s->Close(); g->FillGeometry(pg.Get(), B(c)); }
static void bar(double x, double y, double w, double h, double k, Ink fg, Ink bg = rgba(255, 255, 255, 0.12)) { fillR(box(x, y, w, h), h / 2, bg); k = clamp(k, 0, 1);
  if (k > 0.004) { g->PushAxisAlignedClip(box(x, y, w * k, h), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); fillR(box(x, y, w, h), h / 2, fg); g->PopAxisAlignedClip(); } }
// minimal SVG path reader (M L H V C S A Z, absolute and relative)
static ComPtr<ID2D1PathGeometry> svgPath(const char* d) {
  ComPtr<ID2D1PathGeometry> pg; d2dFactory()->CreatePathGeometry(&pg); ComPtr<ID2D1GeometrySink> s; pg->Open(&s); s->SetFillMode(D2D1_FILL_MODE_WINDING);
    const char* p = d; char c = 0; float x = 0, y = 0, sx = 0, sy = 0, cx = 0, cy = 0; bool open = false;
  auto sk = [&] { while (*p == ' ' || *p == ',') p++; }; auto num = [&] { sk(); const char* b = p; if (*p == '-' || *p == '+') p++;
    bool dot = false; while (isdigit((unsigned char)*p) || (*p == '.' && !dot)) { if (*p == '.') dot = true; p++; } return (float)atof(std::string(b, p).c_str()); };
    auto flg = [&] { sk(); return *p++ == '1'; };
  for (sk(); *p; sk()) {
    if (isalpha((unsigned char)*p)) c = *p++; const bool rel = islower((unsigned char)c) != 0; const float ox = rel ? x : 0, oy = rel ? y : 0;
    switch (toupper(c)) {
      case 'M': x = ox + num(); y = oy + num(); if (open) s->EndFigure(D2D1_FIGURE_END_CLOSED); s->BeginFigure({x, y}, D2D1_FIGURE_BEGIN_FILLED); open = true; sx = x;
        sy = y; c = rel ? 'l' : 'L'; break; case 'L': x = ox + num(); y = oy + num(); s->AddLine({x, y}); break; case 'H': x = ox + num(); s->AddLine({x, y}); break;
        case 'V': y = oy + num(); s->AddLine({x, y}); break;
      case 'C': { float a = ox + num(), b = oy + num(); cx = ox + num(); cy = oy + num(); x = ox + num(); y = oy + num(); s->AddBezier({{a, b}, {cx, cy}, {x, y}});
        continue; } case 'S': { float a = 2 * x - cx, b = 2 * y - cy; cx = ox + num(); cy = oy + num(); x = ox + num(); y = oy + num();
        s->AddBezier({{a, b}, {cx, cy}, {x, y}}); continue; }
      case 'A': { float rx = num(), ry = num(), ro = num(); bool lg = flg(), sw = flg(); x = ox + num(); y = oy + num();
        s->AddArc({{x, y}, {rx, ry}, ro, sw ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE, lg ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL});
        break; } case 'Z': s->EndFigure(D2D1_FIGURE_END_CLOSED); open = false; x = sx; y = sy; break; default: p++; } cx = x; cy = y;
  }
  if (open) s->EndFigure(D2D1_FIGURE_END_CLOSED); s->Close(); return pg;
}
static void icon(ID2D1Geometry* ge, double x, double y, double sz, Ink c) { D2D1_MATRIX_3X2_F m; g->GetTransform(&m);
  g->SetTransform(D2D1::Matrix3x2F::Scale((float)(sz / 24), (float)(sz / 24)) * D2D1::Matrix3x2F::Translation((float)x,
    (float)y) * *D2D1::Matrix3x2F::ReinterpretBaseType(&m)); g->FillGeometry(ge, B(c)); g->SetTransform(m); }
static ComPtr<ID2D1PathGeometry> icHand, icFoot;

// ================================================================= rich text:  [[key]]  [(pad button)]  **bold**  \t gap
struct Tok { int k; std::string s; bool bold; double w; };   // k: 0 word, 1 key, 2 pad key, 3 gap
static const Font KF{Jakarta, 700, 11};
static std::vector<Tok> parse(const std::string& s, const Font& f) {
  std::vector<Tok> o; bool bold = false; std::string cur; auto flush = [&] { if (!cur.empty()) { Font q = f; if (bold) q.wt = 700;
    o.push_back({0, cur, bold, textW(cur, q)}); cur.clear(); } };
  for (size_t i = 0; i < s.size();) {
    if (s.compare(i, 2, "**") == 0) { flush(); bold = !bold; i += 2; } else if (s.compare(i, 2, "[[") == 0 || s.compare(i, 2, "[(") == 0) { flush();
      bool pad = s[i + 1] == '('; size_t e = s.find(pad ? ")]" : "]]", i + 2); if (!pad && e != std::string::npos && e + 2 < s.size() && s[e + 2] == ']') e++;
      std::string k = s.substr(i + 2, e - i - 2); o.push_back({pad ? 2 : 1, k, false, std::max(22.0, textW(k, KF) + 14) + 4}); i = e + 2; }
    else if (s[i] == '\t') { flush(); o.push_back({3, "", false, 12}); i++; } else { cur += s[i]; if (s[i] == ' ') flush(); i++; } }
  flush(); return o;
}
static void keycap(double x, double yc, const std::string& k, bool pad, double w, Ink fg = WHITE, Ink bg = rgba(255, 255, 255, 0.16), Ink bd = rgba(255, 255, 255,
    0.28)) { RF r = box(x, yc - 10, w, 20); fillR(r, pad ? 10 : 6, bg); lineR(r, pad ? 10 : 6, bd); text(k, x + w / 2, yc, KF, fg, 0.5); }
static double rich(const std::string& s, double x, double y, double maxW, double lh, const Font& f, Ink c, Ink bc, double al = 0, bool draw = true,
    double* usedW = nullptr) {   // returns the height used
  auto tk = parse(s, f); size_t i = 0; double h = 0, mw = 0;
  while (i < tk.size()) {
    size_t j = i; double w = 0; bool key = false; while (j < tk.size() && (j == i || w + tk[j].w - (tk[j].k == 0 && !tk[j].s.empty() && tk[j].s.back() == ' ' ? f.sz * 0.28
      : 0) <= maxW + 0.01)) { w += tk[j].w; key |= tk[j].k == 1 || tk[j].k == 2; j++; } const double L = key ? std::max(lh, 20.0) : lh; mw = std::max(mw, w);
    if (draw) { double cx = x + (maxW - w) * al; for (size_t k = i; k < j; k++) { auto& t = tk[k]; if (t.k == 0) { Font q = f; if (t.bold) q.wt = 700;
      text(t.s, cx, y + h + L / 2, q, t.bold ? bc : c); } else if (t.k < 3) keycap(cx + 2, y + h + L / 2, t.s, t.k == 2, t.w - 4); cx += t.w; } } h += L; i = j;
  }
  if (usedW) *usedW = mw; return h;
}
static double richW(const std::string& s, const Font& f) { double w = 0; for (auto& t : parse(s, f)) w += t.w; return w; }

// ================================================================= HUD
static const char* DIRS[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
static void hudObjective() {
  const Font fn{Jakarta, 700, 10.5, 1.68}, ft{Baloo, 700, 17}, fi{Jakarta, 500, 12.5}, fp{Jakarta, 600, 12};
    const std::string name = upper(MISSIONS.at(game.mode).name), tip = game.tut ? game.tip : ""; const double mx = std::min(330.0, W * 0.44) - 30;
  double cw = std::max({180.0, textW(name, fn), textW(game.obj, ft), richW(game.prog, fp), tip.empty() ? 0.0 : richW(tip, fi)}); cw = std::min(cw + 1, mx);
    const double h1 = rich(game.obj, 0, 0, cw, 20.4, ft, TXT, TXT, 0, false), h2 = tip.empty() ? 0 : 4 + rich(tip, 0, 0, cw, 17.5, fi, TXT, TXT, 0, false),
      h = 11 + 15 + 3 + h1 + h2 + 4 + 17 + 8 + 4 + 13; RF r = box(14, 14, cw + 30, h); glass(r);
  double y = 25; text(name, 29, y + 7, fn, ACC); y += 18; rich(game.obj, 29, y, cw, 20.4, ft, TXT, TXT); y += h1; if (h2) {
    rich(tip, 29, y + 4, cw, 17.5, fi, hex(0xcfd9c7), WHITE); y += h2; } y += 4; rich(game.prog, 29, y, cw, 17, fp, MUT, TXT); y += 17 + 8; bar(29, y, cw, 4, game.frac, ACC);
}
static void hudCompass(const CamPose& cp) {
  const double x0 = W / 2 - 140, y0 = 14; fillR(box(x0, y0, 280, 30), 10, rgba(10, 18, 12, 0.5)); g->PushAxisAlignedClip(box(x0, y0, 280, 30), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
  for (int a = -75; a <= 75; a += 5) { int deg = (int)floor(cp.yaw / 5 + 0.5) * 5 + a, dd = ((deg % 360) + 360) % 360;
    double x = W / 2 + (deg - cp.yaw) * 1.8, al = std::max(0.0, 1 - fabs(x - W / 2) / 140) * 0.95;
    g->DrawLine({(float)x, (float)y0}, {(float)x, (float)(y0 + (dd % 15 == 0 ? 7 : 3.5))}, B(fade(WHITE, al)), 1);
    if (dd % 45 == 0) text(DIRS[dd / 45], x, y0 + 18.5, {Jakarta, 700, 10}, fade(dd == 0 ? ACC : WHITE, al), 0.5); else if (dd % 15 == 0) text(std::to_string(dd), x,
      y0 + 18.5, {Jakarta, 600, 7.5}, fade(WHITE, 0.6 * al), 0.5); }
  if (game.objPos) { double ob = fmod(atan2(game.objPos->x - P.x.x, -(game.objPos->z - P.x.z)) / D2R + 360, 360), rel = fmod(ob - cp.yaw + 540, 360) - 180;
    float x = (float)(W / 2 + clamp(rel, -75, 75) * 1.8), y = (float)y0; poly({{x, y + 25}, {x + 3.5f, y + 28.5f}, {x, y + 32}, {x - 3.5f, y + 28.5f}}, ACC); }
    g->PopAxisAlignedClip(); float c = (float)(W / 2), y = (float)y0; poly({{c - 4, y}, {c + 4, y}, {c, y + 5}}, ACC);
}
static std::string fpad(double v, int d, int w, bool sign) { char b[48]; snprintf(b, sizeof b, sign ? "%+*.*f" : "%*.*f", w, d, v); return b; }
static void hudPose(const CamPose& cp, double fps) {
  const bool full = S.readout == "full"; const double hf = 2 * atan(tan(P.fov * D2R / 2) * gfxW / gfxH) / D2R; using L = std::vector<std::pair<std::string, bool>>;
    std::vector<L> ln; char b[64]; std::string dir = DIRS[(int)floor(cp.yaw / 45 + 0.5) % 8]; dir.resize(2, ' ');
  if (full) ln.push_back({{"X", 0}, {fpad(camPos.x, 2, 6, true), 1}, {" Y", 0}, {fpad(camPos.y, 2, 6, true), 1}, {" Z", 0}, {fpad(camPos.z, 2, 6, true), 1}});
    ln.push_back({{"YAW ", 0}, {fpad(cp.yaw, 1, 5, false) + "° " + dir, 1}, {" PIT", 0}, {fpad(cp.pitch, 1, 6, true) + "°", 1}});
    snprintf(b, sizeof b, "%.0f°V·%.0f°H", P.fov, hf); ln.push_back({{"ROLL", 0}, {fpad(cp.roll, 1, 7, true) + "°", 1}, {" FOV ", 0}, {b, 1}});
  if (full) { std::string s1 = fpad(P.v.length(), 1, 0, false), s2 = fpad(P.w.length() / D2R, 0, 0, false);
    ln.push_back({{"SPD ", 0}, {s1, 1}, {" m/s ω ", 0}, {s2, 1}, {"°/s FPS ", 0}, {fpad(fps, 0, 0, false), 1}}); const bool u = P.headDepth > 0;
    ln.push_back({{"ALT ", 0}, {fpad(P.x.y - GP.y, 1, 0, false) + " m", 1}, {u ? " DEPTH " : " TIME ", 0}, {u ? fpad(P.headDepth, 1, 0, false) + " m" : hhmm(TOD.h), 1}}); }
  const Font f5{Mono, 500, 10.5}, f7{Mono, 700, 10.5}; static double tw = 170; double need = 0; for (auto& l : ln) { double w = 0;
    for (auto& [s, bo] : l) w += textW(s, bo ? f7 : f5); need = std::max(need, w); } if (need > tw || need < tw - 14) tw = need;
    const double ph = std::max(62.0, ln.size() * 16.8) + 18, pw = tw + 62 + 10 + 24, x0 = W - 14 - pw; glass(box(x0, 14, pw, ph));
  double y = 14 + ph / 2 - ln.size() * 8.4; for (auto& l : ln) { double x = x0 + 11 + 72; for (auto& [s, bo] : l) { text(s, x, y + 8.4, bo ? f7 : f5, bo ? TXT : MUT);
    x += textW(s, bo ? f7 : f5); } y += 16.8; }
  // attitude ball: the true horizon from the camera's full orientation
  const float cx = (float)(x0 + 11 + 31), cy = (float)(14 + ph / 2); ComPtr<ID2D1EllipseGeometry> eg;
    d2dFactory()->CreateEllipseGeometry(D2D1::Ellipse({cx, cy}, 30.5f, 30.5f), &eg); g->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), eg.Get()), nullptr);
    const float py = (float)(cp.pitchRad * 40); g->SetTransform(D2D1::Matrix3x2F::Rotation((float)(cp.rollRad / D2R), {cx, cy}));
  g->FillRectangle({cx - 62, cy - 200 + py, cx + 62, cy + py}, B(hex(0x3e86c8))); g->FillRectangle({cx - 62, cy + py, cx + 62, cy + 200 + py}, B(hex(0x6a4a2b)));
    g->DrawLine({cx - 62, cy + py}, {cx + 62, cy + py}, B(WHITE), 1); for (int k = -4; k <= 4; k++) if (k) {
    float yy = (float)(cy + py - k * 10 * D2R * 40), hw = k % 2 ? 4.f : 7.f; g->DrawLine({cx - hw, yy}, {cx + hw, yy}, B(WHITE), 0.75f); }
    g->SetTransform(D2D1::Matrix3x2F::Identity()); g->PopLayer();
  g->DrawLine({cx - 16, cy}, {cx - 6, cy}, B(ACC), 1.75f); g->DrawLine({cx - 6, cy}, {cx, cy + 4.5f}, B(ACC), 1.75f);
    g->DrawLine({cx, cy + 4.5f}, {cx + 6, cy}, B(ACC), 1.75f); g->DrawLine({cx + 6, cy}, {cx + 16, cy}, B(ACC), 1.75f);
    g->DrawEllipse(D2D1::Ellipse({cx, cy}, 30, 30), B(rgba(255, 255, 255, 0.5)), 1);
}
static std::string hintText() {
  const auto k = key_; Item* h = P.held[1] ? P.held[1] : P.held[0]; const ItemCand& ic = itemCand[1] ? itemCand[1] : itemCand[0];
    const bool feetOnly = nGrips() > 0 && !P.grips[0] && !P.grips[1];
  if (h) { const char* u = h->type == IT::Coconut ? (h->nut == Nut::Intact ? "smash it" : h->nut == Nut::Cracked && h->water > 0 ? "drink" : "eat") : h->type == IT::Peel
    || h->type == IT::Shell || h->type == IT::Stick ? nullptr : "eat";
      return (u ? k("use") + " " + u + " · " : "") + k("throw") + " throw · " + k(P.held[1] ? "grabR" : "grabL") + " drop"; }
  if (ic) return k(itemCand[1] ? "grabR" : "grabL") + " take the " + (ic.finger ? "banana" : ic.wild ? foodName((int)ic.wild->kind) : ic.bug ? bugName(ic.bug->kind)
    : ic.item->type == IT::Coconut && ic.item->nut == Nut::Broken ? "coconut meat" : itemName(ic.item->type));
  const std::string onto = mountTarget() ? k("leap") + (mountTarget()->vert ? " push up through the leaves" : " climb onto the branch") : "";
  switch (P.mode) { case Mode::Mount: return "Up you go"; case Mode::Climb: if (!onto.empty()) return k("move") + " climb · " + onto;
    return k("move") + " climb where you look · " + k("leap") + " leap off"; case Mode::Swing: if (!onto.empty()) return k("move") + " swing · " + onto;
    return feetOnly ? k("move") + " swing · " + k("grabR") + " grab with a hand · " + k("leap") + " drop"
    : k("move") + " swing · back brakes · " + k("sprint") + "+" + k("move") + " along · " + k("leap") + " let fly";
    case Mode::Suspend: if (!onto.empty()) return k("move") + " move along · " + onto; return k("move") + " move along · " + k("leap") + " drop";
    case Mode::Swim: return P.headDepth > 0.15 ? k("move") + " swim where you look · " + k("leap") + " rise" : k("move") + " paddle · look down to dive · " + k("use") + " drink";
    case Mode::Down: return k("leap") + " get up"; default:; }
  const int ci = P.cand[1] ? 1 : P.cand[0] ? 0 : -1; if (ci >= 0) return "Hold " + k(ci ? "grabR" : "grabL") + " to grab" + (P.cand[0] && P.cand[1]
    ? " · " + k("all") + " all limbs" : ""); return P.mode == Mode::Air ? "Hold " + k("grabR") + " to catch"
    : k("move") + " walk · " + k("sprint") + " gallop · " + k("leap") + " jump";
}
static void hudHint(const CamPose& cp) {
  const int n = nGrips(); const bool feetOnly = n > 0 && !P.grips[0] && !P.grips[1]; std::string st = n > 0 && cp.upY < 0 ? "UPSIDE DOWN · " : ""; char b[16];
  switch (P.mode) { case Mode::Mount: st = "PULLING UP"; break; case Mode::Climb: st += "CLIMBING"; break;
    case Mode::Swing: st += feetOnly ? "SWINGING BY FEET" : "SWINGING"; if (P.swingAmp > 0.12) { snprintf(b, 16, " %.0f°", P.swingAmp / D2R); st += b; } break;
    case Mode::Suspend: st += "SUSPENDED · " + std::to_string(n) + " LIMBS"; break;
      case Mode::Ground: st = P.onLeaves ? "ON THE CANOPY" : P.onBranch ? "ON BRANCH" : P.hidden > 0.7 ? "HIDDEN" : "ON GROUND";
        if (P.crouched) st = P.hidden > 0.7 ? "CROUCHED · HIDDEN" : "CROUCHED"; break;
    case Mode::Air: st = "AIRBORNE"; break; case Mode::Swim: st = P.headDepth > 0.15 ? "DIVING" : "SWIMMING"; break; default: st = P.slipT > 0 ? "SLIPPING" : "DOWN"; }
  const Font fs{Jakarta, 700, 10, 1.4}, fh{Jakarta, 600, 13}; const std::string h = hintText();
    const double sw = textW(st, fs) + 13, hw = richW(h, fh), w = sw + 8 + hw + 30, x = W / 2 - w / 2, y = H_ - 118 - 34; glass(box(x, y, w, 34));
    fillR(box(x + 15, y + 9, sw, 17), 6, ACC2); text(st, x + 15 + 7, y + 17.5, fs, hex(0x1b1400)); rich(h, x + 15 + sw + 8, y + 7, hw + 4, 20, fh, TXT, TXT);
}
static void hudLimbs() {
  const double x0 = W / 2 - 110, y0 = H_ - 14 - 94; glass(box(x0, y0, 220, 94)); fillR(box(W / 2 - 13, y0 + 22, 26, 50), 13, rgba(255, 255, 255, 0.04));
    lineR(box(W / 2 - 13, y0 + 22, 26, 50), 13, rgba(255, 255, 255, 0.22), 1.5); const char* kn[2][4] = {{"Q", "E", "Z", "C"}, {"LB", "RB", "LT", "RT"}};
  for (int i = 0; i < 4; i++) { const bool right = i & 1, gr = P.grips[i].has_value(), re = !gr && P.cand[i];
    const double x = x0 + 11 + right * 126, y = y0 + 9 + (i / 2) * 42; RF r = box(x, y, 72, 36);
      const Ink c = P.lost[i] ? rgba(255, 255, 255, 0.15) : gr ? hex(0x231a00) : re ? ACC2 : TXT;
    if (re) lineR(box(x - 2, y - 2, 76, 40), 12, rgba(143, 227, 124, 0.25), 3); fillR(r, 10, gr ? ACC : rgba(0, 0, 0, 0.25));
    lineR(r, 10, gr ? ACC : re ? ACC2 : rgba(255, 255, 255, 0.18), 1.5);
    if (SV.on && P.arm[i] < 0.97) { bar(x + 8, y + 31, 56, 3, P.arm[i], P.arm[i] < 0.4 ? BAD : hex(0xffb547)); }   // how well a hurt limb still works
    const double ix = right ? x + 72 - 10.5 - 20 : x + 10.5, kx = right ? x + 12.5 : x + 72 - 12.5 - 22;
      icon(i < 2 ? icHand.Get() : icFoot.Get(), ix, y + 8, 20, fade(c, 0.9));
      keycap(kx, y + 18, kn[lastDev == Dev::Pad][i], false, 22, gr ? c : WHITE, gr ? rgba(0, 0, 0, 0.08) : rgba(255, 255, 255, 0.1), gr ? rgba(0, 0, 0, 0.25) : rgba(255,
        255, 255, 0.28)); }
}
static void hudWaypoint() {
  if (!game.objPos) return; V d = game.objPos->clone().sub(camPos); double z = d.dot(camF), p11 = 1 / tan(P.fov * D2R / 2), asp = W / H_; const bool behind = z < 0.02;
    double zz = std::max(fabs(z), 0.02), x = (d.dot(camR) * p11 / asp / zz * 0.5 + 0.5) * W, y = (-d.dot(camU) * p11 / zz * 0.5 + 0.5) * H_; const double m = 46;
    const bool off = behind || x < m || x > W - m || y < m || y > H_ - m; char b[24]; snprintf(b, 24, "%.0f m", game.objPos->distanceTo(P.x));
  if (off) { double dx = x - W / 2, dy = y - H_ / 2; if (behind && fabs(dy) < 1) dy = 1;
    double s = std::min((W / 2 - m) / std::max(fabs(dx), 1e-3), (H_ / 2 - m) / std::max(fabs(dy), 1e-3)); x = W / 2 + dx * s; y = H_ / 2 + dy * s;
    g->SetTransform(D2D1::Matrix3x2F::Rotation((float)(atan2(dy, dx) / D2R + 90), {(float)x, (float)(y - 8)})); float X = (float)x, Y = (float)(y - 8);
    poly({{X - 9, Y + 7.5f}, {X + 9, Y + 7.5f}, {X, Y - 7.5f}}, ACC); g->SetTransform(D2D1::Matrix3x2F::Identity()); }
  else { float X = (float)x, Y = (float)(y - 9); g->SetTransform(D2D1::Matrix3x2F::Rotation(45, {X, Y}));
    for (int k = 3; k > 0; k--) lineR({X - 7 - k * 2, Y - 7 - k * 2, X + 7 + k * 2, Y + 7 + k * 2}, 2, rgba(255, 200, 61, 0.1), 3);
    g->FillRectangle({X - 7, Y - 7, X + 7, Y + 7}, B(rgba(255, 200, 61, 0.25))); g->DrawRectangle({X - 5.75f, Y - 5.75f, X + 5.75f, Y + 5.75f}, B(ACC), 2.5f);
    g->SetTransform(D2D1::Matrix3x2F::Identity()); } text(b, x, y + 10, {Jakarta, 700, 11}, TXT, 0.5, 2);
}
static void hudSurvival() {
  const double w = 190, h = 110, x = 14, y = H_ - 14 - h; glass(box(x, y, w, h)); text("Day " + std::to_string(SV.day), x + 13, y + 19, {Baloo, 700, 13}, TXT);
    text(hhmm(TOD.h) + (TOD.rain > 0.3 ? " ☂" : ""), x + w - 13, y + 19, {Baloo, 700, 13}, TXT, 1); const struct { const char* n; double v; uint32_t c; }
    M[] = {{"HEALTH", SV.health, 0xff6b5b}, {"FOOD", SV.food, 0xffb547}, {"WATER", SV.water, 0x5ec8ff}, {"STAMINA", P.stam * 100, 0xe6e86a}};
  for (int i = 0; i < 4; i++) { double yy = y + 43.5 + i * 17, a = M[i].v < 20 ? 0.675 + 0.325 * cos(T * TAU / 0.8) : 1;
    text(M[i].n, x + 13, yy, {Jakarta, 700, 10, 0.8}, MUT); bar(x + 73, yy - 3.5, w - 86, 7, M[i].v / 100, fade(hex(M[i].c), a)); }
}
static void hudPlace() {   // where you are, and what time of year it is there
  if (game.place.empty()) return; const Font f{Jakarta, 600, 11.5}; const double w = textW(game.place, f) + 26; glass(box(14, 112, w, 26)); text(game.place, 27, 125, f, MUT);
}
static void hudAilment() {   // the worst thing wrong with you, and what would help
  const std::string a = SV.on && SV.alive ? ailment() : ""; if (a.empty()) return; const Font f{Jakarta, 600, 12};
    const double w = textW(a, f) + 26, x = 14, y = H_ - 14 - 110 - 8 - 30;
  glass(box(x, y, w, 30)); text(a, x + 13, y + 15, f, hex(0xffb09a));
}
static void hudHeld() {
  Item* h = P.held[1] ? P.held[1] : P.held[0]; if (!h && !SV.on) return;
    const double aw = h ? 92 : 0, w = 26 + 54 * 2 + 10 + aw, ht = 55, x = W - 14 - w, y = H_ - 14 - ht; glass(box(x, y, w, ht));
    static const char* IC_[] = {"🥥", "🍌", "🟫", "🐟", "🥥", "🌿", "🦋"};
  for (int i = 0; i < 2; i++) { Item* it = P.held[i]; const double cx = x + 13 + 27 + i * 64, a = it ? 1 : 0.45; alphaMul = (float)a;
    text(it ? IC_[(int)it->type] : "✋", cx, y + 21, {Jakarta, 400, 21}, it ? TXT : ACC, 0.5);
    text(it ? (it->type == IT::Coconut ? nutName(it->nut) : it->type == IT::Banana && it->ripe < 0.45 ? "unripe" : it->type == IT::Forage ? foodName(it->sub) : it->type == IT::Bug
      ? bugName(it->sub) : itemName(it->type)) : i ? "RIGHT" : "LEFT", cx, y + 41,
      {Jakarta, 700, 10}, MUT, 0.5); alphaMul = 1; }
  if (h) { rich(key_("use") + " use", x + 13 + 128, y + 6, 100, 20, {Jakarta, 600, 11}, hex(0xdfe7d8), WHITE);
    rich(key_("throw") + " throw", x + 13 + 128, y + 29, 100, 20, {Jakarta, 600, 11}, hex(0xdfe7d8), WHITE); }
}
static void drawHud(double fps) {
  const double rx = W / 2 * 1.41421, ry = H_ / 2 * 1.41421; if (camUnder > 0) radial(W / 2, H_ * 0.3, W * 0.9, H_ * 1.2, {{0, rgba(40, 120, 130, 0.10)}, {1, rgba(6, 40,
      50, 0.55)}}); radial(W / 2, H_ / 2, rx, ry, {{0, rgba(0, 0, 0, 0)}, {0.58, rgba(0, 0, 0, 0)}, {1, rgba(0, 0, 0,
      0.38)}}); if (S.comfort) { double a = clamp((smSpeed - 2.5) / 6, 0, 0.7); if (a > 0.01) radial(W / 2, H_ / 2, rx, ry, {{0, rgba(0, 0, 0, 0)}, {0.3, rgba(0, 0, 0,
      0)}, {1, rgba(0, 0, 0, 0.9 * a)}}); }
  if (flashDmg > 0.01) radial(W / 2, H_ / 2, rx, ry, {{0, rgba(200, 20, 10, 0)}, {0.45, rgba(200, 20, 10, 0)}, {1, rgba(200, 20, 10, 0.75 * flashDmg)}});
    const CamPose cp = camPose(); hudWaypoint(); hudObjective(); hudCompass(cp); if (S.readout != "off") hudPose(cp, fps);
  const float cx = (float)(W / 2), cy = (float)(H_ / 2); if ((P.cand[0] || P.cand[1] || itemCand[0] || itemCand[1]) && !P.grips[0] && !P.grips[1]) {
    g->DrawEllipse(D2D1::Ellipse({cx, cy}, 13, 13), B(rgba(143, 227, 124, 0.25)), 5); g->DrawEllipse(D2D1::Ellipse({cx, cy}, 11, 11), B(ACC2), 2); } else {
    g->FillEllipse(D2D1::Ellipse({cx, cy}, 3.5f, 3.5f), B(rgba(0, 0, 0, 0.32))); g->FillEllipse(D2D1::Ellipse({cx, cy}, 2, 2), B(rgba(255, 255, 255, 0.9))); }
  hudHint(cp); hudLimbs(); if (SV.on) hudSurvival(); hudAilment(); hudPlace(); hudHeld(); if (P.oxy < 0.999) bar(W / 2 - 80, H_ * 0.58, 160, 8, P.oxy, hex(0x7fd8ff), rgba(255,
    255, 255,
    0.15));
    if (sleepFade > 0.005) g->FillRectangle(box(0, 0, W, H_), B(rgba(0, 0, 0, sleepFade)));
  if (toastT > 0) { const double a = std::min({1.0, toastT / 0.35, (2.2 - toastT) / 0.2 + 0.05}), y = H_ * 0.40 + 22 - 6 * a; alphaMul = (float)a; Font f{Baloo, 800, 32};
    double tw = textW(toastA, f); if (tw > W - 80) f.sz *= (W - 80) / tw; text(toastA, W / 2, y, f, TXT, 0.5, 7);
    if (!toastB.empty()) text(toastB, W / 2, y + 32, {Jakarta, 600, 14}, MUT, 0.5, 3); alphaMul = 1; }
}

// ================================================================= menus
static double scroll = 0, scrollTo = 0, scrollMax = 0, frameDt = 0.016; static bool wantReveal = true; static std::map<std::string, RF> controls; static RF cardClip{}, listClip{};
static void dropPointer();
void uiScreenChanged() { menuItems.clear(); controls.clear(); scroll = scrollTo = 0; wantReveal = true; dropPointer(); }
static bool pressed(const std::string& id);
static bool item(const std::string& id, RF r, double rad = 12, bool btn = false) { const bool f = (int)menuItems.size() == focusI; menuItems.push_back({id, r});
  if (pressed(id)) { r.left += 2; r.right -= 2; r.top += 1.5f; r.bottom -= 1.5f; } if (f) fillR(r, rad, ACC); else if (btn) { fillR(r, rad, rgba(255, 255, 255, 0.06));
  lineR(r, rad, LINE, 1.5); } return f; }
static void shade() { blurFill(box(0, 0, W, H_), 0); g->FillRectangle(box(0, 0, W, H_), B(rgba(4, 9, 5, 0.55))); }
static double card(double w, double h, double& x) { x = W / 2 - w / 2; h = std::min(h, H_ * 0.92); const double y = H_ / 2 - h / 2;
  for (int k = 8; k > 0; k--) fillR(box(x - k * 4, y + 14 - k * 3, w + k * 8, h + k * 7), 22 + k * 4, rgba(0, 0, 0, 0.045)); RF r = box(x, y, w, h); fillR(r, 22, GLASS2);
  lineR(r, 22, LINE); cardClip = r; return y; }
static double header(double x, double y, double w, const std::string& eye, const std::string& h2, const std::string& sub, Ink ec = ACC, double al = 0) {
  const double ax = x + w * al; text(upper(eye), ax, y + 7.5, {Jakarta, 700, 11, 1.76}, ec, al); y += 21; text(h2, ax, y + 16, {Baloo, 800, 32}, TXT, al); y += 36;
  if (!sub.empty()) y += rich(sub, x, y, w, 19.6, {Jakarta, 500, 14}, MUT, TXT, al) + 16; return y; }
static void buttons(double x, double y, double w, std::vector<std::pair<const char*, std::string>> b) { const double bw = (w - 8 * (b.size() - 1)) / b.size();
  for (size_t i = 0; i < b.size(); i++) { RF r = box(x + i * (bw + 8), y, bw, 54); bool f = item(b[i].first, r, 12, true);
  text(b[i].second, x + i * (bw + 8) + bw / 2, y + 27, {Baloo, 700, 19}, f ? DARK : TXT, 0.5); } }
static void stars(double cx, double y, int n, double sz, double gap, Ink off, Ink on, bool pop) { static double born = 0; static std::string last;
  if (pop && last != screenName + std::to_string(game.resTime)) { born = T; last = screenName + std::to_string(game.resTime); } for (int k = 0; k < 3; k++) {
  double s = pop && k < n ? clamp((T - born - k * 0.18) / 0.4, 0.001, 1) : 1; s = s < 1 ? s * (1 + 0.35 * sin(s * PI)) : 1;
  text("★", cx + (k - 1) * gap, y, {Jakarta, 700, floor(sz * s * 2 + 1) / 2}, k < n ? on : off, 0.5); } }
static void drawTitle() {
  linear(box(0, 0, W, H_), 0, W, {{0, rgba(5, 12, 7, 0.94)}, {0.36, rgba(5, 12, 7, 0.7)}, {0.72, rgba(5, 12, 7, 0)}, {1, rgba(5, 12, 7, 0)}});
    const double px = std::min(W * 0.06, 64.0), lf = clamp(W * 0.07, 40, 84), lh = lf * 0.84, mw = 372; int total = 0; for (auto& [k, b] : BEST) total += b.stars;
    char bs[48]; snprintf(bs, sizeof bs, "Best: %.2g days", survBest);
  struct MI { const char *id, *n; std::string s; }; std::vector<MI> m = {{"training", "Training", "Climb, swing, leap"}, {"skills", "Jungle Skills",
      "Food, water, swimming"}, {"missions", "Missions", std::to_string(total) + " / 12 ★"}, {"survival", "Survival", survBest > 0 ? bs : "How long can you last?"},
      {"free", "Free Roam", "Island to snow"}, {"settings", "Settings", ""}, {"howto", "Controls", ""}, {"exit", "Quit to desktop", ""}};
  const double pitch = 55, h = lh + 12 + 63 + 24 + m.size() * pitch + 22 + 20; double y = std::max(16.0, H_ / 2 - h / 2);
    title(px, y + lh / 2, {Baloo, 800, lf, -lf * 0.01}, 0); y += lh + 12;
    rich("Four limbs, one wild world. Climb cliffs, swing through the canopy, swim the river, crack coconuts — and try to survive the night.", px, y, 360, 21, {Jakarta, 500, 15},
      MUT,
    TXT); y += 63 + 24;
  for (auto& i : m) { RF r = box(px, y, mw, pitch - 4); bool f = item(i.id, r); text(i.n, px + 17, y + (pitch - 4) / 2, {Baloo, 700, 19}, f ? DARK : TXT);
    if (!i.s.empty()) text(i.s, px + mw - 17, y + (pitch - 4) / 2, {Jakarta, 500, 12}, f ? hex(0x5f4a00) : MUT, 1); y += pitch; } y += 22;
    rich("[[↑↓]] choose\t[[Enter]] / [(A)] select\t[[Esc]] / [(B)] back", px, y, 500, 20, {Jakarta, 500, 12}, MUT, TXT);
}
static void drawMissions() {
  shade(); const double w = 580, iw = w - 50; double x, y = card(w, 23 + 21 + 36 + 36 + 4 * 76 + 16 - 6 + 54 + 21, x) + 23; x += 25;
    y = header(x, y, iw, "Missions", "Pick a challenge", "Beat the clock for more stars. Finish Training first if you're new."); for (auto& id : ORDER) {
    auto& M = MISSIONS.at(id); auto it = BEST.find(id); const bool has = it != BEST.end(); RF r = box(x, y, iw, 70); bool f = item("mission:" + id, r); if (!f) {
    fillR(r, 12, rgba(255, 255, 255, 0.03)); lineR(r, 12, LINE, 1.5); } text(M.name, x + 17, y + 24, {Baloo, 700, 19}, f ? DARK : TXT); char b[32] = "";
    if (has) snprintf(b, 32, " · best %.1fs", it->second.time); text(M.desc + b, x + 17, y + 49, {Jakarta, 500, 13}, f ? hex(0x4a3a00) : MUT);
    stars(x + iw - 44, y + 24, has ? it->second.stars : 0, 16, 18, f ? rgba(0, 0, 0, 0.2) : rgba(255, 255, 255, 0.25), f ? hex(0x7a4f00) : ACC, false); y += 76; }
    buttons(x, y + 10, iw, {{"back", "Back"}});
}
static void drawBrief() {
  shade(); auto& M = MISSIONS.at(game.briefId); std::vector<std::string> tips = M.tips; char b[96]; if (M.s3) {
    snprintf(b, sizeof b, "★★★ under %.0fs · ★★ under %.0fs", M.s3, M.s2); tips.push_back(b); } if (game.briefId == "survival") {
    snprintf(b, sizeof b, "Best so far: %.4g days", survBest); tips.push_back(b); } const double iw = 530; const Font f{Jakarta, 500, 14};
    double h = 23 + 57 + rich(M.desc, 0, 0, iw, 19.6, f, MUT, TXT, 0, false) + 16 + 16 + 54 + 21;
    for (auto& t : tips) h += rich(t, 0, 0, iw - 18, 19.6, f, MUT, TXT, 0, false) + 6; double x, y = card(580, h + 6, x) + 23; x += 25;
    y = header(x, y, iw, M.eye, M.name, M.desc) + 6;
  for (auto& t : tips) { g->FillEllipse(D2D1::Ellipse({(float)(x + 7), (float)(y + 9.8)}, 2.5f, 2.5f), B(hex(0xdfe7d8)));
    y += rich(t, x + 18, y, iw - 18, 19.6, f, hex(0xdfe7d8), TXT) + 6; } buttons(x, y + 10, iw, {{"start", "Start"}, {"back", "Back"}});
}
static void drawPause() {
  shade(); const double iw = 330; double x, y = card(380, 23 + 57 + 36 + 5 * 59 - 5 + 21, x) + 23; x += 25;
    y = header(x, y, iw, "Paused", game.mode.empty() ? "—" : MISSIONS.at(game.mode).name, game.obj.empty() ? " " : game.obj);
    for (auto& [id, n] : std::vector<std::pair<const char*, const char*>>{{"resume", "Resume"}, {"restart", "Restart"}, {"settings", "Settings"}, {"howto", "Controls"},
      {"quit", "Quit to title"}}) { bool f = item(id, box(x, y, iw, 54)); text(n, x + 17, y + 27, {Baloo, 700, 19}, f ? DARK : TXT); y += 59; }
}
// ---- controls. They behave like the ones in any good application: a press is only a click if it is let go over the same control, sliders and switches
// follow the pointer until the button is released (wherever it goes), lists scroll smoothly, and everything also works from keys and a controller.
static struct { double x = -1, y = -1; bool down = false; std::string press, drag; double grab = 0, knob = 0; bool moved = false; } PT;
static std::map<std::string, double> anim;   // eased positions of switches and highlights
static double ease(const std::string& k, double to, double rate = 16) { double& v = anim.try_emplace(k, to).first->second; v += (to - v) * (1 - exp(-frameDt * rate)); return v; }
static bool inside(const RF& r, double x, double y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }
static void drawSwitch(const SetDef& d, const RF& r, bool focus) {
  const std::string id = std::string("set:") + d.key; const bool on = settingIndex(d) != 0, held = PT.drag == id;
    const double k = held ? (anim[id] = PT.knob) : ease(id, on ? 1 : 0);
  Ink bg = rgba(255, 255, 255, 0.2); bg.r = (float)lerp(bg.r, ACC.r, k); bg.g = (float)lerp(bg.g, ACC.g, k); bg.b = (float)lerp(bg.b, ACC.b, k); bg.a = (float)lerp(0.2, 1, k);
  const double h = r.bottom - r.top; fillR(r, h / 2, bg); if (focus) lineR(box(r.left - 2, r.top - 2, r.right - r.left + 4, h + 4), h / 2 + 2, rgba(255, 255, 255, 0.5), 1.5);
  const double pad = 3, sz = h - pad * 2, wide_ = held ? 4 : 0, x = lerp(r.left + pad, r.right - pad - sz - wide_, k); fillR(box(x, r.top + pad, sz + wide_, sz), sz / 2, WHITE);
}
static void drawSlider(const SetDef& d, const RF& r, bool focus) {
  const std::string id = std::string("set:") + d.key; const bool held = PT.drag == id;
    const double k = (settingNum(d.key) - d.a) / (d.b - d.a), y = (r.top + r.bottom) / 2, x = r.left + (r.right - r.left) * k;
  bar(r.left, y - 3, r.right - r.left, 6, k, ACC, rgba(255, 255, 255, 0.18)); const double big = ease(id + "/knob", held ? 10 : focus ? 9 : 7.5);
    if (held || focus) g->FillEllipse(D2D1::Ellipse({(float)x, (float)y}, (float)big + 5, (float)big + 5), B(fade(ACC, 0.25)));
    g->FillEllipse(D2D1::Ellipse({(float)x, (float)y}, (float)big, (float)big), B(WHITE));
}
static void drawChoice(const SetDef& d, const RF& r, bool focus) {
  const std::string id = std::string("set:") + d.key; const int n = (int)d.opts.size();
    const double w = (r.right - r.left) / n, at = ease(id, settingIndex(d)), hh = r.bottom - r.top; fillR(r, 9, rgba(0, 0, 0, 0.35));
    lineR(r, 9, focus ? rgba(255, 255, 255, 0.45) : LINE); fillR(box(r.left + at * w + 2, r.top + 2, w - 4, hh - 4), 7, ACC);
  for (int i = 0; i < n; i++) { std::string t = d.opts[i]; t[0] = (char)toupper(t[0]); const double near_ = clamp(1 - fabs(at - i), 0, 1);
    text(t, r.left + (i + 0.5) * w, (r.top + r.bottom) / 2, {Jakarta, 600, 12.5}, near_ > 0.5 ? DARK : TXT, 0.5); }
}
static bool pressed(const std::string& id) { return PT.down && PT.press == id; }
static RF scrollTrack{}, scrollThumb{};
static void drawSettings() {
  shade(); const double w = std::min(640.0, W * 0.94), iw = w - 50, top = 23 + 57 + 36, foot = 54 + 21 + 14, row = 48, list = SETDEFS.size() * row; double x;
    const double y0 = card(w, top + list + foot, x), vh = cardClip.bottom - cardClip.top, view = vh - top - foot;
  x += 25; header(x, y0 + 23, iw, "Settings", "Make it yours", "Changes apply straight away."); scrollMax = std::max(0.0, list - view);
  if (wantReveal) { wantReveal = false; if (focusI >= 0 && focusI < (int)SETDEFS.size()) { const double a = focusI * row; if (a < scrollTo) scrollTo = a;
    if (a + row > scrollTo + view) scrollTo = a + row - view; } }
  scrollTo = clamp(scrollTo, 0, scrollMax); if (PT.drag == "scroll") scroll = scrollTo; else scroll += (scrollTo - scroll) * (1 - exp(-frameDt * 18));
    if (fabs(scroll - scrollTo) < 0.3) scroll = scrollTo;
  const RF area = box(x - 10, y0 + top, iw + 20, view); listClip = area; g->PushAxisAlignedClip(area, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); controls.clear();
    double y = y0 + top - scroll; const Font fl{Baloo, 700, 16};
  for (auto& d : SETDEFS) {
    const std::string id = std::string("set:") + d.key; const RF r = box(x, y, iw - (scrollMax > 0 ? 12 : 0), row - 4); const bool f = (int)menuItems.size() == focusI;
      menuItems.push_back({id, r}); const double hot = ease(id + "/row", f ? 1 : 0, 20); if (hot > 0.01) fillR(r, 12, rgba(255, 255, 255, 0.09 * hot));
    const double cy = (r.top + r.bottom) / 2, rx = r.right - 14; text(d.label, r.left + 14, cy, fl, TXT); RF c;
    if (d.kind == 'b') { c = box(rx - 46, cy - 13, 46, 26); drawSwitch(d, c, f); } else if (d.kind == 'n') { text(settingText(d), rx, cy, {Jakarta, 600, 13}, MUT, 1);
      c = box(rx - 56 - 190, cy - 12, 190, 24); drawSlider(d, c, f); } else { const double cw = d.opts.size() * 68.0; c = box(rx - cw, cy - 15, cw, 30); drawChoice(d, c, f); }
    controls[id] = c; y += row;
  }
  g->PopAxisAlignedClip();
  if (scrollMax > 0) { const double th = std::max(36.0, view * view / list), tx = x + iw - 2, ty = area.top + (view - th) * scroll / scrollMax;
    scrollTrack = box(tx - 4, area.top, 16, view); scrollThumb = box(tx - 4, ty, 16, th); const bool hot = PT.drag == "scroll" || inside(scrollThumb, PT.x, PT.y);
    const double ww = ease("scrollbar", hot ? 8 : 5); fillR(box(tx + 4 - ww / 2, ty + 2, ww, th - 4), ww / 2, rgba(255, 255, 255, hot ? 0.5 : 0.28));
    if (scroll > 1) g->FillRectangle(box(area.left, area.top, iw + 10, 1), B(LINE));
    if (scroll < scrollMax - 1) g->FillRectangle(box(area.left, area.bottom, iw + 10, 1), B(LINE)); } else scrollTrack = scrollThumb = {};
  buttons(x, cardClip.bottom - 21 - 54, iw, {{"back", "Done"}});
}
static void drawHowto() {
  shade(); const double w = std::min(820.0, W * 0.94), iw = w - 50;
    static const std::vector<std::string> C1 = {"[(L-stick)] move · climb · swing", "[(R-stick)] look", "[(LB)][(RB)] left / right hand",
      "[(LT)][(RT)] left / right foot", "[(X)] grab with everything", "[(A)] leap / jump · [(B)] let go", "[(L3)] gallop · [(R3)] level head",
      "[(Y)] use · eat · drink · smash", "[(D-pad ↓)] throw · [(D-pad ↑)] crouch, stand", "[(D-pad ←→)] head tilt", "Hand button while holding: drop",
        "[(Menu)] pause · [(View)] readout"},
    C2 = {"[[W A S D]] move", "[[Mouse]] or [[Arrows]] look", "[[Q]][[E]] or mouse buttons: hands", "[[Z]][[C]] feet", "[[F]] grab with everything",
        "[[Space]] leap · [[X]] let go", "[[Shift]] gallop · hand over hand", "[[R]] use · eat · drink · smash", "[[T]] throw · hand key: drop",
        "[[ [ ]][[ ] ]] head tilt", "[[Ctrl]] crouch · again to stand", "[[P]] / [[Esc]] pause · [[V]] readout"},
    C3 = {"**Swing:** hold a direction and your hips pump it higher. Back brakes.", "**Catch:** leap, then keep a grab button held.",
        "**Along a branch:** [[Shift]] + direction.", "**Dive:** look down and swim. Hold [[Space]] to rise.",
        "**Coconuts:** crack them on rock or wood, or drop them from high up.", "**Sleep:** at night, hold [[R]] high up in a tree.",
        "**Predators:** climb, hide under leaves, or throw something.", "[[F11]] fullscreen / window"};
  double x, y = card(w, 23 + 57 + 56 + 22 + 12 * 24 + 16 + 54 + 21 + 8, x) + 23; x += 25;
    y = header(x, y, iw, "Controls", "How to monkey",
      "Grab with any limb in reach — chips turn green when they can. Hands grab what you look at, including food. A hand holding something can't grip. Swim by moving in water; look down to dive."); const double cw = (iw - 24) / 3; int i = 0;
  for (auto& [t, L] : std::vector<std::pair<const char*, const std::vector<std::string>*>>{{"CONTROLLER", &C1}, {"KEYBOARD + MOUSE", &C2}, {"GOOD TO KNOW", &C3}}) {
    const double cx = x + i * (cw + 12); text(t, cx, y + 8, {Jakarta, 700, 12, 1.2}, ACC); double yy = y + 22;
    for (auto& s : *L) yy += rich(s, cx, yy, cw, 17.5, {Jakarta, 500, 12.5}, hex(0xdfe7d8), WHITE) + 4; i++; } buttons(x, cardClip.bottom - 21 - 54, iw, {{"back", "Back"}});
}
static void statRow(double cx, double y, std::vector<std::pair<std::string, std::string>> s) { std::vector<double> w; double tot = 0; for (auto& [a, b] : s) {
  double q = std::max(textW(a, {Jakarta, 500, 14}), textW(b, {Baloo, 800, 24})); w.push_back(q); tot += q; } tot += 28 * (s.size() - 1); double x = cx - tot / 2;
  for (size_t i = 0; i < s.size(); i++) { text(s[i].first, x + w[i] / 2, y + 10, {Jakarta, 500, 14}, MUT, 0.5);
  text(s[i].second, x + w[i] / 2, y + 36, {Baloo, 800, 24}, TXT, 0.5); x += w[i] + 28; } }
static std::string sec(double t) { char b[24]; snprintf(b, 24, "%.1fs", t); return b; }
static void drawResult() {
  shade(); const bool tut = game.mode == "training" || game.mode == "skills"; double x, y = card(440, 290, x) + 23; x += 25; const double iw = 390, cx = x + iw / 2;
    text(tut ? "TRAINING COMPLETE" : "MISSION COMPLETE", cx, y + 7.5, {Jakarta, 700, 11, 1.76}, ACC, 0.5);
    static const char* N[] = {"", "Made it!", "Nice swing!", "Apex primate!"}; text(N[game.resStars], cx, y + 21 + 27, {Baloo, 800, 54}, TXT, 0.5);
    stars(cx, y + 112, game.resStars, 46, 50, rgba(255, 255, 255, 0.18), ACC, true);
  std::vector<std::pair<std::string, std::string>> s = {{"Time", sec(game.resTime)}};
    if (game.mode == "canopy") s.push_back({"Rings", std::to_string(game.ringsHit) + "/5"}); auto it = BEST.find(game.mode);
    if (it != BEST.end()) s.push_back({"Best", sec(it->second.time)}); statRow(cx, y + 146, s);
    buttons(x, y + 200, iw, {{"next", game.mode == "training" ? "Jungle Skills" : game.mode == "skills" ? "First mission" : game.mode == ORDER.back() ? "Missions"
      : "Next mission"}, {"retry", "Retry"}, {"quit", "Title"}});
}
static void drawFail() { shade(); double x, y = card(420, 206, x) + 23; x += 25; text("MISSION FAILED", x + 185, y + 7.5, {Jakarta, 700, 11, 1.76}, BAD, 0.5);
  text(game.failTitle, x + 185, y + 48, {Baloo, 800, 54}, TXT, 0.5); rich(game.failWhy, x, y + 83, 370, 19.6, {Jakarta, 500, 14}, MUT, TXT, 0.5);
  buttons(x, y + 116, 370, {{"retry", "Retry"}, {"quit", "Title"}}); }
static void drawDead() { shade(); double x, y = card(480, 270, x) + 23; x += 25; const double iw = 430;
  text("YOU DIED", x + iw / 2, y + 7.5, {Jakarta, 700, 11, 1.76}, BAD, 0.5); Font f{Baloo, 800, 54}; double tw = textW(game.deadTitle, f); if (tw > iw) f.sz *= iw / tw;
  text(game.deadTitle, x + iw / 2, y + 48, f, hex(0xff8a7a), 0.5); rich(game.deadWhy, x, y + 83, iw, 19.6, {Jakarta, 500, 14}, MUT, TXT, 0.5); char a[32], b[32];
  snprintf(a, 32, "%.1f days", game.deadDays); snprintf(b, 32, "%.1f d", std::max(survBest, game.deadDays));
  statRow(x + iw / 2, y + 118, {{"Survived", a}, {"Meals", std::to_string(SV.eaten)}, {"Best", b}}); buttons(x, y + 180, iw, {{"retry", "Try again"}, {"quit", "Title"}}); }
static void dropPointer() { PT.down = PT.moved = false; PT.press.clear(); PT.drag.clear(); }
static int itemAt(double x, double y) {
  for (size_t i = 0; i < menuItems.size(); i++) if (inside(menuItems[i].r, x, y) && (menuItems[i].id.rfind("set:", 0) != 0 || inside(listClip, x, y))) return (int)i;
  return -1;
}
static const SetDef* defOf(const std::string& id) { for (auto& d : SETDEFS) if (id == std::string("set:") + d.key) return &d; return nullptr; }
void uiReveal() { wantReveal = true; }
bool uiDragging() { return !PT.drag.empty(); }
bool uiOverControl() { return uiDragging() || itemAt(PT.x, PT.y) >= 0; }
static void dragTo(double x, double y) {
  if (FAULT == Fault::NoDrag) return;
  if (PT.drag == "scroll") { const double room = (scrollTrack.bottom - scrollTrack.top) - (scrollThumb.bottom - scrollThumb.top);
    if (room > 0) scrollTo = clamp((y - PT.grab - scrollTrack.top) / room, 0, 1) * scrollMax; return; }
  const SetDef* d = defOf(PT.drag); if (!d) return; const RF& c = controls[PT.drag];
  if (d->kind == 'n') setSettingNum(d->key, d->a + clamp((x - c.left) / (c.right - c.left), 0, 1) * (d->b - d->a)); else PT.knob = clamp(PT.knob + (x - PT.grab) / 23, 0,
      1), PT.grab = x;
}
void uiPointer(Ptr what, double x, double y) {
  if (what == Ptr::Move && PT.down && hypot(x - PT.x, y - PT.y) > 0) PT.moved = true;
  PT.x = x; PT.y = y;
  if (what == Ptr::Move) { if (uiDragging()) dragTo(x, y); else if (!PT.down) { const int i = itemAt(x, y); if (i >= 0) focusI = i; } return; }
  if (what == Ptr::Down) {
    PT.down = true; PT.moved = false; PT.press.clear();
    if (screenName == "settings" && scrollMax > 0 && inside(scrollTrack, x, y)) { if (inside(scrollThumb, x, y)) { PT.drag = "scroll"; PT.grab = y - scrollThumb.top;
      } else scrollTo = clamp(scrollTo + (y < scrollThumb.top ? -1 : 1) * (listClip.bottom - listClip.top) * 0.9, 0, scrollMax); return; }
    const int i = itemAt(x, y); if (i < 0) { focusI = -1; return; }   /* pressed on empty space: nothing stays highlighted */
    focusI = i; PT.press = menuItems[i].id; const SetDef* d = defOf(PT.press); if (!d) return; const RF& c = controls[PT.press];
    if (d->kind == 'n' && x > c.left - 12 && x < c.right + 12) { PT.drag = PT.press; dragTo(x, y); } else if (d->kind == 'b' && inside(c, x, y)) { PT.drag = PT.press;
      PT.grab = x; PT.knob = settingIndex(*d); }
    return;
  }
  if (!PT.down) return; const std::string press = PT.press, drag = PT.drag; const bool moved = PT.moved; const double knob = PT.knob; dropPointer();
    if (drag == "scroll") return; const SetDef* d = defOf(press);
  if (d && d->kind == 'n') { if (!drag.empty()) applySetting(d->key); return; }
  if (d && d->kind == 'b' && !drag.empty() && moved && fabs(knob - settingIndex(*d)) > 0.08) { setSettingOpt(d->key, knob > 0.5); AU.ui(); return;
    }   // dragged: where it was let go decides
  const int i = itemAt(x, y); if (i < 0 || menuItems[i].id != press) return;   // slid off before letting go: not a click
  if (d && d->kind == 'o') { const RF& c = controls[press]; if (inside(c, x, y)) {
    setSettingOpt(d->key, (int)clamp((x - c.left) / (c.right - c.left) * d->opts.size(), 0, (double)d->opts.size() - 1)); AU.ui(); } return; }
  AU.sel(); doAct(press);
}
// What is on the settings screen and where, so that the bots can point at it like a person would.
std::string uiJson() {
  if (screenName != "settings") return "";
  char b[200]; snprintf(b, sizeof b, "\"scroll\":%.2f,\"scrollMax\":%.2f,\"thumb\":[%.1f,%.1f,%.1f,%.1f],\"list\":[%.1f,%.1f],\"controls\":{", scroll, scrollMax,
    scrollThumb.left, scrollThumb.top, scrollThumb.right, scrollThumb.bottom, listClip.top, listClip.bottom);
  std::string o = b;
  for (auto& d : SETDEFS) {
    auto it = controls.find(std::string("set:") + d.key); if (it == controls.end()) continue; const RF& r = it->second;
    snprintf(b, sizeof b, "\"%s\":{\"box\":[%.1f,%.1f,%.1f,%.1f],\"value\":\"", d.key, r.left, r.top, r.right, r.bottom); o += b + settingText(d) + "\"},";
  }
  if (o.back() == ',') o.pop_back();
  return o + "},";
}
void uiWheel(double x, double y, double notches) { PT.x = x; PT.y = y; if (screenName == "settings" && PT.drag.empty()) scrollTo = clamp(scrollTo - notches * 96, 0, scrollMax); }

// ================================================================= the monkey: app icon and loading screen
static void monkeyFace(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* b, float cx, float cy, float r) {
  auto E = [&](float x, float y, float rx, float ry, uint32_t c) { b->SetColor(D2D1::ColorF(c));
    rt->FillEllipse(D2D1::Ellipse({cx + x * r, cy + y * r}, rx * r, ry * r), b); }; for (float s : {-1.f, 1.f}) { E(s * 0.86f, -0.02f, 0.3f, 0.32f, 0x5b3a22);
    E(s * 0.86f, 0, 0.19f, 0.21f, 0xe0b48a); } E(0, 0, 0.84f, 0.8f, 0x6b452a); E(0, -0.62f, 0.24f, 0.26f, 0x6b452a);
  for (float s : {-1.f, 1.f}) E(s * 0.3f, -0.1f, 0.35f, 0.38f, 0xf0c9a0); E(0, 0.34f, 0.52f, 0.36f, 0xf0c9a0); for (float s : {-1.f, 1.f}) {
    E(s * 0.28f, -0.06f, 0.115f, 0.14f, 0x23150c); E(s * 0.28f + 0.035f, -0.11f, 0.04f, 0.045f, 0xffffff); E(s * 0.07f, 0.2f, 0.035f, 0.028f, 0x5b3a22); }
  ComPtr<ID2D1PathGeometry> pg; d2dFactory()->CreatePathGeometry(&pg); ComPtr<ID2D1GeometrySink> s; pg->Open(&s);
    s->BeginFigure({cx - 0.25f * r, cy + 0.38f * r}, D2D1_FIGURE_BEGIN_FILLED);
    s->AddBezier({{cx - 0.14f * r, cy + 0.62f * r}, {cx + 0.14f * r, cy + 0.62f * r}, {cx + 0.25f * r, cy + 0.38f * r}});
    s->AddBezier({{cx + 0.1f * r, cy + 0.44f * r}, {cx - 0.1f * r, cy + 0.44f * r}, {cx - 0.25f * r, cy + 0.38f * r}}); s->EndFigure(D2D1_FIGURE_END_CLOSED); s->Close();
    b->SetColor(D2D1::ColorF(0x7a2f22)); rt->FillGeometry(pg.Get(), b);
}
bool exportIcon(const std::wstring& path) {
  std::vector<std::vector<uint8_t>> png; const int sz[] = {256, 128, 64, 48, 32, 24, 16}; for (int s : sz) { Canvas c(s, s); const float f = (float)s;
    ComPtr<ID2D1LinearGradientBrush> lb; D2D1_GRADIENT_STOP gs[2] = {{0, D2D1::ColorF(0xffd65c)}, {1, D2D1::ColorF(0xf09a1e)}}; ComPtr<ID2D1GradientStopCollection> sc;
    c.rt->CreateGradientStopCollection(gs, 2, &sc); c.rt->CreateLinearGradientBrush({{0, 0}, {f * 0.3f, f}}, sc.Get(), &lb);
    c.rt->FillRoundedRectangle({{f * 0.02f, f * 0.02f, f * 0.98f, f * 0.98f}, f * 0.22f, f * 0.22f}, lb.Get());
    monkeyFace(c.rt.Get(), c.br.Get(), f * 0.5f, f * 0.54f, f * 0.39f); png.push_back(encodePng(s, s, c.finish())); }
  FILE* f = _wfopen(path.c_str(), L"wb"); if (!f) return false; const uint16_t n = (uint16_t)png.size(), hd[3] = {0, 1, n}; fwrite(hd, 2, 3, f);
    uint32_t off = 6 + 16 * n; for (int i = 0; i < n; i++) { uint8_t e[8] = {(uint8_t)(sz[i] & 255), (uint8_t)(sz[i] & 255), 0, 0, 1, 0, 32, 0};
    uint32_t s = (uint32_t)png[i].size(); fwrite(e, 1, 8, f); fwrite(&s, 4, 1, f); fwrite(&off, 4, 1, f); off += s; }
    for (auto& p : png) fwrite(p.data(), 1, p.size(), f); fclose(f); return true;
}
static void begin(double t) { g = gfxBeginUI(); W = gfxW / gfxDpr; H_ = gfxH / gfxDpr; T = t; alphaMul = 1;
  if (!br) g->CreateSolidColorBrush(D2D1::ColorF(0xffffff), &br); g->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); }
void uiInit() {
  loadFonts(); icHand = svgPath("M12 2a1.5 1.5 0 0 1 1.5 1.5V11h.5V4.5a1.5 1.5 0 0 1 3 0V12h.5V7.5a1.5 1.5 0 0 1 3 0V15a7 7 0 0 1-7 7h-1a7 7 0 0 1-6.3-4l-2.4-5a1.5 1.5 0 0 1 2.6-1.4L8 14V5.5a1.5 1.5 0 0 1 3 0V11h.5V3.5A1.5 1.5 0 0 1 12 2z"); icFoot = svgPath("M9 9c3 0 5 3 5 7s-1.6 6-4.5 6S5 20 5 16.5 6 9 9 9zm6.5-5a1.6 1.6 0 1 1 0 3.2 1.6 1.6 0 0 1 0-3.2zM12 2.2a1.8 1.8 0 1 1 0 3.6 1.8 1.8 0 0 1 0-3.6zm6.6 4.4a1.3 1.3 0 1 1 0 2.6 1.3 1.3 0 0 1 0-2.6zm1 3.6a1.1 1.1 0 1 1 0 2.2 1.1 1.1 0 0 1 0-2.2zM8.2 3.6a1.9 1.9 0 1 1 0 3.8 1.9 1.9 0 0 1 0-3.8z"); }
void uiLoading(double t, double prog) {   // the opening: a monkey swings on its vine while the island grows
  begin(t); g->Clear(D2D1::ColorF(0x07100a)); radial(W / 2, H_ * 0.42, W * 0.55, H_ * 0.7, {{0, rgba(46, 92, 48, 0.55)}, {1, rgba(7, 16, 10, 0)}});
    const double a = sin(t * 2.1) * 0.42, L = H_ * 0.34, cx = W / 2, px = cx + sin(a) * L, py = cos(a) * L; for (int k = 0; k < 9; k++) {
    double lx = W * (k + 0.5) / 9, sw = sin(t * 0.7 + k) * 6; g->SetTransform(D2D1::Matrix3x2F::Rotation((float)(sw + (k % 2 ? 18 : -18)), {(float)lx, 0}));
    g->FillEllipse(D2D1::Ellipse({(float)lx, 20}, (float)(W * 0.085), (float)(70 + 22 * sin(k * 2.3))), B(k % 2 ? hex(0x14351a) : hex(0x0f2a15))); }
    g->SetTransform(D2D1::Matrix3x2F::Identity());
  g->DrawLine({(float)cx, -10}, {(float)px, (float)py}, B(hex(0x4d7a2a)), 6);
    g->SetTransform(D2D1::Matrix3x2F::Rotation((float)(-a / D2R * 0.8), {(float)px, (float)py}));
    for (int s : {-1, 1}) g->DrawLine({(float)px, (float)(py - 18)}, {(float)(px + s * 34), (float)(py + 44)}, B(hex(0x5b3a22)), 15);
    monkeyFace(g, br.Get(), (float)px, (float)(py + 52), 46); g->SetTransform(D2D1::Matrix3x2F::Identity());
  title(W / 2, H_ * 0.60 + 70, {Baloo, 800, std::min(76.0, W * 0.09)}, 0.5);
    text(prog < 0.45 ? "Growing the jungle…" : prog < 0.8 ? "Waking the animals…" : "Ripening the bananas…", W / 2, H_ * 0.60 + 152, {Baloo, 700, 18}, MUT, 0.5);
    bar(W / 2 - 130, H_ * 0.60 + 176, 260, 5, prog, ACC); gfxEndUI();
}
void uiDraw(double dt, double t, double fps) {
  frameDt = dt; begin(t); const std::string& s = screenName; if (s == "game") { menuItems.clear(); drawHud(fps); gfxEndUI(); return; } menuItems.clear();
  if (s == "title") drawTitle(); else if (s == "missions") drawMissions(); else if (s == "brief") drawBrief(); else if (s == "pause") drawPause();
    else if (s == "settings") drawSettings(); else if (s == "howto") drawHowto(); else if (s == "result") drawResult(); else if (s == "fail") drawFail();
    else if (s == "dead") drawDead(); gfxEndUI();
}
