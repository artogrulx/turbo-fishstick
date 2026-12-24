// DirectX 11: picks the fast graphics card, owns the window's picture and the small helpers around it.
#pragma once
#include "util.hpp"

// Ask laptops with two graphics chips for the fast one.
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

template <class T> struct Com {
  T *p = nullptr;
  Com() {}
  Com(const Com &o) : p(o.p) { if (p) p->AddRef(); }
  Com &operator=(const Com &o) { if (o.p) o.p->AddRef(); reset(); p = o.p; return *this; }
  ~Com() { reset(); }
  void reset() { if (p) { p->Release(); p = nullptr; } }
  T **out() { reset(); return &p; }
  T *operator->() const { return p; }
  operator T *() const { return p; }
  explicit operator bool() const { return p != nullptr; }
};

struct Target {
  Com<ID3D11Texture2D> tex;
  Com<ID3D11RenderTargetView> rtv;
  Com<ID3D11ShaderResourceView> srv;
  Com<ID3D11DepthStencilView> dsv;
  int w = 0, h = 0;
};

struct Gfx {
  HWND hwnd = nullptr;
  Com<ID3D11Device> dev;
  Com<ID3D11DeviceContext> ctx;
  Com<IDXGISwapChain> swap;
  Com<ID3D11RenderTargetView> backRtv;
  Com<ID3D11Texture2D> backTex;
  int width = 0, height = 0;
  std::string gpuName = "Unknown graphics";
  uint64_t vramMB = 0;
  bool warp = false, flip = false;
  D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;

  bool init(HWND w) {
    hwnd = w;
    Com<IDXGIFactory1> factory;
    Com<IDXGIAdapter1> adapter;
    HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void **)factory.out());
    if (SUCCEEDED(hr)) {
      Com<IDXGIFactory6> f6;
      if (SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory6), (void **)f6.out())))
        f6->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1), (void **)adapter.out());
      if (!adapter) factory->EnumAdapters1(0, adapter.out());
    }
    D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    hr = E_FAIL;
    if (adapter) hr = D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags, levels, 3, D3D11_SDK_VERSION, dev.out(), &level, ctx.out());
    if (FAILED(hr)) hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 3, D3D11_SDK_VERSION, dev.out(), &level, ctx.out());
    if (FAILED(hr)) {
      // last resort: draw on the processor, so the installer still opens on a PC with no usable graphics driver
      hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, 3, D3D11_SDK_VERSION, dev.out(), &level, ctx.out());
      warp = true;
    }
    if (FAILED(hr)) { logLine(fmt("D3D11CreateDevice failed %08lx", hr)); return false; }
    Com<IDXGIDevice> dxgi;
    Com<IDXGIAdapter> used;
    if (SUCCEEDED(dev->QueryInterface(__uuidof(IDXGIDevice), (void **)dxgi.out())) && SUCCEEDED(dxgi->GetAdapter(used.out()))) {
      DXGI_ADAPTER_DESC d;
      if (SUCCEEDED(used->GetDesc(&d))) {
        gpuName = narrowU(d.Description);
        vramMB = (uint64_t)(d.DedicatedVideoMemory / (1024 * 1024));
      }
    }
    Com<IDXGIFactory> pf;
    if (used) used->GetParent(__uuidof(IDXGIFactory), (void **)pf.out());
    if (!pf) return false;
    RECT rc;
    GetClientRect(hwnd, &rc);
    width = std::max(1L, rc.right);
    height = std::max(1L, rc.bottom);
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferDesc.Width = width;
    sd.BufferDesc.Height = height;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.Windowed = TRUE;
    sd.BufferCount = 2;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    flip = true;
    if (FAILED(pf->CreateSwapChain(dev, &sd, swap.out()))) {
      sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
      sd.BufferCount = 1;
      flip = false;
      if (FAILED(pf->CreateSwapChain(dev, &sd, swap.out()))) { logLine("CreateSwapChain failed"); return false; }
    }
    pf->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    logLine("GPU: " + gpuName + fmt("  (%llu MB, feature level %x%s)", (unsigned long long)vramMB, (unsigned)level, warp ? ", software" : ""));
    return backBuffer();
  }
  bool backBuffer() {
    backTex.reset();
    backRtv.reset();
    if (FAILED(swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)backTex.out()))) return false;
    return SUCCEEDED(dev->CreateRenderTargetView(backTex, nullptr, backRtv.out()));
  }
  void resize(int w, int h) {
    if (!swap || w < 1 || h < 1 || (w == width && h == height)) return;
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    backTex.reset();
    backRtv.reset();
    swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
    width = w;
    height = h;
    backBuffer();
  }
  void present(bool vsync) { swap->Present(vsync ? 1 : 0, 0); }

  // ---------- helpers ----------
  Com<ID3DBlob> compile(const std::string &src, const char *entry, const char *target) {
    Com<ID3DBlob> code, err;
    HRESULT hr = D3DCompile(src.data(), src.size(), nullptr, nullptr, nullptr, entry, target,
                            D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, code.out(), err.out());
    if (FAILED(hr)) {
      std::string msg = err ? std::string((const char *)err->GetBufferPointer(), err->GetBufferSize()) : fmt("%08lx", hr);
      logLine(std::string("shader ") + entry + ": " + msg);
      MessageBoxA(hwnd, msg.substr(0, 900).c_str(), "Ridgeline Arena: graphics shader failed", MB_ICONERROR);
      code.reset();
    }
    return code;
  }
  const char *vsModel() const { return level >= D3D_FEATURE_LEVEL_11_0 ? "vs_5_0" : "vs_4_0"; }
  const char *psModel() const { return level >= D3D_FEATURE_LEVEL_11_0 ? "ps_5_0" : "ps_4_0"; }
  Com<ID3D11VertexShader> vs(const std::string &src, const char *entry, Com<ID3DBlob> *blob = nullptr) {
    Com<ID3D11VertexShader> s;
    Com<ID3DBlob> c = compile(src, entry, vsModel());
    if (c) dev->CreateVertexShader(c->GetBufferPointer(), c->GetBufferSize(), nullptr, s.out());
    if (blob) *blob = c;
    return s;
  }
  Com<ID3D11PixelShader> ps(const std::string &src, const char *entry) {
    Com<ID3D11PixelShader> s;
    Com<ID3DBlob> c = compile(src, entry, psModel());
    if (c) dev->CreatePixelShader(c->GetBufferPointer(), c->GetBufferSize(), nullptr, s.out());
    return s;
  }
  Com<ID3D11Buffer> buffer(const void *data, size_t bytes, UINT bind, D3D11_USAGE usage) {
    Com<ID3D11Buffer> b;
    D3D11_BUFFER_DESC d = {};
    d.ByteWidth = (UINT)bytes;
    d.BindFlags = bind;
    d.Usage = usage;
    d.CPUAccessFlags = usage == D3D11_USAGE_DYNAMIC ? D3D11_CPU_ACCESS_WRITE : 0;
    D3D11_SUBRESOURCE_DATA s = {data, 0, 0};
    if (FAILED(dev->CreateBuffer(&d, data ? &s : nullptr, b.out()))) logLine(fmt("CreateBuffer failed (%zu bytes)", bytes));
    return b;
  }
  void upload(ID3D11Buffer *b, const void *data, size_t bytes) {
    D3D11_MAPPED_SUBRESOURCE m;
    if (SUCCEEDED(ctx->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
      memcpy(m.pData, data, bytes);
      ctx->Unmap(b, 0);
    }
  }
  // A dynamic vertex buffer that grows when it needs to.
  struct Stream {
    Com<ID3D11Buffer> b;
    size_t cap = 0;
  };
  void stream(Stream &s, const void *data, size_t bytes) {
    if (bytes == 0) return;
    if (bytes > s.cap) {
      s.cap = std::max(bytes * 3 / 2, (size_t)65536);
      s.b = buffer(nullptr, s.cap, D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_DYNAMIC);
    }
    if (s.b) upload(s.b, data, bytes);
  }

  Target target(int w, int h, DXGI_FORMAT f, int samples = 1) {
    Target t;
    t.w = w;
    t.h = h;
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = w;
    d.Height = h;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = f;
    d.SampleDesc.Count = samples;
    d.BindFlags = D3D11_BIND_RENDER_TARGET | (samples == 1 ? D3D11_BIND_SHADER_RESOURCE : 0);
    if (FAILED(dev->CreateTexture2D(&d, nullptr, t.tex.out()))) { logLine("render target failed"); return t; }
    dev->CreateRenderTargetView(t.tex, nullptr, t.rtv.out());
    if (samples == 1) dev->CreateShaderResourceView(t.tex, nullptr, t.srv.out());
    return t;
  }
  // Depth buffer; sampled=true makes a shadow map that shaders can read back.
  Target depth(int w, int h, int samples = 1, bool sampled = false) {
    Target t;
    t.w = w;
    t.h = h;
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = w;
    d.Height = h;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = sampled ? DXGI_FORMAT_R32_TYPELESS : DXGI_FORMAT_D32_FLOAT;
    d.SampleDesc.Count = samples;
    d.BindFlags = D3D11_BIND_DEPTH_STENCIL | (sampled ? D3D11_BIND_SHADER_RESOURCE : 0);
    if (FAILED(dev->CreateTexture2D(&d, nullptr, t.tex.out()))) { logLine("depth buffer failed"); return t; }
    D3D11_DEPTH_STENCIL_VIEW_DESC dv = {};
    dv.Format = DXGI_FORMAT_D32_FLOAT;
    dv.ViewDimension = samples > 1 ? D3D11_DSV_DIMENSION_TEXTURE2DMS : D3D11_DSV_DIMENSION_TEXTURE2D;
    dev->CreateDepthStencilView(t.tex, &dv, t.dsv.out());
    if (sampled) {
      D3D11_SHADER_RESOURCE_VIEW_DESC sv = {};
      sv.Format = DXGI_FORMAT_R32_FLOAT;
      sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
      sv.Texture2D.MipLevels = 1;
      dev->CreateShaderResourceView(t.tex, &sv, t.srv.out());
    }
    return t;
  }
  Com<ID3D11ShaderResourceView> texture(const void *pixels, int w, int h, DXGI_FORMAT f, int stride) {
    Com<ID3D11Texture2D> tex;
    Com<ID3D11ShaderResourceView> srv;
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = w;
    d.Height = h;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = f;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_IMMUTABLE;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA s = {pixels, (UINT)stride, 0};
    if (SUCCEEDED(dev->CreateTexture2D(&d, &s, tex.out()))) dev->CreateShaderResourceView(tex, nullptr, srv.out());
    return srv;
  }
  void viewport(int w, int h) {
    D3D11_VIEWPORT v = {0, 0, (float)w, (float)h, 0, 1};
    ctx->RSSetViewports(1, &v);
  }
  // Save what is on screen as a .bmp (used by the self-test).
  bool screenshot(const std::wstring &path) {
    D3D11_TEXTURE2D_DESC d;
    backTex->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    d.MiscFlags = 0;
    Com<ID3D11Texture2D> st;
    if (FAILED(dev->CreateTexture2D(&d, nullptr, st.out()))) return false;
    ctx->CopyResource(st, backTex);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) return false;
    int w = d.Width, h = d.Height, row = (w * 3 + 3) & ~3;
    std::string out(54 + (size_t)row * h, 0);
    auto put32 = [&](int at, uint32_t v) { memcpy(&out[at], &v, 4); };
    out[0] = 'B'; out[1] = 'M';
    put32(2, (uint32_t)out.size()); put32(10, 54); put32(14, 40); put32(18, w); put32(22, h);
    out[26] = 1; out[28] = 24;
    for (int y = 0; y < h; y++) {
      const uint8_t *src = (const uint8_t *)m.pData + (size_t)(h - 1 - y) * m.RowPitch;
      for (int x = 0; x < w; x++) {
        size_t o = 54 + (size_t)y * row + x * 3;
        out[o] = src[x * 4 + 2]; out[o + 1] = src[x * 4 + 1]; out[o + 2] = src[x * 4];
      }
    }
    ctx->Unmap(st, 0);
    return writeFile(path, out);
  }
};
