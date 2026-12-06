#!/usr/bin/env python3
"""
Extract initialized Hunk 1 globals, Hunk 0 icon/font data, and endian-prepared
retail Populous (Amiga) data files into C source files under build/web/.
"""

import json
import os
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RETAIL = os.path.join(ROOT, "build", "retail", "files")
OUT_DIR = os.path.join(ROOT, "build", "web")


def parse_hunk_exe(path):
    data = open(path, "rb").read()
    pos = 0

    def rd32():
        nonlocal pos
        v = struct.unpack_from(">I", data, pos)[0]
        pos += 4
        return v

    magic = rd32()
    assert magic == 0x3F3, f"Unexpected hunk magic {hex(magic)}"
    while True:
        n = rd32()
        if n == 0:
            break
        pos += n * 4
    num_hunks = rd32()
    first_hunk = rd32()
    last_hunk = rd32()
    sizes = [rd32() * 4 for _ in range(last_hunk - first_hunk + 1)]

    hunks = [b"" for _ in range(num_hunks)]
    relocs = [{} for _ in range(num_hunks)]
    symbols = [{} for _ in range(num_hunks)]

    hunk_idx = 0
    while pos < len(data):
        htype = rd32() & 0x3FFFFFFF
        if htype in (0x3E9, 0x3EA):
            n = rd32()
            hunks[hunk_idx] = data[pos : pos + n * 4]
            pos += n * 4
        elif htype == 0x3EB:
            rd32()
        elif htype == 0x3EC:
            while True:
                cnt = rd32()
                if cnt == 0:
                    break
                target = rd32()
                for _ in range(cnt):
                    off = rd32()
                    relocs[hunk_idx][off] = target
        elif htype == 0x3F0:
            while True:
                n = rd32()
                if n == 0:
                    break
                name = data[pos : pos + n * 4].rstrip(b"\x00").decode("latin1")
                pos += n * 4
                val = rd32()
                symbols[hunk_idx][name] = val
        elif htype == 0x3F2:
            hunk_idx += 1
        else:
            raise ValueError(f"Unknown hunk type {hex(htype)}")

    return hunks, relocs, symbols


def c_escape_str(b):
    out = ['"']
    for ch in b:
        if ch == 0x5C:
            out.append("\\\\")
        elif ch == 0x22:
            out.append('\\"')
        elif ch == 0x0A:
            out.append("\\n")
        elif ch == 0x0D:
            out.append("\\r")
        elif 32 <= ch < 127:
            out.append(chr(ch))
        else:
            out.append(f"\\x{ch:02x}")
    out.append('"')
    return "".join(out)


def read_cstr(buf, off):
    end = buf.index(0, off)
    return buf[off:end]


def fmt_byte_array(name, b, const=True):
    qual = "const " if const else ""
    lines = [f"{qual}unsigned char {name}[{len(b)}] = {{"]
    for i in range(0, len(b), 16):
        chunk = ", ".join(f"0x{x:02x}" for x in b[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def generate_populous_data(hunks, relocs, symbols):
    h0 = hunks[0]
    h1 = hunks[1]
    r1 = relocs[1]
    s1 = symbols[1]
    s0 = symbols[0]

    def rd16(off):
        return struct.unpack_from(">h", h1, off)[0]

    def rdu16(off):
        return struct.unpack_from(">H", h1, off)[0]

    def rd32(off):
        return struct.unpack_from(">i", h1, off)[0]

    def rd_str_ptr(off):
        val = struct.unpack_from(">I", h1, off)[0]
        if off in r1:
            target = r1[off]
            src = h0 if target == 0 else h1
            return c_escape_str(read_cstr(src, val))
        if val == 0:
            return "0"
        raise ValueError(f"Non-relocated pointer at Hunk1+0x{off:x}: 0x{val:x}")

    def rd_button(off):
        x, y, x2 = struct.unpack_from(">hhh", h1, off)
        raw = h1[off + 6 : off + 46]
        txt = ", ".join(f"0x{b:02x}" for b in raw)
        return f"{{ {x}, {y}, {x2}, {{ {txt} }} }}"

    def rd_stats(off):
        t, x, y = struct.unpack_from(">BBB", h1, off)
        p0, p1, p2 = struct.unpack_from(">BBB", h1, off + 3)
        shorts = struct.unpack_from(">14h", h1, off + 6)
        s_str = ", ".join(str(v) for v in shorts)
        return f"{{ {t}, {x}, {y}, {{ {p0}, {p1}, {p2} }}, {s_str}, 0, 0, 0 }}"

    def rd_funny(off):
        vals = struct.unpack_from(">6h", h1, off)
        return f"{{ {vals[0]}, {vals[1]}, {vals[2]}, {{ {vals[3]}, {vals[4]}, {vals[5]} }} }}"

    out = []
    out.append('#include "populous.h"')
    out.append("")

    # Hunk 0 binary tables: _icon_data (3840 B) and _font_data (4400 B)
    icon_off = s0["_icon_data"]
    font_off = s0["_font_data"]
    out.append(fmt_byte_array("icon_data", h0[icon_off : icon_off + 3840], const=True))
    out.append("")
    out.append(fmt_byte_array("font_data", h0[font_off : font_off + 4400], const=True))
    out.append("")

    # Initialized Hunk 1 scalars & structs
    # iff_bmhd
    bmhd = struct.unpack_from(">HHhhBBBBHBBhh", h1, s1["_iff_bmhd"])
    out.append(
        "struct s_bmhd iff_bmhd = { " + ", ".join(str(v) for v in bmhd) + " };"
    )
    out.append(f"char *PortName = {rd_str_ptr(s1['_PortName'])};")
    out.append(f"long screen_origin = {rd32(s1['_screen_origin'])}L;")
    out.append(f"short tempo = {rd16(s1['_tempo'])};")
    out.append(f"short music_off = {rd16(s1['_music_off'])};")
    out.append(f"short effect_off = {rd16(s1['_effect_off'])};")
    out.append(f"short serial_off = {rd16(s1['_serial_off'])};")
    out.append(f"short mode = {rd16(s1['_mode'])};")
    out.append(f"short surender = {rd16(s1['_surender'])};")
    out.append(f"short not_player = {rd16(s1['_not_player'])};")
    out.append(f"short last_tree = {rd16(s1['_last_tree'])};")
    out.append(f"short last_rock = {rd16(s1['_last_rock'])};")
    out.append(f"short baud_rate = {rd16(s1['_baud_rate'])};")
    out.append(f"short pointer = {rd16(s1['_pointer'])};")
    out.append(f"short game_mode = {rd16(s1['_game_mode'])};")
    out.append(f"short in_conquest = {rd16(s1['_in_conquest'])};")
    out.append(f"short tutorial_game_mode = {rd16(s1['_tutorial_game_mode'])};")
    out.append(f"short go_protect = {rd16(s1['_go_protect'])};")

    # Anti-piracy protection variables (matching retail values)
    out.append("long the_prot1 = 0;")
    out.append("long the_prot3 = 0;")
    out.append("long the_prot4 = 0;")
    out.append("long the_prot5 = 0;")

    # conquest
    c_vals = struct.unpack_from(">BBBBBBBBh", h1, s1["_conquest"])
    out.append(
        "struct s_conquest conquest = { " + ", ".join(str(v) for v in c_vals) + " };"
    )

    # Short arrays
    def emit_shorts(sym, count):
        off = s1["_" + sym]
        vals = struct.unpack_from(f">{count}h", h1, off)
        out.append(f"short {sym}[{count}] = {{ " + ", ".join(str(v) for v in vals) + " };")

    emit_shorts("b_rates", 17)
    emit_shorts("tend_x", 4)
    emit_shorts("tend_y", 4)
    emit_shorts("opposite", 8)
    emit_shorts("palette", 32)
    emit_shorts("to_delta", 9)
    emit_shorts("to_offset", 8)
    emit_shorts("offset_vector", 25)
    emit_shorts("dir_sprite", 9)
    emit_shorts("big_city", 9)
    emit_shorts("end_words", 5)
    emit_shorts("words", 20)

    # mana_values (11 longs)
    mv = struct.unpack_from(">11i", h1, s1["_mana_values"])
    out.append("long mana_values[11] = { " + ", ".join(f"{v}L" for v in mv) + " };")

    # funny[3]
    out.append("struct s_funny funny[3] = {")
    for i in range(3):
        out.append("    " + rd_funny(s1["_funny"] + i * 12) + ",")
    out.append("};")

    # stats[2], tutorial[2]
    out.append("struct s_stats stats[2] = {")
    out.append("    " + rd_stats(s1["_stats"]) + ",")
    out.append("    " + rd_stats(s1["_stats"] + 46) + ",")
    out.append("};")
    out.append("struct s_stats tutorial[2] = {")
    out.append("    " + rd_stats(s1["_tutorial"]) + ",")
    out.append("    " + rd_stats(s1["_tutorial"] + 46) + ",")
    out.append("};")

    # map_colour[72]
    mc = h1[s1["_map_colour"] : s1["_map_colour"] + 72]
    out.append(fmt_byte_array("map_colour", mc, const=False))

    # a_flat[180]
    af = h1[s1["_a_flat"] : s1["_a_flat"] + 180]
    out.append("char a_flat[180] = { " + ", ".join(str(struct.unpack("b", bytes([b]))[0]) for b in af) + " };")

    # blank, blank_box
    out.append(f"char blank[32] = {c_escape_str(read_cstr(h1, s1['_blank']))};")
    out.append(f"char blank_box[32] = {c_escape_str(read_cstr(h1, s1['_blank_box']))};")

    # Buttons
    out.append(f"struct s_button end_ok = {rd_button(s1['_end_ok'])};")
    out.append(f"struct s_button end_cancel = {rd_button(s1['_end_cancel'])};")

    def emit_buttons(sym, count):
        off = s1["_" + sym]
        out.append(f"struct s_button {sym}[{count}] = {{")
        for i in range(count):
            out.append("    " + rd_button(off + i * 46) + ",")
        out.append("};")

    emit_buttons("option_text", 14)
    emit_buttons("game_text", 17)
    emit_buttons("c_text", 15)
    emit_buttons("end_text", 7)
    emit_buttons("set_text", 11)
    emit_buttons("serial_text", 20)

    # String pointer tables
    def emit_str_table(sym, count):
        off = s1["_" + sym]
        out.append(f"char *{sym}[{count}] = {{")
        for i in range(count):
            out.append("    " + rd_str_ptr(off + i * 4) + ",")
        out.append("};")

    emit_str_table("g_text", 17)
    emit_str_table("con_text", 39)
    emit_str_table("start", 32)
    emit_str_table("end", 32)
    emit_str_table("mid", 32)

    # Zero-initialized BSS globals
    out.append("""
/* BSS Globals */
struct s_gfxbase *GfxBase = 0;
struct s_intuitionbase *IntuitionBase = 0;
struct s_process *my_task = 0;
struct s_interrupt dint;
struct s_interrupt serial_inter_1;
struct s_interrupt serial_inter_2;

void *sprite_data = 0;
void *sprite_data_32 = 0;
void *blk_data = 0;
void *back_scr = 0;
long screen_pointer[3];
long copper_list[3];
void *spare_cl = 0;
struct s_fib *fb = 0;
void *w_screen = 0;
void *d_screen = 0;
long work_screen = 0;
long a_sprite[8];
long sprite_list[8];
short tcmap[32];

short start_of_game = 0;
short sprites_in = 0;
short mouse_limit = 399;
short mousex = 160;
short mousey = 100;
short big_mousex = 320;
short big_mousey = 200;
short pal = 1;
short cur_x = 0;
short cur_y = 0;
short shift = 0;
short no_sprites = 0;
struct s_sprite sprite[64];

short seed = 0;
short start_seed = 0;
short ground_in = 0;

struct s_magnet magnet[2];
struct s_peep peeps[212];
struct s_serial serial;

struct s_ioaudio *ioas[4];
struct s_sound *drumkit = 0;
struct s_sample sams[40];
struct s_seq sequn[128];
unsigned short measln[64];
unsigned char *measures = 0;
unsigned char *curmeas = 0;
unsigned char *all_sample = 0;
unsigned long all_sample_length = 0;
long measure_length = 0;
unsigned short no_sounds = 0;
unsigned short curbeat = 0;
unsigned short curseq = 0;
unsigned short curtime = 0;
unsigned short seqlen = 0;
short Soundpri[4];
unsigned char allocationMap = 0;

short pause = 0;
short paint_map = 0;
short player = 0;
short no_peeps = 0;
short effect = 0;
short war = 0;
long score = 0;

short view_timer = 0;
short view_who = 0;
short old_view_who = 0;
short god_magnet = 0;
short devil_magnet = 0;
short funny_done = 0;
short battle_won[2];
short level_number = 0;
unsigned short game_turn = 0;
short right_button = 1;
short left_button = 1;
unsigned char inkey = 0;
unsigned char asckey = 0;
char drawer[64];
char filename[64];
long vbi_timer = 0;

short xoff = 0, yoff = 0;
short build_count = 0;
short xmin = 0, xmax = 0, ymin = 0, ymax = 0;
short ok_to_build = 0;
struct s_bitmap dummy_bitmap;
short land_checksum = 0;
short quick_io = 0;
unsigned char message[128];
short toggle = 0;
short bring_up_two = 0;
unsigned short use_modem = 0;
char login[64];
unsigned char sound_effect = 0;
short last_fire = 0;
short a_flat_block = 0;
short all_of_city = 0;
short cheat = 0;
short beat_two = 0;
short tempo_now = 0;
short saved = 0;
short new_map = 0;
short view_fight = 0;
short view_people = 0;
short walk_death = 0;
short population_add[11];
short mana_add[11];
short weapons_add[11];
short battle_add1[11];
short battle_add2[3];
short weapons_order[11];

unsigned char map_blk[4096];
unsigned char map_alt[4096];
unsigned char map_bk2[4096];
unsigned short map_steps[4096];
unsigned char map_who[4096];
short alt[65 * 65];
""")

    return "\n".join(out)


def swap16_inplace(buf, off, count):
    for i in range(count):
        p = off + i * 2
        buf[p], buf[p + 1] = buf[p + 1], buf[p]


def swap32_inplace(buf, off, count):
    for i in range(count):
        p = off + i * 4
        buf[p], buf[p + 1], buf[p + 2], buf[p + 3] = (
            buf[p + 3],
            buf[p + 2],
            buf[p + 1],
            buf[p],
        )


def prepare_land(raw):
    buf = bytearray(raw)
    # walk_death (1), population_add (11), mana_add (11), weapons_add (11),
    # battle_add1 (11), battle_add2 (3) = 48 shorts = 96 bytes
    swap16_inplace(buf, 0, 48)
    # 16 bytes map_colour (no swap), then 1 short at offset 112
    swap16_inplace(buf, 112, 1)
    # Remaining 0x8340 bytes are raw big-endian Amiga bitplanes (no swap)
    return bytes(buf)


def prepare_level_dat(raw):
    buf = bytearray(raw)
    for i in range(len(buf) // 10):
        swap16_inplace(buf, i * 10 + 8, 1)
    return bytes(buf)


def prepare_lord_pic(raw):
    buf = bytearray(raw)
    # 32000 bytes bitplanes, then 32 bytes tcmap (16 shorts)
    if len(buf) >= 32032:
        swap16_inplace(buf, 32000, 16)
    return bytes(buf)


def prepare_sound_file(raw):
    buf = bytearray(raw)
    # measln: 64 shorts at 0..127
    swap16_inplace(buf, 0, 64)
    # seqlen: 1 short at 128..129
    seqlen = struct.unpack_from(">H", raw, 128)[0]
    swap16_inplace(buf, 128, 1)
    pos = 130
    # sequn: seqlen * 2 shorts
    swap16_inplace(buf, pos, seqlen * 2)
    pos += seqlen * 4
    # measure_length: 1 long
    meas_len = struct.unpack_from(">I", raw, pos)[0]
    swap32_inplace(buf, pos, 1)
    pos += 4
    # measures: meas_len bytes (no swap)
    pos += meas_len
    # no_sounds: 1 short
    no_sounds = struct.unpack_from(">H", raw, pos)[0]
    swap16_inplace(buf, pos, 1)
    pos += 2
    # drumkit: no_sounds * s_sound (short period, short length, char vol, char idx, short cycles)
    for _ in range(no_sounds):
        swap16_inplace(buf, pos, 2)
        swap16_inplace(buf, pos + 6, 1)
        pos += 8
    # no_sams: 1 short
    no_sams = struct.unpack_from(">H", raw, pos)[0]
    swap16_inplace(buf, pos, 1)
    pos += 2
    # sams: no_sams * s_sample (short length, short repeat_off, long data)
    for _ in range(no_sams):
        swap16_inplace(buf, pos, 2)
        swap32_inplace(buf, pos + 4, 1)
        pos += 8
    # all_sample_length: 1 long
    all_len = struct.unpack_from(">I", raw, pos)[0]
    swap32_inplace(buf, pos, 1)
    pos += 4
    # all_sample: all_len bytes (signed 8-bit PCM, no swap)
    pos += all_len
    if pos + 2 <= len(buf):
        swap16_inplace(buf, pos, 1)
    return bytes(buf)


def generate_assets():
    asset_specs = [
        ("qaz.pic", lambda b: b),
        ("sprites0.dat", lambda b: b),
        ("spr_320.dat", lambda b: b),
        ("lord.pic", prepare_lord_pic),
        ("mouths.pic", lambda b: b),
        ("land0", prepare_land),
        ("land1", prepare_land),
        ("land2", prepare_land),
        ("land3", prepare_land),
        ("level.dat", prepare_level_dat),
        ("gmusic1", prepare_sound_file),
        ("gwords", prepare_sound_file),
    ]

    out = [
        "#include <stddef.h>",
        "",
        "typedef struct {",
        "    const char *name;",
        "    const unsigned char *data;",
        "    unsigned long size;",
        "} EmbeddedAsset;",
        "",
    ]

    entries = []
    total = 0
    for fname, prep in asset_specs:
        full = os.path.join(RETAIL, fname)
        raw = open(full, "rb").read()
        data = prep(raw)
        cname = "asset_" + fname.replace(".", "_")
        out.append(fmt_byte_array(cname, data, const=True))
        out.append("")
        entries.append((fname, cname, len(data)))
        total += len(data)

    out.append("const EmbeddedAsset embedded_assets[] = {")
    for fname, cname, sz in entries:
        out.append(f'    {{ "{fname}", {cname}, {sz}UL }},')
    out.append("    { 0, 0, 0 }")
    out.append("};")
    print(f"Packed {len(entries)} retail assets ({total:,} bytes total)")
    return "\n".join(out)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    hunks, relocs, symbols = parse_hunk_exe(os.path.join(RETAIL, "populous.prg"))
    with open(os.path.join(ROOT, "config", "bindings.json")) as f:
        bindings = json.load(f)
    for name, info in bindings.items():
        if info.get("target") == "populous.prg" and info.get("hunk") == 1:
            symbols[1].setdefault(name, int(info["offset"], 16))
    data_c = generate_populous_data(hunks, relocs, symbols)
    with open(os.path.join(OUT_DIR, "populous_data.c"), "w") as f:
        f.write(data_c)
    print(f"Wrote build/web/populous_data.c ({len(data_c):,} chars)")

    assets_c = generate_assets()
    with open(os.path.join(OUT_DIR, "populous_assets.c"), "w") as f:
        f.write(assets_c)
    print(f"Wrote build/web/populous_assets.c ({len(assets_c):,} chars)")


if __name__ == "__main__":
    main()
