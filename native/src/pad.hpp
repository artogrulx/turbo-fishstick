// Controllers: Xbox-style pads through XInput, and the PlayStation DualSense straight over USB or Bluetooth
// (sticks, touchpad, motion aim, rumble, adaptive triggers and the light bar).
#pragma once
#include "util.hpp"

enum PadButton {
  PB_CROSS = 1 << 0, PB_CIRCLE = 1 << 1, PB_SQUARE = 1 << 2, PB_TRIANGLE = 1 << 3, PB_L1 = 1 << 4, PB_R1 = 1 << 5,
  PB_L2 = 1 << 6, PB_R2 = 1 << 7, PB_CREATE = 1 << 8, PB_OPTIONS = 1 << 9, PB_L3 = 1 << 10, PB_R3 = 1 << 11, PB_PS = 1 << 12,
  PB_TOUCH = 1 << 13, PB_UP = 1 << 14, PB_DOWN = 1 << 15, PB_LEFT = 1 << 16, PB_RIGHT = 1 << 17
};
struct PadState {
  int type = 0;  // 0 none, 1 XInput, 2 DualSense
  float lx = 0, ly = 0, rx = 0, ry = 0, l2 = 0, r2 = 0;
  uint32_t buttons = 0;
  float gyroPitch = 0, gyroYaw = 0;
  float touchDX = 0, touchDY = 0;  // finger movement since the last read, in pad widths
};
struct Trigger { uint8_t mode = 0x05; uint8_t p[10] = {0}; };
struct PadOutput {
  uint8_t strong = 0, weak = 0;
  Trigger l2, r2;
  uint8_t rgb[3] = {0, 80, 255};
};
static inline Trigger trigOff() { return Trigger(); }
static inline Trigger trigWeapon(int start, int stop, int strength) {
  Trigger t;
  int z = (1 << start) | (1 << stop);
  t.mode = 0x25; t.p[0] = z & 255; t.p[1] = z >> 8; t.p[2] = (uint8_t)(strength - 1);
  return t;
}
static inline Trigger trigFeedback(int pos, int strength, int mode = 0x21, int hz = 0) {
  Trigger t;
  uint32_t active = 0, force = 0;
  for (int i = pos; i < 10; i++) { active |= 1u << i; force |= (uint32_t)((strength - 1) & 7) << (3 * i); }
  t.mode = (uint8_t)mode;
  t.p[0] = active & 255; t.p[1] = (active >> 8) & 255; t.p[2] = force & 255; t.p[3] = (force >> 8) & 255; t.p[4] = (force >> 16) & 255; t.p[5] = (force >> 24) & 255;
  t.p[8] = (uint8_t)hz;
  return t;
}

struct Pads {
  // ---- XInput (loaded at run time so an old Windows without it still starts) ----
  typedef DWORD(WINAPI *GetState_t)(DWORD, XINPUT_STATE *);
  typedef DWORD(WINAPI *SetState_t)(DWORD, XINPUT_VIBRATION *);
  GetState_t xGet = nullptr;
  SetState_t xSet = nullptr;
  int xIndex = -1;
  double xRetry = 0;
  // ---- DualSense ----
  std::thread th;
  std::atomic<bool> stop{false};
  std::mutex m;
  PadState ds;
  PadOutput want;
  bool dsOn = false, dsBt = false;
  float accDX = 0, accDY = 0;
  std::atomic<bool> rumbleOn{true}, triggersOn{true}, lightsOn{true};

  void start() {
    HMODULE x = LoadLibraryW(L"xinput1_4.dll");
    if (!x) x = LoadLibraryW(L"xinput9_1_0.dll");
    if (x) {
      xGet = (GetState_t)(void *)GetProcAddress(x, "XInputGetState");
      xSet = (SetState_t)(void *)GetProcAddress(x, "XInputSetState");
    }
    th = std::thread([this] { dualsense(); });
  }
  void shutdown() {
    stop = true;
    if (th.joinable()) th.join();
    if (xSet && xIndex >= 0) { XINPUT_VIBRATION v = {0, 0}; xSet(xIndex, &v); }
  }
  static float axis(int v, int dead) {
    if (std::abs(v) < dead) return 0;
    float s = (std::abs(v) - dead) / (32767.f - dead);
    return v < 0 ? -std::min(1.f, s) : std::min(1.f, s);
  }
  PadState read() {
    {
      std::lock_guard<std::mutex> g(m);
      if (dsOn) {
        PadState s = ds;
        s.touchDX = accDX; s.touchDY = accDY;
        accDX = accDY = 0;
        return s;
      }
    }
    PadState s;
    if (!xGet) return s;
    XINPUT_STATE st;
    if (xIndex >= 0 && xGet(xIndex, &st) != ERROR_SUCCESS) xIndex = -1;
    if (xIndex < 0) {
      // asking about empty slots is slow in Windows, so only look every two seconds
      if (nowMs() < xRetry) return s;
      xRetry = nowMs() + 2000;
      for (int i = 0; i < 4; i++) if (xGet(i, &st) == ERROR_SUCCESS) { xIndex = i; break; }
      if (xIndex < 0) return s;
    }
    const XINPUT_GAMEPAD &g = st.Gamepad;
    s.type = 1;
    s.lx = axis(g.sThumbLX, 7000); s.ly = axis(g.sThumbLY, 7000); s.rx = axis(g.sThumbRX, 7000); s.ry = axis(g.sThumbRY, 7000);
    s.l2 = g.bLeftTrigger / 255.f; s.r2 = g.bRightTrigger / 255.f;
    WORD w = g.wButtons;
    auto b = [&](bool on, uint32_t bit) { if (on) s.buttons |= bit; };
    b(w & XINPUT_GAMEPAD_A, PB_CROSS); b(w & XINPUT_GAMEPAD_B, PB_CIRCLE); b(w & XINPUT_GAMEPAD_X, PB_SQUARE); b(w & XINPUT_GAMEPAD_Y, PB_TRIANGLE);
    b(w & XINPUT_GAMEPAD_LEFT_SHOULDER, PB_L1); b(w & XINPUT_GAMEPAD_RIGHT_SHOULDER, PB_R1);
    b(s.l2 > .4f, PB_L2); b(s.r2 > .4f, PB_R2);
    b(w & XINPUT_GAMEPAD_BACK, PB_CREATE); b(w & XINPUT_GAMEPAD_START, PB_OPTIONS);
    b(w & XINPUT_GAMEPAD_LEFT_THUMB, PB_L3); b(w & XINPUT_GAMEPAD_RIGHT_THUMB, PB_R3);
    b(w & XINPUT_GAMEPAD_DPAD_UP, PB_UP); b(w & XINPUT_GAMEPAD_DPAD_DOWN, PB_DOWN); b(w & XINPUT_GAMEPAD_DPAD_LEFT, PB_LEFT); b(w & XINPUT_GAMEPAD_DPAD_RIGHT, PB_RIGHT);
    return s;
  }
  void output(const PadOutput &o) {
    bool ds5;
    {
      std::lock_guard<std::mutex> g(m);
      want = o;
      ds5 = dsOn;
    }
    if (!ds5 && xSet && xIndex >= 0) {
      XINPUT_VIBRATION v = {(WORD)(rumbleOn ? o.strong * 257 : 0), (WORD)(rumbleOn ? o.weak * 257 : 0)};
      static XINPUT_VIBRATION last = {0, 0};
      if (v.wLeftMotorSpeed != last.wLeftMotorSpeed || v.wRightMotorSpeed != last.wRightMotorSpeed) { xSet(xIndex, &v); last = v; }
    }
  }

  // ---------- DualSense over HID ----------
  static HANDLE openDualSense(bool &bt, USHORT &outLen, USHORT &inLen) {
    GUID hid;
    HidD_GetHidGuid(&hid);
    HDEVINFO set = SetupDiGetClassDevsW(&hid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;
    HANDLE found = INVALID_HANDLE_VALUE;
    SP_DEVICE_INTERFACE_DATA di = {};
    di.cbSize = sizeof di;
    for (DWORD i = 0; found == INVALID_HANDLE_VALUE && SetupDiEnumDeviceInterfaces(set, nullptr, &hid, i, &di); i++) {
      DWORD need = 0;
      SetupDiGetDeviceInterfaceDetailW(set, &di, nullptr, 0, &need, nullptr);
      if (!need) continue;
      std::vector<uint8_t> buf(need);
      auto *det = (SP_DEVICE_INTERFACE_DETAIL_DATA_W *)buf.data();
      det->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
      if (!SetupDiGetDeviceInterfaceDetailW(set, &di, det, need, nullptr, nullptr)) continue;
      HANDLE h = CreateFileW(det->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
      if (h == INVALID_HANDLE_VALUE) continue;
      HIDD_ATTRIBUTES a = {};
      a.Size = sizeof a;
      PHIDP_PREPARSED_DATA pp = nullptr;
      if (HidD_GetAttributes(h, &a) && a.VendorID == 0x054C && (a.ProductID == 0x0CE6 || a.ProductID == 0x0DF2) && HidD_GetPreparsedData(h, &pp)) {
        HIDP_CAPS caps;
        if (HidP_GetCaps(pp, &caps) == HIDP_STATUS_SUCCESS) {
          inLen = caps.InputReportByteLength;
          outLen = caps.OutputReportByteLength;
          bt = inLen > 70;
          found = h;
        }
        HidD_FreePreparsedData(pp);
      }
      if (found == INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    SetupDiDestroyDeviceInfoList(set);
    return found;
  }
  static int sendReport(HANDLE h, bool bt, USHORT outLen, const PadOutput &o, int &seq, bool rumble, bool trig, bool lights) {
    uint8_t c[47] = {0};
    c[0] = 0x03 | 0x04 | 0x08;
    c[1] = 0x04 | 0x10;
    c[2] = rumble ? o.weak : 0;
    c[3] = rumble ? o.strong : 0;
    Trigger off;
    const Trigger &r = trig ? o.r2 : off, &l = trig ? o.l2 : off;
    c[10] = r.mode;
    for (int i = 0; i < 10; i++) c[11 + i] = r.p[i];
    c[21] = l.mode;
    for (int i = 0; i < 10; i++) c[22 + i] = l.p[i];
    c[38] = 0x02 | 0x04;
    c[41] = 0x02;
    c[43] = lights ? 0x04 : 0;
    c[44] = lights ? o.rgb[0] : 0;
    c[45] = lights ? o.rgb[1] : 0;
    c[46] = lights ? o.rgb[2] : 0;
    std::vector<uint8_t> d(std::max<int>(outLen, 80), 0);
    DWORD len = outLen;
    if (!bt) {
      d[0] = 0x02;
      memcpy(&d[1], c, 47);
    } else {
      d[0] = 0x31;
      d[1] = (uint8_t)((seq++ & 0x0f) << 4);
      d[2] = 0x10;
      memcpy(&d[3], c, 47);
      uint8_t head = 0xA2;
      uint32_t crc = crc32of(&head, 1);
      crc = crc32of(d.data(), 74, crc) ^ 0xFFFFFFFFu;
      d[74] = crc & 255; d[75] = (crc >> 8) & 255; d[76] = (crc >> 16) & 255; d[77] = (crc >> 24) & 255;
    }
    OVERLAPPED ov = {};
    ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    DWORD done = 0;
    BOOL ok = WriteFile(h, d.data(), len, &done, &ov);
    if (!ok && GetLastError() == ERROR_IO_PENDING) {
      if (WaitForSingleObject(ov.hEvent, 60) != WAIT_OBJECT_0) CancelIo(h);
      GetOverlappedResult(h, &ov, &done, TRUE);
    }
    CloseHandle(ov.hEvent);
    return (int)done;
  }
  void parse(const uint8_t *d, DWORD n, bool bt, bool &touching, float &tx, float &ty) {
    int o;
    if (!bt && d[0] == 0x01 && n >= 54) o = 0;
    else if (bt && d[0] == 0x31 && n >= 55) o = 1;
    else return;
    auto stick = [](uint8_t v) {
      float f = (v - 127.5f) / 127.5f;
      return std::fabs(f) < .11f ? 0.f : (f > 0 ? f - .11f : f + .11f) / .89f;
    };
    std::lock_guard<std::mutex> g(m);
    PadState s;
    s.type = 2;
    s.lx = stick(d[o + 1]); s.ly = -stick(d[o + 2]); s.rx = stick(d[o + 3]); s.ry = -stick(d[o + 4]);
    s.l2 = d[o + 5] / 255.f; s.r2 = d[o + 6] / 255.f;
    uint8_t b0 = d[o + 8], b1 = d[o + 9], b2 = d[o + 10];
    int hat = b0 & 15;
    if (hat == 7 || hat == 0 || hat == 1) s.buttons |= PB_UP;
    if (hat >= 1 && hat <= 3) s.buttons |= PB_RIGHT;
    if (hat >= 3 && hat <= 5) s.buttons |= PB_DOWN;
    if (hat >= 5 && hat <= 7) s.buttons |= PB_LEFT;
    if (b0 & 0x10) s.buttons |= PB_SQUARE;
    if (b0 & 0x20) s.buttons |= PB_CROSS;
    if (b0 & 0x40) s.buttons |= PB_CIRCLE;
    if (b0 & 0x80) s.buttons |= PB_TRIANGLE;
    if (b1 & 0x01) s.buttons |= PB_L1;
    if (b1 & 0x02) s.buttons |= PB_R1;
    if (b1 & 0x04) s.buttons |= PB_L2;
    if (b1 & 0x08) s.buttons |= PB_R2;
    if (b1 & 0x10) s.buttons |= PB_CREATE;
    if (b1 & 0x20) s.buttons |= PB_OPTIONS;
    if (b1 & 0x40) s.buttons |= PB_L3;
    if (b1 & 0x80) s.buttons |= PB_R3;
    if (b2 & 0x01) s.buttons |= PB_PS;
    if (b2 & 0x02) s.buttons |= PB_TOUCH;
    s.gyroPitch = (int16_t)(d[o + 16] | (d[o + 17] << 8));
    s.gyroYaw = (int16_t)(d[o + 18] | (d[o + 19] << 8));
    bool now = !(d[o + 33] & 0x80);
    float x = (d[o + 34] | ((d[o + 35] & 15) << 8)) / 1920.f, y = ((d[o + 35] >> 4) | (d[o + 36] << 4)) / 1080.f;
    if (now && touching) { accDX += x - tx; accDY += y - ty; }
    touching = now; tx = x; ty = y;
    ds = s;
    dsOn = true;
  }
  void dualsense() {
    while (!stop) {
      bool bt = false;
      USHORT outLen = 0, inLen = 0;
      HANDLE h = openDualSense(bt, outLen, inLen);
      if (h == INVALID_HANDLE_VALUE) {
        for (int i = 0; i < 25 && !stop; i++) Sleep(100);
        continue;
      }
      if (bt) {  // asking for the calibration report switches Bluetooth to the full reports
        uint8_t f[64] = {0x05};
        HidD_GetFeature(h, f, 41);
      }
      std::vector<uint8_t> in(std::max<int>(inLen, 100));
      OVERLAPPED ov = {};
      ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
      bool pending = false, touching = false;
      float tx = 0, ty = 0;
      int seq = 0;
      double sent = 0, heard = nowMs();
      PadOutput last;
      last.rgb[0] = 1;
      while (!stop) {
        DWORD n = 0;
        if (!pending) {
          ResetEvent(ov.hEvent);
          if (ReadFile(h, in.data(), inLen, &n, &ov)) parse(in.data(), n, bt, touching, tx, ty), heard = nowMs();
          else if (GetLastError() == ERROR_IO_PENDING) pending = true;
          else break;
        }
        if (pending && WaitForSingleObject(ov.hEvent, 8) == WAIT_OBJECT_0) {
          if (!GetOverlappedResult(h, &ov, &n, FALSE)) break;
          parse(in.data(), n, bt, touching, tx, ty);
          heard = nowMs();
          pending = false;
        }
        if (nowMs() - heard > 3000) break;
        if (nowMs() - sent > 30) {
          PadOutput o;
          { std::lock_guard<std::mutex> g(m); o = want; }
          if (memcmp(&o, &last, sizeof o) || nowMs() - sent > 500) {
            sendReport(h, bt, outLen, o, seq, rumbleOn, triggersOn, lightsOn);
            last = o;
            sent = nowMs();
          }
        }
      }
      // leave the pad quiet
      PadOutput quiet;
      sendReport(h, bt, outLen, quiet, seq, true, true, true);
      CancelIo(h);
      CloseHandle(ov.hEvent);
      CloseHandle(h);
      {
        std::lock_guard<std::mutex> g(m);
        dsOn = false;
        ds = PadState();
      }
      if (!stop) Sleep(500);
    }
  }
};
