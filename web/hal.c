#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <emscripten.h>

#pragma pack(push, 2)
#include "populous.h"
#pragma pack(pop)

/* Externs from populous_data.c and populous_assets.c */
extern const unsigned char icon_data[3840];
extern const unsigned char font_data[4400];

typedef struct {
    const char *name;
    const unsigned char *data;
    unsigned long size;
} EmbeddedAsset;

extern const EmbeddedAsset embedded_assets[];

/* Extra globals referenced by _mouse VBI */
short mmousex = 160;
short mmousey = 100;
short music_now = 0;
short music_div = 10;
short sound_in = 0;

/* Dummy INTENA target */
unsigned short web_intena = 0;

/* Track active copper list / displayed screen & palette */
typedef struct {
    unsigned char *screen;
    short *pal;
    long sprite_ptr;
} WebCopper;

static WebCopper *active_copper = 0;
static short active_cursor_sprite = 0x44;
static uint32_t rgba_fb[320 * 200];

/* Input state updated from JS */
static volatile int js_mouse_x = 160;
static volatile int js_mouse_y = 100;
static volatile int js_left_down = 0;
static volatile int js_right_down = 0;
static volatile int js_shift_down = 0;
static volatile int js_speed_ms = 20;

/* Keyboard ring buffer: stores Amiga raw keycodes (0..0x5F) or special inkey values */
#define KEYQ_SIZE 32
static unsigned char keyq_raw[KEYQ_SIZE];
static unsigned char keyq_asc[KEYQ_SIZE];
static int keyq_head = 0;
static int keyq_tail = 0;

/* Forward declarations of C functions in src/ */
extern void PlayMeas();
extern void debug();

/* ---- Emscripten JS bridge ---- */

EM_JS(void, js_blit_rgba, (const uint32_t *ptr), {
    if (window.popBlitFrame) {
        window.popBlitFrame(HEAPU8.subarray(ptr, ptr + 320 * 200 * 4));
    }
});

EM_JS(void, js_audio_play, (int chan, const unsigned char *data, int len, int period, int vol, int cycles), {
    if (window.popAudioPlay) {
        window.popAudioPlay(chan, HEAP8.subarray(data, data + len), period, vol, cycles);
    }
});

EM_JS(void, js_audio_stop, (int chan), {
    if (window.popAudioStop) {
        window.popAudioStop(chan);
    }
});

EM_JS(int, js_audio_done, (int chan), {
    if (window.popAudioDone) {
        return window.popAudioDone(chan) ? 1 : 0;
    }
    return 1;
});

/* Exported input setters called from JS event handlers */
EMSCRIPTEN_KEEPALIVE
void web_set_mouse(int x, int y, int left, int right) {
    if (x < 0) x = 0;
    if (x > 319) x = 319;
    if (y < 0) y = 0;
    if (y > 199) y = 199;
    js_mouse_x = x;
    js_mouse_y = y;
    js_left_down = left;
    js_right_down = right;
}

EMSCRIPTEN_KEEPALIVE
void web_set_shift(int down) {
    js_shift_down = down ? 1 : 0;
    shift = js_shift_down;
}

EMSCRIPTEN_KEEPALIVE
void web_push_key(int inkey_val, int asc_val) {
    int next = (keyq_head + 1) % KEYQ_SIZE;
    if (next != keyq_tail) {
        keyq_raw[keyq_head] = (unsigned char)inkey_val;
        keyq_asc[keyq_head] = (unsigned char)asc_val;
        keyq_head = next;
    }
}

EMSCRIPTEN_KEEPALIVE
void web_set_speed(int ms) {
    if (ms < 4) ms = 4;
    if (ms > 100) ms = 100;
    js_speed_ms = ms;
}

/* ---- Big-endian helpers for Amiga bitplane memory ---- */

static inline uint16_t rd16be(const unsigned char *p) {
    return ((uint16_t)p[0] << 8) | p[1];
}

static inline void wr16be(unsigned char *p, uint16_t v) {
    p[0] = (unsigned char)(v >> 8);
    p[1] = (unsigned char)(v & 0xFF);
}

static inline uint32_t rd32be(const unsigned char *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static inline void wr32be(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)(v & 0xFF);
}

static inline uint32_t ror32(uint32_t v, unsigned int n) {
    n &= 31;
    return n ? ((v >> n) | (v << (32 - n))) : v;
}

/* ---- Render 4-bitplane Amiga screen + hardware cursor to RGBA32 ---- */

static inline uint32_t amiga_color_to_rgba(short c) {
    uint32_t r = ((c >> 8) & 0xF) * 17;
    uint32_t g = ((c >> 4) & 0xF) * 17;
    uint32_t b = (c & 0xF) * 17;
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}

static void render_present(void) {
    if (!active_copper || !active_copper->screen)
        return;

    const unsigned char *scr = active_copper->screen;
    const short *pal = active_copper->pal ? active_copper->pal : palette;
    uint32_t pal_rgba[16];
    uint32_t spr_rgba[16];
    int i, x, y;

    for (i = 0; i < 16; i++) {
        pal_rgba[i] = amiga_color_to_rgba(pal[i]);
        spr_rgba[i] = amiga_color_to_rgba(palette[16 + i]);
    }

    const unsigned char *p0 = scr;
    const unsigned char *p1 = scr + 0x1F40;
    const unsigned char *p2 = scr + 0x3E80;
    const unsigned char *p3 = scr + 0x5DC0;

    for (y = 0; y < 200; y++) {
        int row_byte = y * 40;
        uint32_t *dst = rgba_fb + y * 320;
        for (x = 0; x < 40; x++) {
            unsigned char b0 = p0[row_byte + x];
            unsigned char b1 = p1[row_byte + x];
            unsigned char b2 = p2[row_byte + x];
            unsigned char b3 = p3[row_byte + x];
            for (int bit = 7; bit >= 0; bit--) {
                int col = ((b0 >> bit) & 1)
                        | (((b1 >> bit) & 1) << 1)
                        | (((b2 >> bit) & 1) << 2)
                        | (((b3 >> bit) & 1) << 3);
                *dst++ = pal_rgba[col];
            }
        }
    }

    /* Composite 16x16 hardware mouse pointer sprite */
    if (sprite_data && active_cursor_sprite >= 0) {
        const unsigned char *sp = (const unsigned char *)sprite_data + active_cursor_sprite * 0xA0;
        int mx = mmousex;
        int my = mmousey;
        for (int sy = 0; sy < 16; sy++) {
            int dy = my + sy;
            if (dy < 0 || dy >= 200) continue;
            uint16_t sp0 = rd16be(sp + sy * 10 + 2);
            uint16_t sp1 = rd16be(sp + sy * 10 + 4);
            uint16_t sp2 = rd16be(sp + sy * 10 + 6);
            uint16_t sp3 = rd16be(sp + sy * 10 + 8);
            for (int sx = 0; sx < 16; sx++) {
                int dx = mx + sx;
                if (dx < 0 || dx >= 320) continue;
                int bit = 15 - sx;
                int c = ((sp0 >> bit) & 1)
                      | (((sp1 >> bit) & 1) << 1)
                      | (((sp2 >> bit) & 1) << 2)
                      | (((sp3 >> bit) & 1) << 3);
                if (c != 0) {
                    rgba_fb[dy * 320 + dx] = spr_rgba[c];
                }
            }
        }
    }

    js_blit_rgba(rgba_fb);
}

/* ---- VBI tick (mirrors _mouse in populous_prg.asm) ---- */

static void mouse_vbi_tick(void) {
    vbi_timer++;

    mmousex = (short)js_mouse_x;
    mmousey = (short)js_mouse_y;
    big_mousex = (short)(mmousex << 1);
    big_mousey = (short)(mmousey << 1);

    /* Left button: 0 = pressed, 0x40 = released, 2 = wait for release */
    short lraw = js_left_down ? 0 : 0x40;
    if (left_button != 0) {
        if (left_button == 2) {
            if (lraw != 0) {
                left_button = lraw;
                mousex = mmousex;
                mousey = mmousey;
            }
        } else {
            left_button = lraw;
            mousex = mmousex;
            mousey = mmousey;
        }
    }

    /* Right button: 0 = pressed, 0x400 = released, 2 = wait for release */
    short rraw = js_right_down ? 0 : 0x400;
    if (right_button != 0) {
        if (right_button == 2) {
            if (rraw != 0) {
                right_button = rraw;
                mousex = mmousex;
                mousey = mmousey;
            }
        } else {
            right_button = rraw;
            mousex = mmousex;
            mousey = mmousey;
        }
    }

    shift = (short)js_shift_down;

    /* Update active cursor sprite from pointer global */
    if (pointer >= 0 && pointer < 8 && a_sprite[pointer]) {
        active_cursor_sprite = *(short *)(uintptr_t)a_sprite[pointer];
    }

    /* Music & SFX / heartbeat (mirrors _mouse lines 19621-19673) */
    if (music_off && measures && drumkit) {
        music_now++;
        if (music_now >= music_div) {
            music_div = 10;
            PlayMeas();
            music_now = 0;
        }
    }
    if (effect_off && drumkit) {
        if (effect) {
            music_div = 40;
            PlaySound((unsigned short)effect, 2);
            PlaySound((unsigned short)effect, 3);
            effect = 0;
        } else if (!sound_in && tempo) {
            tempo_now++;
            if (tempo_now >= tempo) {
                PlaySound(0x47, 0);
                tempo_now = 0;
            } else if (tempo_now == tempo - beat_two) {
                PlaySound(0x48, 0);
            }
        }
    }
}

void web_yield(void) {
    mouse_vbi_tick();
    render_present();
    emscripten_sleep(js_speed_ms);
}

/* ========================================================================= */
/* 26 Hand-Written 68k Assembly Routines Reimplemented in Portable C         */
/* ========================================================================= */

/* 1. _newrand */
short newrand(void) {
    uint32_t d0 = (uint16_t)seed;
    d0 = (d0 * 0x24A1u + 0x24DFu) & 0x7FFFu;
    seed = (short)d0;
    return seed;
}

/* 2. _clr_wsc */
void clr_wsc(void) {
    memcpy(w_screen, back_scr, 32000);
}

/* 3. _copy_screen */
void copy_screen(void *src, void *dst) {
    memcpy(dst, src, 32000);
}

/* 4. _pixel */
void pixel(long scr_addr, int x, int y, int col) {
    if (x < 0 || x >= 320 || y < 0 || y >= 200)
        return;
    unsigned char *scr = (unsigned char *)(uintptr_t)scr_addr;
    int off = y * 40 + (x >> 3);
    unsigned char mask = (unsigned char)(1u << (7 - (x & 7)));
    for (int p = 0; p < 4; p++) {
        if ((col >> p) & 1)
            scr[off + p * 0x1F40] |= mask;
        else
            scr[off + p * 0x1F40] &= (unsigned char)~mask;
    }
}

/* 5. _draw_icon */
void draw_icon(void *scr_ptr, int x, int y, int icon_idx) {
    unsigned char *scr = (unsigned char *)scr_ptr + y * 40 + (x << 1);
    const unsigned char *src = icon_data + (icon_idx << 7);
    for (int r = 0; r < 16; r++) {
        scr[0] = src[0]; scr[1] = src[1];
        scr[0x1F40] = src[2]; scr[0x1F41] = src[3];
        scr[0x3E80] = src[4]; scr[0x3E81] = src[5];
        scr[0x5DC0] = src[6]; scr[0x5DC1] = src[7];
        src += 8;
        scr += 40;
    }
}

/* 6. _draw_bar */
static void draw_bar_rows(unsigned char *a0, int count, int col) {
    for (int i = 0; i < count; i++) {
        for (int p = 0; p < 4; p++) {
            if ((col >> p) & 1)
                a0[p * 0x1F40] |= 0x3C;
            else
                a0[p * 0x1F40] &= 0xC3;
        }
        a0 -= 40;
    }
}

void draw_bar(void *scr_ptr, int x, int y, int max_h, int val, int col) {
    unsigned char *a0 = (unsigned char *)scr_ptr + y * 40 + x;
    if (val < 0) val = 0;
    if (val > max_h) val = max_h;
    int rem = max_h - val;
    if (val > 0) {
        draw_bar_rows(a0, val, col);
        a0 -= val * 40;
    }
    if (rem > 0) {
        draw_bar_rows(a0, rem, 2);
    }
}

/* 7. _draw_sprite (16x16 masked 4-bitplane sprite) */
void draw_sprite(void *scr_ptr, int x, int y, int spr_idx) {
    if (y < 0 || y >= 200 || x < 0 || x >= 320 || !sprite_data)
        return;
    int rows = 16;
    if (y > 184) {
        rows = 200 - y;
        if (rows <= 0) return;
    }
    int clip_right = (x > 304) ? 1 : 0;
    int shift_bits = x & 15;
    unsigned char *dst = (unsigned char *)scr_ptr + y * 40 + ((x >> 4) << 1);
    const unsigned char *src = (const unsigned char *)sprite_data + spr_idx * 0xA0;

    for (int r = 0; r < rows; r++) {
        uint32_t m  = ror32(0xFFFF0000u | rd16be(src + 0), shift_bits);
        uint32_t p0 = ror32((uint32_t)rd16be(src + 2), shift_bits);
        uint32_t p1 = ror32((uint32_t)rd16be(src + 4), shift_bits);
        uint32_t p2 = ror32((uint32_t)rd16be(src + 6), shift_bits);
        uint32_t p3 = ror32((uint32_t)rd16be(src + 8), shift_bits);
        src += 10;

        wr16be(dst + 0x0000, (rd16be(dst + 0x0000) & (uint16_t)m) | (uint16_t)p0);
        wr16be(dst + 0x1F40, (rd16be(dst + 0x1F40) & (uint16_t)m) | (uint16_t)p1);
        wr16be(dst + 0x3E80, (rd16be(dst + 0x3E80) & (uint16_t)m) | (uint16_t)p2);
        wr16be(dst + 0x5DC0, (rd16be(dst + 0x5DC0) & (uint16_t)m) | (uint16_t)p3);

        if (!clip_right) {
            uint16_t mh  = (uint16_t)(m >> 16);
            wr16be(dst + 0x0002, (rd16be(dst + 0x0002) & mh) | (uint16_t)(p0 >> 16));
            wr16be(dst + 0x1F42, (rd16be(dst + 0x1F42) & mh) | (uint16_t)(p1 >> 16));
            wr16be(dst + 0x3E82, (rd16be(dst + 0x3E82) & mh) | (uint16_t)(p2 >> 16));
            wr16be(dst + 0x5DC2, (rd16be(dst + 0x5DC2) & mh) | (uint16_t)(p3 >> 16));
        }
        dst += 40;
    }
}

/* 8. _draw_s_32 (32x32 masked 4-bitplane sprite) */
void draw_s_32(void *scr_ptr, int x, int y, int spr_idx) {
    if (y < 0 || y >= 200 || x < 0 || x >= 320 || !sprite_data_32)
        return;
    int rows = 32;
    if (y >= 168) {
        rows = 200 - y;
        if (rows <= 0) return;
    }
    int shift_bits = x & 15;
    int word_x = x >> 4;
    unsigned char *dst_row = (unsigned char *)scr_ptr + y * 40 + (word_x << 1);
    const unsigned char *src = (const unsigned char *)sprite_data_32 + spr_idx * 0x280;

    for (int r = 0; r < rows; r++) {
        for (int half = 0; half < 2; half++) {
            uint32_t m  = ror32(0xFFFF0000u | rd16be(src + 0), shift_bits);
            uint32_t p0 = ror32((uint32_t)rd16be(src + 2), shift_bits);
            uint32_t p1 = ror32((uint32_t)rd16be(src + 4), shift_bits);
            uint32_t p2 = ror32((uint32_t)rd16be(src + 6), shift_bits);
            uint32_t p3 = ror32((uint32_t)rd16be(src + 8), shift_bits);
            src += 10;

            int wx = word_x + half;
            if (wx >= 0 && wx < 20) {
                unsigned char *d = dst_row + half * 2;
                wr16be(d + 0x0000, (rd16be(d + 0x0000) & (uint16_t)m) | (uint16_t)p0);
                wr16be(d + 0x1F40, (rd16be(d + 0x1F40) & (uint16_t)m) | (uint16_t)p1);
                wr16be(d + 0x3E80, (rd16be(d + 0x3E80) & (uint16_t)m) | (uint16_t)p2);
                wr16be(d + 0x5DC0, (rd16be(d + 0x5DC0) & (uint16_t)m) | (uint16_t)p3);
            }
            if (wx + 1 >= 0 && wx + 1 < 20) {
                unsigned char *d = dst_row + (half + 1) * 2;
                uint16_t mh = (uint16_t)(m >> 16);
                wr16be(d + 0x0000, (rd16be(d + 0x0000) & mh) | (uint16_t)(p0 >> 16));
                wr16be(d + 0x1F40, (rd16be(d + 0x1F40) & mh) | (uint16_t)(p1 >> 16));
                wr16be(d + 0x3E80, (rd16be(d + 0x3E80) & mh) | (uint16_t)(p2 >> 16));
                wr16be(d + 0x5DC0, (rd16be(d + 0x5DC0) & mh) | (uint16_t)(p3 >> 16));
            }
        }
        dst_row += 40;
    }
}

/* 9. _toggle_icon (XOR diamond highlight on plane 0) */
void toggle_icon(void *scr_ptr, int x, int y, int base_off) {
    static const uint32_t diamond[16] = {
        0x00000000u, 0x0000c000u, 0x0003f000u, 0x000ffc00u,
        0x003fff00u, 0x00ffffc0u, 0x03fffff0u, 0x0ffffffcu,
        0x3fffffffu, 0x0ffffffcu, 0x03fffff0u, 0x00ffffc0u,
        0x003fff00u, 0x000ffc00u, 0x0003f000u, 0x0000c000u
    };
    int off = (int)(uint16_t)(x * 0x142 + y * 0x13E + base_off);
    unsigned char *a0 = (unsigned char *)scr_ptr + off;
    for (int r = 0; r < 16; r++) {
        wr32be(a0, rd32be(a0) ^ diamond[r]);
        a0 += 40;
    }
}

/* 10. _draw_it + SUB_49938 + SUB_49B90 + _move_sprite */
static void drw_blk_internal(short x, short y, short alt_px, short blk_idx) {
    long off = screen_origin + (long)(x * 2) - (long)(y * 2)
             + (long)(x * 320) + (long)(y * 320) - (long)(alt_px * 40);
    if (off < 0 || off + 23 * 40 + 4 > 8000 || !blk_data)
        return;
    unsigned char *dst = (unsigned char *)(uintptr_t)work_screen + off;
    const unsigned char *src = (const unsigned char *)blk_data + blk_idx * 0x1E0;
    for (int r = 0; r < 24; r++) {
        uint32_t m  = rd32be(src + 0);
        uint32_t p0 = rd32be(src + 4);
        uint32_t p1 = rd32be(src + 8);
        uint32_t p2 = rd32be(src + 12);
        uint32_t p3 = rd32be(src + 16);
        src += 20;
        wr32be(dst + 0x0000, (rd32be(dst + 0x0000) & m) | p0);
        wr32be(dst + 0x1F40, (rd32be(dst + 0x1F40) & m) | p1);
        wr32be(dst + 0x3E80, (rd32be(dst + 0x3E80) & m) | p2);
        wr32be(dst + 0x5DC0, (rd32be(dst + 0x5DC0) & m) | p3);
        dst += 40;
    }
}

static void draw_skirt_piece(unsigned char *dst, const unsigned char *src) {
    for (int r = 0; r < 16; r++) {
        uint16_t m  = rd16be(src + 0);
        uint16_t p0 = rd16be(src + 2);
        uint16_t p1 = rd16be(src + 4);
        uint16_t p2 = rd16be(src + 6);
        uint16_t p3 = rd16be(src + 8);
        src += 10;
        wr16be(dst + 0x0000, (rd16be(dst + 0x0000) & m) | p0);
        wr16be(dst + 0x1F40, (rd16be(dst + 0x1F40) & m) | p1);
        wr16be(dst + 0x3E80, (rd16be(dst + 0x3E80) & m) | p2);
        wr16be(dst + 0x5DC0, (rd16be(dst + 0x5DC0) & m) | p3);
        dst += 40;
    }
}

static void push_sprite_entry(short sx, short sy, short frame, short who, struct s_peep *p) {
    if (no_sprites >= 60) return;
    struct s_sprite *sp = &sprite[no_sprites++];
    sp->x = sx;
    sp->y = sy;
    sp->frame = frame;
    sp->who = who;

    if (view_who == who && no_sprites < 62) {
        sp = &sprite[no_sprites++];
        sp->x = sx + 8;
        sp->y = sy;
        sp->frame = 0x44;
        sp->who = who;
    }

    int pl = p->player;
    if (magnet[pl].pos && magnet[pl].pos == who && no_sprites < 63) {
        sp = &sprite[no_sprites++];
        sp->x = sx + 8;
        sp->y = sy;
        sp->frame = (short)(0x4A + pl);
        sp->who = who;
    }
}

static void move_sprite_internal(short gx, short gy, short alt_px_plus8, int map_idx) {
    short d0 = (short)(gx << 3);
    short d1 = (short)(gy << 3);
    short d5 = (short)(d0 + d1 - alt_px_plus8);
    d0 <<= 1;
    d1 <<= 1;
    short d4 = (short)(d0 - d1);

    unsigned char who_raw = map_who[map_idx];
    short peep_idx = (short)who_raw - 1;
    struct s_peep *p = &peeps[peep_idx];

    unsigned short d6_ok = p->flags & 0xF8;
    if ((short)p->player == player) {
        d6_ok = p->flags;
        if (p->timer != 0)
            d6_ok |= 1;
    }
    if (peep_idx < 0xD1) {
        ok_to_build |= (short)d6_ok;
    }

    unsigned char fl = p->flags;
    if (fl == 2 || (fl & 0x10)) {
        /* Walker or leader */
        if (p->frame >= 8) {
            debug();
            return;
        }
        int delta = p->move_delta;
        int target_idx = map_idx + delta;
        if (target_idx >= 0 && target_idx < 4096) {
            short diff = (short)((signed char)map_alt[map_idx] - (signed char)map_alt[target_idx]);
            d5 += (short)(diff * p->frame);
        }
        if (map_blk[map_idx] != 0x0F)
            d5 += 4;

        short dx = 0, dy = 0, frm = 8;
        if (delta == -65) {
            if (p->frame > 4 && (d0 == 0 || d1 == 0)) return;
            dx = 0; dy = -2; frm = 0;
        } else if (delta == -64) {
            if (p->frame > 4 && d1 == 0) return;
            dx = 2; dy = -1; frm = 2;
        } else if (delta == -63) {
            if (p->frame > 4 && (d0 == 0x70 || d1 == 0)) return;
            dx = 4; dy = 0; frm = 4;
        } else if (delta == 1) {
            if (p->frame > 4 && d0 == 0x70) return;
            dx = 2; dy = 1; frm = 6;
        } else if (delta == 65) {
            if (p->frame > 4 && (d0 == 0x70 || d1 == 0x70)) return;
            dx = 0; dy = 2; frm = 8;
        } else if (delta == 64) {
            if (p->frame > 4 && d1 == 0x70) return;
            dx = -2; dy = 1; frm = 10;
        } else if (delta == 63) {
            if (p->frame > 4 && (d0 == 0 || d1 == 0x70)) return;
            dx = -4; dy = 0; frm = 12;
        } else if (delta == -1) {
            if (p->frame > 4 && d0 == 0) return;
            dx = -2; dy = -1; frm = 14;
        }

        if (who_raw >= 0xD1) {
            frm = (short)p->opponent;
        } else if (fl & 0x10) {
            frm = (short)((game_turn & 3) + 0x5D);
            if (p->target) frm += 0x10;
            if (p->player) frm += 4;
        } else {
            if (p->target) frm += 0x20;
            if (p->player) frm += 0x10;
            frm += toggle;
        }

        d4 += (short)(dx * p->frame) + 0xB8;
        d5 += (short)(dy * p->frame) + 0x40;
        push_sprite_entry(d4, d5, frm, (short)who_raw, p);
    } else if (fl == 1) {
        /* Town flag */
        short frm = (short)(0x40 + toggle + (p->player ? 2 : 0));
        push_sprite_entry(d4 + 0xC0, d5 + 0x40, frm, (short)who_raw, p);
    } else if ((fl & 0x20) || (fl & 0x40)) {
        /* Drowning / swamp */
        short frm = p->frame;
        if (p->target) frm += 0x18;
        if (p->player) frm += 2;
        push_sprite_entry(d4 + 0xC0, d5 + 0x40, frm, (short)who_raw, p);
    } else if (fl & 0x08) {
        /* Fire */
        sound_effect |= 0x08;
        push_sprite_entry(d4 + 0xC0, d5 + 0x40, p->frame, (short)who_raw, p);
    } else if (fl & 0x80) {
        /* Fight cloud */
        sound_effect |= 0x80;
        short frm = (short)((game_turn & 3) + 0x69);
        push_sprite_entry(d4 + 0xB8, d5 + 0x40, frm, (short)who_raw, p);
    } else {
        /* Idle / other */
        short frm = p->frame;
        if (p->target) frm += 0x20;
        if (p->player) frm += 4;
        push_sprite_entry(d4 + 0xC0, d5 + 0x40, frm, (short)who_raw, p);
    }
}

void draw_it(int x, int y) {
    int base = (y << 6) + x;
    for (short gy = 0; gy < 8; gy++) {
        for (short gx = 0; gx < 8; gx++) {
            int idx = base + (gy << 6) + gx;
            short blk = (short)(signed char)map_blk[idx];
            if (blk == 0 && toggle == 0)
                blk = 0x10;
            short alt_px = (short)((signed char)map_alt[idx] << 3);
            drw_blk_internal(gx, gy, alt_px, blk);

            alt_px += 8;
            short bk2 = (short)(signed char)map_bk2[idx];
            if (bk2 != 0)
                drw_blk_internal(gx, gy, alt_px, bk2);

            if (map_who[idx] != 0 && screen_origin == 0x0A16L) {
                move_sprite_internal(gx, gy, alt_px, idx);
            }

            if (devil_magnet && devil_magnet == idx)
                drw_blk_internal(gx, gy, alt_px, 0x2E);
            if (god_magnet && god_magnet == idx)
                drw_blk_internal(gx, gy, alt_px, 0x2D);
        }
    }

    /* Cutaway skirts along front-right (x=7, y=0..7) and front-left (x=7..0, y=7) */
    if (sprite_data) {
        int idx = base + 7;
        long off = screen_origin + 0x0A10;
        unsigned char *scr = (unsigned char *)(uintptr_t)work_screen;
        const unsigned char *right_art = (const unsigned char *)sprite_data + 0x3020;
        for (int j = 0; j < 8; j++) {
            int a = map_alt[idx];
            long cur = off;
            while (a > 0) {
                if (cur >= 0 && cur + 15 * 40 + 2 <= 8000)
                    draw_skirt_piece(scr + cur, right_art);
                cur -= 0x140;
                a--;
            }
            off += 0x13E;
            idx += 64;
        }
        idx -= 64;
        off -= 0x140;
        const unsigned char *left_art = (const unsigned char *)sprite_data + 0x2F80;
        for (int i = 0; i < 8; i++) {
            int a = map_alt[idx];
            long cur = off;
            while (a > 0) {
                if (cur >= 0 && cur + 15 * 40 + 2 <= 8000)
                    draw_skirt_piece(scr + cur, left_art);
                cur -= 0x140;
                a--;
            }
            off -= 0x142;
            idx -= 1;
        }
    }
}

/* 11. _draw_mouth */
void draw_mouth(void *scr_ptr, int x_bytes, int y, int height, int frame) {
    unsigned char *dst = (unsigned char *)scr_ptr + y * 40 + x_bytes;
    const unsigned char *src = (const unsigned char *)map_steps + frame * 0x348;
    for (int r = 0; r < height; r++) {
        memcpy(dst + 0x0000, src + 0, 6);
        memcpy(dst + 0x1F40, src + 6, 6);
        memcpy(dst + 0x3E80, src + 12, 6);
        memcpy(dst + 0x5DC0, src + 18, 6);
        src += 24;
        dst += 40;
    }
}

/* 12. _text (8x8 masked 4-bitplane bitmap font) */
void text(void *scr_ptr, int x, int y, const char *str) {
    unsigned char *base = (unsigned char *)scr_ptr + y * 40 + (x >> 3);
    unsigned char *line = base;
    unsigned char *dst = base;
    while (*str) {
        unsigned char ch = (unsigned char)*str++;
        if (ch == '\n') {
            line += 0x140;
            dst = line;
            continue;
        }
        if (ch < 0x20) continue;
        int glyph = ch - 0x20;
        if (glyph >= 110) glyph = 0;
        const unsigned char *g = font_data + glyph * 40;
        unsigned char *p = dst;
        for (int r = 0; r < 8; r++) {
            unsigned char m = *g++;
            p[0x0000] = (p[0x0000] & m) | *g++;
            p[0x1F40] = (p[0x1F40] & m) | *g++;
            p[0x3E80] = (p[0x3E80] & m) | *g++;
            p[0x5DC0] = (p[0x5DC0] & m) | *g++;
            p += 40;
        }
        dst += 1;
    }
}

/* 13. _valid_move */
short valid_move(int pos, int delta) {
    if (delta == 0) return 0;
    short npos = (short)(pos + delta);
    if (npos < 0 || npos >= 0x1000) return 1;
    short dx = (short)(delta & 0x3F);
    if (dx > 3) dx |= (short)0xFFC0;
    short nx = (short)((pos & 0x3F) + dx);
    if (nx < 0 || nx > 63) return 1;
    unsigned char blk = map_blk[npos];
    if (blk == 0x00) return 3;
    if (blk == 0x2F) return 2;
    return 0;
}

/* 14. _check_life */
short check_life(int who, int pos) {
    unsigned char farm_blk = (unsigned char)(who + 0x1F);
    short d4 = 0;
    all_of_city = 0;
    a_flat_block = 0;

    for (short d5 = 0; d5 < 17; d5++) {
        short delta = offset_vector[d5];
        short vm = valid_move(pos, delta);
        if (vm != 0) {
            if (vm == 2)
                d4 -= 15;
            continue;
        }
        short npos = pos + delta;
        if (map_blk[npos] == farm_blk) {
            if (d4 == 0) d4 = 50;
            d4 += 15;
        } else if (map_blk[npos] == 0x0F) {
            a_flat_block = 1;
            if (d4 == 0) d4 = 50;
            d4 += 15;
        } else {
            if (d5 == 0) return 0;
        }

        unsigned char b2 = map_bk2[npos];
        if (d5 < 9 && map_bk2[pos] == 0x2A && b2 >= 0x29 && b2 <= 0x2C) {
            all_of_city++;
            continue;
        }
        if (d5 != 0 && b2 > 0x20 && b2 <= 0x2C) {
            return 0;
        }
    }

    if (d4 < 35) d4 = 0;
    if (d4 == 0x131) d4 = 0x0BEA;
    return d4;
}

/* 15 & 16. _long_asc, _word_asc */
void long_asc(char *buf, long val) {
    sprintf(buf, "%ld", val);
}

void word_asc(char *buf, int val) {
    sprintf(buf, "%d", (int)(short)val);
}

/* 17 & 18. _compress, _decompress */
short compress(unsigned char *p) {
    unsigned short v = ((unsigned short)(p[0] & 0x0F) << 12)
                     | ((unsigned short)(p[1] & 0x3F) << 6)
                     | ((unsigned short)(p[2] & 0x3F));
    return (short)v;
}

void decompress(unsigned char *p, int val) {
    unsigned short v = (unsigned short)val;
    p[2] = (unsigned char)(v & 0x3F);
    p[1] = (unsigned char)((v >> 6) & 0x3F);
    p[0] = (unsigned char)((v >> 12) & 0x0F);
}

/* 19. _keyboard */
short keyboard(void) {
    inkey = 0;
    asckey = 0;
    if (keyq_tail != keyq_head) {
        inkey = keyq_raw[keyq_tail];
        asckey = keyq_asc[keyq_tail];
        keyq_tail = (keyq_tail + 1) % KEYQ_SIZE;
        return (short)asckey;
    }
    return 0;
}

/* 20 & 21. _mouse, _setup_mouse */
void mouse(void) {
    mouse_vbi_tick();
}

void setup_mouse(void) {
    music_div = 10;
}

/* 22-26. _make_copper, _reset_screen, _show_screen, _convert_sprite, _insert_sprite */
void make_copper(long cl_addr, long scr_addr, short *pal, long *spr_list, int depth) {
    (void)spr_list;
    (void)depth;
    WebCopper *wc = (WebCopper *)(uintptr_t)cl_addr;
    wc->screen = (unsigned char *)(uintptr_t)scr_addr;
    wc->pal = pal;
    wc->sprite_ptr = 0;
}

void reset_screen(void *copinit) {
    (void)copinit;
}

void show_screen(long cl_addr) {
    active_copper = (WebCopper *)(uintptr_t)cl_addr;
    web_yield();
}

void convert_sprite(int spr_idx, long dst_addr) {
    if (dst_addr) {
        *(short *)(uintptr_t)dst_addr = (short)spr_idx;
    }
}

void insert_sprite(long cl_addr, int slot, long spr_addr) {
    (void)cl_addr;
    if (slot == 0) {
        if (spr_addr) {
            active_cursor_sprite = *(short *)(uintptr_t)spr_addr;
            sprite_list[0] = spr_addr;
            sprite_list[1] = spr_addr + 0x48;
        } else {
            active_cursor_sprite = -1;
            sprite_list[0] = 0;
            sprite_list[1] = 0;
        }
    }
}

/* ========================================================================= */
/* AmigaOS Exec / DOS / Audio / Serial / C-Runtime Shims                     */
/* ========================================================================= */

static struct s_gfxbase dummy_gfxbase;
static struct s_intuitionbase dummy_intbase;
static struct s_process dummy_process;

void *AllocMem(long size, long flags) {
    (void)flags;
    if (size <= 0) size = 4;
    void *p = calloc(1, (size_t)size);
    return p;
}

void FreeMem(void *ptr, long size) {
    (void)size;
    free(ptr);
}

long AvailMem(long flags) {
    (void)flags;
    return 1024L * 1024L;
}

void *OpenLibrary(const char *name, long ver) {
    (void)ver;
    if (strcmp(name, "graphics.library") == 0) {
        dummy_gfxbase.DisplayFlags = 4; /* PAL */
        return &dummy_gfxbase;
    }
    if (strcmp(name, "intuition.library") == 0) {
        dummy_intbase.MouseX = 320;
        dummy_intbase.MouseY = 200;
        return &dummy_intbase;
    }
    return &dummy_gfxbase;
}

void CloseLibrary(void *lib) { (void)lib; }
void CloseWorkBench(void) {}

void *FindTask(void *name) {
    (void)name;
    return &dummy_process;
}

void AddIntServer(long num, struct s_interrupt *intr) { (void)num; (void)intr; }
void RemIntServer(long num, struct s_interrupt *intr) { (void)num; (void)intr; }
void SetIntVector(long num, struct s_interrupt *intr) { (void)num; (void)intr; }

void Delay(long ticks) {
    for (long i = 0; i < ticks; i++) {
        web_yield();
    }
}

void waittof(void) {
    web_yield();
}

void movmem(void *src, void *dst, int len) {
    memmove(dst, src, (size_t)len);
}

/* ---- Virtual AmigaDOS Filesystem (Embedded Assets + In-Memory Save Files) ---- */

#define MAX_SAVES 16
typedef struct {
    char name[64];
    unsigned char *data;
    unsigned long size;
    unsigned long cap;
    int used;
} RamFile;

static RamFile ram_files[MAX_SAVES];

typedef struct {
    int in_use;
    int is_write;
    const unsigned char *ro_data;
    unsigned long ro_size;
    RamFile *rw;
    unsigned long pos;
} VFile;

#define MAX_VFILES 16
static VFile vfiles[MAX_VFILES];

static const char *strip_amiga_path(const char *name) {
    const char *p = strrchr(name, ':');
    if (p) name = p + 1;
    p = strrchr(name, '/');
    if (p) name = p + 1;
    return name;
}

long Open(const char *name, long mode) {
    if (!name) return 0;
    const char *base = strip_amiga_path(name);

    int slot = -1;
    for (int i = 1; i < MAX_VFILES; i++) {
        if (!vfiles[i].in_use) { slot = i; break; }
    }
    if (slot < 0) return 0;

    if (mode == 1006L) {
        /* MODE_NEWFILE: open/create in RAM */
        RamFile *rf = 0;
        for (int i = 0; i < MAX_SAVES; i++) {
            if (ram_files[i].used && strcmp(ram_files[i].name, base) == 0) {
                rf = &ram_files[i];
                break;
            }
        }
        if (!rf) {
            for (int i = 0; i < MAX_SAVES; i++) {
                if (!ram_files[i].used) {
                    rf = &ram_files[i];
                    rf->used = 1;
                    strncpy(rf->name, base, 63);
                    rf->name[63] = 0;
                    break;
                }
            }
        }
        if (!rf) return 0;
        rf->size = 0;
        vfiles[slot].in_use = 1;
        vfiles[slot].is_write = 1;
        vfiles[slot].rw = rf;
        vfiles[slot].pos = 0;
        return (long)slot;
    }

    /* MODE_OLDFILE (1005): check RAM saves first, then embedded retail assets */
    for (int i = 0; i < MAX_SAVES; i++) {
        if (ram_files[i].used && strcasecmp(ram_files[i].name, base) == 0) {
            vfiles[slot].in_use = 1;
            vfiles[slot].is_write = 0;
            vfiles[slot].ro_data = ram_files[i].data;
            vfiles[slot].ro_size = ram_files[i].size;
            vfiles[slot].rw = 0;
            vfiles[slot].pos = 0;
            return (long)slot;
        }
    }

    for (int i = 0; embedded_assets[i].name != 0; i++) {
        if (strcasecmp(embedded_assets[i].name, base) == 0) {
            vfiles[slot].in_use = 1;
            vfiles[slot].is_write = 0;
            vfiles[slot].ro_data = embedded_assets[i].data;
            vfiles[slot].ro_size = embedded_assets[i].size;
            vfiles[slot].rw = 0;
            vfiles[slot].pos = 0;
            return (long)slot;
        }
    }

    return 0;
}

short Read(long fh, void *buf, long len) {
    if (fh <= 0 || fh >= MAX_VFILES || !vfiles[fh].in_use || vfiles[fh].is_write)
        return -1;
    VFile *vf = &vfiles[fh];
    if (vf->pos >= vf->ro_size) return 0;
    unsigned long avail = vf->ro_size - vf->pos;
    unsigned long n = (unsigned long)len;
    if (n > avail) n = avail;
    memcpy(buf, vf->ro_data + vf->pos, n);
    vf->pos += n;
    return (short)n;
}

short Write(long fh, const void *buf, long len) {
    if (fh <= 0 || fh >= MAX_VFILES || !vfiles[fh].in_use || !vfiles[fh].is_write)
        return -1;
    VFile *vf = &vfiles[fh];
    RamFile *rf = vf->rw;
    unsigned long need = vf->pos + (unsigned long)len;
    if (need > rf->cap) {
        unsigned long ncap = need + 4096;
        rf->data = (unsigned char *)realloc(rf->data, ncap);
        rf->cap = ncap;
    }
    memcpy(rf->data + vf->pos, buf, (size_t)len);
    vf->pos += (unsigned long)len;
    if (vf->pos > rf->size) rf->size = vf->pos;
    return (short)len;
}

void Close(long fh) {
    if (fh > 0 && fh < MAX_VFILES) {
        vfiles[fh].in_use = 0;
    }
}

long Seek(long fh, long offset, long mode) {
    if (fh <= 0 || fh >= MAX_VFILES || !vfiles[fh].in_use)
        return -1;
    VFile *vf = &vfiles[fh];
    long old = (long)vf->pos;
    long sz = vf->is_write ? (long)vf->rw->size : (long)vf->ro_size;
    long np = old;
    if (mode == -1) np = offset;         /* OFFSET_BEGINNING */
    else if (mode == 0) np = old + offset; /* OFFSET_CURRENT */
    else if (mode == 1) np = sz + offset;  /* OFFSET_END */
    if (np < 0) np = 0;
    if (np > sz) np = sz;
    vf->pos = (unsigned long)np;
    return old;
}

static int exam_idx = 0;
long Lock(const char *name, long mode) { (void)name; (void)mode; return 1L; }
void UnLock(long lock) { (void)lock; }
long Examine(long lock, struct s_fib *fib) {
    (void)lock;
    exam_idx = 0;
    if (fib) {
        fib->fib_DirEntryType = 2; /* directory */
        strcpy(fib->fib_FileName, "saves");
    }
    return 1L;
}
long ExNext(long lock, struct s_fib *fib) {
    (void)lock;
    while (exam_idx < MAX_SAVES) {
        RamFile *rf = &ram_files[exam_idx++];
        if (rf->used) {
            fib->fib_DirEntryType = -3; /* file */
            strncpy(fib->fib_FileName, rf->name, 107);
            fib->fib_FileName[107] = 0;
            return 1L;
        }
    }
    return 0L;
}
long IoErr(void) { return 0L; }

/* ---- Paula 4-Channel Audio Device Shims ---- */

static int ioa_channel(struct s_ioaudio *ioa) {
    for (int i = 0; i < 4; i++) {
        if (ioas[i] == ioa) return i;
    }
    return 0;
}

void *CreatePort(const char *name, long pri) {
    (void)name; (void)pri;
    return calloc(1, 32);
}

void DeletePort(void *port) {
    free(port);
}

short OpenDevice(const char *name, long unit, struct s_ioaudio *ioa, long flags) {
    (void)name; (void)unit; (void)flags;
    if (ioa) ioa->io_Device = (void *)1;
    return 0;
}

void CloseDevice(struct s_ioaudio *ioa) {
    if (ioa) ioa->io_Device = 0;
}

void BeginIO(struct s_ioaudio *ioa) {
    if (!ioa || !ioa->ioa_Data || ioa->ioa_Length == 0 || ioa->ioa_Length > 200000UL)
        return;
    int ch = ioa_channel(ioa);
    js_audio_play(ch, ioa->ioa_Data, (int)ioa->ioa_Length,
                  (int)ioa->ioa_Period, (int)ioa->ioa_Volume, (int)ioa->ioa_Cycles);
}

void AbortIO(struct s_ioaudio *ioa) {
    if (!ioa) return;
    js_audio_stop(ioa_channel(ioa));
}

short CheckIO(struct s_ioaudio *ioa) {
    if (!ioa) return 1;
    return (short)js_audio_done(ioa_channel(ioa));
}

/* ---- Serial stubs (single-player browser build) ---- */
void set_serial(void) {}
void clear_serial(void) {}
void r_ser_buff(void) {}
void w_ser_buff(void) {}
short write_serial(void *buf, int len, long timeout) { (void)buf; (void)len; (void)timeout; return 0; }
short read_serial(void *buf, int len, long timeout) { (void)buf; (void)len; (void)timeout; return 1; }
