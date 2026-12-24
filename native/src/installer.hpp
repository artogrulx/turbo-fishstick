// Setup and uninstall: asks where to put the game, copies it there, makes shortcuts and tells Windows about it.
// It only ever removes the files it created itself.
#pragma once
#include "app.hpp"
#include "menus.hpp"

#define RA_EXE_NAME L"RidgelineArena.exe"
#define RA_RUNNING_MUTEX L"Local\\RidgelineArenaRunning"

namespace setupio {

static inline uint64_t fileSize(const std::wstring &p) {
  WIN32_FILE_ATTRIBUTE_DATA d;
  if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) return 0;
  return ((uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow;
}
static inline bool exists(const std::wstring &p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static inline std::wstring trimPath(std::wstring p) {
  while (!p.empty() && (p.back() == L' ' || p.back() == L'\\' || p.back() == L'/')) p.pop_back();
  while (!p.empty() && (p.front() == L' ' || p.front() == L'"')) p.erase(p.begin());
  while (!p.empty() && p.back() == L'"') p.pop_back();
  return p;
}
static inline bool absolutePath(const std::wstring &p) {
  return (p.size() > 3 && iswalpha(p[0]) && p[1] == L':' && (p[2] == L'\\' || p[2] == L'/')) || (p.size() > 4 && p[0] == L'\\' && p[1] == L'\\');
}
static inline std::wstring defaultDir() { return knownFolder(FOLDERID_LocalAppData) + L"\\Programs\\Ridgeline Arena"; }
static inline uint64_t freeBytes(std::wstring p) {
  while (p.size() > 3 && !exists(p)) p = dirOf(p);
  if (p.size() == 2 && p[1] == L':') p += L"\\";
  ULARGE_INTEGER avail;
  return GetDiskFreeSpaceExW(p.c_str(), &avail, nullptr, nullptr) ? avail.QuadPart : 0;
}
static inline std::wstring desktopLink() { return knownFolder(FOLDERID_Desktop) + L"\\Ridgeline Arena.lnk"; }
static inline std::wstring startLink() { return knownFolder(FOLDERID_Programs) + L"\\Ridgeline Arena.lnk"; }
static inline bool makeShortcut(const std::wstring &link, const std::wstring &target) {
  IShellLinkW *sl = nullptr;
  IPersistFile *pf = nullptr;
  bool ok = false;
  if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void **)&sl))) {
    sl->SetPath(target.c_str());
    sl->SetWorkingDirectory(dirOf(target).c_str());
    sl->SetDescription(L"Ridgeline Arena");
    sl->SetIconLocation(target.c_str(), 0);
    if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void **)&pf))) {
      ok = SUCCEEDED(pf->Save(link.c_str(), TRUE));
      pf->Release();
    }
    sl->Release();
  }
  return ok;
}
static inline bool regText(HKEY k, const wchar_t *name, const std::wstring &v) {
  return RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)v.c_str(), (DWORD)((v.size() + 1) * 2)) == ERROR_SUCCESS;
}
static inline void regNumber(HKEY k, const wchar_t *name, DWORD v) { RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE *)&v, 4); }
static inline bool gameRunning() {
  HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, RA_RUNNING_MUTEX);
  if (m) CloseHandle(m);
  return m != nullptr;
}

struct Plan {
  std::wstring dir;
  bool desktop = true, startMenu = true;
};

// The whole installation. Progress runs from 0 to 100; returns an empty string when it worked.
static inline std::string install(const Plan &plan, std::atomic<int> *progress, std::atomic<int> *step) {
  auto at = [&](int s, int p) { if (step) *step = s; if (progress) *progress = p; };
  const std::wstring target = plan.dir + L"\\" RA_EXE_NAME, temp = target + L".new", self = exePath();
  at(0, 2);
  int made = SHCreateDirectoryExW(nullptr, plan.dir.c_str(), nullptr);
  if (made != ERROR_SUCCESS && made != ERROR_ALREADY_EXISTS && made != ERROR_FILE_EXISTS) return "That folder could not be created. Choose another one.";
  at(1, 10);
  if (_wcsicmp(self.c_str(), target.c_str())) {
    FILE *in = _wfopen(self.c_str(), L"rb"), *out = in ? _wfopen(temp.c_str(), L"wb") : nullptr;
    if (!in || !out) {
      if (in) fclose(in);
      return "Windows does not allow writing in that folder. Choose another one, such as the suggested one.";
    }
    uint64_t total = std::max<uint64_t>(1, fileSize(self)), done = 0;
    std::vector<char> buf(32768);
    size_t n;
    bool ok = true;
    while (ok && (n = fread(buf.data(), 1, buf.size(), in)) > 0) {
      ok = fwrite(buf.data(), 1, n, out) == n;
      done += n;
      at(1, 10 + (int)(done * 60 / total));
    }
    fclose(in);
    ok = fclose(out) == 0 && ok && done == total;
    if (!ok) { DeleteFileW(temp.c_str()); return "The disk is full or the copy failed. Free some space and try again."; }
    // a copy that is running cannot be overwritten, but it can be moved aside
    if (exists(target)) {
      DeleteFileW((target + L".old").c_str());
      MoveFileExW(target.c_str(), (target + L".old").c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    if (!MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(temp.c_str()); return "The old version is in use. Close the game and try again."; }
    DeleteFileW((target + L".old").c_str());
  }
  at(2, 74);
  if (plan.desktop) makeShortcut(desktopLink(), target);
  if (plan.startMenu) makeShortcut(startLink(), target);
  at(3, 86);
  HKEY k;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, RA_UNINSTALL_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return "Windows would not record the installation.";
  regText(k, L"DisplayName", L"Ridgeline Arena");
  regText(k, L"DisplayVersion", RA_VERSION_W);
  regText(k, L"Publisher", L"Ridgeline");
  regText(k, L"InstallLocation", plan.dir);
  regText(k, L"DisplayIcon", target);
  regText(k, L"UninstallString", L"\"" + target + L"\" --uninstall");
  regNumber(k, L"EstimatedSize", (DWORD)(fileSize(target) / 1024));
  regNumber(k, L"NoModify", 1);
  regNumber(k, L"NoRepair", 1);
  RegCloseKey(k);
  at(4, 100);
  return "";
}

// Remove only what setup and the game made. The folder goes only if it is then empty.
static inline std::string remove(const std::wstring &dir, bool settings, std::atomic<int> *progress) {
  auto at = [&](int p) { if (progress) *progress = p; };
  if (!absolutePath(dir)) return "The installation folder is unknown.";
  const std::wstring exe = dir + L"\\" RA_EXE_NAME;
  at(10);
  if (exists(exe) && !DeleteFileW(exe.c_str())) {
    // the copy that started the uninstaller may still be closing
    bool gone = false;
    for (int i = 0; i < 40 && !gone; i++) { Sleep(100); gone = DeleteFileW(exe.c_str()) != 0; }
    if (!gone) return "Close Ridgeline Arena first, then try again.";
  }
  DeleteFileW((exe + L".old").c_str());
  DeleteFileW((exe + L".update").c_str());
  DeleteFileW((exe + L".new").c_str());
  at(45);
  DeleteFileW(desktopLink().c_str());
  DeleteFileW(startLink().c_str());
  at(65);
  RegDeleteKeyW(HKEY_CURRENT_USER, RA_UNINSTALL_KEY);
  at(80);
  if (settings) {
    std::wstring d = dataDir();
    DeleteFileW((d + L"\\settings.ini").c_str());
    DeleteFileW((d + L"\\log.txt").c_str());
    RemoveDirectoryW(d.c_str());
  }
  RemoveDirectoryW(dir.c_str());  // fails harmlessly if you put anything else in there
  at(100);
  return "";
}

static inline bool launch(const std::wstring &exe, const std::wstring &args) {
  std::wstring cmd = L"\"" + exe + L"\" " + args;
  STARTUPINFOW si = {sizeof si};
  PROCESS_INFORMATION pi = {};
  if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, dirOf(exe).c_str(), &si, &pi)) return false;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}
}  // namespace setupio

struct Installer {
  enum Page { P_WELCOME, P_WHERE, P_WORKING, P_DONE, P_REMOVE, P_REMOVING, P_REMOVED };
  Window win;
  Gfx gfx;
  UI ui;
  Renderer ren;
  Game game;
  PcInfo pc;
  Args args;
  int page = P_WELCOME;
  std::wstring dir, existing;
  std::string error;
  bool desktop = true, startMenu = true, launchAfter = true, wipe = false, quit = false;
  std::thread worker, scene;
  std::atomic<int> progress{0}, step{0};
  std::atomic<bool> done{false}, sceneReady{false};
  std::string result;
  double shown = 0, workStart = 0, frameNow = 0;
  float dpi = 1;

  void startInstall() {
    dir = setupio::trimPath(dir);
    if (!setupio::absolutePath(dir)) { error = "Type a full folder path, such as C:\\Games\\Ridgeline Arena."; return; }
    if (setupio::freeBytes(dir) < setupio::fileSize(exePath()) + (20u << 20)) { error = "There is not enough free space on that drive."; return; }
    error.clear();
    page = P_WORKING;
    ui.resetFocus(0);
    done = false;
    progress = 0;
    step = 0;
    shown = 0;
    workStart = nowMs();
    setupio::Plan plan{dir, desktop, startMenu};
    if (worker.joinable()) worker.join();
    worker = std::thread([this, plan] {
      CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
      result = setupio::install(plan, &progress, &step);
      CoUninitialize();
      done = true;
    });
  }
  void startRemove() {
    if (setupio::gameRunning()) { error = "Ridgeline Arena is running. Close it first."; return; }
    error.clear();
    page = P_REMOVING;
    ui.resetFocus(0);
    done = false;
    progress = 0;
    shown = 0;
    workStart = nowMs();
    std::wstring d = existing;
    bool w = wipe;
    if (worker.joinable()) worker.join();
    worker = std::thread([this, d, w] {
      result = setupio::remove(d, w, &progress);
      done = true;
    });
  }
  void browse() {
    IFileOpenDialog *d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, (void **)&d))) return;
    DWORD opts = 0;
    d->GetOptions(&opts);
    d->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    d->SetTitle(L"Choose where to install Ridgeline Arena");
    if (SUCCEEDED(d->Show(win.hwnd))) {
      IShellItem *item = nullptr;
      if (SUCCEEDED(d->GetResult(&item))) {
        PWSTR p = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
          std::wstring s = setupio::trimPath(p);
          CoTaskMemFree(p);
          // keep the game in a folder of its own
          const std::wstring name = L"Ridgeline Arena";
          if (s.size() < name.size() || _wcsicmp(s.c_str() + s.size() - name.size(), name.c_str())) s += L"\\" + name;
          dir = s;
          error.clear();
        }
        item->Release();
      }
    }
    d->Release();
    win.release();
  }

  // ---------- drawing ----------
  static constexpr float SIDE = 360;
  void titleBar() {
    float W = ui.W;
    ui.text(SIDE + 24, 13, page >= P_REMOVE ? "Ridgeline Arena Uninstall" : "Ridgeline Arena Setup", 18, col(150, 166, 206));
    bool hoverClose = ui.hover(W - 46, 0, 46, 40), hoverMin = ui.hover(W - 92, 0, 46, 40);
    if (hoverClose) ui.rect(W - 46, 0, 46, 40, rgbc(0xd23b3b));
    if (hoverMin) ui.rect(W - 92, 0, 46, 40, col(255, 255, 255, 28));
    ui.line(W - 29, 14, W - 17, 26, 1.6f, rgbc(0xffffff));
    ui.line(W - 17, 14, W - 29, 26, 1.6f, rgbc(0xffffff));
    ui.line(W - 75, 20, W - 63, 20, 1.6f, rgbc(0xffffff));
    bool busy = (page == P_WORKING || page == P_REMOVING) && !done;
    if (ui.in.pressed && hoverClose && !busy) quit = true;
    if (ui.in.pressed && hoverMin) ShowWindow(win.hwnd, SW_MINIMIZE);
  }
  void leftPanel() {
    float H = ui.H;
    if (!sceneReady) drawNightArt(ui, 0, 0, SIDE, H, frameNow / 1000);
    ui.gradV(0, 0, SIDE, 190, col(5, 8, 22, 225), col(5, 8, 22, 0));
    ui.gradV(0, H - 120, SIDE, 120, col(5, 8, 22, 0), col(5, 8, 22, 230));
    ui.text(SIDE / 2, 34, "RIDGELINE", 56, rgbc(0xffffff), 1, 3, true);
    ui.text(SIDE / 2, 98, "A R E N A", 24, rgbc(0xffc424), 1, 4, true);
    ui.text(SIDE / 2, H - 46, "Version " RA_VERSION, 17, col(180, 196, 232), 1, 0, true);
  }
  void heading(const std::string &t, const std::string &sub) {
    ui.text(SIDE + 40, 62, t, 34, rgbc(0xffffff));
    ui.text(SIDE + 40, 110, sub, 18, col(164, 180, 218));
  }
  void progressBar(float y, double v) {
    float x = SIDE + 40, w = ui.W - SIDE - 80;
    ui.round(x, y, w, 14, 7, col(255, 255, 255, 28));
    float f = (float)(w * clampv(v, 0.0, 1.0));
    if (f > 14) {
      ui.round(x, y, f, 14, 7, rgbc(0x3b82ff));
      float g = (float)std::fmod(frameNow * .25, (double)f);
      ui.gradH(x + std::max(7.f, g - 60), y, std::min(60.f, std::max(0.f, g - 7)), 14, col(255, 255, 255, 0), col(255, 255, 255, 110));
    }
  }
  void checkLine(float y, const std::string &text, int state) {  // 0 waiting, 1 working, 2 done
    float x = SIDE + 52;
    if (state == 2) {
      ui.circle(x, y + 11, 10, rgbc(0x2fbf71), 20);
      ui.line(x - 5, y + 11, x - 1.5f, y + 15, 2.4f, rgbc(0xffffff));
      ui.line(x - 1.5f, y + 15, x + 5, y + 7, 2.4f, rgbc(0xffffff));
    } else if (state == 1) {
      float a = (float)(frameNow / 140);
      ui.arc(x, y + 11, 7.5f, 10, a, a + 4.4f, rgbc(0x3b82ff), rgbc(0x8fd0ff), 24);
    } else
      ui.ring(x, y + 11, 8.5f, 2, col(110, 126, 170), 20);
    ui.text(x + 24, y, text, 18, state ? col(232, 240, 255) : col(130, 146, 190));
  }

  void drawPage(double dt) {
    float W = ui.W, H = ui.H, x = SIDE + 40, right = W - 40, by = H - 80;
    ui.gradV(SIDE, 0, W - SIDE, H, rgbc(0x141d3a), rgbc(0x0a0f22));
    ui.rect(SIDE, 0, 2, H, col(120, 150, 255, 110));
    leftPanel();
    titleBar();

    if (page == P_WELCOME) {
      bool update = !existing.empty();
      heading(update ? "Update or repair" : "Install Ridgeline Arena", update ? "The game is already on this computer." : "A 3D island battle for your PC.");
      static const char *WHAT[4] = {"Uses your graphics card and every processor core", "Solo against 60 bots, or online with friends",
                                    "Mouse and keyboard, Xbox pads and PS5 DualSense", "Updates itself in the background"};
      for (int i = 0; i < 4; i++) {
        float y = 168 + i * 42.f;
        ui.circle(x + 8, y + 12, 5, rgbc(0xffc424), 14);
        ui.text(x + 26, y, WHAT[i], 18, col(222, 232, 255));
      }
      ui.round(x, 356, right - x, 84, 10, col(255, 255, 255, 14));
      ui.text(x + 18, 368, "Your graphics card", 16, col(150, 166, 206));
      ui.text(x + 18, 392, pc.gpu.substr(0, 52), 21, rgbc(0xffffff));
      if (update) {
        ui.text(x, 452, "Installed in " + narrowU(existing).substr(0, 58), 16, col(150, 166, 206));
        if (ui.button(right - 190, by, 190, 52, "UPDATE", 1)) { dir = existing; startInstall(); }
        if (ui.button(x, by, 210, 52, "UNINSTALL", 2)) { page = P_REMOVE; ui.resetFocus(0); }
        if (ui.button(right - 390, by, 186, 52, "CHANGE FOLDER")) { page = P_WHERE; ui.resetFocus(0); }
      } else {
        if (ui.button(right - 190, by, 190, 52, "NEXT", 1)) { page = P_WHERE; ui.resetFocus(0); }
        if (ui.button(right - 390, by, 186, 52, "CANCEL")) quit = true;
      }
    } else if (page == P_WHERE) {
      heading("Choose where to install", "The game, and its updates, will live in this folder.");
      ui.textField(x, 178, right - x - 150, 48, "INSTALL FOLDER", dir, 220);
      if (ui.button(right - 136, 178, 136, 48, "BROWSE...")) browse();
      uint64_t need = setupio::fileSize(exePath()), free_ = setupio::freeBytes(setupio::trimPath(dir));
      ui.text(x, 242, fmt("Space needed: %.1f MB", need / 1048576.0), 17, col(164, 180, 218));
      ui.text(right, 242, free_ ? fmt("Free on this drive: %.1f GB", free_ / 1073741824.0) : std::string("Drive not found"), 17, col(164, 180, 218), 2);
      ui.checkbox(x, 290, 340, 40, "Put a shortcut on the desktop", desktop, col(228, 236, 255));
      ui.checkbox(x, 336, 340, 40, "Add it to the Start menu", startMenu, col(228, 236, 255));
      ui.checkbox(x, 382, 340, 40, "Start the game when setup finishes", launchAfter, col(228, 236, 255));
      if (!error.empty()) ui.text(x, 442, error, 17, rgbc(0xff8a7a));
      if (ui.button(right - 190, by, 190, 52, "INSTALL", 1)) startInstall();
      if (ui.button(right - 390, by, 186, 52, "BACK")) { page = P_WELCOME; error.clear(); ui.resetFocus(0); }
    } else if (page == P_WORKING) {
      heading("Installing...", narrowU(dir).substr(0, 60));
      // follow the real progress, gently enough to be readable
      double target = progress / 100.0;
      shown = std::min(target, shown + dt * .8);
      progressBar(168, shown);
      ui.text(right, 192, fmt("%d%%", (int)std::lround(shown * 100)), 22, rgbc(0xffffff), 2);
      static const char *STEPS[4] = {"Making the folder", "Copying the game", "Creating shortcuts", "Telling Windows about it"};
      int at = shown >= 1 ? 4 : shown >= .86 ? 3 : shown >= .74 ? 2 : shown >= .1 ? 1 : 0;
      for (int i = 0; i < 4; i++) checkLine(240 + i * 40.f, STEPS[i], i < at ? 2 : i == at ? 1 : 0);
      if (done && !result.empty()) { error = result; page = P_WHERE; ui.resetFocus(0); }
      else if (done && shown >= 1) { page = P_DONE; existing = dir; ui.resetFocus(0); }
    } else if (page == P_DONE) {
      float cx = (SIDE + W) / 2;
      ui.circle(cx, 168, 56, col(47, 191, 113, 60), 48);
      ui.circle(cx, 168, 44, rgbc(0x2fbf71), 48);
      ui.line(cx - 21, 169, cx - 6, 185, 7, rgbc(0xffffff));
      ui.line(cx - 6, 185, cx + 22, 151, 7, rgbc(0xffffff));
      ui.text(cx, 248, "Ready to play", 34, rgbc(0xffffff), 1);
      ui.text(cx, 298, "Ridgeline Arena is installed. It keeps itself up to date.", 18, col(164, 180, 218), 1);
      ui.text(cx, 328, narrowU(dir).substr(0, 66), 16, col(130, 146, 190), 1);
      if (ui.button(right - 220, by, 220, 52, "PLAY NOW", 1)) {
        setupio::launch(dir + L"\\" RA_EXE_NAME, L"--play");
        quit = true;
      }
      if (ui.button(right - 420, by, 186, 52, "CLOSE")) quit = true;
    } else if (page == P_REMOVE) {
      heading("Remove Ridgeline Arena?", "This takes the game off this computer.");
      ui.text(x, 172, "Folder", 16, col(150, 166, 206));
      ui.text(x, 196, narrowU(existing).substr(0, 64), 19, rgbc(0xffffff));
      ui.checkbox(x, 252, 420, 40, "Also delete my settings", wipe, col(228, 236, 255));
      if (!error.empty()) ui.text(x, 320, error, 17, rgbc(0xff8a7a));
      if (ui.button(right - 190, by, 190, 52, "REMOVE", 2)) startRemove();
      if (ui.button(right - 390, by, 186, 52, "CANCEL")) quit = true;
    } else if (page == P_REMOVING) {
      heading("Removing...", narrowU(existing).substr(0, 60));
      shown = std::min(progress / 100.0, shown + dt * 1.1);
      progressBar(168, shown);
      if (done && !result.empty()) { error = result; page = P_REMOVE; ui.resetFocus(0); }
      else if (done && shown >= 1) { page = P_REMOVED; ui.resetFocus(0); }
    } else {
      heading("Removed", "Ridgeline Arena is no longer on this computer.");
      if (ui.button(right - 190, by, 190, 52, "CLOSE", 1)) quit = true;
    }
  }

  Cam camera() {
    Actor &me = game.me;
    return {me.x - 290, me.y, 80, .327, game.aimRow()};  // turned so the fighter stands in the left panel
  }

  // uninstallDir is empty for setup
  int run(const Args &a, const std::wstring &uninstallDir) {
    args = a;
    HDC screen = GetDC(nullptr);
    dpi = GetDeviceCaps(screen, LOGPIXELSY) / 96.f;
    ReleaseDC(nullptr, screen);
    if (dpi < 1) dpi = 1;
    bool hidden = !args.screenshot.empty();
    int w = (int)(960 * dpi), h = (int)(600 * dpi);
    if (!win.create(uninstallDir.empty() ? L"Ridgeline Arena Setup" : L"Ridgeline Arena Uninstall", w, h, WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU, !hidden)) return 1;
    win.dragTop = (int)(40 * dpi);
    win.dragRightGap = (int)(92 * dpi);
    if (!gfx.init(win.hwnd) || !ui.init(&gfx)) {
      MessageBoxW(nullptr, L"DirectX 11 could not start on this computer.", L"Ridgeline Arena Setup", MB_ICONERROR);
      return 1;
    }
    ui.fixedScale = dpi;
    pc.detect(gfx);
    existing = installedDir();
    if (!existing.empty() && !setupio::exists(existing + L"\\" RA_EXE_NAME)) existing.clear();
    dir = existing.empty() ? setupio::defaultDir() : existing;
    if (!uninstallDir.empty()) {
      existing = uninstallDir;
      page = P_REMOVE;
    }
    if (args.scene == L"setup2") page = P_WHERE;
    if (args.scene == L"setup4") page = P_DONE;
    if (args.scene == L"uninstall") { page = P_REMOVE; existing = dir; }
    ren.q = qualityPreset(1);
    ren.q.msaa = 4;
    // the live 3D picture on the left is built in the background
    scene = std::thread([this] {
      if (!ren.init(&gfx)) return;
      game.startHome(soloIsland(20261223u));
      game.myLook = (int)(GetTickCount64() % 2);
      ren.buildStatic(game);
      sceneReady = true;
    });
    double last = nowMs();
    int frames = 0, sceneFrames = 0;
    while (!quit && !win.quit) {
      double t = nowMs(), dt = clampv((t - last) / 1000, 0.0, .05);
      if (hidden) dt = 1.0 / 60;
      last = t;
      frameNow = t;
      win.pump();
      if (win.closeAsked && !((page == P_WORKING || page == P_REMOVING) && !done)) break;
      if (win.minimized) { Sleep(50); win.endFrame(); continue; }
      if (win.resized) { gfx.resize(win.cw, win.ch); win.resized = false; }
      if (sceneReady) {
        game.viewH = 225;
        game.viewW = 225.0 * gfx.width / gfx.height;
        game.clock += dt * 1000;
        game.events.clear();
        ren.render(game, camera(), Controls(), t, dt);
        sceneFrames++;
      } else {
        float dark[4] = {.02f, .03f, .06f, 1};
        gfx.ctx->ClearRenderTargetView(gfx.backRtv, dark);
      }
      UiInput in;
      in.mx = win.mx; in.my = win.my; in.pressed = win.lpressed; in.down = win.lmb;
      in.typed = win.typed; in.backspace = win.backspace;
      if (win.paste) in.typed += win.clipboard();
      if (win.hit[VK_UP]) in.navY = -1;
      if (win.hit[VK_DOWN] || win.hit[VK_TAB]) in.navY = 1;
      in.accept = win.hit[VK_RETURN];
      if (win.hit[VK_ESCAPE] && (page == P_WELCOME || page == P_REMOVE)) quit = true;
      ui.begin(in);
      drawPage(dt);
      ui.end();
      win.endFrame();
      frames++;
      if (hidden) {
        if (frames >= args.frames && sceneFrames > 3) { gfx.screenshot(args.screenshot); break; }
        if (frames > 4000) { gfx.screenshot(args.screenshot); break; }
        Sleep(2);
      } else {
        gfx.present(true);
        if (!win.focused) Sleep(20);
      }
    }
    if (scene.joinable()) scene.join();
    if (worker.joinable()) worker.join();
    return 0;
  }
};
