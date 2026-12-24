// A plain Win32 window that collects what you did since the last frame.
#pragma once
#include "util.hpp"

struct Window {
  HWND hwnd = nullptr;
  bool quit = false, closeAsked = false, focused = true, minimized = false, resized = false, altEnter = false;
  int cw = 1280, ch = 720;
  bool key[256] = {false}, hit[256] = {false};
  float mx = -1, my = -1;
  bool lmb = false, rmb = false, lpressed = false, lreleased = false, rpressed = false;
  int wheel = 0;
  double rawX = 0, rawY = 0;
  std::wstring typed;
  bool backspace = false, paste = false;
  bool captured = false, fullscreen = false;
  WINDOWPLACEMENT saved = {sizeof(WINDOWPLACEMENT)};
  // custom title bar (installer): dragging the top strip moves the window, except over the buttons on the right
  int dragTop = 0, dragRightGap = 0;

  static LRESULT CALLBACK thunk(HWND h, UINT m, WPARAM w, LPARAM l) {
    Window *self = (Window *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_NCCREATE) {
      self = (Window *)((CREATESTRUCTW *)l)->lpCreateParams;
      SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
      self->hwnd = h;
    }
    return self ? self->proc(h, m, w, l) : DefWindowProcW(h, m, w, l);
  }
  bool create(const wchar_t *title, int width, int height, DWORD style, bool visible) {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc = {sizeof wc};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = thunk;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"RidgelineArenaWindow";
    RegisterClassExW(&wc);
    RECT rc = {0, 0, width, height};
    AdjustWindowRect(&rc, style, FALSE);
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int ww = rc.right - rc.left, wh = rc.bottom - rc.top;
    int x = work.left + std::max(0L, (work.right - work.left - ww) / 2), y = work.top + std::max(0L, (work.bottom - work.top - wh) / 2);
    if (!CreateWindowExW(0, wc.lpszClassName, title, style, x, y, ww, wh, nullptr, nullptr, inst, this)) return false;
    RAWINPUTDEVICE rid = {0x01, 0x02, 0, hwnd};  // mouse movement, unaffected by the pointer speed setting
    RegisterRawInputDevices(&rid, 1, sizeof rid);
    if (visible) {
      ShowWindow(hwnd, SW_SHOW);
      SetForegroundWindow(hwnd);
    }
    GetClientRect(hwnd, &rc);
    cw = rc.right;
    ch = rc.bottom;
    focused = visible;
    return true;
  }
  void release() {
    memset(key, 0, sizeof key);
    lmb = rmb = false;
  }
  LRESULT proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
      case WM_CLOSE: closeAsked = true; return 0;
      case WM_DESTROY: quit = true; return 0;
      case WM_ERASEBKGND: return 1;
      case WM_SIZE:
        minimized = w == SIZE_MINIMIZED;
        if (!minimized) { cw = LOWORD(l); ch = HIWORD(l); resized = true; }
        return 0;
      case WM_ACTIVATE:
        focused = LOWORD(w) != WA_INACTIVE;
        if (!focused) { release(); capture(false); }
        break;
      case WM_SETCURSOR:
        if (captured && LOWORD(l) == HTCLIENT) { SetCursor(nullptr); return TRUE; }
        break;
      case WM_NCHITTEST:
        if (dragTop > 0) {
          POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
          ScreenToClient(h, &p);
          return p.y >= 0 && p.y < dragTop && p.x < cw - dragRightGap ? HTCAPTION : HTCLIENT;
        }
        break;
      case WM_SYSCOMMAND:
        if ((w & 0xfff0) == SC_KEYMENU) return 0;  // Alt must not freeze the game in a menu
        break;
      case WM_KEYDOWN:
      case WM_SYSKEYDOWN: {
        int vk = (int)(w & 255);
        if (m == WM_SYSKEYDOWN && vk == VK_F4) break;
        if (!(l & (1 << 30))) hit[vk] = true;
        if (m == WM_SYSKEYDOWN && vk == VK_RETURN) altEnter = true;
        key[vk] = true;
        if (vk == VK_BACK) backspace = true;
        if (vk == 'V' && GetKeyState(VK_CONTROL) < 0) paste = true;
        return 0;
      }
      case WM_KEYUP:
      case WM_SYSKEYUP: key[w & 255] = false; return 0;
      case WM_CHAR:
        if (w >= 32 && w != 127) typed += (wchar_t)w;
        return 0;
      case WM_MOUSEMOVE: mx = (float)GET_X_LPARAM(l); my = (float)GET_Y_LPARAM(l); return 0;
      case WM_LBUTTONDOWN: lmb = lpressed = true; mx = (float)GET_X_LPARAM(l); my = (float)GET_Y_LPARAM(l); SetCapture(h); return 0;
      case WM_LBUTTONUP: lmb = false; lreleased = true; ReleaseCapture(); return 0;
      case WM_RBUTTONDOWN: rmb = rpressed = true; return 0;
      case WM_RBUTTONUP: rmb = false; return 0;
      case WM_MOUSEWHEEL: wheel += GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1 : -1; return 0;
      case WM_INPUT: {
        RAWINPUT ri;
        UINT size = sizeof ri;
        if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER)) != (UINT)-1 && ri.header.dwType == RIM_TYPEMOUSE &&
            !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
          rawX += ri.data.mouse.lLastX;
          rawY += ri.data.mouse.lLastY;
        }
        break;
      }
    }
    return DefWindowProcW(h, m, w, l);
  }
  void pump() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) quit = true;
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  void endFrame() {
    memset(hit, 0, sizeof hit);
    lpressed = lreleased = rpressed = backspace = paste = altEnter = closeAsked = false;
    wheel = 0;
    rawX = rawY = 0;
    typed.clear();
  }
  // Hide the pointer and keep it inside the window while playing.
  void capture(bool on) {
    if (on && !focused) on = false;
    if (on) {
      RECT rc;
      GetClientRect(hwnd, &rc);
      POINT c = {rc.right / 2, rc.bottom / 2};
      ClientToScreen(hwnd, &c);
      RECT clip = {c.x - 2, c.y - 2, c.x + 2, c.y + 2};
      ClipCursor(&clip);
    }
    if (on == captured) return;
    captured = on;
    if (on) SetCursor(nullptr);
    else {
      ClipCursor(nullptr);
      SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
    }
  }
  void setFullscreen(bool on) {
    if (on == fullscreen) return;
    fullscreen = on;
    DWORD style = (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (on) {
      MONITORINFO mi = {sizeof mi};
      GetWindowPlacement(hwnd, &saved);
      GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
      SetWindowLongPtrW(hwnd, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
      SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                   SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
      SetWindowLongPtrW(hwnd, GWL_STYLE, (style & ~WS_POPUP) | WS_OVERLAPPEDWINDOW);
      SetWindowPlacement(hwnd, &saved);
      SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
  }
  std::wstring clipboard() {
    std::wstring s;
    if (OpenClipboard(hwnd)) {
      HANDLE h = GetClipboardData(CF_UNICODETEXT);
      if (h) {
        const wchar_t *p = (const wchar_t *)GlobalLock(h);
        if (p) s = p;
        GlobalUnlock(h);
      }
      CloseClipboard();
    }
    return s.substr(0, 200);
  }
};
