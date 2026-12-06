#include "populous.h"

void open_screen()
{
    long unused;
    short i;

    i = 0;
    do {
        copper_list[i] = copper_list[0] + (long)i * 300;
        screen_pointer[i] = screen_pointer[0] + (long)i * 32000;
        make_copper(copper_list[i], screen_pointer[i], palette, sprite_list, 4);
    } while (++i < 2);
    d_screen = (void *)screen_pointer[0];
    w_screen = (void *)screen_pointer[1];
}

short read_back_scr()
{
    long fh;
    long n;

    if ((fh = Open("qaz.pic", 1005L)) != 0) {
        n = Read(fh, back_scr, 32000L);
        screen_pointer[2] = (long)back_scr;
        copper_list[2] = copper_list[0] + 600L;
        make_copper(copper_list[2], screen_pointer[2], palette, sprite_list, 4);
        Close(fh);
        return 0;
    }
    return -1;
}

void read_sprites(n)
short n;
{
    long fh;
    long r;
    char *name;

    name = "sprites0.dat";
    name[7] = n + '0';
    sprites_in = n;
    if ((fh = Open(name, 1005L)) != 0) {
        r = Read(fh, sprite_data, 0x5960L);
        Close(fh);
    }
    name = "spr_320.dat";
    name[6] = n + '0';
    if ((fh = Open(name, 1005L)) != 0) {
        r = Read(fh, sprite_data_32, 0x2080L);
        Close(fh);
    }
}

short read_lord()
{
    long fh;

    if ((fh = Open("lord.pic", 1005L)) > 0) {
        Read(fh, w_screen, 32000L);
        Read(fh, tcmap, 32L);
        Close(fh);
        return 1;
    }
    return 0;
}

void read_mouth()
{
    long fh;

    if ((fh = Open("mouths.pic", 1005L)) > 0) {
        Read(fh, map_steps, 5040L);
        Close(fh);
    }
}

void Setscreen(w, d, res)
long w;
long d;
short res;
{
    short i;

    if (d != -1L) {
        i = 0;
        do {
            if (screen_pointer[i] == d) {
                insert_sprite(copper_list[i], 0, a_sprite[pointer]);
                show_screen(copper_list[i]);
                break;
            }
        } while (++i != 3);
    }
    if (w != -1L)
        work_screen = w;
}

void swap_screens()
{
    void *tmp;

    tmp = d_screen;
    d_screen = w_screen;
    w_screen = tmp;
    Setscreen(w_screen, d_screen, -1);
}

void a_putpixel(pos, col)
unsigned short pos;
short col;
{
    pixel(work_screen, (pos & 0x3f) + 64 - (pos >> 6),
          ((pos >> 6) + (pos & 0x3f)) >> 1, col);
}

void sprite_to_amiga()
{
    short i;

    i = 0;
    do {
        a_sprite[i] = (long)AllocMem(0x90L, 0x10002L);
    } while (++i != 8);
    convert_sprite(0x44, a_sprite[0]);
    convert_sprite(0x4e, a_sprite[1]);
    convert_sprite(0x50, a_sprite[2]);
    convert_sprite(0x51, a_sprite[3]);
    convert_sprite(0x4f, a_sprite[4]);
    convert_sprite(0x53, a_sprite[5]);
    convert_sprite(0x52, a_sprite[6]);
    convert_sprite(0x81, a_sprite[7]);
    sprite_list[0] = a_sprite[7];
    sprite_list[1] = a_sprite[7] + 0x48L;
}

void set_baud_rate()
{
    serial.baud = baud_rate;
    set_serial();
}

void free_amiga_sprites()
{
    short i;

    i = 0;
    do {
        FreeMem(a_sprite[i], 0x90L);
    } while (++i != 8);
}
