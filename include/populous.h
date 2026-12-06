#ifndef POPULOUS_H
#define POPULOUS_H

#define ABS(x) ((x) < 0 ? -(x) : (x))

/* Amiga hardware registers */
#define INTENA (*(unsigned short *)0xDFF09A)

/* Minimal AmigaOS Exec / Graphics / Intuition structs matching Kickstart 1.3 */
struct s_node {
    struct s_node *ln_Succ;
    struct s_node *ln_Pred;
    unsigned char ln_Type;
    char ln_Pri;
    char *ln_Name;
};

struct s_interrupt {
    struct s_node is_Node;
    void *is_Data;
    void (*is_Code)();
};

struct s_gfxbase {
    unsigned char pad00[0x26];
    void *copinit;
    unsigned char pad2a[0xa4];
    unsigned short DisplayFlags;
};

struct s_intuitionbase {
    unsigned char pad00[0x44];
    short MouseY;
    short MouseX;
};

struct s_process {
    unsigned char pad00[0xb8];
    void *pr_WindowPtr;
};

/* Conquest level descriptor (10 bytes at _conquest) */
struct s_conquest {
    unsigned char enemy_skill;
    unsigned char speed;
    unsigned char enemy_powers;
    unsigned char player_powers;
    unsigned char mode;
    unsigned char terrain;
    unsigned char your_pop;
    unsigned char enemy_pop;
    short seed;
};

/* Player / god action & status record (46 bytes = 0x2e) */
struct s_stats {
    unsigned char type;
    unsigned char x;
    unsigned char y;
    unsigned char pad03[3];
    short computer;
    short done;
    short pad0a;
    short skill;
    short flags;
    short speed;
    short timer1;
    short towns;
    short walkers;
    short next_action;
    short rand_val;
    short timer2;
    short magnet_pos;
    short town_colour;
    struct s_peep *best_target;
    struct s_peep *enemy_peep;
    struct s_peep *own_peep;
};

/* Papal magnet / player state (16 bytes = 0x10) */
struct s_magnet {
    short pos;
    short mode;
    short tend;
    short population;
    long total_pop;
    long mana;
};

/* Peep / walker entity (22 bytes = 0x16) */
struct s_peep {
    unsigned char flags;
    unsigned char player;
    unsigned char dir;
    unsigned char weapons;
    short population;
    unsigned short opponent;
    short pos;
    short move_delta;
    short frame;
    struct s_peep *target;
    short timer;
    char is_knight;
    char frame_dir;
};

/* Amiga Paula Audio IOAudio request (68 bytes = 0x44) */
struct s_ioaudio {
    unsigned char pad00[9];
    char ln_Pri;
    unsigned char pad0a[4];
    void *mn_ReplyPort;
    unsigned char pad12[2];
    void *io_Device;
    unsigned char pad18[4];
    unsigned short io_Command;
    unsigned char io_Flags;
    unsigned char pad1f[3];
    unsigned char *ioa_Data;
    unsigned long ioa_Length;
    unsigned short ioa_Period;
    unsigned short ioa_Volume;
    unsigned short ioa_Cycles;
    unsigned char pad30[20];
};

struct s_sound {
    unsigned short period;
    unsigned short length;
    char volume;
    char sample_idx;
    short cycles;
};

struct s_sample {
    unsigned short length;
    unsigned short repeat_off;
    long data;
};

struct s_seq {
    unsigned short meas;
    unsigned short count;
};

/* Requester / UI button / menu item descriptor (46 bytes = 0x2e) */
struct s_button {
    short x;
    short y;
    short x2;
    unsigned char text[40];
};

/* Screen sprite entry (8 bytes at _sprite) */
struct s_sprite {
    short x;
    short y;
    short frame;
    short who;
};

/* Special / funny walker template (12 bytes = 0x0c at _funny) */
struct s_funny {
    short move_delta;
    short weapons;
    short dir;
    short offsets[3];
};

/* Amiga BitMap (40 bytes) */
struct s_bitmap {
    unsigned short BytesPerRow;
    unsigned short Rows;
    unsigned char Flags;
    unsigned char Depth;
    unsigned short pad;
    unsigned char *Planes[8];
};

/* IFF BitMapHeader (20 bytes) */
struct s_bmhd {
    unsigned short w;
    unsigned short h;
    short x;
    short y;
    unsigned char nPlanes;
    unsigned char masking;
    unsigned char compression;
    unsigned char pad1;
    unsigned short transparentColor;
    unsigned char xAspect;
    unsigned char yAspect;
    short pageWidth;
    short pageHeight;
};

/* Amiga DOS FileInfoBlock (partial) */
struct s_fib {
    long fib_DiskKey;
    long fib_DirEntryType;
    char fib_FileName[108];
};

/* Serial ring buffer state */
struct s_serial {
    short head;
    short tail;
    short pad04;
    short baud;
};

/* Shared globals in Hunk 1 (A4-relative small data) */
extern struct s_gfxbase *GfxBase;
extern struct s_intuitionbase *IntuitionBase;
extern struct s_process *my_task;
extern struct s_interrupt dint;
extern struct s_interrupt serial_inter_1;
extern struct s_interrupt serial_inter_2;

extern void *sprite_data;
extern void *sprite_data_32;
extern void *blk_data;
extern void *back_scr;
extern long screen_pointer[3];
extern long copper_list[3];
extern void *spare_cl;
extern struct s_fib *fb;
extern void *w_screen;
extern void *d_screen;
extern long work_screen;
extern long a_sprite[8];
extern long sprite_list[8];
extern short palette[16];
extern short tcmap[16];

extern short start_of_game;
extern short sprites_in;
extern short baud_rate;
extern short mouse_limit;
extern short mousex;
extern short mousey;
extern short big_mousex;
extern short big_mousey;
extern short pal;
extern short cur_x;
extern short cur_y;
extern short shift;
extern short no_sprites;
extern struct s_sprite sprite[];

extern short in_conquest;
extern struct s_conquest conquest;
extern short seed;
extern short start_seed;
extern short ground_in;

extern struct s_stats stats[2];
extern struct s_stats tutorial[2];
extern short tutorial_game_mode;
extern struct s_magnet magnet[2];
extern struct s_peep peeps[];
extern struct s_serial serial;
extern struct s_button end_ok;
extern struct s_button end_cancel;
extern char *g_text[];
extern char *start[];
extern char *mid[];
extern char *end[];
extern long the_prot4;
extern long the_prot5;

/* Paula audio globals */
extern struct s_ioaudio *ioas[4];
extern struct s_sound *drumkit;
extern struct s_sample sams[];
extern struct s_seq sequn[];
extern unsigned short measln[];
extern unsigned char *measures;
extern unsigned char *curmeas;
extern unsigned char *all_sample;
extern unsigned long all_sample_length;
extern long measure_length;
extern unsigned short no_sounds;
extern unsigned short curbeat;
extern unsigned short curseq;
extern unsigned short curtime;
extern unsigned short seqlen;
extern short Soundpri[4];
extern unsigned char allocationMap;
extern char *PortName;

extern long mana_values[];
extern short game_mode;
extern short pause;
extern short paint_map;
extern short player;
extern short no_peeps;
extern short effect;
extern short war;
extern long score;

extern short view_timer;
extern short view_who;
extern short old_view_who;
extern short god_magnet;
extern short devil_magnet;
extern short pointer;
extern short funny_done;
extern short battle_won[2];
extern short level_number;
extern unsigned short game_turn;
extern short mode;
extern short surender;
extern short right_button;
extern short left_button;
extern unsigned char inkey;
extern unsigned char asckey;
extern struct s_button option_text[];
extern struct s_button set_text[];
extern struct s_button end_text[];
extern struct s_button c_text[];
extern struct s_button game_text[];
extern char drawer[];
extern char filename[];
extern char *con_text[];
extern short end_words[];
extern short words[];
extern short go_protect;
extern short dir_sprite[];
extern long vbi_timer;
extern long the_prot1;
extern long the_prot3;

extern long screen_origin;
extern short xoff, yoff;
extern short build_count;
extern short xmin, xmax, ymin, ymax;
extern short start_of_game;
extern short serial_off;
extern short ok_to_build;
extern struct s_bmhd iff_bmhd;
extern struct s_bitmap dummy_bitmap;
extern short land_checksum;
extern short not_player;
extern short quick_io;
extern unsigned char message[];
extern short toggle;
extern char blank[];
extern short last_tree;
extern short last_rock;
extern short bring_up_two;
extern short baud_rate;
extern unsigned short use_modem;
extern char blank_box[];
extern char login[];
extern short b_rates[];
extern struct s_button serial_text[];
extern short offset_vector[];
extern short big_city[];
extern short to_delta[];
extern short to_offset[];
extern short opposite[];
extern unsigned char sound_effect;
extern short last_fire;
extern short a_flat_block;
extern short all_of_city;
extern short cheat;
extern short tempo;
extern short beat_two;
extern short tempo_now;
extern short tend_x[];
extern short tend_y[];
extern short saved;
extern short new_map;
extern short music_off;
extern short effect_off;
extern short view_fight;
extern short view_people;
extern short walk_death;
extern short population_add[11];
extern short mana_add[11];
extern short weapons_add[11];
extern short battle_add1[11];
extern short battle_add2[3];
extern short weapons_order[11];
extern short sprites_in;
extern char a_flat[];
extern struct s_funny funny[];

extern unsigned char map_blk[4096];
extern unsigned char map_alt[4096];
extern unsigned char map_bk2[4096];
extern unsigned short map_steps[4096];
extern unsigned char map_who[4096];
extern unsigned char map_colour[];
extern short alt[65 * 65];

/* AmigaOS / CRT / external prototypes */
extern void *AllocMem();
extern void FreeMem();
extern void *OpenLibrary();
extern void CloseLibrary();
extern void *FindTask();
extern void AddIntServer();
extern void RemIntServer();
extern void SetIntVector();
extern void Delay();
extern void exit();
extern short atoi();

extern void reset_screen();
extern void free_amiga_sprites();
extern void free_all_sounds();
extern void close_channels();
extern void setup_mouse();
extern void mouse();
extern void r_ser_buff();
extern void w_ser_buff();
extern void open_screen();
extern void read_sprites();
extern void sprite_to_amiga();
extern void start_game();
extern void set_serial();
extern void animate();
extern short newrand();
extern short load_ground();
extern void clear_map();
extern void make_alt();
extern void make_map();
extern void make_woods_rocks();
extern void Setscreen();
extern void draw_map();
extern void copy_screen();
extern void place_first_people();
extern void set_mode_icons();
extern void set_tend_icons();
extern void clear_send();
extern void pixel();
extern void zero_population();
extern void toggle_icon();
extern void draw_icon();
extern void draw_bar();
extern void draw_mouth();
extern void long_asc();
extern short PlaySound();
extern short check_effect();
extern short read_lord();
extern void read_mouth();
extern void code();
extern short decode();
extern void put_in_string();
extern void set_options();
extern void set_pri();
extern unsigned short get_a_dir();
extern void sort();
extern short save_game();
extern void load_game();
extern void won_conquest();
extern void draw_sprite();
extern void set_magnet_to();
extern void text();
extern short lower_point();
extern short raise_point();
extern void get_heading();
extern void set_town();
extern short check_life();
extern short set_frame();
extern long Open();
extern short Read();
extern short Write();
extern void Close();
extern long Seek();
extern void make_copper();
extern void insert_sprite();
extern void show_screen();
extern void convert_sprite();
extern void CloseWorkBench();
extern short open_channels();
extern short load_sound();
extern short read_back_scr();
extern void create_mouse();
extern void requester();
extern short check_cancel();
extern void get_name();
extern short strlen();
extern short strcmp();
extern void strcpy();
extern char *strcat();
extern void movmem();
extern short write_serial();
extern short read_serial();
extern void clear_serial();
extern short check_serial();
extern void AbortIO();
extern short CheckIO();
extern void BeginIO();
extern void *CreatePort();
extern void DeletePort();
extern short OpenDevice();
extern void CloseDevice();
extern void draw_it();
extern void swap_screens();
extern void kill_effect();
extern short valid_move();
extern void a_putpixel();
extern long Lock();
extern void UnLock();
extern long Examine();
extern long ExNext();
extern long IoErr();
extern long AvailMem();
extern short sprintf();
extern short do_message();
extern short compress();
extern void decompress();
extern void word_asc();
extern short do_action();
extern void do_magnet();
extern void do_raise_point();
extern void do_lower_point();
extern void do_quake();
extern void do_swamp();
extern void do_volcano();
extern void waittof();
extern void waitfor();
extern void set_baud_rate();
extern short save_load();
extern void setup_display();
extern short move_magnet_peeps();
extern short where_do_i_go();
extern void set_devil_magnet();
extern void devil_effect();
extern short make_level();
extern void do_place_funny();
extern void one_block_flat();
extern void end_game();
extern void set_temp_view();
extern void clr_wsc();
extern short show_world();
extern void return_to_game();
extern void move_mana();
extern void draw_s_32();
extern void do_funny();
extern void move_peeps();
extern void show_the_shield();
extern short keyboard();
extern void display_debug();
extern void paint_the_map();
extern short sculpt();
extern void interogate();
extern void zoom_map();
extern void get_message();
extern void get_a_message();
extern void serial_message();
extern void do_war();
extern void do_flood();
extern void do_knight();
extern void options();
extern void game_options();
extern short two_players();
extern void rotate_all_map();
extern void clear_all_map();

#endif /* POPULOUS_H */
