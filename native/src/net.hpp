// Internet: small JSON reader, HTTPS downloads and a WebSocket, all on Windows' own WinHTTP.
#pragma once
#include <condition_variable>

#include "util.hpp"

struct Json {
  enum Type { NUL, BOOL_, NUM, STR, ARR, OBJ };
  Type type = NUL;
  double n = 0;
  std::string s;
  std::vector<Json> a;
  std::vector<std::pair<std::string, Json>> o;

  const Json &operator[](const char *k) const {
    static const Json none;
    for (auto &p : o) if (p.first == k) return p.second;
    return none;
  }
  bool has(const char *k) const { for (auto &p : o) if (p.first == k) return true; return false; }
  double num(double d = 0) const { return type == NUM ? n : type == BOOL_ ? n : d; }
  bool yes() const { return type == BOOL_ && n != 0; }
  const std::string &str() const { return s; }
  bool isNull() const { return type == NUL; }

  static void ws(const char *&p, const char *e) { while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
  static bool text(const char *&p, const char *e, std::string &out) {
    if (p >= e || *p != '"') return false;
    p++;
    auto hex4 = [&](unsigned &v) {
      if (e - p < 4) return false;
      v = 0;
      for (int i = 0; i < 4; i++, p++) {
        char c = *p;
        v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
      }
      return true;
    };
    while (p < e && *p != '"') {
      if (*p != '\\') { out += *p++; continue; }
      if (++p >= e) return false;
      char c = *p++;
      if (c == 'n') out += '\n';
      else if (c == 't') out += '\t';
      else if (c == 'r') out += '\r';
      else if (c == 'b') out += '\b';
      else if (c == 'f') out += '\f';
      else if (c == 'u') {
        unsigned u;
        if (!hex4(u)) return false;
        if (u >= 0xD800 && u < 0xDC00 && e - p >= 6 && p[0] == '\\' && p[1] == 'u') {
          p += 2;
          unsigned lo;
          if (!hex4(lo)) return false;
          u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
        }
        if (u < 0x80) out += (char)u;
        else if (u < 0x800) { out += (char)(0xC0 | (u >> 6)); out += (char)(0x80 | (u & 63)); }
        else if (u < 0x10000) { out += (char)(0xE0 | (u >> 12)); out += (char)(0x80 | ((u >> 6) & 63)); out += (char)(0x80 | (u & 63)); }
        else { out += (char)(0xF0 | (u >> 18)); out += (char)(0x80 | ((u >> 12) & 63)); out += (char)(0x80 | ((u >> 6) & 63)); out += (char)(0x80 | (u & 63)); }
      } else out += c;
    }
    if (p >= e) return false;
    p++;
    return true;
  }
  static bool value(const char *&p, const char *e, Json &v, int depth) {
    ws(p, e);
    if (p >= e || depth > 32) return false;
    if (*p == '{') {
      v.type = OBJ;
      p++;
      ws(p, e);
      if (p < e && *p == '}') { p++; return true; }
      for (;;) {
        std::string k;
        ws(p, e);
        if (!text(p, e, k)) return false;
        ws(p, e);
        if (p >= e || *p++ != ':') return false;
        v.o.push_back({k, Json()});
        if (!value(p, e, v.o.back().second, depth + 1)) return false;
        ws(p, e);
        if (p >= e) return false;
        if (*p == ',') { p++; continue; }
        return *p++ == '}';
      }
    }
    if (*p == '[') {
      v.type = ARR;
      p++;
      ws(p, e);
      if (p < e && *p == ']') { p++; return true; }
      for (;;) {
        v.a.emplace_back();
        if (!value(p, e, v.a.back(), depth + 1)) return false;
        ws(p, e);
        if (p >= e) return false;
        if (*p == ',') { p++; continue; }
        return *p++ == ']';
      }
    }
    if (*p == '"') { v.type = STR; return text(p, e, v.s); }
    if (e - p >= 4 && !strncmp(p, "true", 4)) { v.type = BOOL_; v.n = 1; p += 4; return true; }
    if (e - p >= 5 && !strncmp(p, "false", 5)) { v.type = BOOL_; v.n = 0; p += 5; return true; }
    if (e - p >= 4 && !strncmp(p, "null", 4)) { p += 4; return true; }
    const char *start = p;
    while (p < e && (isdigit((unsigned char)*p) || *p == '-' || *p == '+' || *p == '.' || *p == 'e' || *p == 'E')) p++;
    if (p == start) return false;
    v.type = NUM;
    v.n = atof(std::string(start, p).c_str());
    return true;
  }
  static bool parse(const std::string &in, Json &out) {
    const char *p = in.data(), *e = p + in.size();
    return value(p, e, out, 0);
  }
  static std::string quote(const std::string &s) {
    std::string o = "\"";
    for (unsigned char c : s) {
      if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
      else if (c < 32) o += fmt("\\u%04x", c);
      else o += (char)c;
    }
    return o + "\"";
  }
};

struct Url {
  std::wstring host, path;
  INTERNET_PORT port = 443;
  bool secure = true, ok = false;
  explicit Url(const std::wstring &u) {
    std::wstring rest;
    if (!u.compare(0, 8, L"https://")) rest = u.substr(8);
    else if (!u.compare(0, 6, L"wss://")) rest = u.substr(6);
    else if (!u.compare(0, 7, L"http://")) { rest = u.substr(7); secure = false; port = 80; }
    else return;
    size_t slash = rest.find(L'/');
    host = rest.substr(0, slash);
    path = slash == std::wstring::npos ? L"/" : rest.substr(slash);
    size_t colon = host.find(L':');
    if (colon != std::wstring::npos) { port = (INTERNET_PORT)_wtoi(host.c_str() + colon + 1); host = host.substr(0, colon); }
    // plain http only ever to this same computer
    if (!secure && host != L"127.0.0.1" && host != L"localhost") return;
    ok = !host.empty();
  }
};

static inline HINTERNET openSession() {
  HINTERNET s = WinHttpOpen(L"RidgelineArena/" RA_VERSION_W, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!s) s = WinHttpOpen(L"RidgelineArena/" RA_VERSION_W, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  return s;
}

// GET a web address. The sink gets the body in pieces; return false from it to stop.
static inline bool httpGet(const std::wstring &url, const std::function<bool(const char *, DWORD, uint64_t total)> &sink, int timeoutMs = 30000) {
  Url u(url);
  if (!u.ok) return false;
  HINTERNET s = openSession(), c = nullptr, r = nullptr;
  bool ok = false;
  if (s) {
    WinHttpSetTimeouts(s, timeoutMs, timeoutMs, timeoutMs, timeoutMs);
    c = WinHttpConnect(s, u.host.c_str(), u.port, 0);
  }
  if (c) r = WinHttpOpenRequest(c, L"GET", u.path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, u.secure ? WINHTTP_FLAG_SECURE : 0);
  if (r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
    DWORD code = 0, sz = sizeof code;
    WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
    wchar_t len[32] = {0};
    DWORD lsz = sizeof len - 2;
    uint64_t total = 0;
    if (WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, len, &lsz, WINHTTP_NO_HEADER_INDEX)) total = _wcstoui64(len, nullptr, 10);
    if (code == 200) {
      std::vector<char> buf(65536);
      uint64_t got = 0;
      for (;;) {
        DWORD n = 0;
        if (!WinHttpReadData(r, buf.data(), (DWORD)buf.size(), &n)) break;
        if (n == 0) { ok = total == 0 || got == total; break; }
        got += n;
        if (got > (256u << 20) || !sink(buf.data(), n, total)) break;
      }
    } else
      logLine(fmt("http %lu for ", code) + narrowU(url));
  } else
    logLine(fmt("http error %lu for ", GetLastError()) + narrowU(url));
  if (r) WinHttpCloseHandle(r);
  if (c) WinHttpCloseHandle(c);
  if (s) WinHttpCloseHandle(s);
  return ok;
}
static inline bool httpGetText(const std::wstring &url, std::string &out, int timeoutMs = 30000) {
  out.clear();
  return httpGet(url, [&](const char *p, DWORD n, uint64_t) { out.append(p, n); return out.size() < (8u << 20); }, timeoutMs);
}

// A WebSocket that does its waiting on its own threads; the game just posts and polls.
struct WsClient : std::enable_shared_from_this<WsClient> {
  enum State { CONNECTING, OPEN, CLOSED };
  std::atomic<int> state{CONNECTING};
  std::atomic<bool> quit{false};
  std::mutex m, handles;
  std::condition_variable cv;
  std::deque<std::string> inbox, outbox;
  std::string error;
  HINTERNET session = nullptr, conn = nullptr, req = nullptr, sock = nullptr;

  static std::shared_ptr<WsClient> open(const std::wstring &url) {
    auto c = std::make_shared<WsClient>();
    std::thread([c, url] { c->run(url); }).detach();
    return c;
  }
  void send(const std::string &s) {
    std::lock_guard<std::mutex> g(m);
    if (outbox.size() < 64) outbox.push_back(s);
    cv.notify_one();
  }
  bool poll(std::string &s) {
    std::lock_guard<std::mutex> g(m);
    if (inbox.empty()) return false;
    s = std::move(inbox.front());
    inbox.pop_front();
    return true;
  }
  void close() {
    quit = true;
    cv.notify_all();
    std::lock_guard<std::mutex> g(handles);
    if (sock) WinHttpWebSocketShutdown(sock, 1000, nullptr, 0);
    closeHandles();
  }
  void closeHandles() {
    if (sock) WinHttpCloseHandle(sock), sock = nullptr;
    if (req) WinHttpCloseHandle(req), req = nullptr;
    if (conn) WinHttpCloseHandle(conn), conn = nullptr;
    if (session) WinHttpCloseHandle(session), session = nullptr;
  }
  void fail(const std::string &why) {
    std::lock_guard<std::mutex> g(m);
    if (error.empty()) error = why;
    state = CLOSED;
    cv.notify_all();
  }
  void run(const std::wstring &url) {
    Url u(url);
    if (!u.ok) return fail("That server address is not valid.");
    HINTERNET s = openSession();
    // a sleeping free server can take most of a minute to wake up
    if (s) WinHttpSetTimeouts(s, 60000, 60000, 30000, 70000);
    HINTERNET c = s ? WinHttpConnect(s, u.host.c_str(), u.port, 0) : nullptr;
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", u.path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, u.secure ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    {
      std::lock_guard<std::mutex> g(handles);
      session = s; conn = c; req = r;
    }
    bool up = r && !quit && WinHttpSetOption(r, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) &&
              WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr);
    HINTERNET w = nullptr;
    if (up) w = WinHttpWebSocketCompleteUpgrade(r, 0);
    {
      std::lock_guard<std::mutex> g(handles);
      if (quit) { if (w) WinHttpCloseHandle(w); closeHandles(); return fail("closed"); }
      sock = w;
      if (req) WinHttpCloseHandle(req), req = nullptr;
    }
    if (!w) {
      logLine(fmt("websocket could not open, error %lu", GetLastError()));
      return fail("Could not reach the server. Check your internet and try again.");
    }
    state = OPEN;
    auto self = shared_from_this();
    std::thread sender([self, w] {
      for (;;) {
        std::string msg;
        {
          std::unique_lock<std::mutex> g(self->m);
          self->cv.wait(g, [&] { return self->quit || self->state == CLOSED || !self->outbox.empty(); });
          if (self->quit || self->state == CLOSED) return;
          msg = std::move(self->outbox.front());
          self->outbox.pop_front();
        }
        if (WinHttpWebSocketSend(w, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, (void *)msg.data(), (DWORD)msg.size()) != NO_ERROR) return;
      }
    });
    std::vector<char> buf(65536);
    std::string whole;
    while (!quit) {
      DWORD n = 0;
      WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
      DWORD e = WinHttpWebSocketReceive(w, buf.data(), (DWORD)buf.size(), &n, &type);
      if (e != NO_ERROR || type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) {
        if (!quit) logLine(fmt("websocket receive ended, error %lu", e));
        break;
      }
      whole.append(buf.data(), n);
      if (whole.size() > (4u << 20)) break;
      if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE || type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) {
        std::lock_guard<std::mutex> g(m);
        if (inbox.size() < 256) inbox.push_back(std::move(whole));
        whole.clear();
      }
    }
    fail("Disconnected from the server.");
    sender.join();
    std::lock_guard<std::mutex> g(handles);
    closeHandles();
  }
};
