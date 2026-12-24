// Updates itself the way Chrome does: checks quietly, downloads in the background, verifies the file,
// swaps it in while you play, and the new version runs next time you start.
#pragma once
#include "net.hpp"

#ifndef RA_FEED
#define RA_FEED L"https://api.github.com/repos/artogrulx/turbo-fishstick/releases?per_page=15"
#define RA_ASSET_PREFIX "https://github.com/artogrulx/turbo-fishstick/releases/download/"
#else
#define RA_ASSET_PREFIX "http://127.0.0.1:"
#endif
#define RA_UNINSTALL_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RidgelineArena"

static inline std::string sha256File(const std::wstring &path) {
  std::string out;
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_HASH_HANDLE h = nullptr;
  FILE *f = _wfopen(path.c_str(), L"rb");
  if (!f) return out;
  if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 && BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
    std::vector<uint8_t> buf(65536);
    size_t n;
    while ((n = fread(buf.data(), 1, buf.size(), f)) > 0) BCryptHashData(h, buf.data(), (ULONG)n, 0);
    uint8_t d[32];
    if (BCryptFinishHash(h, d, 32, 0) == 0)
      for (uint8_t b : d) out += fmt("%02x", b);
  }
  if (h) BCryptDestroyHash(h);
  if (alg) BCryptCloseAlgorithmProvider(alg, 0);
  fclose(f);
  return out;
}

static inline bool parseVersion(const std::string &s, int v[3]) {
  const char *p = s.c_str();
  if (*p == 'v' || *p == 'V') p++;
  return sscanf(p, "%d.%d.%d", &v[0], &v[1], &v[2]) == 3;
}
static inline bool newerVersion(const std::string &a, const std::string &b) {
  int x[3], y[3];
  if (!parseVersion(a, x) || !parseVersion(b, y)) return false;
  for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i];
  return false;
}

// The version the installed copy on disk has, recorded for Windows' "Installed apps" list.
static inline std::wstring installedDir() {
  wchar_t buf[MAX_PATH * 2] = {0};
  DWORD sz = sizeof buf - 2;
  if (RegGetValueW(HKEY_CURRENT_USER, RA_UNINSTALL_KEY, L"InstallLocation", RRF_RT_REG_SZ, nullptr, buf, &sz) != ERROR_SUCCESS) return L"";
  return buf;
}

struct Updater {
  enum State { IDLE, CHECKING, CURRENT, DOWNLOADING, READY, FAILED };
  std::atomic<int> state{IDLE};
  std::atomic<int> percent{0};
  std::atomic<bool> stop{false};
  std::mutex m;
  std::string version;  // the newer version, once found
  std::thread th;
  HANDLE wake = nullptr;

  static std::wstring oldPath() { return exePath() + L".old"; }
  static std::wstring newPath() { return exePath() + L".update"; }

  void start() {
    DeleteFileW(oldPath().c_str());  // left over from the last update
    DeleteFileW(newPath().c_str());
    wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    th = std::thread([this] {
      while (!stop) {
        check();
        // look again in three hours while the game stays open
        WaitForSingleObject(wake, 3 * 60 * 60 * 1000);
      }
    });
  }
  void checkNow() { if (wake) SetEvent(wake); }
  void shutdown() {
    stop = true;
    if (wake) SetEvent(wake);
    if (th.joinable()) th.detach();  // a slow download must not hold up closing the game
  }
  std::string newVersion() {
    std::lock_guard<std::mutex> g(m);
    return version;
  }

  void check() {
    if (state == READY) return;
    state = CHECKING;
    std::string body;
    Json list;
    if (!httpGetText(RA_FEED, body) || !Json::parse(body, list) || list.type != Json::ARR) { state = FAILED; return; }
    std::string best = RA_VERSION, url, digest;
    double size = 0;
    for (const Json &rel : list.a) {
      if (rel["draft"].yes() || rel["prerelease"].yes()) continue;
      const std::string &tag = rel["tag_name"].str();
      if (!newerVersion(tag, best)) continue;
      for (const Json &as : rel["assets"].a)
        if (as["name"].str() == "RidgelineArena.exe") {
          best = tag[0] == 'v' ? tag.substr(1) : tag;
          url = as["browser_download_url"].str();
          digest = as["digest"].str();
          size = as["size"].num();
        }
    }
    if (url.empty()) { state = CURRENT; return; }
    // only ever take files from this game's own releases, and only if their fingerprint can be checked
    if (url.rfind(RA_ASSET_PREFIX, 0) != 0 || digest.rfind("sha256:", 0) != 0 || size < 10000) {
      logLine("update skipped: unexpected address or missing fingerprint");
      state = FAILED;
      return;
    }
    {
      std::lock_guard<std::mutex> g(m);
      version = best;
    }
    state = DOWNLOADING;
    percent = 0;
    FILE *f = _wfopen(newPath().c_str(), L"wb");
    if (!f) { logLine("update: this folder is read-only"); state = FAILED; return; }
    uint64_t got = 0;
    bool ok = httpGet(widen(url), [&](const char *p, DWORD n, uint64_t) {
      got += n;
      percent = (int)std::min(100.0, got * 100.0 / size);
      return !stop && fwrite(p, 1, n, f) == n;
    }, 60000);
    ok = fclose(f) == 0 && ok;
    if (!ok || (double)got != size || sha256File(newPath()) != digest.substr(7)) {
      DeleteFileW(newPath().c_str());
      logLine("update download failed its check");
      state = FAILED;
      return;
    }
    state = apply(best) ? READY : FAILED;
  }
  // A running program cannot be overwritten on Windows, but it can be renamed.
  static bool apply(const std::string &ver) {
    std::wstring me = exePath(), old = oldPath(), fresh = newPath();
    DeleteFileW(old.c_str());
    if (!MoveFileExW(me.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) { logLine(fmt("update: rename failed %lu", GetLastError())); return false; }
    if (!MoveFileExW(fresh.c_str(), me.c_str(), MOVEFILE_REPLACE_EXISTING)) {
      logLine(fmt("update: swap failed %lu", GetLastError()));
      MoveFileExW(old.c_str(), me.c_str(), MOVEFILE_REPLACE_EXISTING);
      return false;
    }
    if (!_wcsicmp(installedDir().c_str(), dirOf(me).c_str())) {
      HKEY k;
      if (RegOpenKeyExW(HKEY_CURRENT_USER, RA_UNINSTALL_KEY, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        std::wstring w = widen(ver);
        RegSetValueExW(k, L"DisplayVersion", 0, REG_SZ, (const BYTE *)w.c_str(), (DWORD)((w.size() + 1) * 2));
        RegCloseKey(k);
      }
    }
    logLine("updated to " + ver);
    return true;
  }
  // Start the new version and let this one close.
  static bool relaunch(const std::wstring &args = L"") {
    std::wstring me = exePath(), cmd = L"\"" + me + L"\" " + args;
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(me.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, dirOf(me).c_str(), &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
  }
};
