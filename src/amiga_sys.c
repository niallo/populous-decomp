#include "populous.h"

void openlibrary();
void setup_serial_interrupt();
void closeall();
void setup_interrupt();
void free_inter();
void free_serial_interrupt();
void closelibrary();
void set_pri();

void main(argc, argv)
short argc;
char **argv;
{
    short unused;
    short *ptr;

    openlibrary();
    sprite_data = AllocMem(0x5960L, 0L);
    sprite_data_32 = AllocMem(0x2080L, 0L);
    blk_data = AllocMem(0x8340L, 0L);
    back_scr = AllocMem(0x7d00L, 2L);
    screen_pointer[0] = (long)AllocMem(0xfa00L, 0x10002L);
    copper_list[0] = (long)AllocMem(0x384L, 0x10002L);
    spare_cl = AllocMem(0x12cL, 0x10002L);
    fb = AllocMem(0x104L, 0x10002L);
    if (argc == 2) {
        start_of_game = atoi(argv[1]);
    } else {
        ptr = (short *)0x42L;
        start_of_game = ptr[1];
    }
    open_screen();
    read_sprites(sprites_in);
    sprite_to_amiga();
    start_game();
    setup_serial_interrupt();
    serial.baud = 9600;
    baud_rate = 9600;
    set_serial();
    animate();
    closeall();
}

void rs()
{
    reset_screen(GfxBase->copinit);
}

void closeall()
{
    reset_screen(GfxBase->copinit);
    free_inter();
    free_amiga_sprites();
    free_all_sounds();
    close_channels();
    FreeMem(sprite_data, 0x5960L);
    FreeMem(sprite_data_32, 0x2080L);
    FreeMem(blk_data, 0x8340L);
    FreeMem(back_scr, 0x7d00L);
    FreeMem(screen_pointer[0], 0xfa00L);
    FreeMem(copper_list[0], 0x384L);
    FreeMem(spare_cl, 0x12cL);
    FreeMem(fb, 0x104L);
    INTENA = 0x0010;
    free_serial_interrupt();
    closelibrary();
}

void create_mouse()
{
    mouse_limit = 399;
    setup_interrupt();
}

void setup_interrupt()
{
    dint.is_Node.ln_Type = 2;
    dint.is_Node.ln_Pri = 0;
    dint.is_Node.ln_Name = "petersint";
    dint.is_Data = (void *)&mousex;
    dint.is_Code = mouse;
    big_mousex = IntuitionBase->MouseX;
    big_mousey = IntuitionBase->MouseY;
    setup_mouse();
    AddIntServer(5L, &dint);
}

void set_mouse()
{
    if (IntuitionBase->MouseX != big_mousex || IntuitionBase->MouseY != big_mousey) {
        big_mousex = IntuitionBase->MouseX;
        big_mousey = IntuitionBase->MouseY;
        setup_mouse();
    }
}

void free_inter()
{
    RemIntServer(5L, &dint);
    Delay(9L);
}

void setup_serial_interrupt()
{
    serial_inter_1.is_Node.ln_Type = 2;
    serial_inter_1.is_Node.ln_Pri = 0;
    serial_inter_1.is_Node.ln_Name = "serial_read";
    serial_inter_1.is_Data = (void *)&serial;
    serial_inter_1.is_Code = r_ser_buff;
    SetIntVector(11L, &serial_inter_1);
    serial_inter_2.is_Node.ln_Type = 2;
    serial_inter_2.is_Node.ln_Pri = 0;
    serial_inter_2.is_Node.ln_Name = "serial_write";
    serial_inter_2.is_Data = (void *)&serial;
    serial_inter_2.is_Code = w_ser_buff;
    SetIntVector(0L, &serial_inter_2);
}

void free_serial_interrupt()
{
    INTENA = 0x0801;
}

void closelibrary()
{
    set_pri(0);
    CloseLibrary(GfxBase);
    CloseLibrary(IntuitionBase);
}

void set_pri()
{
}

void debug()
{
}

void openlibrary()
{
    my_task = (struct s_process *)FindTask(0L);
    my_task->pr_WindowPtr = (void *)-1L;
    set_pri(127);
    if (!(GfxBase = (struct s_gfxbase *)OpenLibrary("graphics.library", 31L)))
        exit(1);
    if (!(IntuitionBase = (struct s_intuitionbase *)OpenLibrary("intuition.library", 31L)))
        exit(1);
    pal = GfxBase->DisplayFlags & 4;
}

void setup_display(no_make, terrain)
short no_make;
short terrain;
{
    short unused;

    if (in_conquest != -1) {
        start_seed = seed = (in_conquest & 7) + conquest.seed;
        if (conquest.terrain != ground_in)
            ;
        ground_in = conquest.terrain;
        load_ground(ground_in, 0);
        clear_map();
        stats[1].skill = conquest.enemy_skill;
        stats[1].speed = conquest.speed;
        stats[1].flags = (conquest.enemy_powers << 3) | 7;
        stats[0].flags = (conquest.player_powers << 3) | 7;
        game_mode = conquest.mode;
    } else {
        start_seed = seed;
        if (seed && (newrand() & 1) && terrain == -1) {
            if (++ground_in > 3)
                ground_in = 0;
            load_ground(ground_in, 0);
        }
        if (terrain != ground_in && terrain != -1)
            load_ground(ground_in, 0);
        clear_map();
    }
    if (!no_make) {
        make_alt();
        make_map(0, 0, 63, 63);
        make_woods_rocks();
    }
    Setscreen(back_scr, back_scr, -1);
    draw_map(0, 0, 63, 63);
    copy_screen(back_scr, w_screen);
    copy_screen(back_scr, d_screen);
    Setscreen(w_screen, -1L, -1);
    place_first_people();
    seed++;
}
