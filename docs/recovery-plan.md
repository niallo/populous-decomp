# Populous (Amiga) C Source Recovery Plan

This document specifies the methodology, tooling, verification gates, and milestones for recovering the original C source code of *Populous* (Commodore Amiga, Bullfrog Productions, 1989 / Hit Squad 1993 budget re-release). The architecture is modeled directly on `darkreign-decomp`: pinned retail reference binaries, a single `./pop` CLI workbench, JSON claim/binding/profile ledgers, object-level byte and relocation comparison, a two-tier (`exact` and `behavioral`) admission policy, and optional multi-lane agent recovery.

---

## 1. Target Release & Pinned Retail Artifacts

The canonical reconstruction target is the **Hit Squad 1993 budget re-release (Populous v2.7, SPS #2898)**, uncracked and unstripped. Unlike the original 1989 release (which splits the game behind a 420-byte `populous.prg` loader and an obfuscated `DAD` blob), the Hit Squad 1993 disk ships both `populous` (launcher) and `populous.prg` (main game engine) as standard AmigaDOS Hunk executables, with `populous.prg`'s `HUNK_SYMBOL` table intact.

| Artifact | Size (bytes) | SHA-256 | Notes |
| --- | --- | --- | --- |
| `hs_amiga.zip` | 560,166 | `acd63260f67c6a8da298917fe184de23f0660885c78cb15e0373cc704ea41add` | Archive containing SPS #2898 IPF |
| `Populous.ipf` | 1,049,612 | `82dd5dbb9e3690e14d1ac1e83831c217b37f6ba125fe67a233973d637101e1ce` | SPS #2898 (CAPS encoderType=1, 80 tracks × 2 sides × 11 sectors) |
| Decoded ADF (`build/retail/populous_hs.adf`) | 901,120 | `d436254f2e228eddb643a5f2d64e6d164cf8163b184d155e56850ba46d65b120` | Pure-Python decoded 1,760-sector AmigaDOS OFS disk |
| `populous.prg` (main game engine) | 95,504 | `24aad78f9b4624c7434f1fd609910a7fff55a318a6741d823916108fa81ccb01` | Matches `src/populous_prg.asm` byte-for-byte |
| `populous` (launcher / intro) | 29,116 | `bc75cec70c7a243353bca0ad1c0e445925575d05cab0fd6d81c96a1fb0af27eb` | Matches `src/populous_main.asm` byte-for-byte |

All extracted binaries, disk images, game assets (`land0..3`, `sprites0.dat`, `spr_320.dat`, `level.dat`, `font.dat`, `*.pic`, `popsam`, `gmusic1`), object files, and third-party toolchains live under ignored `build/`.

---

## 2. Binary & Compiler Characterization

### Hunk Layout

- **`populous.prg`** (95,504 bytes):
  - **Hunk 0 (`HUNK_CODE`)**: 78,344 bytes (`0x13208`), 150 `HUNK_RELOC32` entries, **258 `HUNK_SYMBOL`** entries. Entry at offset `0` (`JMP _begin` → `$1241A`, or `$50602` in `populous_prg.asm`'s `$3E1E8` rebased view), followed immediately by `_main` at offset `6`.
  - **Hunk 1 (`HUNK_DATA`)**: 6,212 initialized bytes + 40,296 zero-filled tail = 46,508 bytes allocated (Aztec C merged DATA+BSS hunk, zeroed at startup by `_begin`), 245 `HUNK_RELOC32` entries, **216 `HUNK_SYMBOL`** entries.
  - **Hunk 2 (`HUNK_BSS`)**: 4 bytes (`__H2_end`).
  - **Function inventory**: 165 `LINK.W` C functions, ~35–40 hand-written 68k assembly routines (blitter/sprite/copper/mouse/VBI/serial/audio/compression), and standard Manx CRT + AmigaOS library stubs from `_strcpy`/`_begin` to `__H0_end`.

- **`populous`** (29,116 bytes):
  - **Hunk 0 (`HUNK_CODE`, CHIP)**: 27,944 bytes, 136 `HUNK_RELOC32` entries, stripped (no `HUNK_SYMBOL`).
  - **Hunk 1 (`HUNK_DATA`, CHIP)**: 536 initialized bytes + 28,784 zero-filled tail = 29,320 bytes allocated.
  - **Hunk 2 (`HUNK_BSS`)**: 4 bytes.
  - **Function inventory**: 56 `LINK.W` C functions + startup/CRT stubs.

### Original Compiler & ABI

Both executables were compiled with **Manx Aztec C68k (Amiga, v3.6a)**, established directly by the CRT startup in `populous.prg`:

- `MOVE.L #$4d414e58,(A0)` (`"MANX"` stack-guard sentinel in `__main`).
- `A5` frame pointer (`LINK.W A5,#-n` / `UNLK A5`).
- `A4` small-data base register (`_geta4: LEA _A4,A4`, data accessed as `(disp16,A4)` with `_A4` biased +32,766 bytes into Hunk 1).
- Small-code model (`JSR (func,PC)` for intra-hunk calls) and 16-bit `int` (default Aztec C68k without `+L`).
- Standard Manx runtime helpers: `_begin`, `__main`, `__cli_parse`, `__wb_parse`, `_mulu`, `_divs`, `_mods`, `_divu`, `_modu`, `__savsp`, `__stkbase`, `_Enable_Abort`, `___AllocMem`.

---

## 3. Toolchain Strategy (macOS Host)

Just as `darkreign-decomp` runs historical `CL.EXE` under `wibo`, we run historical **Manx Aztec C68k v3.6a** headlessly on macOS via **`vamos`** (from `amitools`, a fast user-mode 68k AmigaOS CLI emulator — no full UAE boot required):

| Role | Tool | Location / Invocation |
| --- | --- | --- |
| Primary matching C compiler | Manx Aztec C68k v3.6a (`cc`, `as`, `ln`, `c.lib`) | `build/toolchain/aztec36a/` invoked via `vamos` |
| 68k assembler / linker (reference & hand-asm) | `vasmm68k_mot`, `vlink` | Native macOS binaries (Homebrew / source build) |
| Reference disassembler | `ira` | Native macOS binary (verifies `src/*.cnf` → `src/*.asm`) |
| Host portability & sanity compiler | `clang` (macOS arm64) | Compiles portable C subsets & regression tools (`tools/`) |
| Full runtime verification | `FS-UAE` / `vAmiga` | Boots rebuilt `populous.prg` on a copy of the Hit Squad ADF |

Every compiler profile is recorded in `config/profiles.json` as an argv template with `{source}` and `{object}` placeholders, plus pinned SHA-256 hashes of the compiler binaries and exact flags (e.g., `aztec36a-small`, `aztec36a-noopt`, `vasm-hand-asm`, `clang-host-check`).

---

## 4. The `./pop` Workbench & Ledger Schema

All static analysis, compilation, comparison, coverage accounting, and linking run through a single repository-root Python CLI (`./pop`), keeping all retail-derived outputs in `build/`:

### Core Commands

- `./pop setup [--ipf PATH]` — Decodes `Populous.ipf` (pure Python), writes `build/retail/populous_hs.adf`, extracts `populous`, `populous.prg`, and all game assets, verifies SHA-256s, and seeds the hunk/symbol index in `build/index.json`.
- `./pop info` — Reports pinned artifacts, hunk layouts, and toolchain availability.
- `./pop asm <target> <offset> <size>` — Disassembles a span from `populous.prg` or `populous` with resolved symbol names and A4-relative annotations.
- `./pop xrefs <target> <symbol-or-offset>` / `./pop strings <target>` — Lists call/data xrefs and string literals.
- `./pop queue [--target prg|main] [--limit N]` — Ranks unclaimed functions (leaf-first / size-ordered) with caller/callee counts.
- `./pop compare <target> <offset> <size> <obj> <symbol> [--diff]` — Compares a compiled object function against retail bytes and relocations, printing a unified 68k instruction diff on mismatch.
- `./pop build [--source src/UNIT.c] [--jobs N] [--require-exact]` — Compiles recovered units with their pinned profiles and verifies all claimed functions.
- `./pop status` / `./pop coverage [--json] [--verify]` — Tracks byte coverage per hunk (`CODE`, `DATA`, `BSS`), separating `exact`, `behavioral`, `hand-asm`, and `crt/amigaos` totals.
- `./pop link` / `./pop compare-linked` / `./pop verify-image <candidate>` — Links all recovered objects + hand-asm + `c.lib` into a candidate Amiga Hunk executable and verifies body bytes, `A4` displacements, gap bytes, and `HUNK_RELOC32` sites.
- `./pop rename` / `./pop status --audit-names` — Renames symbols consistently across `src/`, `include/`, and `config/`, and rejects hex placeholder names (`sub_xxxx`, `var_xxxx`).

### Configuration Ledgers (`config/`)

- `config/claims.json` — Array of owned function spans:
  - `target` (`"populous.prg"` or `"populous"`), `offset` (hex hunk-0 byte offset), `size` (integer bytes), `symbol` (exact Aztec C symbol, e.g. `"_clear_map"`), `source` (repo-relative TU path), `profile`, `tier` (`"exact"` or `"behavioral"`), and `evidence`.
- `config/bindings.json` — Symbol-keyed map of external data/BSS/LVO addresses (`hunk`, `offset`, `a4_disp`, `evidence`), automatically seeded from the 474 retail `HUNK_SYMBOL` entries in `populous.prg`.
- `config/profiles.json` — Compiler/assembler command templates.
- `config/compile-only.json` — TUs compiled for header/type checking without claims yet.
- `config/match-evidence.json` & `config/coverage.json` — Cached verification receipts and whole-hunk interval coverage.

### Object-Level Comparator (`tools/amiga_obj.py`)

Unlike x86 PE/COFF (`REL32`/`DIR32`), Amiga 68k Aztec C objects use three relocation classes that the comparator must resolve and verify strictly against `config/bindings.json` and `config/claims.json`:

1. **PC-relative calls/branches (`JSR (sym,PC)` / `BSR.W`)** — 16-bit signed PC-relative displacement; verified by matching target symbol identity and addend.
2. **A4-relative small-data references (`(disp16,A4)`)** — 16-bit signed displacement relative to `_A4`; verified against the bound Hunk 1 symbol's retail `a4_disp`.
3. **32-bit absolute relocations (`RELOC32`)** — e.g. jump tables, function pointers, `PEA`/absolute addresses; verified against target hunk + offset + symbol identity.

Exactness requires matching length, every non-relocated opcode/operand byte, and every relocated operand's target symbol identity and addend.

---

## 5. Admission Policy & Code Standards

1. **Ordinary, idiomatic C89/K&R C only**: No inline assembly hacks, raw byte arrays, or padding tricks inside recovered C functions. Hand-written 68k routines (blitter, sprites, copper, VBI, audio, compression) live in `asm/` with a `vasm-hand-asm` profile (and may also have separate portable C reference implementations for host tools).
2. **Semantic naming & shared types**: Use the original Bullfrog symbol names from `populous.prg`'s `HUNK_SYMBOL` table. Recover real C structs (`Peep`, `Map`, `Level`, `Icon`, `Sound`, etc.) in `include/` rather than raw byte-offset punning. For the stripped `populous` launcher, assign semantic names backed by evidence and audit with `--audit-names`.
3. **Two-tier admission**:
   - **`exact`**: Byte-for-byte + relocation-identity match under the pinned Aztec C68k v3.6a profile.
   - **`behavioral`**: Complete, semantically verified C reconstruction that differs only in benign codegen (e.g., register allocation or branch polarity). Must record the semantic review, differing instructions, and ABI/dependency identities; tracked separately from `exact` totals; pinned to its reviewed output in `./pop build` and rejected by `./pop build --require-exact`.
4. **CRT & AmigaOS boundary**: Functions from `_strcpy`/`_begin` onward in `populous.prg` are Manx `c.lib` / AmigaOS stubs. They are accounted for as library spans in `coverage.json` and linked directly from `c.lib` rather than hand-decompiled.

---

## 6. Proposed Translation Unit Layout

Because `populous.prg` preserves symbols in original link order, we can partition the ~165 C functions cleanly into cohesive TUs:

| Module | Representative Original Symbols | Notes |
| --- | --- | --- |
| `src/main.c` | `_main`, `_rs`, `_closeall`, `_animate`, `_do_action` | Entry point, main loop, top-level dispatch |
| `src/amiga_sys.c` | `_openlibrary`, `_closelibrary`, `_setup_display`, `_create_mouse`, `_set_mouse`, `_setup_interrupt`, `_free_inter`, `_set_pri` | AmigaOS Exec/Intuition/Graphics & interrupt setup |
| `src/map.c` | `_clear_map`, `_make_alt`, `_make_thing`, `_raise_point`, `_lower_point`, `_make_map`, `_draw_map`, `_mod_map`, `_zoom_map`, `_rotate_all_map`, `_clear_all_map`, `_sculpt`, `_one_block_flat`, `_paint_the_map` | Heightmap, isometric projection, terrain sculpting |
| `src/peeps.c` | `_move_mana`, `_move_peeps`, `_move_explorer`, `_where_do_i_go`, `_move_magnet_peeps`, `_get_heading`, `_join_forces`, `_zero_population`, `_set_frame`, `_set_town`, `_do_battle`, `_battle_over`, `_set_battle`, `_join_battle`, `_do_magnet`, `_place_people`, `_place_first_people` | Walker/settlement/knight simulation & combat |
| `src/effects.c` | `_do_lower_point`, `_do_raise_point`, `_do_flood`, `_do_quake`, `_do_volcano`, `_set_magnet_to`, `_do_swamp`, `_do_knight`, `_do_war`, `_make_woods_rocks`, `_do_funny`, `_do_place_funny`, `_make_level` | Papal magnets, miracles, level generation |
| `src/ai.c` | `_devil_effect`, `_do_computer_effect`, `_set_devil_magnet` | Opponent god AI |
| `src/ui.c` | `_set_tend_icons`, `_set_mode_icons`, `_interogate`, `_show_the_shield`, `_set_temp_view`, `_requester`, `_toggle_button`, `_get_name`, `_save_load`, `_sort`, `_show_world`, `_game_options`, `_set_options`, `_options`, `_return_to_game`, `_start_game`, `_end_game`, `_won_conquest`, `_code`, `_decode`, `_waitfor` | HUD, menus, requesters, conquest progression |
| `src/serial.c` | `_setup_serial_interrupt`, `_free_serial_interrupt`, `_do_message`, `_get_a_message`, `_serial_message`, `_two_players`, `_try_serial`, `_check_cancel`, `_put_in_string`, `_set_baud_rate`, `_check_serial`, `_get_message`, `_clear_send`, `_write_full`, `_read_full` | Null-modem / serial 2-player networking |
| `src/io.c` | `_write_iff`, `_save_picture_body`, `_pack_picture_bits`, `_read_back_scr`, `_read_sprites`, `_load_ground`, `_read_lord`, `_read_mouth`, `_get_a_dir`, `_save_game`, `_checksum`, `_load_game` | File I/O, IFF ILBM writer, savegames |
| `src/gfx_audio.c` | `_drw_blk`, `_draw_it`, `_move_sprite`, `_clr_wsc`, `_copy_screen`, `_open_screen`, `_Setscreen`, `_swap_screens`, `_a_putpixel`, `_sprite_to_amiga`, `_free_amiga_sprites`, `_PlaySound`, `_setsound`, `_PlayMeas`, `_free_all_sounds`, `_open_channels`, `_close_channels`, `_load_sound`, `_kill_effect`, `_check_effect`, `_valid_move`, `_check_life`, `_keyboard` | C graphics/screen wrappers & Paula audio driver |
| `asm/*.asm` | `_pixel`, `_draw_icon`, `_draw_bar`, `_draw_sprite`, `_draw_s_32`, `_toggle_icon`, `_mouse`, `_setup_mouse`, `_vbi_timer`, `_make_copper`, `_reset_screen`, `_show_screen`, `_waittof`, `_change_palette`, `_convert_sprite`, `_insert_sprite`, `_draw_mouth`, `_move_pointer`, `_text`, `_set_serial`, `_r_ser_buff`, `_w_ser_buff`, `_read_serial`, `_write_serial`, `_long_asc`, `_word_asc`, `_uword_asc`, `_compress`, `_decompress`, `_icon_data`, `_font_data` | Hand-written 68k asm (assembled via `vasmm68k_mot`) |
| `src/launcher/*.c` | 56 stripped C functions in `populous` | Recovered after `populous.prg` establishes conventions |

---

## 7. Phased Milestones

1. **Phase 1 — Workbench & Reference Setup**:
   - Implement `./pop setup`, `./pop info`, `./pop asm`, `./pop xrefs`, `./pop queue`.
   - Decode `Populous.ipf` into `build/retail/`, extract both executables and all assets, seed `config/bindings.json` from the 474 `HUNK_SYMBOL` entries.
2. **Phase 2 — Aztec C68k Toolchain & Comparator**:
   - Install `amitools` (`vamos`), `vasmm68k_mot`, `vlink`, and stage Aztec C68k v3.6a in `build/toolchain/aztec36a/`.
   - Implement `tools/amiga_obj.py` and `./pop compare` + `./pop build`.
   - Match 3–5 probe functions (`_clear_map`, `_one_block_flat`, `_checksum`, `_set_pri`) to lock in exact compiler flags in `config/profiles.json`.
3. **Phase 3 — Core Data Structures & Full `populous.prg` Recovery**:
   - Reconstruct `include/populous.h` and `include/globals.h` from Hunk 1 symbols and field access patterns.
   - Recover all ~165 C functions TU-by-TU (single or multi-lane), plus assemble the hand-written 68k routines in `asm/`.
4. **Phase 4 — Host-Native Regression Harnesses (Apple Silicon)**:
   - Build native macOS CLI tests (`tools/pop-decompress`, `tools/pop-level-check`, `tools/pop-checksum`) against recovered C code and retail assets (`land0..3`, `level.dat`).
5. **Phase 5 — Full Relink, Launcher (`populous`) & Emulator Verification**:
   - Link complete `populous.prg` with Aztec `ln` + `c.lib`, verify via `./pop compare-linked` and `./pop verify-image`.
   - Recover the 56 C functions of the `populous` launcher.
   - Boot the rebuilt binaries on a test copy of the Hit Squad ADF in FS-UAE and verify full gameplay.
