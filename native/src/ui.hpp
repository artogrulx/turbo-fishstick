// The 2D layer: shapes, text and widgets for the menus, the HUD, the loading screen and the installer.
#pragma once
#include "gfx.hpp"

typedef uint32_t Col;  // 0xAABBGGRR, the byte order the graphics card reads
static inline Col col(int r, int g, int b, int a = 255) { return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24); }
static inline Col rgbc(uint32_t rgb, double a = 1) { return col((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, (int)clampv(a * 255, 0.0, 255.0)); }
static inline Col fade(Col c, double a) { return (c & 0x00ffffff) | ((uint32_t)clampv((c >> 24) * a, 0.0, 255.0) << 24); }
static inline Col mixc(Col a, Col b, double k) {
  auto ch = [&](int s) { return (int)(((a >> s) & 255) + (((int)((b >> s) & 255)) - (int)((a >> s) & 255)) * clampv(k, 0.0, 1.0)); };
  return col(ch(0), ch(8), ch(16), ch(24));
}

static const char *HLSL_UI = R"HLSL(
cbuffer U : register(b0) { float4 uScreen; };
Texture2D gT : register(t0); SamplerState gS : register(s0);
struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR; };
V vsUi(float2 p : POSITION, float2 uv : TEXCOORD0, float4 c : COLOR) {
  V o; o.pos = float4(p.x * uScreen.x * 2 - 1, 1 - p.y * uScreen.y * 2, 0, 1); o.uv = uv; o.c = c; return o;
}
float4 psUi(V i) : SV_Target { return float4(i.c.rgb, i.c.a * gT.Sample(gS, i.uv).r); }
float4 psImage(V i) : SV_Target { return gT.Sample(gS, i.uv) * i.c; }
)HLSL";

struct UiInput {
  float mx = -1, my = -1;  // pixels
  bool down = false, pressed = false, released = false;
  int wheel = 0;
  int navX = 0, navY = 0;  // one step of keyboard or controller focus movement
  bool accept = false, back = false, padActive = false;
  std::wstring typed;
  bool backspace = false, paste = false;
};

struct UI {
  struct Vert { float x, y, u, v; Col c; };
  struct Glyph { float u0, v0, u1, v1, w, h, adv; };
  struct Font { float px = 16; Glyph g[128]; std::unordered_map<wchar_t, Glyph> ext; };
  struct Batch { ID3D11ShaderResourceView *tex; bool image; UINT start, count; D3D11_RECT clip; };

  Gfx *gfx = nullptr;
  Com<ID3D11VertexShader> vs;
  Com<ID3D11PixelShader> ps, psImg;
  Com<ID3D11InputLayout> il;
  Com<ID3D11Buffer> cb;
  Com<ID3D11BlendState> blend;
  Com<ID3D11SamplerState> samp;
  Com<ID3D11RasterizerState> rs;
  Com<ID3D11DepthStencilState> ds;
  Com<ID3D11ShaderResourceView> atlas;
  Gfx::Stream vb;
  std::vector<Vert> verts;
  std::vector<Batch> batches;
  Font fonts[4];  // small, body, title, huge
  float wu = 0, wv = 0;
  float S = 1, W = 1920, H = 1080;  // S = pixels per unit; the screen is always 1080 units high
  int atlasFor = 0;
  float atlasScale = 0, fixedScale = 0;  // the installer sets a fixed scale to match the Windows text size
  D3D11_RECT clip{0, 0, 100000, 100000};

  // widgets
  UiInput in;
  int focus = 0, count = 0, lastCount = 0, textFocus = -1;
  bool usedNav = false, activated = false;
  float lastMx = -1, lastMy = -1;

  bool init(Gfx *g) {
    gfx = g;
    Com<ID3DBlob> blob;
    vs = g->vs(HLSL_UI, "vsUi", &blob);
    ps = g->ps(HLSL_UI, "psUi");
    psImg = g->ps(HLSL_UI, "psImage");
    if (!vs || !ps || !psImg || !blob) return false;
    D3D11_INPUT_ELEMENT_DESC d[] = {{"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                                    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0},
                                    {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    g->dev->CreateInputLayout(d, 3, blob->GetBufferPointer(), blob->GetBufferSize(), il.out());
    cb = g->buffer(nullptr, 16, D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC);
    D3D11_BLEND_DESC b = {};
    b.RenderTarget[0].BlendEnable = TRUE;
    b.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    b.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    b.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    b.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    b.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    b.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    b.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    g->dev->CreateBlendState(&b, blend.out());
    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    g->dev->CreateSamplerState(&sd, samp.out());
    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.ScissorEnable = TRUE;
    g->dev->CreateRasterizerState(&rd, rs.out());
    D3D11_DEPTH_STENCIL_DESC dd = {};
    g->dev->CreateDepthStencilState(&dd, ds.out());
    return true;
  }

  // Letters are drawn once with Windows' own text engine, at exactly the size this screen needs.
  void buildFonts() {
    const int AW = 2048, AH = 2048;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = AW;
    bi.bmiHeader.biHeight = -AH;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp) { DeleteDC(dc); return; }
    HGDIOBJ oldBmp = SelectObject(dc, bmp);
    memset(bits, 0, (size_t)AW * AH * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    for (int y = 0; y < 6; y++)
      for (int x = 0; x < 6; x++) ((uint32_t *)bits)[y * AW + x] = 0x00ffffff;
    wu = 2.5f / AW;
    wv = 2.5f / AH;
    int penX = 8, penY = 0, rowH = 8;
    static const float BASE[4] = {19, 26, 46, 104};
    static const int WEIGHT[4] = {FW_SEMIBOLD, FW_SEMIBOLD, FW_BOLD, FW_HEAVY};
    static const wchar_t EXTRA[] = {0xB7, 0xD7, 0x2026, 0x2014, 0x2022, 0xB0, 0};
    for (int f = 0; f < 4; f++) {
      Font &font = fonts[f];
      int px = std::max(10, std::min(230, (int)std::lround(BASE[f] * S)));
      font.px = (float)px;
      font.ext.clear();
      HFONT hf = CreateFontW(-px, 0, 0, 0, WEIGHT[f], FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                             DEFAULT_PITCH, f >= 2 ? L"Bahnschrift" : L"Segoe UI");
      HGDIOBJ oldFont = SelectObject(dc, hf);
      TEXTMETRICW tm;
      GetTextMetricsW(dc, &tm);
      auto bake = [&](wchar_t ch) {
        SIZE sz = {0, 0};
        GetTextExtentPoint32W(dc, &ch, 1, &sz);
        int cw = sz.cx + 6, chh = tm.tmHeight + 4;
        if (penX + cw >= AW) { penX = 0; penY += rowH; rowH = 0; }
        Glyph g = {0, 0, 0, 0, 0, 0, (float)sz.cx};
        if (penY + chh < AH) {
          TextOutW(dc, penX + 2, penY + 2, &ch, 1);
          g.u0 = (float)penX / AW; g.v0 = (float)penY / AH; g.u1 = (float)(penX + cw) / AW; g.v1 = (float)(penY + chh) / AH;
          g.w = (float)cw; g.h = (float)chh;
          penX += cw + 2;
          rowH = std::max(rowH, chh + 2);
        }
        return g;
      };
      for (int c = 32; c < 127; c++) font.g[c] = bake((wchar_t)c);
      for (int i = 0; EXTRA[i]; i++) font.ext[EXTRA[i]] = bake(EXTRA[i]);
      SelectObject(dc, oldFont);
      DeleteObject(hf);
    }
    GdiFlush();
    std::vector<uint8_t> alpha((size_t)AW * AH);
    for (size_t i = 0; i < alpha.size(); i++) alpha[i] = (uint8_t)((((uint32_t *)bits)[i] >> 8) & 255);
    atlas = gfx->texture(alpha.data(), AW, AH, DXGI_FORMAT_R8_UNORM, AW);
    SelectObject(dc, oldBmp);
    DeleteObject(bmp);
    DeleteDC(dc);
    atlasFor = gfx->height;
    atlasScale = S;
  }

  void begin(const UiInput &input) {
    S = std::min(gfx->height / 1080.f, gfx->width / 1500.f);
    if (fixedScale > 0) S = fixedScale;
    if (S <= 0) S = 1;
    W = gfx->width / S;
    H = gfx->height / S;
    if (atlasFor != gfx->height || atlasScale != S) buildFonts();
    in = input;
    verts.clear();
    batches.clear();
    clip = {0, 0, gfx->width, gfx->height};
    lastCount = count;
    count = 0;
    activated = false;
    if (lastCount > 0 && in.navY) { focus = (focus + in.navY + lastCount) % lastCount; usedNav = true; textFocus = -1; }
    if (std::fabs(in.mx - lastMx) > 2 || std::fabs(in.my - lastMy) > 2 || in.pressed) usedNav = false;
    lastMx = in.mx;
    lastMy = in.my;
  }
  float mouseX() const { return in.mx / S; }
  float mouseY() const { return in.my / S; }
  void resetFocus(int f = 0) { focus = f; textFocus = -1; }

  // ---------- shapes ----------
  void use(ID3D11ShaderResourceView *tex, bool image) {
    if (batches.empty() || batches.back().tex != tex || batches.back().image != image || memcmp(&batches.back().clip, &clip, sizeof clip))
      batches.push_back({tex, image, (UINT)verts.size(), 0, clip});
  }
  void push(float x, float y, float u, float v, Col c) {
    verts.push_back({x * S, y * S, u, v, c});
    batches.back().count++;
  }
  void quad4(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, Col c0, Col c1, Col c2, Col c3) {
    use(atlas, false);
    push(x0, y0, wu, wv, c0); push(x1, y1, wu, wv, c1); push(x2, y2, wu, wv, c2);
    push(x0, y0, wu, wv, c0); push(x2, y2, wu, wv, c2); push(x3, y3, wu, wv, c3);
  }
  void tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c) {
    use(atlas, false);
    push(x0, y0, wu, wv, c); push(x1, y1, wu, wv, c); push(x2, y2, wu, wv, c);
  }
  void rect(float x, float y, float w, float h, Col c) { quad4(x, y, x + w, y, x + w, y + h, x, y + h, c, c, c, c); }
  void gradV(float x, float y, float w, float h, Col top, Col bot) { quad4(x, y, x + w, y, x + w, y + h, x, y + h, top, top, bot, bot); }
  void gradH(float x, float y, float w, float h, Col l, Col r) { quad4(x, y, x + w, y, x + w, y + h, x, y + h, l, r, r, l); }
  void line(float x0, float y0, float x1, float y1, float t, Col c) {
    float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy);
    if (l < .0001f) return;
    float nx = -dy / l * t / 2, ny = dx / l * t / 2;
    quad4(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c, c, c, c);
  }
  void arc(float cx, float cy, float r0, float r1, float a0, float a1, Col c0, Col c1, int seg = 48) {
    for (int i = 0; i < seg; i++) {
      float a = a0 + (a1 - a0) * i / seg, b = a0 + (a1 - a0) * (i + 1) / seg;
      quad4(cx + std::cos(a) * r0, cy + std::sin(a) * r0, cx + std::cos(a) * r1, cy + std::sin(a) * r1, cx + std::cos(b) * r1, cy + std::sin(b) * r1,
            cx + std::cos(b) * r0, cy + std::sin(b) * r0, c0, c1, c1, c0);
    }
  }
  void ring(float cx, float cy, float r, float t, Col c, int seg = 48) { arc(cx, cy, r - t / 2, r + t / 2, 0, 6.28319f, c, c, seg); }
  void circle(float cx, float cy, float r, Col c, int seg = 32) {
    for (int i = 0; i < seg; i++) {
      float a = 6.28319f * i / seg, b = 6.28319f * (i + 1) / seg;
      tri(cx, cy, cx + std::cos(a) * r, cy + std::sin(a) * r, cx + std::cos(b) * r, cy + std::sin(b) * r, c);
    }
  }
  void round(float x, float y, float w, float h, float r, Col c) { roundG(x, y, w, h, r, c, c); }
  void roundG(float x, float y, float w, float h, float r, Col top, Col bot) {
    r = std::min(r, std::min(w, h) / 2);
    if (w <= 0 || h <= 0) return;
    static const int N = 8;
    float pts[(N + 1) * 4][2];
    int n = 0;
    float cx[4] = {x + w - r, x + r, x + r, x + w - r}, cy[4] = {y + h - r, y + h - r, y + r, y + r};
    for (int k = 0; k < 4; k++)
      for (int i = 0; i <= N; i++) {
        float a = 1.5708f * (k + (float)i / N);
        pts[n][0] = cx[k] + std::cos(a) * r;
        pts[n][1] = cy[k] + std::sin(a) * r;
        n++;
      }
    float mx = x + w / 2, my = y + h / 2;
    auto at = [&](float py) { return mixc(top, bot, (py - y) / h); };
    use(atlas, false);
    for (int i = 0; i < n; i++) {
      int j = (i + 1) % n;
      push(mx, my, wu, wv, at(my)); push(pts[i][0], pts[i][1], wu, wv, at(pts[i][1])); push(pts[j][0], pts[j][1], wu, wv, at(pts[j][1]));
    }
  }
  void frame(float x, float y, float w, float h, float r, float t, Col c) {
    r = std::min(r, std::min(w, h) / 2);
    rect(x + r, y, w - 2 * r, t, c);
    rect(x + r, y + h - t, w - 2 * r, t, c);
    rect(x, y + r, t, h - 2 * r, c);
    rect(x + w - t, y + r, t, h - 2 * r, c);
    if (r > 0) {
      arc(x + r, y + r, r - t, r, 3.14159f, 4.71239f, c, c, 8);
      arc(x + w - r, y + r, r - t, r, 4.71239f, 6.28319f, c, c, 8);
      arc(x + w - r, y + h - r, r - t, r, 0, 1.5708f, c, c, 8);
      arc(x + r, y + h - r, r - t, r, 1.5708f, 3.14159f, c, c, 8);
    }
  }
  void image(ID3D11ShaderResourceView *tex, float x, float y, float w, float h, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1, Col c = 0xffffffff) {
    use(tex, true);
    push(x, y, u0, v0, c); push(x + w, y, u1, v0, c); push(x + w, y + h, u1, v1, c);
    push(x, y, u0, v0, c); push(x + w, y + h, u1, v1, c); push(x, y + h, u0, v1, c);
  }
  void clipRect(float x, float y, float w, float h) { clip = {(LONG)(x * S), (LONG)(y * S), (LONG)((x + w) * S), (LONG)((y + h) * S)}; }
  void clipNone() { clip = {0, 0, gfx->width, gfx->height}; }

  // ---------- text ----------
  const Font &fontFor(float size) const { return fonts[size <= 21 ? 0 : size <= 33 ? 1 : size <= 70 ? 2 : 3]; }
  const Glyph *glyph(const Font &f, wchar_t c) const {
    if (c >= 32 && c < 127) return &f.g[c];
    auto it = f.ext.find(c);
    return it == f.ext.end() ? &f.g['?'] : &it->second;
  }
  float measureW(const std::wstring &s, float size, float spacing = 0) const {
    const Font &f = fontFor(size);
    float k = size * S / f.px, w = 0;
    for (wchar_t c : s) w += glyph(f, c)->adv * k / S + spacing;
    return w;
  }
  float measure(const std::string &s, float size, float spacing = 0) const { return measureW(widen(s), size, spacing); }
  // align: 0 left, 1 centre, 2 right. y is the top of the line.
  float textW(float x, float y, const std::wstring &s, float size, Col c, int align = 0, float spacing = 0, bool shadow = false) {
    float w = measureW(s, size, spacing);
    if (align == 1) x -= w / 2;
    else if (align == 2) x -= w;
    const Font &f = fontFor(size);
    float k = size * S / f.px / S;  // units per atlas pixel
    for (int pass = shadow ? 0 : 1; pass < 2; pass++) {
      float pen = x + (pass == 0 ? size * .07f : 0), top = y + (pass == 0 ? size * .08f : 0);
      Col cc = pass == 0 ? col(0, 0, 0, (int)((c >> 24) * .65f)) : c;
      pen = std::floor(pen * S) / S;
      top = std::floor(top * S) / S;
      use(atlas, false);
      for (wchar_t ch : s) {
        const Glyph *g = glyph(f, ch);
        if (ch != 32 && g->w > 0) {
          float gx = pen - 2 * k, gy = top - 2 * k, gw = g->w * k, gh = g->h * k;
          push(gx, gy, g->u0, g->v0, cc); push(gx + gw, gy, g->u1, g->v0, cc); push(gx + gw, gy + gh, g->u1, g->v1, cc);
          push(gx, gy, g->u0, g->v0, cc); push(gx + gw, gy + gh, g->u1, g->v1, cc); push(gx, gy + gh, g->u0, g->v1, cc);
        }
        pen += g->adv * k + spacing;
      }
    }
    return w;
  }
  float text(float x, float y, const std::string &s, float size, Col c, int align = 0, float spacing = 0, bool shadow = false) {
    return textW(x, y, widen(s), size, c, align, spacing, shadow);
  }

  void end() {
    if (verts.empty()) return;
    ID3D11DeviceContext *c = gfx->ctx;
    gfx->stream(vb, verts.data(), verts.size() * sizeof(Vert));
    float scr[4] = {1.f / gfx->width, 1.f / gfx->height, 0, 0};
    gfx->upload(cb, scr, 16);
    ID3D11RenderTargetView *back = gfx->backRtv;
    c->OMSetRenderTargets(1, &back, nullptr);
    gfx->viewport(gfx->width, gfx->height);
    float bf[4] = {0, 0, 0, 0};
    c->OMSetBlendState(blend, bf, 0xffffffff);
    c->OMSetDepthStencilState(ds, 0);
    c->RSSetState(rs);
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->IASetInputLayout(il);
    c->VSSetShader(vs, nullptr, 0);
    ID3D11Buffer *cbs = cb;
    c->VSSetConstantBuffers(0, 1, &cbs);
    ID3D11SamplerState *sm = samp;
    c->PSSetSamplers(0, 1, &sm);
    UINT stride = sizeof(Vert), off = 0;
    ID3D11Buffer *v = vb.b;
    c->IASetVertexBuffers(0, 1, &v, &stride, &off);
    for (const Batch &b : batches) {
      if (!b.count) continue;
      c->RSSetScissorRects(1, &b.clip);
      c->PSSetShader(b.image ? psImg : ps, nullptr, 0);
      c->PSSetShaderResources(0, 1, &b.tex);
      c->Draw(b.count, b.start);
    }
    ID3D11ShaderResourceView *none = nullptr;
    c->PSSetShaderResources(0, 1, &none);
  }

  // ---------- widgets ----------
  bool hover(float x, float y, float w, float h) const {
    float mx = mouseX(), my = mouseY();
    return mx >= x && mx < x + w && my >= y && my < y + h;
  }
  // Registers the next control and says whether it has the focus.
  bool control(float x, float y, float w, float h, bool *clicked) {
    int id = count++;
    bool over = hover(x, y, w, h);
    if (over && !usedNav) focus = id;
    bool f = focus == id && (usedNav || over);
    if (clicked) {
      *clicked = (over && in.pressed) || (f && usedNav && in.accept && !activated);
      if (*clicked) { activated = true; focus = id; }
    }
    return f;
  }
  bool button(float x, float y, float w, float h, const std::string &label, int style = 0, bool enabled = true) {
    bool clicked = false;
    bool f = control(x, y, w, h, enabled ? &clicked : nullptr) && enabled;
    Col base = style == 1 ? col(255, 196, 36) : style == 2 ? col(175, 52, 60) : col(26, 38, 66, 225);
    Col hi = style == 1 ? col(255, 218, 96) : style == 2 ? col(214, 70, 78) : col(52, 92, 170, 245);
    Col ink = style == 1 ? col(30, 22, 4) : col(236, 242, 255);
    if (!enabled) { base = col(40, 46, 60, 180); ink = col(130, 138, 156); }
    float lift = f ? 3 : 0;
    round(x, y + 5, w, h, 10, col(0, 0, 0, 90));
    roundG(x, y - lift, w, h, 10, f ? hi : mixc(base, col(255, 255, 255, base >> 24), .09), f ? mixc(hi, col(0, 0, 0), .16) : base);
    if (f) frame(x - 3, y - lift - 3, w + 6, h + 6, 12, 2.5f, col(255, 255, 255, 220));
    float size = std::min(h * .42f, 30.f);
    text(x + w / 2, y - lift + h / 2 - size * .66f, label, size, ink, 1, size * .04f);
    return clicked;
  }
  // "< value >": left and right change it. Returns -1, 0 or +1.
  int selector(float x, float y, float w, float h, const std::string &label, const std::string &value) {
    bool clicked = false;
    bool f = control(x, y, w, h, &clicked);
    round(x, y, w, h, 8, f ? col(44, 72, 132, 240) : col(20, 30, 54, 215));
    if (f) frame(x, y, w, h, 8, 2, col(255, 255, 255, 200));
    float size = std::min(h * .42f, 25.f), ty = y + h / 2 - size * .66f;
    text(x + 20, ty, label, size, col(170, 186, 220));
    float ax = x + w - 30, bx = x + w - 290, cy = y + h / 2;
    Col arrow = col(255, 206, 70);
    tri(bx, cy, bx + 13, cy - 11, bx + 13, cy + 11, arrow);
    tri(ax + 6, cy, ax - 7, cy - 11, ax - 7, cy + 11, arrow);
    text((ax + bx) / 2 + 2, ty, value, size, col(255, 255, 255), 1);
    int d = 0;
    if (clicked) d = (!usedNav && mouseX() < bx + 40) ? -1 : 1;
    if (f && usedNav && in.navX) d = in.navX;
    return d;
  }
  bool checkbox(float x, float y, float w, float h, const std::string &label, bool &v, Col ink) {
    bool clicked = false;
    bool f = control(x, y, w, h, &clicked);
    if (clicked) v = !v;
    float s = h * .62f, by = y + (h - s) / 2;
    round(x, by, s, s, 5, v ? col(46, 128, 255) : col(255, 255, 255, 30));
    frame(x, by, s, s, 5, 2, f ? col(255, 206, 70) : col(120, 146, 200));
    if (v) {
      line(x + s * .2f, by + s * .52f, x + s * .42f, by + s * .74f, 3.5f, col(255, 255, 255));
      line(x + s * .42f, by + s * .74f, x + s * .82f, by + s * .28f, 3.5f, col(255, 255, 255));
    }
    text(x + s + 14, y + h / 2 - s * .46f, label, s * .66f, ink);
    return clicked;
  }
  bool textField(float x, float y, float w, float h, const std::string &label, std::wstring &v, size_t maxLen, bool secret = false) {
    bool clicked = false;
    bool f = control(x, y, w, h, &clicked);
    int id = count - 1;
    if (clicked) textFocus = id;
    else if (in.pressed && !hover(x, y, w, h) && textFocus == id) textFocus = -1;
    if (f && usedNav) textFocus = id;
    bool typing = textFocus == id, changed = false;
    if (typing) {
      for (wchar_t c : in.typed) if (c >= 32 && v.size() < maxLen) { v += c; changed = true; }
      if (in.backspace && !v.empty()) { v.pop_back(); changed = true; }
    }
    text(x, y - 26, label, 19, col(170, 186, 220));
    round(x, y, w, h, 8, col(8, 14, 30, 230));
    frame(x, y, w, h, 8, typing ? 2.5f : 1.5f, typing ? col(255, 206, 70) : f ? col(150, 180, 255) : col(70, 90, 140));
    std::wstring shown = secret ? std::wstring(v.size(), L'\x2022') : v;
    float size = h * .46f;
    if (!typing && !secret && shown.size() > 16 && measureW(shown, size) > w - 36) {
      // not being edited: keep the start and the end, so a long folder path still makes sense
      std::wstring head = shown.substr(0, 9) + L"\x2026", tail = shown.substr(9);
      while (!tail.empty() && measureW(head + tail, size) > w - 36) tail.erase(tail.begin());
      shown = head + tail;
    }
    while (!shown.empty() && measureW(shown, size) > w - 36) shown.erase(shown.begin());
    float tw = textW(x + 14, y + h / 2 - size * .66f, shown, size, col(255, 255, 255));
    if (typing && (GetTickCount64() / 500) % 2 == 0) rect(x + 16 + tw, y + h * .24f, 2, h * .52f, col(255, 206, 70));
    return changed;
  }
};
