// What you see while playing: crosshair, health, hotbar, compass, maps, storm and messages.
#pragma once
#include "app.hpp"

static inline std::string clockText(double s) {
  int v = (int)std::ceil(std::max(0.0, s));
  return fmt("%d:%02d", v / 60, v % 60);
}

static inline void weaponIcon(UI &ui, int id, float cx, float cy, float s, Col c) {
  auto R = [&](float x, float y, float w, float h) { ui.rect(cx + x * s, cy + y * s, w * s, h * s, c); };
  auto L = [&](float x0, float y0, float x1, float y1, float t) { ui.line(cx + x0 * s, cy + y0 * s, cx + x1 * s, cy + y1 * s, t * s, c); };
  switch (id) {
    case W_PICK:
      L(-16, 18, 10, -10, 5);
      L(-6, -20, 8, -12, 5); L(8, -12, 17, 3, 5); L(8, -12, 2, -6, 4);
      break;
    case W_PISTOL: R(-16, -9, 30, 9); L(-9, -1, -13, 15, 9); R(-3, 0, 3, 6); break;
    case W_SMG: R(-20, -8, 34, 10); R(14, -5, 8, 4); L(-10, 0, -13, 13, 7); R(0, 2, 7, 16); L(-20, -5, -27, 3, 4); break;
    case W_RIFLE: R(-18, -7, 30, 9); R(12, -5, 17, 4); L(-18, -4, -28, 6, 7); L(-6, 1, -9, 13, 6); L(3, 1, 8, 15, 7); R(2, -11, 9, 4); break;
    case W_SHOTGUN: R(-10, -8, 38, 4); R(-10, -3, 34, 4); R(4, 1, 14, 6); L(-10, -5, -27, 8, 9); break;
    case W_SNIPER: R(-14, -4, 28, 7); R(14, -3, 18, 3); L(-14, -1, -28, 9, 8); R(-6, -13, 18, 6); R(-2, -7, 3, 4); R(7, -7, 3, 4); L(-4, 3, -6, 13, 5); break;
    case W_BANDAGE:
      ui.round(cx - 17 * s, cy - 11 * s, 34 * s, 22 * s, 8 * s, rgbc(0xf4efe2));
      ui.rect(cx - 3 * s, cy - 8 * s, 6 * s, 16 * s, rgbc(0xe0443c));
      ui.rect(cx - 8 * s, cy - 3 * s, 16 * s, 6 * s, rgbc(0xe0443c));
      break;
    case W_MEDKIT:
      ui.round(cx - 18 * s, cy - 13 * s, 36 * s, 28 * s, 5 * s, rgbc(0xc93a34));
      ui.rect(cx - 7 * s, cy - 19 * s, 14 * s, 4 * s, rgbc(0xc93a34));
      ui.rect(cx - 4 * s, cy - 9 * s, 8 * s, 20 * s, rgbc(0xffffff));
      ui.rect(cx - 10 * s, cy - 3 * s, 20 * s, 8 * s, rgbc(0xffffff));
      break;
  }
}

inline void App::buildMapTexture() {
  if (mapTexVersion == game.mapVersion && mapTex) return;
  mapTexVersion = game.mapVersion;
  const World &wd = game.map.world;
  int tw = 1600, th = std::max(8, (int)std::lround(tw * wd.h / wd.w));
  std::vector<Col> px((size_t)tw * th);
  double sx = wd.w / tw, sy = wd.h / th;
  for (int y = 0; y < th; y++)
    for (int x = 0; x < tw; x++) {
      Col c = rgbc(0x3f8a45);
      if (wd.hasIsland) {
        double d = landDepth(wd, (x + .5) * sx, (y + .5) * sy);
        c = d > 0 ? rgbc(0x1d78c4) : d > -150 ? rgbc(0xe2ce98) : rgbc(0x3f8a45);
      }
      px[(size_t)y * tw + x] = c;
    }
  auto fill = [&](double x, double y, double w, double h, Col c) {
    int x0 = clampv((int)(x / sx), 0, tw - 1), x1 = clampv((int)std::ceil((x + w) / sx), 0, tw), y0 = clampv((int)(y / sy), 0, th - 1), y1 = clampv((int)std::ceil((y + h) / sy), 0, th);
    for (int j = y0; j < std::max(y1, y0 + 1); j++)
      for (int i = x0; i < std::max(x1, x0 + 1); i++) px[(size_t)j * tw + i] = c;
  };
  for (const Piece &o : game.map.obstacles)
    if (!o.roof) fill(o.x, o.y, o.w, o.h, o.tower ? rgbc(0x59607a) : std::min(o.w, o.h) > 30 ? rgbc(0x7a7d85) : rgbc(0xd9b27c));
  for (const Piece &o : game.map.obstacles)
    if (o.roof) fill(o.x, o.y, o.w, o.h, rgbc(0x8d4a32));
  mapTex = gfx.texture(px.data(), tw, th, DXGI_FORMAT_R8G8B8A8_UNORM, tw * 4);
}

// x, y, w, h: the box on screen. Small map follows you; big map shows everything.
inline void App::drawMinimap(float x, float y, float w, float h, bool big) {
  const World &wd = game.map.world;
  double range = big ? wd.w / 2 : wd.w > 30000 ? 3600 : wd.w > 5000 ? 2200 : wd.w / 2;
  double cx = big ? wd.w / 2 : game.me.x, cy = big ? wd.h / 2 : game.me.y;
  if (!big && wd.w <= 5000) { cx = wd.w / 2; cy = wd.h / 2; }
  double k = w / (2 * range), vh = h / k;
  auto X = [&](double wx) { return (float)(x + w / 2 + (wx - cx) * k); };
  auto Y = [&](double wy) { return (float)(y + h / 2 + (wy - cy) * k); };
  ui.rect(x - 4, y - 4, w + 8, h + 8, col(6, 12, 30, 220));
  ui.clipRect(x, y, w, h);
  ui.rect(x, y, w, h, wd.hasIsland ? rgbc(0x1d78c4) : rgbc(0x3f8a45));
  if (mapTex) ui.image(mapTex, X(0), Y(0), (float)(wd.w * k), (float)(wd.h * k));
  auto inView = [&](double px, double py) { return std::fabs(px - cx) < range + 100 && std::fabs(py - cy) < vh / 2 + 100; };
  StormNow ring;
  if (game.stormCircle(ring)) {
    float rx = X(ring.x), ry = Y(ring.y), rr = (float)std::max(1.0, ring.r * k);
    float far = (float)((wd.w + wd.h) * k + w + h + std::fabs(rx - x) + std::fabs(ry - y));
    ui.arc(rx, ry, rr, rr + far, 0, 6.28319f, col(125, 50, 205, 125), col(125, 50, 205, 125), 128);
    ui.ring(rx, ry, rr, big ? 3.f : 2.5f, col(255, 255, 255), 128);
    if (ring.state != ST_FINAL && ring.next.r > 0) {
      float nx = X(ring.next.x), ny = Y(ring.next.y), nr = (float)(ring.next.r * k);
      for (int i = 0; i < 64; i += 2) ui.arc(nx, ny, nr - 1, nr + 1, i * 6.28319f / 64, (i + 1) * 6.28319f / 64, rgbc(0xe6c8ff), rgbc(0xe6c8ff), 2);
    }
  }
  for (const Piece &b : game.builds)
    if (inView(b.x, b.y)) ui.rect(X(b.x), Y(b.y), std::max(2.f, (float)(b.w * k)), std::max(2.f, (float)(b.h * k)), rgbc(0xf0c68a));
  float dot = big ? 4.f : 4.5f;
  for (const Car &c : game.map.cars)
    if (inView(c.x, c.y) && (!big || wd.w < 30000)) ui.rect(X(c.x) - dot * .8f, Y(c.y) - dot * .5f, dot * 1.6f, dot, rgbc(0x4fc3ff));
  for (const Chest &c : game.map.chests)
    if (inView(c.x, c.y) && !game.chestOpen.count(c.id)) {
      float s = big ? 2.f : 2.5f;
      ui.rect(X(c.x) - s, Y(c.y) - s, s * 2, s * 2, rgbc(0xffc83a));
      ui.rect(X(c.x) - 1, Y(c.y) - 1, 2, 2, rgbc(0xfff06a));
    }
  for (const Actor &a : game.foes())
    if (a.alive && inView(a.x, a.y)) {
      ui.circle(X(a.x), Y(a.y), dot + 1, col(20, 0, 0, 200), 12);
      ui.circle(X(a.x), Y(a.y), dot - .5f, rgbc(0xff4d4d), 12);
    }
  if (big) {
    struct Box { float l, t, r, b; };
    std::vector<Box> used;  // names already written, so no two run into each other
    for (int pass = 0; pass < 2; pass++)  // cities get theirs first
      for (const Town &t : game.map.towns) {
        if ((bool)t.city != (pass == 0)) continue;
        ui.circle(X(t.x), Y(t.y), t.city ? 5.f : 3.5f, rgbc(0xffffff), 12);
        float size = t.city ? 21.f : 16.f, ty = Y(t.y) - (t.city ? 30 : 22), half = ui.measure(t.name, size) / 2 + 4;
        Box box = {X(t.x) - half, ty - 1, X(t.x) + half, ty + size + 2};
        bool clash = false;
        for (const Box &o : used) clash = clash || (box.l < o.r && box.r > o.l && box.t < o.b && box.b > o.t);
        if (clash) continue;
        used.push_back(box);
        ui.text(X(t.x), ty, t.name, size, t.city ? rgbc(0xffffff) : col(214, 232, 214), 1, 0, true);
      }
  }
  float mx = X(game.me.x), my = Y(game.me.y), a = (float)game.me.angle, s = big ? 14.f : 11.f;
  auto P = [&](float ang, float len, float &ox, float &oy) { ox = mx + std::cos(a + ang) * len; oy = my + std::sin(a + ang) * len; };
  float x0, y0, x1, y1, x2, y2;
  P(0, s * 1.35f, x0, y0); P(2.45f, s, x1, y1); P(-2.45f, s, x2, y2);
  ui.tri(x0 + 1, y0 + 2, x1 + 1, y1 + 2, x2 + 1, y2 + 2, col(0, 0, 0, 150));
  ui.tri(x0, y0, x1, y1, x2, y2, rgbc(0xf2e3b4));
  ui.clipNone();
  ui.frame(x - 4, y - 4, w + 8, h + 8, 6, 2, col(150, 180, 255, 130));
}

inline void App::drawBigMap() {
  float W = ui.W, H = ui.H;
  ui.rect(0, 0, W, H, col(3, 6, 16, 190));
  const World &wd = game.map.world;
  float mw = W * .84f, mh = (float)(mw * wd.h / wd.w);
  if (mh > H * .82f) { mh = H * .82f; mw = (float)(mh * wd.w / wd.h); }
  drawMinimap((W - mw) / 2, (H - mh) / 2 + 20, mw, mh, true);
  ui.text(W / 2, (H - mh) / 2 - 38, "ISLAND MAP", 40, rgbc(0xffffff), 1, 6, true);
  ui.text(W / 2, H - 40, "N or Create closes the map", 19, col(170, 186, 220), 1);
}

inline void App::drawScopeView() {
  float W = ui.W, H = ui.H, cx = W / 2, cy = (float)(game.aimRow() / game.viewH * H), r = std::min(H * .46f, W * .47f);
  Col black = col(4, 6, 10, 246);
  ui.arc(cx, cy, r, std::max(W, H) * 1.3f, 0, 6.28319f, black, black, 128);
  ui.ring(cx, cy, r, 9, col(2, 3, 5), 128);
  ui.ring(cx, cy, r - 14, 3, col(0, 0, 0, 90), 128);
  Col line = col(10, 12, 16, 235);
  ui.line(cx - r, cy, cx - 9, cy, 2.4f, line);
  ui.line(cx + 9, cy, cx + r, cy, 2.4f, line);
  ui.line(cx, cy - r, cx, cy - 9, 2.4f, line);
  ui.line(cx, cy + 9, cx, cy + r, 2.4f, line);
  for (int i = 1; i <= 4; i++) {
    float o = r * .14f * i, t = 9;
    ui.line(cx - o, cy - t, cx - o, cy + t, 2, line);
    ui.line(cx + o, cy - t, cx + o, cy + t, 2, line);
    ui.line(cx - t, cy + o, cx + t, cy + o, 2, line);
  }
  ui.circle(cx, cy, 3.5f, rgbc(0xff2a2a), 12);
  double ready = clampv(1 - (game.snipeReady - game.clock) / SNIPER_WAIT, 0.0, 1.0);
  if (ready < 1) {
    ui.round(cx - 90, cy + r * .72f, 180, 10, 5, col(255, 255, 255, 50));
    ui.round(cx - 90, cy + r * .72f, (float)(180 * ready), 10, 5, rgbc(0xffc424));
  }
  if (game.sniperOn()) ui.ring(cx, cy, 22, 3, rgbc(0xff2a2a), 24);
}

inline void App::drawNotices() {
  float y = ui.H - 262;
  for (int i = (int)notices.size() - 1; i >= 0; i--) {
    const Notice &n = notices[i];
    double age = frameNow - n.at;
    if (age > 6500) continue;
    float a = (float)clampv((6500 - age) / 700, 0.0, 1.0);
    float tw = ui.measure(n.text, 21) + 28;
    ui.round(28, y - 4, tw, 34, 8, fade(n.error ? col(110, 30, 34, 220) : col(8, 14, 32, 200), a));
    ui.text(42, y - 1, n.text, 21, fade(n.error ? col(255, 214, 214) : col(232, 240, 255), a));
    y -= 40;
  }
}

inline void App::drawHud(const Cam &cam) {
  float W = ui.W, H = ui.H;
  Game &g = game;
  const Actor &me = g.me;
  buildMapTexture();
  bool lobby = g.mode == MODE_ONLINE && net.status == "lobby";
  auto project = [&](double x, double y, double z, float &sx, float &sy, double &depth) {
    double c = std::cos(cam.angle), s = std::sin(cam.angle), dx = x - cam.x, dy = y - cam.y;
    depth = dx * c + dy * s;
    if (depth < 24) return false;
    double side = -dx * s + dy * c;
    sx = (float)((g.halfW() + side * g.F / depth) / g.viewW * W);
    sy = (float)((cam.horizon - (z - cam.z) * g.F / depth) / g.viewH * H);
    return sx > -100 && sx < W + 100;
  };
  // online bullets are drawn here as bright dots
  if (g.mode == MODE_ONLINE)
    for (const Online::Bullet &b : net.bullets) {
      float sx, sy;
      double d;
      if (project(b.x, b.y, b.z, sx, sy, d) && d < 3000) {
        float r = (float)clampv(1400 / d, 2.0, 9.0);
        ui.circle(sx, sy, r * 1.8f, col(255, 190, 80, 80), 10);
        ui.circle(sx, sy, r, col(255, 236, 170), 10);
      }
    }
  // health bars and names over fighters you can see
  {
    int shown = 0;
    double limit = g.mode == MODE_SOLO ? 1500 : 4000;
    for (const Actor &a : g.foes()) {
      if (!a.alive || shown >= 12) continue;
      if (std::fabs(a.x - cam.x) > limit || std::fabs(a.y - cam.y) > limit) continue;
      float sx, sy;
      double depth;
      if (!project(a.x, a.y, a.z + BODY + 10, sx, sy, depth) || depth > limit) continue;
      double dx = a.x - cam.x, dy = a.y - cam.y, dist = hypot2(dx, dy), ang = std::atan2(dy, dx);
      PieceList l;
      g.along(cam.x, cam.y, ang, dist, l);
      if (rayHit(l, cam.x, cam.y, cam.z, ang, (a.z + BODY - 12 - cam.z) / std::max(1.0, dist), dist - 20).piece) continue;
      shown++;
      float bw = (float)clampv(52000 / depth, 34.0, 96.0);
      ui.rect(sx - bw / 2 - 1, sy - 1, bw + 2, 8, col(0, 0, 0, 170));
      ui.rect(sx - bw / 2, sy, bw * (float)clampv(a.hp / 100, 0.0, 1.0), 6, rgbc(0xff5050));
      if (g.mode == MODE_ONLINE || depth < 700) ui.text(sx, sy - 27, a.name, 19, rgbc(0xffffff), 1, 0, true);
    }
  }
  // damage and storm colouring
  if (g.outside) ui.rect(0, 0, W, H, col(120, 40, 200, (int)(52 + 14 * std::sin(frameNow / 230))));
  if (g.hurt > 0) {
    int a = (int)clampv(g.hurt * 700, 0.0, 200.0);
    Col c = col(230, 20, 20, a), z = col(230, 20, 20, 0);
    ui.gradV(0, 0, W, 180, c, z);
    ui.gradV(0, H - 180, W, 180, z, c);
    ui.gradH(0, 0, 220, H, c, z);
    ui.gradH(W - 220, 0, 220, H, z, c);
  }
  if (g.scoped) drawScopeView();

  float cx = W / 2, cy = (float)(g.aimRow() / g.viewH * H);
  if (!g.scoped && me.alive && !lobby) {
    bool on = g.weapon == W_SNIPER && g.sniperOn();
    Col c = on ? rgbc(0xff3030) : g.flash > 0 ? rgbc(0xffe08a) : rgbc(0xffffff);
    float t = on ? 4.f : 2.5f, gap = 8 + (float)(g.bloom * 420) + (me.moveAmt > .5 ? 4 : 0) + (g.ads ? -3 : 0), len = 11;
    Col sh = col(0, 0, 0, 120);
    ui.rect(cx - gap - len - 1, cy - t / 2 - 1, len + 2, t + 2, sh); ui.rect(cx + gap - 1, cy - t / 2 - 1, len + 2, t + 2, sh);
    ui.rect(cx - t / 2 - 1, cy - gap - len - 1, t + 2, len + 2, sh); ui.rect(cx - t / 2 - 1, cy + gap - 1, t + 2, len + 2, sh);
    ui.rect(cx - gap - len, cy - t / 2, len, t, c); ui.rect(cx + gap, cy - t / 2, len, t, c);
    ui.rect(cx - t / 2, cy - gap - len, t, len, c); ui.rect(cx - t / 2, cy + gap, t, len, c);
    ui.circle(cx, cy, on ? 3.5f : 2, c, 10);
  }
  if (frameNow - hitAt < 220) {
    Col c = hitKill ? rgbc(0xff3b30) : hitHead ? rgbc(0xffd23f) : rgbc(0xffffff);
    float r0 = 9, r1 = hitKill ? 27.f : 20.f;
    for (int i = 0; i < 4; i++) {
      float ax = (i & 1) ? 1.f : -1.f, ay = (i & 2) ? 1.f : -1.f;
      ui.line(cx + ax * r0, cy + ay * r0, cx + ax * r1, cy + ay * r1, hitKill ? 4.5f : 3.f, c);
    }
  }

  // compass
  {
    float cw = 620, x0 = cx - cw / 2, y = 20;
    ui.gradH(x0, y, cw / 2, 34, col(6, 10, 24, 0), col(6, 10, 24, 170));
    ui.gradH(x0 + cw / 2, y, cw / 2, 34, col(6, 10, 24, 170), col(6, 10, 24, 0));
    double head = std::fmod(g.me.angle * 180 / PI + 90 + 3600, 360.0);
    static const char *NAMES[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int deg = 0; deg < 360; deg += 15) {
      double d = std::fmod(deg - head + 540, 360.0) - 180;
      if (std::fabs(d) > 75) continue;
      float x = cx + (float)(d * cw / 160);
      float a = (float)(1 - std::fabs(d) / 80);
      if (deg % 45 == 0) ui.text(x, y + 4, NAMES[deg / 45], deg % 90 == 0 ? 24.f : 19.f, fade(rgbc(deg == 0 ? 0xffc424 : 0xffffff), a), 1, 0, true);
      else ui.rect(x - 1, y + 12, 2, 10, fade(rgbc(0xc8d4f0), a * .8));
    }
    ui.tri(cx - 7, y - 3, cx + 7, y - 3, cx, y + 7, rgbc(0xffc424));
  }

  // minimap with the storm clock under it
  float mw = 300, mh = 200;
  drawMinimap(28, 28, mw, mh, false);
  StormNow ring;
  if (!lobby && g.stormCircle(ring)) {
    std::string s = ring.state == ST_WAIT ? fmt("CIRCLE %d  \xC2\xB7  CLOSES IN ", ring.phase) + clockText(ring.left)
                    : ring.state == ST_SHRINK ? fmt("CIRCLE %d CLOSING  \xC2\xB7  ", ring.phase) + clockText(ring.left) : "FINAL CIRCLE";
    ui.round(24, 240, mw + 8, 34, 8, col(30, 12, 56, 215));
    ui.text(28 + mw / 2 + 4, 243, s, 19, rgbc(0xe6d4ff), 1, 1);
    if (g.outside) ui.text(cx, 150, fmt("IN THE STORM  \xC2\xB7  -%d HP/S  \xC2\xB7  RUN TO THE CIRCLE", (int)ring.dps), 30, rgbc(0xe9c8ff), 1, 1, true);
  }

  // scoreboard
  {
    std::vector<std::pair<int, std::string>> board;
    board.push_back({me.k, playerName() + " (you)"});
    int alive = me.alive ? 1 : 0;
    for (const Actor &a : g.foes()) {
      board.push_back({a.k, a.name});
      if (a.alive) alive++;
    }
    std::stable_sort(board.begin(), board.end(), [](auto &a, auto &b) { return a.first > b.first; });
    float x = W - 300, y = 24;
    ui.round(x, y, 276, 52, 8, col(8, 14, 32, 215));
    ui.text(x + 18, y + 4, fmt("%d", me.k), 40, rgbc(0xffc424));
    ui.text(x + 24 + ui.measure(fmt("%d", me.k), 40), y + 17, "ELIMINATIONS", 18, col(200, 212, 240), 0, 1);
    ui.text(x + 260, y + 17, fmt("%d IN", alive), 18, col(150, 170, 210), 2);
    y += 60;
    int n = std::min<int>(7, (int)board.size());
    ui.round(x, y, 276, n * 27.f + 12, 8, col(8, 14, 32, 160));
    for (int i = 0; i < n; i++) {
      bool mine = board[i].second == playerName() + " (you)";
      Col c = mine ? rgbc(0xffd66a) : col(214, 224, 246);
      ui.text(x + 14, y + 6 + i * 27, fmt("%d.", i + 1), 19, c);
      ui.text(x + 46, y + 6 + i * 27, board[i].second, 19, c);
      ui.text(x + 262, y + 6 + i * 27, fmt("%d", board[i].first), 19, c, 2);
    }
    y += n * 27 + 24;
    for (const Notice &k : killFeed) {
      double age = frameNow - k.at;
      if (age > 4500) continue;
      float a = (float)clampv((4500 - age) / 600, 0.0, 1.0);
      ui.text(W - 28, y, k.text, 21, fade(rgbc(0xffffff), a), 2, 0, true);
      y += 30;
    }
  }

  // health and materials
  {
    float x = 28, y = H - 110;
    ui.round(x, y, 430, 82, 10, col(8, 14, 32, 210));
    ui.text(x + 18, y + 8, "HP", 21, col(170, 186, 220));
    ui.text(x + 412, y + 2, fmt("%d", (int)std::lround(std::max(0.0, me.hp))), 34, rgbc(0xffffff), 2);
    double hp = clampv(me.hp / 100, 0.0, 1.0);
    ui.round(x + 18, y + 46, 394, 20, 6, col(255, 255, 255, 36));
    Col top = hp > .66 ? rgbc(0x7cf06a) : hp > .33 ? rgbc(0xffb83a) : rgbc(0xff5a4a);
    if (hp > .01) ui.roundG(x + 18, y + 46, (float)(394 * hp), 20, 6, top, mixc(top, rgbc(0x000000), .3));
    if (g.canBuild()) {
      ui.round(x, y - 52, 230, 44, 10, col(8, 14, 32, 210));
      ui.rect(x + 16, y - 40, 26, 7, rgbc(0xc98d4b));
      ui.rect(x + 16, y - 30, 26, 7, rgbc(0xb87a3c));
      ui.rect(x + 16, y - 20, 26, 7, rgbc(0xa66a30));
      ui.text(x + 54, y - 46, fmt("%d", (int)me.mats), 30, rgbc(0xffffff));
      ui.text(x + 214, y - 41, "WOOD", 18, col(170, 186, 220), 2, 1);
    }
  }

  // weapon and ammo
  if (me.alive && !lobby) {
    float x = W - 28, y = H - 118;
    const WeaponDef &w = WEAP[g.weapon];
    std::string big, sub;
    double bar = -1;
    if (g.driving) { big = "DRIVING"; sub = "F or Circle to get out"; }
    else if (g.buildMode) { big = "BUILD"; sub = "Fire to place  \xC2\xB7  Q to stop"; }
    else if (g.mode == MODE_ONLINE) { big = w.name; sub = g.weapon == W_SNIPER ? "Right mouse or L2 for the scope" : "Press 2 for the sniper"; }
    else if (w.kind == K_PICK) { big = "PICKAXE"; sub = "Hit walls to collect wood"; }
    else if (w.kind == K_HEAL) {
      big = fmt("x%d", g.inv[g.sel].n);
      sub = g.healing >= 0 ? std::string("Using ") + w.name + "..." : std::string(w.name) + "  \xC2\xB7  hold fire";
      if (g.healing >= 0) bar = clampv((g.clock - g.healStart) / std::max(1.0, g.healUntil - g.healStart), 0.0, 1.0);
    } else {
      big = fmt("%d / %d", g.ammo[g.weapon], w.mag);
      sub = w.name;
      if (g.reloadUntil > g.clock) { sub = "Reloading..."; bar = clampv(1 - (g.reloadUntil - g.clock) / std::max(1.0, w.reload), 0.0, 1.0); }
    }
    bool low = g.mode == MODE_SOLO && w.kind == K_GUN && !g.buildMode && !g.driving && g.ammo[g.weapon] <= std::max(1, w.mag / 5);
    ui.text(x, y, big, 54, low ? rgbc(0xff6a5a) : rgbc(0xffffff), 2, 0, true);
    ui.text(x, y + 66, sub, 21, col(200, 214, 244), 2, 0, true);
    if (bar >= 0) {
      ui.round(x - 220, y - 14, 220, 9, 4, col(255, 255, 255, 46));
      ui.round(x - 220, y - 14, (float)(220 * bar), 9, 4, rgbc(0xffc424));
    }
  }

  // hotbar, or the building pieces
  if (me.alive && !lobby) {
    if (g.buildMode) {
      static const int ORDER[4] = {PK_WALL, PK_FLOOR, PK_RAMP, PK_ROOF};
      static const char *LABEL[4] = {"Z  WALL", "X  FLOOR", "C  RAMP", "V  ROOF"};
      float bw = 150, x = cx - bw * 2 - 15, y = H - 98;
      for (int i = 0; i < 4; i++) {
        bool on = g.buildPiece == ORDER[i];
        ui.round(x + i * (bw + 10), y, bw, 68, 10, on ? col(40, 110, 220, 235) : col(8, 14, 32, 210));
        if (on) ui.frame(x + i * (bw + 10), y, bw, 68, 10, 3, rgbc(0xffffff));
        ui.text(x + i * (bw + 10) + bw / 2, y + 12, LABEL[i], 24, rgbc(0xffffff), 1);
        ui.text(x + i * (bw + 10) + bw / 2, y + 44, "10 wood", 17, col(180, 196, 230), 1);
      }
    } else {
      int slots = g.mode == MODE_SOLO ? 7 : 2;
      float s = 88, x = cx - (slots * (s + 8) - 8) / 2, y = H - 116;
      for (int i = 0; i < slots; i++) {
        int id = g.mode == MODE_SOLO ? g.inv[i].id : (i == 0 ? W_RIFLE : W_SNIPER);
        bool sel = g.mode == MODE_SOLO ? i == g.sel : g.weapon == id;
        float sx = x + i * (s + 8), sy = sel ? y - 8 : y;
        Col rar = id >= 0 ? rgbc(WEAP[id].rar) : col(90, 100, 128);
        ui.roundG(sx, sy, s, s, 10, id >= 0 ? fade(mixc(rar, col(8, 12, 28), .55), .93) : col(8, 14, 32, 150), col(8, 14, 32, id >= 0 ? 232 : 150));
        ui.frame(sx, sy, s, s, 10, sel ? 3.5f : 1.5f, sel ? rgbc(0xffffff) : fade(rar, .75));
        ui.text(sx + 9, sy + 3, fmt("%d", i + 1), 17, col(210, 222, 250));
        if (id >= 0) {
          weaponIcon(ui, id, sx + s / 2, sy + s / 2, 1.15f, rgbc(0xeef3ff));
          if (g.mode == MODE_SOLO && WEAP[id].kind == K_GUN) ui.text(sx + s - 8, sy + s - 24, fmt("%d", g.ammo[id]), 18, rgbc(0xffffff), 2, 0, true);
          if (WEAP[id].kind == K_HEAL) ui.text(sx + s - 8, sy + s - 24, fmt("x%d", g.inv[i].n), 18, rgbc(0xffffff), 2, 0, true);
          ui.rect(sx + 8, sy + s - 5, s - 16, 3, rar);
        }
      }
    }
  }

  // big messages
  if (frameNow - bannerAt < 2600 && !banner.empty()) {
    float a = (float)clampv((2600 - (frameNow - bannerAt)) / 500, 0.0, 1.0);
    bool died = banner.find("ELIMINATED BY") == 0 || banner.find("STORM") != std::string::npos;
    ui.text(cx, H * .68f, banner, died ? 44.f : 34.f, fade(died ? rgbc(0xff7a6a) : rgbc(0xffd66a), a), 1, 2, true);
  }
  if (!me.alive && !lobby) ui.text(cx, H * .4f, "RESPAWNING...", 54, rgbc(0xffffff), 1, 6, true);
  if (frameNow - jobStart < 14000 && g.mode == MODE_SOLO && !paused && !showMap && !isShot()) {
    const char *help = usingPad ? "Sticks move and look  \xC2\xB7  R2 fire  \xC2\xB7  L2 aim  \xC2\xB7  L1 R1 weapons  \xC2\xB7  Triangle build  \xC2\xB7  Create map  \xC2\xB7  Options pause"
                                : "WASD move  \xC2\xB7  Mouse aim  \xC2\xB7  Left click fire  \xC2\xB7  Right click scope  \xC2\xB7  1-7 weapons  \xC2\xB7  Z X C V build  \xC2\xB7  N map  \xC2\xB7  Esc pause";
    float a = (float)clampv((14000 - (frameNow - jobStart)) / 1000, 0.0, 1.0);
    float tw = ui.measure(help, 19) + 40;
    ui.round(cx - tw / 2, H - 176, tw, 34, 8, fade(col(8, 14, 32, 205), a));
    ui.text(cx, H - 173, help, 19, fade(col(220, 230, 255), a), 1);
  }
  drawNotices();
}

inline void App::fpsAndStats(double dt) {
  (void)dt;
  fpsFrames++;
  if (frameNow - fpsSince >= 500) {
    fps = fpsFrames * 1000.0 / (frameNow - fpsSince);
    fpsFrames = 0;
    fpsSince = frameNow;
    // on Auto, trade a little sharpness for smoothness when the card cannot keep up
    bool slow = set.quality < 0 && screen == S_PLAY && !paused && win.focused && fps < 42 && ren.q.renderScale > .62 && args.screenshot.empty() && !args.autotest;
    if (!slow) slowSince = 0;
    else if (slowSince == 0) slowSince = frameNow;
    else if (frameNow - slowSince > 4000) {
      ren.q.renderScale -= .12;
      slowSince = 0;
      say("Lowered the picture resolution a little to keep the game smooth.");
    }
  }
  if (set.showFps && screen != S_LOADING) ui.text(screen == S_PLAY ? 352.f : ui.W - 24, screen == S_PLAY ? 28.f : ui.H - 70, fmt("%d FPS", (int)std::lround(fps)), 19, rgbc(0x8cff9a), screen == S_PLAY ? 0 : 2, 0, true);
}
