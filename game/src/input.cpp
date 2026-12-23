// Keyboard, mouse and XInput gamepad, merged into one INP state; plus menu navigation and rumble.
#include "game.h"
#include "audio.h"
#include <xinput.h>
Dev lastDev = Dev::Kbm; bool keys[K_COUNT]; std::vector<int> PRESS; double mdx = 0, mdy = 0;
void keyEvent(int k, bool down) { if (k < 0 || k >= K_COUNT) return; if (down && !keys[k]) { PRESS.push_back(k); lastDev = Dev::Kbm; } keys[k] = down; }
void clearKeys() { memset(keys, 0, sizeof keys); INP.jump = false; PRESS.clear(); mdx = mdy = 0; }

// ---------------------------------------------------------------- gamepad
enum Btn { A_, B_, X_, Y_, LB, RB, LT, RT, VIEW, MENU, L3, R3, DU, DD_, DL, DR, NB };
static struct { bool on = false, b[NB]{}, p[NB]{}; double lx = 0, ly = 0, rx = 0, ry = 0; bool ed(int i) const { return b[i] && !p[i]; } } pad; static int padIdx = -1;
  static double padScan = 0, rumbleT = 0;
static struct XI { decltype(&XInputGetState) get = nullptr; decltype(&XInputSetState) set = nullptr; XI() {
  HMODULE m = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (m) { get = (decltype(get))GetProcAddress(m, "XInputGetState");
  set = (decltype(set))GetProcAddress(m, "XInputSetState"); } } } xi;
void pollPad() {
  memcpy(pad.p, pad.b, sizeof pad.b); if (!xi.get) return; XINPUT_STATE s{}; const double now = GetTickCount64() / 1000.0;
  // probing empty slots is slow, so only every 2 s
  if (padIdx < 0) { pad.on = false; memset(pad.b, 0, sizeof pad.b); if (now < padScan) return; padScan = now + 2; for (int i = 0; i < 4 && padIdx < 0;
    i++) if (xi.get(i, &s) == ERROR_SUCCESS) padIdx = i; if (padIdx < 0) return; }
  if (xi.get(padIdx, &s) != ERROR_SUCCESS) { padIdx = -1; pad.on = false; memset(pad.b, 0, sizeof pad.b); if (screenName == "game" && lastDev == Dev::Pad) openPause(); return; }
  auto& g = s.Gamepad; const WORD m[NB] = {XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, 0,
    0, XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB, XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN,
    XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT};
  for (int i = 0; i < NB; i++) pad.b[i] = (g.wButtons & m[i]) != 0; pad.b[LT] = g.bLeftTrigger > 89; pad.b[RT] = g.bRightTrigger > 89; auto dz = [](SHORT v) {
    double x = clamp(v / 32767.0, -1, 1); return fabs(x) < 0.16 ? 0.0 : sgn(x) * ((fabs(x) - 0.16) / 0.84); };
  pad.lx = dz(g.sThumbLX); pad.ly = dz(g.sThumbLY); pad.rx = dz(g.sThumbRX); pad.ry = dz(g.sThumbRY); pad.on = true; bool any = pad.lx || pad.ly || pad.rx || pad.ry;
    for (bool b : pad.b) any |= b; if (any) lastDev = Dev::Pad;
}
void rumble(double st, double wk, int ms) { if (!S.haptics || padIdx < 0 || lastDev != Dev::Pad || !xi.set) return;
  XINPUT_VIBRATION v{(WORD)(clamp(st, 0, 1) * 65535), (WORD)(clamp(wk, 0, 1) * 65535)}; xi.set(padIdx, &v); rumbleT = ms / 1000.0; }
void updateRumble(double dt) { if (rumbleT > 0 && (rumbleT -= dt) <= 0 && padIdx >= 0 && xi.set) { XINPUT_VIBRATION v{}; xi.set(padIdx, &v); } }

// ---------------------------------------------------------------- in-game input
static bool padSprint = false;
void gatherInput(double dt) {
  // a jump waits for the next step of the simulation, which clears it: on a fast screen some frames have none, and the press would be lost
  INP.release = INP.level = INP.use = INP.thro = INP.jumpHeld = false; INP.rollIn = 0; bool pause = false, duck = false;
  double mx = keys[K_D] - keys[K_A], my = keys[K_W] - keys[K_S]; const double lx = keys[K_RIGHT] - keys[K_LEFT], ly = keys[K_UP] - keys[K_DOWN];
    bool ex[4] = {keys[K_Q] || keys[K_MOUSEL], keys[K_E] || keys[K_MOUSER], keys[K_Z], keys[K_C]}, all = keys[K_F], edge[4]{}, allEdge = false;
  for (int k : PRESS) switch (k) {
    case K_Q: case K_MOUSEL: edge[0] = true; break; case K_E: case K_MOUSER: edge[1] = true; break; case K_Z: edge[2] = true; break; case K_C: edge[3] = true; break;
      case K_F: allEdge = true; break;
    case K_SPACE: INP.jump = true; break; case K_R: INP.use = true; break; case K_T: INP.thro = true; break;
      case K_CTRL: duck = true; break; case K_V: cycleReadout(); break; case K_P: case K_ESC: pause = true; break; }
  PRESS.clear(); if (keys[K_X]) INP.release = true; INP.sprint = INP.brach = keys[K_SHIFT]; INP.jumpHeld = keys[K_SPACE]; bool useDown = keys[K_R];
    INP.rollIn = keys[K_RBR] - keys[K_LBR];
  double yawD = -mdx * 0.0022 * S.sens, pitD = -mdy * 0.0022 * S.sens * (S.inv ? -1 : 1); mdx = mdy = 0; yawD -= lx * 2.3 * dt * S.sens; pitD += ly * 1.9 * dt * S.sens;
  if (pad.on) {
    auto cv = [](double v) { return sgn(v) * pow(fabs(v), 1.6); }; mx += pad.lx; my += pad.ly; yawD -= cv(pad.rx) * 3.1 * dt * S.sens;
      pitD += cv(pad.ry) * 2.4 * dt * S.sens * (S.inv ? -1 : 1);
    for (int i = 0; i < 4; i++) { ex[i] |= pad.b[LB + i]; if (pad.ed(LB + i)) edge[i] = true; } all |= pad.b[X_]; if (pad.ed(X_)) allEdge = true; if (pad.ed(A_)) INP.jump = true;
      if (pad.b[A_]) INP.jumpHeld = true; if (pad.b[B_]) INP.release = true;
    if (pad.ed(L3)) padSprint = !padSprint; if (padSprint) INP.sprint = INP.brach = true; if (hypot(pad.lx, pad.ly) < 0.2) padSprint = false; if (pad.ed(R3)) INP.level = true;
      if (pad.ed(Y_)) INP.use = true; if (pad.b[Y_]) useDown = true; if (pad.ed(DU)) duck = true;
      if (pad.ed(DD_)) INP.thro = true; INP.rollIn += pad.b[DR] - pad.b[DL]; if (pad.ed(MENU)) pause = true;
      if (pad.ed(VIEW)) cycleReadout();
  }
  INP.useHeld = useDown ? INP.useHeld + dt : 0; const double m = hypot(mx, my); if (m > 1) { mx /= m; my /= m; } INP.lx = mx; INP.ly = my;
  for (int i = 0; i < 2; i++) {   // a hand that holds something: its button drops it; an empty hand may pick something up
    if (!ex[i]) P.handLock[i] = false; if (!edge[i]) continue;
    if (P.held[i]) { releaseItem(i, false); edge[i] = false; P.tog[i] = false; continue; }
    const ItemCand ic = itemCand[i]; if (ic && (!P.cand[i] || ic.score < 1.4)) { pickUp(i, ic); P.handLock[i] = true; P.tog[i] = false; edge[i] = false; continue; }
    if (P.inWater && P.headDepth > -0.1 && !P.cand[i] && catchFish(i)) { P.handLock[i] = true; edge[i] = false; }
  }
  const bool toggle = S.gripMode == "toggle"; for (int i = 0; i < 4; i++) if (edge[i] || allEdge) { P.latch[i] = false; if (toggle) { P.tog[i] = allEdge ? true : !P.tog[i];
    if (!P.tog[i]) { P.grips[i].reset(); P.limbCd[i] = 0.2; } } }
  for (int i = 0; i < 4; i++) { const bool ep = !toggle && ex[i]; INP.hold[i] = ep || (!toggle && all) || P.tog[i] || P.latch[i]; INP.src[i] = ep; }
    if (INP.release || INP.jump) for (int i = 0; i < 4; i++) P.latch[i] = P.tog[i] = false;
  if (INP.use && !useItem(P.held[1] ? 1 : 0) && !P.held[0] && !P.held[1]) tryDrinkWater(); if (INP.thro) { if (P.held[1]) releaseItem(1, true);
    else if (P.held[0]) releaseItem(0, true); }
  if (duck && FAULT != Fault::NoCrouch) { P.crouched = !P.crouched; ev("crouch", P.crouched ? "down" : "up"); }
  INP.yawD = yawD; INP.pitD = pitD; if (game.tut) game.tut->yawAcc += fabs(yawD); if (pause) openPause();
}

// ---------------------------------------------------------------- menus
static void activate() { if (focusI >= 0 && focusI < (int)menuItems.size()) { AU.sel(); doAct(menuItems[focusI].id); } }
// nothing chosen: start at an end
static void nav(int d) { int n = (int)menuItems.size(); if (!n) return; focusI = focusI < 0 ? (d > 0 ? 0 : n - 1) : ((focusI + d) % n + n) % n; uiReveal(); AU.ui(); }
static void navX(int d) { if (focusI < 0 || focusI >= (int)menuItems.size()) return; const std::string id = menuItems[focusI].id; if (id.rfind("set:", 0) == 0) {
  adjustSetting(id.substr(4), d); AU.ui(); } else nav(d); }
void menuInput() {
  std::vector<int> pr; pr.swap(PRESS); const std::string at = screenName;
  for (int k : pr) { if (screenName != at) break; switch (k) { case K_UP: case K_W: nav(-1); break; case K_DOWN: case K_S: nav(1); break; case K_TAB: nav(keys[K_SHIFT] ? -1 : 1);
    break; case K_LEFT: case K_A: navX(-1); break;
    case K_RIGHT: case K_D: navX(1); break; case K_ENTER: case K_SPACE: activate(); break; case K_ESC: case K_BACK: goBack(); break; } }
  static double rep = 0; static int py = 0, px = 0; if (!pad.on || screenName != at) return; const double now = GetTickCount64() / 1000.0;
    int sy = pad.ly > 0.5 ? -1 : pad.ly < -0.5 ? 1 : 0, sx = pad.lx < -0.5 ? -1 : pad.lx > 0.5 ? 1 : 0;
  if (pad.ed(DU)) nav(-1); if (pad.ed(DD_)) nav(1); if (pad.ed(DL)) navX(-1); if (pad.ed(DR)) navX(1); if ((sy || sx) && now > rep) { if (sy) nav(sy); else navX(sx);
    rep = now + (py == sy && px == sx ? 0.14 : 0.32); } if (!sy && !sx) rep = 0; py = sy; px = sx;
  if (pad.ed(A_)) activate(); else if (pad.ed(B_)) goBack(); else if (pad.ed(MENU) && screenName == "pause") resumeGame();
}
