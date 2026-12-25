// The game itself: the fighter, the bots, weapons, chests, building, cars, the storm and the camera.
#pragma once
#include "world.hpp"

enum WeaponId { W_PICK = 0, W_PISTOL, W_SMG, W_RIFLE, W_SHOTGUN, W_SNIPER, W_BANDAGE, W_MEDKIT, W_COUNT };
enum WeaponKind { K_PICK, K_GUN, K_HEAL };
struct WeaponDef {
  int kind;
  const char *name, *tag;
  uint32_t rar;  // 0xRRGGBB
  int mag; double reload, rate, dmg; int pellets; double spread, range, fall, span, mn, gs, heal, mx, time, noise;
};
static const WeaponDef WEAP[W_COUNT] = {
    {K_PICK, "Pickaxe", "", 0x9aa3b5, 0, 0, 430, 22, 0, 0, 108, 0, 1, 1, 1, 0, 0, 0, 300},
    {K_GUN, "Pistol", "PST", 0xaab0b8, 12, 700, 260, 24, 1, .006, 900, 300, 1800, .45, .62, 0, 0, 0, 800},
    {K_GUN, "SMG", "SMG", 0x4fd04a, 32, 950, 85, 13, 1, .03, 800, 200, 1000, .4, .82, 0, 0, 0, 1100},
    {K_GUN, "Assault Rifle", "AR", 0x4aa3ff, 30, 850, 170, 34, 1, .004, 780, 300, 1600, .45, 1, 0, 0, 0, 1200},
    {K_GUN, "Shotgun", "SHG", 0xb46bff, 5, 1300, 850, 13, 8, .12, 520, 120, 520, .3, 1.08, 0, 0, 0, 1350},
    {K_GUN, "Sniper Rifle", "SNP", 0xffb82e, 5, 1400, 1300, 1000, 1, 0, 90000, 0, 1, 1, 1, 0, 0, 0, 2100},
    {K_HEAL, "Bandage", "", 0xaab0b8, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 15, 75, 1500, 0},
    {K_HEAL, "Med Kit", "", 0x4aa3ff, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 100, 100, 3500, 0},
};

enum Mode { MODE_HOME, MODE_SOLO, MODE_ONLINE };
enum BotState { B_WANDER, B_ALERT, B_FIGHT };

struct Actor : Body {
  std::string id, name;
  double angle = 0, hp = 100;
  int k = 0, d = 0;
  bool alive = true, air = false, ready = false;
  double inv = 0, shotAt = -1e9, mats = 0;
  int look = -1, weapon = W_RIFLE;
  double tx = 0, ty = 0, tz = 0;
  bool hasTarget = false;
  // animation
  double phase = 0, lx = 0, ly = 0, moveAmt = 0;
  // bot brain
  int state = B_WANDER, tg = -2;  // -1 is you, -2 nobody yet
  double aware = 0, lastHp = 100, think = 0, move = 0, cooldown = 500, react = 0, lostAt = 0, ax = 0, ay = 0, alertUntil = 0, tgAt = 0, respawnAt = 0;
  bool hop = false;
};

struct Slot { int id = -1, n = 0; };

enum EventKind { EV_NOTIFY, EV_ERROR, EV_BURST, EV_THUMP, EV_TONE, EV_SHOT, EV_HURT, EV_KILL, EV_HIT, EV_CHEST, EV_IMPACT, EV_PUFF, EV_BANNER };
struct Event {
  int kind;
  std::string text;
  double a = 0, b = 0, c = 0, d = 0;  // meaning depends on the kind
};

struct Controls {
  double moveF = 0, moveS = 0;  // forward, right: -1..1
  double lookX = 0, lookY = 0;  // radians this frame (already scaled by sensitivity)
  bool fire = false, firePressed = false, jump = false, dash = false, reload = false, drive = false, scope = false;
  int slot = -1, cycle = 0, piece = -1, buildCycle = 0;
  bool buildToggle = false, view = false, dance = false;
};

struct Tracer { double fx, fy, fz, tx, ty, tz, until; };
struct Cam { double x, y, z, angle, horizon; };
struct Broken { double x, y, tol; int axis; };

static const char *BOT_NAMES[60] = {"VULTURE", "BRAVO", "ECHO", "FALCON", "RAVEN", "VIPER", "MOSS", "ONYX", "JUNO", "ASH", "KIRA", "NOVA", "RAZOR", "TITAN", "GHOST",
    "COBRA", "DINGO", "EMBER", "FROST", "GRIM", "HAWK", "IVY", "JADE", "KODA", "LYNX", "MAKO", "NOX", "ORCA", "PIKE", "QUILL", "REX", "SAGE", "TALON", "UMBRA",
    "VEGA", "WRAITH", "XENO", "YETI", "ZEPH", "BLITZ", "CINDER", "DRIFT", "FLUX", "GLITCH", "HEX", "INK", "JOLT", "KRAKEN", "LOTUS", "MIRAGE", "NIMBUS", "OPAL",
    "PIXEL", "QUAKE", "RIPTIDE", "STORMY", "TUNDRA", "VORTEX", "WOLF", "ZINC"};

struct Game {
  // ---- settings the game reads ----
  double baseF = 332.4, viewW = 400, viewH = 225;  // virtual picture used by the projection
  int myLook = 0, botCount = 60;
  double assist = 0;  // aim assist strength (controller only)
  bool thirdPerson = true;

  // ---- state ----
  int mode = MODE_HOME;
  double clock = 1000;  // milliseconds of game time; stops while paused
  Actor me;
  std::vector<Actor> bots, others;  // others = online players except you
  MapData map;
  PieceIndex index;
  std::vector<Piece> builds, walls;
  std::unordered_set<int> chestOpen;
  std::unordered_map<int, double> chestRestock;
  StormPlan storm;
  bool hasStorm = false;
  double stormStart = 0;
  int mapVersion = 0;  // bumps whenever the static world changes (the renderer rebuilds its meshes)

  Slot inv[7];
  int sel = 0, weapon = W_PICK, ammo[W_COUNT] = {0};
  bool buildMode = false, scoped = false, ads = false, onlineRoom = false, driving = false, camTight = false, outside = false;
  int buildPiece = PK_WALL, carIndex = -1;
  double F = 332.4, pitch = 0, flash = 0, hurt = 0, recoilY = 0, bloom = 0, lastShot = -1e9, lastBuild = -1e9, lastSwing = -1e9, swingUntil = 0;
  double snipeReady = 0, reloadUntil = 0, dashUntil = 0, dashReady = 0, healStart = 0, healUntil = 0, pendingKick = 0, danceStart = -1e9;
  int reloadWeapon = 0, healing = -1, stepCount = 0;
  bool wasAir = false, assistLock = false;
  std::vector<Tracer> tracers;
  std::vector<Broken> broken;
  struct { double x, y, at, r; } noise{0, 0, -1e9, 0};
  std::vector<Event> events;

  // ---------- helpers ----------
  void emit(int kind, const std::string &text = "", double a = 0, double b = 0, double c = 0, double d = 0) { events.push_back({kind, text, a, b, c, d}); }
  void notify(const std::string &s) { emit(EV_NOTIFY, s); }
  void burst(double freq, double dur, double vol) { emit(EV_BURST, "", freq, dur, vol); }
  void thump(double freq, double dur, double vol) { emit(EV_THUMP, "", freq, dur, vol); }
  void tone(double freq, double dur, double delay = 0) { emit(EV_TONE, "", freq, dur, delay); }
  double aimRow() const { return std::floor(viewH * .48); }
  double halfW() const { return viewW / 2; }

  void near(double x, double y, double r, PieceList &out) const {
    index.near(x, y, r, out);
    for (const Piece &b : builds)
      if (b.x < x + r && b.x + b.w > x - r && b.y < y + r && b.y + b.h > y - r) out.push_back(&b);
  }
  // Everything a line of the given length could touch.
  void along(double x, double y, double angle, double mx, PieceList &out) const {
    double dx = std::cos(angle), dy = std::sin(angle);
    if (mx <= 3200) { near(x + dx * mx / 2, y + dy * mx / 2, mx / 2 + 40, out); return; }
    size_t start = out.size();
    for (double t = 0; t < mx; t += 1000) {
      double cx = x + dx * (t + 500), cy = y + dy * (t + 500);
      if (cx < -700 || cy < -700 || cx > map.world.w + 700 || cy > map.world.h + 700) break;
      near(cx, cy, 540, out);
    }
    std::sort(out.begin() + start, out.end());
    out.erase(std::unique(out.begin() + start, out.end()), out.end());
  }
  bool isBlocked(double x, double y, double r = RAD, double z = 0) const {
    if (!onLand(map.world, x, y, r)) return true;
    PieceList l;
    near(x, y, r + 40, l);
    for (const Piece *o : l) if (bumps(*o, x, y, z, r)) return true;
    return false;
  }

  void setMap(MapData &&m) {
    map = std::move(m);
    for (size_t i = 0; i < map.obstacles.size(); i++) if (map.obstacles[i].c < 0) map.obstacles[i].c = (int)(i % 3);
    index.build(map.obstacles, map.world);
    walls.clear();
    builds.clear();
    chestOpen.clear();
    chestRestock.clear();
    broken.clear();
    tracers.clear();
    hasStorm = false;
    driving = false;
    carIndex = -1;
    mapVersion++;
  }

  bool stormCircle(StormNow &out) const {
    if (!hasStorm) return false;
    out = stormAt(storm, (clock - stormStart) / 1000);
    return true;
  }
  void startStorm(uint32_t seed, double age = 0) {
    storm = stormPlan(map.world, seed);
    hasStorm = true;
    stormStart = clock - age * 1000;
  }

  // ---------- spawning ----------
  Spot spawnPoint(double away) {
    StormNow c;
    bool has = stormCircle(c);
    auto clear = [&](double x, double y) { return !isBlocked(x, y) && hypot2(me.x - x, me.y - y) > away; };
    if (has && c.r < 2000)
      for (int i = 0; i < 60; i++) {
        double a = frand(0, PI * 2), d = std::sqrt(frand()) * c.r * .9, x = c.x + std::cos(a) * d, y = c.y + std::sin(a) * d;
        if (clear(x, y)) return {x, y};
      }
    for (int i = 0; i < 80 && !map.spawns.empty(); i++) {
      Spot s = map.spawns[(size_t)(frand() * map.spawns.size())];
      double x = s.x + frand(-45, 45), y = s.y + frand(-45, 45);
      if (clear(x, y)) return {x, y};
    }
    return map.spawns.empty() ? Spot{map.world.w / 2, map.world.h / 2} : map.spawns[0];
  }

  // The quiet backdrop behind the main menu.
  void startHome(MapData &&m) {
    setMap(std::move(m));
    mode = MODE_HOME;
    bots.clear();
    others.clear();
    buildMode = scoped = ads = camTight = false;
    F = baseF;
    pitch = 0;
    me = Actor();
    me.name = "YOU";
    if (!map.towns.empty()) {
      // stand in the street of the biggest town, looking across it
      const Town *best = &map.towns[0];
      for (const Town &t : map.towns) if (t.city) { best = &t; if (t.name == "San Francisco") break; }
      me.x = best->x - 500;
      me.y = best->y;  // the middle of a street; houses start about 27 units either side
      // slide along it until nothing stands between the menu camera and the fighter
      auto clear = [&] {
        for (double dx = -320; dx <= 80; dx += 20)
          if (isBlocked(me.x + dx, me.y, 8)) return false;
        for (const Car &c : map.cars)
          if (std::fabs(c.y - me.y) < 70 && c.x > me.x - 370 && c.x < me.x + 90) return false;
        return true;
      };
      for (int i = 0; i < 60 && !clear(); i++) me.x += 47;
    }
    me.angle = 0;
  }

  void startSolo(MapData &&m, const std::string &name) {
    setMap(std::move(m));
    mode = MODE_SOLO;
    clock += 5000;
    others.clear();
    bots.clear();
    me = Actor();
    me.name = name;
    me.look = myLook;
    me.angle = .3;
    me.mats = MATS_START;
    me.inv = clock + 1200;
    buildMode = scoped = ads = false;
    pitch = 0;
    startStorm((uint32_t)(frand() * 2147483647));
    Spot s = spawnPoint(0);
    me.x = s.x;
    me.y = s.y;
    // three starter chests close by
    for (int i = 0; i < 3; i++)
      for (int t = 0; t < 80; t++) {
        double a = frand(0, 6.28), d = frand(200, 520), x = jsRound(me.x + std::cos(a) * d), y = jsRound(me.y + std::sin(a) * d);
        static const double off[5][2] = {{0, 0}, {34, 0}, {-34, 0}, {0, 34}, {0, -34}};
        if (landDepth(map.world, x, y) > -250) continue;
        bool bad = false;
        for (auto &o : off) if (isBlocked(x + o[0], y + o[1])) { bad = true; break; }
        if (bad) continue;
        map.chests.push_back({x, y, 0, 1, (int)map.chests.size()});
        break;
      }
    for (int i = 0; i < botCount; i++) bots.push_back(botMake(i));
    for (int i = 0; i < 7; i++) inv[i] = Slot();
    inv[0].id = W_PICK;
    sel = 0;
    healing = -1;
    for (int i = 0; i < W_COUNT; i++) ammo[i] = 0;
    weapon = W_PICK;
    reloadUntil = 0;
    recoilY = bloom = flash = hurt = 0;
    snipeReady = 0;
    notify("You start with a pickaxe. Open chests for guns and healing. Keys 1-7 pick a slot.");
  }

  Actor botMake(int i) {
    Spot s = spawnPoint(600);
    Actor b;
    b.id = fmt("BOT%d", i);
    b.name = BOT_NAMES[i % 60];
    b.x = s.x;
    b.y = s.y;
    b.angle = frand(-3, 3);
    b.inv = clock + 800;
    b.cooldown = frand(300, 1000);
    b.move = frand(-3, 3);
    b.lastHp = 100;
    b.aware = 0;
    return b;
  }

  // ---------- inventory ----------
  bool soloInv() const { return mode == MODE_SOLO; }
  std::string giveItem(int id, int n = 1) {
    const WeaponDef &w = WEAP[id];
    if (w.kind == K_GUN) {
      for (auto &s : inv) if (s.id == id) { ammo[id] = w.mag; return std::string(w.name) + " ammo"; }
      int i = -1;
      for (int k = 1; k < 7; k++) if (inv[k].id < 0) { i = k; break; }
      if (i < 0 && sel > 0 && inv[sel].id >= 0 && WEAP[inv[sel].id].kind == K_GUN) i = sel;
      if (i < 0) return "";
      inv[i].id = id;
      inv[i].n = 1;
      ammo[id] = w.mag;
      if (i == sel || weapon == W_PICK) setSlot(i, true);
      return w.name;
    }
    for (auto &s : inv) if (s.id == id && s.n < 8) { s.n = std::min(8, s.n + n); return fmt("%s x%d", w.name, n); }
    for (int i = 1; i < 7; i++)
      if (inv[i].id < 0) { inv[i].id = id; inv[i].n = n; return n > 1 ? fmt("%s x%d", w.name, n) : std::string(w.name); }
    return "";
  }
  void giveChestItems(int tier, std::vector<std::string> &out) {
    struct E { int id; double w; };
    static const E t3[] = {{W_SNIPER, 12}, {W_RIFLE, 30}, {W_SHOTGUN, 22}, {W_SMG, 20}, {W_PISTOL, 4}};
    static const E t2[] = {{W_RIFLE, 24}, {W_SHOTGUN, 24}, {W_SMG, 26}, {W_PISTOL, 16}, {W_SNIPER, 8}};
    static const E t1[] = {{W_PISTOL, 34}, {W_SMG, 26}, {W_SHOTGUN, 20}, {W_RIFLE, 15}, {W_SNIPER, 5}};
    const E *tab = tier >= 3 ? t3 : tier == 2 ? t2 : t1;
    auto pick = [&] {
      double t = 0;
      for (int i = 0; i < 5; i++) t += tab[i].w;
      double r = frand() * t;
      for (int i = 0; i < 5; i++) { r -= tab[i].w; if (r <= 0) return tab[i].id; }
      return tab[0].id;
    };
    auto push = [&](const std::string &s) { if (!s.empty()) out.push_back(s); };
    if (frand() < .9) push(giveItem(pick()));
    if (tier >= 2 && frand() < .45) push(giveItem(pick()));
    if (frand() < .65) push(giveItem(frand() < (tier >= 3 ? .5 : .18) ? W_MEDKIT : W_BANDAGE, frand() < .5 ? 2 : 3));
  }
  void setSlot(int i, bool quiet) {
    if (!soloInv() || i < 0 || i > 6) return;
    if (inv[i].id < 0) { if (!quiet) notify(fmt("Slot %d is empty", i + 1)); return; }
    healing = -1;
    sel = i;
    weapon = inv[i].id;
    reloadUntil = 0;
    buildMode = false;
    if (!quiet) notify(WEAP[weapon].name);
  }
  void cycleSlot(int d) {
    if (!soloInv()) { swapWeapon(); return; }
    for (int k = 1; k <= 7; k++) {
      int i = ((sel + d * k) % 7 + 7) % 7;
      if (inv[i].id >= 0) { setSlot(i, false); return; }
    }
  }
  void swapWeapon() {
    weapon = weapon == W_SNIPER ? W_RIFLE : W_SNIPER;
    reloadUntil = 0;
    buildMode = false;
    notify(weapon == W_SNIPER ? "Sniper. Hold right mouse or L2 to look through the scope." : "Rifle ready");
  }

  // ---------- camera and aiming ----------
  double camShake() const {
    double bob = !thirdPerson && !scoped && me.moveAmt > .5 ? std::sin(me.phase * 2) * 1.5 : 0;
    return bob + (hurt > 0 ? (frand() - .5) * hurt * 16 : 0);
  }
  Cam camera(double shake = 0) {
    if (mode == MODE_HOME) return {me.x - 230, me.y, 92, 0, aimRow()};
    double angle = me.angle, feet = me.z, horizon = aimRow() + pitch * F + shake;
    if (!thirdPerson || scoped) { camTight = false; return {me.x, me.y, feet + (driving ? 56 : 64), angle, horizon}; }
    double sb = driving ? 320 : 185, sd = driving ? 0 : 46, ox = -std::cos(angle) * sb - std::sin(angle) * sd, oy = -std::sin(angle) * sb + std::cos(angle) * sd;
    double reach = hypot2(ox, oy), z = feet + (driving ? 135 : 112), back = std::atan2(oy, ox);
    PieceList l;
    along(me.x, me.y, back, reach + 8, l);
    for (const Piece &w : walls) l.push_back(&w);
    double k = clampv((rayHit(l, me.x, me.y, z, back, 0, reach + 8).dist - 8) / reach, 0.0, 1.0);
    camTight = camTight ? reach * k < 78 : reach * k < 52;
    if (camTight) return {me.x, me.y, feet + 64, angle, horizon};
    // tip the view down while driving, or your own car sits below the bottom of the screen
    return {me.x + ox * k, me.y + oy * k, z, angle, driving ? horizon - viewH * .3 : horizon};
  }
  std::vector<Actor> &foes() { return mode == MODE_SOLO ? bots : others; }

  struct Aim { double angle, slope; };
  // The camera is beside the fighter, so turn each shot towards what is under the crosshair.
  Aim aim() {
    double range = weapon == W_SNIPER ? SNIPER_RANGE : 1500;
    Cam cam = camera();
    double dx = std::cos(cam.angle), dy = std::sin(cam.angle), rise = (cam.horizon - aimRow()) / F;
    double own = (me.x - cam.x) * dx + (me.y - cam.y) * dy, from = me.z + MUZZLE;
    PieceList l;
    along(cam.x, cam.y, cam.angle, range, l);
    double reach = rayHit(l, cam.x, cam.y, cam.z, cam.angle, rise, range).dist, height = NONE_;
    if (rise < 0) reach = std::min(reach, cam.z / -rise);
    for (const Actor &p : foes()) {
      if (!p.alive) continue;
      double al = (p.x - cam.x) * dx + (p.y - cam.y) * dy, across = std::fabs(-(p.x - cam.x) * dy + (p.y - cam.y) * dx), z = cam.z + rise * al;
      if (al > own + 20 && across < RAD + (weapon == W_SNIPER ? al * .003 : 0) && al < reach && z >= p.z - 14 && z <= p.z + BODY + 14) {
        reach = al;
        height = clampv(z, p.z + 22, p.z + BODY - 16);
      }
    }
    reach = std::max(reach, own + 70);
    double tx = cam.x + dx * reach - me.x, ty = cam.y + dy * reach - me.y;
    double h = height != NONE_ ? height : cam.z + rise * reach;
    return {std::atan2(ty, tx), clampv((h - from) / std::max(1.0, hypot2(tx, ty)), -1.0, 1.0)};
  }
  Hit sight(const Body &a, const Body &b) const {
    double dx = b.x - a.x, dy = b.y - a.y, d = hypot2(dx, dy), from = a.z + MUZZLE, ang = std::atan2(dy, dx);
    PieceList l;
    along(a.x, a.y, ang, d, l);
    return rayHit(l, a.x, a.y, from, ang, (b.z + 60 - from) / std::max(1.0, d), d - 14);
  }
  // Would a sniper shot fired now hit someone? (The crosshair turns red.)
  bool sniperOn() {
    Aim s = aim();
    double from = me.z + MUZZLE, cs = std::cos(s.angle), sn = std::sin(s.angle);
    PieceList l;
    along(me.x, me.y, s.angle, SNIPER_RANGE, l);
    double wall = rayHit(l, me.x, me.y, from, s.angle, s.slope, SNIPER_RANGE).dist;
    for (const Actor &b : foes()) {
      if (!b.alive) continue;
      double dx = b.x - me.x, dy = b.y - me.y, far = dx * cs + dy * sn, z = from + s.slope * far;
      if (far > 0 && far < wall && std::fabs(-dx * sn + dy * cs) <= RAD + 3 + far * .003 && z >= b.z - 6 && z <= b.z + SNIPER_TOP) return true;
    }
    return false;
  }

  // ---------- shooting ----------
  void lookUp(double amount) { pitch = clampv(pitch + amount, -.62, .62); }
  void kick(int w) {
    double up = w == W_SNIPER ? .05 : w == W_SHOTGUN ? .04 : w == W_PISTOL ? .016 : w == W_SMG ? .008 : .011;
    recoilY += up;
    pitch = clampv(pitch + up, -.42, .42);
    me.angle += (frand() - .5) * (w == W_SNIPER ? .012 : w == W_SHOTGUN ? .01 : .007);
    if (w == W_RIFLE || w == W_SMG) bloom = std::min(.035, bloom + (w == W_SMG ? .004 : .006));
  }
  Aim spreadShot(Aim s) {
    if (weapon == W_SNIPER) return s;
    double spread = (WEAP[weapon].spread + bloom * (weapon == W_RIFLE || weapon == W_SMG ? 1 : 0) + (me.moveAmt > .5 ? .012 : 0)) * (ads ? .35 : 1);
    spread += me.air ? .03 : 0;
    if (spread > 0) {
      s.angle += (frand() - .5) * spread;
      s.slope = clampv(s.slope + (frand() - .5) * spread, -1.0, 1.0);
    }
    return s;
  }
  void makeNoise(double r) { noise = {me.x, me.y, clock, r}; }
  void reload() {
    if (mode != MODE_SOLO || !me.alive || reloadUntil > clock || WEAP[weapon].kind != K_GUN || ammo[weapon] >= WEAP[weapon].mag) return;
    reloadUntil = clock + WEAP[weapon].reload;
    reloadWeapon = weapon;
    burst(900, .05, .2);
    notify("Reloading...");
  }
  void damageWall(const Piece *w, double amount) {
    if (!w || !w->built() || mode != MODE_SOLO) return;
    for (size_t i = 0; i < builds.size(); i++)
      if (&builds[i] == w) {
        builds[i].hp -= amount;
        if (builds[i].hp <= 0) builds.erase(builds.begin() + i);
        return;
      }
  }
  bool damageBot(Actor &b, double dmg, bool head) {
    bool kill = b.hp <= dmg;
    emit(EV_HIT, "", kill, head);
    b.hp -= dmg;
    if (b.hp <= 0) {
      b.hp = 0;
      b.alive = false;
      b.d++;
      b.respawnAt = clock + 2600;
      me.k++;
      me.mats = std::min(MATS_MAX, me.mats + 30);
      tone(head ? 880 : 440, .16);
      emit(EV_KILL, (head ? "HEADSHOT  " : "ELIMINATED  ") + b.name, head);
    } else
      tone(300, .05);
    return kill;
  }
  void impactFx(double from, const Aim &s, double dist, bool body) {
    double cs = std::cos(s.angle), sn = std::sin(s.angle), hx = me.x + cs * dist, hy = me.y + sn * dist, hz = std::max(1.0, from + s.slope * dist);
    emit(EV_IMPACT, body ? "blood" : "dust", hx, hy, hz);
    tracers.push_back({me.x + cs * 24, me.y + sn * 24, from - 3, hx, hy, hz, clock + 70});
  }
  // Shooting a house window breaks that pane.
  void glassShot(const Piece *o, double hx, double hy, double hz) {
    if (!o || mode != MODE_SOLO || o->built() || o->kind != PK_STATIC || o->roof || o->edge || o->tower || o->top != LEVEL || o->z != 0 || hz < 50 || hz > 94) return;
    double dyE = std::min(std::fabs(hy - o->y), std::fabs(hy - o->y - o->h)), dxE = std::min(std::fabs(hx - o->x), std::fabs(hx - o->x - o->w));
    bool axisX = dyE < dxE;
    double al = axisX ? hx : hy, cu = std::fmod(std::fmod(al, 130) + 130, 130);
    if (cu <= 38 || cu >= 92) return;
    double cen = al - cu + 65, cx = axisX ? cen : o->x + o->w / 2, cy = axisX ? o->y + o->h / 2 : cen;
    for (auto &b : broken) if (std::fabs(b.x - cx) < 1 && std::fabs(b.y - cy) < 1) return;
    broken.push_back({cx, cy, (axisX ? o->h : o->w) / 2 + 6, axisX ? 1 : 2});
    if (broken.size() > 12) broken.erase(broken.begin());
    emit(EV_IMPACT, "glass", hx, hy, hz);
    burst(6500, .2, .26);
  }
  void swingPick() {
    if (clock - lastSwing < 430) return;
    lastSwing = clock;
    swingUntil = clock + 330;
    burst(1700, .05, .1);
    makeNoise(300);
    const double reach = 108;
    double cs = std::cos(me.angle), sn = std::sin(me.angle), from = me.z + MUZZLE, bd = 1e9;
    Actor *hb = nullptr;
    for (Actor &b : bots) {
      if (!b.alive) continue;
      double dx = b.x - me.x, dy = b.y - me.y, al = dx * cs + dy * sn, ac = std::fabs(-dx * sn + dy * cs);
      if (al <= 0 || al > reach || ac > RAD + 16 || std::fabs(b.z - me.z) > 70) continue;
      if (al < bd) { bd = al; hb = &b; }
    }
    PieceList l;
    along(me.x, me.y, me.angle, reach, l);
    Hit wall = rayHit(l, me.x, me.y, from, me.angle, 0, reach);
    if (hb && bd <= wall.dist + RAD) { thump(150, .08, .2); damageBot(*hb, 22, false); return; }
    if (wall.piece && wall.dist < reach - 1) {
      thump(120, .06, .18);
      tone(520, .03);
      burst(900, .04, .14);
      me.mats = std::min(MATS_MAX, me.mats + (wall.piece->built() ? 5 : 8));
      emit(EV_IMPACT, "dust", me.x + cs * wall.dist, me.y + sn * wall.dist, from);
      if (wall.piece->built()) damageWall(wall.piece, 35);
    }
  }
  void gunShot(const WeaponDef &w) {
    double from = me.z + MUZZLE;
    Aim base = aim();
    struct H { Actor *b; double dmg; bool head; };
    std::vector<H> hits;
    PieceList l;
    for (int k = 0; k < w.pellets; k++) {
      Aim s = spreadShot(base);
      double cs = std::cos(s.angle), sn = std::sin(s.angle);
      l.clear();
      along(me.x, me.y, s.angle, w.range, l);
      Hit wall = rayHit(l, me.x, me.y, from, s.angle, s.slope, w.range);
      Actor *target = nullptr;
      double closest = wall.dist;
      for (Actor &b : bots) {
        if (!b.alive) continue;
        double dx = b.x - me.x, dy = b.y - me.y, al = dx * cs + dy * sn, ac = std::fabs(-dx * sn + dy * cs), z = from + s.slope * al;
        if (al <= 0 || al >= closest || ac > RAD + al * .006 || z < b.z - 4 || z > b.z + BODY) continue;
        target = &b;
        closest = al;
      }
      if (target) {
        bool head = from + s.slope * closest >= target->z + 80;
        double dmg = jsRound(w.dmg * std::max(w.mn, 1 - std::max(0.0, closest - w.fall) / w.span) * (head ? 1.6 : 1));
        if (k < 3) impactFx(from, s, closest, true);
        bool found = false;
        for (auto &h : hits) if (h.b == target) { h.dmg += dmg; h.head = h.head || head; found = true; }
        if (!found) hits.push_back({target, dmg, head});
      } else {
        if (k < 3) impactFx(from, s, closest, false);
        glassShot(wall.piece, me.x + cs * closest, me.y + sn * closest, from + s.slope * closest);
        damageWall(wall.piece, w.dmg);
      }
    }
    for (auto &h : hits) damageBot(*h.b, h.dmg, h.head);
  }
  void snipeShot() {
    if (clock < snipeReady) return;
    if (mode == MODE_SOLO) {
      if (reloadUntil > clock) return;
      if (ammo[W_SNIPER] <= 0) { reload(); return; }
      ammo[W_SNIPER]--;
    }
    snipeReady = clock + SNIPER_WAIT;
    flash = .2;
    emit(EV_SHOT, "", W_SNIPER);
    pendingKick = clock + 130;  // the kick comes after the shot has left
    if (mode != MODE_SOLO) return;
    makeNoise(WEAP[W_SNIPER].noise);
    Aim s = spreadShot(aim());
    double from = me.z + MUZZLE, cs = std::cos(s.angle), sn = std::sin(s.angle);
    PieceList l;
    along(me.x, me.y, s.angle, SNIPER_RANGE, l);
    Hit wall = rayHit(l, me.x, me.y, from, s.angle, s.slope, SNIPER_RANGE);
    Actor *target = nullptr;
    double closest = wall.dist;
    for (Actor &b : bots) {
      if (!b.alive) continue;
      double dx = b.x - me.x, dy = b.y - me.y, far = dx * cs + dy * sn, across = std::fabs(-dx * sn + dy * cs), z = from + s.slope * far;
      if (far <= 0 || far >= closest || across > RAD + 3 + far * .003 || z < b.z - 6 || z > b.z + SNIPER_TOP) continue;
      target = &b;
      closest = far;
    }
    tracers.push_back({me.x, me.y, from, me.x + cs * closest, me.y + sn * closest, from + s.slope * closest, clock + 220});
    if (target) {
      bool head = from + s.slope * closest >= target->z + SNIPER_HEADAT;
      emit(EV_IMPACT, "blood", me.x + cs * closest, me.y + sn * closest, std::max(1.0, from + s.slope * closest));
      damageBot(*target, SNIPER_DAMAGE, head);
    } else {
      impactFx(from, s, closest, false);
      glassShot(wall.piece, me.x + cs * closest, me.y + sn * closest, from + s.slope * closest);
      damageWall(wall.piece, SNIPER_WALL);
    }
  }
  void shoot() {
    if (mode != MODE_SOLO && weapon != W_RIFLE && weapon != W_SNIPER) weapon = W_RIFLE;
    const WeaponDef &w = WEAP[weapon];
    if (!me.alive || driving) return;
    if (w.kind == K_PICK) { if (mode == MODE_SOLO) swingPick(); return; }
    if (w.kind == K_HEAL) { if (mode == MODE_SOLO) startHeal(); return; }
    if (healing >= 0) return;
    if (weapon == W_SNIPER) { snipeShot(); return; }
    if (clock - lastShot < w.rate) return;
    if (mode == MODE_SOLO) {
      if (reloadUntil > clock) return;
      if (ammo[weapon] <= 0) { reload(); return; }
      ammo[weapon]--;
    }
    lastShot = clock;
    flash = weapon == W_SHOTGUN ? .2 : .14;
    emit(EV_SHOT, "", weapon);
    if (mode == MODE_SOLO) { makeNoise(w.noise); gunShot(w); }
    kick(weapon);
  }
  void startHeal() {
    if (healing >= 0) return;
    const WeaponDef &w = WEAP[weapon];
    if (inv[sel].id != weapon) return;
    if (me.hp >= w.mx) { notify(w.mx < 100 ? fmt("Health is already above %d", (int)w.mx) : "Health is full"); return; }
    healing = weapon;
    healStart = clock;
    healUntil = clock + w.time;
    notify(std::string("Using ") + w.name + "...");
    burst(700, .06, .12);
  }
  void finishHeal() {
    const WeaponDef &w = WEAP[healing];
    int id = healing;
    healing = -1;
    if (inv[sel].id != id) return;
    me.hp = std::min(w.mx, me.hp + w.heal);
    tone(880, .1);
    tone(1100, .1, .11);
    notify(fmt("+%d health", (int)w.heal));
    if (--inv[sel].n <= 0) { inv[sel] = Slot(); setSlot(0, true); }
  }

  // ---------- building ----------
  bool canBuild() const { return mode == MODE_SOLO || (mode == MODE_ONLINE && onlineRoom); }
  Piece nextSpot() const { return buildSpot(me.x, me.y, me.z, me.angle, buildPiece, builds); }
  bool spotFree(const Piece &spot) {
    PieceList solid;
    index.near(spot.x + spot.w / 2, spot.y + spot.h / 2, 320, solid);
    std::vector<ActorPos> actors;
    if (me.alive) actors.push_back({me.x, me.y, me.z});
    for (const Actor &p : foes()) if (p.alive) actors.push_back({p.x, p.y, p.z});
    return canPlace(map.world, solid, spot, builds, actors);
  }
  void toggleBuild(int piece) {
    if (!canBuild()) { notify("Start a match to build."); return; }
    bool off = buildMode && buildPiece == piece;
    buildPiece = piece;
    buildMode = !off;
    healing = -1;
    notify(off ? "Weapon ready" : std::string("Build mode: fire to place a ") + pieceName(piece));
  }
  // Returns true when the server should be asked to place the piece (online).
  bool placeWall() {
    if (clock - lastBuild < 180 || !me.alive || driving) return false;
    lastBuild = clock;
    Piece spot = nextSpot();
    if (me.mats < WALL_COST) { emit(EV_ERROR, "Not enough materials"); return false; }
    if (!spotFree(spot)) return false;
    tone(520, .07);
    if (mode == MODE_ONLINE) return true;
    me.mats -= WALL_COST;
    spot.hp = 100;
    builds.push_back(spot);
    if (builds.size() > 80) builds.erase(builds.begin());
    return false;
  }

  // ---------- cars ----------
  void toggleDrive() {
    if (mode != MODE_SOLO || !me.alive) return;
    if (driving) { driving = false; carIndex = -1; notify("You got out"); return; }
    double bd = 150;
    int best = -1;
    for (size_t i = 0; i < map.cars.size(); i++) {
      double d = hypot2(map.cars[i].x - me.x, map.cars[i].y - me.y);
      if (d < bd && std::fabs(me.z) < 60) { bd = d; best = (int)i; }
    }
    if (best >= 0) {
      driving = true;
      carIndex = best;
      healing = -1;
      buildMode = false;
      notify("Driving. F (or Circle) to get out");
    } else
      notify("No car nearby");
  }

  // ---------- one frame ----------
  void applyControls(const Controls &in) {
    me.angle += in.lookX;
    if (in.lookY != 0) lookUp(in.lookY);
    if (in.view) { thirdPerson = !thirdPerson; notify(thirdPerson ? "View: 3rd person" : "View: 1st person"); }
    bool want = !buildMode && me.alive && mode != MODE_HOME && in.scope;
    scoped = want && weapon == W_SNIPER;
    ads = want && weapon != W_SNIPER && WEAP[weapon].kind == K_GUN;
    F = scoped ? baseF * 3 : ads ? baseF * 1.5 : baseF;
    if (mode == MODE_HOME) return;
    if (in.slot >= 0) {
      if (soloInv()) setSlot(in.slot, false);
      else if (in.slot < 2) { if ((in.slot == 1) != (weapon == W_SNIPER)) swapWeapon(); }
    }
    if (in.cycle) cycleSlot(in.cycle);
    if (in.piece >= 0) toggleBuild(in.piece);
    if (in.buildToggle) toggleBuild(buildMode ? buildPiece : PK_WALL);
    if (in.buildCycle && buildMode) {
      int order[4] = {PK_WALL, PK_FLOOR, PK_RAMP, PK_ROOF}, i = 0;
      for (int k = 0; k < 4; k++) if (order[k] == buildPiece) i = k;
      toggleBuild(order[(i + in.buildCycle + 4) % 4]);
    }
    if (in.reload) reload();
    if (in.drive) toggleDrive();
    if (in.dance && me.alive) { danceStart = clock; }
  }
  bool dancing(const Controls &in) const { return clock - danceStart < 3000 && me.alive && !in.fire && me.moveAmt < .5; }

  // Timers that run the same way in solo and online.
  void effects(double dt) {
    if (healing >= 0) {
      if (!me.alive || WEAP[weapon].kind != K_HEAL) healing = -1;
      else if (clock >= healUntil) finishHeal();
    }
    if (pendingKick && clock >= pendingKick) { pendingKick = 0; kick(W_SNIPER); }
    if (reloadUntil && clock >= reloadUntil) {
      reloadUntil = 0;
      if (weapon == reloadWeapon && mode == MODE_SOLO) { ammo[weapon] = WEAP[weapon].mag; burst(1400, .06, .28); thump(180, .05, .1); }
    }
    if (recoilY > 0) {
      double r = recoilY * std::min(1.0, dt * 5);
      pitch = clampv(pitch - r, -.62, .62);
      recoilY -= r;
      if (recoilY < .0005) recoilY = 0;
    }
    bloom *= std::exp(-dt * 4);
    flash = std::max(0.0, flash - dt);
    hurt = std::max(0.0, hurt - dt);
    if (mode != MODE_HOME && me.alive) {
      int step = (int)std::floor(me.phase / PI);
      if (me.moveAmt > .5 && !me.air && !driving && step != stepCount) burst(380, .06, .09);
      stepCount = step;
      if (wasAir && !me.air) burst(240, .14, .18);
      wasAir = me.air;
    }
    tracers.erase(std::remove_if(tracers.begin(), tracers.end(), [&](const Tracer &t) { return t.until <= clock; }), tracers.end());
    // walking animation for everyone else comes from how far they moved
    for (Actor &b : foes()) {
      double moved = hypot2(b.x - b.lx, b.y - b.ly);
      bool mv = moved > dt * 30 && moved < 200;
      b.moveAmt = mv ? 1 : 0;
      if (mv) b.phase += std::min(moved * .06, dt * 14);
      b.lx = b.x;
      b.ly = b.y;
    }
  }

  void updateSolo(double dt, const Controls &in) {
    clock += dt * 1000;
    if (!me.alive) {
      driving = false;
      if (clock > me.respawnAt) {
        Spot s = spawnPoint(0);
        me.x = s.x; me.y = s.y; me.z = 0; me.vz = 0; me.hp = 100; me.alive = true; me.inv = clock + 1200;
        for (int i = 0; i < W_COUNT; i++) if (WEAP[i].kind == K_GUN) ammo[i] = WEAP[i].mag;
        reloadUntil = 0;
      }
    }
    double f = in.moveF, strafe = in.moveS, len = hypot2(f, strafe);
    if (len > 1) { f /= len; strafe /= len; }
    double dirx = std::cos(me.angle) * f - std::sin(me.angle) * strafe, diry = std::sin(me.angle) * f + std::cos(me.angle) * strafe;
    if (me.alive) {
      if (in.dash && clock > dashReady && hypot2(dirx, diry) > .1) { dashUntil = clock + 140; dashReady = clock + 3000; burst(1200, .12, .12); }
      double run = driving ? 1150 : 255 * (clock < dashUntil ? 3 : 1);
      PieceList l;
      near(me.x, me.y, run * dt + 90, l);
      me.air = !moveBody(me, dirx * run, diry * run, dt, l, map.world, RAD, in.jump && !driving);
      bool walking = !me.air && hypot2(dirx, diry) > .1;
      me.moveAmt = walking ? 1 : 0;
      if (walking) me.phase += dt * 11;
      if (driving && carIndex >= 0) { Car &c = map.cars[carIndex]; c.x = me.x; c.y = me.y; c.angle = me.angle; }
      me.mats = std::min(MATS_MAX, me.mats + MATS_REGEN * dt);
      if (in.fire || in.firePressed) {
        if (buildMode) placeWall();
        else shoot();
      }
    }
    if ((clock - stormStart) / 1000 >= storm.length) startStorm((uint32_t)(frand() * 2147483647));
    StormNow circle;
    stormCircle(circle);
    auto out = [&](const Actor &p) { return hypot2(p.x - circle.x, p.y - circle.y) > circle.r; };
    outside = me.alive && out(me);
    if (outside) {
      me.hp -= circle.dps * dt;
      hurt = std::max(hurt, .12);
      if (me.hp <= 0) { me.hp = 0; me.alive = false; me.respawnAt = clock + 1850; me.d++; emit(EV_KILL, "THE STORM ELIMINATED YOU", 2); }
    }
    // chests open when you touch them, and fill up again later
    if (me.alive)
      for (const Chest &c : map.chests) {
        if (std::fabs(me.x - c.x) > 75 || std::fabs(me.y - c.y) > 75 || chestOpen.count(c.id) || std::fabs(me.z - c.z) > 70 || hypot2(me.x - c.x, me.y - c.y) > 75) continue;
        chestOpen.insert(c.id);
        chestRestock[c.id] = clock + 150000;
        double r = frand(), scale = c.tier >= 3 ? 2.2 : c.tier == 2 ? 1.5 : 1;
        double wood = jsRound((60 + frand() * 80) * scale), heal = jsRound((35 + frand() * 30) * (c.tier >= 3 ? 1.4 : 1));
        if (r < .45) heal = 0;
        else if (r < .8) wood = 0;
        else { wood = jsRound(wood * .7); heal = jsRound(heal * .8); }
        me.mats = std::min(MATS_MAX, me.mats + wood);
        me.hp = std::min(100.0, me.hp + heal);
        std::vector<std::string> got;
        if (wood > 0) got.push_back(fmt("+%d wood", (int)wood));
        if (heal > 0) got.push_back(fmt("+%d health", (int)heal));
        giveChestItems(c.tier, got);
        std::string s = "Chest: ";
        for (size_t i = 0; i < got.size(); i++) s += (i ? "  |  " : "") + got[i];
        notify(s);
        tone(680, .14);
        emit(EV_CHEST);
      }
    for (auto it = chestRestock.begin(); it != chestRestock.end();) {
      if (clock >= it->second) { chestOpen.erase(it->first); it = chestRestock.erase(it); }
      else ++it;
    }
    updateBots(dt, circle);
    effects(dt);
  }

  // Bots do not know where you are. They wander, and must see you or hear a shot before they react.
  void updateBots(double dt, const StormNow &circle) {
    PieceList l;
    for (size_t bi = 0; bi < bots.size(); bi++) {
      Actor &b = bots[bi];
      if (!b.alive) {
        if (clock > b.respawnAt) {
          Spot s = spawnPoint(900);
          b.x = s.x; b.y = s.y; b.z = 0; b.vz = 0; b.hp = 100; b.alive = true; b.inv = clock + 850; b.state = B_WANDER; b.aware = 0; b.lastHp = 100;
        }
        continue;
      }
      bool stormed = hypot2(b.x - circle.x, b.y - circle.y) > circle.r;
      if (stormed) {
        b.hp -= circle.dps * dt;
        if (b.hp <= 0) { b.hp = 0; b.alive = false; b.d++; b.respawnAt = clock + 2600; continue; }
      } else if (std::fabs(me.x - b.x) + std::fabs(me.y - b.y) > 9000)
        continue;
      // Who is this bot looking at? You, or another bot close by.
      bool tgDead = b.tg == -2 || (b.tg == -1 ? !me.alive : !bots[b.tg].alive);
      if (tgDead || clock > b.tgAt) {
        b.tgAt = clock + 700;
        int best = me.alive ? -1 : -2;
        double bd = me.alive ? hypot2(me.x - b.x, me.y - b.y) : 1e9;
        for (size_t j = 0; j < bots.size(); j++) {
          const Actor &o = bots[j];
          if (j == bi || !o.alive) continue;
          double dd = hypot2(o.x - b.x, o.y - b.y);
          if (dd < bd * .85 && dd < 800) { best = (int)j; bd = dd; }
        }
        b.tg = best == -2 ? -1 : best;
      }
      Actor &tg = b.tg < 0 ? me : bots[b.tg];
      double dx = tg.x - b.x, dy = tg.y - b.y, dist = hypot2(dx, dy), desired = std::atan2(dy, dx);
      bool hurtNow = b.hp < b.lastHp;
      b.lastHp = b.hp;
      double facing = std::fabs(std::atan2(std::sin(desired - b.angle), std::cos(desired - b.angle))), view = b.state == B_FIGHT ? 950 : 650;
      bool seen = tg.alive && dist < view && (facing < 1.0 || dist < 140) && !sight(b, tg).piece;
      b.aware = seen ? std::min(1.0, b.aware + dt * (.45 + 1.6 * (1 - dist / view))) : std::max(0.0, b.aware - dt * .22);
      if (noise.r > 0 && clock - noise.at < 200 && b.state != B_FIGHT && hypot2(noise.x - b.x, noise.y - b.y) < noise.r) {
        b.state = B_ALERT; b.ax = noise.x; b.ay = noise.y; b.alertUntil = clock + 6500;
      }
      if (hurtNow && b.state != B_FIGHT) b.aware = 1;
      if (b.aware >= 1 && b.state != B_FIGHT) { b.state = B_FIGHT; b.react = clock + frand(650, 1100); b.lostAt = clock; }
      if (b.state == B_FIGHT) {
        if (seen) { b.lostAt = clock; b.ax = tg.x; b.ay = tg.y; }
        else if (clock - b.lostAt > 3500) { b.state = B_ALERT; b.alertUntil = clock + 5000; b.aware = .4; }
      }
      if (b.state == B_ALERT && clock > b.alertUntil) b.state = B_WANDER;
      double walk, speed;
      if (stormed) { walk = std::atan2(circle.y - b.y, circle.x - b.x); speed = 230; b.angle = walk; }
      else if (b.state == B_FIGHT) {
        b.angle = desired;
        if (clock > b.think) { b.think = clock + frand(480, 1300); b.move = desired + frand(-2.2, 2.2); }
        walk = dist > 170 ? desired : b.move;
        speed = dist > 1500 ? 230 : dist > 700 ? 175 : dist > 330 ? 110 : 70;
      } else if (b.state == B_ALERT) {
        double ta = std::atan2(b.ay - b.y, b.ax - b.x);
        bool far = hypot2(b.ax - b.x, b.ay - b.y) > 110;
        walk = ta;
        if (far) { speed = 150; b.angle = ta; }
        else { speed = 0; b.angle += dt * 1.6; }
      } else {
        if (clock > b.think) { b.think = clock + frand(1600, 4200); b.move += frand(-1.1, 1.1); }
        walk = b.move;
        speed = 82;
        double d = std::atan2(std::sin(walk - b.angle), std::cos(walk - b.angle));
        b.angle += clampv(d, -3 * dt, 3 * dt);
      }
      double vx = std::cos(walk) * speed, vy = std::sin(walk) * speed, bx = b.x, by = b.y;
      l.clear();
      near(b.x, b.y, speed * dt + 90, l);
      b.air = !moveBody(b, vx, vy, dt, l, map.world, RAD, b.hop);
      b.hop = false;
      bool sx = speed > 0 && std::fabs(b.x - bx) < std::fabs(vx * dt) * .5, sy = speed > 0 && std::fabs(b.y - by) < std::fabs(vy * dt) * .5;
      if (sx) b.move += 1.4;
      if (sy) b.move -= 1.4;
      if ((sx || sy) && frand() < .02) b.hop = true;
      b.cooldown -= dt * 1000;
      if (b.state == B_FIGHT && clock > b.react && b.cooldown < 0 && dist < 600) {
        Hit line = sight(b, tg);
        if (line.piece) {
          if (line.piece->built()) { b.cooldown = frand(900, 1900); damageWall(line.piece, 20); }
        } else if (clock > tg.inv) {
          b.cooldown = frand(900, 2000);
          b.shotAt = clock;
          emit(EV_SHOT, "bot", W_RIFLE, b.x, b.y);
          tracers.push_back({b.x + std::cos(b.angle) * 30, b.y + std::sin(b.angle) * 30, b.z + 70, tg.x + frand(-25, 25), tg.y + frand(-25, 25), tg.z + 60, clock + 70});
          if (frand() < clampv(.68 - dist / 800, .14, .5)) {
            double dm = std::floor(frand(6, 12));
            if (b.tg < 0) {
              me.hp = std::max(0.0, me.hp - dm);
              hurt = .28;
              thump(110, .12, .18);
              emit(EV_HURT, "", dm);
              if (me.hp <= 0) {
                me.alive = false;
                me.respawnAt = clock + 1850;
                me.d++;
                b.k++;
                emit(EV_KILL, "ELIMINATED BY " + b.name, 2);
              }
            } else {
              tg.hp -= dm;
              tg.tg = (int)bi;
              tg.tgAt = clock + 2500;
              if (tg.hp <= 0) { tg.hp = 0; tg.alive = false; tg.d++; tg.respawnAt = clock + 2600; b.k++; }
            }
          }
        }
      }
    }
  }
};
