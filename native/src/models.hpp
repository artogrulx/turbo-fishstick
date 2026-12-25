// 3D shapes. Every vertex is 10 floats: position, normal, colour, material (same layout the web game uses).
#pragma once
#include "game.hpp"

struct C3 { float x, y, z; };
static inline C3 v3(double x, double y, double z) { return {(float)x, (float)y, (float)z}; }
static inline C3 operator+(C3 a, C3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static inline C3 operator-(C3 a, C3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline C3 operator*(C3 a, double k) { return {(float)(a.x * k), (float)(a.y * k), (float)(a.z * k)}; }
static inline float dot3(C3 a, C3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline C3 cross3(C3 a, C3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static inline float len3(C3 a) { return std::sqrt(dot3(a, a)); }
static inline C3 norm3(C3 a) { float l = len3(a); return l > 0 ? a * (1.0 / l) : a; }
static inline C3 mix3(C3 a, C3 b, double k) { return a + (b - a) * k; }
static inline C3 dark(C3 a, double k) { return a * k; }
static inline C3 lerp3(C3 a, C3 b, double k) { return mix3(a, b, clampv(k, 0.0, 1.0)); }
static inline C3 hexc(uint32_t n) { return {((n >> 16) & 255) / 255.f, ((n >> 8) & 255) / 255.f, (n & 255) / 255.f}; }
static inline C3 rgb8(int r, int g, int b) { return {r / 255.f, g / 255.f, b / 255.f}; }

static const C3 FWD0 = {1, 0, 0}, RGT0 = {0, 1, 0}, UP0 = {0, 0, 1};

struct Mesh {
  std::vector<float> v;
  int SEG = 8, RING = 5;
  bool CAP = true;
  size_t count() const { return v.size() / 10; }
  void clear() { v.clear(); }
  void vert(C3 p, C3 n, C3 c, float m) {
    float a[10] = {p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z, m};
    v.insert(v.end(), a, a + 10);
  }
  void tri(C3 a, C3 b, C3 c, C3 n, C3 col, float m) { vert(a, n, col, m); vert(b, n, col, m); vert(c, n, col, m); }
  void quad(C3 a, C3 b, C3 c, C3 d, C3 n, C3 col, float m) { tri(a, b, c, n, col, m); tri(a, c, d, n, col, m); }
  // A column with a flat or sloped top, standing on z0.
  void hbox(double x, double y, double w, double h, double z0, const double t[4], C3 col, float m) {
    double c[4][2] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    C3 T[4], B[4];
    for (int i = 0; i < 4; i++) { T[i] = v3(c[i][0], c[i][1], t[i]); B[i] = v3(c[i][0], c[i][1], z0); }
    C3 n = norm3(cross3(T[1] - T[0], T[2] - T[0]));
    if (n.z < 0) n = n * -1;
    quad(T[0], T[1], T[2], T[3], n, col, m);
    for (int i = 0; i < 4; i++) {
      int j = (i + 1) % 4;
      double dx = c[j][0] - c[i][0], dy = c[j][1] - c[i][1], l = hypot2(dx, dy);
      if (l == 0) l = 1;
      if (t[i] - z0 < .01 && t[j] - z0 < .01) continue;
      quad(B[i], B[j], T[j], T[i], v3(dy / l, -dx / l, 0), col, m);
    }
  }
  void box(double x, double y, double z0, double w, double h, double z1, C3 col, float m) {
    double t[4] = {z1, z1, z1, z1};
    hbox(x, y, w, h, z0, t, col, m);
  }
  // A box with its own axes (centre, forward/right/up, half sizes).
  void obox(C3 c, C3 f, C3 r, C3 u, double hx, double hy, double hz, C3 col, float m) {
    auto P = [&](int sx, int sy, int sz) { return c + f * (hx * sx) + r * (hy * sy) + u * (hz * sz); };
    quad(P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), P(1, -1, 1), f, col, m);
    quad(P(-1, 1, -1), P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), f * -1, col, m);
    quad(P(-1, 1, -1), P(1, 1, -1), P(1, 1, 1), P(-1, 1, 1), r, col, m);
    quad(P(1, -1, -1), P(-1, -1, -1), P(-1, -1, 1), P(1, -1, 1), r * -1, col, m);
    quad(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), u, col, m);
    quad(P(-1, 1, -1), P(1, 1, -1), P(1, -1, -1), P(-1, -1, -1), u * -1, col, m);
  }
  void ell(C3 c, C3 f, C3 r, C3 u, double rx, double ry, double rz, C3 col, float m) {
    struct Q { C3 p, n; };
    for (int i = 0; i < RING; i++) {
      double a0 = PI * i / RING, a1 = PI * (i + 1) / RING;
      for (int j = 0; j < SEG; j++) {
        double b0 = 2 * PI * j / SEG, b1 = 2 * PI * (j + 1) / SEG;
        auto pt = [&](double a, double b) {
          double x = std::cos(a), s = std::sin(a), y = s * std::cos(b), z = s * std::sin(b);
          return Q{c + f * (x * rx) + r * (y * ry) + u * (z * rz), norm3(f * (x / rx) + r * (y / ry) + u * (z / rz))};
        };
        Q A = pt(a0, b0), B = pt(a0, b1), C = pt(a1, b1), D = pt(a1, b0);
        if (i > 0) { vert(A.p, A.n, col, m); vert(B.p, B.n, col, m); vert(C.p, C.n, col, m); }
        if (i < RING - 1) { vert(A.p, A.n, col, m); vert(C.p, C.n, col, m); vert(D.p, D.n, col, m); }
      }
    }
  }
  void sph(C3 c, double r, C3 col, float m) {
    int s0 = SEG, g0 = RING;
    SEG = 6; RING = 3;
    ell(c, FWD0, RGT0, UP0, r, r, r, col, m);
    SEG = s0; RING = g0;
  }
  void tube(C3 p0, C3 p1, double r0, double r1, C3 col, float m) {
    C3 a = norm3(p1 - p0), u = norm3(cross3(a, std::fabs(a.z) < .9 ? v3(0, 0, 1) : v3(1, 0, 0))), w = cross3(a, u);
    for (int j = 0; j < SEG; j++) {
      double b0 = 2 * PI * j / SEG, b1 = 2 * PI * (j + 1) / SEG;
      C3 n0 = u * std::cos(b0) + w * std::sin(b0), n1 = u * std::cos(b1) + w * std::sin(b1);
      C3 A = p0 + n0 * r0, B = p0 + n1 * r0, C = p1 + n1 * r1, D = p1 + n0 * r1;
      vert(A, n0, col, m); vert(B, n1, col, m); vert(C, n1, col, m); vert(A, n0, col, m); vert(C, n1, col, m); vert(D, n0, col, m);
    }
    if (CAP) sph(p1, r1 * 1.04, col, m);
  }
};

static inline C3 bone(C3 S, C3 H, double l1, double l2, C3 bend) {
  C3 d = H - S;
  double len = len3(d), reach = l1 + l2 - .5;
  if (len > reach) { d = d * (reach / len); len = reach; }
  C3 dir = norm3(d);
  double a = (l1 * l1 - l2 * l2 + len * len) / (2 * len), h = std::sqrt(std::max(0.0, l1 * l1 - a * a));
  C3 b = norm3(bend - dir * dot3(bend, dir));
  return S + dir * a + b * h;
}

// ---------- the world ----------
static const uint32_t BUILDING_COLORS[8] = {0xe4cca4, 0xc66050, 0x98acc6, 0xd8b262, 0x82b098, 0xc0987a, 0x7c808a, 0xaa7a48};
static const uint32_t ROOF_COLORS[6] = {0xa84640, 0x546278, 0x4a805c, 0x865c3a, 0x3a508c, 0xbe8c32};
static const uint32_t CARCOL[6] = {0xd23c32, 0x3c78dc, 0xf0c83c, 0x46aa5a, 0xebebf0, 0x9650c8};

static inline void emitPiece(Mesh &g, const Piece &o) {
  double t[4];
  C3 col;
  float m;
  if (o.kind == PK_RAMP) {
    double c[4][2] = {{o.x, o.y}, {o.x + o.w, o.y}, {o.x + o.w, o.y + o.h}, {o.x, o.y + o.h}};
    for (int i = 0; i < 4; i++) t[i] = topAt(o, c[i][0], c[i][1]);
    col = rgb8(200, 150, 86);
    m = 3;
  } else {
    double top = topAt(o, o.x, o.y);
    for (int i = 0; i < 4; i++) t[i] = top;
    if (o.built()) {
      col = o.kind == PK_ROOF ? rgb8(172, 78, 60) : o.kind == PK_FLOOR ? rgb8(170, 126, 72) : rgb8(150, 108, 60);
      m = o.kind == PK_ROOF ? 2.f : 3.f;
      double worn = .55 + .45 * clampv(o.hp / 100, 0.0, 1.0);
      col = col * worn;
    } else {
      int c = o.c < 0 ? 0 : o.c;
      col = o.edge ? rgb8(108, 128, 156) : o.roof ? hexc(ROOF_COLORS[c % 6]) : hexc(BUILDING_COLORS[c % 8]);
      if (o.roof) m = 2;
      else if (o.edge || o.tower || (o.top != NONE_ && o.top < 100)) m = 4;
      else if (o.top == LEVEL && o.z == 0) m = 1;
      else m = 4;
    }
  }
  g.hbox(o.x, o.y, o.w, o.h, o.z, t, col, m);
  // a trim around roofs and tower tops, so buildings have an edge that catches the light
  if (o.roof && !o.built()) {
    C3 trim = dark(col, .62);
    double z0 = LEVEL - 2, z1 = LEVEL + 17, p = 4;
    g.box(o.x - p, o.y - p, z0, o.w + 2 * p, 7, z1, trim, 4);
    g.box(o.x - p, o.y + o.h - 3, z0, o.w + 2 * p, 7, z1, trim, 4);
    g.box(o.x - p, o.y + 3, z0, 7, o.h - 6, z1, trim, 4);
    g.box(o.x + o.w - 3, o.y + 3, z0, 7, o.h - 6, z1, trim, 4);
  }
  if (o.tower) {
    C3 trim = dark(col, .7);
    for (int i = 0; i < 4; i++) {
      double px = o.x + (i & 1 ? o.w - 8 : -4), py = o.y + (i & 2 ? o.h - 8 : -4);
      g.box(px, py, 0, 12, 12, 336, trim, 4);
    }
  }
}

static inline void emitCar(Mesh &g, double x, double y, double a, int ci) {
  C3 f = v3(std::cos(a), std::sin(a), 0), r = v3(-std::sin(a), std::cos(a), 0), col = hexc(CARCOL[ci % 6]);
  auto P = [&](double k, double m, double z) { return v3(x, y, z) + f * k + r * m; };
  g.obox(P(0, 0, 16), f, r, UP0, 46, 21, 8, col, 3);
  g.obox(P(-6, 0, 30), f, r, UP0, 24, 18, 8, v3(.62, .8, .92), 9);
  g.obox(P(-6, 0, 38.6), f, r, UP0, 25, 19, 1.2, dark(col, .7), 3);
  g.obox(P(0, 0, 9), f, r, UP0, 48, 22, 2, v3(.15, .15, .17), 7);
  int s0 = g.SEG, g0 = g.RING;
  bool cap = g.CAP;
  g.SEG = 12; g.RING = 5; g.CAP = false;
  for (int k : {-30, 30})
    for (int m : {-22, 22}) {
      g.tube(P(k, m - 3.5, 9), P(k, m + 3.5, 9), 9.5, 9.5, v3(.07, .07, .08), 0);
      g.ell(P(k, m + (m > 0 ? 3.6 : -3.6), 9), f, r, UP0, 4.6, 1, 4.6, v3(.55, .56, .6), 7);
    }
  g.SEG = s0; g.RING = g0; g.CAP = cap;
  g.obox(P(46, 13, 18), f, r, UP0, 3, 4, 3, v3(1, .95, .6), 8);
  g.obox(P(46, -13, 18), f, r, UP0, 3, 4, 3, v3(1, .95, .6), 8);
  g.obox(P(-46, 13, 18), f, r, UP0, 1.5, 4, 2.5, v3(.9, .1, .08), 8);
  g.obox(P(-46, -13, 18), f, r, UP0, 1.5, 4, 2.5, v3(.9, .1, .08), 8);
}

static inline void emitChest(Mesh &g, const Chest &c, bool open) {
  static const uint32_t TIER[4] = {0xa0642d, 0xa0642d, 0xc9812c, 0xd9aa28};
  int t = std::min(3, c.tier > 0 ? c.tier : 1);
  C3 col = hexc(TIER[t]), dk = v3(.25, .25, .28);
  double z = c.z;
  g.obox(v3(c.x, c.y, z + 11), FWD0, RGT0, UP0, 26, 17, 11, col, 3);
  g.obox(v3(c.x, c.y, z + 4), FWD0, RGT0, UP0, 27, 18, 1.6, dk, 7);
  g.obox(v3(c.x, c.y, z + 17), FWD0, RGT0, UP0, 27, 18, 1.6, dk, 7);
  if (open) {
    g.obox(v3(c.x, c.y - 16, z + 28), FWD0, RGT0, UP0, 26, 2, 11, mix3(col, v3(1, 1, 1), .1), 3);
    g.obox(v3(c.x, c.y, z + 22), FWD0, RGT0, UP0, 23, 14, 1, v3(.08, .05, .03), 0);
  } else {
    g.obox(v3(c.x, c.y, z + 25), FWD0, RGT0, UP0, 26, 17, 5, mix3(col, v3(1, 1, 1), .08), 3);
    g.obox(v3(c.x, c.y, z + 25), FWD0, RGT0, UP0, 27, 3, 5.4, dk, 7);
    g.obox(v3(c.x + 27, c.y, z + 19), FWD0, RGT0, UP0, 1.2, 3, 3, v3(.95, .8, .3), 8);
  }
}

static inline void emitRifle(Mesh &g, C3 o, C3 f, C3 r, C3 u, double s, bool sniper) {
  double L = sniper ? 1.25 : 1;
  C3 body = v3(.13, .14, .14), wood = v3(.2, .2, .22), metal = v3(.3, .31, .33);
  auto B = [&](double dx, double dy, double dz, double hx, double hy, double hz, C3 col, float m) {
    g.obox(o + f * (dx * s) + r * (dy * s) + u * (dz * s), f, r, u, hx * s, hy * s, hz * s, col, m);
  };
  B(8, 0, 0, 10, 1.9, 2.6, body, 7);
  B(26 * L, 0, .6, 11 * L, 1.6, 1.8, metal, 7);
  B(46 * L, 0, .7, 12 * L, .55, .55, v3(.1, .1, .11), 7);
  B(-9, 0, -.8, 7, 1.5, 2.3, wood, 5);
  B(2, 0, -6.5, 2, 1.4, 5.5, body, 7);
  B(-2, 0, -4.5, 1.6, 1.1, 3.4, body, 7);
  B(4, 0, 3.4, 8, .7, .9, metal, 7);
  if (sniper) {
    B(8, 0, 5, 9, 1.5, 1.6, v3(.08, .08, .09), 7);
    B(-1, 0, 5, 1.4, 1.9, 1.9, v3(.1, .1, .1), 7);
    B(17, 0, 5, 1.4, 1.9, 1.9, v3(.1, .1, .1), 7);
  } else
    B(10, 0, 3.8, 1.2, .8, 1.2, v3(.1, .1, .1), 7);
}

static inline void emitPick(Mesh &g, C3 o, C3 f, C3 r, C3 u, double sc, double sw) {
  (void)r;
  double th = sw > 0 ? 1.55 - 2.15 * sw : .62, c = std::cos(th), n = std::sin(th);
  C3 d = f * c + u * n, q = f * -n + u * c;
  auto P = [&](double k, double m) { return o + d * (k * sc) + q * (m * sc); };
  g.tube(P(-9, 0), P(36, 0), 1.5 * sc, 1.4 * sc, v3(.42, .27, .14), 3);
  g.tube(P(36, -13), P(36, 12), 1.7 * sc, .7 * sc, v3(.34, .36, .4), 7);
  g.tube(P(36, -2), P(36, 2), 2.2 * sc, 2.2 * sc, v3(.2, .2, .22), 7);
}

// ---------- fighters ----------
struct Skin {
  uint32_t jacket, shade, pants, boots, trim, pack, hair, skin;
  double fem;
};
static const Skin SELF_LOOKS[3] = {
    {0x2f7de1, 0x1f55a8, 0x3a4262, 0x7a4a2a, 0xffd23f, 0xf28c28, 0x6b3f1d, 0xeab38a, 0},
    {0xe8468f, 0xa92a65, 0x43356b, 0xeae6f0, 0xffe3f2, 0x8f5fe0, 0x9a421c, 0xeab38a, 1},
    {0x23b06a, 0x157a4b, 0x3a4262, 0x7a4a2a, 0xffd23f, 0x3f6fd8, 0x3a2415, 0xeab38a, .5}};
static const Skin RIVALS[3] = {
    {0xe0524d, 0xa8322f, 0x3d3436, 0x2b2224, 0xffe08a, 0x5a6070, 0x2a1c14, 0xd89a72, 0},
    {0x9159d6, 0x62359c, 0x2e2b48, 0x231f33, 0x6ff0d0, 0xe86aa6, 0xf2d16b, 0xf0bd96, 0},
    {0x1fae9a, 0x147564, 0x43362c, 0x2c221b, 0xff9f45, 0x8a5a38, 0x111111, 0xa96f4c, 0}};

static inline Skin skinFor(const Actor &p) {
  const std::string &n = p.name.empty() ? p.id : p.name;
  int sum = 0;
  for (unsigned char c : n) sum += c;
  Skin s = RIVALS[sum % 3];
  s.fem = p.look == 1 ? 1 : p.look == 2 ? .5 : p.look == 0 ? 0 : (double)((sum >> 1) % 2);
  return s;
}

struct SurfPt { C3 p, n; };
struct PatchPt { double y, z, L; C3 c; };
struct SkinPt { double y, z, L; };

// The close-up fighter parts, each built once per outfit.
struct KitSrc {
  Mesh body[2], head, eyes[2], hand[2], shoe;
};

struct Baker {
  Skin sk_;
  double QL = 1;
  C3 sk, hair, jacket, shade, pants, boots, trim, pack, eye, brow, lip, cap, glove, cuff, vest;
  double fm = 0;
  Mesh *g = nullptr;
  static constexpr double HX = 8.2, HY = 7.4, HZ = 9.4, EC = 3.0, EW = 1.95, EZ = 1.0;
  C3 JC = {1.9f, 0, -5.2f};
  double JRx = 5.6, JRy = 5.6, JRz = 4.6;

  Baker(const Skin &s, double q) : sk_(s), QL(q) {
    static const C3 EYES[5] = {{.2f, .42f, .74f}, {.36f, .22f, .1f}, {.24f, .5f, .3f}, {.52f, .38f, .16f}, {.42f, .48f, .54f}};
    int eyeI = 0;
    for (char c : fmt("#%06x", s.jacket)) eyeI += (unsigned char)c;
    fm = s.fem;
    sk = hexc(s.skin); hair = hexc(s.hair); jacket = hexc(s.jacket); shade = hexc(s.shade); pants = hexc(s.pants); boots = hexc(s.boots);
    trim = hexc(s.trim); pack = hexc(s.pack);
    eye = EYES[eyeI % 5];
    brow = mix3(hair, v3(.05, .04, .03), .35);
    lip = mix3(sk, v3(.74 + .06 * fm, .26 - .06 * fm, .27), .42 + .3 * fm);
    cap = mix3(shade, v3(.22, .25, .18), .6);
    glove = v3(.12, .12, .13);
    cuff = mix3(trim, v3(.2, .2, .2), .45);
    vest = mix3(shade, v3(.12, .13, .12), .55);
    JRy = 5.6 - .7 * fm;
  }

  void E(C3 c, double rx, double ry, double rz, C3 col, float m, int s = 10, int r = 6, C3 f = FWD0, C3 rg = RGT0, C3 u = UP0) {
    g->SEG = std::max(5, (int)jsRound(s * QL));
    g->RING = std::max(3, (int)jsRound(r * QL));
    g->ell(c, f, rg, u, rx, ry, rz, col, m);
  }
  void T(C3 a, C3 b, double r0, double r1, C3 col, float m, int s = 8) {
    if (QL < 1 && std::max(r0, r1) < .17) return;
    g->SEG = std::max(4, (int)jsRound(s * QL));
    g->CAP = std::max(r0, r1) > .3;
    g->tube(a, b, r0, r1, col, m);
    g->CAP = true;
  }
  void BX(C3 c, double hx, double hy, double hz, C3 col, float m, C3 f = FWD0, C3 r = RGT0, C3 u = UP0) { g->obox(c, f, r, u, hx, hy, hz, col, m); }
  void SP(C3 c, double r, C3 col, float m, int s = 6) {
    if (QL < 1 && r < .3) return;
    E(c, r, r, r, col, m, s, std::max(3, s >> 1));
  }
  SurfPt skull(double y, double z, double L) const {
    double x = HX * std::sqrt(std::max(.03, 1 - std::pow(y / HY, 2) - std::pow(z / HZ, 2)));
    C3 n = norm3(v3(x / (HX * HX), y / (HY * HY), z / (HZ * HZ)));
    return {v3(x, y, z) + n * L, n};
  }
  SurfPt jaw(double y, double z, double L) const {
    double q = 1 - std::pow((y - JC.y) / JRy, 2) - std::pow((z - JC.z) / JRz, 2), x = JC.x + JRx * std::sqrt(std::max(.03, q));
    C3 n = norm3(v3((x - JC.x) / (JRx * JRx), (y - JC.y) / (JRy * JRy), (z - JC.z) / (JRz * JRz)));
    return {v3(x, y, z) + n * L, n};
  }
  template <class F> void patch(int NI, int NJ, F fn, float m, bool onJaw = false) {
    if (QL < 1) {
      NI = std::max(std::min(NI, 2), (int)jsRound(NI * QL));
      NJ = std::max(std::min(NJ, 2), (int)jsRound(NJ * QL));
    }
    for (int i = 0; i < NI; i++)
      for (int j = 0; j < NJ; j++) {
        int q[4][2] = {{i, j}, {i + 1, j}, {i + 1, j + 1}, {i, j + 1}};
        SurfPt s[4];
        C3 c[4];
        for (int k = 0; k < 4; k++) {
          PatchPt p = fn((double)q[k][0] / NI, (double)q[k][1] / NJ);
          s[k] = onJaw ? jaw(p.y, p.z, p.L) : skull(p.y, p.z, p.L);
          c[k] = p.c;
        }
        static const int order[6] = {0, 1, 2, 0, 2, 3};
        for (int k : order) g->vert(s[k].p, s[k].n, c[k], m);
      }
  }
  void skinTube(const std::vector<SkinPt> &pts, double r0, double r1, C3 col, float m, int seg = 5, bool onJaw = false) {
    for (size_t i = 0; i + 1 < pts.size(); i++) {
      double k0 = (double)i / (pts.size() - 1), k1 = (double)(i + 1) / (pts.size() - 1);
      C3 a = onJaw ? jaw(pts[i].y, pts[i].z, pts[i].L).p : skull(pts[i].y, pts[i].z, pts[i].L).p;
      C3 b = onJaw ? jaw(pts[i + 1].y, pts[i + 1].z, pts[i + 1].L).p : skull(pts[i + 1].y, pts[i + 1].z, pts[i + 1].L).p;
      T(a, b, r0 + (r1 - r0) * k0, r0 + (r1 - r0) * k1, col, m, seg);
    }
  }
  static double eyeY(double s, double u) { return s * (EC + u * EW); }
  static double eyeTilt(double u) { return .2 * u; }
  static double hUp(double u) { return .7 * std::pow(std::max(0.0, 1 - u * u), .72); }
  static double hLo(double u) { return .52 * std::pow(std::max(0.0, 1 - u * u), .72); }
  static double eyeZ(double u, double v) { return EZ + eyeTilt(u) + (v > 0 ? v * hUp(u) : v * hLo(u)); }
  static double eyeLift(double u, double v) {
    return .05 + .27 * std::sqrt(std::max(0.0, 1 - u * u)) * std::pow(std::max(0.0, 1 - std::pow(std::fabs(v), 1.6)), .6);
  }
  SkinPt eyeP(double s, double u, double v, double L) const { return {eyeY(s, u), eyeZ(u, v), L}; }

  void bakeEye(double s, bool open) {
    C3 dk = v3(.05, .04, .036);
    auto cl = [](double v) { return clampv(v, 0.0, 1.0); };
    if (open) {
      patch(12, 6, [&](double a, double b) {
        double u = -1 + 2 * a, v = -1 + 2 * b, k = cl((-u - .55) / .45), edge = cl((std::fabs(v) - .55) / .45) * .16 + cl((u - .8) / .2) * .1;
        C3 c = v3(.95, .94, .91);
        c = lerp3(c, v3(.88, .43, .41), k * .95);
        c = lerp3(c, v3(.8, .5, .48), edge);
        return PatchPt{eyeY(s, u), eyeZ(u, v), eyeLift(u, v), c};
      }, 9);
      double iu = .04, iy = eyeY(s, iu), iz = EZ + eyeTilt(iu) - .03, ri = .84;
      C3 base = eye, lite = lerp3(base, v3(.95, .85, .6), .38), dkr = dark(base, .3);
      auto clipZ = [&](double y, double z) {
        double u = clampv(std::fabs((s * y - EC) / EW + 1) / 2, 0.0, 1.0) * 2 - 1, uu = clampv((s * y - EC) / EW, -.99, .99);
        (void)u;
        return std::max(EZ + eyeTilt(uu) - hLo(uu) * .96, std::min(EZ + eyeTilt(uu) + hUp(uu) * .96, z));
      };
      auto iris = [&](double rad, double Lb, const std::function<C3(double, double)> &colf, int ni, int nj) {
        patch(ni, nj, [&](double a, double b) {
          double rho = a * rad / ri, th = b * PI * 2, y = iy + std::cos(th) * a * rad, z0 = iz + std::sin(th) * a * rad, z = clipZ(y, z0);
          double uu = clampv((s * y - EC) / EW, -.99, .99);
          double vv = z >= EZ + eyeTilt(uu) ? (z - EZ - eyeTilt(uu)) / std::max(.2, hUp(uu)) : (z - EZ - eyeTilt(uu)) / std::max(.2, hLo(uu));
          return PatchPt{y, z, eyeLift(uu, vv) + Lb, colf(rho, th)};
        }, 7);
      };
      iris(ri, .045, [&](double rho, double th) {
        C3 c = lerp3(lite, base, rho * 1.1);
        c = mix3(c, dark(c, .78), .5 + .5 * std::sin(th * 11));
        return lerp3(c, dkr, (rho - .8) / .2);
      }, 4, 16);
      iris(.34, .07, [](double, double) { return v3(.015, .015, .02); }, 1, 10);
      auto glint = [&](double dy, double dz, double rad) {
        patch(1, 6, [&](double a, double b) {
          double th = b * PI * 2;
          return PatchPt{iy + s * dy + std::cos(th) * a * rad, iz + dz + std::sin(th) * a * rad, eyeLift(.05, 0) + .1, v3(1, 1, 1)};
        }, 8);
      };
      glint(.3, .36, .17);
      glint(-.22, -.28, .08);
      patch(12, 2, [&](double a, double b) {
        double u = -1 + 2 * a, v = 1 + b * .62;
        C3 c = fm > .6 ? lerp3(sk, v3(.5, .34, .62), .34 + .2 * (1 - b)) : lerp3(sk, v3(.7, .38, .38), .18 + .1 * (1 - b));
        return PatchPt{eyeY(s, u), eyeZ(u, v), eyeLift(u, 0) * .9 * (1 - b) + .03, c};
      }, 6);
      std::vector<SkinPt> lash;
      for (int i = 0; i <= 8; i++) { double u = -.95 + i * .2375; lash.push_back(eyeP(s, u, 1, .06)); }
      skinTube(lash, .1, .17, dk, 5, 4);
      skinTube({eyeP(s, 1, 1, .06), eyeP(s, 1.28, 1.45, .1), eyeP(s, 1.6, 2.05, .14)}, .14, .04, dk, 5, 4);
      for (int i = 0; i < 7; i++) {
        double u = -.6 + i * .25;
        C3 a = skull(eyeY(s, u), eyeZ(u, 1), .07).p, b = skull(eyeY(s, u + .12 + i * .015), eyeZ(u + .12, 1.7 + .14 * i / 6), .55 + .05 * (i % 3) + .35 * fm).p;
        T(a, b, .045 + .012 * fm, .012, dk, 5, 4);
      }
      std::vector<SkinPt> crease;
      for (int i = 0; i <= 8; i++) { double u = -.9 + i * .25; crease.push_back(eyeP(s, u, 1.55 + .1 * std::sin(u * 2), .04)); }
      skinTube(crease, .075, .07, lerp3(sk, v3(.3, .15, .15), .3), 6, 4);
      std::vector<SkinPt> wl;
      for (int i = 0; i <= 8; i++) { double u = -.8 + i * .2; wl.push_back(eyeP(s, u, -1, .05)); }
      skinTube(wl, .07, .07, v3(.82, .46, .43), 9, 4);
      for (int i = 0; i < 4; i++) {
        double u = -.2 + i * .3;
        C3 a = skull(eyeY(s, u), eyeZ(u, -1), .05).p, b = skull(eyeY(s, u + .05), eyeZ(u + .04, -1.55), .3).p;
        T(a, b, .03, .01, v3(.2, .15, .13), 5, 4);
      }
      patch(12, 2, [&](double a, double b) {
        double u = -1 + 2 * a, v = -1 - b * .9;
        return PatchPt{eyeY(s, u), eyeZ(u, v), .02, lerp3(sk, v3(.58, .36, .48), .15 * (1 - b * .6))};
      }, 6);
      skinTube({eyeP(s, -1, 0, .05), eyeP(s, -1.12, .5, .06), eyeP(s, -1.2, 1.1, .06)}, .09, .06, lerp3(sk, v3(.4, .2, .2), .4), 6, 4);
      skinTube({eyeP(s, 1, 0, .05), eyeP(s, 1.35, -.15, .05), eyeP(s, 1.75, -.4, .04)}, .085, .04, lerp3(sk, v3(.4, .2, .2), .4), 6, 4);
      skinTube({eyeP(s, 1.1, -.5, .03), eyeP(s, 1.8, -1.05, .03)}, .045, .02, lerp3(sk, v3(.45, .25, .25), .3), 6, 4);
      skinTube({eyeP(s, 1.1, .5, .03), eyeP(s, 1.9, .9, .03)}, .045, .02, lerp3(sk, v3(.45, .25, .25), .3), 6, 4);
    } else {
      patch(12, 4, [&](double a, double b) {
        double u = -1 + 2 * a, v = -1 + 2 * b;
        return PatchPt{eyeY(s, u), eyeZ(u, v * .9), eyeLift(u, v) * .7 + .04, lerp3(sk, v3(.7, .4, .4), .14 + .06 * (1 - std::fabs(v)))};
      }, 6);
      std::vector<SkinPt> lid;
      for (int i = 0; i <= 8; i++) {
        double u = -.95 + i * .2375;
        lid.push_back({eyeY(s, u), EZ + eyeTilt(u) - .12 - .2 * std::sqrt(std::max(0.0, 1 - u * u)) * .9, .12});
      }
      skinTube(lid, .1, .16, dk, 5, 4);
      for (int i = 0; i < 8; i++) {
        double u = -.5 + i * .2, z0 = EZ + eyeTilt(u) - .12 - .18 * std::sqrt(std::max(0.0, 1 - u * u));
        C3 a = skull(eyeY(s, u), z0, .14).p, b = skull(eyeY(s, u + .07), z0 - .55, .3).p;
        T(a, b, .04, .012, dk, 5, 4);
      }
      std::vector<SkinPt> crease;
      for (int i = 0; i <= 8; i++) { double u = -.9 + i * .25; crease.push_back(eyeP(s, u, 1.45, .05)); }
      skinTube(crease, .07, .065, lerp3(sk, v3(.3, .15, .15), .3), 6, 4);
    }
    auto bz = [&](double u) { return EZ + eyeTilt(u) + hUp(0) + 1.5 + (.5 + .3 * fm) * (1 - std::pow((u - .35) / 1.7, 2)); };
    std::vector<SkinPt> br, br2;
    for (int i = 0; i <= 7; i++) { double u = -1.3 + i * .45; br.push_back({eyeY(s, u), bz(u), .3}); }
    skinTube(br, .52 - .2 * fm, .2, brow, 5, 5);
    for (int i = 0; i <= 7; i++) { double u = -1.3 + i * .45; br2.push_back({eyeY(s, u), bz(u) - .28 + .05 * i, .36}); }
    skinTube(br2, .36 - .14 * fm, .12, brow, 5, 4);
  }

  void bakeHead() {
    C3 skd = dark(sk, .92), blush = mix3(sk, v3(.95, .45, .42), .09 + .05 * fm), stub = fm < .3 ? mix3(sk, hair, .17) : sk;
    E(v3(0, 0, 0), HX, HY, HZ, sk, 6, 22, 14);
    E(JC, JRx, JRy, JRz, stub, 6, 16, 10);
    E(v3(5.3, 0, -7.9), 2.4 - .3 * fm, 2.9 - .5 * fm, 1.6 - .1 * fm, stub, 6, 12, 7);
    E(v3(5.3, 0, -8.7), 1.2, 1.3, .6, mix3(sk, v3(.55, .35, .3), .1), 6, 8, 4);
    for (int s : {-1, 1}) {
      E(v3(5.0, s * 4.5, -1.6), 1.6, 2.2, 2.0, blush, 6, 10, 6);
      E(v3(5.6, s * 4.6, .1), 1.0, 1.5, .9, sk, 6, 8, 5);
      E(v3(-.6, s * 7.15, .3), 1.3, .95, 2.8, sk, 6, 10, 6);
      E(v3(-.35, s * 7.75, .3), .75, .4, 1.7, dark(sk, .74), 6, 8, 5);
      E(v3(-.7, s * 7.25, -2.7), .75, .7, .85, sk, 6, 8, 5);
      E(v3(-.4, s * 7.45, 2.2), .9, .55, .9, sk, 6, 6, 4);
      if (fm < .7) E(v3(2.6, s * 6.7, 2.6 - .5 * (1 - fm)), 1.0 + .1 * (1 - fm), .45 + .05 * (1 - fm), 2.0 + .6 * (1 - fm), hair, 5, 8, 5);
      E(v3(7.3, s * 1.35, -2.8), 1.0, .95, .8, sk, 6, 8, 5);
      SP(v3(8.0, s * .8, -3.55), .3, v3(.3, .17, .15), 6, 6);
    }
    T(v3(7.0, 0, 2.0), v3(8.4, 0, -1.9), .62, .95, sk, 6, 10);
    E(v3(8.85, 0, -2.5), 1.25, 1.0, 1.1, sk, 6, 10, 6);
    E(v3(8.3, 0, -3.3), .9, 1.35, .55, sk, 6, 8, 4);
    auto zl = [](double u) { return -5.55 + .42 * u * u; };
    patch(16, 4, [&](double a, double b) {
      double u = -1 + 2 * a, th = .95 * std::pow(std::max(0.0, 1 - u * u), .55) - .18 * std::exp(-std::pow(u / .14, 2));
      return PatchPt{u * 2.55, zl(u) + b * th, .05 + .26 * std::sin(PI * b) * std::pow(std::max(0.0, 1 - u * u), .35), lerp3(lip, sk, .25 * b * b)};
    }, 9, true);
    patch(16, 4, [&](double a, double b) {
      double u = -1 + 2 * a, th = 1.12 * std::pow(std::max(0.0, 1 - u * u), .5);
      return PatchPt{u * 2.35, zl(u) - b * th, .05 + .3 * std::sin(PI * b) * std::pow(std::max(0.0, 1 - u * u), .3), lerp3(lip, v3(.98, .62, .58), .2 * std::sin(PI * b))};
    }, 9, true);
    std::vector<SkinPt> seam;
    for (int i = 0; i <= 12; i++) { double u = -1 + i / 6.0; seam.push_back({u * 2.62, zl(u) - .02, .07}); }
    skinTube(seam, .11, .11, v3(.2, .06, .07), 5, 4, true);
    T(jaw(-.5, -4.6, .05).p, jaw(-.6, -3.6, .05).p, .08, .07, skd, 6, 4);
    T(jaw(.5, -4.6, .05).p, jaw(.6, -3.6, .05).p, .08, .07, skd, 6, 4);
    T(v3(-.4, 0, -7.5), v3(.1, 0, -14.5), 3.25 - .6 * fm, 3.55 - .7 * fm, sk, 6, 14);
    if (fm < .7) E(v3(2.6, 0, -11.2), 1.1, 1.3, 1.4, skd, 6, 8, 5);
    E(v3(6.0, 0, 5.7), 2.3, 5.5, 1.3, hair, 5, 10, 5);
    if (fm < .3)
      E(v3(-3.9, 0, .2), 5.0, 7.2, 7.4, hair, 5, 16, 9);
    else if (fm < .7) {
      E(v3(-4.3, 0, -.6), 5.4, 7.15, 8.2, hair, 5, 16, 9);
      T(v3(-8, 0, 2.6), v3(-12.6, 0, -1.6), 2.3, 1.9, hair, 5, 8);
      T(v3(-12.6, 0, -1.6), v3(-13.5, 0, -10), 1.9, 1.1, hair, 5, 8);
      SP(v3(-9.3, 0, 1.6), 1.2, trim, 5, 6);
    } else {
      E(v3(-4.8, 0, -3.4), 5.6, 7.7, 11.4, hair, 5, 16, 9);
      E(v3(-7.2, 0, -9.5), 3.2, 6.2, 4.6, hair, 5, 12, 7);
      static const double mane[5][3] = {{-6, 0, 4}, {-12, 0, -1}, {-14.6, 0, -9}, {-14.6, 0, -18}, {-13.8, 0, -28}};
      static const double thick[5] = {3.4, 3.3, 3.1, 2.7, 1.2};
      for (double dy : {-3.4, 0.0, 3.4})
        for (int i = 0; i < 4; i++)
          T(v3(mane[i][0] + std::fabs(dy) * .2, dy * (i ? 1 : .5), mane[i][2]), v3(mane[i + 1][0] + std::fabs(dy) * .2, dy * (i < 3 ? 1 : .5), mane[i + 1][2]), thick[i], thick[i + 1], hair, 5, 8);
      T(v3(-13.6, -3.8, -1.6), v3(-13.6, 3.8, -1.6), 1.5, 1.5, trim, 5, 8);
      for (int s : {-1, 1}) {
        T(v3(1.8, s * 6.9, 3.8), v3(.4, s * 8.2, -3.6), 1.5, 1.5, hair, 5, 8);
        T(v3(.4, s * 8.2, -3.6), v3(-1.8, s * 8.6, -12.8), 1.5, 1.1, hair, 5, 8);
        T(v3(3.8, s * 6.2, 3.2), v3(3.2, s * 7.5, -2.6), 1.0, .8, hair, 5, 6);
        E(v3(5.2, s * 3.2, 6.5), 2.0, 3.0, 1.1, hair, 5, 8, 5);
      }
    }
    E(v3(-1, 0, 7), 8.9, 8.1, 4.3, cap, 5, 18, 9);
    E(v3(-1, 0, 5.3), 8.2, 7.5, .5, trim, 5, 18, 3);
    C3 pf = v3(std::cos(.2), 0, -std::sin(.2)), pu = v3(std::sin(.2), 0, std::cos(.2));
    E(v3(9.8, 0, 5.1), 4.7, 6.1, .5, dark(cap, .85), 5, 14, 4, pf, RGT0, pu);
    SP(v3(-1, 0, 11.3), .7, trim, 5, 6);
  }

  void bakeHand(int side) {
    C3 gl = glove, tip = sk, nail = v3(.9, .78, .7);
    double cd = -side;
    E(v3(2.0, 0, 0), 2.7, 1.9, 2.35, gl, 5, 12, 7);
    E(v3(1.7, -cd * .9, 0), 2.3, 1.2, 2.1, dark(gl, .85), 5, 10, 6);
    T(v3(-1.8, 0, 0), v3(-.2, 0, 0), 3.15, 3.05, cuff, 5, 12);
    T(v3(-3.6, 0, 0), v3(-1.8, 0, 0), 3.05, 3.15, gl, 5, 12);
    static const double zs[4] = {1.55, .52, -.52, -1.55};
    if (QL < 1) {
      for (int k = 0; k < 4; k++) T(v3(3.6, cd * .2, zs[k]), v3(5.9, cd * 1.4, zs[k]), .62, .55, gl, 5, 5);
      T(v3(1.3, cd * .2, 2.5), v3(3.6, cd * 1.4, 3.2), .8, .65, gl, 5, 5);
      if (side < 0) BX(v3(-2.4, -cd * 3.2, 0), 1.5, .35, 1.7, v3(.08, .08, .09), 7);
      return;
    }
    static const double ln[4][3] = {{1.8, 1.5, 1.2}, {2.0, 1.7, 1.35}, {1.9, 1.6, 1.25}, {1.5, 1.25, 1.0}};
    static const double bendA[3] = {.28, .95, .85};
    for (int k = 0; k < 4; k++) {
      C3 p = v3(3.9, cd * .2, zs[k]);
      SP(p, .78, gl, 5, 6);
      double ang = 0;
      for (int j = 0; j < 3; j++) {
        ang += bendA[j];
        C3 d = v3(std::cos(ang), cd * std::sin(ang), 0), q = v3(p.x + d.x * ln[k][j], p.y + d.y * ln[k][j], p.z);
        T(p, q, .66 - j * .06, .6 - j * .06, j < 2 ? gl : tip, 5, 6);
        if (j == 2) E(v3(q.x - d.x * .25, q.y + cd * (-.1), q.z), .35, .42, .38, nail, 9, 6, 4);
        p = q;
      }
    }
    C3 p = v3(1.3, cd * .2, 2.5);
    SP(p, .95, gl, 5, 6);
    C3 q = v3(p.x + 1.6, p.y + cd * .6, p.z + .9);
    T(p, q, .82, .74, gl, 5, 6);
    C3 q2 = v3(q.x + 1.2, q.y + cd * .9, q.z + .2);
    T(q, q2, .72, .62, tip, 5, 6);
    E(v3(q2.x - .1, q2.y, q2.z + .3), .36, .44, .38, nail, 9, 6, 4);
    for (int k = 0; k < 4; k++) SP(v3(3.2, -cd * 1.4, zs[k]), .55, dark(gl, .92), 5, 6);
    T(v3(1.0, -cd * 1.9, -2.3), v3(1.0, -cd * 1.9, 2.3), .28, .28, cuff, 5, 5);
    if (side < 0) {
      BX(v3(-2.4, -cd * 3.2, 0), 1.5, .35, 1.7, v3(.08, .08, .09), 7);
      BX(v3(-2.4, -cd * 3.57, 0), 1.1, .06, 1.25, v3(.25, .8, .9), 8);
      T(v3(-2.4, -cd * 3.2, -1.8), v3(-2.4, -cd * 3.2, 1.8), .2, .2, cuff, 5, 5);
    }
  }

  void bakeShoe() {
    C3 bt = boots, bd = dark(bt, .72), sole = v3(.07, .07, .08), mid = v3(.86, .85, .8);
    if (QL < 1) {
      E(v3(3.7, 0, -5.6), 8.9, 4.0, 1.0, sole, 5, 12, 4);
      E(v3(3.7, 0, -4.7), 8.7, 3.95, .85, mid, 5, 12, 4);
      E(v3(3.0, 0, -1.5), 7.7, 3.55, 3.3, bt, 5, 12, 6);
      E(v3(9.0, 0, -3.1), 3.5, 3.15, 2.4, mix3(bt, trim, .2), 5, 10, 5);
      E(v3(-2.8, 0, -2.3), 3.1, 3.4, 3.5, bd, 5, 10, 5);
      E(v3(-.8, 0, .5), 4.1, 4.1, 1.4, dark(bt, .9), 5, 10, 4);
      T(v3(-1.2, 3.82, -3.9), v3(8.4, 3.55, -3.5), .4, .34, trim, 5, 4);
      T(v3(-1.2, -3.82, -3.9), v3(8.4, -3.55, -3.5), .4, .34, trim, 5, 4);
      return;
    }
    E(v3(3.7, 0, -5.6), 8.9, 4.0, 1.0, sole, 5, 16, 5);
    for (int i = 0; i < 8; i++) BX(v3(-2.6 + i * 1.85, 0, -6.55), .6, 3.3, .32, v3(.04, .04, .045), 5);
    E(v3(3.7, 0, -4.7), 8.7, 3.95, .85, mid, 5, 16, 5);
    E(v3(3.0, 0, -1.5), 7.7, 3.55, 3.3, bt, 5, 16, 9);
    E(v3(9.0, 0, -3.1), 3.5, 3.15, 2.4, bt, 5, 12, 7);
    E(v3(10.4, 0, -2.9), 2.4, 2.85, 2.1, mix3(bt, trim, .25), 5, 12, 7);
    E(v3(-2.8, 0, -2.3), 3.1, 3.4, 3.5, bd, 5, 12, 7);
    E(v3(-4.8, 0, -2.9), 1.1, 1.5, 1.6, dark(bt, .55), 5, 8, 5);
    E(v3(-.8, 0, .5), 4.1, 4.1, 1.4, dark(bt, .9), 5, 16, 6);
    E(v3(-.8, 0, 1.5), 3.1, 3.1, .4, v3(.05, .05, .06), 5, 12, 4);
    auto up = [](double x, double y) { return -1.5 + 3.3 * std::sqrt(std::max(.02, 1 - std::pow((x - 3) / 7.7, 2) - std::pow(y / 3.55, 2))); };
    C3 lc = v3(.92, .92, .88);
    E(v3(.6, 0, up(.6, 0) + .1), 1.7, 2.0, 1.0, mix3(bt, v3(1, 1, 1), .12), 5, 10, 5);
    for (int k = 0; k < 5; k++) {
      double x = 1.9 + k * 1.35, zt = up(x, 0) + .32, zs = up(x, 2.4) + .32;
      T(v3(x, -2.4, zs), v3(x + .18, 0, zt), .2, .2, lc, 5, 5);
      T(v3(x + .18, 0, zt), v3(x + .36, 2.4, zs), .2, .2, lc, 5, 5);
      T(v3(x, 2.4, zs), v3(x + .18, 0, zt), .2, .2, lc, 5, 5);
      T(v3(x + .18, 0, zt), v3(x + .36, -2.4, zs), .2, .2, lc, 5, 5);
      for (int s : {-1, 1}) SP(v3(x + .1, s * 2.45, zs - .05), .32, v3(.7, .72, .76), 7, 6);
    }
    SP(v3(1.1, 0, up(1.1, 0) + .7), .5, lc, 5, 6);
    E(v3(.7, -1.1, up(.8, 0) + .7), .75, 1.0, .28, lc, 5, 8, 4);
    E(v3(.7, 1.1, up(.8, 0) + .7), .75, 1.0, .28, lc, 5, 8, 4);
    for (int s : {-1, 1}) {
      T(v3(-1.2, s * 3.82, -3.9), v3(8.4, s * 3.55, -3.5), .4, .34, trim, 5, 5);
      BX(v3(2.4, s * 3.55, -1.6), 1.5, .14, .7, trim, 5);
      E(v3(6.2, s * 3.0, -1.2), 1.4, .3, 1.0, mix3(bt, v3(0, 0, 0), .2), 5, 8, 4);
    }
  }

  void bakeBody(int mv) {
    double L = mv * 2.5;
    C3 jk = jacket, shd = shade, tr = trim, metal = v3(.75, .76, .78), belt = v3(.1, .075, .055);
    auto chestX = [&](double y, double z) { return .4 * L + 7.8 * std::sqrt(std::max(.03, 1 - std::pow(y / 12.8, 2) - std::pow((z - 68) / 15, 2))); };
    E(v3(-.2 * L, 0, 52), 6.8, 10.8, 7.6, pants, 5, 18, 10);
    for (int s : {-1, 1}) {
      E(v3(-3.2, s * 4.6, 49.5), 4.4, 4.8, 5.6, pants, 5, 10, 6);
      BX(v3(1.0, s * 11.4, 53.4), 2.7, .9, 2.6, dark(pack, .8), 5);
      BX(v3(1.0, s * 11.9, 55.7), 3.0, .5, .6, pack, 5);
      SP(v3(1.0, s * 12.45, 54.4), .38, metal, 7, 6);
    }
    E(v3(.3 * L, 0, 57.2), 7.3, 11, 1.5, belt, 5, 20, 5);
    BX(v3(8.0 + .3 * L, 0, 57.2), .55, 2.1, 1.35, metal, 7);
    BX(v3(8.3 + .3 * L, 0, 57.2), .2, 1.3, .75, v3(.05, .05, .06), 7);
    for (int y : {-9, -6, 6, 9}) BX(v3(std::max(2.0, 6.9 * std::sqrt(std::max(.1, 1 - std::pow(y / 11.0, 2)))) + .3 * L, y, 57.2), .45, .7, 1.9, dark(belt, .9), 5);
    E(v3(.4 * L, 0, 68), 7.8, 12.8, 15, jk, 5, 22, 12);
    E(v3(.3 * L, 0, 58.8), 7.6, 11.8, 3.2, jk, 5, 18, 6);
    E(v3(.3 * L, 0, 56.2), 7.9, 12.15, .6, tr, 5, 18, 3);
    for (int s : {-1, 1}) {
      E(v3(0, s * 12.7, 79.5), 5.4, 5.2, 5.2, jk, 5, 12, 8);
      E(v3(.1, s * 12.9, 81.5), 3.4, 3.6, 1.1, shd, 5, 8, 5);
      E(v3(.3 * L, s * 8.4, 82.4), 4.6, 5.2, 2.4, jk, 5, 10, 6);
    }
    E(v3(.5, 0, 81.8), 4.9, 5.5, 1.9, shd, 5, 16, 6);
    E(v3(-1.2, 0, 82.8), 4.1, 4.8, 1.3, dark(shd, .8), 5, 12, 5);
    std::vector<C3> zp;
    for (double z = 57; z <= 82; z += 2.5) zp.push_back(v3(chestX(0, z) + .22, 0, z));
    for (size_t i = 0; i + 1 < zp.size(); i++) T(zp[i], zp[i + 1], .24, .24, metal, 7, 5);
    for (int s : {-1, 1})
      for (size_t i = 0; i + 1 < zp.size(); i++) T(v3(zp[i].x + .05, s * .85, zp[i].z), v3(zp[i + 1].x + .05, s * .85, zp[i + 1].z), .12, .12, dark(jk, .6), 5, 4);
    BX(v3(chestX(0, 81.2) + .3, 0, 80.6), .35, .55, 1.0, metal, 7);
    for (int s : {-1, 1}) {
      double px = chestX(s * 5.7, 72.5) + .2;
      BX(v3(px, s * 5.7, 72.8), .45, 3.0, 1.8, dark(jk, .88), 5);
      BX(v3(px + .05, s * 5.7, 74.3), .5, 3.1, .18, dark(jk, .65), 5);
      SP(v3(px + .35, s * 5.7, 71.4), .38, tr, 7, 6);
    }
    BX(v3(5.8 + .5 * L, 0, 70), 1.9, 8.5, 9.3, vest, 5);
    for (double y : {-6.1, -2.3, 2.3, 6.1}) {
      double px = 7.9 + .5 * L;
      BX(v3(px, y, 64.6), 1.15, 1.5, 2.1, dark(vest, .8), 5);
      BX(v3(px + .05, y, 66.6), 1.2, 1.55, .3, dark(vest, .62), 5);
      SP(v3(px + 1.15, y, 65.5), .3, metal, 7, 6);
    }
    for (double z = 60; z <= 78; z += 3.6) T(v3(7.8 + .5 * L, -8.2, z), v3(7.8 + .5 * L, 8.2, z), .14, .14, dark(vest, .7), 5, 4);
    for (int s : {-1, 1}) {
      T(v3(5.3 + .5 * L, s * 6.3, 80.6), v3(.5, s * 7.3, 83.3), 1.25, 1.25, vest, 5, 6);
      T(v3(.5, s * 7.3, 83.3), v3(-5.3, s * 6.4, 80.6), 1.25, 1.25, vest, 5, 6);
    }
    BX(v3(-10.3, 0, 70), 3.3, 7.1, 9.1, pack, 5);
    BX(v3(-10.3, 0, 77.7), 3.6, 7.3, 1.8, dark(pack, .82), 5);
    BX(v3(-14, 0, 66.5), 1.5, 5.3, 4.6, dark(pack, .92), 5);
    BX(v3(-15.6, 0, 66.5), .2, 4.5, 3.8, dark(pack, .7), 5);
    for (int s : {-1, 1}) {
      E(v3(-10.3, s * 8.3, 64.5), 2.2, 1.5, 4.6, dark(pack, .7), 5, 10, 6);
      T(v3(-10.3, s * 8.3, 68.8), v3(-10.3, s * 8.3, 69.7), 1.2, 1.2, v3(.12, .12, .13), 5, 8);
      T(v3(-10.5, s * 6.8, 59.6), v3(-10.5, s * 6.8, 60.4), .4, .4, metal, 7, 5);
    }
    T(v3(-10.5, -7.3, 60), v3(-10.5, 7.3, 60), 2.2, 2.2, dark(shd, .9), 5, 10);
    for (int y : {-5, 0, 5}) T(v3(-10.5, y, 57.6), v3(-10.5, y, 62.4), .3, .3, v3(.1, .1, .1), 5, 5);
    for (int s : {-1, 1}) {
      T(v3(-8.4, s * 6.1, 79.5), v3(6.3, s * 9.8, 76.4), .95, .95, dark(pack, .55), 5, 6);
      T(v3(6.3, s * 9.8, 76.4), v3(4.4, s * 10.3, 64.5), .95, .95, dark(pack, .55), 5, 6);
      BX(v3(4.6, s * 10.2, 66.2), .5, .9, 1.0, metal, 7);
    }
    BX(v3(-15.8, 0, 72), .15, 3.2, 1.6, tr, 5);
    BX(v3(-15.9, 0, 72), .08, 2.5, 1.0, v3(.1, .1, .12), 5);
    T(v3(-14.6, -4.5, 62.5), v3(-14.6, 4.5, 62.5), .12, .12, dark(pack, .5), 5, 4);
    T(v3(-10.6, -6, 76), v3(-10.6, 6, 76), .12, .12, dark(pack, .5), 5, 4);
    SP(v3(-10.3, 0, 79.8), .6, metal, 7, 6);
    T(v3(-13.2, -7, 70), v3(-13.2, -7, 74.4), .2, .2, v3(.8, .2, .2), 8, 5);
  }

  // A woman's upper body is a little narrower.
  void narrow(Mesh &t) const {
    if (fm == 0) return;
    double k = .1 * fm;
    for (size_t i = 0; i + 9 < t.v.size(); i += 10) {
      double w = 1 - k * clampv((t.v[i + 2] - 55) / 9.0, 0.0, 1.0);
      if (w < 1) {
        t.v[i + 1] *= (float)w;
        C3 n = norm3(v3(t.v[i + 3], t.v[i + 4] / w, t.v[i + 5]));
        t.v[i + 3] = n.x; t.v[i + 4] = n.y; t.v[i + 5] = n.z;
      }
    }
  }

  void bake(KitSrc &k) {
    g = &k.body[0]; bakeBody(0); narrow(k.body[0]);
    g = &k.body[1]; bakeBody(1); narrow(k.body[1]);
    g = &k.head; bakeHead();
    g = &k.eyes[0]; for (int s : {-1, 1}) bakeEye(s, true);
    g = &k.eyes[1]; for (int s : {-1, 1}) bakeEye(s, false);
    g = &k.hand[0]; bakeHand(-1);
    g = &k.hand[1]; bakeHand(1);
    g = &k.shoe; bakeShoe();
  }
};

// Which baked part goes where this frame: mesh id (0..7 as in KitSrc order) plus a transform.
struct PartDraw {
  int part;
  C3 o, f, r, u;
  float scale;
};
enum { P_BODY0 = 0, P_BODY1, P_HEAD, P_EYES0, P_EYES1, P_HAND0, P_HAND1, P_SHOE, P_COUNT };

struct Pose {
  const Actor *p;
  double phase, moving;
  bool air;
  double dance = 0;
  int weapon = W_RIFLE;
  double swing = 0;
  bool showGear = true;
};

// The detailed fighter: limbs are built into g each frame, the baked parts are listed in parts.
static inline C3 emitFighterHD(Mesh &g, std::vector<PartDraw> &parts, const Skin &skin, const Pose &ps, bool full, double timeMs, int blinkSeed) {
  const Actor &p = *ps.p;
  double fm = skin.fem, Wd = 1 - .1 * fm, HS = 1.38, a = p.angle;
  C3 f = v3(std::cos(a), std::sin(a), 0), r = v3(-std::sin(a), std::cos(a), 0), u = UP0;
  double x = p.x, y = p.y, z = p.z;
  auto Wp = [&](double df, double dr, double du) { return v3(x, y, z + du) + f * df + r * dr; };
  C3 jacket = hexc(skin.jacket), shade = hexc(skin.shade), pants = hexc(skin.pants);
  int mv = ps.moving > .5 ? 1 : 0;
  double ph = ps.phase, dn = ps.dance, jig = std::sin(dn * 9);
  bool air = ps.air;
  double bob = dn ? std::fabs(jig) * 4 : std::fabs(std::cos(ph)) * mv * 1.4, lean = mv * 2.5, tz = bob;
  struct Frame { C3 f, r, u; };
  auto limbFrame = [&](C3 p0, C3 p1) {
    C3 aa = norm3(p1 - p0), n = norm3(cross3(aa, r));
    return Frame{n, cross3(n, aa), aa * -1};
  };
  Baker tool(skin, full ? 1 : .45);
  tool.g = &g;
  for (int side : {-1, 1}) {
    double k = side > 0 ? 0 : PI, th = std::sin(ph + k) * .66 * mv, kb = std::max(0.0, -std::sin(ph + k + .9)) * .9 * mv;
    if (air) { th = side * .5; kb = .9; }
    if (dn) { th = jig * side * .5; kb = .4; }
    double ph2 = th - kb;
    C3 hip = Wp(0, side * 5.6, 50), kn = Wp(std::sin(th) * 22, side * 5.8, 50 + bob - std::cos(th) * 22);
    C3 an = Wp(std::sin(th) * 22 + std::sin(ph2) * 22, side * 5.6, 50 + bob - std::cos(th) * 22 - std::cos(ph2) * 22);
    g.SEG = full ? 14 : 8;
    g.RING = 6;
    g.tube(hip, kn, 5.3, 4.3, pants, 5);
    g.tube(kn, an, 4.1, 3.2, pants, 5);
    Frame thigh = limbFrame(hip, kn), shin = limbFrame(kn, an);
    tool.E(kn + thigh.f * 3.7, 2.1, 4.0, 3.5, dark(pants, .6), 5, full ? 10 : 7, full ? 6 : 4, shin.f, r, shin.u);
    if (full) {
      C3 mid = (hip + kn) * .5;
      g.obox(mid + r * (side * 4.7) + thigh.f * -.3, thigh.f, r, thigh.u, 2.3, .8, 2.8, dark(pants, .86), 5);
      g.obox(mid + r * (side * 4.9) + thigh.f * -.3 + thigh.u * 2.9, thigh.f, r, thigh.u, 2.4, .9, .25, dark(pants, .68), 5);
      tool.SP(mid + r * (side * 5.2) + thigh.u * -1.6, .35, v3(.7, .72, .76), 7, 6);
      tool.T(hip + r * (side * 5.3), kn + r * (side * 4.4), .18, .18, dark(pants, .6), 5, 4);
    }
    tool.T(kn + shin.u * -1, an + shin.u * 1.2, 3.3, 3.4, dark(pants, .9), 5, full ? 12 : 8);
    tool.T(an + shin.u * 2.6, an + shin.u * .6, 4.3, 3.9, dark(pants, .8), 5, full ? 12 : 8);
    double pitch = clampv(th * .45 - kb * .25, -.3, .3), cp = std::cos(pitch), sp = std::sin(pitch);
    C3 ff = f * cp + u * sp, uu = u * cp - f * sp;
    double lift = .65 + std::max(0.0, pitch > 0 ? 5.5 * sp - 6.3 * (1 - cp) : -12 * sp - 6.3 * (1 - cp));
    parts.push_back({P_SHOE, an + v3(0, 0, lift), ff, r, uu, 1});
  }
  parts.push_back({mv ? P_BODY1 : P_BODY0, Wp(0, 0, tz), f, r, u, 1});
  C3 hd = Wp(.5 + lean * .5, 0, 98.5 + tz);
  parts.push_back({P_HEAD, hd, f, r, u, (float)HS});
  bool blink = timeMs > 0 && std::fmod(timeMs / 1000 + (blinkSeed % 7) * .9, 3.7) < .13;  // time 0: a still picture
  parts.push_back({blink ? P_EYES1 : P_EYES0, hd, f, r, u, (float)HS});
  C3 sh[2] = {Wp(0, -13 * Wd, 80 + tz), Wp(0, 13 * Wd, 80 + tz)};
  bool sniper = ps.weapon == W_SNIPER;
  C3 hR, hL;
  if (dn) { hR = Wp(6 + jig * 4, 24, 104 + jig * 6); hL = Wp(6 - jig * 4, -24, 104 - jig * 6); }
  else { hR = Wp(24, 4.5, 72 + tz); hL = Wp(sniper ? 50 : 40, -2, 73.5 + tz); }
  C3 hands[2] = {hL, hR};
  for (int i = 0; i < 2; i++) {
    int s = i ? 1 : -1;
    C3 S = sh[i], Hd = hands[i], el = bone(S, Hd, 17, 17, r * (s * .9) + v3(0, 0, -.7));
    g.SEG = full ? 14 : 8;
    g.RING = 6;
    g.tube(S, el, 4.1 - .3 * fm, 3.5 - .2 * fm, jacket, 5);
    g.tube(el, Hd, 3.4 - .2 * fm, 2.8 - .1 * fm, mix3(jacket, shade, .4), 5);
    Frame ua = limbFrame(S, el), fa = limbFrame(el, Hd);
    tool.E(el + fa.f * -2.4, 2.2, 3.2, 3.0, dark(jacket, .72), 5, full ? 10 : 7, full ? 6 : 4, fa.f, fa.r, fa.u);
    if (full) {
      tool.T(S + ua.u * -2.5, el + ua.u * 2.5, 4.2 - .3 * fm, 3.65 - .2 * fm, mix3(jacket, shade, .3), 5, 12);
      tool.T(S + r * (s * 3.8), el + r * (s * 3.4), .18, .18, dark(jacket, .6), 5, 4);
    }
    C3 dir = norm3(Hd - el), rr = norm3(r - dir * dot3(r, dir)), up2 = cross3(dir, rr);
    parts.push_back({i ? P_HAND1 : P_HAND0, Hd, dir, rr, up2, 1});
  }
  if (!dn && ps.showGear) {
    int kind = WEAP[ps.weapon].kind;
    if (kind == K_PICK) emitPick(g, Wp(22, 4, 66 + tz), f, r, u, 1, ps.swing);
    else if (kind != K_HEAL) emitRifle(g, Wp(10, 3.5, 73.5 + tz), f, r, u, WEAP[ps.weapon].gs, sniper);
  }
  return Wp(sniper ? 66 : 56, 3.5, 74.2 + tz);
}

// The simple fighter for those far away.
static inline C3 emitFighterFar(Mesh &g, const Skin &skin, const Pose &ps, int seg) {
  const Actor &p = *ps.p;
  double a = p.angle;
  C3 f = v3(std::cos(a), std::sin(a), 0), r = v3(-std::sin(a), std::cos(a), 0), u = UP0;
  double x = p.x, y = p.y, z = p.z;
  auto Wp = [&](double df, double dr, double du) { return v3(x, y, z + du) + f * df + r * dr; };
  C3 jacket = hexc(skin.jacket), shade = hexc(skin.shade), pants = hexc(skin.pants), boots = hexc(skin.boots), pack = hexc(skin.pack), hair = hexc(skin.hair), sk = hexc(skin.skin);
  C3 vest = mix3(shade, v3(.12, .13, .12), .55);
  int mv = ps.moving > .5 ? 1 : 0;
  double ph = ps.phase, bob = std::fabs(std::cos(ph)) * mv * 1.4, lean = mv * 2.5, tz = bob;
  g.SEG = seg;
  g.RING = seg > 6 ? 5 : 3;
  for (int side : {-1, 1}) {
    double k = side > 0 ? 0 : PI, th = std::sin(ph + k) * .66 * mv, kb = std::max(0.0, -std::sin(ph + k + .9)) * .9 * mv;
    if (ps.air) { th = side * .5; kb = .9; }
    double ph2 = th - kb;
    C3 hip = Wp(0, side * 5.6, 50), kn = Wp(std::sin(th) * 22, side * 5.8, 50 + bob - std::cos(th) * 22);
    C3 an = Wp(std::sin(th) * 22 + std::sin(ph2) * 22, side * 5.6, 50 + bob - std::cos(th) * 22 - std::cos(ph2) * 22);
    g.tube(hip, kn, 5.3, 4.3, pants, 5);
    g.tube(kn, an, 4.1, 3.2, pants, 5);
    g.ell(Wp(std::sin(th) * 22 + std::sin(ph2) * 22 + 4.5, side * 5.6, an.z - z - 2.5), f, r, u, 7.5, 3.8, 3.4, boots, 5);
  }
  g.ell(Wp(-lean * .2, 0, 52 + tz), f, r, u, 6.8, 10.8, 7.6, pants, 5);
  g.ell(Wp(lean * .4, 0, 68 + tz), f, r, u, 7.8, 12.8, 15, jacket, 5);
  g.obox(Wp(5.8 + lean * .5, 0, 70 + tz), f, r, u, 2, 8.4, 9.2, vest, 5);
  g.obox(Wp(-9, 0, 70 + tz), f, r, u, 2.8, 6.2, 7.4, pack, 5);
  g.tube(Wp(0, 0, 81 + tz), Wp(0, 0, 87 + tz), 3.3, 3, sk, 6);
  C3 hd = Wp(.5 + lean * .5, 0, 94.5 + tz);
  g.ell(hd, f, r, u, 8.2, 7.4, 9.4, sk, 6);
  g.ell(Wp(-.4 + lean * .5, 0, 97.8 + tz), f, r, u, 9.3, 8.4, 7.4, mix3(shade, v3(.22, .25, .18), .6), 5);
  g.obox(Wp(7.6 + lean * .5, 0, 95.8 + tz), f, r, u, 1.3, 6.6, 2, v3(.05, .06, .07), 7);
  double fm = skin.fem;
  if (fm >= .75) {
    g.tube(Wp(-6 + lean * .5, 0, 100 + tz), Wp(-13.5, 0, 91 + tz), 4.4, 4.6, hair, 5);
    g.tube(Wp(-13.5, 0, 91 + tz), Wp(-14, 0, 64 + tz), 4.6, 2, hair, 5);
    for (int s : {-1, 1}) g.tube(Wp(1 + lean * .5, s * 7, 99 + tz), Wp(-1, s * 8.6, 81 + tz), 2.2, 1.4, hair, 5);
  } else if (fm >= .3)
    g.tube(Wp(-6 + lean * .5, 0, 97 + tz), Wp(-12, 0, 84 + tz), 2.8, 1.2, hair, 5);
  double wd = 13 * (1 - .14 * fm);
  C3 sh[2] = {Wp(0, -wd, 80 + tz), Wp(0, wd, 80 + tz)};
  g.sph(sh[0], 5, jacket, 5);
  g.sph(sh[1], 5, jacket, 5);
  bool sniper = ps.weapon == W_SNIPER;
  C3 hands[2] = {Wp(sniper ? 50 : 40, -2, 73.5 + tz), Wp(24, 4.5, 72 + tz)};
  for (int i = 0; i < 2; i++) {
    int s = i ? 1 : -1;
    C3 el = bone(sh[i], hands[i], 17, 17, r * (s * .9) + v3(0, 0, -.7));
    g.tube(sh[i], el, 4.1, 3.5, jacket, 5);
    g.tube(el, hands[i], 3.4, 2.8, mix3(jacket, shade, .4), 5);
    g.ell(hands[i], f, r, u, 3.4, 3.1, 3, v3(.12, .12, .13), 5);
  }
  if (ps.showGear) {
    int kind = WEAP[ps.weapon].kind;
    if (kind == K_PICK) emitPick(g, Wp(22, 4, 66 + tz), f, r, u, 1, ps.swing);
    else if (kind != K_HEAL) emitRifle(g, Wp(10, 3.5, 73.5 + tz), f, r, u, WEAP[ps.weapon].gs, sniper);
  }
  return Wp(sniper ? 66 : 56, 3.5, 74.2 + tz);
}
