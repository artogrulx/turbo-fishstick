// Multiplayer: the same rooms and messages as the web game, so Windows and browser players share matches.
#pragma once
#include "game.hpp"
#include "net.hpp"

#define RA_SERVER "https://turbo-fishstick-w2a7.onrender.com"

struct RoomInfo {
  std::string code, host, status;
  int players = 0, max = 0;
};

struct Online {
  enum State { OFF, CONNECTING, JOINED };
  int state = OFF;
  std::shared_ptr<WsClient> ws;
  std::string myId, room, status = "playing", hostId, error;
  std::string wantType, name, wantRoom, password;
  int look = 0;
  bool sent = false, jumpLatch = false, dashLatch = false, fireLatch = false;
  double lastSend = 0, started = 0;
  struct Bullet { double x, y, z; };
  std::vector<Bullet> bullets;

  // the room list is fetched on its own thread
  struct Lobby {
    std::mutex m;
    std::vector<RoomInfo> rooms;
    std::string note = "";
    int online = -1;
    std::atomic<bool> busy{false};
  };
  std::shared_ptr<Lobby> lobby = std::make_shared<Lobby>();

  static std::wstring wsUrl(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    if (s.rfind("https://", 0) == 0) s = "wss://" + s.substr(8);
    else if (s.rfind("http://", 0) == 0) s = "http://" + s.substr(7);
    else if (s.rfind("wss://", 0) != 0) s = "wss://" + s;
    if (s.size() >= 3 && s.compare(s.size() - 3, 3, "/ws") == 0) return widen(s);
    return widen(s + "/ws");  // the server only takes game connections here
  }
  void refreshRooms(std::string server) {
    if (lobby->busy.exchange(true)) return;
    while (!server.empty() && server.back() == '/') server.pop_back();
    { std::lock_guard<std::mutex> g(lobby->m); lobby->note = "Looking for rooms... a sleeping server can take a minute."; }
    auto l = lobby;
    std::thread([l, server] {
      std::string body, stats;
      Json j, s;
      bool ok = httpGetText(widen(server + "/api/rooms"), body, 70000) && Json::parse(body, j);
      if (ok && httpGetText(widen(server + "/api/stats"), stats, 20000)) Json::parse(stats, s);
      std::lock_guard<std::mutex> g(l->m);
      l->rooms.clear();
      if (ok) {
        for (const Json &r : j["rooms"].a)
          l->rooms.push_back({r["code"].str(), r["host"].str(), r["status"].str(), (int)r["players"].num(), (int)r["maxPlayers"].num()});
        l->online = (int)s["onlinePlayers"].num(-1);
        l->note = l->rooms.empty() ? "No rooms yet. Create the first one." : "Pick a room, type its password, then JOIN.";
      } else
        l->note = "Server not reachable. Check your internet.";
      l->busy = false;
    }).detach();
  }

  void connect(const std::string &server, const std::string &type, const std::string &who, const std::string &roomName, const std::string &pass, int myLook) {
    leave();
    wantType = type; name = who; wantRoom = roomName; password = pass; look = myLook;
    error.clear();
    sent = false;
    state = CONNECTING;
    started = nowMs();
    ws = WsClient::open(wsUrl(server));
  }
  void leave() {
    if (ws) ws->close();
    ws.reset();
    state = OFF;
    myId.clear();
    room.clear();
    bullets.clear();
    status = "playing";
  }
  void send(const std::string &s) { if (ws) ws->send(s); }
  void sendReady(bool r) { send(std::string("{\"type\":\"ready\",\"ready\":") + (r ? "true" : "false") + "}"); }
  void sendStart() { send("{\"type\":\"start\"}"); }
  bool isHost() const { return !myId.empty() && myId == hostId; }

  static std::string lootText(const Json &d) {
    std::string s;
    if (d["wood"].num() > 0) s += fmt("+%d wood", (int)d["wood"].num());
    if (d["heal"].num() > 0) s += (s.empty() ? "" : "  |  ") + fmt("+%d health", (int)d["heal"].num());
    return s;
  }
  static Piece wallFrom(const Json &b) {
    Piece p;
    p.id = b["id"].type == Json::STR ? b["id"].str() : fmt("%.0f", b["id"].num());
    const std::string &k = b["kind"].str();
    p.kind = k == "floor" ? PK_FLOOR : k == "ramp" ? PK_RAMP : k == "roof" ? PK_ROOF : PK_WALL;
    p.dir = (int)b["dir"].num();
    p.x = b["x"].num(); p.y = b["y"].num(); p.z = b["z"].num(); p.w = b["w"].num(); p.h = b["h"].num();
    p.top = b["top"].type == Json::NUM ? b["top"].num() : NONE_;
    p.lv = b["lv"].type == Json::NUM ? b["lv"].num() : NONE_;
    p.hp = b["hp"].num(100);
    return p;
  }
  static MapData blocksMap(const Json &d) {
    MapData m;
    m.world.w = d["world"]["w"].num(1800);
    m.world.h = d["world"]["h"].num(1100);
    for (const Json &o : d["obstacles"].a) {
      Piece p;
      p.x = o["x"].num(); p.y = o["y"].num(); p.w = o["w"].num(); p.h = o["h"].num(); p.z = o["z"].num();
      if (o["top"].type == Json::NUM) p.top = o["top"].num();
      p.roof = o["roof"].yes();
      p.edge = o["edge"].yes();
      m.obstacles.push_back(p);
    }
    m.spawns.push_back({m.world.w / 2, m.world.h / 2});
    return m;
  }

  void onMessage(Game &g, const Json &d) {
    const std::string &type = d["type"].str();
    if (type == "welcome" || type == "error") logLine("server: " + type + " " + (type == "error" ? d["message"].str() : d["room"].str()));
    if (type == "welcome") {
      state = JOINED;
      myId = d["id"].str();
      room = d["room"].str();
      status = d["status"].isNull() ? "playing" : d["status"].str();
      hostId = d["isHost"].yes() ? myId : "";
      if (d.has("mapSeed") && d["mapSeed"].type == Json::NUM) g.setMap(serverIsland((uint32_t)d["mapSeed"].num()));
      else g.setMap(blocksMap(d));
      g.mode = MODE_ONLINE;
      g.onlineRoom = d["build"].yes();
      g.bots.clear();
      g.others.clear();
      g.me = Actor();
      g.me.id = myId;
      g.me.name = name;
      g.me.look = look;
      g.me.x = g.map.world.w / 2;
      g.me.y = g.map.world.h / 2;
      g.weapon = W_RIFLE;
      g.healing = -1;
      g.buildMode = g.scoped = g.ads = false;
      g.pitch = 0;
      g.reloadUntil = g.recoilY = g.bloom = g.flash = g.hurt = 0;
      g.snipeReady = 0;
      g.notify("Connected to room " + room + (isHost() ? "  |  you are the host" : ""));
    } else if (state != JOINED) {
      if (type == "error") error = d["message"].str();
    } else if (type == "snapshot") {
      bullets.clear();
      for (const Json &b : d["bullets"].a) bullets.push_back({b["x"].num(), b["y"].num(), b["z"].num()});
      std::unordered_map<std::string, Actor> before;
      for (Actor &a : g.others) before[a.id] = a;
      g.others.clear();
      for (const Json &p : d["players"].a) {
        std::string id = p["id"].str();
        bool mine = id == myId;
        Actor a;
        auto it = before.find(id);
        if (mine) a = g.me;
        else if (it != before.end()) a = it->second;
        a.id = id;
        a.name = p["name"].str();
        a.look = p["look"].type == Json::NUM ? (int)p["look"].num() : (mine ? look : -1);
        a.tx = p["x"].num(); a.ty = p["y"].num(); a.tz = p["z"].num();
        a.air = p["air"].yes();
        if (!mine) a.angle = p["angle"].num();
        a.hp = p["hp"].num(); a.k = (int)p["k"].num(); a.d = (int)p["d"].num();
        a.alive = p["alive"].yes();
        a.inv = p["inv"].num();
        a.ready = p["ready"].yes();
        a.weapon = p["weapon"].str() == "sniper" ? W_SNIPER : W_RIFLE;
        a.mats = p["mats"].num();
        // glide from the last drawn position; jump straight there after a respawn
        if (!a.hasTarget || hypot2(a.x - a.tx, a.y - a.ty) > 150) { a.x = a.tx; a.y = a.ty; a.z = a.tz; a.lx = a.x; a.ly = a.y; }
        a.hasTarget = true;
        if (mine) {
          if (a.hp < g.me.hp && g.me.alive) { g.hurt = .28; g.emit(EV_HURT, "", g.me.hp - a.hp); }
          if (a.k > g.me.k) g.emit(EV_HIT, "", 1, 0);
          a.weapon = g.weapon;
          g.me = a;
        } else
          g.others.push_back(a);
      }
      hostId = d["hostId"].str();
      if (d["status"].type == Json::STR) status = d["status"].str();
    } else if (type == "tracer") {
      const Json &f = d["from"], &t = d["to"];
      if (f.a.size() >= 3 && t.a.size() >= 3) g.tracers.push_back({f.a[0].num(), f.a[1].num(), f.a[2].num(), t.a[0].num(), t.a[1].num(), t.a[2].num(), g.clock + 220});
    } else if (type == "storm") {
      g.startStorm((uint32_t)d["seed"].num(), d["age"].num());
    } else if (type == "chests") {
      g.chestOpen.clear();
      for (const Json &c : d["open"].a) g.chestOpen.insert((int)c.num());
    } else if (type == "chest") {
      if (d["open"].yes()) g.chestOpen.insert((int)d["id"].num());
      else g.chestOpen.erase((int)d["id"].num());
    } else if (type == "loot") {
      g.notify("Chest: " + lootText(d));
      g.tone(680, .14);
      g.emit(EV_CHEST);
    } else if (type == "builds") {
      if (d.has("all")) {
        g.builds.clear();
        for (const Json &b : d["all"].a) g.builds.push_back(wallFrom(b));
      } else {
        std::unordered_set<std::string> stale;
        std::vector<Piece> set;
        for (const Json &b : d["gone"].a) stale.insert(b.type == Json::STR ? b.str() : fmt("%.0f", b.num()));
        for (const Json &b : d["set"].a) { set.push_back(wallFrom(b)); stale.insert(set.back().id); }
        g.builds.erase(std::remove_if(g.builds.begin(), g.builds.end(), [&](const Piece &p) { return stale.count(p.id) > 0; }), g.builds.end());
        g.builds.insert(g.builds.end(), set.begin(), set.end());
      }
    } else if (type == "feed") {
      g.notify(d["text"].str());
    } else if (type == "error") {
      g.emit(EV_ERROR, d["message"].str());
    }
  }

  // Returns false once the connection has gone.
  bool poll(Game &g) {
    if (!ws) return false;
    if (ws->state == WsClient::OPEN && !sent) {
      sent = true;
      std::string m = "{\"type\":" + Json::quote(wantType) + ",\"clientVersion\":\"" RA_VERSION "\",\"lobby\":true,\"build\":true,\"jump\":true,\"island\":true,\"name\":" + Json::quote(name) +
                      fmt(",\"look\":%d", clampv(look, 0, 2)) + ",\"room\":" + Json::quote(wantRoom) + ",\"password\":" + Json::quote(password) + "}";
      ws->send(m);
      logLine("online: connected, asking to " + wantType);
    }
    std::string s;
    for (int i = 0; i < 64 && ws->poll(s); i++) {
      Json d;
      if (Json::parse(s, d)) onMessage(g, d);
      if (state == CONNECTING && !error.empty()) { std::string e = error; leave(); error = e; return false; }
    }
    if (ws->state == WsClient::CLOSED) {
      std::string e = ws->error;
      logLine("online: closed: " + e);
      leave();
      error = e;
      return false;
    }
    return true;
  }

  void latch(const Controls &in) {
    jumpLatch = jumpLatch || in.jump;
    dashLatch = dashLatch || in.dash;
    fireLatch = fireLatch || in.firePressed;
  }

  void tick(Game &g, double dt, const Controls &in) {
    g.clock += dt * 1000;
    double k = 1 - std::exp(-dt * 22);
    auto glide = [&](Actor &o) { if (o.hasTarget) { o.x += (o.tx - o.x) * k; o.y += (o.ty - o.y) * k; o.z += (o.tz - o.z) * k; } };
    glide(g.me);
    for (Actor &o : g.others) glide(o);
    bool playing = state == JOINED && status != "lobby";
    double moved = hypot2(in.moveF, in.moveS);
    g.me.moveAmt = playing && g.me.alive && !g.me.air && moved > .1 ? 1 : 0;
    if (g.me.moveAmt > 0) g.me.phase += dt * 11;
    if (playing) latch(in);
    else jumpLatch = dashLatch = fireLatch = false;
    if (playing && nowMs() - lastSend > 48) {
      lastSend = nowMs();
      double f = in.moveF, s = in.moveS, len = hypot2(f, s);
      if (len > 1) { f /= len; s /= len; }
      double dx = std::cos(g.me.angle) * f - std::sin(g.me.angle) * s, dy = std::sin(g.me.angle) * f + std::cos(g.me.angle) * s;
      Game::Aim shot = g.aim();
      send(fmt("{\"type\":\"input\",\"dx\":%.4f,\"dy\":%.4f,\"angle\":%.5f,\"slope\":%.5f,\"fire\":%s,\"weapon\":\"%s\",\"dash\":%s,\"jump\":%s}", dx, dy, shot.angle, shot.slope,
               !g.buildMode && (in.fire || fireLatch) ? "true" : "false", g.weapon == W_SNIPER ? "sniper" : "rifle", dashLatch ? "true" : "false", jumpLatch ? "true" : "false"));
      jumpLatch = dashLatch = fireLatch = false;
    }
    if (playing && (in.fire || in.firePressed)) {
      if (g.buildMode) {
        if (g.placeWall()) send(fmt("{\"type\":\"build\",\"angle\":%.5f,\"piece\":\"%s\"}", g.me.angle, pieceName(g.buildPiece)));
      } else
        g.shoot();
    }
    StormNow ring;
    g.outside = playing && g.me.alive && g.stormCircle(ring) && hypot2(g.me.x - ring.x, g.me.y - ring.y) > ring.r;
    if (g.outside) g.hurt = std::max(g.hurt, .12);
    g.effects(dt);
  }
};
