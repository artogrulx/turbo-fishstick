// Your choices, kept in %APPDATA%\Ridgeline Arena\settings.ini, and what kind of PC this is.
#pragma once
#include "gfx.hpp"
#include "online.hpp"
#include "render.hpp"

struct PcInfo {
  std::string cpu = "Unknown processor", gpu;
  unsigned cores = 1;
  uint64_t ramMB = 0, vramMB = 0;
  bool warp = false;
  void detect(const Gfx &g) {
    gpu = g.gpuName;
    vramMB = g.vramMB;
    warp = g.warp;
    cores = std::max(1u, std::thread::hardware_concurrency());
    MEMORYSTATUSEX m = {sizeof m};
    if (GlobalMemoryStatusEx(&m)) ramMB = m.ullTotalPhys / (1024 * 1024);
    wchar_t buf[128] = {0};
    DWORD sz = sizeof buf - 2;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString", RRF_RT_REG_SZ, nullptr, buf, &sz) == ERROR_SUCCESS) {
      cpu = narrowU(buf);
      while (!cpu.empty() && cpu.back() == ' ') cpu.pop_back();
    }
  }
  // Which preset suits this machine.
  int autoQuality() const {
    if (warp) return 0;
    if (vramMB >= 6000 && cores >= 8) return 3;
    if (vramMB >= 1500) return 2;
    // built-in graphics report little memory of their own, so go by the processor
    if (cores >= 8) return 2;
    return cores >= 4 ? 1 : 0;
  }
};

static const char *QUALITY_NAMES[4] = {"Low", "Medium", "High", "Ultra"};

static inline Quality qualityPreset(int level) {
  Quality q;
  if (level <= 0) {
    q.shadow = 1024; q.farShadow = false; q.pcf = 0; q.msaa = 1; q.bloom = false; q.grass = false; q.drawDist = 15000; q.heroCount = 3; q.midCount = 8;
  } else if (level == 1) {
    q.shadow = 2048; q.farShadow = true; q.pcf = 1; q.msaa = 2; q.bloom = true; q.grass = false; q.drawDist = 20000; q.heroCount = 6; q.midCount = 14;
  } else if (level == 2) {
    q.shadow = 2048; q.farShadow = true; q.pcf = 1; q.msaa = 4; q.bloom = true; q.grass = true; q.drawDist = 27000; q.heroCount = 8; q.midCount = 20;
  } else {
    q.shadow = 4096; q.farShadow = true; q.pcf = 2; q.msaa = 4; q.bloom = true; q.grass = true; q.drawDist = 45000; q.heroCount = 16; q.midCount = 34;
  }
  return q;
}

struct Settings {
  std::wstring name = L"RANGER", server = L"" RA_SERVER, room = L"";
  int look = -1;       // -1: not chosen yet
  int quality = -1;    // -1: pick for this PC
  int scale = 100;     // picture resolution, percent of the screen
  bool vsync = true, fullscreen = true, showFps = false;
  int fpsCap = 0, fov = 62, sens = 100, padSens = 100, gyro = 1;  // gyro: 0 off, 1 while aiming, 2 always
  bool invertY = false, assist = true, rumble = true, triggers = true, lights = true;
  int volume = 80, music = 50, bots = 60;

  static std::wstring path() { return dataDir() + L"\\settings.ini"; }
  void load() {
    std::string text;
    if (!readFile(path(), text)) return;
    size_t at = 0;
    while (at < text.size()) {
      size_t end = text.find('\n', at);
      if (end == std::string::npos) end = text.size();
      std::string line = text.substr(at, end - at);
      at = end + 1;
      size_t eq = line.find('=');
      if (eq == std::string::npos) continue;
      std::string k = line.substr(0, eq), v = line.substr(eq + 1);
      while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back();
      int n = atoi(v.c_str());
      if (k == "name") name = widen(v).substr(0, 16);
      else if (k == "server") server = widen(v);
      else if (k == "room") room = widen(v);
      else if (k == "look") look = clampv(n, -1, 2);
      else if (k == "quality") quality = clampv(n, -1, 3);
      else if (k == "scale") scale = clampv(n, 50, 150);
      else if (k == "vsync") vsync = n != 0;
      else if (k == "fullscreen") fullscreen = n != 0;
      else if (k == "showFps") showFps = n != 0;
      else if (k == "fpsCap") fpsCap = clampv(n, 0, 500);
      else if (k == "fov") fov = clampv(n, 60, 100);
      else if (k == "sens") sens = clampv(n, 20, 300);
      else if (k == "padSens") padSens = clampv(n, 20, 300);
      else if (k == "gyro") gyro = clampv(n, 0, 2);
      else if (k == "invertY") invertY = n != 0;
      else if (k == "assist") assist = n != 0;
      else if (k == "rumble") rumble = n != 0;
      else if (k == "triggers") triggers = n != 0;
      else if (k == "lights") lights = n != 0;
      else if (k == "volume") volume = clampv(n, 0, 100);
      else if (k == "music") music = clampv(n, 0, 100);
      else if (k == "bots") bots = clampv(n, 5, 60);
    }
  }
  void save() const {
    std::string s;
    s += "name=" + narrowU(name) + "\nserver=" + narrowU(server) + "\nroom=" + narrowU(room) + "\n";
    s += fmt("look=%d\nquality=%d\nscale=%d\nvsync=%d\nfullscreen=%d\nshowFps=%d\nfpsCap=%d\nfov=%d\n", look, quality, scale, vsync, fullscreen, showFps, fpsCap, fov);
    s += fmt("sens=%d\npadSens=%d\ngyro=%d\ninvertY=%d\nassist=%d\nrumble=%d\ntriggers=%d\nlights=%d\nvolume=%d\nmusic=%d\nbots=%d\n", sens, padSens, gyro, invertY, assist, rumble,
             triggers, lights, volume, music, bots);
    writeFile(path(), s);
  }
};
