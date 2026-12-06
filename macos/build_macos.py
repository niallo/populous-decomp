#!/usr/bin/env python3
"""
Build a native macOS application bundle (build/macos/Populous.app) from the
reconstructed Amiga Populous C source code and retail data files using Apple
Clang, AppKit (Cocoa), CoreGraphics, and AudioToolbox (CoreAudio).
"""

import glob
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAC_DIR = os.path.join(ROOT, "macos")
WEB_DIR = os.path.join(ROOT, "web")
OUT_DIR = os.path.join(ROOT, "build", "macos")
WEB_OUT = os.path.join(ROOT, "build", "web")
STAGE_INC = os.path.join(OUT_DIR, "include")
STAGE_SRC = os.path.join(OUT_DIR, "src")
APP_BUNDLE = os.path.join(OUT_DIR, "Populous.app")


INFO_PLIST = """<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>Populous</string>
    <key>CFBundleDisplayName</key>
    <string>Populous (Amiga)</string>
    <key>CFBundleIdentifier</key>
    <string>com.bullfrog.populous.amiga</string>
    <key>CFBundleVersion</key>
    <string>2.7</string>
    <key>CFBundleShortVersionString</key>
    <string>2.7</string>
    <key>CFBundleExecutable</key>
    <string>Populous</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>LSMinimumSystemVersion</key>
    <string>12.0</string>
</dict>
</plist>
"""


def stage_header():
    os.makedirs(STAGE_INC, exist_ok=True)
    h = open(os.path.join(ROOT, "include", "populous.h")).read()
    h = h.replace(
        "#define INTENA (*(unsigned short *)0xDFF09A)",
        "extern unsigned short mac_intena;\n#define INTENA mac_intena\nextern void mac_yield();",
    )
    h = h.replace("extern short palette[16];", "extern short palette[32];")
    h = h.replace("extern short tcmap[16];", "extern short tcmap[32];")
    h = h.replace("extern struct s_peep peeps[];", "extern struct s_peep peeps[212];")
    h = h.replace(
        "extern void do_place_funny();",
        "extern void do_place_funny();\nextern void place_people();",
    )
    for fn in ["exit", "atoi", "strlen", "strcmp", "strcpy", "strcat", "sprintf"]:
        h = re.sub(rf"^extern\s+[\w\s\*]+?\b{fn}\(\);\s*$", "", h, flags=re.M)
    h = (
        "#include <stdlib.h>\n"
        "#include <string.h>\n"
        "#include <stdio.h>\n"
        "#include <stdint.h>\n"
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

        if name == "amiga_sys.c":
            s = s.replace(
                "void main(argc, argv)\nshort argc;\nchar **argv;",
                "int populous_main(int argc, char **argv)",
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

        if name == "serial.c":
            s = "short try_serial();\n" + s

        if name == "gfx_audio.c":
            s = s.replace(
                'name = "sprites0.dat";',
                'static char spr_buf[] = "sprites0.dat"; name = spr_buf;',
            )
            s = s.replace(
                'name = "spr_320.dat";',
                'static char spr32_buf[] = "spr_320.dat"; name = spr32_buf;',
            )

        if name == "audio.c":
            # 64-bit safe reads for 32-bit on-disk fields & 8-byte on-disk s_sample entries
            s = s.replace(
                "Read(fh, &measure_length, 4L);",
                "{ uint32_t tmp_ml = 0; Read(fh, &tmp_ml, 4L); measure_length = (long)tmp_ml; }",
            )
            s = s.replace(
                "Read(fh, sams, (unsigned long)(unsigned short)(no_sams << 3));",
                "{ int si; for (si = 0; si < no_sams; si++) { uint32_t tmp_d = 0; Read(fh, &sams[si].length, 2L); Read(fh, &sams[si].repeat_off, 2L); Read(fh, &tmp_d, 4L); sams[si].data = (long)tmp_d; } }",
            )
            s = s.replace(
                "Read(fh, &all_sample_length, 4L);",
                "{ uint32_t tmp_al = 0; Read(fh, &tmp_al, 4L); all_sample_length = (unsigned long)tmp_al; }",
            )

        if name == "io.c":
            s = "short pack_picture_bits();\n" + s
            s = s.replace(
                'name = "LAND0";',
                'static char land_buf[] = "LAND0"; name = land_buf;',
            )
            # 64-bit safe native save/load sizes
            s = s.replace("0x20L", "(long)sizeof(magnet)")
            s = s.replace("!= 0x20", "!= (short)sizeof(magnet)")
            s = s.replace("0x1222L", "(long)sizeof(peeps)")
            s = s.replace("!= 0x1222", "!= (short)sizeof(peeps)")
            s = s.replace("0x2eL", "(long)sizeof(stats[0])")
            s = s.replace("!= 0x2e", "!= (short)sizeof(stats[0])")

        # Inject mac_yield() into tight busy-wait loops so input & frame updates stay live
        s = re.sub(
            r"while\s*\(1\)\s*\{\s*if\s*\(!left_button\)\s*break;\s*\}",
            "while (1) { if (!left_button) break; mac_yield(); }",
            s,
        )
        s = re.sub(
            r"while\s*\(1\)\s*\{\s*if\s*\(!left_button\s*\|\|\s*!right_button\)\s*break;\s*\}",
            "while (1) { if (!left_button || !right_button) break; mac_yield(); }",
            s,
        )
        s = re.sub(
            r"while\s*\(left_button\)\s*;",
            "while (left_button) mac_yield();",
            s,
        )
        s = s.replace(
            "} while (end_time > vbi_timer);",
            "    mac_yield();\n    } while (end_time > vbi_timer);",
        )
        if name == "ui.c":
            s = s.replace(
                "        text(scr, x, y, buf);\n        if (keyboard()) {",
                "        text(scr, x, y, buf);\n        mac_yield();\n        if (keyboard()) {",
            )

        out_path = os.path.join(STAGE_SRC, name)
        with open(out_path, "w") as f:
            f.write(s)
        staged.append(out_path)
    return staged


def main():
    # Step 1: Ensure Hunk 1 data and retail assets are extracted
    subprocess.check_call([sys.executable, os.path.join(WEB_DIR, "extract_data.py")])

    # Step 2: Stage header and C sources
    stage_header()
    staged_c = stage_sources()

    # Step 3: Create .app bundle skeleton
    macos_bin_dir = os.path.join(APP_BUNDLE, "Contents", "MacOS")
    os.makedirs(macos_bin_dir, exist_ok=True)
    with open(os.path.join(APP_BUNDLE, "Contents", "Info.plist"), "w") as f:
        f.write(INFO_PLIST)

    out_bin = os.path.join(macos_bin_dir, "Populous")

    # Step 4: Compile all C files + Objective-C AppKit/CoreAudio frontend
    xcode_sdk = "/Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
    sdk_flags = ["-isysroot", xcode_sdk] if os.path.isdir(xcode_sdk) else []
    cmd = [
        "clang",
        "-O2",
        *sdk_flags,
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
        "-Wno-unused-value",
        *staged_c,
        os.path.join(WEB_OUT, "populous_data.c"),
        os.path.join(WEB_OUT, "populous_assets.c"),
        os.path.join(MAC_DIR, "hal_macos.c"),
        os.path.join(MAC_DIR, "mac_app.m"),
        "-framework", "Cocoa",
        "-framework", "CoreGraphics",
        "-framework", "AudioToolbox",
        "-lpthread",
        "-o", out_bin,
    ]
    print("Compiling native macOS Populous.app...")
    subprocess.check_call(cmd)
    sz = os.path.getsize(out_bin)
    print(f"SUCCESS: {APP_BUNDLE}")
    print(f"Binary:  {out_bin} ({sz:,} bytes / {sz / 1024:.1f} KB)")


if __name__ == "__main__":
    main()
