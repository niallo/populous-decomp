# Populous (Amiga) C Source Reconstruction

An unofficial, non-commercial preservation and reverse-engineering research project reconstructing the original C source code of **`populous.prg`** — the main game engine of *Populous* (Commodore Amiga, Hit Squad 1993 budget release, v2.7, SPS #2898), originally developed by Bullfrog Productions (1989) and compiled with **Manx Aztec C68k v3.6a**.

> **Notice:** This repository contains **no** copyrighted retail binaries, disk images, game assets, screenshots, full disassembly listings, or third-party compiler binaries. A legally owned copy of *Populous* (Amiga, Hit Squad 1993 v2.7, SPS #2898) and Manx Aztec C68k v3.6a are required to verify builds.

## Status

| Target Binary | C Functions Recovered | Bytes Matched | Tier | Notes |
| --- | --- | --- | --- | --- |
| `populous.prg` (main engine) | **125 / 125 (100.00%)** | **57,168 / 57,168 B** | 100% `exact` (0 `behavioral`) | Excludes 47 hand-written 68k asm routines, 84 `c.lib`/AmigaOS stubs, and 1 inline data table |
| `populous` (launcher) | 0 / 35 (0.00%) | 0 / 10,804 B | — | Not yet reconstructed (also has 60 hand-written 68k asm routines) |

Every reconstructed C function in `populous.prg` compiles under Manx Aztec C68k v3.6a (`aztec36a-small` profile via `vamos`) to **100% byte-for-byte identical machine code and relocation identities** (`PC`-relative, `A4`-relative, and `RELOC32`) compared against the retail binary.

## Repository Layout

- `include/populous.h` — Shared game structs (`s_stats`, `s_magnet`, `s_peep`, `s_conquest`, `s_button`, `s_sprite`, `s_funny`, `s_ioaudio`, `s_bmhd`, `s_serial`), minimal AmigaOS structs, and global declarations.
- `src/main.c` — Main game loop and action dispatch (`_animate`, `_do_action`).
- `src/amiga_sys.c` — Entry point, library/display/mouse/interrupt setup and teardown (14 functions).
- `src/map.c` — Terrain generation, heightmap sculpting, and map rendering/zooming (11 functions).
- `src/effects.c` — Divine powers, disasters, sculpting, and level setup (19 functions).
- `src/peeps.c` — Walker, town, battle, and papal magnet simulation (13 functions).
- `src/ai.c` — Computer opponent decision-making and magnet placement (3 functions).
- `src/ui.c` — HUD icons, requesters, text input, level code encode/decode, and options (20 functions).
- `src/menus.c` — Shield status display, end-of-game scoreboard, and conquest victory sequence (3 functions).
- `src/dialogs.c` — Save/load file requester, conquest world selector, and game setup menu (3 functions).
- `src/io.c` — Save/load serialization, IFF screenshot writer, directory scanning, and debug display (9 functions).
- `src/gfx_audio.c` — Screen/copper/sprite loading and Amiga bitplane helpers (11 functions).
- `src/audio.c` — Paula 4-channel audio driver and music sequencer (9 functions).
- `src/serial.c` — Two-player null-modem / serial link protocol and lobby (8 functions).
- `config/` — Claim offsets/sizes (`claims.json`), `A4` small-data bindings (`bindings.json`), and compiler profiles (`profiles.json`).
- `pop` & `tools/` — Python build, Manx `.o` parser, Hunk comparator, and verification CLI.
- `web/` — Emscripten WebAssembly single-HTML browser port (`build_web.py`, `extract_data.py`, `hal.c`, `shell.html`).
- `macos/` — Native macOS `arm64` Cocoa/CoreGraphics/CoreAudio application bundle port (`build_macos.py`, `hal_macos.c`, `mac_app.m`).
- `docs/recovery-plan.md` — Reconstruction methodology, coordinate spaces, and toolchain notes.

## Verifying the Build Locally

### Prerequisites
1. **Python 3** with `amitools` (`vamos`) installed in a local `.venv/` (or on `PATH`).
2. **Retail copy of *Populous*** (Amiga, Hit Squad 1993 v2.7, SPS #2898) extracted to `build/retail/files/populous.prg` (and `populous`).
3. **Manx Aztec C68k v3.6a** installed under `build/aztec/` (`bin/cc`, `bin/as`, `bin/ln`, `bin/obd`, `include/`, `lib/`).
4. *(Optional, for `./pop status`, `./pop asm`, `./pop queue`)* Local 68k disassembly listings at `src/populous_prg.asm` and `src/populous_main.asm` (ignored by `.gitignore`; can be generated from your retail binary with `ira` or referenced from [tetracorp/populous](https://github.com/tetracorp/populous)).

### Commands

```bash
# Compile all 13 C translation units under Aztec C68k v3.6a and verify 100% exact match
./pop build --require-exact --jobs 4

# Build and diff a single translation unit
./pop build --source src/map.c --diff

# Audit symbol names (verifies zero hex placeholders in claims/bindings)
./pop status --audit-names
```

See [docs/recovery-plan.md](docs/recovery-plan.md) for detailed setup and architecture documentation.

## Building Playable Ports (Requires Your Own Retail Files)

Both ports compile the reconstructed C engine (`src/*.c`) against your own extracted retail files under gitignored `build/retail/files/` (`populous.prg`, `qaz.pic`, `sprites0.dat`, `spr_320.dat`, `lord.pic`, `mouths.pic`, `land0`–`land3`, `level.dat`, `gmusic1`, `gwords`). No retail binaries or game assets are included in this repository.

### Browser / WebAssembly (`web/`)

Requires **Python 3** and **Emscripten (`emcc`)** (`brew install emscripten` on macOS, or via [emsdk](https://emscripten.org/docs/getting_started/downloads.html)):

```bash
python3 web/build_web.py
open build/web/populous.html      # Single self-contained HTML (~650 KB)
```

### Native macOS App (`macos/`)

Requires **Xcode / Apple Clang** and **Python 3** on macOS (uses native AppKit, CoreGraphics, and AudioToolbox — zero third-party runtime dependencies):

```bash
python3 macos/build_macos.py
open build/macos/Populous.app
```

## Licensing & Legal

- **Tooling, ports & docs:** Original scripts, frontends, HAL shims, and documentation (`pop`, `tools/`, `web/`, `macos/`, `docs/recovery-plan.md`) are licensed under the MIT License — see [LICENSE-TOOLING](LICENSE-TOOLING).
- **Reconstructed game code (`src/`, `include/`):** *Populous* is © 1989 Bullfrog Productions / Electronic Arts. No copyright ownership is claimed and no open-source license is granted over the reconstructed game code. This repository is provided strictly for non-commercial historical preservation and educational research.
- **Acknowledgments:** Reference symbol analysis and Amiga reverse-engineering background drew on [Exploring Populous](https://tetracorp.github.io/populous/) (`tetracorp/populous`).
