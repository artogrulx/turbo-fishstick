// Ridgeline Arena for Windows. One program: started as ...Setup.exe it installs, otherwise it is the game.
#include "app.hpp"
#include "hud.hpp"
#include "installer.hpp"
#include "menus.hpp"
#include "stage.hpp"

static LONG WINAPI crashed(EXCEPTION_POINTERS *e) {
  logLine(fmt("crash %08lx at %p (module base %p)", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, (void *)GetModuleHandleW(nullptr)));
  return EXCEPTION_CONTINUE_SEARCH;
}

// The uninstaller cannot delete the file it is running from, so it carries on from a copy in the temp folder.
static bool moveOutOfTheWay(const std::wstring &dir) {
  wchar_t temp[MAX_PATH + 2];
  if (!GetTempPathW(MAX_PATH, temp)) return false;
  std::wstring copy = std::wstring(temp) + L"RidgelineArena-uninstall.exe";
  if (!CopyFileW(exePath().c_str(), copy.c_str(), FALSE)) return false;
  return setupio::launch(copy, L"--uninstall-from \"" + dir + L"\"");
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  SetProcessDPIAware();
  SetUnhandledExceptionFilter(crashed);
  SetDllDirectoryW(L"");  // never load a library planted in the current folder
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  Args args;
  bool setup = false, play = false, uninstall = false, installQuiet = false, removeQuiet = false;
  std::wstring from, quietDir;
  int argc = 0;
  LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  for (int i = 1; argv && i < argc; i++) {
    std::wstring a = argv[i];
    auto next = [&] { return i + 1 < argc ? std::wstring(argv[++i]) : std::wstring(); };
    if (a == L"--setup") setup = true;
    else if (a == L"--play") play = true;
    else if (a == L"--updated") args.updated = play = true;
    else if (a == L"--uninstall") uninstall = true;
    else if (a == L"--uninstall-from") from = next();
    else if (a == L"--install-to") { installQuiet = true; quietDir = next(); }
    else if (a == L"--remove-from") { removeQuiet = true; quietDir = next(); }
    else if (a == L"--screenshot") args.screenshot = next();
    else if (a == L"--scene") args.scene = next();
    else if (a == L"--frames") args.frames = _wtoi(next().c_str());
    else if (a == L"--size") swscanf(next().c_str(), L"%dx%d", &args.w, &args.h);
    else if (a == L"--autotest") args.autotest = play = true;
    else if (a == L"--server") args.server = next();
    else if (a == L"--room") args.room = next();
    else if (a == L"--pass") args.pass = next();
    else if (a == L"--join") args.join = true;
  }
  if (argv) LocalFree(argv);

#ifndef RA_STORE  // the store edition has no installer of its own
  if (installQuiet) {
    std::string r = setupio::install({quietDir, true, true}, nullptr, nullptr);
    logLine("install: " + (r.empty() ? std::string("ok") : r));
    return r.empty() ? 0 : 1;
  }
  if (removeQuiet) {
    std::string r = setupio::remove(quietDir, false, nullptr);
    logLine("remove: " + (r.empty() ? std::string("ok") : r));
    return r.empty() ? 0 : 1;
  }
  if (uninstall) {
    std::wstring dir = installedDir();
    if (dir.empty()) dir = dirOf(exePath());
    if (moveOutOfTheWay(dir)) return 0;
    Installer ins;
    return ins.run(args, dir);
  }

  std::wstring name = exePath();
  name = name.substr(name.find_last_of(L'\\') + 1);
  for (auto &c : name) c = (wchar_t)towlower(c);
  bool named = name.find(L"setup") != std::wstring::npos;
  bool setupScene = args.scene.rfind(L"setup", 0) == 0 || args.scene == L"uninstall";
  if (!from.empty() || setupScene || ((setup || named) && !play)) {
    Installer ins;
    return ins.run(args, from);
  }
#endif
  (void)setup; (void)uninstall; (void)installQuiet; (void)removeQuiet;  // unused in the store edition

  HANDLE running = CreateMutexW(nullptr, FALSE, RA_RUNNING_MUTEX);
  App *app = new App();  // large; keep it off the stack
  int code = 0;
  if (app->init(args)) app->run();
  else code = 1;
  app->shutdown();
  delete app;
  if (running) CloseHandle(running);
  return code;
}
