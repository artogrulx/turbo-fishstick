// Pictures for store pages, taken by the game itself (--screenshot with --scene shot1..shot5, art, logo).
// Each shot is one moment of play, set up with things the game can really do, then held still.
#pragma once
#include "app.hpp"
#include "menus.hpp"

inline void App::stageShot(int n) {
  Game &g = game;
  static const char *places[] = {"San Francisco", "New York", "Denver", "Miami", "Chicago"};
  const Town *town = &g.map.towns.front();
  for (const Town &t : g.map.towns)
    if (t.name == places[(n - 1) % 5]) town = &t;
  notices.clear();
  g.clock += 20000;  // past the opening tips
  g.me.inv = 0;
  g.me.mats = 420;
  g.me.look = (n == 4 || n == 5) ? 1 : 0;
  for (int id : {W_RIFLE, W_SHOTGUN, W_SNIPER, W_SMG, W_BANDAGE, W_MEDKIT}) g.giveItem(id, 3);
  auto hold = [&](int weapon) {
    for (int i = 0; i < 7; i++)
      if (g.inv[i].id == weapon) g.setSlot(i, true);
  };
  // a street running into town from the open ground to its west (not the middle one: a tower ends that)
  g.me.x = town->x - 1450;
  g.me.y = town->y + 300;
  g.me.z = 0;
  g.me.angle = 0;
  g.pitch = 0;
  auto foe = [&](int i, double ahead, double side, int weapon, bool walking) {
    Actor &b = g.bots[i];
    b.x = b.lx = g.me.x + ahead;
    b.y = b.ly = g.me.y + side;
    b.z = 0;
    b.angle = 3.14159265;  // facing you
    b.alive = true;
    b.hp = 100;
    b.look = i % 3;
    b.weapon = weapon;
    b.moveAmt = walking ? 1 : 0;
    b.phase = walking ? 1.2 + i : 0;
  };
  auto build = [&](double angle, int kind) {
    Piece p = buildSpot(g.me.x, g.me.y, g.me.z, angle, kind, g.builds);
    p.hp = 100;
    g.builds.push_back(p);
  };
  if (n == 1) {  // a fight in the street
    hold(W_RIFLE);
    foe(0, 270, 18, W_RIFLE, true);
    foe(1, 460, -22, W_SHOTGUN, true);
    foe(2, 700, 6, W_SMG, false);
    g.lastShot = -1e9;
    g.shoot();
    g.flash = 0;  // held still, the muzzle flash would hide who you are shooting at
    const Actor &b = g.bots[1];
    g.tracers.push_back({b.x - 30, b.y, 70, g.me.x + 170, g.me.y - 70, 60, g.clock + 1e9});
  } else if (n == 2) {  // building cover out on the grass
    hold(W_RIFLE);
    g.me.x -= 500;
    foe(0, 560, 90, W_RIFLE, true);
    auto put = [&](double ahead, double side, double angle, int kind) {
      Piece p = buildSpot(g.me.x + ahead, g.me.y + side, 0, angle, kind, g.builds);
      p.hp = 100;
      g.builds.push_back(p);
    };
    put(150, -130, 0, PK_WALL);
    put(150, -40, 0, PK_WALL);
    put(70, 120, 0, PK_RAMP);
    g.buildMode = true;
    g.buildPiece = PK_FLOOR;
  } else if (n == 3) {  // through the sniper scope
    hold(W_SNIPER);
    foe(0, 620, 0, W_RIFLE, false);
    foe(1, 900, 24, W_SMG, true);
    g.scoped = g.ads = true;
  } else if (n == 4) {  // loot on the way into town
    hold(W_PICK);
    g.map.chests.push_back({g.me.x + 190, g.me.y - 44, 0, 3, (int)g.map.chests.size()});
    g.map.chests.push_back({g.me.x + 250, g.me.y + 52, 0, 2, (int)g.map.chests.size()});
    foe(0, 800, 10, W_RIFLE, true);
  } else {  // driving
    hold(W_RIFLE);
    g.me.angle = .12;
    if (!g.map.cars.empty()) {
      Car &c = g.map.cars[0];
      c.x = g.me.x;
      c.y = g.me.y;
      c.angle = g.me.angle;
      g.carIndex = 0;
      g.driving = true;
    }
    foe(0, 560, -8, W_RIFLE, true);
  }
}

// The store's title pictures: the home scene with the name on it, or the name alone ("logo").
inline void App::drawArt() {
  float W = ui.W, H = ui.H;
  bool logo = args.scene == L"logo-black" || args.scene == L"logo-white";
  if (logo) {
    int v = args.scene == L"logo-white" ? 255 : 0;
    ui.rect(0, 0, W, H, col(v, v, v));
  } else if (args.scene == L"art-hero")
    return;  // Steam wants this one without words
  bool tall = !logo && W < H;
  float room = logo ? W * .9f : tall ? W * .86f : W * .5f;
  float size = 100 * room / ui.measure("RIDGELINE", 100, 4);
  size = std::min(size, H * (logo ? .55f : tall ? .2f : .36f));
  float cx = logo || tall ? W / 2 : W * .05f + room / 2;
  float y = logo ? H / 2 - size * .72f : tall ? H * .06f : H / 2 - size * .72f;
  if (tall) ui.gradV(0, 0, W, H * .42f, col(4, 8, 22, 235), col(4, 8, 22, 0));
  else if (!logo) ui.gradH(0, 0, W * .74f, H, col(4, 8, 22, 228), col(4, 8, 22, 0));
  float off = std::max(3.f, size * .05f);
  ui.text(cx + off, y + off, "RIDGELINE", size, col(0, 0, 0, 190), 1, 4);
  ui.text(cx, y, "RIDGELINE", size, rgbc(0xffffff), 1, 4);
  float sub = size * .46f, sy = y + size * 1.06f, spread = sub * .5f;
  ui.text(cx + off, sy + off, "ARENA", sub, col(0, 0, 0, 190), 1, spread);
  ui.text(cx, sy, "ARENA", sub, rgbc(0xffc424), 1, spread);
}

// Turns the fighter in the home scene to where this picture's shape wants them.
inline Cam App::artCam() {
  double aspect = (double)win.cw / std::max(1, win.ch);
  double at = args.scene == L"art-hero" || aspect < 1 ? .5 : aspect > 2.3 ? .8 : .75;  // 0 is the left edge
  double turn = -std::atan((at - .5) * game.viewW / game.F);
  // out at the edge of town, so the town is behind the fighter instead of one wall beside them
  for (const Town &t : game.map.towns)
    if (t.name == "San Francisco") {
      game.me.x = t.x - 1400;
      game.me.y = t.y + 600;
    }
  return {game.me.x - 290, game.me.y, 80, turn, game.aimRow()};
}
