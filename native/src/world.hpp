// Rules and world building: the same numbers and formulas as the web game and the server.
#pragma once
#include "util.hpp"

static const double CELL = 120, WALL_T = 12, FLOOR_T = 12, WALL_COST = 10, MATS_START = 100, MATS_MAX = 300, MATS_REGEN = 5;
static const double BODY = 104, MUZZLE = 58, LEVEL = 130, SOLID = 145, EDGE = 176, STEP = 34, GRAVITY = 900, JUMP_SPEED = 390, MAX_BASE = 260, RAD = 19;
static const double SNIPER_WAIT = 1300, SNIPER_DAMAGE = 1000, SNIPER_HEADAT = 80, SNIPER_RANGE = 90000, SNIPER_WALL = 60, SNIPER_TOP = 118;
static const double NONE_ = -1e9;

enum PieceKind { PK_STATIC = 0, PK_WALL, PK_FLOOR, PK_RAMP, PK_ROOF };

struct Piece {
  double x = 0, y = 0, w = 0, h = 0, z = 0;
  double top = NONE_;  // NONE_ means "use the default height"
  double hp = NONE_;   // only player-built pieces have health
  double lv = NONE_, sup = NONE_;
  int c = -1, kind = PK_STATIC, dir = 0;
  bool roof = false, tower = false, edge = false;
  std::string id;
  bool built() const { return hp != NONE_; }
};

struct Island { double cx, cy, hw, hh, rad; };
struct World {
  double w = 1800, h = 1100;
  bool hasIsland = false;
  Island isl{0, 0, 0, 0, 0};
};
struct Chest { double x, y, z; int tier, id; };
struct Town { double x, y, r; std::string name; bool city; };
struct Car { double x, y, angle; int c, id; };
struct Spot { double x, y; };

struct MapData {
  World world;
  std::vector<Piece> obstacles;
  std::vector<Chest> chests;
  std::vector<Town> towns;
  std::vector<Spot> spawns;
  std::vector<Car> cars;
  uint32_t seed = 0;
};

static inline double topAt(const Piece &o, double x, double y) {
  if (o.kind == PK_RAMP) {
    double u = (o.dir % 2) ? (y - o.y) / o.h : (x - o.x) / o.w;
    double p = clampv(o.dir > 1 ? 1 - u : u, 0.0, 1.0);
    return o.z + p * LEVEL;
  }
  if (o.top != NONE_) return o.top;
  return o.kind == PK_WALL ? o.z + LEVEL : o.edge ? EDGE : SOLID;
}
static inline double gapTo(const Piece &o, double x, double y) {
  return hypot2(x - clampv(x, o.x, o.x + o.w), y - clampv(y, o.y, o.y + o.h));
}
static inline double surfaceNear(const Piece &o, double x, double y) {
  return topAt(o, clampv(x, o.x, o.x + o.w), clampv(y, o.y, o.y + o.h));
}
static inline bool bumps(const Piece &o, double x, double y, double z, double r) {
  return gapTo(o, x, y) < r && surfaceNear(o, x, y) > z + STEP && o.z < z + BODY;
}
static inline double landDepth(const World &w, double x, double y) {
  const Island &i = w.isl;
  double qx = std::fabs(x - i.cx) - (i.hw - i.rad), qy = std::fabs(y - i.cy) - (i.hh - i.rad);
  return hypot2(std::max(qx, 0.0), std::max(qy, 0.0)) + std::min(std::max(qx, qy), 0.0) - i.rad;
}
static inline bool onLand(const World &w, double x, double y, double r) {
  if (w.hasIsland) return landDepth(w, x, y) <= -r;
  return x >= r && y >= r && x <= w.w - r && y <= w.h - r;
}

typedef std::vector<const Piece *> PieceList;

static inline double floorUnder(const PieceList &ps, double x, double y, double z, double r) {
  double fl = 0;
  for (const Piece *o : ps) {
    if (gapTo(*o, x, y) >= r - 2) continue;
    double top = surfaceNear(*o, x, y);
    if (top <= z + STEP && top > fl) fl = top;
  }
  return fl;
}

struct Body { double x = 0, y = 0, z = 0, vz = 0; };

// Moves a body in short steps: pieces block it, small rises are climbed and gravity pulls it down. True on the ground.
static inline bool moveBody(Body &b, double vx, double vy, double dt, const PieceList &ps, const World &world, double r, bool jump) {
  int steps = std::max(1, (int)std::ceil(std::max({hypot2(vx, vy), std::fabs(b.vz), JUMP_SPEED}) * dt / 8));
  double t = dt / steps;
  bool grounded = b.vz <= 0 && b.z <= floorUnder(ps, b.x, b.y, b.z, r) + .5;
  if (jump && grounded) { b.vz = JUMP_SPEED; grounded = false; }
  auto freeAt = [&](double x, double y) {
    if (!onLand(world, x, y, r)) return false;
    for (const Piece *o : ps)
      if (bumps(*o, x, y, b.z, r) && !(gapTo(*o, x, y) > gapTo(*o, b.x, b.y))) return false;
    return true;
  };
  for (int n = 0; n < steps; n++) {
    double x = b.x + vx * t;
    if (freeAt(x, b.y)) b.x = x;
    double y = b.y + vy * t;
    if (freeAt(b.x, y)) b.y = y;
    double fl = floorUnder(ps, b.x, b.y, b.z, r);
    if (grounded && b.z - fl <= STEP) { b.z = fl; b.vz = 0; continue; }
    grounded = false;
    b.vz -= GRAVITY * t;
    double z = b.z + b.vz * t;
    if (b.vz > 0)
      for (const Piece *o : ps)
        if (o->z >= b.z + BODY - 1 && o->z < z + BODY && gapTo(*o, b.x, b.y) < r - 2) { z = o->z - BODY; b.vz = 0; }
    if (b.vz <= 0 && z <= fl) { z = fl; b.vz = 0; grounded = true; }
    b.z = z;
  }
  return grounded;
}

struct Hit { double dist; const Piece *piece; };
// The first piece hit by a line from (x,y,z) heading along angle and rising slope per unit travelled.
static inline Hit rayHit(const PieceList &ps, double x, double y, double z, double angle, double slope, double mx) {
  double dx = std::cos(angle), dy = std::sin(angle);
  Hit out{mx, nullptr};
  double ix = 1 / (std::fabs(dx) < 1e-9 ? 1e-9 : dx), iy = 1 / (std::fabs(dy) < 1e-9 ? 1e-9 : dy);
  for (const Piece *o : ps) {
    double a = (o->x - x) * ix, b = (o->x + o->w - x) * ix, c = (o->y - y) * iy, d = (o->y + o->h - y) * iy;
    double t0 = std::max(std::min(a, b), std::min(c, d)), t1 = std::min(std::max(a, b), std::max(c, d));
    if (t1 < 0 || t0 > t1) continue;
    double lo = std::max(0.0, t0), hi = std::min(t1, out.dist);
    if (lo >= hi) continue;
    auto keep = [&](double v0, double v1) {
      if (v0 > 0 && v1 > 0) { hi = lo - 1; return; }
      if (v0 <= 0 && v1 <= 0) return;
      double cut = lo + (hi - lo) * v0 / (v0 - v1);
      if (v0 > 0) lo = cut; else hi = cut;
    };
    keep(z + slope * lo - topAt(*o, x + dx * lo, y + dy * lo), z + slope * hi - topAt(*o, x + dx * hi, y + dy * hi));
    if (lo > hi) continue;
    keep(o->z - z - slope * lo, o->z - z - slope * hi);
    if (lo > hi) continue;
    if (lo < out.dist) { out.dist = lo; out.piece = o; }
  }
  return out;
}

// Grid lookup so a huge map only checks what is close.
struct PieceIndex {
  double cell = 500;
  int gw = 0, gh = 0, ox = 2, oy = 2;
  std::vector<std::vector<uint32_t>> grid;
  const std::vector<Piece> *pieces = nullptr;
  mutable std::vector<uint32_t> mark;
  mutable uint32_t stamp = 0;
  void build(const std::vector<Piece> &ps, const World &w) {
    pieces = &ps;
    gw = (int)(w.w / cell) + 5;
    gh = (int)(w.h / cell) + 5;
    grid.assign((size_t)gw * gh, {});
    mark.assign(ps.size(), 0);
    stamp = 0;
    for (uint32_t i = 0; i < ps.size(); i++) {
      const Piece &o = ps[i];
      int ax = clampv((int)std::floor(o.x / cell) + ox, 0, gw - 1), bx = clampv((int)std::floor((o.x + o.w) / cell) + ox, 0, gw - 1);
      int ay = clampv((int)std::floor(o.y / cell) + oy, 0, gh - 1), by = clampv((int)std::floor((o.y + o.h) / cell) + oy, 0, gh - 1);
      for (int gx = ax; gx <= bx; gx++)
        for (int gy = ay; gy <= by; gy++) grid[(size_t)gy * gw + gx].push_back(i);
    }
  }
  void near(double x, double y, double r, PieceList &out) const {
    if (!pieces) return;
    if (++stamp == 0) { std::fill(mark.begin(), mark.end(), 0); stamp = 1; }
    int ax = clampv((int)std::floor((x - r) / cell) + ox, 0, gw - 1), bx = clampv((int)std::floor((x + r) / cell) + ox, 0, gw - 1);
    int ay = clampv((int)std::floor((y - r) / cell) + oy, 0, gh - 1), by = clampv((int)std::floor((y + r) / cell) + oy, 0, gh - 1);
    for (int gx = ax; gx <= bx; gx++)
      for (int gy = ay; gy <= by; gy++)
        for (uint32_t i : grid[(size_t)gy * gw + gx]) {
          if (mark[i] == stamp) continue;
          mark[i] = stamp;
          const Piece &o = (*pieces)[i];
          if (o.x < x + r && o.x + o.w > x - r && o.y < y + r && o.y + o.h > y - r) out.push_back(&o);
        }
  }
};

static inline const char *pieceName(int k) { return k == PK_FLOOR ? "floor" : k == PK_RAMP ? "ramp" : k == PK_ROOF ? "roof" : "wall"; }

// Where a new piece goes: walls on the next grid line, ramps and floors in the next square, a roof overhead.
static inline Piece buildSpot(double x, double y, double z, double angle, int kind, const std::vector<Piece> &builds) {
  double dx = std::cos(angle), dy = std::sin(angle);
  bool upright = std::fabs(dx) >= std::fabs(dy);
  int sign = (upright ? dx : dy) > 0 ? 1 : -1;
  int dir = upright ? (sign > 0 ? 0 : 2) : (sign > 0 ? 1 : 3);
  double along = upright ? x : y;
  const Piece *under = nullptr;
  for (const Piece &b : builds)
    if (b.kind == PK_RAMP && b.dir == dir && gapTo(b, x, y) == 0 && std::fabs(topAt(b, x, y) - z) < STEP) { under = &b; break; }
  double base = under ? under->z + LEVEL : std::max(0.0, std::floor((z + 30) / LEVEL) * LEVEL);
  Piece s;
  s.kind = kind;
  if (kind == PK_FLOOR || kind == PK_ROOF) {
    const Piece *stand = nullptr;
    for (const Piece &b : builds)
      if (b.lv != NONE_ && gapTo(b, x, y) == 0 && std::fabs(b.top - z) < STEP) { stand = &b; break; }
    double lv = kind == PK_ROOF ? (stand ? stand->lv : base) + LEVEL : stand ? stand->lv : under ? base : base + LEVEL;
    double cx = std::floor(x / CELL) + (kind == PK_FLOOR && upright ? sign : 0), cy = std::floor(y / CELL) + (kind == PK_FLOOR && !upright ? sign : 0);
    s.x = cx * CELL; s.y = cy * CELL; s.w = CELL; s.h = CELL; s.z = lv - FLOOR_T; s.top = lv; s.lv = lv; s.sup = lv - LEVEL;
  } else if (kind == PK_RAMP) {
    double cx = std::floor(x / CELL) + (upright ? sign : 0), cy = std::floor(y / CELL) + (upright ? 0 : sign);
    s.dir = dir; s.x = cx * CELL; s.y = cy * CELL; s.w = CELL; s.h = CELL; s.z = base;
  } else {
    double line = sign > 0 ? std::floor(along / CELL) + 1 : std::ceil(along / CELL) - 1;
    if (std::fabs(line * CELL - along) < 30) line += sign;
    double cell = std::floor((upright ? y : x) / CELL) * CELL, at = line * CELL - WALL_T / 2;
    if (upright) { s.x = at; s.y = cell; s.w = WALL_T; s.h = CELL; }
    else { s.x = cell; s.y = at; s.w = CELL; s.h = WALL_T; }
    s.z = base;
  }
  s.id = fmt("%s:%g,%g,%g,%g", pieceName(s.kind), s.x, s.y, s.w, s.z);
  return s;
}

struct ActorPos { double x, y, z; };
// A piece must be in the arena, not already there, clear of fighters, and resting on the ground or on something.
static inline bool canPlace(const World &world, const PieceList &solid, const Piece &spot, const std::vector<Piece> &builds, const std::vector<ActorPos> &actors) {
  double cx = spot.x + spot.w / 2, cy = spot.y + spot.h / 2, base = spot.sup != NONE_ ? spot.sup : spot.z;
  auto touching = [&](const Piece &o) { return o.x <= spot.x + spot.w + 8 && o.x + o.w >= spot.x - 8 && o.y <= spot.y + spot.h + 8 && o.y + o.h >= spot.y - 8; };
  if (!(cx > 0 && cy > 0 && cx < world.w && cy < world.h && base <= MAX_BASE)) return false;
  for (const Piece &b : builds) if (b.id == spot.id) return false;
  if (base < SOLID - STEP)
    for (const Piece *o : solid) if (cx > o->x && cx < o->x + o->w && cy > o->y && cy < o->y + o->h) return false;
  bool held = base == 0;
  if (!held) for (const Piece *o : solid)
    if (touching(*o) && (o->top != NONE_ ? o->top : SOLID) >= base - 1 && (o->z < base || o->roof)) { held = true; break; }
  if (!held) for (const Piece &b : builds)
    if (b.z < base && (b.top != NONE_ ? b.top : b.z + LEVEL) >= base - 1 && touching(b)) { held = true; break; }
  if (!held && spot.lv != NONE_) for (const Piece &b : builds)
    if (touching(b) && (b.lv == spot.lv || (b.kind == PK_RAMP && b.z + LEVEL == spot.lv))) { held = true; break; }
  if (!held) return false;
  for (const ActorPos &a : actors) if (bumps(spot, a.x, a.y, a.z, 19)) return false;
  return true;
}

// ---------- island maps ----------
struct MapMaker {
  MapData &m;
  Mulberry rnd;
  MapMaker(MapData &md, uint32_t seed) : m(md), rnd(seed) {}
  double R(double a, double b) { return a + rnd.next() * (b - a); }
  Piece &add(double x, double y, double w, double h) {
    Piece p;
    p.x = jsRound(x); p.y = jsRound(y); p.w = jsRound(w); p.h = jsRound(h);
    m.obstacles.push_back(p);
    return m.obstacles.back();
  }
  void wall(double x, double y, double w, double h, int c) { Piece &p = add(x, y, w, h); p.z = 0; p.top = LEVEL; p.c = c; }
  // A building: four walls with doorways, and a roof you can stand on.
  void house(double x, double y, double w, double h, const std::vector<int> &doors, int c) {
    const double T = 14, D = 100;
    auto has = [&](int d) { return std::find(doors.begin(), doors.end(), d) != doors.end(); };
    auto horizontal = [&](double yy, bool door) {
      if (door) { double half = (w - D) / 2; wall(x, yy, half, T, c); wall(x + half + D, yy, half, T, c); }
      else wall(x, yy, w, T, c);
    };
    auto vertical = [&](double xx, bool door) {
      double len = h - 2 * T;
      if (door) { double half = (len - D) / 2; wall(xx, y + T, T, half, c); wall(xx, y + T + half + D, T, half, c); }
      else wall(xx, y + T, T, len, c);
    };
    horizontal(y, has(0));
    horizontal(y + h - T, has(1));
    vertical(x, has(2));
    vertical(x + w - T, has(3));
    Piece &p = add(x, y, w, h);
    p.z = LEVEL; p.top = LEVEL + 12; p.c = c; p.roof = true;
  }
  std::vector<std::pair<int, int>> shuffledCells(int cols, int rows) {
    std::vector<std::pair<int, int>> cells;
    for (int gx = 0; gx < cols; gx++) for (int gy = 0; gy < rows; gy++) cells.push_back({gx, gy});
    for (int i = (int)cells.size() - 1; i > 0; i--) { int j = (int)std::floor(rnd.next() * (i + 1)); std::swap(cells[i], cells[j]); }
    return cells;
  }
  // One town house plus its chests.
  void townHouse(double cx, double cy, int gx, int gy, double colMid, double rowMid, bool big) {
    double w = big ? R(280, 320) : R(150, 220);
    double h = big ? R(180, 210) : R(130, 190);
    double x = cx + (gx - colMid) * 330 - w / 2 + R(-18, 18);
    double y = cy + (gy - rowMid) * 300 - h / 2 + R(-18, 18);
    int c = (int)std::floor(rnd.next() * 6);
    std::vector<int> doors;
    if (big) doors = {1, (int)std::floor(2 + rnd.next() * 2)};
    else doors = {(int)std::floor(rnd.next() * 4)};
    house(x, y, w, h, doors, c);
    m.chests.push_back({x + w / 2, y + h / 2, 0, big ? 2 : 1, 0});
    if (big) { double side = rnd.next() < .5 ? -1 : 1; m.chests.push_back({x + w / 2 + side * 50, y + h / 2, 0, 1, 0}); }
  }
  void tower(double x, double y) {
    Piece &p = add(x, y, 150, 150);
    p.z = 0; p.top = 320; p.c = 2; p.tower = true;
    m.chests.push_back({x + 75, y + 75, 320, 3, 0});
  }
  void rocks(int tries, int want, double townPad) {
    const Island &isl = m.world.isl;
    for (int t = 0, found = 0; t < tries && found < want; t++) {
      double x = R(isl.cx - isl.hw, isl.cx + isl.hw);
      double y = R(isl.cy - isl.hh, isl.cy + isl.hh);
      if (landDepth(m.world, x, y) > -160 || nearTown(x, y, townPad)) continue;
      double w = R(40, 95), h = R(40, 95);
      Piece &p = add(x - w / 2, y - h / 2, w, h);
      p.z = 0;
      p.top = jsRound(R(48, 98));
      p.c = rnd.next() < .5 ? 6 : 7;
      found++;
    }
  }
  bool nearTown(double x, double y, double pad) const {
    for (const Town &t : m.towns) if (hypot2(t.x - x, t.y - y) < t.r + pad) return true;
    return false;
  }
  void finishChests() {
    for (size_t i = 0; i < m.chests.size(); i++) { Chest &c = m.chests[i]; c.id = (int)i; c.x = jsRound(c.x); c.y = jsRound(c.y); }
  }
};

// The huge solo island: 24 cities, 150 towns, rocks, chests and cars.
static inline MapData soloIsland(uint32_t seed) {
  static const struct { const char *n; double x, y; } CITIES[] = {
      {"Seattle", .1, .08}, {"Portland", .07, .2}, {"San Francisco", .04, .44}, {"Los Angeles", .1, .64}, {"Las Vegas", .17, .52},
      {"Phoenix", .22, .7}, {"Salt Lake", .27, .36}, {"Denver", .37, .46}, {"Minneapolis", .57, .17}, {"Kansas City", .54, .5},
      {"Dallas", .48, .76}, {"Houston", .52, .88}, {"New Orleans", .63, .86}, {"Chicago", .68, .32}, {"St Louis", .62, .5},
      {"Nashville", .7, .6}, {"Atlanta", .77, .7}, {"Miami", .88, .95}, {"Detroit", .73, .25}, {"New York", .93, .28},
      {"Boston", .97, .17}, {"Washington", .91, .43}, {"Charlotte", .82, .58}, {"Boise", .2, .22}};
  static const char *NAMES[] = {"Dusty Gulch", "Pine Hollow", "Rusty Creek", "Maple Falls", "Echo Ridge", "Cedar Flats", "Fox Run", "Lone Pine",
      "Copper Bend", "Willow Springs", "Bison Gap", "Eagle Point", "Cactus Wells", "Stone Harbor", "Prairie View", "Silver Lake", "Red Mesa",
      "Thunder Bay", "Oak Grove", "Salt Fork", "Misty Pines", "Iron Valley", "Coyote Rock", "Sunset Hill", "Frost Bend", "Timber Falls",
      "Granite Flats", "Mule Creek", "Hickory Run", "Sandy Cove"};
  MapData m;
  m.seed = seed;
  m.world.w = 64000; m.world.h = 40000; m.world.hasIsland = true;
  m.world.isl = {32000, 20000, 31000, 19000, 4500};
  m.obstacles.reserve(40000);
  MapMaker k(m, seed);
  const Island isl = m.world.isl;
  auto town = [&](double cx, double cy, int cols, int rows, const char *name, bool city) {
    m.towns.push_back({cx, cy, cols * 190.0, name, city});
    auto cells = k.shuffledCells(cols, rows);
    int count = (int)std::floor(cols * rows * k.R(.6, .8));
    for (int i = 0; i < count; i++) {
      bool big = city ? i % 4 == 0 : i == 0;
      k.townHouse(cx, cy, cells[i].first, cells[i].second, (cols - 1) / 2.0, (rows - 1) / 2.0, big);
    }
    int towers = city ? 2 : (k.rnd.next() < .6 ? 1 : 0);
    for (int t = 0; t < towers; t++) {
      double x = cx + (t ? -1 : 1) * ((cols / 2.0) * 330 + 110) - (t ? 150 : 0), y = cy - 75;
      k.tower(x, y);
    }
  };
  for (auto &c : CITIES) {
    double x = isl.cx - isl.hw + c.x * 2 * isl.hw, y = isl.cy - isl.hh + c.y * 2 * isl.hh;
    for (int i = 0; i < 30 && landDepth(m.world, x, y) > -1700; i++) { x += (isl.cx - x) * .06; y += (isl.cy - y) * .06; }
    town(x, y, 8, 6, c.n, true);
  }
  for (int tries = 0, found = 0; tries < 900 && found < 150; tries++) {
    double x = k.R(isl.cx - isl.hw, isl.cx + isl.hw);
    double y = k.R(isl.cy - isl.hh, isl.cy + isl.hh);
    if (landDepth(m.world, x, y) > -1400) continue;
    bool close = false;
    for (const Town &t : m.towns) if (hypot2(t.x - x, t.y - y) < (t.city ? 3400 : 2300)) { close = true; break; }
    if (close) continue;
    town(x, y, 4, 3, NAMES[found % 30], false);
    found++;
  }
  k.rocks(9000, 3800, 90);
  PieceIndex idx;
  idx.build(m.obstacles, m.world);
  PieceList tmp;
  auto clear = [&](double x, double y, double mm) {
    tmp.clear();
    idx.near(x, y, mm + 60, tmp);
    for (const Piece *o : tmp) if (x > o->x - mm && x < o->x + o->w + mm && y > o->y - mm && y < o->y + o->h + mm) return false;
    return true;
  };
  for (int tries = 0, found = 0; tries < 6000 && found < 500; tries++) {
    double x = k.R(isl.cx - isl.hw, isl.cx + isl.hw);
    double y = k.R(isl.cy - isl.hh, isl.cy + isl.hh);
    if (landDepth(m.world, x, y) > -250 || k.nearTown(x, y, 0) || !clear(x, y, 40)) continue;
    m.chests.push_back({x, y, 0, 1, 0});
    found++;
  }
  for (int tries = 0; tries < 6000 && m.spawns.size() < 420; tries++) {
    double x = k.R(isl.cx - isl.hw, isl.cx + isl.hw);
    double y = k.R(isl.cy - isl.hh, isl.cy + isl.hh);
    if (landDepth(m.world, x, y) > -400 || !clear(x, y, 50)) continue;
    m.spawns.push_back({jsRound(x), jsRound(y)});
  }
  auto park = [&](double x, double y) {
    if (landDepth(m.world, x, y) <= -300 && clear(x, y, 60)) {
      double a = k.R(-3.1, 3.1);
      int c = (int)std::floor(k.rnd.next() * 6);
      m.cars.push_back({jsRound(x), jsRound(y), a, c, (int)m.cars.size()});
    }
  };
  for (const Town &t : m.towns)
    for (int i = 0; i < (t.city ? 4 : 2); i++) {
      double a = k.R(0, 6.28);
      double d = t.r * k.R(.75, 1.15);
      park(t.x + std::cos(a) * d, t.y + std::sin(a) * d);
    }
  for (int tries = 0, found = 0; tries < 2000 && found < 90; tries++) {
    size_t n = m.cars.size();
    double x = k.R(isl.cx - isl.hw, isl.cx + isl.hw);
    double y = k.R(isl.cy - isl.hh, isl.cy + isl.hh);
    park(x, y);
    if (m.cars.size() > n) found++;
  }
  k.finishChests();
  return m;
}

// The online island. This mirrors server.js so the client and server agree from the seed alone.
static inline MapData serverIsland(uint32_t seed) {
  MapData m;
  m.seed = seed;
  m.world.w = 12000; m.world.h = 8000; m.world.hasIsland = true;
  m.world.isl = {6000, 4000, 5000, 3000, 1500};
  MapMaker k(m, seed);
  const Island isl = m.world.isl;
  std::vector<std::pair<double, double>> spots;
  for (int gx = 0; gx < 4; gx++)
    for (int gy = 0; gy < 3; gy++) {
      double x = isl.cx + (gx - 1.5) * 2400 + k.R(-450, 450);
      double y = isl.cy + (gy - 1) * 1900 + k.R(-350, 350);
      if (k.rnd.next() < .88 && landDepth(m.world, x, y) < -950) spots.push_back({x, y});
    }
  for (auto &s : spots) {
    double cx = s.first, cy = s.second;
    m.towns.push_back({cx, cy, 760, "", false});
    auto cells = k.shuffledCells(4, 3);
    int count = (int)std::floor(k.R(7, 11));
    for (int i = 0; i < count; i++) k.townHouse(cx, cy, cells[i].first, cells[i].second, 1.5, 1.0, i == 0);
    if (k.rnd.next() < .6) k.tower(cx + 2 * 330 + 110, cy - 75);
  }
  k.rocks(380, 1 << 30, 90);
  for (int tries = 0, found = 0; tries < 900 && found < 60; tries++) {
    double x = k.R(isl.cx - isl.hw, isl.cx + isl.hw);
    double y = k.R(isl.cy - isl.hh, isl.cy + isl.hh);
    if (landDepth(m.world, x, y) > -250 || k.nearTown(x, y, 0)) continue;
    bool hit = false;
    for (const Piece &o : m.obstacles) if (x > o.x - 40 && x < o.x + o.w + 40 && y > o.y - 40 && y < o.y + o.h + 40) { hit = true; break; }
    if (hit) continue;
    m.chests.push_back({x, y, 0, 1, 0});
    found++;
  }
  for (int tries = 0; tries < 2000 && m.spawns.size() < 64; tries++) {
    double x = k.R(isl.cx - isl.hw, isl.cx + isl.hw);
    double y = k.R(isl.cy - isl.hh, isl.cy + isl.hh);
    if (landDepth(m.world, x, y) > -400) continue;
    bool hit = false;
    for (const Piece &o : m.obstacles) if (x > o.x - 50 && x < o.x + o.w + 50 && y > o.y - 50 && y < o.y + o.h + 50) { hit = true; break; }
    if (hit) continue;
    m.spawns.push_back({jsRound(x), jsRound(y)});
  }
  k.finishChests();
  return m;
}

// ---------- the storm ----------
struct Circle { double x = 0, y = 0, r = 0; };
struct StormStep { Circle from, to; double t0, wait, shrink, dps; };
struct StormPlan { std::vector<StormStep> steps; double length = 0; };
enum StormState { ST_WAIT, ST_SHRINK, ST_FINAL };
struct StormNow { double x, y, r; int phase; int state; double left, dps; Circle next; };

static inline StormPlan stormPlan(const World &world, uint32_t seed) {
  static const double P[6][4] = {{3700, 60, 60, 1}, {2400, 40, 50, 2}, {1500, 30, 40, 4}, {850, 25, 30, 7}, {420, 20, 25, 12}, {110, 15, 20, 20}};
  Mulberry rnd(seed ^ 0x9e3779b9u);
  const Island &i = world.isl;
  double sc = i.hw / 5000, tf = sc > 1.5 ? 1.9 : 1;
  Circle c{i.cx, i.cy, hypot2(i.hw, i.hh) + 120};
  double t = 0;
  StormPlan plan;
  for (auto &ph : P) {
    double r = ph[0] * sc, wait = ph[1] * tf, shrink = ph[2] * tf;
    Circle to;
    bool got = false;
    for (int k = 0; k < 60 && !got; k++) {
      double a = rnd.next() * PI * 2;
      double d = std::sqrt(rnd.next()) * (c.r - r) * .92;
      double x = c.x + std::cos(a) * d, y = c.y + std::sin(a) * d;
      if (landDepth(world, x, y) < -r * .35) { to = {x, y, r}; got = true; }
    }
    if (!got) to = {c.x, c.y, r};
    plan.steps.push_back({c, to, t, wait, shrink, ph[3]});
    t += wait + shrink;
    c = to;
  }
  plan.length = t + 45;
  return plan;
}
static inline StormNow stormAt(const StormPlan &p, double age) {
  for (size_t n = 0; n < p.steps.size(); n++) {
    const StormStep &s = p.steps[n];
    double into = age - s.t0;
    if (into < s.wait + s.shrink) {
      if (into <= s.wait) return {s.from.x, s.from.y, s.from.r, (int)n + 1, ST_WAIT, s.wait - into, s.dps, s.to};
      double q = (into - s.wait) / s.shrink;
      return {s.from.x + (s.to.x - s.from.x) * q, s.from.y + (s.to.y - s.from.y) * q, s.from.r + (s.to.r - s.from.r) * q,
              (int)n + 1, ST_SHRINK, s.shrink - (into - s.wait), s.dps, s.to};
    }
  }
  const StormStep &l = p.steps.back();
  return {l.to.x, l.to.y, l.to.r, (int)p.steps.size(), ST_FINAL, std::max(0.0, p.length - age), l.dps, l.to};
}
