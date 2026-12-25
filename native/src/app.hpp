// The game program: startup and loading, input, the frame loop, sounds, controller effects and screens.
#pragma once
#include "audio.hpp"
#include "pad.hpp"
#include "settings.hpp"
#include "ui.hpp"
#include "updater.hpp"
#include "window.hpp"

enum Screen { S_LOADING, S_FIGHTER, S_MENU, S_MULTI, S_PLAY };
enum JobKind { JOB_BOOT, JOB_SOLO, JOB_HOME };

struct Notice { std::string text; double at; bool error; };
struct Args {
  std::wstring screenshot, scene, server, room, pass;  // the last three are for the online self-test
  bool join = false;
  int frames = 90, w = 0, h = 0;
  bool autotest = false, updated = false;
};

struct App {
  Window win;
  Gfx gfx;
  Renderer ren;
  UI ui;
  Audio audio;
  Pads pads;
  Updater updater;
  Online net;
  Game game;
  Settings set;
  PcInfo pc;
  Args args;

  int screen = S_LOADING, prevScreen = S_LOADING;
  bool showSettings = false, paused = false, showMap = false, quit = false;

  // loading
  std::thread job;
  std::atomic<bool> jobDone{true}, jobFailed{false};
  std::atomic<int> jobStage{0}, kitsDone{0};
  int jobKind = JOB_BOOT;
  double jobStart = 0, shownProgress = 0;
  bool rendererReady = false;

  // input
  PadState pad;
  uint32_t padPrev = 0, padHit = 0;
  double navRepeat = 0;
  int navHeldX = 0, navHeldY = 0;
  bool usingPad = false;
  Controls controls;

  // feedback
  std::vector<Notice> notices, killFeed;
  double hitAt = -1e9, shotAt = -1e9, hurtAt = -1e9, chestAt = -1e9, killAt = -1e9, bannerAt = -1e9, beatAt = 0;
  bool hitKill = false, hitHead = false;
  std::string banner;
  double rumStrong = 0, rumWeak = 0, rumUntil = 0;
  struct Step { double at, strong, weak, ms; };
  std::vector<Step> steps;
  float prevMats = 0;
  bool prevAir = false;
  double stormRumbleAt = 0;

  // assist
  double assistAt = 0, assistDiff = 0, assistW = 1, assistNeed = 0;
  bool assistHas = false;

  // map picture
  Com<ID3D11ShaderResourceView> mapTex;
  int mapTexVersion = -1;

  // menus
  std::string multiNote;
  std::wstring roomPass;
  bool readySent = false;

  double fps = 60, fpsFrames = 0, fpsSince = 0, slowSince = 0;
  double testJoined = 0, testFromX = 0, testFromY = 0, testFar = 0;
  int shownFrames = 0;
  double frameNow = 0;
  int qualityNow = 2;

  // ---------- setup ----------
  bool init(const Args &a);
  void run();
  void shutdown();
  void applyQuality() {
    qualityNow = set.quality < 0 ? pc.autoQuality() : set.quality;
    ren.q = qualityPreset(qualityNow);
    ren.q.renderScale = set.scale / 100.0;
  }
  void applyAudio() {
    audio.master = set.volume / 100.f;
    audio.music = set.music / 100.f;
    pads.rumbleOn = set.rumble;
    pads.triggersOn = set.triggers;
    pads.lightsOn = set.lights;
  }
  std::string playerName() const {
    std::string n = narrowU(set.name);
    std::string out;
    for (char c : n) if ((unsigned char)c >= 32 && c != '<' && c != '>') out += c;
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out.empty() ? "RANGER" : out;
  }
  void say(const std::string &s, bool error = false) {
    if (s.empty()) return;
    if (!notices.empty() && notices.back().text == s && frameNow - notices.back().at < 800) return;
    notices.push_back({s, frameNow, error});
    if (notices.size() > 4) notices.erase(notices.begin());
  }
  void go(int s) {
    screen = s;
    ui.resetFocus(0);
    showSettings = paused = showMap = false;
  }

  // ---------- loading on a second thread, so the screen keeps moving ----------
  void startJob(int kind) {
    if (job.joinable()) job.join();
    jobKind = kind;
    jobStage = 0;
    jobDone = false;
    jobStart = nowMs();
    shownProgress = 0;
    go(S_LOADING);
    job = std::thread([this, kind] {
      uint32_t seed = (uint32_t)(frand() * 2147483647);
      if (kind == JOB_BOOT) {
        if (!ren.init(&gfx)) { jobFailed = true; jobDone = true; return; }
        rendererReady = true;
      }
      jobStage = 1;
      MapData m = soloIsland(seed);
      jobStage = 2;
      if (kind == JOB_SOLO) game.startSolo(std::move(m), playerName());
      else game.startHome(std::move(m));
      ren.buildStatic(game);
      jobStage = 3;
      if (kind == JOB_BOOT) ren.prepareKits(&kitsDone, nullptr);
      jobStage = 4;
      jobDone = true;
    });
  }
  void finishJob() {
    job.join();
    if (jobFailed) {
      MessageBoxW(win.hwnd, L"Your graphics card could not start the game.\nUpdate the graphics driver and try again.\n\nDetails are in %APPDATA%\\Ridgeline Arena\\log.txt", L"Ridgeline Arena",
                  MB_ICONERROR);
      quit = true;
      return;
    }
    applyQuality();
    if (jobKind == JOB_SOLO) {
      go(S_PLAY);
      killFeed.clear();
      notices.clear();
    } else if (set.look < 0 && args.screenshot.empty()) {
      go(S_FIGHTER);
    } else
      go(S_MENU);
  }
  void startSolo() {
    net.leave();
    startJob(JOB_SOLO);
  }
  void toMenu(const std::string &note = "") {
    net.leave();
    startJob(JOB_HOME);
    notices.clear();
    say(note, true);
  }

  // ---------- input ----------
  void readPad() {
    pad = pads.read();
    padHit = pad.buttons & ~padPrev;
    padPrev = pad.buttons;
    if (pad.type && (pad.buttons || std::fabs(pad.lx) + std::fabs(pad.ly) + std::fabs(pad.rx) + std::fabs(pad.ry) > .3 || std::fabs(pad.touchDX) + std::fabs(pad.touchDY) > .01)) usingPad = true;
    if (win.hit[VK_SPACE] || win.lpressed || std::fabs(win.rawX) + std::fabs(win.rawY) > 6 || win.key['W']) usingPad = false;
    if (!pad.type) usingPad = false;
  }
  UiInput uiInput() {
    UiInput in;
    in.mx = win.mx;
    in.my = win.my;
    in.down = win.lmb;
    in.pressed = win.lpressed;
    in.released = win.lreleased;
    in.wheel = win.wheel;
    in.typed = win.typed;
    in.backspace = win.backspace;
    if (win.paste) in.typed += win.clipboard();
    if (win.hit[VK_UP]) in.navY = -1;
    if (win.hit[VK_DOWN] || win.hit[VK_TAB]) in.navY = 1;
    if (win.hit[VK_LEFT]) in.navX = -1;
    if (win.hit[VK_RIGHT]) in.navX = 1;
    in.accept = win.hit[VK_RETURN] && !win.altEnter;
    // controller: arrows or left stick, repeating while held
    int dx = (pad.buttons & PB_LEFT) || pad.lx < -.6 ? -1 : (pad.buttons & PB_RIGHT) || pad.lx > .6 ? 1 : 0;
    int dy = (pad.buttons & PB_UP) || pad.ly > .6 ? -1 : (pad.buttons & PB_DOWN) || pad.ly < -.6 ? 1 : 0;
    if (dx != navHeldX || dy != navHeldY) {
      navHeldX = dx; navHeldY = dy;
      navRepeat = frameNow + 380;
      if (dx) in.navX = dx;
      if (dy) in.navY = dy;
    } else if ((dx || dy) && frameNow > navRepeat) {
      navRepeat = frameNow + 140;
      in.navX = dx ? dx : in.navX;
      in.navY = dy ? dy : in.navY;
    }
    if (padHit & PB_CROSS) in.accept = true;
    in.back = win.hit[VK_ESCAPE] || (padHit & PB_CIRCLE);
    in.padActive = usingPad;
    return in;
  }

  // Aim assist: only for controllers, and it only nudges the camera.
  void assistTarget() {
    if (frameNow - assistAt < 70) return;
    assistAt = frameNow;
    assistHas = false;
    if (!set.assist || WEAP[game.weapon].kind != K_GUN || !game.me.alive || game.buildMode || game.mode == MODE_HOME) return;
    double range = game.weapon == W_SNIPER ? 2200 : 1100, cone = game.scoped ? .05 : game.ads ? .09 : .14, best = 9;
    for (const Actor &a : game.foes()) {
      if (!a.alive) continue;
      double dx = a.x - game.me.x, dy = a.y - game.me.y, d = hypot2(dx, dy);
      if (d > range || d < 40) continue;
      double diff = std::atan2(dy, dx) - game.me.angle;
      diff = std::atan2(std::sin(diff), std::cos(diff));
      double w = std::atan2(30, d) + cone;
      if (std::fabs(diff) > w || game.sight(game.me, a).piece) continue;
      double sc = std::fabs(diff) / w;
      if (sc < best) { best = sc; assistHas = true; assistDiff = diff; assistW = w; assistNeed = (a.z + 62 - (game.me.z + MUZZLE)) / d; }
    }
  }

  Controls gather(double dt, bool active) {
    Controls c;
    if (!active) return c;
    bool mouse = win.captured;
    auto down = [&](int k) { return win.key[k]; };
    c.moveF = (down('W') || down(VK_UP) ? 1 : 0) - (down('S') || down(VK_DOWN) ? 1 : 0);
    c.moveS = (down('D') ? 1 : 0) - (down('A') ? 1 : 0);
    c.lookX = ((down(VK_RIGHT) ? 1 : 0) - (down(VK_LEFT) ? 1 : 0)) * 2.45 * dt;
    double slow = game.F / game.baseF;
    if (mouse) {
      c.lookX += win.rawX * .0027 * set.sens / 100.0 / slow;
      c.lookY += -win.rawY * .0022 * set.sens / 100.0 / slow * (set.invertY ? -1 : 1);
    }
    c.fire = (mouse && win.lmb) || down(VK_CONTROL);
    c.firePressed = (mouse && win.lpressed) || win.hit[VK_CONTROL];
    c.scope = mouse && win.rmb;
    c.jump = win.hit[VK_SPACE];
    c.dash = win.hit[VK_SHIFT];
    c.reload = win.hit['R'];
    c.drive = win.hit['F'];
    c.view = win.hit['T'];
    c.dance = win.hit['G'] || win.hit['B'];
    for (int i = 0; i < 7; i++) if (win.hit['1' + i]) c.slot = i;
    if (win.wheel) c.cycle = win.wheel > 0 ? -1 : 1;
    if (win.hit['Z']) c.piece = PK_WALL;
    if (win.hit['X']) c.piece = PK_FLOOR;
    if (win.hit['C']) c.piece = PK_RAMP;
    if (win.hit['V']) c.piece = PK_ROOF;
    c.buildToggle = win.hit['Q'];
    if (game.buildMode && c.cycle) { c.buildCycle = c.cycle; c.cycle = 0; }

    if (pad.type) {
      auto held = [&](uint32_t b) { return (pad.buttons & b) != 0; };
      auto edge = [&](uint32_t b) { return (padHit & b) != 0; };
      c.moveF += pad.ly;
      c.moveS += pad.lx;
      bool l2 = held(PB_L2);
      c.scope = c.scope || l2;
      assistTarget();
      double look = set.padSens / 100.0 * (l2 ? .45 : 1) * (game.scoped ? .5 : game.ads ? .7 : 1);
      if (assistHas && std::fabs(assistDiff) < assistW) look *= .55 + .45 * std::fabs(assistDiff) / assistW;
      double turn = pad.rx * 2.45 * look * dt, up = pad.ry * 1.3 * look * dt * (set.invertY ? -1 : 1);
      // finger on the touchpad
      turn += pad.touchDX * 5 * set.padSens / 100.0;
      up += -pad.touchDY * 2.4 * set.padSens / 100.0 * (set.invertY ? -1 : 1);
      // motion aim; small readings are ignored so a resting controller does not drift
      if (pad.type == 2 && (set.gyro == 2 || (set.gyro == 1 && l2))) {
        double k = .001064 * set.padSens / 100.0 * dt / (game.scoped ? 2 : game.ads ? 1.4 : 1);
        if (std::fabs(pad.gyroYaw) >= 40) turn -= pad.gyroYaw * k;
        if (std::fabs(pad.gyroPitch) >= 40) up += pad.gyroPitch * k * (set.invertY ? -1 : 1);
      }
      // pull gently towards a visible enemy while aiming, shooting or moving
      double eng = held(PB_R2) || game.scoped || game.ads ? 1 : std::fabs(pad.rx) + std::fabs(pad.ry) > .15 ? .5 : std::fabs(pad.lx) + std::fabs(pad.ly) > .3 ? .35 : 0;
      if (assistHas && eng > 0) {
        assistDiff -= turn;
        double f = std::min(1.0, .6 * dt * (game.scoped || game.ads ? 5 : 3) * eng), rot = assistDiff * f;
        turn += rot;
        assistDiff -= rot;
        up += (assistNeed - game.pitch) * f * .8;
      }
      c.lookX += turn;
      c.lookY += up;
      c.fire = c.fire || held(PB_R2);
      c.firePressed = c.firePressed || edge(PB_R2);
      c.jump = c.jump || edge(PB_CROSS);
      c.dash = c.dash || edge(PB_L3);
      c.view = c.view || edge(PB_R3);
      if (edge(PB_SQUARE)) c.reload = true;
      if (edge(PB_CIRCLE) && !showMap) c.drive = true;
      int bump = edge(PB_L1) || edge(PB_LEFT) ? -1 : edge(PB_R1) || edge(PB_RIGHT) ? 1 : 0;
      if (bump) {
        if (game.buildMode) c.buildCycle = bump;
        else if (edge(PB_L1) || edge(PB_R1)) c.cycle = bump;
      }
      if (edge(PB_TRIANGLE)) c.buildToggle = true;
      if (edge(PB_UP)) c.cycle = 1;
      if (edge(PB_DOWN)) c.dance = true;
    }
    c.moveF = clampv(c.moveF, -1.0, 1.0);
    c.moveS = clampv(c.moveS, -1.0, 1.0);
    return c;
  }

  // ---------- sounds and controller effects ----------
  void rumble(double strong, double weak, double ms) {
    if (frameNow >= rumUntil || strong + weak >= rumStrong + rumWeak) {
      rumStrong = clampv(strong, 0.0, 1.0);
      rumWeak = clampv(weak, 0.0, 1.0);
      rumUntil = frameNow + ms;
    }
  }
  void pattern(std::initializer_list<Step> s) {
    steps.clear();
    for (const Step &x : s) steps.push_back({frameNow + x.at, x.strong, x.weak, x.ms});
  }
  double panFor(double x, double y) const {
    double side = -(x - game.me.x) * std::sin(game.me.angle) + (y - game.me.y) * std::cos(game.me.angle);
    return clampv(side / (std::fabs(side) + 260), -.8, .8);
  }
  void events() {
    for (const Event &e : game.events) {
      switch (e.kind) {
        case EV_NOTIFY: say(e.text); break;
        case EV_ERROR: say(e.text, true); break;
        case EV_BURST: audio.burst(e.a, e.b, e.c); break;
        case EV_THUMP: audio.thump(e.a, e.b, e.c); break;
        case EV_TONE: audio.tone(e.a, e.b, e.c); break;
        case EV_SHOT:
          if (e.text == "bot") {
            double d = hypot2(e.b - game.me.x, e.c - game.me.y);
            audio.burst(2400, .1, clampv(.32 - d / 2000, .02, .32), panFor(e.b, e.c));
          } else {
            int w = (int)e.a;
            shotAt = frameNow;
            if (w == W_SNIPER) { audio.burst(2600, .55, .55); audio.thump(60, .4, .45); rumble(1, .8, 220); }
            else if (w == W_SHOTGUN) { audio.burst(2400, .24, .5); audio.thump(70, .22, .4); rumble(.7, .6, 130); }
            else if (w == W_PISTOL) { audio.burst(3000, .1, .26); audio.thump(120, .08, .18); rumble(.1, .3, 45); }
            else { audio.burst(3600, .13, .3); audio.thump(110, .1, .22); rumble(.12, .38, 45); }
          }
          break;
        case EV_HURT:
          hurtAt = frameNow;
          rumble(std::min(1.0, .35 + e.a / 30), std::min(1.0, .5 + e.a / 40), std::min(380.0, 110 + e.a * 9));
          break;
        case EV_KILL:
          if (e.a == 2) { banner = e.text; bannerAt = frameNow; rumble(1, 1, 600); }
          else {
            killFeed.push_back({e.text, frameNow, false});
            if (killFeed.size() > 4) killFeed.erase(killFeed.begin());
            killAt = frameNow;
            banner = e.text;
            bannerAt = frameNow;
            pattern({{0, .7, .9, 90}, {150, .7, .9, 90}, {300, 1, 1, 320}});
          }
          break;
        case EV_HIT:
          hitAt = frameNow;
          hitKill = e.a != 0;
          hitHead = e.b != 0;
          audio.burst(5200, .03, .12);
          break;
        case EV_CHEST:
          chestAt = frameNow;
          pattern({{0, 0, .35, 40}, {70, 0, .45, 40}, {140, 0, .55, 40}, {210, 0, .65, 40}, {280, 0, .8, 40}, {360, .9, 1, 200}});
          break;
        case EV_IMPACT: ren.impact(e.a, e.b, e.c, e.text); break;
        default: break;
      }
    }
    game.events.clear();
  }
  static Trigger bow(int start, int stop, int strength, int snap) {
    Trigger t;
    int z = (1 << start) | (1 << stop);
    t.mode = 0x22; t.p[0] = z & 255; t.p[1] = z >> 8; t.p[2] = (uint8_t)(((strength - 1) & 7) | (((snap - 1) & 7) << 3));
    return t;
  }
  static Trigger slopeTrigger(int pos) {
    Trigger t;
    uint32_t zones = 0, force = 0;
    for (int i = pos; i < 10; i++) { zones |= 1u << i; force |= (uint32_t)std::min(7, i - pos) << (3 * i); }
    t.mode = 0x21;
    t.p[0] = zones & 255; t.p[1] = zones >> 8; t.p[2] = force & 255; t.p[3] = (force >> 8) & 255; t.p[4] = (force >> 16) & 255; t.p[5] = (force >> 24) & 255;
    return t;
  }
  static void rainbow(double h, double k, uint8_t *rgb) {
    h = std::fmod(std::fmod(h, 1) + 1, 1);
    int i = (int)(h * 6);
    double f = h * 6 - i;
    double t[6][3] = {{1, f, 0}, {1 - f, 1, 0}, {0, 1, f}, {0, 1 - f, 1}, {f, 0, 1}, {1, 0, 1 - f}};
    for (int c = 0; c < 3; c++) rgb[c] = (uint8_t)(t[i % 6][c] * 255 * k);
  }
  void controllerOutput() {
    for (size_t i = 0; i < steps.size();) {
      if (frameNow >= steps[i].at) { rumble(steps[i].strong, steps[i].weak, steps[i].ms); steps.erase(steps.begin() + i); }
      else i++;
    }
    PadOutput o;
    const Actor &me = game.me;
    bool playing = screen == S_PLAY && !paused && (game.mode == MODE_SOLO || (game.mode == MODE_ONLINE && net.status != "lobby"));
    if (playing) {
      // small feelings: landing, jumping, building, the storm, a weak heart
      if (prevAir && !me.air) rumble(.4, .2, 90);
      else if (!prevAir && me.air) rumble(0, .16, 40);
      if (game.buildMode && prevMats - me.mats >= WALL_COST - 1) rumble(.85, .35, 70);
      if (game.outside && frameNow - stormRumbleAt > 420) { stormRumbleAt = frameNow; rumble(0, .22, 260); }
      if (me.alive && me.hp <= 33 && frameNow - beatAt > 900) { beatAt = frameNow; pattern({{0, .7, 0, 70}, {170, .45, 0, 70}}); }
    }
    prevAir = me.air;
    prevMats = (float)me.mats;
    if (frameNow < rumUntil) { o.strong = (uint8_t)(rumStrong * 255); o.weak = (uint8_t)(rumWeak * 255); }
    if (!playing) rainbow(frameNow / 9000, .6, o.rgb);
    else if (!me.alive) {
      o.rgb[0] = 110; o.rgb[1] = o.rgb[2] = 0;
      o.l2 = o.r2 = trigFeedback(0, 5);
    } else {
      auto rgb = [&](int r, int g, int b) { o.rgb[0] = (uint8_t)r; o.rgb[1] = (uint8_t)g; o.rgb[2] = (uint8_t)b; };
      double since = frameNow - beatAt;
      bool thump = since < 110 || (since > 170 && since < 260);
      static const int PIECE[5][3] = {{40, 120, 255}, {40, 120, 255}, {40, 255, 140}, {255, 150, 20}, {255, 60, 170}};
      if (game.outside) rgb((int)(150 + 60 * std::sin(frameNow / 230)), 50, 255);
      else if (game.buildMode) { const int *p = PIECE[clampv(game.buildPiece, 0, 4)]; rgb(p[0], p[1], p[2]); }
      else if (me.hp <= 33) rgb(thump ? 255 : 60, 0, 0);
      else if (game.scoped) rgb(0, 90, 20);
      else if (me.hp <= 66) rgb(255, 150, 20);
      else rgb(40, 230, 90);
      if (game.buildMode) {
        o.r2 = me.mats < WALL_COST ? trigFeedback(0, 8) : game.buildPiece == PK_FLOOR ? trigFeedback(1, 2) : game.buildPiece == PK_RAMP ? slopeTrigger(1) : game.buildPiece == PK_ROOF ? bow(1, 6, 5, 7) : trigFeedback(1, 6);
      } else {
        o.r2 = game.weapon == W_SNIPER ? trigWeapon(2, 7, 8) : (pad.buttons & PB_R2) && WEAP[game.weapon].kind == K_GUN && (game.weapon == W_RIFLE || game.weapon == W_SMG) ? trigFeedback(4, 6, 0x26, 6) : trigWeapon(3, 5, 6);
        o.l2 = game.weapon == W_SNIPER ? trigFeedback(3, 4) : trigFeedback(5, 2);
      }
      if (frameNow - shotAt < 90) rgb(255, 235, 170);
      if (frameNow - chestAt < 1100) { if ((int)(frameNow / 90) % 2) rgb(255, 200, 0); else rgb(255, 255, 200); }
      if (frameNow - hurtAt < 260) rgb(255, 0, 0);
      if (frameNow - killAt < 1500) rainbow(frameNow / 260, 1, o.rgb);
      if (game.dancing(controls)) rainbow(frameNow / 500, 1, o.rgb);
    }
    pads.output(o);
  }

  // ---------- one frame ----------
  void update(double dt);
  void draw(double dt);
  Cam menuCam(bool centred) {
    Actor &me = game.me;
    return {me.x - 290, me.y, 80, centred ? 0 : -.2, game.aimRow()};  // turned a little, so the fighter stands right of the menu
  }
  bool gameControlsActive() const { return screen == S_PLAY && !paused && !showSettings && !showMap && !(game.mode == MODE_ONLINE && net.status == "lobby"); }

  // screens (menus.hpp and hud.hpp)
  void drawLoading(double dt);
  void drawMenu();
  void drawFighter();
  void drawMulti();
  void drawSettings();
  void drawPause();
  void drawLobby();
  void drawUpdateBanner();
  // store pictures (stage.hpp)
  void stageShot(int n);
  void drawArt();
  Cam artCam();
  bool shotDone = false;
  bool isShot() const { return args.scene.rfind(L"shot", 0) == 0; }
  bool isArt() const { return args.scene.rfind(L"art", 0) == 0 || args.scene.rfind(L"logo", 0) == 0; }
  void drawNotices();
  void drawHud(const Cam &cam);
  void drawScopeView();
  void drawBigMap();
  void drawMinimap(float x, float y, float w, float h, bool big);
  void buildMapTexture();
  void fpsAndStats(double dt);
};

inline bool App::init(const Args &a) {
  args = a;
  set.load();
  bool hidden = !args.screenshot.empty() || args.autotest;
  int w = args.w ? args.w : 1600, h = args.h ? args.h : 900;
  if (!args.w) {
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    w = std::min(w, sw * 9 / 10);
    h = std::min(h, sh * 85 / 100);
  }
  if (!win.create(L"Ridgeline Arena", w, h, WS_OVERLAPPEDWINDOW, !hidden)) return false;
  if (!gfx.init(win.hwnd)) {
    MessageBoxW(win.hwnd, L"DirectX 11 could not start on this computer.", L"Ridgeline Arena", MB_ICONERROR);
    return false;
  }
  if (!ui.init(&gfx)) return false;
  if (set.fullscreen && !hidden) win.setFullscreen(true);
  pc.detect(gfx);
  logLine(fmt("Ridgeline Arena %s  |  %s, %u threads, %llu MB RAM", RA_VERSION, pc.cpu.c_str(), pc.cores, (unsigned long long)pc.ramMB));
  applyQuality();
  if (!hidden) {
    audio.start();
    pads.start();
#ifndef RA_STORE  // Steam and itch.io update the game themselves
    updater.start();
#endif
  }
  applyAudio();
#ifdef RA_UPDATE_TEST
  updater.start();  // test build only: check the local test feed even with no window shown
#endif
  if (args.updated) say("Updated to version " RA_VERSION);
  startJob(JOB_BOOT);
  return true;
}

inline void App::update(double dt) {
  game.viewH = 225;
  game.viewW = 225.0 * std::max(1, gfx.width) / std::max(1, gfx.height);
  game.baseF = 200.0 / std::tan(set.fov * PI / 360.0);
  game.myLook = clampv(set.look < 0 ? game.myLook : set.look, 0, 2);
  game.botCount = set.bots;
  if (screen == S_LOADING) return;

  // Esc, Options and the map button
  bool escape = win.hit[VK_ESCAPE], options = (padHit & PB_OPTIONS) != 0, circle = (padHit & PB_CIRCLE) != 0;
  if (screen == S_PLAY) {
    bool lobby = game.mode == MODE_ONLINE && net.status == "lobby";
    if ((win.hit['N'] || win.hit['M'] || (padHit & PB_CREATE)) && !paused && !lobby) showMap = !showMap;
    if (showMap && (escape || circle)) showMap = false;
    else if (showSettings) {
      if (escape || circle || options) { showSettings = false; set.save(); ui.resetFocus(0); }
    } else if (escape || options || win.hit['P'] || (paused && circle)) {
      paused = !paused;
      ui.resetFocus(0);
    }
    if (!win.focused && args.screenshot.empty() && !args.autotest && !paused && !lobby) paused = true;
  } else if (showSettings) {
    if (escape || circle) { showSettings = false; set.save(); ui.resetFocus(0); }
  } else if (screen == S_MULTI && (escape || circle) && ui.textFocus < 0) {
    net.leave();
    go(S_MENU);
  } else if (screen == S_FIGHTER && (escape || circle) && set.look >= 0)
    go(S_MENU);

  bool online = net.state != Online::OFF;
  if (online) {
    int was = net.state;
    if (!net.poll(game)) {
      std::string why = net.error.empty() ? "Disconnected from the server." : net.error;
      if (was == Online::JOINED) { toMenu(why); return; }
      multiNote = why;
      online = false;
    } else if (was != Online::JOINED && net.state == Online::JOINED) {
      set.save();
      readySent = false;
      killFeed.clear();
      go(S_PLAY);
    } else if (net.state == Online::CONNECTING && nowMs() - net.started > 75000) {
      net.leave();
      multiNote = "The server did not answer. Try again.";
      online = false;
    }
  }

  if (!args.server.empty() && net.state == Online::JOINED) {
    if (testJoined == 0) testJoined = frameNow;
    if (net.status == "lobby") {
      if (net.isHost() && (!game.others.empty() || frameNow - testJoined > 25000) && frameNow - testJoined > 1500) { net.sendStart(); testJoined = frameNow - 500; }
    } else if (testFromX == 0 && game.me.hasTarget) {
      testFromX = game.me.x;
      testFromY = game.me.y;
    } else if (testFromX != 0)
      testFar = std::max(testFar, hypot2(game.me.x - testFromX, game.me.y - testFromY));
  }
  win.capture(gameControlsActive() && args.screenshot.empty() && !args.autotest);
  controls = gather(dt, gameControlsActive());
  if (args.autotest && screen == S_PLAY) {  // drive the game by itself to check nothing breaks
    double t = game.clock / 1000;
    controls.moveF = 1;
    controls.lookX = .9 * dt;
    controls.fire = std::fmod(t, 2.0) < 1.2;
    controls.jump = std::fmod(t, 3.0) < dt;
    if (std::fmod(t, 5.0) < dt) controls.buildToggle = true;
    if (std::fmod(t, 7.0) < dt) { controls.slot = (int)(t / 7) % 7; }
    if (std::fmod(t, 11.0) < dt) controls.drive = true;
  }
  if (screen == S_PLAY && game.mode == MODE_SOLO) {
    if (!paused && !showSettings && !isShot()) {  // a store shot is held still
      game.applyControls(controls);
      game.updateSolo(dt, controls);
    }
  } else if (screen == S_PLAY && game.mode == MODE_ONLINE) {
    game.applyControls(controls);
    net.tick(game, dt, controls);
  } else {
    game.applyControls(Controls());
    game.clock += dt * 1000;
  }
  events();
}

inline void App::draw(double dt) {
  ID3D11RenderTargetView *back = gfx.backRtv;
  Cam cam{0, 0, 90, 0, game.aimRow()};
  bool world = screen != S_LOADING && rendererReady;
  if (world) {
    cam = screen == S_PLAY ? game.camera(paused ? 0 : game.camShake()) : isArt() ? artCam() : menuCam(screen == S_FIGHTER);
    ren.render(game, cam, controls, isArt() || isShot() ? 0 : frameNow, paused && game.mode == MODE_SOLO ? 0 : dt);
  } else {
    float dark[4] = {.02f, .03f, .06f, 1};
    gfx.ctx->OMSetRenderTargets(1, &back, nullptr);
    gfx.ctx->ClearRenderTargetView(back, dark);
  }
  UiInput in = uiInput();
  // while playing, the menu layer gets no clicks
  if (screen == S_PLAY && gameControlsActive()) { in = UiInput(); }
  ui.begin(in);
  if (screen == S_LOADING) drawLoading(dt);
  else if (screen == S_MENU && isArt()) drawArt();
  else if (screen == S_PLAY) {
    drawHud(cam);
    if (game.mode == MODE_ONLINE && net.status == "lobby" && !paused && !showSettings) drawLobby();
    if (showMap) drawBigMap();
    if (showSettings) drawSettings();
    else if (paused) drawPause();
  } else if (showSettings) drawSettings();
  else if (screen == S_FIGHTER) drawFighter();
  else if (screen == S_MULTI) drawMulti();
  else drawMenu();
  fpsAndStats(dt);
  ui.end();
}

inline void App::run() {
  double last = nowMs(), started = last;
  fpsSince = last;
  int frames = 0, gameFrames = 0;
  double worst = 0, total = 0;
  timeBeginPeriod(1);
  while (!quit && !win.quit) {
    double t = nowMs();
    double dt = clampv((t - last) / 1000.0, 0.0, .05);
    if ((!args.screenshot.empty() || args.autotest) && args.server.empty()) dt = 1.0 / 60;  // offline tests run on a fixed clock
    last = t;
    frameNow = t;
    win.pump();
    if (win.closeAsked) break;
    if (win.minimized) {
      if (net.state != Online::OFF) net.poll(game);
      game.events.clear();
      Sleep(50);
      win.endFrame();
      continue;
    }
    if (win.resized) { gfx.resize(win.cw, win.ch); win.resized = false; }
    if (win.altEnter || win.hit[VK_F11]) { set.fullscreen = !win.fullscreen; win.setFullscreen(set.fullscreen); set.save(); }
    readPad();
    if (screen == S_LOADING && jobDone && (t - jobStart > (jobKind == JOB_BOOT ? 1400 : 450) || !args.screenshot.empty()) && !(args.scene == L"load")) {
      finishJob();
      if (quit) break;
      if (args.scene == L"solo" && jobKind == JOB_BOOT) { set.look = std::max(0, set.look); game.myLook = set.look; startSolo(); }
      else if (!args.server.empty() && jobKind == JOB_BOOT) {
        go(S_MULTI);
        net.connect(narrowU(args.server), args.join ? "join" : "create", args.join ? "SECOND" : "TESTER", narrowU(args.room), narrowU(args.pass), args.join ? 1 : 0);
      } else if (args.autotest && jobKind == JOB_BOOT)
        startSolo();
    }
    update(dt);
    draw(dt);
    controllerOutput();
    audio.menuMusic = screen != S_PLAY;
    audio.wind = screen == S_PLAY ? .25f : 0.f;
    audio.stormHum = screen == S_PLAY && game.outside ? 1.6f : 0.f;
    win.endFrame();

    frames++;
    if (screen == S_PLAY && !(game.mode == MODE_ONLINE && net.status == "lobby")) {
      gameFrames++;
      double took = nowMs() - t;
      total += took;
      worst = std::max(worst, took);
    }
    if ((args.autotest || !args.screenshot.empty()) && nowMs() - started > 110000) {
      logLine(fmt("test gave up after 110 s: screen %d, online %d, note %s", screen, net.state, multiNote.c_str()));
      break;
    }
    if (!args.screenshot.empty()) {
      if (screen != S_LOADING && ++shownFrames == 1) {  // loaded: switch to the screen being tested
        if (args.scene == L"multi") go(S_MULTI);
        if (args.scene == L"fighter") go(S_FIGHTER);
        if (args.scene == L"settings") showSettings = true;
        if (args.scene == L"map" || isShot()) { game.myLook = set.look = std::max(0, set.look); startSolo(); }
      }
      if (args.scene == L"map" && screen == S_PLAY) showMap = true;
      if (isShot() && screen == S_PLAY && !shotDone) { stageShot(_wtoi(args.scene.c_str() + 4)); shotDone = true; }
      bool inGame = args.scene == L"solo" || args.scene == L"online" || args.scene == L"map" || isShot();
      bool ready = args.scene == L"load" ? frames >= args.frames : inGame ? screen == S_PLAY && gameFrames >= args.frames : shownFrames > args.frames;
      if (ready) {
        gfx.screenshot(args.screenshot);
        logLine(fmt("screenshot after %d frames, %d draw calls", frames, ren.drawCalls));
        break;
      }
      if (frames > 20000) break;
    }
#ifdef RA_UPDATE_TEST
    if (updater.state == Updater::READY || updater.state == Updater::FAILED || updater.state == Updater::CURRENT) {
      logLine(fmt("update test: state %d (2 current, 4 ready, 5 failed) %s", (int)updater.state, updater.newVersion().c_str()));
      break;
    }
    if (args.autotest) Sleep(5);
#endif
    if (args.autotest && gameFrames >= args.frames) {
      logLine(fmt("autotest: %d frames, average %.1f ms, worst %.1f ms, kills %d, deaths %d, alive bots %d", gameFrames, total / std::max(1, gameFrames), worst, game.me.k, game.me.d,
                  (int)std::count_if(game.bots.begin(), game.bots.end(), [](const Actor &b) { return b.alive; })));
      if (!args.server.empty())
        logLine(fmt("online: room %s, %s, %d other players, moved %.0f units, health %.0f", net.room.c_str(), net.status.c_str(), (int)game.others.size(), testFar, game.me.hp));
      break;
    }
    bool hidden = !args.screenshot.empty() || args.autotest;
    if (hidden && !args.server.empty()) Sleep(12);  // keep pace with the real server
    if (!hidden) {
      gfx.present(set.vsync);
      // a frame limit (also keeps the card cool in menus when vertical sync is off)
      int cap = set.fpsCap ? set.fpsCap : set.vsync ? 0 : 500;
      if (!win.focused) cap = 30;
      if (cap) {
        double until = t + 1000.0 / cap;
        while (nowMs() < until - 1.5) Sleep(1);
        while (nowMs() < until) SwitchToThread();
      }
    }
  }
  timeEndPeriod(1);
}

inline void App::shutdown() {
  if (job.joinable()) job.join();
  if (args.screenshot.empty() && !args.autotest) set.save();
  win.capture(false);
  net.leave();
  updater.shutdown();
  pads.shutdown();
  audio.shutdown();
}
