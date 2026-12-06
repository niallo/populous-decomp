#!/usr/bin/env python3
"""
Build a single self-contained playable HTML page (build/web/populous.html)
from the reconstructed Amiga Populous C source code and retail data files
using Emscripten WebAssembly + Asyncify.
"""

import glob
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WEB_DIR = os.path.join(ROOT, "web")
OUT_DIR = os.path.join(ROOT, "build", "web")
STAGE_INC = os.path.join(OUT_DIR, "include")
STAGE_SRC = os.path.join(OUT_DIR, "src")


def stage_header():
    os.makedirs(STAGE_INC, exist_ok=True)
    h = open(os.path.join(ROOT, "include", "populous.h")).read()
    # Replace hardware INTENA register with extern variable & add 68k 2-byte struct packing
    h = h.replace(
        "#define INTENA (*(unsigned short *)0xDFF09A)",
        "extern unsigned short web_intena;\n#define INTENA web_intena\nextern void web_yield();",
    )
    # Palette & tcmap are 32 Amiga color words (16 playfield + 16 sprite colors)
    h = h.replace("extern short palette[16];", "extern short palette[32];")
    h = h.replace("extern short tcmap[16];", "extern short tcmap[32];")
    # Add missing forward declarations to avoid wasm-ld signature mismatches
    h = h.replace(
        "extern void do_place_funny();",
        "extern void do_place_funny();\nextern void place_people();",
    )
    # Remove K&R libc declarations that conflict with Emscripten sysroot builtins
    for fn in ["exit", "atoi", "strlen", "strcmp", "strcpy", "strcat", "sprintf"]:
        h = re.sub(rf"^extern\s+[\w\s\*]+?\b{fn}\(\);\s*$", "", h, flags=re.M)
    h = (
        "#include <stdlib.h>\n"
        "#include <string.h>\n"
        "#include <stdio.h>\n"
        "#pragma pack(push, 2)\n"
        + h
        + "\n#pragma pack(pop)\n"
    )
    with open(os.path.join(STAGE_INC, "populous.h"), "w") as f:
        f.write(h)


def stage_sources():
    os.makedirs(STAGE_SRC, exist_ok=True)
    staged = []
    for path in sorted(glob.glob(os.path.join(ROOT, "src", "*.c"))):
        name = os.path.basename(path)
        s = open(path).read()

        # 1. Fix main() signature and avoid dereferencing Amiga low-memory 0x42L
        if name == "amiga_sys.c":
            s = s.replace(
                "void main(argc, argv)\nshort argc;\nchar **argv;",
                "int main(int argc, char **argv)",
            )
            s = s.replace(
                "ptr = (short *)0x42L;\n        start_of_game = ptr[1];",
                "start_of_game = 0;",
            )
            s = s.replace("    closeall();\n}", "    closeall();\n    return 0;\n}")
            s = s.replace("void set_pri()\n{", "void set_pri(int p)\n{\n    (void)p;")

        if name == "main.c":
            s = s.replace("get_message(0);", "get_message();")
            s = s.replace("do_place_funny(start_seed & 3);", "do_place_funny(start_seed & 3, 0);")
        if name == "peeps.c":
            s = s.replace("do_place_funny(1);", "do_place_funny(1, 0);")

        # 2. Make in-place mutated string literals writable buffers
        if name == "gfx_audio.c":
            s = s.replace(
                'name = "sprites0.dat";',
                'static char spr_buf[] = "sprites0.dat"; name = spr_buf;',
            )
            s = s.replace(
                'name = "spr_320.dat";',
                'static char spr32_buf[] = "spr_320.dat"; name = spr32_buf;',
            )
        if name == "serial.c":
            s = "short try_serial();\n" + s
        if name == "io.c":
            s = "short pack_picture_bits();\n" + s
            s = s.replace(
                'name = "LAND0";',
                'static char land_buf[] = "LAND0"; name = land_buf;',
            )

        # 3. Inject web_yield() into tight busy-wait loops so browser event loop stays responsive
        s = re.sub(
            r"while\s*\(1\)\s*\{\s*if\s*\(!left_button\)\s*break;\s*\}",
            "while (1) { if (!left_button) break; web_yield(); }",
            s,
        )
        s = re.sub(
            r"while\s*\(1\)\s*\{\s*if\s*\(!left_button\s*\|\|\s*!right_button\)\s*break;\s*\}",
            "while (1) { if (!left_button || !right_button) break; web_yield(); }",
            s,
        )
        s = re.sub(
            r"while\s*\(left_button\)\s*;",
            "while (left_button) web_yield();",
            s,
        )
        s = s.replace(
            "} while (end_time > vbi_timer);",
            "    web_yield();\n    } while (end_time > vbi_timer);",
        )
        if name == "ui.c":
            s = s.replace(
                "        text(scr, x, y, buf);\n        if (keyboard()) {",
                "        text(scr, x, y, buf);\n        web_yield();\n        if (keyboard()) {",
            )

        out_path = os.path.join(STAGE_SRC, name)
        with open(out_path, "w") as f:
            f.write(s)
        staged.append(out_path)
    return staged


def main():
    # Step 1: Extract Hunk 1 data and retail assets
    subprocess.check_call([sys.executable, os.path.join(WEB_DIR, "extract_data.py")])

    # Step 2: Stage header and C sources
    stage_header()
    staged_c = stage_sources()

    # Step 3: Compile with Emscripten to a single self-contained HTML file
    out_html = os.path.join(OUT_DIR, "populous.html")
    cmd = [
        "emcc",
        "-O2",
        "-std=gnu99",
        f"-I{STAGE_INC}",
        "-Wno-implicit-int",
        "-Wno-implicit-function-declaration",
        "-Wno-return-type",
        "-Wno-int-conversion",
        "-Wno-incompatible-pointer-types",
        "-Wno-pointer-sign",
        "-Wno-deprecated-non-prototype",
        "-Wno-format",
        "-Wno-dangling-else",
        "-Wno-parentheses",
        "-sASYNCIFY=1",
        "-sASYNCIFY_STACK_SIZE=65536",
        "-sSINGLE_FILE=1",
        "-sALLOW_MEMORY_GROWTH=1",
        "-sEXPORTED_FUNCTIONS=['_main','_web_set_mouse','_web_set_shift','_web_push_key','_web_set_speed']",
        f"--shell-file={os.path.join(WEB_DIR, 'shell.html')}",
        *staged_c,
        os.path.join(OUT_DIR, "populous_data.c"),
        os.path.join(OUT_DIR, "populous_assets.c"),
        os.path.join(WEB_DIR, "hal.c"),
        "-o",
        out_html,
    ]
    print("Compiling Populous to single-file WebAssembly HTML...")
    subprocess.check_call(cmd)
    sz = os.path.getsize(out_html)
    print(f"SUCCESS: {out_html} ({sz:,} bytes / {sz / 1024:.1f} KB)")


if __name__ == "__main__":
    main()
