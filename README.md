# Cars: Fast as Lightning — Nintendo Switch port

Android 32-bit (armeabi-v7a) port of Cars: Fast as Lightning (Gameloft,
`com.gameloft.android.ANMP.GloftCAHM`) on the android32 runtime, as a 32-bit
NRO for sphaira 1.1.3 or newer (hbl32).

The port ships no game code and no game data. Put your own copy of the game's
APK in `sd:/switch/cars_nx/` (the first start unpacks `libCars.so` from it).
The game's data files stay in `sd:/switch/cars_nx/sdcard/data/com.gameloft.android.ANMP.GloftCAHM/files/`.

## Update from the old launcher version

1. Delete the old version in sphaira: **Homebrew > Cars: Fast as Lightning >
   Options > Delete**, and say yes to deleting its forwarder. That removes
   the old `exefs.nsp` and icon. The APK, the saves and `config.ini` stay.
2. Copy the new `cars_nx.nro` into `sd:/switch/cars_nx/`.
3. Start it from sphaira's Homebrew list, or make an icon: **sphaira >
   Homebrew > Cars: Fast as Lightning > Install Forwarder**.
4. Hold **+** and **-** together for a second to close the game and go back
   to sphaira (or to the HOME menu from the icon).

It needs sphaira 1.1.3 or newer, opened from its own forwarder (not from the
Album or hbmenu).

If the new NRO was already copied over the old one, the old icon still starts
the old version. Delete its `exefs.nsp` in sphaira under **Homebrew Options >
32-bit Programs**, then install the forwarder again.

With SaltyNX, Status Monitor shows the game's FPS and resolution.

Settings: `sd:/switch/cars_nx/config.ini`
Saves:    `sd:/switch/cars_nx/sdcard/data/com.gameloft.android.ANMP.GloftCAHM/files/`
Logs:     `sd:/switch/cars_nx/debug.log` and `crash.log`

## Install on the Switch

Copy these files to the SD card, keeping this layout:

```
sd:/switch/cars_nx/
├── cars_nx.nro
├── cars.apk
├── config.ini              (optional; created on first run)
└── sdcard/data/com.gameloft.android.ANMP.GloftCAHM/files/
    └── ... game data files ...
```

- `cars_nx.nro` is the port. `cars.apk` is your own copy of the game's APK;
  the first start unpacks `libCars.so` from it.
- The game data files go under `sdcard/data/com.gameloft.android.ANMP.GloftCAHM/files/`.
  The `sdcard` folder inside `Game/.../files/` is not copied (it is the
  external-storage copy and is not needed on the Switch).
- `config.ini` is optional; the game writes a default on first run.
  Settings: `sd:/switch/cars_nx/config.ini`.
- Saves: `sd:/switch/cars_nx/sdcard/data/com.gameloft.android.ANMP.GloftCAHM/files/`.
- Logs: `sd:/switch/cars_nx/debug.log` and `crash.log`.

## Controls

Touch screen: works as on the phone.

Gamepad (the pad sends touch events, the game's own on-screen buttons do the work):

| Input | Action |
|---|---|
| **A** or **ZL** (hold) | Gas pedal (bottom right). A also skips a dialog (SKIP button). |
| **+** (Start) | Pause button (top left, races only). |
| **Right stick** | QTE touch: push = finger down in the middle of the screen, tilt = swipe, back to the centre = finger up. |
| **Left stick** | Analog stick of the game (Android `AnalogicStickEvent`). |

The touch points are in game pixels (1280x720) and are set in `config.ini`
`[controls]`: `touch_pedal_x/y`, `touch_pause_x/y`, `touch_qte_x/y/r`.

## Build

```
./build.sh nro     # cars_nx.nro (android32 v2 runtime)
./build.sh         # 32-bit ExeFS cars_nx.nsp (for Ryujinx; old way)
```

The build runs in the android32 toolchain container (`runtime/tools/docker_build.sh`).
It needs:

- Docker with the image `ghcr.io/vita2hos/devcontainer/vita2hos:latest`.
- `libnx32` (https://github.com/aks796/libnx32) built next to the port folder, or
  `DCR_LIBNX32` pointing at its `prefix/` folder.
- `portlibs32/` (Mesa 32 for the renderer) in the port folder. Without it the
  build uses the null renderer.

The launcher (`launcher/`) is built with `runtime/launcher/build.sh` in the
`devkitpro/devkita64:latest` image, after the wrapper build.

## Contributors

- **muhilhammau** — port author.
- **aks796** (aks769) — android32 runtime that this port runs on.
- **Freebuff** — coding agent used to build the port.

## Layout

- `source/` - the port: JNI glue (`cars_java.c`), input (`cars_input.c`),
  GL/shims (`cars_glue.c`, `tasm_*.c`), settings table (`tasm_config.c`).
- `runtime/` - the android32 runtime (bionic, JNI, GL, audio, config engine).
- `launcher/` - the forwarder NRO.
- `tools/` - Ryujinx capture/run helpers and log scripts.
