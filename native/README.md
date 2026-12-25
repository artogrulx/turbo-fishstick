# Ridgeline Arena for Windows

A native build of the game: C++20, Win32, Direct3D 11. One `.exe`, no runtime to install.

## Build

Needs only [Zig](https://ziglang.org/download/) (it brings the Windows headers and libraries). Built with 0.17.1.

```bash
ZIG=/path/to/zig OUT=build ./build.sh
```

## Store edition

`EXTRA=-DRA_STORE OUT=build-store ./build.sh` leaves out the installer and the self-updater, for Steam or itch.io, which do both themselves.

## Release

Set `RA_VERSION` in `src/util.hpp`, build, and attach the same file to the GitHub release twice:

- `RidgelineArena.exe`: installed copies update themselves from this asset. The name must not change.
- `RidgelineArenaSetup.exe`: opens the installer, because its name contains "setup".

## Test switches

| Switch | What it does |
| --- | --- |
| `--screenshot f.bmp --scene menu` | draws a screen off-screen and saves it (`load`, `solo`, `map`, `multi`, `settings`, `fighter`, `setup`, `uninstall`) |
| `--scene shot1` to `shot5`, `art`, `art-hero`, `logo-black`, `logo-white` | store pictures, set up in `src/stage.hpp` (use with `--screenshot` and `--size`) |
| `--autotest --frames N` | plays a solo match by itself and logs frame times |
| `--server URL --room NAME --pass P [--join]` | with `--autotest`, plays online |
| `--install-to DIR`, `--remove-from DIR` | install or remove without windows |

The log is `%APPDATA%\Ridgeline Arena\log.txt`. To test updating, build with
`EXTRA='-DRA_FEED=L"http://127.0.0.1:8123/releases" -DRA_UPDATE_TEST'`.
