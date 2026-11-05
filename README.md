# RIDGELINE ARENA v1.1.0 — Game Release ZIP

This is a **real game release package**, containing a public-facing game page, a self-contained HTML game download and a Render multiplayer backend. It is not a different kind of file concealed as a ZIP. No external assets, trackers, or analytics.

## What is included

- `public/index.html` — public game website: game description, controls, how to download/open, live multiplayer count, and links to play/download.
- `public/game.html` — full game in ONE HTML file, with offline solo mode and optional multiplayer.
- `server.js` — Render-ready Node.js WebSocket multiplayer server with a live counts API.
- `package.json` — Node.js dependency and run scripts.
- `render.yaml` — optional Render Blueprint.

A **separate standalone HTML download** is provided as `ridgeline-arena-v1.1.0-standalone.html`. You can also find the same playable HTML in `public/game.html`. The site at `/download` serves an HTML file that autofills the URL of your deployed server (if available), but the user must still press Connect for multiplayer.

## Deploy on Render

1. Extract the ZIP and upload its contents to a GitHub repository.
2. Log in to https://dashboard.render.com and create **New > Web Service** with that repository.
3. Runtime: **Node**. Build command: `npm install --omit=dev`. Start command: `npm start`.
4. Choose one instance (players in different instances will not share in-memory rooms).
5. After deployment, visit `https://YOUR-NAME.onrender.com/` for the **release page**.
6. Site buttons: **PLAY IN BROWSER** opens `/play`; **DOWNLOAD HTML GAME** downloads `/download`.
7. Both players enter the same multiplayer room code and connect to the same Render URL. Downloaded HTML from the deployed site's Download button normally has the URL prefilled.

Optional environment variable `PUBLIC_URL=https://YOUR-NAME.onrender.com` makes download URL injection explicit if you use a custom domain/proxy.

## Offline HTML mode

Download `public/game.html` or the separately supplied standalone HTML and open with a browser (including from a device's Files app where supported). **Solo mode works without Internet**. Multiplayer needs Internet to reach Render. Local-file / Android file-open capabilities vary by browser. If a file refuses to open as a webpage, use a browser that supports opening local HTML, or open your Render site in the browser.

## Real-time player counter

- Public endpoint: `GET /api/stats` (also accessible from a locally opened HTML file with CORS).
- Returns `{ onlinePlayers, roomCount, maxPlayersPerRoom, uptimeSeconds, version }`.
- Landing page refreshes every 10 seconds; the game updates the current server count every 15 seconds when a URL is configured.
- **Only connected multiplayer users count**. Bots, solo players, historical visitors, and page viewers do not count.
- Figures are per single running Render instance and reset after restarts. On a sleeping/free instance, the counter may briefly be unavailable while Render wakes it up.

## Controls

- Keyboard: WASD or arrows move; mouse aim; click/Space shoot; Shift dash; P pause (solo).
- Touch: left virtual stick moves; FIRE shoots with auto-aim; DASH evades.
- **PS5 DualSense browser input**: left analog stick move; right stick aim; R2 shoot; Cross (X) or R1 dash; Options pause/resume in solo. The browser Gamepad API is used, and controller support depends on OS, browser, USB/Bluetooth pairing, and standard mapping.
- Controller vibration, adaptive triggers, microphone, lightbar and speaker are **not promised** and are not implemented in this browser build. The browser must recognize the controller before game input works (press a button after connecting it).

## Publish as a real PS5 game?

Not directly from an HTML file. A PS5 retail game requires PlayStation developer/partner approval, authorized tools and a native console build. Register at https://partners.playstation.net/ with basic information and a project plan. After approval and signing the publisher/developer agreement, follow Sony's technical documentation and certification/submission process. The practical route is to build a console edition in a PlayStation-supported native game engine (e.g., a compatible Unity/Unreal console project), then port or reimplement this HTML Canvas game and integrate console controls and network services. The existing Render backend may require adaptation; do not assume a browser WebSocket demo is console-compliant. Approval, publication and any devkit access are not guaranteed.

Official Sony explanation (April 7, 2026): https://sonyinteractive.com/en/news/blog/showing-your-game-to-playstation/

## Test locally

Requires Node 20+. Run `npm install` then `npm start`. Open `http://localhost:10000/`. Open `/play` in two browser tabs, enter `http://localhost:10000` in both multiplayer URL boxes, choose the same room code, Connect. Check live stats at `/api/stats`.

## Design & limitations

- Real-time 2D arena shooter, five solo bots, 12 max players/room, up to 50 active rooms, room-based matchmaking, leaderboard and respawn.
- One Node.js instance, memory-only room state; game score is not persisted across server restarts.
- No accounts or private rooms: room codes do NOT authenticate players. Do not use room codes as sensitive secrets.
- Encrypted HTTPS/WSS between client and Render; browser extensions with broad permissions can still observe page and network information. No method on a webpage can guarantee otherwise.
- No native PlayStation package or entitlement is included.

License: MIT.
