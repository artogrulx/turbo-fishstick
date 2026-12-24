// Ridgeline Arena for Windows: small shared helpers.
#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <objbase.h>
#include <bcrypt.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <hidsdi.h>
#include <mmsystem.h>
#include <setupapi.h>
#include <winhttp.h>
#include <xinput.h>
// windows.h still defines these from the 16-bit days; the game uses them as ordinary names.
#undef near
#undef far

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifndef RA_VERSION  // overridden only to test updating from an older version
#define RA_VERSION "3.25.0"
#define RA_VERSION_W L"3.25.0"
#endif

static const double PI = 3.14159265358979323846;
template <class T> static inline T clampv(T v, T a, T b) { return v < a ? a : (v > b ? b : v); }
static inline double jsRound(double v) { return std::floor(v + 0.5); }
static inline double hypot2(double x, double y) { return std::sqrt(x * x + y * y); }

// The same random generator as the web game and the server, so both build the same island from a seed.
struct Mulberry {
  uint32_t a;
  explicit Mulberry(uint32_t seed) : a(seed) {}
  double next() {
    a += 0x6D2B79F5u;
    uint32_t t = (a ^ (a >> 15)) * (1u | a);
    t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
    return (double)(uint32_t)(t ^ (t >> 14)) / 4294967296.0;
  }
  double range(double lo, double hi) { return lo + next() * (hi - lo); }
};

// Everyday randomness (bots, spread, loot).
static inline double frand() {
  static thread_local Mulberry r((uint32_t)GetTickCount64() ^ (uint32_t)GetCurrentThreadId() * 2654435761u);
  return r.next();
}
static inline double frand(double a, double b) { return a + frand() * (b - a); }

static inline double nowMs() {
  static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }();
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}

static inline std::wstring widen(const std::string &s) {
  if (s.empty()) return L"";
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
  return w;
}
static inline std::string narrowU(const std::wstring &w) {
  if (w.empty()) return "";
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
  std::string s(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
  return s;
}
static inline std::string fmt(const char *f, ...) {
  char b[512];
  va_list v;
  va_start(v, f);
  vsnprintf(b, sizeof b, f, v);
  va_end(v);
  return b;
}
static inline std::wstring exePath() {
  wchar_t p[MAX_PATH * 4];
  DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH * 4);
  return std::wstring(p, n);
}
static inline std::wstring dirOf(const std::wstring &p) {
  size_t i = p.find_last_of(L"\\/");
  return i == std::wstring::npos ? L"." : p.substr(0, i);
}
static inline std::wstring knownFolder(REFKNOWNFOLDERID id) {
  PWSTR p = nullptr;
  std::wstring out;
  if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_CREATE, nullptr, &p))) out = p;
  if (p) CoTaskMemFree(p);
  return out;
}
// Settings and logs live in the user's own app-data folder, so updates never touch them.
static inline std::wstring dataDir() {
  std::wstring d = knownFolder(FOLDERID_RoamingAppData) + L"\\Ridgeline Arena";
  CreateDirectoryW(d.c_str(), nullptr);
  return d;
}
static inline void logLine(const std::string &s) {
  static std::mutex m;
  std::lock_guard<std::mutex> g(m);
  static bool first = true;
  std::wstring p = dataDir() + L"\\log.txt";
  FILE *f = _wfopen(p.c_str(), first ? L"w" : L"a");
  first = false;
  if (!f) return;
  fprintf(f, "%9.0f  %s\n", nowMs(), s.c_str());
  fclose(f);
}
static inline bool readFile(const std::wstring &p, std::string &out) {
  FILE *f = _wfopen(p.c_str(), L"rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  out.resize(n > 0 ? n : 0);
  size_t got = out.empty() ? 0 : fread(&out[0], 1, out.size(), f);
  fclose(f);
  return got == out.size();
}
static inline bool writeFile(const std::wstring &p, const std::string &data) {
  FILE *f = _wfopen(p.c_str(), L"wb");
  if (!f) return false;
  bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
  return fclose(f) == 0 && ok;
}
static inline uint32_t crc32of(const uint8_t *p, size_t n, uint32_t seed = 0xFFFFFFFFu) {
  uint32_t c = seed;
  for (size_t i = 0; i < n; i++) {
    c ^= p[i];
    for (int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
  }
  return c;
}
