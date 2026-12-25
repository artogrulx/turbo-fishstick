// Loading screen, main menu, fighter choice, multiplayer, settings, pause and the waiting room.
#pragma once
#include "app.hpp"

// The painted backdrop used by the loading screen and the installer: night sky, storm ring, ridges.
static inline void drawNightArt(UI &ui, float x, float y, float w, float h, double t) {
  ui.clipRect(x, y, w, h);
  ui.gradV(x, y, w, h * .62f, rgbc(0x070b1e), rgbc(0x2a1a55));
  ui.gradV(x, y + h * .62f, w, h * .38f, rgbc(0x2a1a55), rgbc(0x0b1026));
  Mulberry r(77);
  for (int i = 0; i < 90; i++) {
    float sx = x + (float)r.next() * w, sy = y + (float)r.next() * h * .55f;
    float tw = .55f + .45f * (float)std::sin(t * 1.7 + i * 2.3);
    ui.rect(sx, sy, 2, 2, col(220, 230, 255, (int)(60 + 150 * tw * r.next())));
  }
  float cx = x + w * .5f, cy = y + h * .5f, base = std::min(w, h) * .36f;
  for (int i = 0; i < 5; i++) {
    float rr = base * (1 - i * .12f);
    float a = (float)(t * (.25 + i * .09) * (i % 2 ? -1 : 1) + i);
    Col c = i % 2 ? col(90, 200, 255, 150 - i * 18) : col(176, 110, 255, 200 - i * 24);
    ui.arc(cx, cy, rr - 3, rr + 1, a, a + 4.2f - i * .4f, c, c, 64);
    ui.arc(cx, cy, rr - 3, rr + 1, a + 4.7f, a + 5.6f, fade(c, .5), fade(c, .5), 16);
  }
  ui.arc(cx, cy, 0, base * .52f, 0, 6.28319f, col(255, 205, 120, 70), col(255, 150, 90, 0), 64);
  // three layers of ridgelines drifting at different speeds
  static const uint32_t SHADE[3] = {0x1d1746, 0x141236, 0x0a0c22};
  for (int layer = 0; layer < 3; layer++) {
    Mulberry m(1000 + layer * 17);
    float baseY = y + h * (.70f + layer * .09f), step = w / 14;
    float drift = (float)std::fmod(t * (3 + layer * 5), (double)step);
    float prevX = x - step - drift, prevY = baseY - (float)m.next() * h * .12f;
    for (int i = 0; i < 17; i++) {
      float nx = prevX + step, ny = baseY - (float)m.next() * h * (.17f - layer * .03f);
      ui.quad4(prevX, prevY, nx, ny, nx, y + h, prevX, y + h, rgbc(SHADE[layer]), rgbc(SHADE[layer]), rgbc(SHADE[layer]), rgbc(SHADE[layer]));
      if (layer == 0) ui.line(prevX, prevY, nx, ny, 2, col(176, 130, 255, 110));
      prevX = nx;
      prevY = ny;
    }
  }
  ui.clipNone();
}

inline void App::drawLoading(double dt) {
  float W = ui.W, H = ui.H;
  double t = frameNow / 1000;
  drawNightArt(ui, 0, 0, W, H, t);
  ui.gradV(0, H - 330, W, 330, col(3, 5, 14, 0), col(3, 5, 14, 235));
  ui.text(W / 2, H * .13f, "RIDGELINE", 130, rgbc(0xffffff), 1, 12, true);
  ui.text(W / 2, H * .13f + 140, "A R E N A", 46, rgbc(0xffc424), 1, 10, true);

  int stage = jobStage;
  double target = stage == 0 ? .14 : stage == 1 ? .34 : stage == 2 ? .52 : stage == 3 ? (jobKind == JOB_BOOT ? .6 + .38 * std::min(1.0, kitsDone / 15.0) : .96) : 1.0;
  shownProgress += (target - shownProgress) * std::min(1.0, dt * (stage >= 4 ? 9 : 3));
  static const char *WHAT[5] = {"Compiling shaders for your graphics card", "Raising the island", "Building towns and towers", "Sculpting fighters", "Ready"};
  const char *what = WHAT[clampv(stage, 0, 4)];
  if (jobKind == JOB_SOLO && stage < 4) what = stage <= 1 ? "Raising a new island" : stage == 2 ? "Dropping the fighters in" : "Building towns and towers";
  float bw = std::min(1100.f, W - 200), x = (W - bw) / 2, y = H - 148;
  ui.text(x, y - 40, what, 26, col(220, 230, 255));
  ui.text(x + bw, y - 40, fmt("%d%%", (int)std::lround(shownProgress * 100)), 26, rgbc(0xffc424), 2);
  ui.rect(x, y, bw, 12, col(255, 255, 255, 30));
  float fill = (float)(bw * clampv(shownProgress, 0.0, 1.0));
  ui.gradH(x, y, fill, 12, rgbc(0x7a4dff), rgbc(0x3fd0ff));
  float glow = (float)std::fmod(t * 420, (double)std::max(1.f, fill));
  ui.gradH(x + std::max(0.f, glow - 80), y, std::min(80.f, glow), 12, col(255, 255, 255, 0), col(255, 255, 255, 120));
  ui.rect(x + fill - 3, y - 5, 4, 22, rgbc(0xffffff));
  static const char *TIPS[] = {"Bots have to see you or hear you before they attack. Stay quiet and pick your moment.",
                               "When the sniper crosshair turns red, the shot will land, however far away it is.",
                               "Swing the pickaxe at walls to collect wood, then press Z, X, C or V to build.",
                               "Gold chests glow. Walk into one to open it.",
                               "Press F next to a car to drive. The island is big.",
                               "A DualSense gives you trigger resistance, rumble, motion aim and touchpad look."};
  int tip = (int)(t / 4) % 6;
  ui.text(W / 2, H - 92, std::string("TIP  \xC2\xB7  ") + TIPS[tip], 21, col(160, 176, 214), 1);
  ui.text(28, H - 44, "Running on " + pc.gpu, 18, col(120, 136, 180));
  ui.text(W - 28, H - 44, "Version " RA_VERSION, 18, col(120, 136, 180), 2);
}

inline void App::drawUpdateBanner() {
  float W = ui.W;
  int st = updater.state;
  if (st == Updater::READY) {
    float w = 620, x = W - w - 28, y = 24;
    ui.round(x, y, w, 76, 12, col(14, 56, 40, 242));
    ui.frame(x, y, w, 76, 12, 2, rgbc(0x57e39a));
    ui.text(x + 22, y + 11, "Update " + updater.newVersion() + " is ready", 26, rgbc(0xffffff));
    ui.text(x + 22, y + 45, "It will be used the next time you start.", 18, col(180, 232, 205));
    if (ui.button(x + w - 196, y + 14, 178, 48, "RESTART", 1)) {
      set.save();
      if (Updater::relaunch(L"--updated")) quit = true;
    }
  } else if (st == Updater::DOWNLOADING) {
    ui.round(W - 420, 24, 392, 50, 10, col(8, 14, 32, 225));
    ui.text(W - 400, 34, "Downloading update " + updater.newVersion(), 19, col(220, 230, 255));
    ui.text(W - 46, 34, fmt("%d%%", (int)updater.percent), 19, rgbc(0x57e39a), 2);
    ui.rect(W - 400, 62, 354.f * updater.percent / 100.f, 4, rgbc(0x57e39a));
  }
}

inline void App::drawMenu() {
  float W = ui.W, H = ui.H;
  ui.gradH(0, 0, 820, H, col(4, 8, 22, 232), col(4, 8, 22, 0));
  ui.gradV(0, H - 160, W, 160, col(4, 8, 22, 0), col(4, 8, 22, 180));
  float x = 90;
  ui.text(x, 84, "RIDGELINE", 104, rgbc(0xffffff), 0, 6, true);
  ui.text(x + 4, 196, "ARENA  \xC2\xB7  ISLAND BATTLE", 30, rgbc(0xffc424), 0, 6, true);
  float y = 300, w = 460;
  if (ui.button(x, y, w, 88, "PLAY SOLO", 1)) startSolo();
  if (ui.button(x, y + 108, w, 72, "MULTIPLAYER")) {
    multiNote.clear();
    net.refreshRooms(narrowU(set.server));
    go(S_MULTI);
  }
  static const char *LOOKS[3] = {"MAN", "WOMAN", "OTHER"};
  int d = ui.selector(x, y + 200, w, 62, "FIGHTER", LOOKS[clampv(set.look, 0, 2)]);
  if (d) { set.look = (std::max(0, set.look) + d + 3) % 3; set.save(); audio.tone(560, .08); }
  if (ui.button(x, y + 282, w, 62, "SETTINGS")) { showSettings = true; ui.resetFocus(0); }
  if (ui.button(x, y + 362, w, 62, "QUIT", 2)) quit = true;
  if (padHit & PB_TRIANGLE) startSolo();
  ui.text(x, H - 92, usingPad ? "Cross select  \xC2\xB7  Triangle play solo  \xC2\xB7  Left and right change fighter" : "Mouse or arrow keys to choose  \xC2\xB7  Alt+Enter full screen", 19, col(180, 194, 226));
  ui.text(x, H - 60, "Version " RA_VERSION, 18, col(130, 146, 190));
  std::string st = updater.state == Updater::CURRENT ? "  \xC2\xB7  up to date" : updater.state == Updater::CHECKING ? "  \xC2\xB7  checking for updates" : "";
  ui.text(x + ui.measure("Version " RA_VERSION, 18), H - 60, st, 18, col(130, 146, 190));
  ui.text(W - 28, H - 40, pc.gpu + "  \xC2\xB7  " + QUALITY_NAMES[qualityNow] + " graphics", 18, col(200, 212, 240), 2, 0, true);
  drawNotices();
  drawUpdateBanner();
}

inline void App::drawFighter() {
  float W = ui.W, H = ui.H, cx = W / 2;
  ui.gradV(0, 0, W, 260, col(4, 8, 22, 230), col(4, 8, 22, 0));
  ui.gradV(0, H - 300, W, 300, col(4, 8, 22, 0), col(4, 8, 22, 235));
  ui.text(cx, 56, "CHOOSE YOUR FIGHTER", 64, rgbc(0xffffff), 1, 6, true);
  ui.text(cx, 142, "You can change this any time from the menu.", 24, col(196, 208, 240), 1, 0, true);
  static const char *LOOKS[3] = {"MAN", "WOMAN", "OTHER"};
  float bw = 300, x = cx - bw * 1.5f - 24, y = H - 156;
  for (int i = 0; i < 3; i++) {
    bool clicked = ui.button(x + i * (bw + 24), y, bw, 82, LOOKS[i], i == game.myLook ? 1 : 0);
    if (ui.focus == i && set.look < 0) game.myLook = i;
    if (clicked) {
      set.look = i;
      game.myLook = i;
      set.save();
      audio.tone(720, .14);
      go(S_MENU);
    }
  }
}

inline void App::drawMulti() {
  float W = ui.W, H = ui.H, cx = W / 2;
  ui.rect(0, 0, W, H, col(4, 8, 22, 150));
  float pw = 1240, ph = 780, px = cx - pw / 2, py = (H - ph) / 2;
  ui.roundG(px, py, pw, ph, 18, col(20, 32, 66, 246), col(9, 14, 32, 246));
  ui.frame(px, py, pw, ph, 18, 2, col(120, 150, 230, 120));
  ui.text(px + 40, py + 26, "MULTIPLAYER", 52, rgbc(0xffffff), 0, 4);
  ui.text(px + 40, py + 94, "Play together with anyone on Windows or in the browser.", 21, col(170, 186, 220));
  float x = px + 40, y = py + 168, w = 500;
  std::wstring before = set.name;
  ui.textField(x, y, w, 56, "YOUR NAME", set.name, 16);
  ui.textField(x, y + 106, w, 56, "ROOM NAME (3 or more letters)", set.room, 16);
  ui.textField(x, y + 212, w, 56, "PASSWORD (4 or more characters)", roomPass, 72, true);
  auto start = [&](const char *type) {
    std::string room = narrowU(set.room), pass = narrowU(roomPass);
    if (room.size() < 3) multiNote = "Type a room name with at least 3 letters or numbers.";
    else if (pass.size() < 4) multiNote = "Type a password with at least 4 characters.";
    else {
      set.save();
      net.connect(narrowU(set.server), type, playerName(), room, pass, clampv(set.look, 0, 2));
      multiNote = "Connecting... a sleeping server can take up to a minute.";
    }
  };
  bool busy = net.state == Online::CONNECTING;
  if (ui.button(x, y + 300, 240, 66, "JOIN ROOM", 1, !busy)) start("join");
  if (ui.button(x + 260, y + 300, 240, 66, "CREATE ROOM", 0, !busy)) start("create");
  if (ui.button(x, y + 390, 240, 54, "REFRESH LIST")) net.refreshRooms(narrowU(set.server));
  if (ui.button(x + 260, y + 390, 240, 54, busy ? "CANCEL" : "BACK", 2)) {
    net.leave();
    if (!busy) go(S_MENU);
    multiNote.clear();
  }

  float lx = px + 600, ly = py + 150, lw = pw - 640;
  ui.round(lx, ly, lw, 500, 12, col(6, 10, 24, 220));
  std::vector<RoomInfo> rooms;
  std::string note;
  int online;
  {
    std::lock_guard<std::mutex> g(net.lobby->m);
    rooms = net.lobby->rooms;
    note = net.lobby->note;
    online = net.lobby->online;
  }
  ui.text(lx + 20, ly + 14, "OPEN ROOMS", 24, rgbc(0xffc424), 0, 2);
  if (online >= 0) ui.text(lx + lw - 20, ly + 17, fmt("%d playing now", online), 19, col(150, 220, 170), 2);
  if (rooms.empty()) ui.text(lx + lw / 2, ly + 220, note, 19, col(160, 176, 214), 1);
  for (size_t i = 0; i < rooms.size() && i < 8; i++) {
    const RoomInfo &r = rooms[i];
    float ry = ly + 58 + i * 54.f;
    std::string label = r.code + "   \xC2\xB7   " + fmt("%d/%d", r.players, r.max) + "   \xC2\xB7   " + (r.status == "lobby" ? "waiting" : "playing");
    if (ui.button(lx + 14, ry, lw - 28, 46, label, widen(r.code) == set.room ? 1 : 0)) {
      set.room = widen(r.code);
      multiNote = "Type the password of " + r.code + ", then press JOIN ROOM.";
    }
  }
  if (!rooms.empty()) ui.text(lx + 20, ly + 466, note, 18, col(140, 156, 196));
  ui.text(cx, py + ph - 58, multiNote, 23, rgbc(0xffd66a), 1);
  drawUpdateBanner();
}

inline void App::drawSettings() {
  float W = ui.W, H = ui.H, cx = W / 2;
  ui.rect(0, 0, W, H, col(3, 6, 16, 185));
  float pw = 1320, ph = 950, px = cx - pw / 2, py = (H - ph) / 2;
  ui.roundG(px, py, pw, ph, 18, col(20, 32, 66, 250), col(9, 14, 32, 250));
  ui.frame(px, py, pw, ph, 18, 2, col(120, 150, 230, 120));
  ui.text(px + 40, py + 20, "SETTINGS", 48, rgbc(0xffffff), 0, 4);
  float lx = px + 40, rx = px + 680, w = 600, h = 46, gap = 52, y = py + 120;
  ui.text(lx, py + 88, "PICTURE", 21, rgbc(0xffc424), 0, 3);
  ui.text(rx, py + 88, "CONTROLS AND SOUND", 21, rgbc(0xffc424), 0, 3);
  auto onOff = [](bool b) { return std::string(b ? "On" : "Off"); };
  int d;
  bool gfxChanged = false, sound = false;
  std::string q = set.quality < 0 ? std::string("Auto (") + QUALITY_NAMES[pc.autoQuality()] + ")" : QUALITY_NAMES[set.quality];
  if ((d = ui.selector(lx, y, w, h, "Graphics quality", q))) { set.quality = (set.quality + 1 + d + 5) % 5 - 1; gfxChanged = true; }
  if ((d = ui.selector(lx, y + gap, w, h, "Picture resolution", fmt("%d%%", set.scale)))) { set.scale = clampv(set.scale + d * 10, 50, 150); gfxChanged = true; }
  if ((d = ui.selector(lx, y + gap * 2, w, h, "Vertical sync", onOff(set.vsync)))) set.vsync = !set.vsync;
  static const int CAPS[7] = {0, 30, 60, 90, 120, 144, 240};
  if ((d = ui.selector(lx, y + gap * 3, w, h, "Frame limit", set.fpsCap ? fmt("%d", set.fpsCap) : "None"))) {
    int i = 0;
    for (int k = 0; k < 7; k++) if (CAPS[k] == set.fpsCap) i = k;
    set.fpsCap = CAPS[(i + d + 7) % 7];
  }
  if ((d = ui.selector(lx, y + gap * 4, w, h, "Full screen", onOff(set.fullscreen)))) { set.fullscreen = !set.fullscreen; win.setFullscreen(set.fullscreen); }
  if ((d = ui.selector(lx, y + gap * 5, w, h, "Field of view", fmt("%d\xC2\xB0", set.fov)))) set.fov = clampv(set.fov + d * 4, 62, 98);
  if ((d = ui.selector(lx, y + gap * 6, w, h, "Show frame rate", onOff(set.showFps)))) set.showFps = !set.showFps;
  if ((d = ui.selector(lx, y + gap * 7, w, h, "Bots in solo (next match)", fmt("%d", set.bots)))) set.bots = clampv(set.bots + d * 5, 5, 60);
  if ((d = ui.selector(lx, y + gap * 8, w, h, "Volume", fmt("%d%%", set.volume)))) { set.volume = clampv(set.volume + d * 10, 0, 100); sound = true; }
  if ((d = ui.selector(lx, y + gap * 9, w, h, "Menu music", fmt("%d%%", set.music)))) { set.music = clampv(set.music + d * 10, 0, 100); sound = true; }

  if ((d = ui.selector(rx, y, w, h, "Mouse speed", fmt("%d%%", set.sens)))) set.sens = clampv(set.sens + d * 10, 20, 300);
  if ((d = ui.selector(rx, y + gap, w, h, "Controller look speed", fmt("%d%%", set.padSens)))) set.padSens = clampv(set.padSens + d * 10, 20, 300);
  if ((d = ui.selector(rx, y + gap * 2, w, h, "Invert up and down", onOff(set.invertY)))) set.invertY = !set.invertY;
  if ((d = ui.selector(rx, y + gap * 3, w, h, "Aim assist (controller)", onOff(set.assist)))) set.assist = !set.assist;
  static const char *GYRO[3] = {"Off", "While aiming", "Always"};
  if ((d = ui.selector(rx, y + gap * 4, w, h, "Motion aim (DualSense)", GYRO[set.gyro]))) set.gyro = (set.gyro + d + 3) % 3;
  if ((d = ui.selector(rx, y + gap * 5, w, h, "Vibration", onOff(set.rumble)))) { set.rumble = !set.rumble; sound = true; if (set.rumble) rumble(.6, .6, 200); }
  if ((d = ui.selector(rx, y + gap * 6, w, h, "Adaptive triggers", onOff(set.triggers)))) { set.triggers = !set.triggers; sound = true; }
  if ((d = ui.selector(rx, y + gap * 7, w, h, "Light bar", onOff(set.lights)))) { set.lights = !set.lights; sound = true; }
  ui.textField(rx, y + gap * 8 + 30, w, 50, "MULTIPLAYER SERVER", set.server, 120);
  ui.text(rx, y + gap * 9 + 40, pad.type == 2 ? "DualSense connected." : pad.type == 1 ? "Xbox-style controller connected." : "No controller connected.", 19, col(150, 220, 170));
  if (gfxChanged) applyQuality();
  if (sound) applyAudio();

  float by = py + 660;
  ui.round(px + 40, by, pw - 80, 170, 12, col(6, 10, 24, 220));
  ui.text(px + 64, by + 12, "YOUR PC", 21, rgbc(0xffc424), 0, 3);
  auto row = [&](float x, float yy, const char *k, const std::string &v) {
    ui.text(x, yy, k, 19, col(140, 156, 196));
    ui.text(x + 150, yy, v, 19, rgbc(0xffffff));
  };
  row(px + 64, by + 48, "Graphics", pc.gpu + (pc.warp ? " (software)" : ""));
  row(px + 64, by + 80, "Processor", pc.cpu);
  row(px + 64, by + 112, "Cores used", fmt("%u", pc.cores));
  row(px + 760, by + 48, "Video memory", pc.vramMB >= 1024 ? fmt("%.1f GB", pc.vramMB / 1024.0) : fmt("%llu MB (shares system memory)", (unsigned long long)pc.vramMB));
  row(px + 760, by + 80, "System memory", fmt("%.1f GB", pc.ramMB / 1024.0));
  row(px + 760, by + 112, "Drawing at", fmt("%d x %d, %dx smoothing", ren.sceneW, ren.sceneH, ren.samples));

  int st = updater.state;
  std::string up = st == Updater::CHECKING ? "Checking..." : st == Updater::CURRENT ? "You have the newest version." : st == Updater::DOWNLOADING ? "Downloading an update..."
                   : st == Updater::READY ? "Update ready. Restart to use it." : st == Updater::FAILED ? "Could not check just now." : "";
  ui.text(px + 40, py + ph - 70, "Version " RA_VERSION "   " + up, 19, col(170, 186, 220));
#ifndef RA_STORE
  if (ui.button(px + pw - 650, py + ph - 88, 340, 60, "CHECK FOR UPDATES", 0, st != Updater::CHECKING && st != Updater::DOWNLOADING && st != Updater::READY)) updater.checkNow();
#endif
  if (ui.button(px + pw - 290, py + ph - 88, 250, 60, "DONE", 1)) {
    showSettings = false;
    set.save();
    ui.resetFocus(0);
  }
}

inline void App::drawPause() {
  float W = ui.W, H = ui.H, cx = W / 2;
  ui.rect(0, 0, W, H, col(3, 6, 16, 165));
  bool online = game.mode == MODE_ONLINE;
  ui.text(cx, H * .2f, online ? "MENU" : "PAUSED", 90, rgbc(0xffffff), 1, 8, true);
  if (online) ui.text(cx, H * .2f + 104, "The match carries on while this is open.", 23, col(196, 208, 240), 1);
  float w = 420, x = cx - w / 2, y = H * .42f;
  if (ui.button(x, y, w, 76, "RESUME", 1)) { paused = false; ui.resetFocus(0); }
  if (ui.button(x, y + 96, w, 68, "SETTINGS")) { showSettings = true; ui.resetFocus(0); }
  if (ui.button(x, y + 184, w, 68, online ? "LEAVE MATCH" : "MAIN MENU")) toMenu();
  if (ui.button(x, y + 272, w, 68, "QUIT GAME", 2)) quit = true;
  drawUpdateBanner();
}

inline void App::drawLobby() {
  float W = ui.W, H = ui.H, cx = W / 2;
  float pw = 620, ph = 640, px = cx - pw / 2, py = (H - ph) / 2;
  ui.roundG(px, py, pw, ph, 18, col(20, 32, 66, 244), col(9, 14, 32, 244));
  ui.frame(px, py, pw, ph, 18, 2, col(120, 150, 230, 120));
  ui.text(cx, py + 22, "ROOM  " + net.room, 46, rgbc(0xffffff), 1, 3);
  ui.text(cx, py + 84, net.isHost() ? "You are the host. Start when everyone is in." : "Waiting for the host to start the match.", 21, col(170, 186, 220), 1);
  std::vector<std::pair<std::string, std::string>> rows;
  auto state = [&](const Actor &a) { return a.id == net.hostId ? "HOST" : a.ready ? "READY" : "waiting"; };
  rows.push_back({playerName() + " (you)", state(game.me)});
  for (const Actor &a : game.others) rows.push_back({a.name, state(a)});
  for (size_t i = 0; i < rows.size() && i < 8; i++) {
    float y = py + 130 + i * 44.f;
    ui.round(px + 40, y, pw - 80, 38, 8, col(6, 10, 24, 220));
    ui.text(px + 58, y + 5, rows[i].first, 21, rgbc(0xffffff));
    ui.text(px + pw - 58, y + 5, rows[i].second, 21, rows[i].second == "waiting" ? col(150, 164, 200) : rgbc(0x7cf06a), 2);
  }
  if (net.isHost()) {
    if (ui.button(px + 40, py + ph - 100, 320, 70, "START MATCH", 1)) net.sendStart();
  } else if (ui.button(px + 40, py + ph - 100, 320, 70, readySent ? "NOT READY" : "I'M READY", 1)) {
    readySent = !readySent;
    net.sendReady(readySent);
  }
  if (ui.button(px + pw - 220, py + ph - 100, 180, 70, "LEAVE", 2)) toMenu();
  if (padHit & PB_TRIANGLE) {
    if (net.isHost()) net.sendStart();
    else net.sendReady(readySent = !readySent);
  }
}
