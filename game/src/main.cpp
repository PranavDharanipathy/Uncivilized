// Window, boot, main loop, and the developer modes used by the TypeScript tools (--drive, --parity, --export-assets).
#include "game.h"
#include "audio.h"
#include "beasts.h"
#include "forest.h"
#include "heat.h"
#include "land.h"
#include "resource.h"
#include "water.h"
#include "shapes.h"
#include "wild.h"
#include <psapi.h>
#include <shellapi.h>
#include <windowsx.h>
#include <atomic>
#include <fstream>
#include <sstream>
#include <iostream>
#include <thread>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dwmapi.lib")
#include <dwmapi.h>
#include <mmsystem.h>
extern "C" { __declspec(dllexport) DWORD NvOptimusEnablement = 1; __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1; }   // laptops: use the fast GPU

static HWND hwnd; static bool focused = true, captured = false, driven = false, booted = false, isFull = false, occluded = false; static int pendW = 0, pendH = 0;
  static WINDOWPLACEMENT placement{sizeof placement}; static std::atomic<double> bootProg{0}; static std::atomic<bool> bootDone{false}; static std::string bootErr;
static double releasedAt = -1;
static double nowS() { static LARGE_INTEGER f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q; }(); LARGE_INTEGER c; QueryPerformanceCounter(&c);
  return (double)c.QuadPart / f.QuadPart; }
static void setDpr(int w, int h) { UINT d = hwnd ? GetDpiForWindow(hwnd) : 96; double s = d / 96.0, css = h / s;
  gfxDpr = std::max(0.4, s * clamp(std::min(css / 900, w / s / 1180), 0.5, 2.4)); }   // the layout is designed for ~900 px of height; scale it to the window

static void buildAll() {
  buildTerrainGrid(); bootProg = 0.1; paintTextures(); bootProg = 0.15; buildWorld(); plantIsland(); buildReliefs(); initForest(); hangLeaves(blobs); buildCanopyHash();
    buildLeafShapes();
    bootProg = 0.3;
    buildSceneMeshes(); bootProg = 0.45; buildItems();
  bootProg = 0.5; buildCreatures(); initSky(); buildInsects(); initMarks(); buildBeastBodies(); bootProg = 0.65; buildLand(); bootProg = 0.85; wideWorld = true; buildWild();
    buildBody(); initGame(); bootProg = 1;
}
static void setCapture(bool on) {
  if (on == captured) { if (on) { RECT r; GetClientRect(hwnd, &r); MapWindowPoints(hwnd, nullptr, (POINT*)&r, 2); ClipCursor(&r); } return; }
  captured = on; mdx = mdy = 0; if (on) { RECT r; GetClientRect(hwnd, &r); MapWindowPoints(hwnd, nullptr, (POINT*)&r, 2); ClipCursor(&r); SetCursor(nullptr); } else {
    releasedAt = nowS(); ClipCursor(nullptr); RECT r; GetClientRect(hwnd, &r); POINT p{(r.right) / 2, (r.bottom) / 2}; ClientToScreen(hwnd, &p); SetCursorPos(p.x, p.y);
    SetCursor(LoadCursorW(nullptr, IDC_ARROW)); }
}
static void applyFullscreen(bool on) {
  if (on == isFull) return; isFull = on; DWORD st = GetWindowLongW(hwnd, GWL_STYLE);
  if (on) { MONITORINFO mi{sizeof mi}; GetWindowPlacement(hwnd, &placement); GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
    SetWindowLongW(hwnd, GWL_STYLE, (st & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
    SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
      SWP_NOOWNERZORDER | SWP_FRAMECHANGED); }
  else { SetWindowLongW(hwnd, GWL_STYLE, (st & ~WS_POPUP) | WS_OVERLAPPEDWINDOW); SetWindowPlacement(hwnd, &placement);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED); }
}
static int keyOf(LPARAM lp) {   // physical keys, so WASD stays in place on every layout
  const int sc = (lp >> 16) & 0xff; if (lp & (1 << 24)) { switch (sc) { case 0x48: return K_UP; case 0x50: return K_DOWN; case 0x4B: return K_LEFT;
    case 0x4D: return K_RIGHT; case 0x1C: return K_ENTER; case 0x1D: return K_CTRL; } return -1; }
  switch (sc) { case 0x11: return K_W; case 0x1E: return K_A; case 0x1F: return K_S; case 0x20: return K_D; case 0x10: return K_Q; case 0x12: return K_E;
    case 0x2C: return K_Z; case 0x2E: return K_C; case 0x21: return K_F; case 0x2D: return K_X; case 0x13: return K_R; case 0x14: return K_T; case 0x2F: return K_V;
    case 0x19: return K_P; case 0x39: return K_SPACE; case 0x2A: case 0x36: return K_SHIFT; case 0x1A: return K_LBR; case 0x1B: return K_RBR; case 0x0C: return K_MINUS;
    case 0x0D: return K_EQUAL; case 0x1C: return K_ENTER; case 0x01: return K_ESC; case 0x0E: return K_BACK; case 0x0F: return K_TAB; case 0x1D: return K_CTRL; } return -1;
}
// ---- the window remembers where it was. While its edge is being dragged Windows runs its own loop, so drawing has to happen from inside it.
static void frame(double dt); static bool sizing = false;
static std::wstring windowFile() { return dataDir + L"\\window.cfg"; }
static void saveWindow() {
  WINDOWPLACEMENT p{sizeof p}; if (isFull) p = placement; else GetWindowPlacement(hwnd, &p); const RECT& r = p.rcNormalPosition;
  std::ofstream(windowFile().c_str()) << r.left << " " << r.top << " " << r.right << " " << r.bottom << " " << (p.showCmd == SW_SHOWMAXIMIZED) << "\n";
}
static bool loadWindow(RECT& r, bool& maxed) {
  std::ifstream f(windowFile().c_str()); if (!(f >> r.left >> r.top >> r.right >> r.bottom >> maxed)) return false;
  return r.right - r.left >= 400 && r.bottom - r.top >= 300 && MonitorFromRect(&r, MONITOR_DEFAULTTONULL) != nullptr;   // ignore a place on a screen that is gone
}
static void drawWhileSizing() {
  static double last = 0; if (!booted || pendW < 1 || pendH < 1) return; const double n = nowS(), dt = clamp(n - last, 0.001, 0.05); last = n;
  if (pendW != gfxW || pendH != gfxH) { gfxResize(pendW, pendH); setDpr(pendW, pendH); } frame(dt); gfxPresent(false);
}
static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_CLOSE: quitRequested = true; return 0; case WM_DESTROY: return 0; case WM_ERASEBKGND: return 1; case WM_SIZE: if (w != SIZE_MINIMIZED) { pendW = LOWORD(l);
      pendH = HIWORD(l); if (sizing) drawWhileSizing(); } return 0;
    case WM_ENTERSIZEMOVE: sizing = true; SetTimer(h, 1, 15, nullptr); return 0; case WM_EXITSIZEMOVE: sizing = false; KillTimer(h, 1); return 0;
      case WM_TIMER: if (sizing) drawWhileSizing(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = {MulDiv(720, GetDpiForWindow(h), 96), MulDiv(480, GetDpiForWindow(h), 96)}; return 0; case WM_DPICHANGED: {
      RECT* r = (RECT*)l; if (!isFull) SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case WM_CAPTURECHANGED: return 0;
    case WM_ACTIVATE: focused = LOWORD(w) != WA_INACTIVE; if (!focused && booted && !driven) { setCapture(false); openPause(); clearKeys(); }
      AU.mute(!focused && !driven); return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: if (driven) return 0; if (w == VK_F11 || (w == VK_RETURN && m == WM_SYSKEYDOWN)) { if (!(l & (1 << 30))) {
      S.fullscreen = !S.fullscreen; saveSettings(); displayChanged = true; } return 0; } if (w == VK_F4 && m == WM_SYSKEYDOWN) break;
      if (!(l & (1 << 30))) keyEvent(keyOf(l), true); else if (screenName != "game") { int k = keyOf(l); if (k >= K_UP && k <= K_RIGHT) PRESS.push_back(k); } return 0;
    case WM_KEYUP: case WM_SYSKEYUP: if (!driven) keyEvent(keyOf(l), false); return 0; case WM_SYSCHAR: return 0;
      case WM_SYSCOMMAND: if ((w & 0xfff0) == SC_KEYMENU) return 0; break;
    case WM_INPUT: { RAWINPUT ri; UINT n = sizeof ri; if (captured && !driven && GetRawInputData((HRAWINPUT)l, RID_INPUT, &ri, &n,
        sizeof(RAWINPUTHEADER)) != (UINT)-1 && ri.header.dwType == RIM_TYPEMOUSE && !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) { mdx += ri.data.mouse.lLastX;
          mdy += ri.data.mouse.lLastY; if (ri.data.mouse.lLastX || ri.data.mouse.lLastY) lastDev = Dev::Kbm; } break; }
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: if (!booted || driven) return 0;
      if (screenName == "game") keyEvent(m == WM_LBUTTONDOWN ? K_MOUSEL : K_MOUSER, true); else if (m == WM_LBUTTONDOWN) { lastDev = Dev::Kbm; SetCapture(h);
      uiPointer(Ptr::Down, GET_X_LPARAM(l) / gfxDpr, GET_Y_LPARAM(l) / gfxDpr); } return 0;
    case WM_LBUTTONUP: if (driven) return 0; keyEvent(K_MOUSEL, false); if (GetCapture() == h) ReleaseCapture();
      if (booted && screenName != "game") uiPointer(Ptr::Up, GET_X_LPARAM(l) / gfxDpr, GET_Y_LPARAM(l) / gfxDpr); return 0; case WM_RBUTTONUP: keyEvent(K_MOUSER, false); return 0;
    case WM_MOUSEMOVE: { static POINT lm{-1, -1}; POINT sp; GetCursorPos(&sp); const bool same = sp.x == lm.x && sp.y == lm.y; lm = sp;
      if (same || nowS() - releasedAt < 0.25) return 0;   /* only a real hand movement counts as pointing,
        not the cursor reappearing or the window resizing under it */ if (booted && !driven && screenName != "game") uiPointer(Ptr::Move, GET_X_LPARAM(l) / gfxDpr,
        GET_Y_LPARAM(l) / gfxDpr); return 0; } case WM_MOUSEWHEEL: { POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)}; ScreenToClient(h,
        &p); if (booted && !driven && screenName != "game") uiWheel(p.x / gfxDpr, p.y / gfxDpr, GET_WHEEL_DELTA_WPARAM(w) / 120.0); return 0; }
    case WM_SETCURSOR: if (captured && LOWORD(l) == HTCLIENT) { SetCursor(nullptr); return TRUE; } if (LOWORD(l) == HTCLIENT && booted) {
      SetCursor(LoadCursorW(nullptr, screenName != "game" && uiOverControl() ? IDC_HAND : IDC_ARROW)); return TRUE; } break;
  }
  return DefWindowProcW(h, m, w, l);
}

// ================================================================= one frame
static double acc = 0, fps = 60, shadeK = 0, clockT = 0; static int frameN = 0; static bool freeCam = false; static V fcPos; static double fcYaw = 0, fcPitch = 0, fcFov = 78;
static void titleCamera(double dt, double t) {   // cinematic flythrough at golden hour
  static bool init = false; TOD.h = 15.8; const double a = t * 0.05; V c{12 + cos(a) * 20, H(12, -8) + 8 + sin(t * 0.13) * 2.5, -8 + sin(a) * 16}, p, d;
    for (int k = 0; k < 2; k++) for (Seg* s : query(c, 4)) { segPt(s, segT(c, s), p); d.subVectors(c, p); double L = d.length(), m = s->r + 1.6;
    if (L < m && L > 1e-4) c.addScaledVector(d, (m - L) / L); }
  if (!init) { camPos = c; init = true; } camPos.lerp(c, std::min(1.0, dt * 1.5));
    V z = camPos.clone().sub({10 + cos(a + 0.9) * 6, H(10, -7) + 7, -7 + sin(a + 0.9) * 5}).normalize(), x, y; x.crossVectors({0, 1, 0}, z).normalize();
    y.crossVectors(z, x); camQ.setBasis(x, y, z); FP.fov = 70;
}
static double jungleAmt(double dt) { static double v = 0, t = 0; if ((t -= dt) <= 0) { t = 0.5; v = clamp(canopyAbove(P.x, 20) * 1.5, 0, 1); } return v; }
static void hangWeight();
static void hearWorld(double dt) {   // what there is to hear, from what is there
  static AudioScene s; static double due = 0; s.speed = P.v.length(); s.night = TOD.night > 0.5; s.under = camUnder > 0; s.health = SV.on ? SV.health / 100 : 1;
    s.alt = std::max(0.0, P.x.y - H(P.x.x, P.x.z)); s.jungle = jungleAmt(dt);
  if ((due -= dt) <= 0) {   // water is heard from the nearest of a ring of points round you
    due = 0.25; double near_ = P.inWater ? 1 : 0, sea = 0, flow = 0; Water w; for (int k = 0; k < 16; k++) { const double a = k * TAU / 8, r = k < 8 ? 5 : 16;
      waterInfo(P.x.x + cos(a) * r, P.x.z + sin(a) * r, w); if (w.y < -1e8) continue; const double g = clamp(1 - (r + std::max(0.0, P.x.y - w.y)) / 26, 0, 1);
      if (w.kind == K::Ocean) sea = std::max(sea, g); else { near_ = std::max(near_, g); flow = std::max(flow, w.cur.length() * g); } }
    s.waterNear = near_; s.surf = sea; s.flow = flow; s.leaves = rustle(P.x, &s.creak); s.cave = caveShade(P.x); s.windHere = windAt(P.x).length();
      s.snow = snowCover(climeAt(P.x.x, P.x.z)); s.temp = WX.temp; s.leafRain = WX.rain * canopyAbove(P.x, 20); s.rain = WX.rain;
  }
  static size_t heard = 0; if (FALLEN.size() > heard) AU.at(FALLEN.back().x, 2).snap(FALLEN.back().r); heard = FALLEN.size(); AU.update(dt, s);
}
static void simulate(double dt, double t) {
  gatherInput(dt); if (screenName != "game") return; growForest(P.x, false); updateClimate(dt, P.x, TOD.h); updateGaze(INP.yawD, INP.pitD, INP.rollIn * dt * 1.2, INP.level, dt);
    head = camPos;
  if (frameN % 2 == 0) { for (int i = 0; i < 4; i++) { if (P.grips[i] || (i < 2 && P.held[i])) P.cand[i].reset(); else P.cand[i] = findGrab(i, true); }
    for (int i = 0; i < 2; i++) itemCand[i] = findItem(i); }
  acc += dt; while (acc >= H_STEP - 1e-9) { step(H_STEP); hangWeight(); bendTrees(H_STEP, P.x); gameTime += H_STEP; INP.jump = false; acc -= H_STEP; } acc = std::max(acc, 0.0);
    advanceTime(dt); updateSurvival(dt);
  if (P.mode == Mode::Ground && hypot(P.v.x, P.v.z) > 0.9) for (Item* it : ITEMS) {
    if (it->type != IT::Peel || it->state != Item::Free || it->age > it->life * 0.85 || it->slipCd > gameTime) continue;
    bool on = hypot(it->p.x - P.x.x, it->p.z - P.x.z) < 0.36 && fabs(it->p.y - P.x.y) < 0.7;
    for (auto& l : LIMBS) if (hypot(l.vis.x - it->p.x, l.vis.z - it->p.z) < 0.16 && fabs(l.vis.y - it->p.y) < 0.25) on = true; if (on) { it->slipCd = gameTime + 3;
    slip(); break; } }
  for (auto& c : itemCand) if (c.item && c.item->state > Item::Tree) c = {}; litterSticks(); kickItems(); updateItems(dt); ripenBananas(dt); updateVines(dt, &P.x);
    updateFallen(dt);
    updateInsects(dt);
    updateMarks(dt); for (Chunk* c : NEARBY) for (auto& f : c->forage) f.gone = std::max(0.0, f.gone - dt); sfxFrame(dt); const V px = P.x;
    P.x.addScaledVector(P.v, acc); updateCamera(dt); updateBody(dt, t); P.x = px;   // draw at the exact display time, not the last physics tick
  FP.fov = P.fov; updateMission(dt); updateBeasts(dt); if (frameN % 2 == 0) { updateFish(dt * 2, P.x, P.inWater); updateBirds(dt * 2, P.x); }
  hearWorld(dt);
}
static bool worldMoves() { return screenName == "title" || screenName == "missions" || screenName == "brief" || ((screenName == "settings" || screenName == "howto")
  && game.state == "menu"); }
static std::vector<float> frameMs; static double costMs[4];   // simulation, world streaming, drawing, all
// A driven game draws only when someone will look: a picture, a menu (its controls are laid out as they are drawn), or a measurement of the drawing itself.
static bool drawAll = true, drawOne = false, drawSettled = false;   // drawSettled: each frame shows the world as it would be with nothing still loading
struct Cost { int k; double t0; Cost(int i) : k(i), t0(nowS()) {} ~Cost() { costMs[k] += (nowS() - t0) * 1000; } };   // how long each recent frame took to make, for the lab
static void frame(double dt) {
  CloseUp::reach = qualityIndex() == 0 ? 0.5 : 1;
  CloseUp::how = !drawAll && !drawOne ? CloseUp::Never : driven ? CloseUp::AtOnce : CloseUp::Behind;
  const double t0_ = nowS(); struct Clock { double t0; ~Clock() { frameMs.push_back((float)((nowS() - t0) * 1000));
    if (frameMs.size() > 2000) frameMs.erase(frameMs.begin(), frameMs.begin() + 1000); } } clock_{t0_};
  clockT += dt; const double t = clockT; if (!driven) pollPad(); updateRumble(dt); if (screenName == "game" && game.state != "paused") { { Cost c_(0); simulate(dt, t); }
    runTimers(dt);
    } else { menuInput(); if (worldMoves()) { titleCamera(dt, t); if (frameN % 2 == 0) { updateBirds(dt * 2, camPos); updateFish(dt * 2, camPos, false);
      } updateVines(dt, &camPos); } }
  if (freeCam) { camPos = fcPos; camQ.setYXZ(fcPitch, fcYaw, 0); FP.fov = fcFov; } Water cw; waterAt(camPos, cw); if (freeCam) growForest(camPos, false);
    if (worldMoves() || freeCam) { updateClimate(dt, camPos, TOD.h); if (freeCam && screenName != "game") for (int k = 0; k < 4; k++) bendTrees(dt / 4, camPos); }
    { Cost c_(1); updateWild(dt, camPos); if (drawSettled) settleWild(camPos); }
    camUnder = cw.y > -1e8 ? std::max(0.0, cw.y - camPos.y) : 0; if (frameN % 6 == 0) shadeK += (canopyAbove(camPos, 25) - shadeK) * 0.5; updateSky(dt, shadeK, camUnder);
      setStars(FP.stars);
  { Water w; waterAt(camPos, w); double wy = w.y > -1e8 && w.y > H(camPos.x, camPos.z) - 1 ? w.y : -1e4; for (int k = 0; k < 8 && wy < -1e3; k++) { const double a = k * TAU / 8;
    waterInfo(camPos.x + cos(a) * 25, camPos.z + sin(a) * 25, w); if (w.y > -1e8 && w.y > camPos.y - 30) wy = w.y; }
    FP.waterY = wy; const double murk = w.kind == K::River ? 1.2 : w.kind == K::Ocean ? 0.3 : w.kind == K::Lake ? 0.35 : 0.6;
      FP.sigma = Color(0.317 + murk * 0.45, 0.0448 + murk * 0.35, 0.0285 + murk * 0.39);
    if (w.kind == K::Lake || w.kind == K::River) FP.sigma.b += w.kind == K::Lake ? 0.22 : 0.6;   /* what the leaves of the bank have steeped in it swallows blue most */
    FP.murk = w.kind == K::Lake ? Color(0.055, 0.12, 0.05) : w.kind == K::River ? Color(0.10, 0.08, 0.03) : Color(0.02, 0.16, 0.18);
    updateWaves(dt, screenName == "game" && !freeCam ? P.x : camPos); FP.seaState = seaState; FP.pushAt = screenName == "game" && !freeCam ? P.x : V{0, -1e4, 0}; FP.pushR = 0.32; }
  updateParticles(dt, camPos, t); updateFlies(t, camPos, TOD.night); for (auto& b : GOLD) if (b.g->visible) { b.m->rot(0, t * 1.5, 0);
    b.g->pos.y = b.p.y + sin(t * 2 + b.p.x) * 0.05; } for (size_t i = 0; i < ringNodes.size(); i++) { Q r; ringNodes[i]->q.setXYZ(0, PI / 2, 0);
    ringNodes[i]->q.multiply(r.setFromAxisAngle({0, 0, 1}, t * 0.5 + i)); }
  beacon->visible = screenName == "game" && game.objPos && !freeCam && game.mode != "free" && game.mode != "survival"; if (beacon->visible) { beacon->pos = *game.objPos;
    beacon->pos.y -= 0.2; beaconRing->scale.setScalar(1 + sin(t * 3) * 0.15); } syncVineMesh(camPos); if (freeCam) bodyNode->visible = false;
  FP.camPos = camPos; FP.camQ = camQ; FP.time = t; FP.shadowCenter = screenName == "game" && !freeCam ? P.x : camPos; const bool show = drawAll || drawOne || screenName != "game";
    { Cost c_(2); if (show) gfxScene(!freeCam);
    if (FAULT == Fault::WasteMemory) { static const std::vector<char> w(96 << 20, 1); } else if (FAULT == Fault::WasteCard) gfxWaste();
    else if (FAULT == Fault::WasteTime) for (const double t0 = nowS(); nowS() - t0 < 0.012;) {} }
    if (!freeCam && show) uiDraw(dt, t, fps); frameN++;
}
static void adaptRes(double dt, double budget) {   // keep the frame rate up by lowering the internal resolution when the GPU falls behind
  // It changes only after the rate has stayed low (or high) for a while, and then in small steps, so that the picture never visibly jumps.
  static double T = 0, sc = 1, low = 0, high = 0; if (screenName != "game" || !focused) { T = low = high = 0; return; } if ((T += dt) < 1) return; T = 0; const double mn = 0.7;
  low = fps < budget * 0.9 ? low + 1 : 0; high = fps > budget * 1.6 ? high + 1 : 0;
  if (low >= 3 && sc > mn) { sc = std::max(mn, sc - 0.05); low = 0; } else if (high >= 4 && sc < 1) { sc = std::min(1.0, sc + 0.05); high = 0; } gfxRenderScale(sc);
}

// ================================================================= lab instruments: read-only questions about the world, and a weight that can be hung on a branch
struct LabLoad { std::string seg; double at = 0, kg = 0; }; static LabLoad labLoad;
static void hangWeight() { if (labLoad.kg <= 0) return; for (Seg* s : segs) if (s->is(labLoad.seg)) loadSeg(s, labLoad.at, {0, -labLoad.kg * G, 0}, labLoad.kg); }
static std::string probe(std::istringstream& is) {
  std::string what; is >> what; if (what == "passes") return gfxPasses(); if (what == "light") return gfxLight();
  char b[512] = "{}"; double x = 0, y = 0, z = 0; auto xyz = [&] { is >> x >> y >> z; };
  if (what == "wind") { xyz(); const V w = windAt({x, y < -900 ? H(x, z) + 1.5 : y, z}); snprintf(b, sizeof b, "{\"x\":%.5f,\"y\":%.5f,\"z\":%.5f,\"open\":%.5f,\"shelter\":%.5f,"
    "\"bx\":%.4f,\"bz\":%.4f,\"rise\":%.4f,\"slopes\":%.4f}",
    w.x, w.y, w.z, hypot(WX.windX, WX.windZ), shelterAt({x, y < -900 ? H(x, z) + 1.5 : y, z}), WX.breezeX, WX.breezeZ, WX.rise, WX.slopes); }
  else if (what == "clime") { is >> x >> z; const Clime c = climeAt(x, z); std::string w; for (double v : c.w) { char q[24]; snprintf(q, 24, "%s%.5f", w.empty() ? "" : ",", v);
    w += q; }
    const K wk = waterInfo(x, z).kind; const char* water = wk == K::River ? "river" : wk == K::Lake ? "lake" : wk == K::Ocean ? "sea" : "none";
    snprintf(b, sizeof b, "{\"h\":%.3f,\"mean\":%.4f,\"swing\":%.4f,\"wet\":%.4f,\"snow\":%.4f,\"bio\":\"%s\",\"season\":\"%s\",\"cover\":%.4f,\"grass\":%.4f,"
      "\"water\":\"%s\",\"w\":[%s]}", H(x, z), c.mean, c.swing, c.wet, snowCover(c), bioName(c.main()), seasonName(c), treeCover(x, z, c),
      grassiness(x, z, H(x, z), 1), water, w.c_str()); }
  else if (what == "moon") snprintf(b, sizeof b, "{\"lit\":%.5f,\"alt\":%.4f,\"sun\":%.4f,\"age\":%.4f}", TOD.moonLit, asin(TOD.moonDir.y) / D2R,
    acos(clamp(TOD.moonDir.dot(TOD.sunDir), -1, 1)) / D2R, YEAR.moonAge());
  else if (what == "seg") { std::string n; is >> n; for (Seg* s : segs) if (s->is(n)) { const Bough* o = s->bough >= 0 ? &TIMBERS[s->timber]->boughs[s->bough] : nullptr;
    snprintf(b, sizeof b, "{\"ax\":%.5f,\"ay\":%.5f,\"az\":%.5f,\"bx\":%.5f,\"by\":%.5f,\"bz\":%.5f,\"r\":%.4f,\"len\":%.4f,\"k\":%.4f,\"d\":%.6f,\"gone\":%s}", s->a.x, s->a.y,
    s->a.z, s->b.x, s->b.y, s->b.z, s->r, s->len, o ? o->k : 0, o ? o->d.y : 0, s->gone ? "true" : "false"); break; } }
  else if (what == "vine") { size_t k = 0; is >> k; if (k < VINES.size()) { const Seg* s = VINES[k]; const V tip = s->line->rope.empty() ? s->a : s->line->rope.back();
    snprintf(b, sizeof b, "{\"n\":%d,\"x\":%.4f,\"y\":%.4f,\"z\":%.4f,\"tx\":%.5f,\"ty\":%.5f,\"tz\":%.5f,\"mx\":%.4f,\"my\":%.4f,\"mz\":%.4f,\"len\":%.4f,\"r\":%.5f}",
      (int)VINES.size(), s->line->top.x, s->line->top.y, s->line->top.z, tip.x, tip.y, tip.z, s->c().x, s->c().y, s->c().z, s->len, s->r); } }
  else if (what == "cave") { int k; is >> k; if (k < (int)CAVES.size()) { const Cave& c = CAVES[k]; const CaveNode& d = c.nodes[std::min<size_t>(c.nodes.size() - 1, 6)];
    snprintf(b, sizeof b, "{\"n\":%d,\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"ix\":%.4f,\"iz\":%.4f,\"dx\":%.3f,\"dy\":%.3f,\"dz\":%.3f,\"shade\":%.4f,\"water\":%.3f,\"gems\":%d,\"art\":%d,\"depth\":%.2f}", (int)CAVES.size(), c.mouth.x, c.mouth.y, c.mouth.z, c.in.x, c.in.z, d.p.x, d.p.y, d.p.z, caveShade(d.p), c.waterY, (int)c.gems.size(), (int)c.art.size(), d.depth); } }
  else if (what == "art" || what == "gem") { int k; is >> k; int seen = 0; for (auto& c : CAVES) for (auto& s : what == "art" ? c.art : c.gems) if (seen++ == k) {
    snprintf(b, sizeof b, "{\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"nx\":%.3f,\"ny\":%.3f,\"nz\":%.3f,\"cave\":%d}", s.p.x, s.p.y, s.p.z, s.n.x, s.n.y, s.n.z, c.id); } }
  else if (what == "beast") { int k; is >> k; for (size_t i = PRED.size(); i--;) if (auto& c = PRED[i]; (int)c.kind == k) {
    snprintf(b, sizeof b, "{\"x\":%.4f,\"y\":%.4f,\"z\":%.4f,\"health\":%.3f,\"state\":%d,\"on\":%s,\"swim\":%s,\"aware\":%.4f,\"speed\":%.3f,\"floor\":%.3f}", c.p.x, c.p.y,
    c.p.z, c.health, (int)c.state, c.on ? "true" : "false", c.swimming ? "true" : "false", c.aware, c.v.length(), H(c.p.x, c.p.z)); break; } }
  else if (what == "scent") { xyz(); snprintf(b, sizeof b, "{\"ml\":%.9g}", bloodScent({x, y, z})); } else if (what == "drop") { is >> x;
    snprintf(b, sizeof b, "{\"v\":%.5f}", fallSpeed(x)); }
  else if (what == "bird" || what == "bug") { int k = -1; is >> k; return what == "bird" ? birdJson(k) : bugJson(k); }   /* every living one of a kind (-1: all) */
  else if (what == "gfx") { double top[5]{}; UINT idx[5]{}; for (auto& [g, t] : gfxTris) { double v = t; UINT c = g->count; for (int k = 0; k < 5; k++) if (v > top[k]) {
    std::swap(v, top[k]); std::swap(c, idx[k]); } } snprintf(b, sizeof b, "{\"draws\":%d,\"mtris\":%.2f,\"top\":[%.2f,%u,%.2f,%u,%.2f,%u,%.2f,%u,%.2f,%u]}", gfxCount.draws,
    gfxCount.tris / 1e6, top[0] / 1e6, idx[0] / 3, top[1] / 1e6, idx[1] / 3, top[2] / 1e6, idx[2] / 3, top[3] / 1e6, idx[3] / 3, top[4] / 1e6, idx[4] / 3); }
  else if (what == "bush") { double bd = 1e9; for (auto& q : BUSHES) { const double d = q.p.distanceTo(P.x); if (q.r > 0.9 && q.kind < 2 && d < bd) { bd = d;
    snprintf(b, sizeof b, "{\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"r\":%.3f}", q.p.x, q.p.y, q.p.z, q.r); } } }
  else if (what == "resources") {   // what the program costs the machine: processor seconds so far, memory, video memory
    FILETIME c, e, k, u; GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u); PROCESS_MEMORY_COUNTERS_EX m{sizeof m};
    K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&m, sizeof m); auto secs = [](const FILETIME& f) {
      return ((uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime) / 1e7; };
    HEAP_SUMMARY hs{sizeof hs}; HeapSummary(GetProcessHeap(), 0, &hs);   // heap: what the game's own code has allocated; ram: everything committed, drivers included
    snprintf(b, sizeof b, "{\"cpu\":%.3f,\"ram\":%.1f,\"set\":%.1f,\"heap\":%.1f,\"vram\":%.1f,\"waiting\":%d}", secs(k) + secs(u),
      m.PrivateUsage / 1048576.0, m.WorkingSetSize / 1048576.0,
      hs.cbAllocated / 1048576.0, gfxVideoMemoryMB(), gfxMostWaiting); }
  else if (what == "wood") { size_t live = 0, puffs = 0, ps = 0, pp = 0, vines = 0; for (Seg* s : segs) { live += s != nullptr; vines += s && s->kind == K::Vine; }
    for (Chunk* c : NEARBY) puffs += c->puffs.capacity(); for (int s = 0; s < (int)Sp::N; s++) for (int v = 0; v < 6; v++) { ps += protoOf((Sp)s, v).segs.capacity();
      pp += protoOf((Sp)s, v).puffs.capacity(); }   /* how many of each piece of the forest main memory holds, and the bytes of one */
    snprintf(b, sizeof b, "{\"tiles\":%d,\"segs\":%zu,\"live\":%zu,\"vines\":%zu,\"segB\":%zu,\"chunks\":%zu,\"puffs\":%zu,\"puffB\":%zu,\"protoSegs\":%zu,\"protoSegB\":%zu,"
      "\"protoPuffs\":%zu,\"protoPuffB\":%zu,\"trees\":%zu}", landTiles(), segs.size(), live, vines, sizeof(Seg), NEARBY.size(), puffs, sizeof(Puff), ps, sizeof(ProtoSeg), pp,
      sizeof(ProtoPuff), isleTrees().capacity() * sizeof(TreeAt)); }
  else if (what == "held") snprintf(b, sizeof b, "%s", gfxHeld().c_str());
  else if (what == "cost") { const double n = std::max(1.0, (double)frameMs.size()); snprintf(b, sizeof b, "{\"sim\":%.2f,\"wild\":%.2f,\"draw\":%.2f}", costMs[0] / n,
    costMs[1] / n, costMs[2] / n); costMs[0] = costMs[1] = costMs[2] = 0; }
  else if (what == "frames") { std::vector<float> f = frameMs; frameMs.clear(); std::sort(f.begin(), f.end()); const size_t n = f.size(); double s = 0; for (float v : f) s += v;
    if (n) snprintf(b, sizeof b, "{\"n\":%d,\"mean\":%.2f,\"p95\":%.2f,\"p99\":%.2f,\"max\":%.2f}", (int)n, s / n, f[n * 95 / 100], f[n * 99 / 100], f[n - 1]); }
  else if (what == "eye") snprintf(b, sizeof b, "{\"inside\":%.4f,\"near\":%.4f,\"nearMin\":%.4f,\"limbs\":%.4f,\"twist\":%.4f}",
    eyeInBody, P.eyeNear, P.eyeNearMin, limbOverlap, P.twist); else if (what == "ripple") { is >> x >> z; snprintf(b, sizeof b, "{\"h\":%.6f}", rippleAt(x, z)); }
  else if (what == "heat") { xyz(); const HeatAt q = heatAt({x, y < -900 ? std::max(H(x, z), waterInfo(x, z).y) + y + 902 : y, z});
    snprintf(b, sizeof b,   /* x y z: all that is known of the heat there */
    "{\"open\":%.4f,\"air\":%.4f,\"ground\":%.4f,\"water\":%.4f,\"vapour\":%.2f,\"damp\":%.4f,\"dew\":%.3f,\"pressure\":%.1f,"
    "\"rho\":%.6f,\"mu\":%.4g,\"mist\":%.4f,\"sun\":%.2f,\"shade\":%.4f,\"core\":%.5f}",
    q.open, q.air, q.ground, q.water, q.vapour, q.damp, q.dew, q.pressure, q.rho, q.mu, q.mist, q.sun, q.shade, P.core); }
  else if (what == "water") { is >> x >> z; Water w; waterInfo(x, z, w); waterAt({x, w.y, z}, w); V f; flowAt(x, z, f);   /* the moving surface at a point */
    if (w.y < -1e8) snprintf(b, sizeof b, "{}");
      else snprintf(b, sizeof b, "{\"y\":%.5f,\"sx\":%.5f,\"sz\":%.5f,\"u\":%.4f,\"v\":%.4f,\"vy\":%.4f,\"fu\":%.4f,\"fv\":%.4f,\"foam\":%.4f,\"kind\":%d,\"ground\":%.4f}", w.y,
      w.sx, w.sz, w.cur.x, w.cur.z, w.cur.y, f.x, f.z, foamAt(x, z), (int)w.kind, H(x, z)); }
  else if (what == "sea") snprintf(b, sizeof b, "{\"height\":%.5f,\"period\":%.4f,\"fetch\":%.1f,\"wind\":%.4f,\"swell\":%.4f,\"chop\":%.6f,\"fine\":%.6f,\"standing\":%.6f}",
    WATERS.height, WATERS.period, WATERS.fetch,
    WATERS.wind, WATERS.swellH, WATERS.varChop, WATERS.varFine, waterStanding());
  else if (what == "wave") { int k; is >> k; const SeaWave& q = k < SWELL ? WATERS.swell[k] : WATERS.chop[std::min(k - SWELL, CHOP - 1)];
    snprintf(b, sizeof b, "{\"kx\":%.6f,\"kz\":%.6f,\"k\":%.6f,\"a\":%.6f}", q.kx, q.kz, q.k, q.a); }
  else if (what == "river") { is >> x >> z; ReachHit q;   /* a stream of the mainland here, and what its shape says */
    if (!streamQuery(x, z, q, 0.6)) snprintf(b, sizeof b, "{}"); else { const Water w = waterInfo(x, z);
      snprintf(b, sizeof b, "{\"y\":%.4f,\"d\":%.3f,\"w\":%.3f,\"slope\":%.6f,\"speed\":%.4f,\"depth\":%.3f}", q.y, q.d, q.w, q.slope, hypot(w.cur.x, w.cur.z), q.y - H(x, z)); } }
  else if (what == "reach") { int k = 0, i = 0; is >> k >> i; if (k >= (int)STREAMS.size() || i >= (int)STREAMS[k].size()) snprintf(b, sizeof b, "{}");
    else { const Reach& r = STREAMS[k][i];
    snprintf(b, sizeof b, "{\"n\":%d,\"x\":%.2f,\"y\":%.2f,\"z\":%.2f,\"dx\":%.3f,\"dz\":%.3f,\"w\":%.2f,\"fall\":%.3f}", (int)STREAMS[k].size(), (r.ax + r.bx) / 2,
      (r.ay + r.by) / 2, (r.az + r.bz) / 2, r.bx - r.ax, r.bz - r.az, (r.aw + r.bw) / 2, r.ay - r.by); } }
  else if (what == "float") { double s = 0; for (auto& c : COLL) s += c.sub * c.vol; snprintf(b, sizeof b, "{\"under\":%.5f}", s); }   /* how much of the body is under water */
  else if (what == "stir") { xyz(); stir({x, y, z}, -0.05, 0.25); }
  else if (what == "land") snprintf(b, sizeof b, "{\"x\":%.2f,\"z\":%.2f,\"fx\":%.2f,\"fz\":%.2f,\"rivers\":%d,\"lakes\":%d,\"caves\":%d,\"size\":%.0f}", landfall.x, landfall.z,
    barFrom.x, barFrom.z, (int)STREAMS.size(), (int)LAKES.size(), (int)CAVES.size(), LAND.size);
  else if (what == "body") snprintf(b, sizeof b,
    "{\"blood\":%.5f,\"bleed\":%.5f,\"legs\":%.4f,\"hidden\":%.3f,\"use\":[%.3f,%.3f,%.3f,%.3f,%.3f,%.3f],\"lost\":%d,\"ill\":[%.4f,%.4f,%.4f,%.4f]}", BODY.blood, BODY.bleeding(),
    BODY.legs(false), P.hidden, BODY.use[0], BODY.use[1], BODY.use[2], BODY.use[3], BODY.use[4], BODY.use[5], (int)(BODY.lost[2] + BODY.lost[3] + BODY.lost[4] + BODY.lost[5]),
    BODY.ill.infection, BODY.ill.parasites, BODY.ill.malaria, BODY.ill.chill);
  else if (what == "grass") { xyz(); int n[GRASS_FORMS + 1]; const bool ok = grassNear(x, z, y, n);   /* x r z: the plants of each growth form within r */
    snprintf(b, sizeof b, "{\"ok\":%d,\"turf\":%d,\"bunch\":%d,\"forest\":%d,\"wiry\":%d,\"sedge\":%d,\"cane\":%d,\"bulk\":%.2f}", ok, n[0], n[1], n[2], n[3], n[4], n[5],
      n[GRASS_FORMS] / 100.0); }
  else if (what == "hollow") { xyz(); Dip q; if (dipNear(x, z, y, q)) { const double r = q.a * 1.5, ox = q.x - q.s * r, oz = q.z + q.c * r;   /* x within z */
      auto say = [&](double ax, double az) { const double h = H(ax, az); const Clime c = climeAt(ax, az, h); char o[96];
        snprintf(o, 96, "{\"h\":%.2f,\"in\":%.2f,\"cover\":%.3f,\"grass\":%.3f}", h,
        hollowAt(ax, az), treeCover(ax, az, c), grassiness(ax, az, h, 1)); return std::string(o); };
      snprintf(b, sizeof b, "{\"x\":%.1f,\"z\":%.1f,\"a\":%.1f,\"b\":%.1f,\"deep\":%.2f,\"ox\":%.1f,\"oz\":%.1f,\"mid\":%s,\"out\":%s}", q.x, q.z, q.a, q.b, q.deep, ox, oz,
        say(q.x, q.z).c_str(), say(ox, oz).c_str()); } }
  else if (what == "ground") { xyz(); double w[4]; groundKind(x, z, w); const Soil s = soilOf(climeAt(x, z, H(x, z))); double here = 0, run = 0;   /* x 0 z */
    for (int k = 0; k < 4; k++) { here += w[k] * WX.pond[k] / PUDDLE_MM; run += w[k] * WX.flow[k]; }   /* the soil, how rain sorts it, what stands and what runs */
    snprintf(b, sizeof b, "{\"soil\":[%.3f,%.3f,%.3f],\"kind\":[%.3f,%.3f,%.3f,%.3f],\"pond\":[%.2f,%.2f,%.2f,%.2f],\"flow\":[%.1f,%.1f,%.1f,%.1f],\"here\":%.3f,"
      "\"run\":%.2f,\"wet\":%.3f,\"mmh\":%.1f}", s.c.r, s.c.g, s.c.b, w[0], w[1], w[2], w[3], WX.pond[0], WX.pond[1], WX.pond[2], WX.pond[3], WX.flow[0], WX.flow[1],
      WX.flow[2], WX.flow[3], here, run, WX.soaked, WX.rain * FULL_RAIN_MMH); }
  else if (what == "litter") { xyz(); int mud = 0; const int n = looseLitter(x, z, y, mud); snprintf(b, sizeof b, "{\"n\":%d,\"mud\":%d}", n, mud); }
  else if (what == "tree") { int k; is >> k; std::vector<const TreeAt*> v; for (Chunk* c : NEARBY) for (auto& t : c->trees) v.push_back(&t);   /* the k-th nearest tree */
    std::sort(v.begin(), v.end(), [](const TreeAt* a, const TreeAt* q) { return a->p.distanceTo(P.x) < q->p.distanceTo(P.x); });
    if (k < (int)v.size()) snprintf(b, sizeof b, "{\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"yaw\":%.3f,\"scale\":%.3f,\"sp\":\"%s\",\"variant\":%d,\"h\":%.2f,\"r\":%.3f}", v[k]->p.x,
      v[k]->p.y,
      v[k]->p.z, v[k]->yaw, v[k]->scale, SPECIES[(int)v[k]->sp].name, v[k]->variant, protoOf(v[k]->sp, v[k]->variant).h * v[k]->scale,
      protoOf(v[k]->sp, v[k]->variant).girth * v[k]->scale); }
  else if (what == "hold") { std::string s = "["; for (auto& g : P.grips) { char q[120]; if (!g) snprintf(q, 120, "null"); else snprintf(q, 120,   /* what each limb holds */
    "{\"bough\":%d,\"r\":%.3f,\"vert\":%s,\"surf\":%s}",
    g->seg ? g->seg->bough : -1, g->seg ? g->seg->r : 0, g->seg && g->seg->vert ? "true" : "false", g->surf ? "true" : "false");
    s += (s.size() > 1 ? "," : "") + std::string(q); } snprintf(b, sizeof b, "%s]", s.c_str()); }
  else if (what == "climb") { double a = 0, off = 0; int id = -1; Seg* s = P.clingOn; if (!s) for (auto& q : P.grips) if (!s && q && q->seg && q->seg->vert) s = q->seg;
    if (s) { V at; segPt(s, segT(P.x, s), at); const V q = P.x.clone().sub(at);   /* where on the wood */
    a = atan2(q.x, q.z) / D2R; off = q.length(); id = s->id; } snprintf(b, sizeof b, "{\"a\":%.2f,\"off\":%.3f,\"seg\":%d}", a, off, id); }
  else if (what == "lake") { int k; is >> k; if (k < (int)LAKES.size()) snprintf(b, sizeof b, "{\"y\":%.3f,\"x\":%.2f,\"z\":%.2f,\"area\":%.0f}", LAKES[k].y,
    (LAKES[k].x0 + LAKES[k].x1) / 2, (LAKES[k].z0 + LAKES[k].z1) / 2, LAKES[k].area); }
  else if (what == "find") { std::string n; is >> n; const Clime* best = nullptr; static Clime c; double bd = 1e9, bx = 0, bz = 0; for (double q = LAND.x0 + 300;
    q < LAND.x0 + LAND.size - 300; q += 150) for (double w = LAND.z0 + 300; w < LAND.z0 + LAND.size - 300; w += 150) { const double h = H(q, w);
    if (h < 4 || waterInfo(q, w).y > h) continue; c = climeAt(q, w, h); std::string m = bioName(c.main()); m.erase(std::remove(m.begin(), m.end(), ' '), m.end());
    const double d = hypot(q - landfall.x, w - landfall.z); if (m == n && c.w[(int)c.main()] > 0.75 && d < bd) { bd = d; bx = q; bz = w; best = &c; } }
    if (best) snprintf(b, sizeof b, "{\"x\":%.1f,\"z\":%.1f,\"h\":%.1f,\"away\":%.0f}", bx, bz, H(bx, bz), bd); }
  return b;
}

// ================================================================= --drive: lock-step automation over stdin / stdout for the TypeScript bots
// One effect on its own, for the listening tools (npm run hear): a is its strength or size, b the material it is made on (a K) or where it comes from.
static void playNamed(const std::string& n, double a, double b) {
  const K k = (K)(int)b; static const std::map<std::string, std::function<void(double, double, K)>> M = {
    {"rustle", [](double a, double, K) { AU.rustle(a); }}, {"snap", [](double a, double, K) { AU.snap(a); }}, {"grip", [](double a, double, K k) { AU.grip(k, a); }},
    {"release", [](double, double, K) { AU.release(); }}, {"step", [](double a, double, K k) { AU.step(k, a, 0); }}, {"whoosh", [](double a, double, K) { AU.whoosh(a); }},
    {"creak", [](double a, double, K) { AU.creak(a, 1, 0.6); }}, {"hup", [](double, double, K) { AU.hup(); }}, {"call", [](double, double, K) { AU.call(); }},
    {"chatter", [](double, double, K) { AU.chatter(); }}, {"paddle", [](double a, double, K) { AU.paddle(a > 1.5); }}, {"bubble", [](double, double, K) { AU.bubble(); }},
    {"gasp", [](double, double, K) { AU.gasp(); }}, {"pick", [](double, double, K k) { AU.pick(k); }}, {"throw", [](double, double, K) { AU.throwS(); }},
    {"flutter", [](double, double b, K) { AU.flutter(b); }}, {"heartbeat", [](double, double, K) { AU.heartbeat(); }}, {"thunder", [](double, double, K) { AU.thunder(); }},
    {"frog", [](double, double b, K) { AU.frog(b); }}, {"leap", [](double, double, K) { AU.leap(); }}, {"crack", [](double, double, K) { AU.crack(); }},
    {"breakNut", [](double, double, K) { AU.breakNut(); }}, {"thud", [](double a, double, K) { AU.thud(a); }}, {"splash", [](double a, double, K) { AU.splash(a); }},
    {"eat", [](double, double, K) { AU.eat(); }}, {"drink", [](double, double, K) { AU.drink(); }}, {"slip", [](double, double, K) { AU.slip(); }},
    {"hurt", [](double, double, K) { AU.hurt(); }}, {"growl", [](double, double, K) { AU.growl(); }}, {"screech", [](double, double, K) { AU.screech(); }},
    {"croc", [](double, double, K) { AU.croc(); }}, {"banana", [](double, double, K) { AU.banana(); }}, {"ring", [](double, double, K) { AU.ring(); }},
    {"ui", [](double, double, K) { AU.ui(); }}, {"sel", [](double, double, K) { AU.sel(); }}, {"land", [](double a, double, K k) { AU.land(a, k); }},
    {"win", [](double, double, K) { AU.win(); }}, {"fail", [](double, double, K) { AU.fail(); }}, {"birdAlarm", [](double, double, K) { AU.birdAlarm(); }},
    {"buzz", [](double a, double, K) { AU.buzz(a); }}, {"drip", [](double a, double, K) { AU.drip(camPos, a > 1.5); }}};
  if (auto it = M.find(n); it != M.end()) it->second(a, b, k);
}
static int driveLoop() {
  static const char* KN[] = {"W", "A", "S", "D", "Q", "E", "Z", "C", "F", "X", "R", "T", "V", "P", "Space", "Shift", "Up", "Down", "Left", "Right", "[", "]", "-", "=", "Enter",
    "Esc", "Back", "MouseL", "MouseR", "Tab", "Ctrl"}; std::string line; HANDLE hi = GetStdHandle(STD_INPUT_HANDLE), ho = GetStdHandle(STD_OUTPUT_HANDLE); std::string buf;
    auto say = [&](std::string s) { s += "\n"; DWORD n; WriteFile(ho, s.data(), (DWORD)s.size(), &n, nullptr); }; say("{\"ready\":true}"); const double dt = 1.0 / 60;
  while (!quitRequested) {
    size_t e; while ((e = buf.find('\n')) == std::string::npos) { char b[4096]; DWORD n = 0; if (!ReadFile(hi, b, sizeof b, &n, nullptr) || !n) return 0;
      buf.append(b, n); } line = buf.substr(0, e); buf.erase(0, e + 1); std::istringstream is(line); std::string c; is >> c;
      MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
    // Player commands are what a person could do. Everything else is lab work: refused with --player, recorded without it.
    static const std::vector<std::string> PLAYER = {"step", "key", "mouse", "shot", "present", "pointer", "wheel", "quit", "draw", "grab", "catchup", "hear"};
    static std::vector<float> heard; static bool hearing = false;   /* what the game sounded like, 800 samples for every frame stepped */
    if (std::find(PLAYER.begin(), PLAYER.end(), c) == PLAYER.end()) {
      if (DRIVE.playerOnly) { DRIVE.blocked++; continue; }
      if (std::find(DRIVE.lab.begin(), DRIVE.lab.end(), c) == DRIVE.lab.end()) DRIVE.lab.push_back(c);
    }
    if (c == "key") DRIVE.keys++; else if (c == "mouse") DRIVE.mouse++;
    if (c == "pointer") { std::string k; double x, y; is >> k >> x >> y; if (screenName != "game") uiPointer(k == "down" ? Ptr::Down : k == "up" ? Ptr::Up : Ptr::Move, x, y); }
    else if (c == "wheel") { double x, y, n; is >> x >> y >> n; uiWheel(x, y, n); }
    else if (c == "step") { int n = 1; is >> n; for (int i = 0; i < n && !quitRequested; i++) { frame(dt); if (drawAll) gfxPace();
        DRIVE.frames++; if (hearing) AU.render(800, heard);
      } say(snapshotJson(fps));
      } else if (c == "key") { std::string k; int d; is >> k >> d; for (int i = 0; i < K_COUNT; i++) if (k == KN[i]) keyEvent(i, d != 0); } else if (c == "mouse") {
      double x, y; is >> x >> y; mdx += x; mdy += y; } else if (c == "start") { std::string id; is >> id; startMission(id); } else if (c == "screen") { std::string id;
      is >> id; showScreen(id); } else if (c == "focus") { is >> focusI; } else if (c == "brief") { std::string id; is >> id; doAct(id); }
    else if (c == "seed") { uint64_t s; is >> s; rndSeed(s); } else if (c == "set") { std::string k, v; is >> k >> v; if (k == "quality") { S.quality = v;
      gfxQuality(qualityIndex()); } else if (k == "hour") { TOD.h = atof(v.c_str()); game.fixedH = TOD.h; } else if (k == "time") { TOD.h = atof(v.c_str());
      } else if (k == "rain") { WX.active = true; WX.storm = atof(v.c_str()); WX.left = 300; WX.soaked = WX.storm; TOD.cover = WX.storm > 0 ? 0.95 : 0.3; }
        else if (k == "wind") windScale = atof(v.c_str()); else if (k == "day") YEAR.day = atof(v.c_str()); else if (k == "health") SV.health = atof(v.c_str());
      else if (k == "stam") P.stam = atof(v.c_str()); else if (k == "clock") clockT = atof(v.c_str()); else if (k == "oxy") P.oxy = atof(v.c_str());
        else if (k == "food") SV.food = atof(v.c_str());
      } else if (c == "specimen") { int k = -1, o = 0; V p; double yaw = 0, ph = 0; is >> k >> p.x >> p.y >> p.z >> yaw >> o >> ph;
        /* one bird or insect held in a pose, to look at */
      if (p.y < -900) p.y = H(p.x, p.z) - p.y - 900; specimen(k, p, yaw * PI / 180, o, ph);
      } else if (c == "cam") { std::string a; is >> a; if (a == "off") freeCam = false; else { freeCam = true; fcPos.x = atof(a.c_str());
      is >> fcPos.y >> fcPos.z >> fcYaw >> fcPitch >> fcFov; fcYaw *= D2R; fcPitch *= D2R; if (fcFov <= 0) fcFov = P.fov;   /* 0: the monkey's own field of view */
      if (fcPos.y <= -900) fcPos.y = std::max(H(fcPos.x, fcPos.z), 0.0) - 900 - fcPos.y; }   /* -900 - h: h metres above the ground or the sea */
      } else if (c == "tree") {   // stand at the foot of the i-th trunk, on the given side (degrees)
      int i; double a; is >> i >> a; std::vector<Seg*> t; for (Seg* s : segs) if (s->kind == K::Trunk && !s->prev && s->next) t.push_back(s); Seg* s = t[i % t.size()]; a *= D2R;
        const double d = s->r + 0.55, x = s->a.x + sin(a) * d, z = s->a.z + cos(a) * d;
      spawn({x, H(x, z) + 0.4, z}, a, 0); DRIVE.tree = s->next->b;
    } else if (c == "teleport") { double x, y, z, yw; is >> x >> y >> z >> yw; growForest({x, 0, z}, true); spawn({x, y < -900 ? H(x, z) + 0.4 : y, z}, yw * D2R, 0); }
    else if (c == "beast") { int k; double x, y, z, yaw; is >> k >> x >> y >> z; Creature* b = addBeast((Beast)k, {x, y < -900 ? H(x, z) : y, z}); if (is >> yaw) b->yaw = yaw; }
    else if (c == "wound") { int k, p; double f; is >> k >> p >> f; wound((Hurt)k, f, (Part)p, "a test"); } else if (c == "ill") {
      is >> BODY.ill.infection >> BODY.ill.parasites >> BODY.ill.malaria >> BODY.ill.chill; } else if (c == "treat") { int k; is >> k; treat(k); }
    else if (c == "blood") { double x, y, z, m; is >> x >> y >> z >> m; bleedInto({x, y, z}, m); } else if (c == "push") { std::string n; double at, kg; is >> n >> at >> kg;
      labLoad = {n, at, kg}; }
    else if (c == "sound") { std::string n; double a = 1, b = 0; is >> n >> a >> b; playNamed(n, a, b); } else if (c == "probe") say(probe(is));
      else if (c == "settle") { const V at = screenName == "game" && !freeCam ? P.x : camPos; growForest(at, true); settleWild(at); }
    else if (c == "shot") { std::string p; std::getline(is, p); while (!p.empty() && p[0] == ' ') p.erase(0, 1); if (!DRIVE.playerOnly) settleWild(camPos); drawOne = true;
      for (int k = 0, n = gfxSettle(); k < n; k++) frame(1e-6); drawOne = false; int w, h;
      auto px = gfxReadback(w, h);
      std::wstring wp(p.begin(), p.end()); say(savePng(wp, w, h, px) ? "{\"ok\":true}" : "{\"ok\":false}"); } else if (c == "bench") { int n; is >> n; double t0 = nowS();
      drawOne = true; for (int i = 0; i < n; i++) { frame(dt); gfxPresent(false); } drawOne = false; double el = nowS() - t0; char b[96];
      snprintf(b, 96, "{\"fps\":%.1f,\"ms\":%.3f}", n / el, el / n * 1000); say(b); } else if (c == "present") gfxPresent(false); else if (c == "quit") return 0;
    // None of these five changes anything the game reads (lab.test.ts proves it): they only decide what is shown, saved or heard of it.
    else if (c == "morph") { int on = 1; is >> on; gfxMorph = on != 0; }
    else if (c == "draw") { int on = 1; is >> on; drawAll = on != 0; drawSettled = on >= 2; wildAllDetail(on >= 3); gfxFinest = on >= 3; }
    else if (c == "catchup") settleWild(camPos);
        /* the background work real time would have done by now */
    else if (c == "grab") {   // the picture exactly as it was last drawn, with no extra frame: a .png, or raw (width, height, then RGB) shrunk by a whole number
      int div = 1; std::string p; is >> div; std::getline(is, p); while (!p.empty() && p[0] == ' ') p.erase(0, 1); int w, h; auto px = gfxReadback(w, h);
      std::wstring wp(p.begin(), p.end()); bool ok = false; div = std::max(1, div); if (p.size() > 4 && p.substr(p.size() - 4) == ".png") ok = savePng(wp, w, h, px); else {
        const uint32_t sw = w / div, sh = h / div; std::vector<uint8_t> o(sw * sh * 3); for (uint32_t y = 0; y < sh; y++) for (uint32_t x = 0; x < sw; x++) for (int k = 0; k < 3;
          k++) {
          uint32_t s = 0; for (int j = 0; j < div; j++) for (int i = 0; i < div; i++) s += px[((y * div + j) * (size_t)w + x * div + i) * 4 + k];
          o[(y * sw + x) * 3 + k] = (uint8_t)(s / (div * div)); }
        std::ofstream f(wp.c_str(), std::ios::binary); f.write((const char*)&sw, 4); f.write((const char*)&sh, 4); f.write((const char*)o.data(), o.size()); ok = f.good(); }
      char b[96]; snprintf(b, 96, "{\"ok\":%s,\"w\":%d,\"h\":%d,\"dpr\":%.3f}", ok ? "true" : "false", w, h, gfxDpr); say(b);
    } else if (c == "hear") {   // start listening, or save what was heard since as a 16-bit stereo .wav
      std::string p; std::getline(is, p); while (!p.empty() && p[0] == ' ') p.erase(0, 1);
      if (p == "start") { AU.offline(); AU.volume(S.vol); heard.clear(); hearing = true; } else { std::vector<int16_t> pcm(heard.size());
        for (size_t i = 0; i < heard.size(); i++) pcm[i] = (int16_t)lround(clamp(heard[i], -1, 1) * 32767); const uint32_t bytes = (uint32_t)(pcm.size() * 2);
        const uint32_t head[11] = {0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00020001, 48000, 48000 * 4, 0x00100004, 0x61746164, bytes};
        std::ofstream f(std::wstring(p.begin(), p.end()).c_str(), std::ios::binary); f.write((const char*)head, sizeof head); f.write((const char*)pcm.data(), bytes);
        char b[96]; snprintf(b, 96, "{\"ok\":%s,\"seconds\":%.3f}", f.good() ? "true" : "false", heard.size() / 96000.0); say(b); heard.clear(); hearing = false; } }
  }
  return 0;
}

// ================================================================= --parity: dump the generated world and scripted physics runs for comparison with the original JavaScript
static int parity(const std::wstring& out) {
  std::ofstream o(out.c_str()); o.precision(15); buildTerrainGrid(); double hs = 0; for (float h : HG) hs += h; o << "terrain " << hs;
    for (int k = 0; k < (int)HG.size(); k += 23011) o << " " << HG[k]; o << "\n"; paintTextures(); o << "seed_textures " << rngSeed << "\n"; buildWorld();
    buildCanopyHash(); o << "seed_world " << rngSeed << "\ncounts " << segs.size() << " " << blobs.size() << " " << PALMS.size() << " " << BPLANTS.size() << " " << BOULDERS.size() << "\n"; double ss = 0, bs = 0; for (auto* s : segs) ss += s->a.x + s->a.y * 2 + s->a.z * 3 + s->b.x * 5 + s->b.y * 7 + s->b.z * 11 + s->r; for (auto& b : blobs) bs += b.p.x + b.p.y * 2 + b.p.z * 3 + b.r; o << "segsum " << ss << "\nblobsum " << bs << "\n"; buildSceneMeshes(); o << "seed_meshes " << rngSeed << "\n"; buildItems(); buildCreatures(); o << "seed_all " << rngSeed << "\n"; buildBody(); initGame();
  auto run = [&](const char* name, double secs, const std::function<void(double)>& in) { o << "run " << name; const int n = (int)(secs * 240); head = camPos = P.x;
    for (int i = 0; i < n; i++) { if (i % 4 == 0) { updateGaze(INP.yawD, INP.pitD, 0, false, 1.0 / 60); head = camPos; } INP.jump = false; in(i / 240.0); step(H_STEP);
    gameTime += H_STEP; if (i % 4 == 3) { updateVines(1.0 / 60); updateCamera(1.0 / 60); } if (i % 30 == 29) o << " " << P.x.x << " " << P.x.y << " " << P.x.z; }
    o << " " << modeName(P.mode) << "\n"; INP = Input{}; }; auto once = [](double t, double at) { return t >= at && t < at + 0.004; };
  S = Settings{}; gameTime = 0; MISSIONS["training"].spawn(); run("walk_jump", 3, [&](double t) { INP.ly = 1; INP.sprint = t > 1; INP.jump = once(t, 2); });
    MISSIONS["canopy"].spawn(); run("bar_swing", 4, [&](double) { INP.hold[0] = INP.hold[1] = true; INP.ly = 1; }); MISSIONS["canopy"].spawn();
    run("shimmy", 3, [&](double) { INP.hold[0] = INP.hold[1] = true; INP.ly = 1; INP.sprint = INP.brach = true; });
  MISSIONS["vines"].spawn(); run("vine_leap", 4, [&](double t) { INP.hold[0] = INP.hold[1] = true; INP.ly = 1; INP.jump = once(t, 2.5); });
    spawn({0, H(0, -5) + 0.5, -5.0}, 0, 0.9); run("trunk_climb", 4, [&](double t) { for (bool& h : INP.hold) h = true; INP.ly = t > 0.5; });
    spawn({POND.x, POND_Y - 0.1, POND.z}, 1, -0.6); run("swim_dive", 4, [&](double) { INP.ly = 1; }); spawn({JS.rock.x, JS.rock.y + 3, JS.rock.z}, 0.5, 0);
    run("boulder_drop", 3, [&](double) { INP.lx = 0.5; }); return 0;
}

static LONG WINAPI onCrash(EXCEPTION_POINTERS* e) { logf("CRASH 0x%08X at %p (module base %p)", (unsigned)e->ExceptionRecord->ExceptionCode,
    e->ExceptionRecord->ExceptionAddress, (void*)GetModuleHandleW(nullptr)); return EXCEPTION_EXECUTE_HANDLER; }
static int fatal(const std::string& m) { logf("FATAL %s", m.c_str()); ClipCursor(nullptr);
  if (!driven) MessageBoxA(hwnd, ("Uncivilized had to stop.\n\n" + m + "\n\nDetails are in %LOCALAPPDATA%\\Uncivilized\\game.log").c_str(), "Uncivilized",
    MB_ICONERROR); return 1; }

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
  SetUnhandledExceptionFilter(onCrash); SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    int ac = 0; LPWSTR* av = CommandLineToArgvW(GetCommandLineW(), &ac); std::wstring mode, out, startId; int w = 0, h = 0;
  for (int i = 1; i < ac; i++) { std::wstring a = av[i]; auto nxt = [&] { return i + 1 < ac ? std::wstring(av[++i]) : std::wstring(); };
    if (a == L"--drive" || a == L"--parity" || a == L"--export-assets") { mode = a; if (a != L"--drive") out = nxt();
    } else if (a == L"--size") swscanf_s(nxt().c_str(), L"%dx%d", &w,
      &h); else if (a == L"--data") dataDir = nxt(); else if (a == L"--start") startId = nxt(); else if (a == L"--player") DRIVE.playerOnly = true;
        else if (a == L"--seed") rndSeed(_wcstoui64(nxt().c_str(), nullptr, 10)); else if (a == L"--fault") { std::wstring f = nxt();
        if (!setFault(std::string(f.begin(), f.end()))) return 4; } else if (a == L"--window") w = w ? w : -1; else if (a == L"--undrawn") drawAll = false;
          } driven = mode == L"--drive";
  loadSettings(); loadProgress();
  if (mode == L"--export-assets") { bool ok = exportFonts(out + L"\\fonts") && exportIcon(out + L"\\icon.ico"); return ok ? 0 : 2; } if (mode == L"--parity") return parity(out);
  HANDLE mtx = nullptr; if (!driven) { mtx = CreateMutexW(nullptr, TRUE, L"UncivilizedGame"); if (GetLastError() == ERROR_ALREADY_EXISTS) {
    if (HWND o = FindWindowW(L"UncivilizedWindow", nullptr)) { ShowWindow(o, SW_RESTORE); SetForegroundWindow(o); } return 0; } }
  WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc = wndProc; wc.hInstance = inst; wc.lpszClassName = L"UncivilizedWindow"; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP)); wc.hbrBackground = CreateSolidBrush(RGB(7, 16, 10)); RegisterClassExW(&wc); int rc = 0;
  try {
    const DWORD style = driven ? WS_POPUP : WS_OVERLAPPEDWINDOW; MONITORINFO mi{sizeof mi}; GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &mi);
      const int mw = mi.rcWork.right - mi.rcWork.left, mh = mi.rcWork.bottom - mi.rcWork.top; if (w <= 0) { w = mw * 4 / 5; h = mh * 4 / 5; }
    hwnd = CreateWindowExW(0, wc.lpszClassName, L"Uncivilized", style, driven ? 0 : mi.rcWork.left + (mw - w) / 2, driven ? 0 : mi.rcWork.top + (mh - h) / 2, w, h,
        nullptr, nullptr, inst, nullptr); if (!hwnd) throw std::runtime_error("Could not create the window");
    if (!driven) {
      const BOOL dark = TRUE; DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark); RECT r; bool maxed = false;
      if (loadWindow(r, maxed)) { WINDOWPLACEMENT p{sizeof p}; p.rcNormalPosition = r; p.showCmd = SW_HIDE; SetWindowPlacement(hwnd, &p); }
      ShowWindow(hwnd, maxed ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL); if (S.fullscreen) applyFullscreen(true); SetForegroundWindow(hwnd); }
    RECT r; GetClientRect(hwnd, &r); setDpr(r.right, r.bottom); if (driven) gfxDpr = 1; gfxInit(hwnd, r.right, r.bottom, qualityIndex()); pendW = r.right;
      pendH = r.bottom; uiInit(); if (!driven) { AU.init(); AU.volume(S.vol); }
    RAWINPUTDEVICE rd{1, 2, 0, hwnd}; RegisterRawInputDevices(&rd, 1, sizeof rd); timeBeginPeriod(1); double t0 = nowS(), last = t0;
      std::thread boot([] { CoInitializeEx(nullptr, COINIT_MULTITHREADED); try { buildAll(); } catch (const std::exception& e) { bootErr = e.what(); } bootDone = true;
        CoUninitialize(); }); double prog = 0;
    auto pump = [&] { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
      if ((pendW != gfxW || pendH != gfxH) && pendW > 0 && pendH > 0) { gfxResize(pendW, pendH); if (!driven) setDpr(pendW, pendH); } };
    while (!bootDone || (!driven && nowS() - t0 < 1.6)) { pump(); double n = nowS(); prog += (bootProg - prog) * std::min(1.0, (n - last) * 5); last = n; if (!driven) {
      uiLoading(n - t0 + 0.4, prog); gfxPresent(true); } else Sleep(2); if (quitRequested && bootDone) break; } boot.join();
      if (!bootErr.empty()) throw std::runtime_error(bootErr);
    logf("world ready in %.2f s: %d segments, %d blobs, %d boulders", nowS() - t0, (int)segs.size(), (int)blobs.size(), (int)BOULDERS.size());
      spawn({0, H(0, 2) + 0.4, 2}, 0, 0); camPos = P.x; booted = true; showScreen("title"); PRESS.clear(); if (!startId.empty()) {
      std::string id(startId.begin(), startId.end()); if (id == "free" || id == "missions") doAct(id);
        else if (MISSIONS.count(id)) doAct(id == "training" || id == "skills" || id == "survival" ? id : "mission:" + id); }
    if (screenName == "title") titleCamera(0, 0);   // the loading screen stays until the ground and the trees are there: the first picture is the whole island
    if (drawAll && FAULT != Fault::BareStart) settleWild(camPos);
    DEVMODEW dm{}; dm.dmSize = sizeof dm; EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm); const double budget = dm.dmDisplayFrequency > 59 ? 42 : 30;
    if (driven) rc = driveLoop(); else { last = nowS(); while (!quitRequested) { pump(); if (IsIconic(hwnd)) { Sleep(50); last = nowS(); continue; } if (displayChanged) {
      displayChanged = false; applyFullscreen(S.fullscreen); } setCapture(focused && screenName == "game"); double n = nowS(), dt = std::min(0.1, n - last); last = n;
      fps += (1 / std::max(dt, 1e-3) - fps) * 0.05; frame(dt); bool vis = gfxPresent(S.vsync); adaptRes(dt, budget);
      if (!vis) Sleep(200); else if (!focused) Sleep(60); } }   // in the background the game is paused: a few frames a second keep the picture alive and leave the machine alone
  } catch (const std::exception& e) { rc = fatal(e.what()); }
  if (booted && !driven) saveWindow(); setCapture(false); ClipCursor(nullptr); rumble(0, 0, 0); if (booted) saveSettings(); AU.shutdown(); stopWild(); timeEndPeriod(1);
    if (hwnd) ShowWindow(hwnd, SW_HIDE); if (mtx) CloseHandle(mtx); TerminateProcess(GetCurrentProcess(), rc); return rc;
}
