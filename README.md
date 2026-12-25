# RIDGELINE ARENA v3.25.2 — 3D browser game + Render multiplayer

A working **single-file 3D build-and-battle shooter** and a complete release website. No external game libraries, fonts, images, trackers, or CDN are needed for the HTML game. The ZIP contains the server and the complete 4-version archive.

## v3.25.2: you can see your car

- **Driving:** your car was below the bottom of the screen. The view now sits back and looks down, in the browser and Windows games.
- **For store uploads:** `python3 tools/build-itch.py OUT` makes the browser copy for itch.io, and `EXTRA=-DRA_STORE` builds Windows without its own installer and updater.

## v3.25.1: controller and Big Screen fixes

- **PS5 controller over USB:** "Failed to write the report" and the repeated disconnects are fixed. The game was sending a 62-byte report; the controller takes 47.
- **Big Screen in full screen:** the menu opened behind the game, leaving it paused. It now shows, and so do the settings.
- The Windows game is unchanged apart from its version number.

## v3.25.0: Windows edition

- A native Windows game in [`native/`](native/): C++ and Direct3D 11, no HTML, Python or CMD inside. [Download the installer](https://github.com/artogrulx/turbo-fishstick/releases/latest/download/RidgelineArenaSetup.exe).
- The installer asks where to install, adds shortcuts, and can be removed from Windows' "Installed apps".
- It updates itself from these releases: downloads in the background, checks the file's fingerprint, and switches over the next time you start.
- Solo against 60 bots, online in the same rooms as the web game, mouse and keyboard, Xbox pads and DualSense.
- Not in the Windows edition yet: the 2D view, chat, music player, big screen mode and the phone features.

## v3.24.1: a more interesting launcher

- The launcher page now shows a radar with a closing storm, the man, woman and other fighters, rotating tips (useful while the server wakes up), a progress bar and the saved and newest versions. Loading, offline saving and retry work exactly as before. The game is the same as v3.24.0.

## v3.24.0: your fighter shows your choice, and the sniper reaches everywhere

- **Man, woman or other** now changes what you see from behind, in the lobby and in 2D: a blue, pink or green outfit, and a woman has long auburn hair down her back. Change it any time with the FIGHTER button, or D-pad left and right in the lobby.
- **Sniper:** if the red dot is on someone, one shot takes them out at any distance. Walls still block it. Without the scope, the crosshair turns red only when the shot will hit. Online, other players' snipers work the same way.
- **Recoil** now comes after the bullet leaves, so shots go where you aimed.

## Play online

- Website on GitHub Pages: https://artogrulx.github.io/turbo-fishstick/
- Website on Render (also runs multiplayer): https://turbo-fishstick-w2a7.onrender.com/

The GitHub copy is rebuilt by [.github/workflows/pages.yml](.github/workflows/pages.yml) on every push to `main`. It is plain files, so rooms and player counts still come from the Render server.

## Files

- `public/game.html`: the single playable 3D HTML file. Solo play works offline from a local file, provided the device/browser allows local HTML.
- `public/index.html`: landing page, game information, accurate server-backed connected player count, older version listing, playable/downloadable 2D releases.
- `server.js`: Node HTTP server, REST room discovery, password-protected WebSocket rooms, authoritative movement/hit checking, and backward-compatible legacy rooms.
- `package.json`, `render.yaml`: Render deployment.

## Deploy on Render

1. Extract and push the ZIP contents into the root of a GitHub repository.
2. Render → New → Web Service → connect repository → runtime Node. Use build command `npm install --omit=dev` and start command `npm start` (or deploy with `render.yaml`).
3. Open `https://YOUR-SERVICE.onrender.com/`. The homepage shows a **Play** button, **Download HTML**, *real* player stats, and the 3.x versions.
4. **Download the HTML using the game website's Download button**, not just the raw `public/game.html` from GitHub. The website inserts your actual Render service URL into the HTML file so players don't have to type the link to use multiplayer.
5. Game settings can override that URL. The external standalone HTML is fully offline-capable but cannot know an as-yet-undeployed Render domain; configure it once in Settings if you need multiplayer.
6. If using a custom domain or reverse proxy, optionally set `PUBLIC_URL=https://your-real-domain` on Render.
7. Use **one server instance**. Rooms exist in this server's memory and aren't shared between multiple instances. Services may restart and clear active rooms.

## Lobby and views

- The game opens in a **lobby** showing your fighter, with name entry, **Play Solo** and **Multiplayer** buttons.
- New password rooms open in a **waiting room**: guests press **Ready**, and the host presses **Start Match** (any time, even if not everyone is ready). Players who join later enter the running match directly.
- v2.0.0 has no waiting-room screen: rooms it creates start immediately.
- Switch between **third-person** (default, over the shoulder) and **first-person** view with **T**, controller **R3**, or the view button. The choice is saved on the device.

## Launcher (always the newest version)

- Each version is published under **Releases** on GitHub with the launcher and a standalone copy of the game attached.
- [launcher.html](launcher.html) is a small file to keep on your computer or USB stick. Open it and it downloads the newest game from the server and runs it, so you never replace it after an update.
- It keeps the last downloaded game in that browser and starts it when the server cannot be reached. On a computer that has never run it, you need internet the first time.
- On Render's free plan a sleeping server can take about a minute to answer; **Play saved version** skips the wait.
- It gets whatever the server is serving, so an update reaches it once Render has deployed that commit.

## Big Screen (Steam Big Picture style)

- Press the controller's **PS button** (Xbox: the **Guide** button), **F2** on the keyboard, or **🖥 BIG SCREEN** at the top to open a full-screen menu made for a controller. Press the same button again to close it. Solo matches pause while it is open and carry on when it closes.
- **D-pad or left stick** moves, **✕ / A** selects, **○ / B** goes back, **LB / RB** change page. Pages: **Home**, **Play** (solo, create a room, join a room from the list), **Chat**, **Music** and **Controller** (vibration, look speed, dead zone, PlayStation features).
- Anything that needs typing (player name, room name, passwords, chat messages, messaging sign-in) opens an **on-screen keyboard**: ✕ / A types, □ / X deletes, △ / Y is Shift, Options / Menu finishes, ○ / B cancels. Passwords show as dots and are not saved. A real keyboard works there too.
- Your operating system may grab the PS button (Steam, GNOME and others do); if it never reaches the game, use F2 or the button at the top. Fullscreen, file pickers and PlayStation HID access always need a mouse click or key press first because the browser requires it.

## Music player

- Press **🎵 Music** at the top of the game (or **M** to play and pause) to open the player: play, pause, previous, next, a position bar, volume, shuffle and repeat (all, one, off).
- **Built-in songs:** four original tracks (Island Drift, Storm Warning, Tower Climb, Victory Lap) that the game makes itself from simple instruments (pad, bass, arpeggio, lead, drums) when you first play them, about two seconds each. No music files are downloaded or included.
- **Your own songs:** press **+ Add my music** (or drop files on the player) to add MP3, OGG, WAV, M4A, FLAC or Opus files from your computer. They stay on this device only, in the browser's own storage, and come back next time; **remove** deletes one. Files over 80 MB are skipped, and you can keep up to 60.
- Music never starts by itself: the browser only allows sound after you press play. It keeps playing while you play, and the volume is separate from the game's sound effects.
- It also answers the keyboard media keys and your system's media controls where the browser supports them.

## Fun extras

- **Kill streaks:** every elimination pops a banner. Quick back-to-back kills give DOUBLE, TRIPLE, QUAD and MEGA KILL; streaks give KILLING SPREE (3), RAMPAGE (5), UNSTOPPABLE (7) and GODLIKE (10), with confetti, a rising chime and controller or phone buzz. Works in solo and online.
- **Hit markers** flash on the crosshair in solo (red for a kill, gold for a headshot).
- **Moon jump:** tick *Moon jump* in the Solo panel for low gravity in solo matches.
- **MADE BY ART.A!** shows on the start screen, the launcher and the website.

## Choose your fighter, bigger heads, detailed enemies (v3.23.0)

- **Gender question at the start:** the first time you open the game the lobby asks who you are. Pick MAN / BOY, WOMAN / GIRL or OTHER / PREFER NOT TO SAY with the mouse, the keys 1, 2 or 3, or on a controller with ■ ● ▲ (or D-pad left, right, down). Your fighter matches, the choice is remembered, and the FIGHTER button in the lobby changes it any time. Online, other players see the look you chose; bots get a man or a woman from their name.
- **Looks:** a woman has long loose hair with side locks, a finer jaw and chin, thinner brows, longer lashes, eye shadow, fuller coloured lips and a slightly narrower upper body. A man has short hair, a stubble shadow on the jaw, an Adam's apple and thicker brows. The neutral look has a ponytail and a medium build.
- **Bigger heads:** the head and face are 38 percent larger, so the eyes, brows and mouth read from further away.
- **Enemies are detailed too:** the three nearest fighters within 520 units get the full model, the next five within 1500 units a medium model (same face, hands and shoes, fewer triangles), and the rest the light model. Phones and slower graphics settings keep the lighter models automatically.

## Heavy-detail 3D fighters (v3.22.0)

- **Faces:** each eye has a white with a tear duct at the inner corner and a faint red edge at the outer corner, a coloured iris with a dark ring and darker fibres, a pupil, two glints, upper and lower lids, a lash line with lashes, an upper-lid crease, crow's-feet lines at the outer corner and a brow that is thick at the inner end and thin at the outer end. Fighters blink every few seconds. The nose has a bridge, tip, wings and nostrils; the lips have a mouth line and corners; the face also has cheeks, cheekbones, chin, ears with lobes, sideburns, an Adam's apple, hair, a ponytail and a cap with a peak, band and button.
- **Hands and arms:** a palm, the back of the hand with knuckles, four fingers with three joints each and a thumb with two, glove cuffs and a strap, a wrist watch on the left, elbow patches, sleeve seams and shaded upper sleeves.
- **Shoes and legs:** a sole with tread lugs, a midsole, an upper, toe box and toe cap, heel counter and tab, padded collar, tongue, five lace crossings with eyelets, a knot and bow, and a logo stripe. The feet tilt with each step. Legs have knee pads, cargo pockets, outside seams and bloused cuffs.
- **Body:** belt with buckle and pouches, jacket with collar, zip and chest pockets, a vest with four pouches, shoulder pads, and a backpack with a flap, front pocket, bottle pockets, bedroll, straps and a patch.
- **Speed:** the detailed parts are built once for each outfit (about 10 ms) and copied into every frame, so a close fighter costs little. The three nearest fighters within 420 units and your own fighter use the detailed model; everyone else, phones and slower graphics settings keep the lighter model.

## 2D edition v1.2.0: Big Screen, touchpad, triggers, bots fight each other

- **Big Screen in 2D:** the PS (Guide) button or F2 opens the same Big Screen menu over the 2D game, and the game pauses while it is open. PLAY SOLO restarts the 2D arena, 3D EDITION switches over, and Chat, Music, Controller and Fullscreen work as in 3D. Fullscreen in 2D now fills the whole page so the menu stays usable.
- **Touchpad aiming:** with the controller connected over WebHID (Controller settings), put a finger on the touchpad and the fighter aims in the direction of that finger from the centre of the pad; fire with R2.
- **Adaptive triggers and light bar:** R2 now has a gun-trigger click that turns into a buzz while you hold fire; the light bar and player LEDs follow your health, flash when you shoot and go red when hit; the controller rumbles when you fire or are hit.
- **Bots fight each other** in 2D as well: each bot shoots at the nearest of you or another bot.

## Bots fight each other, map on Create, touchpad look

- **Bots fight each other:** in solo every bot now picks the nearest enemy it can see, which can be you or another bot, and shoots at it. Eliminations between bots count for them. Bots more than 9,000 units from you stay asleep to keep the game fast, so the fights you can see are the ones near you.
- **Map on the PlayStation controller:** press **Create** to open or close the big map (Circle also closes it). Create still recentres tilt in online games.
- **Everyone on the map:** all enemies show as red dots with a white ring on the big map and the minimap.
- **Touchpad look:** with the controller connected over WebHID, slide a finger on the touchpad to turn and look up or down. It is faster than before and you can look higher and lower (about 35 degrees each way). Turn it off in Controller settings.

## Over-the-shoulder camera and compass

Third person is the default view for everyone (press T to switch). The camera sits behind and above your right shoulder, so your fighter stands in the lower left and the crosshair is to the right of them. A compass strip with N, E, S, W and degrees runs along the top of the screen.

## USA-sized map, cars and the big map (solo)

The solo island is now **64,000 x 40,000 units**, about 36 times the old area (crossing it on foot takes several minutes). Its 24 biggest towns sit where real US cities are: Seattle, Los Angeles, Denver, Dallas, Chicago, New York, Miami and so on, each a large grid of buildings with two treasure towers. About 140 smaller named towns, thousands of rocks and crates and around 3,000 chests are spread between them.

- **Cars:** about 400 are parked by towns and along the country. Press **F** near one (Circle on a controller, or the CAR button) to get in and drive at over four times running speed; F again gets out. You cannot shoot or build while driving.
- **Big map:** press **N** (or click the minimap, or the MAP button) for a full-screen map with the city names. Chests, cars and enemies show only when they are near you.
- **60 enemies** roam the island; the ones far away sleep until you come close. The storm circles and timers are scaled up to match (a match now lasts about 12 minutes).
- Online rooms keep the old smaller island.

## Easier solo enemies

Solo enemies no longer know where you are. They wander the island and only attack once they **see** you (in front of them, in range, nothing in the way) or **hear** a shot (pistol 800, SMG 1100, rifle 1200, shotgun 1350, sniper 2100 units; the pickaxe is nearly silent). They take about a second to react, shoot less often and miss more, and lose you again after a few seconds out of sight. If a wall is right behind you in third person the camera switches to first person instead of ending up inside the wall.

## Inventory: 7 slots, pickaxe and chest loot (solo)

You start a solo match with only a **pickaxe** in slot 1. Three chests are placed near your spawn, and the chests all over the island now give weapons and healing as well as wood and health.

- **Slots:** 7 along the bottom. Slot 1 is always the pickaxe, slots 2 to 7 hold what you find. Pick with keys **1-7**, the mouse wheel, **L1/R1** or D-pad up on a controller, or tap a slot on a phone.
- **Guns:** Pistol, SMG, Assault Rifle, Shotgun (8 pellets, strong up close) and Sniper Rifle. Each has its own magazine, reload time, fire rate, spread and damage fall-off. Finding the same gun again refills its magazine. The border colour shows rarity: grey, green, blue, purple, gold.
- **Healing:** Bandage (+15, up to 75 HP, 1.5 s) and Med Kit (to 100 HP, 3.5 s). Hold fire to use; switching slot cancels it.
- **Pickaxe:** hit an enemy for 22 damage, or hit walls and props to harvest materials (and break player-built pieces).
- If all slots are full, a new gun replaces the gun in your hand. Online matches keep the old rifle and sniper.

## Faster reloads, breakable glass, built-in song

- Reloading is about twice as fast (rifle 0.85 s, sniper 1.4 s).
- Shoot a window of a house (solo, 3D view) and that pane breaks: it turns dark and jagged, shards fly and glass crashes. Up to 12 panes stay broken until the match restarts. It is a look-and-sound change only; the wall behind it still blocks bullets.
- **Merry Rizzmas** is built into the game and is the first song in the Music player (about 0.8 MB stored inside the single HTML file).

## Aim assist, aiming down sights and tilt

- **Aim assist** (controller and touch, never the mouse): the look speed slows a little when your crosshair is near an enemy you can see, and while you aim down sights, fire, or move the sticks the view is gently pulled onto them. The crosshair turns red when it is locked. It only moves the camera; hits are still decided by where you look. Settings > Aim assist sets the strength (0% turns it off).
- **Aim down sights:** hold **LT** (right mouse button, or the AIM/SCOPE button on touch) with the rifle for a 1.5x zoom and tighter spread, or with the sniper for the 3x scope. On a DualSense the left trigger gets a light resistance so it feels like a real trigger.
- **Controller tilt (DualSense via WebHID):** a small readout shows how many degrees the controller is tilted from its neutral pose (press Create/Share to set a new neutral pose). Motion aiming has its own speed slider (Settings > Tilt / motion aim speed) and works while holding LT, or all the time if you choose.

## Offline play (launcher)

The first time you open the launcher with internet, it saves a copy of the game (in two places in the browser) and shows "Saved for offline play". After that it still fetches the newest version every time you are online and updates the saved copy. With no internet, or if the server does not answer, it starts the saved copy instead (solo and bots work; online matches need a connection).

## Controller speaker (DualSense, USB)

Plug the DualSense in with a USB cable, open Settings and tick **Controller speaker**. Gun shots, footsteps, hits and other game sounds then play on the controller instead of the computer speakers; music stays where it is. Chrome asks once which sound device to use: pick the Wireless Controller. Over Bluetooth the controller cannot play sound, so the option explains that and switches itself off. Untick it to go back.

## Realistic 3D graphics

The game now draws with WebGL: real lighting with a sun and cast shadows (on computers), textured houses with windows, roof tiles, wood and concrete, animated sea with reflections and foam, a sky with sun and clouds, distance haze, a glowing storm wall, human soldiers with helmets, vests and rifles, a first-person rifle with hands, muzzle flashes, tracers and impact dust. Phones skip the shadows and use a smaller picture to stay fast. If a device has no WebGL, or you untick **Realistic 3D** in Settings, the older software renderer is used. Hit boxes and aiming are unchanged. Chromebooks and other low-power computers start at Medium (smaller picture, softer shadows, no edge smoothing); Settings > Graphics > High turns everything on.

## Fortnite-style controls

- **Keyboard:** WASD, Space jump, Shift sprint, **Q** build mode, **Z X C V** wall, floor, stairs, roof, **R** reload, **B** emote, 1/2 weapons, right mouse aim.
- **Controller:** R2 fire, L2 aim, Cross jump, Square reload, Triangle build mode, L1/R1 swap weapon, L3 sprint, D-pad down emote.
- **Phone:** stick on the left; big FIRE button on the right with JUMP under it, RELOAD beside it and SCOPE above it; BUILD, EMOTE and SPRINT on the left; drag the screen to look.

## Realism (solo)

- **Ammo and reloading:** rifle 30 rounds, sniper 5. Press **R** (D-pad down, the RELOAD button or the orange phone button) to reload; it reloads by itself when empty. Swapping weapons cancels a reload, and respawning refills you.
- **Recoil and spread:** every shot kicks the camera up and bullets spread more while you keep firing, run or jump. Standing still in the scope is pinpoint accurate.
- **Damage:** rifle damage drops with distance and headshots hurt more. Bots miss more at long range and hit for 8 to 14.
- **Sound and feel:** noise-based gunshots (the sniper booms), footsteps, landing thuds, distant enemy shots that get quieter with range, head bob while walking and a flinch when you are hit. Recoil, sound and bob also work online.

## Android app

`android/` builds an APK (`python3 android/build.py out.apk`; needs a JDK and the Android build tools, see the top of the script). The app is a fullscreen web view that loads the newest game from the server each time you open it, and carries a copy for when you are offline. It is built for phones held sideways: touch controls, and the **MENU** button opens the room list and settings. The Back button closes whatever is open.

Slow devices get a smaller picture automatically; choose it yourself under **Settings → Graphics**.

## Controllers

**Triangle** (Xbox **Y**) starts a solo game from the lobby. In a multiplayer waiting room it starts the match if you are the host, and marks you ready if you are not. During a match it turns build mode on or off, like Fortnite.

### PlayStation extras (press Connect once)

- **Light bar:** health colour, a flash for each shot and hit, rainbow on an elimination, gold sparkle for a chest, a heartbeat at low health, lightning in the storm, a colour for each building piece, and it beats along with the music when you are not in a match.
- **Adaptive triggers (DualSense):** a click for the rifle that turns into a buzz while firing, a heavy click for the sniper, a different pull for wall, floor, ramp and roof, a locked trigger with no materials, and a heartbeat on L2 at low health.
- **Rumble patterns:** drumroll for chests, fanfare for eliminations, heartbeat, a thunk when a piece is placed.
- **Motion aim:** hold **L2** and tilt or turn the controller (or switch on "all the time" in the controller settings).
- **Dance:** shake the controller hard, or press **G**. Only you see your dance. The **🎉 PARTY** button shows off every effect.

- **Detector:** the **🎮** button at the top of the game, and the **Controller** section of **Settings**, list every connected controller (press any button on it so the browser shows it), say whether it is an Xbox, PlayStation (DualSense, DualShock 4), Switch or other pad, and whether it has the standard button layout.
- **Xbox and other controllers:** every game function works through the browser: left stick move, right stick look, **A/Cross** jump, **X/Square** reload (in the lobby it opens the chat; the touchpad click always does), **Y/Triangle** build mode on or off, **R3** change view, **LB/L1** and **RB/R1** swap weapon (or the building piece in build mode), D-pad left/right building piece, D-pad down emote (dance), **L3** sprint dash, **RT/R2** fire or place, **LT/L2** (hold) aim or scope, **Menu/Options** pause in solo. Vibration works on hits, shots, jumps, chests, eliminations and while you are in the storm. In Settings you can turn vibration off, change look speed and the stick dead zone (for drift), invert look up/down, and test the vibration.
- **PlayStation extras (Chrome or Edge on a computer, WebHID):** press **Connect PlayStation features** once and choose your controller. After that the game uses the **light bar** (green, orange and red with your health, purple in the storm, cyan while building, white when a chat message arrives), the five **player LEDs** (health), the **mute LED** (unread chat), **adaptive triggers** (R2 pushes back like a gun, softer while building), stronger **vibration** straight through the controller, and **touchpad aiming** (swipe to look). Works with a DualSense over USB or Bluetooth; a DualShock 4 over USB gets the light bar and vibration. Controllers you allowed before reconnect by themselves. **Test vibration / light / trigger** buttons are in Settings. Disconnecting puts the controller back to normal.
- **Linux:** the browser needs permission to open the controller. If connecting fails with a permission message, create `/etc/udev/rules.d/70-playstation.rules` containing `KERNEL=="hidraw*", ATTRS{idVendor}=="054c", MODE="0660", TAG+="uaccess"`, run `sudo udevadm control --reload-rules && sudo udevadm trigger`, then unplug and plug the controller in again. Close Steam or DS4Windows first if they are using it.
- Nothing from the controller is saved except your Settings choices on this device.

## Messaging: the FORTNITE gamer group chat

The game can show a group chat from the owner's messaging app (<https://messaging-app-cby7.onrender.com>, repo `artogrulx/messaging-app`).

- **Turning it on:** open **Settings** in the game and type your messaging **username and password**, then press **Turn on messaging**. You do this every time the game starts: the game saves **neither** (the sign-in token lives only in memory, and the password box is cleared the moment you press the button). The password is sent only to the messaging address shown in Settings, which must be `https://` (plain `http://` works only for a server on your own computer).
- **The chat:** the **💬 Chat** button (or **Enter**) opens the **FORTNITE gamer** group; **Esc** closes it. New messages show as a badge and a toast while you play. The game only shows groups, not Everyone, direct chats or Verity.
- **Who is in it:** only the owner decides, from `dashboard.html` in the messaging app (Groups card, **Edit people** on FORTNITE gamer, tick the accounts, **Save people**). Someone who is not in the group signs in fine but sees a note to ask the owner; removed or disabled people lose access on their next request.
- Needs the messaging app's "groups v1" update (conversation ids below zero are groups, `kind: "group"` in `/api/sync`). Without it, messaging still signs in but shows the "not in the group yet" note.

## The island, the storm and chests

- **Island:** solo and new multiplayer rooms use a huge island (10,000 × 6,000 units, about 25 times the classic arena) surrounded by sea. You can't swim: the shore stops you. Each match builds a different island from a seed, with about ten towns of enterable houses (doorways, roofs you can reach from a ramp), towers, rocks and crates.
- **Storm:** a safe circle starts around the whole island and closes in six steps over about 7½ minutes, each smaller and each hurting more (1, 2, 4, 7, 12, then 20 health a second). Outside the circle you lose health and the screen turns purple. The next circle is shown dashed on the minimap. After the final circle, the storm starts over.
- **Chests:** about 150 around the map, in houses, in the open and on tower roofs (the best loot). Walk into one to open it: wood, health, or both. They fill up again after 2½ minutes.
- **Solo:** twelve bots, who also run for the circle and open nothing. In multiplayer the storm and chests are decided by the server.
- Older rooms keep their rules (3.1.0: 3600 × 2400 map with ramps; 3.0.0: walls only). Older versions can't join island rooms.

## 3D / 2D selector

- The buttons at the top of the game switch between the 3D game and the original 2D game (v1.1.0), both inside the same HTML file. Switching to 2D leaves any 3D match.
- The 2D game is built into `public/game.html` as a base64 copy. The old standalone v1.x and v2.0.0 archive pages were removed.

## Sniper

- **2** takes out the sniper rifle, **1** goes back (also the mouse wheel, D-pad up, or the weapon button at the top).
- Hold **right click** or **L2** to look through the 3x scope; on touch screens use **SCOPE**.
- A shot lands instantly and takes anyone out with **one shot at any distance**. It needs 1.3 seconds to reload, shown by the bar in the scope. Walls stop it.

## Building and the big map

- **Z** wall, **X** floor, **C** ramp, **V** roof (press the same key again to get your gun back). On a controller, **Triangle / Y** turns build mode on or off and **L1 / R1** or **D-pad left/right** change the piece. Floors and roofs cost 10 materials like walls; you can walk under them, stand on them, and build on top of them. Walk up a ramp and press **X** to continue with a floor at the same height.
- Fighters are drawn as **3D box characters** that turn with the way they face, with lit sides.

- Rooms made by 3.1.0 use a map about four times the classic size (3600×2400).
- Press **Q** (controller **Triangle / Y**, or the **Build** button) for build mode, **B** for an emote, **R** to reload, **Shift** to sprint, then shoot to place a wall on the grid in front of you. A blue preview shows the spot; red means it can't go there.
- Walls block movement and bullets and break after four hits. Each costs 10 materials. You start with 100, regain 5 per second up to 200, and get 30 per elimination.
- Press **E** for a ramp (DualSense **L1** swaps wall and ramp; the Build button steps through gun, wall and ramp). Walk up it; face up a ramp you're standing on to continue it one level higher (three levels at most). Pieces above the ground need something to rest on, and stay put if that is destroyed.
- Press **Space** (Cross, or **Jump**) to jump. Look up and down with the mouse, right stick or a swipe to aim at other heights. A jump from ramp height reaches the map's rooftops.
- There are no floor or roof pieces.
- Rooms made by older game versions keep that version's rules (2.0.0: classic map without building; 3.0.0: walls without ramps or jumping). Older versions can't join rooms with ramps and jumping.

## Multiplayer room controls

- The **Available Rooms** input opens a live list (`GET /api/rooms`). Click a named room and the password dialog appears. Players must type the password created by the host before joining.
- Host: enter a room name (3–16 valid characters) and a password (4–72 characters), then **Create Password Room**. Room passwords are hashed with a random salt using `scrypt` in server memory, not published in room list or snapshots.
- Bad passwords are throttled per WebSocket connection; no accounts or persistent data. As with any short shared password, choose a hard-to-guess secret; for internet-facing security use additional IP throttling, persistent auth and audit controls.
- Server address isn't displayed or requested during joining: only in the optional **Settings** panel. The 3D game always knows the Render URL when served or downloaded via Render.
- Password-protected 3D rooms never permit passwordless v1 clients to join.
- **Compatibility:** older unmodified 2D v1.0.0 and v1.1.0 clients may create/join separate **legacy, unprotected** room codes. These do **not** appear in the new protected-room browser. Older versions cannot access password-protected 3D rooms; legacy rooms should not be considered private.
- Max 12 players per room / up to 50 active rooms. Counts represent connected multiplayer players, including old versions, not fake player counts or local bots.

## Controls

| Input | Action |
| --- | --- |
| WASD | Forward, backward, strafe |
| Mouse (click arena to capture) | Look around and aim up or down; click/hold to shoot |
| Shift | Dash |
| P | Pause or resume offline solo |
| T | Switch between third-person and first-person view |
| 1 / 2 (or mouse wheel) | Rifle / sniper |
| Hold right click | Sniper scope |
| G | Dance |
| Space | Jump |
| Z (or Q, B) | Wall build mode on/off; click to place |
| X | Floor: a platform one level up, in the square ahead |
| C (or E) | Ramp build mode on/off; click to place |
| V | Roof: a cover over the square you stand in |
| PS5 DualSense left stick / right stick | Move / look |
| PS5 DualSense R2 / Cross / R1 / Options | Shoot or build / jump / dash / pause solo |
| PS5 DualSense Triangle | Build mode on/off (start game in the lobby) |
| Touch | Left virtual joystick, swipe to look and aim, Fire, Jump, Dash and Build |
| Fullscreen button | Request fullscreen; browser may restrict local files or embedded viewers |

DualSense standard Gamepad API is supported where browser/OS expose the controller. Adaptive triggers, advanced haptics, speaker, microphone, lightbar and native console support are **not included** in this web edition.

## Local testing

Needs Node 20+. In the extracted project run `npm install` and `npm start`. Open `http://localhost:10000/` and play. For multiplayer, open two tabs. Host room `TEST-01` with password `test1234` in tab 1. In tab 2 click Available Rooms, select `TEST-01`, enter `test1234`, and join. An incorrect password is rejected by the server.

A file:/// HTML can be opened for offline play where permitted; internet multiplayer requires network access and a deployed Render service. Some embedded file viewers don't allow WebSockets, fullscreen, or gamepad access; opening in a proper browser generally helps, subject to system restrictions.

## PlayStation 5 publishing

You **cannot** publish this browser HTML directly as a PS5 game. To publish, apply to PlayStation Partners at https://partners.playstation.net/, satisfy Sony's requirements, obtain approved SDK/devkit access, port into a Sony-supported native engine (e.g. Unity or Unreal with console support), implement certification/networking/controller integration, and submit for review. Approval is not guaranteed.

## Privacy and security limits

The game sends multiplayer gameplay input, display names and room passwords only to the configured Render server; the server doesn't log or return room passwords. Browser extensions with broad permissions can still inspect site content or traffic; ordinary websites cannot promise invisibility from installed extensions. TLS/WSS protects communication in transit but cannot hide it from software with privileges in the browser.

## License

MIT license for this project code. Older version archives contain the prior game releases from this project.
