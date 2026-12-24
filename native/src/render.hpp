// Draws the world with DirectX 11: shadows, sky, ground and water, buildings, fighters, storm, effects.
#pragma once
#include "gfx.hpp"
#include "models.hpp"
#include "shaders.hpp"

struct Quality {
  int shadow = 2048;     // shadow map size, 0 = off
  bool farShadow = true; // second, wider shadow map
  int pcf = 1;           // shadow softness
  int msaa = 4;
  bool bloom = true;
  bool grass = true;
  double drawDist = 26000;
  double renderScale = 1.0;
  int heroCount = 8, midCount = 18;  // how many fighters get the detailed models
};

struct Particle { float x, y, z, vx, vy, vz; float life, age, s0, s1; C3 c; float a; bool add; float g; };

struct FrameCB { float vp[16], sh0[16], sh1[16], sunTime[4], camFog[4], isl[4], islB[4], view[4], dir[4], storm[4], broken[12][4]; };
struct ObjCB { float model[16], tint[4], flags[4]; };
struct PostCB { float texel[4], amount[4]; };

struct Kit {
  Com<ID3D11Buffer> vb[P_COUNT];
  UINT count[P_COUNT] = {0};
};

struct Renderer {
  Gfx *gfx = nullptr;
  Quality q;
  Com<ID3D11VertexShader> vsMesh, vsShadow, vsSky, vsGround, vsStorm, vsFx, vsFull;
  Com<ID3D11PixelShader> psWorld, psSky, psGround, psStorm, psFx, psBright, psDown, psUp, psComposite;
  Com<ID3D11InputLayout> ilMesh, ilPos, ilFx;
  Com<ID3D11Buffer> cbFrame, cbObj, cbPost, groundVB, stormVB;
  Com<ID3D11RasterizerState> rs, rsShadow;
  Com<ID3D11DepthStencilState> dsScene, dsRead, dsOff, dsShadow;
  Com<ID3D11BlendState> bsNone, bsAlpha, bsAdd, bsAddOne;
  Com<ID3D11SamplerState> sampCmp, sampLin;
  Target hdrMS, depthMS, hdr, bloom[5], shadow0, shadow1;
  int sceneW = 0, sceneH = 0, samples = 1;
  UINT stormCount = 0;

  struct Chunk { Com<ID3D11Buffer> vb; UINT count; float x0, y0, x1, y1; };
  std::vector<Chunk> chunks;
  int builtVersion = -1;
  double groundW = -1, groundH = -1;

  std::unordered_map<std::string, std::unique_ptr<Kit>> kits;
  Mesh dyn, ghost, held, grass;
  std::vector<PartDraw> partList;
  struct KitDraw { const Kit *kit; PartDraw d; };
  std::vector<KitDraw> instances;
  std::vector<float> fx;
  Gfx::Stream sDyn, sGhost, sHeld, sGrass, sFx;
  std::vector<Particle> parts;
  double grassX = 1e18, grassY = 1e18;
  int grassVersion = -1;
  int drawCalls = 0;

  // ---------- setup ----------
  bool init(Gfx *g) {
    gfx = g;
    std::string scene = std::string(HLSL_COMMON) + HLSL_SCENE, post = HLSL_POST;
    Com<ID3DBlob> meshBlob, groundBlob, fxBlob;
    vsMesh = g->vs(scene, "vsMesh", &meshBlob);
    vsShadow = g->vs(scene, "vsShadow");
    vsSky = g->vs(scene, "vsSky");
    vsGround = g->vs(scene, "vsGround", &groundBlob);
    vsStorm = g->vs(scene, "vsStorm");
    vsFx = g->vs(scene, "vsFx", &fxBlob);
    psWorld = g->ps(scene, "psWorld");
    psSky = g->ps(scene, "psSky");
    psGround = g->ps(scene, "psGround");
    psStorm = g->ps(scene, "psStorm");
    psFx = g->ps(scene, "psFx");
    vsFull = g->vs(post, "vsFull");
    psBright = g->ps(post, "psBright");
    psDown = g->ps(post, "psDown");
    psUp = g->ps(post, "psUp");
    psComposite = g->ps(post, "psComposite");
    if (!vsMesh || !psWorld || !psSky || !psGround || !psStorm || !psFx || !psComposite || !vsFull || !meshBlob || !groundBlob || !fxBlob) return false;
    D3D11_INPUT_ELEMENT_DESC mesh[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"MAT", 0, DXGI_FORMAT_R32_FLOAT, 0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    D3D11_INPUT_ELEMENT_DESC posOnly[] = {{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    D3D11_INPUT_ELEMENT_DESC fxd[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    g->dev->CreateInputLayout(mesh, 4, meshBlob->GetBufferPointer(), meshBlob->GetBufferSize(), ilMesh.out());
    g->dev->CreateInputLayout(posOnly, 1, groundBlob->GetBufferPointer(), groundBlob->GetBufferSize(), ilPos.out());
    g->dev->CreateInputLayout(fxd, 3, fxBlob->GetBufferPointer(), fxBlob->GetBufferSize(), ilFx.out());
    cbFrame = g->buffer(nullptr, sizeof(FrameCB), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC);
    cbObj = g->buffer(nullptr, sizeof(ObjCB), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC);
    cbPost = g->buffer(nullptr, sizeof(PostCB), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC);

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    rd.MultisampleEnable = TRUE;
    g->dev->CreateRasterizerState(&rd, rs.out());
    rd.DepthBias = 0;
    rd.SlopeScaledDepthBias = 1.6f;
    rd.DepthClipEnable = FALSE;  // keep casters behind the light's box
    g->dev->CreateRasterizerState(&rd, rsShadow.out());
    D3D11_DEPTH_STENCIL_DESC dd = {};
    dd.DepthEnable = TRUE;
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dd.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;  // reversed depth: precise even across the whole island
    g->dev->CreateDepthStencilState(&dd, dsScene.out());
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    g->dev->CreateDepthStencilState(&dd, dsRead.out());
    dd.DepthEnable = FALSE;
    g->dev->CreateDepthStencilState(&dd, dsOff.out());
    dd.DepthEnable = TRUE;
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    g->dev->CreateDepthStencilState(&dd, dsShadow.out());
    auto blend = [&](D3D11_BLEND src, D3D11_BLEND dst, bool on, Com<ID3D11BlendState> &out) {
      D3D11_BLEND_DESC b = {};
      b.RenderTarget[0].BlendEnable = on;
      b.RenderTarget[0].SrcBlend = src;
      b.RenderTarget[0].DestBlend = dst;
      b.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
      b.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
      b.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
      b.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
      b.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
      g->dev->CreateBlendState(&b, out.out());
    };
    blend(D3D11_BLEND_ONE, D3D11_BLEND_ZERO, false, bsNone);
    blend(D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, true, bsAlpha);
    blend(D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_ONE, true, bsAdd);
    blend(D3D11_BLEND_ONE, D3D11_BLEND_ONE, true, bsAddOne);
    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    g->dev->CreateSamplerState(&sd, sampCmp.out());
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    g->dev->CreateSamplerState(&sd, sampLin.out());

    std::vector<float> st;
    const int S = 160;
    for (int i = 0; i <= S; i++) {
      double a = (double)i / S * PI * 2;
      float c = (float)std::cos(a), s = (float)std::sin(a);
      float v[6] = {c, s, 0, c, s, 1};
      st.insert(st.end(), v, v + 6);
    }
    stormCount = (S + 1) * 2;
    stormVB = g->buffer(st.data(), st.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
    dyn.v.reserve(1 << 21);
    return true;
  }

  // Render targets follow the window size and the chosen quality.
  void ensureTargets(int w, int h) {
    int sw = std::max(64, (int)(w * q.renderScale)), sh = std::max(64, (int)(h * q.renderScale));
    int want = q.msaa;
    while (want > 1) {
      UINT levels = 0;
      gfx->dev->CheckMultisampleQualityLevels(DXGI_FORMAT_R16G16B16A16_FLOAT, want, &levels);
      if (levels > 0) break;
      want /= 2;
    }
    want = std::max(1, want);
    if (sw != sceneW || sh != sceneH || want != samples || !hdr.tex) {
      sceneW = sw;
      sceneH = sh;
      samples = want;
      hdr = gfx->target(sw, sh, DXGI_FORMAT_R16G16B16A16_FLOAT);
      hdrMS = samples > 1 ? gfx->target(sw, sh, DXGI_FORMAT_R16G16B16A16_FLOAT, samples) : Target();
      depthMS = gfx->depth(sw, sh, samples);
      int bw = sw, bh = sh;
      for (int i = 0; i < 5; i++) {
        bw = std::max(1, bw / 2);
        bh = std::max(1, bh / 2);
        bloom[i] = gfx->target(bw, bh, DXGI_FORMAT_R16G16B16A16_FLOAT);
      }
    }
    if (q.shadow && (!shadow0.tex || shadow0.w != q.shadow)) {
      shadow0 = gfx->depth(q.shadow, q.shadow, 1, true);
      shadow1 = gfx->depth(q.shadow, q.shadow, 1, true);
    }
    if (!q.shadow) { shadow0 = Target(); shadow1 = Target(); }
  }

  // ---------- fighter outfits ----------
  static std::string kitKey(const Skin &s, bool full) { return fmt("%x.%x.%x.%x.%x.%x.%x.%x.%g.%d", s.jacket, s.shade, s.pants, s.boots, s.trim, s.pack, s.hair, s.skin, s.fem, (int)full); }
  static std::unique_ptr<KitSrc> bakeKit(const Skin &s, bool full) {
    auto k = std::make_unique<KitSrc>();
    Baker b(s, full ? 1.0 : .45);
    b.bake(*k);
    return k;
  }
  void uploadKit(const std::string &key, const KitSrc &src) {
    auto kit = std::make_unique<Kit>();
    const Mesh *m[P_COUNT] = {&src.body[0], &src.body[1], &src.head, &src.eyes[0], &src.eyes[1], &src.hand[0], &src.hand[1], &src.shoe};
    for (int i = 0; i < P_COUNT; i++) {
      kit->count[i] = (UINT)m[i]->count();
      kit->vb[i] = gfx->buffer(m[i]->v.data(), m[i]->v.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
    }
    kits[key] = std::move(kit);
  }
  const Kit *kitFor(const Skin &s, bool full) {
    std::string key = kitKey(s, full);
    auto it = kits.find(key);
    if (it != kits.end()) return it->second.get();
    uploadKit(key, *bakeKit(s, full));
    return kits[key].get();
  }
  // Build every usual outfit up front on all processor cores, so nobody pops in with a stutter later.
  void prepareKits(std::atomic<int> *done, int *total) {
    struct Job { Skin s; bool full; std::unique_ptr<KitSrc> out; };
    std::vector<Job> jobs;
    for (int i = 0; i < 3; i++) jobs.push_back({SELF_LOOKS[i], true, nullptr});
    for (int p = 0; p < 3; p++)
      for (int f = 0; f < 2; f++)
        for (int full = 0; full < 2; full++) {
          Skin s = RIVALS[p];
          s.fem = f;
          jobs.push_back({s, full == 1, nullptr});
        }
    if (total) *total = (int)jobs.size();
    std::atomic<size_t> next{0};
    auto work = [&] {
      for (;;) {
        size_t i = next++;
        if (i >= jobs.size()) return;
        jobs[i].out = bakeKit(jobs[i].s, jobs[i].full);
        if (done) (*done)++;
      }
    };
    unsigned n = std::max(1u, std::thread::hardware_concurrency());
    std::vector<std::thread> th;
    for (unsigned i = 1; i < n; i++) th.emplace_back(work);
    work();
    for (auto &t : th) t.join();
    for (auto &j : jobs) uploadKit(kitKey(j.s, j.full), *j.out);
  }

  // ---------- the static world, split into squares so only what is in view gets drawn ----------
  static void emitStreets(Mesh &m, const Town &t, bool server) {
    int cols = t.city ? 8 : 4, rows = t.city ? 6 : 3;
    (void)server;
    double midC = (cols - 1) / 2.0, midR = (rows - 1) / 2.0;
    double x0 = t.x - (midC + .62) * 330, x1 = t.x + (midC + .62) * 330, y0 = t.y - (midR + .62) * 300, y1 = t.y + (midR + .62) * 300;
    C3 asphalt = v3(.23, .235, .25), paint = v3(.86, .72, .2), kerb = v3(.6, .6, .58);
    for (int r = 0; r <= rows; r++) {
      double y = t.y + (r - midR - .5) * 300;
      m.box(x0, y - 34, 0, x1 - x0, 68, .7, asphalt, 10);
      m.box(x0, y - 40, 0, x1 - x0, 6, 1.6, kerb, 4);
      m.box(x0, y + 34, 0, x1 - x0, 6, 1.6, kerb, 4);
      for (double x = x0 + 20; x < x1 - 40; x += 90) m.box(x, y - 2, 0, 44, 4, 1.0, paint, 0);
    }
    for (int c = 0; c <= cols; c += (t.city ? 2 : 4)) {
      double x = t.x + (c - midC - .5) * 330;
      m.box(x - 30, y0, 0, 60, y1 - y0, .8, asphalt, 10);
      for (double y = y0 + 20; y < y1 - 40; y += 90) m.box(x - 2, y, 0, 4, 44, 1.1, paint, 0);
    }
  }
  void buildStatic(const Game &g) {
    builtVersion = g.mapVersion;
    chunks.clear();
    const double CS = 4000;
    const MapData &md = g.map;
    int gw = std::max(1, (int)std::ceil(md.world.w / CS)), gh = std::max(1, (int)std::ceil(md.world.h / CS));
    struct Bin { std::vector<const Piece *> pieces; std::vector<const Town *> towns; Mesh m; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; };
    std::vector<Bin> bins((size_t)gw * gh);
    auto binAt = [&](double x, double y) -> Bin & { return bins[(size_t)clampv((int)(y / CS), 0, gh - 1) * gw + clampv((int)(x / CS), 0, gw - 1)]; };
    for (const Piece &o : md.obstacles) binAt(o.x + o.w / 2, o.y + o.h / 2).pieces.push_back(&o);
    for (const Town &t : md.towns) binAt(t.x, t.y).towns.push_back(&t);
    std::atomic<size_t> next{0};
    auto work = [&] {
      for (;;) {
        size_t i = next++;
        if (i >= bins.size()) return;
        Bin &b = bins[i];
        for (const Town *t : b.towns) emitStreets(b.m, *t, false);
        for (const Piece *o : b.pieces) {
          emitPiece(b.m, *o);
          if (o->roof) b.m.box(o->x + 8, o->y + 8, 0, o->w - 16, o->h - 16, 2.0, v3(.55, .38, .24), 3);
        }
        for (size_t k = 0; k + 9 < b.m.v.size(); k += 10) {
          b.x0 = std::min(b.x0, b.m.v[k]); b.x1 = std::max(b.x1, b.m.v[k]);
          b.y0 = std::min(b.y0, b.m.v[k + 1]); b.y1 = std::max(b.y1, b.m.v[k + 1]);
        }
      }
    };
    unsigned n = std::max(1u, std::thread::hardware_concurrency());
    std::vector<std::thread> th;
    for (unsigned i = 1; i < n; i++) th.emplace_back(work);
    work();
    for (auto &t : th) t.join();
    for (Bin &b : bins) {
      if (b.m.v.empty()) continue;
      chunks.push_back({gfx->buffer(b.m.v.data(), b.m.v.size() * 4, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE), (UINT)b.m.count(), b.x0, b.y0, b.x1, b.y1});
    }
    // ground and sea
    const float ext = 40000;
    float W = (float)md.world.w, H = (float)md.world.h;
    float gv[18] = {-ext, -ext, 0, ext + W, -ext, 0, ext + W, ext + H, 0, -ext, -ext, 0, ext + W, ext + H, 0, -ext, ext + H, 0};
    groundVB = gfx->buffer(gv, sizeof gv, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE);
    grassVersion = -1;
  }

  // Grass blades close to you, placed from a fixed pattern so they stay put as you walk.
  void buildGrass(const Game &g, double cx, double cy) {
    if (std::fabs(cx - grassX) < 90 && std::fabs(cy - grassY) < 90 && grassVersion == g.mapVersion) return;
    grassX = cx; grassY = cy; grassVersion = g.mapVersion;
    grass.clear();
    const double R = 760, CELLG = 34;
    PieceList l;
    g.index.near(cx, cy, R, l);
    int x0 = (int)std::floor((cx - R) / CELLG), x1 = (int)std::floor((cx + R) / CELLG), y0 = (int)std::floor((cy - R) / CELLG), y1 = (int)std::floor((cy + R) / CELLG);
    for (int ix = x0; ix <= x1; ix++)
      for (int iy = y0; iy <= y1; iy++) {
        Mulberry r((uint32_t)(ix * 73856093) ^ (uint32_t)(iy * 19349663));
        if (r.next() < .35) continue;
        double x = (ix + r.next()) * CELLG, y = (iy + r.next()) * CELLG, d = hypot2(x - cx, y - cy);
        if (d > R || (g.map.world.hasIsland && landDepth(g.map.world, x, y) > -200)) continue;
        bool inside = false;
        for (const Piece *o : l) if (x > o->x - 6 && x < o->x + o->w + 6 && y > o->y - 6 && y < o->y + o->h + 6) { inside = true; break; }
        if (!inside)
          for (const Town &t : g.map.towns) {
            int rows = t.city ? 6 : 3, cols = t.city ? 8 : 4;
            if (std::fabs(x - t.x) > (cols / 2.0 + .6) * 330 || std::fabs(y - t.y) > (rows / 2.0 + .6) * 300) continue;
            double ry = std::fmod(y - t.y + ((rows - 1) / 2.0 + .5) * 300 + 3000, 300.0);
            if (ry < 44 || ry > 256) { inside = true; break; }
          }
        if (inside) continue;
        float fade = (float)clampv((R - d) / 220, 0.0, 1.0);
        C3 base = mix3(v3(.24, .42, .11), v3(.42, .52, .17), r.next());
        for (int b = 0; b < 4; b++) {
          double a = r.next() * 6.283, h = (6 + r.next() * 9) * fade, spread = r.next() * 7;
          C3 p = v3(x + std::cos(a) * spread, y + std::sin(a) * spread, 0), side = v3(-std::sin(a) * 1.3, std::cos(a) * 1.3, 0);
          C3 tip = p + v3(std::cos(a) * h * .45, std::sin(a) * h * .45, h);
          grass.vert(p - side, UP0, dark(base, .72), 0);
          grass.vert(p + side, UP0, dark(base, .72), 0);
          grass.vert(tip, UP0, mix3(base, v3(.75, .72, .3), .25), 0);
        }
      }
    gfx->stream(sGrass, grass.v.data(), grass.v.size() * 4);
  }

  // ---------- particles ----------
  void spawn(const Particle &p) {
    if (parts.size() > 900) parts.erase(parts.begin());
    parts.push_back(p);
  }
  void puff(C3 at, bool big) {
    spawn({at.x, at.y, at.z, 0, 0, 0, .06f, 0, big ? 90.f : 46.f, big ? 120.f : 60.f, v3(1, .82, .45), 1, true, 0});
    spawn({at.x, at.y, at.z, 0, 0, 0, .1f, 0, 20, 50, v3(1, .95, .8), 1, true, 0});
  }
  void impact(double x, double y, double z, const std::string &kind) {
    bool glass = kind == "glass", blood = kind == "blood";
    int n = glass ? 18 : blood ? 5 : 9;
    C3 col = glass ? v3(.72, .88, .98) : blood ? v3(.55, .05, .05) : v3(.62, .56, .46);
    for (int i = 0; i < n; i++) {
      double a = frand() * 6.28;
      spawn({(float)x, (float)y, (float)z, (float)(std::cos(a) * (20 + frand() * 60)), (float)(std::sin(a) * (20 + frand() * 60)), (float)(20 + frand() * 70), (float)(.5 + frand() * .5), 0,
             glass ? 5.f : 8.f, glass ? 9.f : blood ? 14.f : 26.f, col, glass ? .9f : .55f, glass, glass ? 260.f : 90.f});
    }
    if (!blood)
      for (int i = 0; i < 6; i++) {
        double a = frand() * 6.28;
        spawn({(float)x, (float)y, (float)z, (float)(std::cos(a) * 140), (float)(std::sin(a) * 140), (float)(40 + frand() * 110), .25f, 0, 5, 2, v3(1, .8, .4), 1, true, 400});
      }
  }
  void stepParts(float dt) {
    for (size_t i = parts.size(); i-- > 0;) {
      Particle &p = parts[i];
      p.age += dt;
      if (p.age >= p.life) { parts.erase(parts.begin() + i); continue; }
      p.vz -= p.g * dt;
      p.x += p.vx * dt; p.y += p.vy * dt; p.z += p.vz * dt;
      if (p.z < 1 && p.g > 0) { p.z = 1; p.vz *= -.2f; p.vx *= .6f; p.vy *= .6f; }
    }
  }
  void pushFx(C3 c, float s, C3 col, float al, double ang) {
    float rx = (float)(-std::sin(ang) * s * .5), ry = (float)(std::cos(ang) * s * .5), uz = s * .5f;
    float P[4][5] = {{c.x - rx, c.y - ry, c.z - uz, 0, 0}, {c.x + rx, c.y + ry, c.z - uz, 1, 0}, {c.x + rx, c.y + ry, c.z + uz, 1, 1}, {c.x - rx, c.y - ry, c.z + uz, 0, 1}};
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    for (int i : idx) {
      float v[9] = {P[i][0], P[i][1], P[i][2], P[i][3], P[i][4], col.x, col.y, col.z, al};
      fx.insert(fx.end(), v, v + 9);
    }
  }

  // ---------- matrices ----------
  static void setRow(float *M, int r, double x, double y, double z, double w) { M[r] = (float)x; M[4 + r] = (float)y; M[8 + r] = (float)z; M[12 + r] = (float)w; }
  static void camMatrix(float *M, const Cam &cam, double F, double halfW, double H) {
    double c = std::cos(cam.angle), s = std::sin(cam.angle), ox = cam.x, oy = cam.y, k1 = F / halfW, k2 = F / (H / 2), k3 = (cam.horizon - H / 2) / (H / 2);
    double n = 3, f = 90000, A = -n / (f - n), B = f * n / (f - n), dd = c * ox + s * oy;
    setRow(M, 0, -k1 * s, k1 * c, 0, k1 * (s * ox - c * oy));
    setRow(M, 1, -k3 * c, -k3 * s, k2, -k2 * cam.z + k3 * dd);
    setRow(M, 2, A * c, A * s, 0, -A * dd + B);
    setRow(M, 3, c, s, 0, -dd);
  }
  static C3 sunDir() { return norm3(v3(.5, .34, .72)); }
  static void lightMatrix(float *M, double cx, double cy, double ext, int res) {
    C3 L = sunDir();
    double ll = hypot2(-L.y, L.x);
    double lx[3] = {-L.y / ll, L.x / ll, 0};
    double ly[3] = {L.y * lx[2] - L.z * lx[1], L.z * lx[0] - L.x * lx[2], L.x * lx[1] - L.y * lx[0]};
    double texel = 2 * ext / res;
    double dx = cx * lx[0] + cy * lx[1], dy = cx * ly[0] + cy * ly[1], dz = cx * L.x + cy * L.y;
    double qx = jsRound(dx / texel) * texel, qy = jsRound(dy / texel) * texel;
    double zr = std::max(ext * 2, 3000.0);
    setRow(M, 0, lx[0] / ext, lx[1] / ext, lx[2] / ext, -qx / ext);
    setRow(M, 1, ly[0] / ext, ly[1] / ext, ly[2] / ext, -qy / ext);
    setRow(M, 2, -L.x / (2 * zr), -L.y / (2 * zr), -L.z / (2 * zr), dz / (2 * zr) + .5);
    setRow(M, 3, 0, 0, 0, 1);
  }

  // ---------- drawing helpers ----------
  static void identity(float *M) { memset(M, 0, 64); M[0] = M[5] = M[10] = M[15] = 1; }
  void setObj(const float *model, float alpha = 1, float fog = 1, float shadows = 1) {
    ObjCB o;
    if (model) memcpy(o.model, model, 64);
    else identity(o.model);
    o.tint[0] = o.tint[1] = o.tint[2] = 1;
    o.tint[3] = alpha;
    o.flags[0] = fog;
    o.flags[1] = shadows;
    o.flags[2] = o.flags[3] = 0;
    gfx->upload(cbObj, &o, sizeof o);
  }
  void drawMesh(ID3D11Buffer *vb, UINT count, UINT start = 0) {
    if (!vb || !count) return;
    UINT stride = 40, off = 0;
    gfx->ctx->IASetVertexBuffers(0, 1, &vb, &stride, &off);
    gfx->ctx->Draw(count, start);
    drawCalls++;
  }
  static void partMatrix(float *M, const PartDraw &d) {
    float s = d.scale;
    float m[16] = {d.f.x * s, d.f.y * s, d.f.z * s, 0, d.r.x * s, d.r.y * s, d.r.z * s, 0, d.u.x * s, d.u.y * s, d.u.z * s, 0, d.o.x, d.o.y, d.o.z, 1};
    memcpy(M, m, 64);
  }
  bool chunkVisible(const Chunk &c, const Cam &cam, double tanX, double maxDist) const {
    double dx = std::max({(double)c.x0 - cam.x, 0.0, cam.x - (double)c.x1}), dy = std::max({(double)c.y0 - cam.y, 0.0, cam.y - (double)c.y1});
    if (dx * dx + dy * dy > maxDist * maxDist) return false;
    double cs = std::cos(cam.angle), sn = std::sin(cam.angle);
    int behind = 0, left = 0, right = 0;
    for (int i = 0; i < 4; i++) {
      double x = (i & 1 ? c.x1 : c.x0) - cam.x, y = (i & 2 ? c.y1 : c.y0) - cam.y, depth = x * cs + y * sn, side = -x * sn + y * cs;
      if (depth < -60) behind++;
      if (side > depth * tanX + 150) right++;
      if (side < -depth * tanX - 150) left++;
    }
    return behind < 4 && left < 4 && right < 4;
  }
  void drawStatic(const Cam *cam, double tanX, double maxDist, double cx, double cy, double boxR) {
    for (const Chunk &c : chunks) {
      if (cam) { if (!chunkVisible(c, *cam, tanX, maxDist)) continue; }
      else if (c.x0 > cx + boxR || c.x1 < cx - boxR || c.y0 > cy + boxR || c.y1 < cy - boxR) continue;
      drawMesh(c.vb, c.count);
    }
  }
  void drawInstances(const Cam &cam, double limit) {
    float M[16];
    for (const KitDraw &k : instances) {
      if (limit > 0 && std::fabs(k.d.o.x - cam.x) + std::fabs(k.d.o.y - cam.y) > limit) continue;
      partMatrix(M, k.d);
      setObj(M);
      drawMesh(k.kit->vb[k.d.part], k.kit->count[k.d.part]);
    }
    setObj(nullptr);
  }

  // ---------- one frame ----------
  void collect(Game &g, const Cam &cam, const Controls &in, double timeMs) {
    dyn.clear();
    ghost.clear();
    held.clear();
    instances.clear();
    double cosA = std::cos(cam.angle), sinA = std::sin(cam.angle);
    for (const Piece &o : g.builds)
      if (std::fabs(o.x - cam.x) + std::fabs(o.y - cam.y) < 20000) emitPiece(dyn, o);
    for (size_t i = 0; i < g.map.cars.size(); i++) {
      const Car &c = g.map.cars[i];
      if ((g.driving && (int)i == g.carIndex) || hypot2(c.x - cam.x, c.y - cam.y) > 9000) continue;
      emitCar(dyn, c.x, c.y, c.angle, c.c);
    }
    if (g.driving && g.thirdPerson && !g.camTight && g.carIndex >= 0) emitCar(dyn, g.me.x, g.me.y, g.me.angle, g.map.cars[g.carIndex].c);
    for (const Chest &c : g.map.chests) {
      if (std::fabs(c.x - cam.x) > 7000 || std::fabs(c.y - cam.y) > 7000 || hypot2(c.x - cam.x, c.y - cam.y) > 7000) continue;
      bool open = g.chestOpen.count(c.id) > 0;
      emitChest(dyn, c, open);
      if (!open) spawn({(float)c.x, (float)c.y, (float)c.z + 34, 0, 0, 0, .001f, 0, (float)(70 + 10 * std::sin(timeMs / 300)), 70, v3(1, .78, .3), .28f, true, 0});
    }
    // fighters, nearest first so the closest get the most detail
    std::vector<std::pair<double, Actor *>> order;
    for (Actor &p : g.foes())
      if (p.alive) order.push_back({hypot2(p.x - cam.x, p.y - cam.y), &p});
    std::sort(order.begin(), order.end(), [](auto &a, auto &b) { return a.first < b.first; });
    int hero = 0, mid = 0;
    std::vector<std::pair<C3, bool>> muzzles;
    for (auto &[d, p] : order) {
      if (d > (g.scoped ? 60000 : 7000) || (p->x - cam.x) * cosA + (p->y - cam.y) * sinA < -80) continue;
      bool safe = p->inv > (g.mode == MODE_SOLO ? g.clock : (double)GetTickCount64());
      if (g.mode == MODE_SOLO && safe && ((int)(g.clock / 90) % 2)) continue;
      Skin skin = skinFor(*p);
      Pose ps{p, p->phase, p->moveAmt, p->air, 0, g.mode == MODE_SOLO ? (int)W_RIFLE : p->weapon, 0, true};
      C3 muzzle;
      double eff = g.scoped ? d / 3 : d;
      if (eff < 900 && hero < q.heroCount) {
        hero++;
        muzzle = hd(g, skin, ps, true, timeMs);
      } else if (eff < 2400 && mid < q.midCount) {
        mid++;
        muzzle = hd(g, skin, ps, false, timeMs);
      } else
        muzzle = emitFighterFar(dyn, skin, ps, eff > 3500 ? 6 : 8);
      if (g.clock - p->shotAt < 70) muzzles.push_back({muzzle, false});
    }
    double swing = g.swingUntil > g.clock ? clampv(1 - (g.swingUntil - g.clock) / 330, 0.0, 1.0) : 0;
    double danceClock = g.dancing(in) ? (g.clock - g.danceStart) / 1000 + .001 : 0;
    bool selfIn = g.mode != MODE_HOME && g.me.alive && g.thirdPerson && !g.camTight && !g.scoped && !g.driving;
    Skin mine = SELF_LOOKS[clampv(g.myLook, 0, 2)];
    bool muzzleDone = false;
    if (selfIn) {
      if (!(g.mode == MODE_SOLO && g.me.inv > g.clock && ((int)(g.clock / 90) % 2))) {
        Pose ps{&g.me, g.me.phase, g.me.moveAmt, g.me.air, danceClock, g.weapon, swing, true};
        C3 m = hd(g, mine, ps, true, timeMs);
        if (g.flash > .1) { puff(m, g.weapon == W_SNIPER); muzzleDone = true; }
      }
    } else if (g.mode == MODE_HOME) {
      Actor hero2 = g.me;
      hero2.angle = cam.angle + PI + .35 + std::sin(timeMs / 1700) * .28;
      Pose ps{&hero2, 0, 0, false, 0, W_RIFLE, 0, true};
      hd(g, mine, ps, true, timeMs);
    }
    if (g.buildMode && g.canBuild() && g.me.alive && g.mode != MODE_HOME) {
      Piece spot = g.nextSpot();
      bool free = g.me.mats >= WALL_COST && g.spotFree(spot);
      C3 col = free ? v3(.3, .65, 1) : v3(1, .3, .3);
      double t[4];
      double c[4][2] = {{spot.x, spot.y}, {spot.x + spot.w, spot.y}, {spot.x + spot.w, spot.y + spot.h}, {spot.x, spot.y + spot.h}};
      if (spot.lv != NONE_) { for (int i = 0; i < 4; i++) t[i] = spot.top; ghost.hbox(spot.x, spot.y, spot.w, spot.h, spot.top - 6, t, col, 8); }
      else if (spot.kind == PK_RAMP) { for (int i = 0; i < 4; i++) t[i] = topAt(spot, c[i][0], c[i][1]); ghost.hbox(spot.x, spot.y, spot.w, spot.h, spot.z, t, col, 8); }
      else { for (int i = 0; i < 4; i++) t[i] = spot.z + LEVEL; ghost.hbox(spot.x, spot.y, spot.w, spot.h, spot.z, t, col, 8); }
    }
    // the weapon in your hands in first person
    if ((!g.thirdPerson || g.camTight) && g.mode != MODE_HOME && g.me.alive && !g.buildMode && !g.scoped && !g.driving) firstPerson(g, cam, swing, muzzleDone);
    for (auto &m : muzzles) puff(m.first, m.second);
  }
  C3 hd(Game &g, const Skin &skin, const Pose &ps, bool full, double timeMs) {
    partList.clear();
    int seed = 0;
    for (char c : ps.p->id) seed += (unsigned char)c;
    C3 m = emitFighterHD(dyn, partList, skin, ps, full, timeMs, seed);
    const Kit *k = kitFor(skin, full);
    for (const PartDraw &d : partList) instances.push_back({k, d});
    return m;
  }
  void firstPerson(Game &g, const Cam &cam, double swing, bool &muzzleDone) {
    double cosA = std::cos(cam.angle), sinA = std::sin(cam.angle), dd = 22, fxp = cam.x + cosA * dd, fyp = cam.y + sinA * dd;
    double bx = (.66 * g.viewW - g.halfW()) * dd / g.F;
    double bz = (cam.horizon - (g.aimRow() + g.viewH * .3 + (g.flash > 0 ? -3 : 0) + std::fabs(std::sin(g.me.phase)) * g.me.moveAmt * 2)) * dd / g.F;
    double rk = g.flash > 0 ? -1.6 : 0;
    C3 o = v3(fxp - sinA * bx + cosA * rk, fyp + cosA * bx + sinA * rk, cam.z + bz);
    C3 f = v3(cosA, sinA, 0), r = v3(-sinA, cosA, 0);
    held.SEG = 10;
    held.RING = 6;
    int kind = WEAP[g.weapon].kind;
    if (kind == K_PICK) emitPick(held, o + f + v3(0, 0, -3), f, r, UP0, .34, swing);
    else if (kind == K_GUN) emitRifle(held, o - f * 5, f, r, UP0, .34 * WEAP[g.weapon].gs, g.weapon == W_SNIPER);
    Skin mine = SELF_LOOKS[clampv(g.myLook, 0, 2)];
    C3 hand = v3(.1, .1, .11), jk = hexc(mine.jacket);
    held.ell(o + f * 2.2 + r * .4 + v3(0, 0, -1.3), f, r, UP0, 1.3, 1.1, 1.1, hand, 5);
    held.tube(o + f * 1.8 + v3(0, 0, -1.3), o - f * 6 + r * 7 + v3(0, 0, -12), 1.3, 1.7, jk, 5);
    held.ell(o + f * 9 - r * .2 + v3(0, 0, -.4), f, r, UP0, 1.3, 1.1, 1.1, hand, 5);
    held.tube(o + f * 9 + v3(0, 0, -.4), o + f * 2 - r * 6 + v3(0, 0, -13), 1.2, 1.6, jk, 5);
    if (g.flash > .08 && !muzzleDone) puff(o + f * 17 + v3(0, 0, .2), g.weapon == W_SNIPER);
  }

  void render(Game &g, const Cam &cam, const Controls &in, double timeMs, double dt) {
    drawCalls = 0;
    if (builtVersion != g.mapVersion) buildStatic(g);
    ensureTargets(gfx->width, gfx->height);
    stepParts((float)dt);
    collect(g, cam, in, timeMs);
    ID3D11DeviceContext *c = gfx->ctx;
    double cosA = std::cos(cam.angle), sinA = std::sin(cam.angle);
    bool wantGrass = q.grass && !g.scoped;
    if (wantGrass) buildGrass(g, cam.x + cosA * 300, cam.y + sinA * 300);
    gfx->stream(sDyn, dyn.v.data(), dyn.v.size() * 4);
    gfx->stream(sGhost, ghost.v.data(), ghost.v.size() * 4);
    gfx->stream(sHeld, held.v.data(), held.v.size() * 4);

    // tracers, bullets and particles
    fx.clear();
    for (const Particle &p : parts) {
      float k = p.age / p.life, s = p.s0 + (p.s1 - p.s0) * k;
      pushFx(v3(p.x, p.y, p.z), s, p.c, p.a * (p.add ? 1 - k * .6f : 1 - k), cam.angle);
    }
    for (const Tracer &t : g.tracers)
      for (int i = 0; i < 14; i++) {
        double k = i / 13.0;
        pushFx(v3(t.fx + (t.tx - t.fx) * k, t.fy + (t.ty - t.fy) * k, t.fz + (t.tz - t.fz) * k), 6, v3(1, .93, .65), .55f, cam.angle);
      }
    gfx->stream(sFx, fx.data(), fx.size() * 4);

    FrameCB cb = {};
    double W = g.viewW, H = g.viewH, halfW = W / 2;
    camMatrix(cb.vp, cam, g.F, halfW, H);
    C3 sun = sunDir();
    cb.sunTime[0] = sun.x; cb.sunTime[1] = sun.y; cb.sunTime[2] = sun.z; cb.sunTime[3] = (float)std::fmod(timeMs / 1000, 3600.0);
    float fogD = g.scoped ? .000022f : .00009f;
    cb.camFog[0] = (float)cam.x; cb.camFog[1] = (float)cam.y; cb.camFog[2] = (float)cam.z; cb.camFog[3] = fogD;
    const Island &isl = g.map.world.isl;
    cb.isl[0] = (float)isl.cx; cb.isl[1] = (float)isl.cy; cb.isl[2] = (float)isl.hw; cb.isl[3] = (float)isl.hh;
    bool shadows = q.shadow > 0 && shadow0.dsv;
    cb.islB[0] = (float)isl.rad; cb.islB[1] = g.map.world.hasIsland ? 1.f : 0.f; cb.islB[2] = shadows ? 1.f : 0.f; cb.islB[3] = shadows ? 1.f / q.shadow : 0;
    cb.view[0] = (float)halfW; cb.view[1] = (float)(H / 2); cb.view[2] = (float)g.F; cb.view[3] = (float)cam.horizon;
    cb.dir[0] = (float)cosA; cb.dir[1] = (float)sinA; cb.dir[2] = (float)q.pcf; cb.dir[3] = shadows && q.farShadow ? 1.f / q.shadow : 0;
    StormNow storm;
    bool hasStorm = g.mode != MODE_HOME && g.stormCircle(storm);
    if (hasStorm) { cb.storm[0] = (float)storm.x; cb.storm[1] = (float)storm.y; cb.storm[2] = (float)storm.r; cb.storm[3] = 1300; }
    for (size_t i = 0; i < g.broken.size() && i < 12; i++) {
      cb.broken[i][0] = (float)g.broken[i].x; cb.broken[i][1] = (float)g.broken[i].y; cb.broken[i][2] = (float)g.broken[i].tol; cb.broken[i][3] = (float)g.broken[i].axis;
    }

    ID3D11ShaderResourceView *none[2] = {nullptr, nullptr};
    c->PSSetShaderResources(0, 2, none);
    ID3D11Buffer *cbs[2] = {cbFrame, cbObj};
    c->VSSetConstantBuffers(0, 2, cbs);
    c->PSSetConstantBuffers(0, 2, cbs);
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    float bf[4] = {0, 0, 0, 0};
    c->OMSetBlendState(bsNone, bf, 0xffffffff);

    // ---- sun shadows ----
    if (shadows) {
      double focusX = g.mode == MODE_HOME ? g.me.x : g.me.x, focusY = g.me.y;
      lightMatrix(cb.sh0, focusX, focusY, 950, q.shadow);
      lightMatrix(cb.sh1, focusX, focusY, 4600, q.shadow);
      c->RSSetState(rsShadow);
      c->OMSetDepthStencilState(dsShadow, 0);
      c->IASetInputLayout(ilMesh);
      c->VSSetShader(vsShadow, nullptr, 0);
      c->PSSetShader(nullptr, nullptr, 0);
      gfx->viewport(q.shadow, q.shadow);
      for (int pass = 0; pass < (q.farShadow ? 2 : 1); pass++) {
        FrameCB s = cb;
        memcpy(s.vp, pass ? cb.sh1 : cb.sh0, 64);
        gfx->upload(cbFrame, &s, sizeof s);
        ID3D11DepthStencilView *dsv = pass ? shadow1.dsv : shadow0.dsv;
        c->OMSetRenderTargets(0, nullptr, dsv);
        c->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH, 1, 0);
        setObj(nullptr);
        drawStatic(nullptr, 0, 0, focusX, focusY, pass ? 8500 : 2400);
        drawMesh(sDyn.b, (UINT)dyn.count());
        drawInstances(cam, pass ? 3000 : 2600);
      }
    }

    // ---- the scene ----
    gfx->upload(cbFrame, &cb, sizeof cb);
    ID3D11RenderTargetView *rtv = samples > 1 ? hdrMS.rtv : hdr.rtv;
    c->OMSetRenderTargets(1, &rtv, depthMS.dsv);
    float clear[4] = {.6f, .75f, .9f, 1};
    c->ClearRenderTargetView(rtv, clear);
    c->ClearDepthStencilView(depthMS.dsv, D3D11_CLEAR_DEPTH, 0, 0);
    gfx->viewport(sceneW, sceneH);
    c->RSSetState(rs);
    ID3D11ShaderResourceView *srvs[2] = {shadows ? (ID3D11ShaderResourceView *)shadow0.srv : nullptr, shadows ? (ID3D11ShaderResourceView *)shadow1.srv : nullptr};
    c->PSSetShaderResources(0, 2, srvs);
    ID3D11SamplerState *smp = sampCmp;
    c->PSSetSamplers(0, 1, &smp);
    setObj(nullptr);
    // sky
    c->OMSetDepthStencilState(dsOff, 0);
    c->IASetInputLayout(nullptr);
    c->VSSetShader(vsSky, nullptr, 0);
    c->PSSetShader(psSky, nullptr, 0);
    c->Draw(3, 0);
    // ground and sea
    c->OMSetDepthStencilState(dsScene, 0);
    c->IASetInputLayout(ilPos);
    c->VSSetShader(vsGround, nullptr, 0);
    c->PSSetShader(psGround, nullptr, 0);
    UINT stride = 12, off = 0;
    ID3D11Buffer *gvb = groundVB;
    c->IASetVertexBuffers(0, 1, &gvb, &stride, &off);
    c->Draw(6, 0);
    // buildings and props
    c->IASetInputLayout(ilMesh);
    c->VSSetShader(vsMesh, nullptr, 0);
    c->PSSetShader(psWorld, nullptr, 0);
    double tanX = halfW / g.F * 1.08;
    drawStatic(&cam, tanX, g.scoped ? 70000 : q.drawDist, 0, 0, 0);
    if (wantGrass) drawMesh(sGrass.b, (UINT)grass.count());
    drawMesh(sDyn.b, (UINT)dyn.count());
    drawInstances(cam, 0);
    // storm wall
    if (hasStorm) {
      c->IASetInputLayout(ilPos);
      c->VSSetShader(vsStorm, nullptr, 0);
      c->PSSetShader(psStorm, nullptr, 0);
      c->OMSetBlendState(bsAlpha, bf, 0xffffffff);
      c->OMSetDepthStencilState(dsRead, 0);
      c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
      ID3D11Buffer *svb = stormVB;
      c->IASetVertexBuffers(0, 1, &svb, &stride, &off);
      c->Draw(stormCount, 0);
      c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    }
    // build preview
    if (ghost.count()) {
      c->IASetInputLayout(ilMesh);
      c->VSSetShader(vsMesh, nullptr, 0);
      c->PSSetShader(psWorld, nullptr, 0);
      c->OMSetBlendState(bsAlpha, bf, 0xffffffff);
      c->OMSetDepthStencilState(dsRead, 0);
      setObj(nullptr, .42f, 0, 0);
      drawMesh(sGhost.b, (UINT)ghost.count());
      setObj(nullptr);
    }
    if (!fx.empty()) {
      c->IASetInputLayout(ilFx);
      c->VSSetShader(vsFx, nullptr, 0);
      c->PSSetShader(psFx, nullptr, 0);
      c->OMSetBlendState(bsAdd, bf, 0xffffffff);
      c->OMSetDepthStencilState(dsRead, 0);
      UINT fs = 36;
      ID3D11Buffer *fvb = sFx.b;
      c->IASetVertexBuffers(0, 1, &fvb, &fs, &off);
      c->Draw((UINT)(fx.size() / 9), 0);
    }
    if (held.count()) {
      c->ClearDepthStencilView(depthMS.dsv, D3D11_CLEAR_DEPTH, 0, 0);
      c->IASetInputLayout(ilMesh);
      c->VSSetShader(vsMesh, nullptr, 0);
      c->PSSetShader(psWorld, nullptr, 0);
      c->OMSetBlendState(bsNone, bf, 0xffffffff);
      c->OMSetDepthStencilState(dsScene, 0);
      setObj(nullptr, 1, 0, 0);
      drawMesh(sHeld.b, (UINT)held.count());
    }
    c->PSSetShaderResources(0, 2, none);
    c->OMSetRenderTargets(0, nullptr, nullptr);
    if (samples > 1) c->ResolveSubresource(hdr.tex, 0, hdrMS.tex, 0, DXGI_FORMAT_R16G16B16A16_FLOAT);
    post(timeMs, g);
  }

  void pass(Target &dst, ID3D11PixelShader *ps, ID3D11ShaderResourceView *a, int srcW, int srcH, ID3D11BlendState *blend) {
    ID3D11DeviceContext *c = gfx->ctx;
    ID3D11ShaderResourceView *none[2] = {nullptr, nullptr};
    c->PSSetShaderResources(0, 2, none);
    ID3D11RenderTargetView *rtv = dst.rtv;
    c->OMSetRenderTargets(1, &rtv, nullptr);
    gfx->viewport(dst.w, dst.h);
    PostCB p = {{1.f / srcW, 1.f / srcH, 0, 0}, {0, 0, 0, 0}};
    gfx->upload(cbPost, &p, sizeof p);
    float bf[4] = {0, 0, 0, 0};
    c->OMSetBlendState(blend, bf, 0xffffffff);
    c->PSSetShader(ps, nullptr, 0);
    c->PSSetShaderResources(0, 1, &a);
    c->Draw(3, 0);
  }
  // Glow around bright things, then the filmic tone curve, onto the screen.
  void post(double timeMs, const Game &g) {
    ID3D11DeviceContext *c = gfx->ctx;
    c->IASetInputLayout(nullptr);
    c->VSSetShader(vsFull, nullptr, 0);
    c->RSSetState(rs);
    c->OMSetDepthStencilState(dsOff, 0);
    ID3D11Buffer *cb = cbPost;
    c->PSSetConstantBuffers(0, 1, &cb);
    ID3D11SamplerState *smp = sampLin;
    c->PSSetSamplers(0, 1, &smp);
    if (q.bloom) {
      pass(bloom[0], psBright, hdr.srv, sceneW, sceneH, bsNone);
      for (int i = 1; i < 5; i++) pass(bloom[i], psDown, bloom[i - 1].srv, bloom[i - 1].w, bloom[i - 1].h, bsNone);
      for (int i = 3; i >= 0; i--) pass(bloom[i], psUp, bloom[i + 1].srv, bloom[i + 1].w, bloom[i + 1].h, bsAddOne);
    }
    ID3D11ShaderResourceView *none[2] = {nullptr, nullptr};
    c->PSSetShaderResources(0, 2, none);
    ID3D11RenderTargetView *back = gfx->backRtv;
    c->OMSetRenderTargets(1, &back, nullptr);
    gfx->viewport(gfx->width, gfx->height);
    float bf[4] = {0, 0, 0, 0};
    c->OMSetBlendState(bsNone, bf, 0xffffffff);
    PostCB p = {{1.f / sceneW, 1.f / sceneH, 0, 0}, {q.bloom ? .16f : 0.f, 1.0f, (float)std::fmod(timeMs, 977.0), q.renderScale < .99 ? .45f : .12f}};
    gfx->upload(cbPost, &p, sizeof p);
    c->PSSetShader(psComposite, nullptr, 0);
    ID3D11ShaderResourceView *in[2] = {hdr.srv, q.bloom ? (ID3D11ShaderResourceView *)bloom[0].srv : nullptr};
    c->PSSetShaderResources(0, 2, in);
    c->Draw(3, 0);
    c->PSSetShaderResources(0, 2, none);
    (void)g;
  }
};
