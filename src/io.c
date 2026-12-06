#include "populous.h"

long save_picture_body();

short write_iff(name, planes, palette)
char *name;
unsigned char *planes;
unsigned short *palette;
{
    char fname[20];
    unsigned long i;
    long fh;
    unsigned char cmap[400];
    unsigned char *buf;
    short j;
    struct s_bitmap *bm;

    i = 0L;
    do {
        sprintf(fname, "%s.%ld", name, i++);
        if ((fh = Open(fname, 1005L)) != 0)
            Close(fh);
    } while (fh);
    if ((fh = Open(fname, 1006L)) == 0)
        return -1;
    bm = &dummy_bitmap;
    bm->BytesPerRow = 40;
    bm->Rows = 200;
    bm->Depth = 4;
    for (i = 0L; i < bm->Depth; i++)
        bm->Planes[i] = (unsigned char *)((unsigned long)bm->BytesPerRow * bm->Rows * i + (long)planes);
    iff_bmhd.w = iff_bmhd.pageWidth = bm->BytesPerRow << 3;
    iff_bmhd.h = iff_bmhd.pageHeight = bm->Rows;
    iff_bmhd.nPlanes = bm->Depth;
    if ((buf = (unsigned char *)AllocMem((unsigned long)(unsigned short)(bm->Depth * bm->Rows * bm->BytesPerRow), 0x10000L)) == 0) {
        Close(fh);
        return -1;
    }
    Write(fh, "FORM    ILBMBMHD", 16L);
    i = 20L;
    Write(fh, &i, 4L);
    Write(fh, &iff_bmhd, i);
    Write(fh, "CMAP", 4L);
    i = (unsigned short)((1 << iff_bmhd.nPlanes) * 3);
    Write(fh, &i, 4L);
    for (i = 0L; i < (unsigned short)(1 << iff_bmhd.nPlanes); i++) {
        cmap[0] = (palette[i] >> 8) << 4;
        cmap[1] = ((palette[i] >> 4) & 0x0f) << 4;
        cmap[2] = (palette[i] & 0x0f) << 4;
        Write(fh, cmap, 3L);
    }
    j = 0;
    do {
        Write(fh, "CRNG", 4L);
        i = 8L;
        Write(fh, &i, 4L);
        i = 0L;
        Write(fh, &i, 4L);
        Write(fh, &i, 4L);
    } while (++j != 4);
    i = save_picture_body(buf, bm);
    if (i & 1L)
        buf[i++] = 0x80;
    Write(fh, "BODY", 4L);
    Write(fh, &i, 4L);
    Write(fh, buf, i);
    i = Seek(fh, 4L, -1L) - 8L;
    Write(fh, &i, 4L);
    FreeMem(buf, (unsigned long)(unsigned short)(bm->Depth * bm->Rows * bm->BytesPerRow));
    Close(fh);
}

long save_picture_body(buf, bm)
unsigned char *buf;
struct s_bitmap *bm;
{
    short y;
    short p;
    long len;
    long total;

    total = 0L;
    for (y = 0; y != bm->Rows; y++) {
        for (p = 0; p != bm->Depth; p++) {
            len = pack_picture_bits(buf, bm->Planes[p] + (unsigned short)(bm->BytesPerRow * y), iff_bmhd.w);
            buf += len;
            total += len;
        }
    }
    return total;
}

short pack_picture_bits(dst, src, width)
char *dst;
char *src;
unsigned short width;
{
    register unsigned short w;
    register short i, start;
    register char *s, *d;

    s = src;
    w = width;
    i = 0;
    d = dst;
    w = (((w + 15) >> 4) << 1) - 1;
    while ((unsigned short)i < w + 1) {
        *d = 0;
        d[1] = s[i];
        if (s[i] == *(s + i + 1) || (unsigned short)i == w) {
            start = i;
            while (s[i] == *(s + i + 1) && (unsigned short)i < w)
                i++;
            *d = -(i - start);
            d += 2;
            i++;
        } else {
            start = i;
            while (s[i] != *(s + i + 1) && (unsigned short)i < w)
                i++;
            movmem(s + start, d + 1, i - start);
            start = i - start;
            *d -= start;
            if ((unsigned short)i == w) {
                start++;
                d[start] = s[i];
                (*d)--;
                i++;
            }
            *d = -(*d + 1);
            d += start + 1;
        }
    }
    return (long)(d - dst);
}

short checksum(buf, len)
short *buf;
long len;
{
    short sum;
    long i;

    sum = 0;
    for (i = 0; i != len; i++)
        sum += buf[i];
    return sum;
}

short load_ground(num, mode_arg)
short num;
short mode_arg;
{
    long fh;
    short i;
    short j;
    short tmp;
    char *name;

    name = "LAND0";
    name[4] = num + '0';
    do {
        if ((fh = Open(name, 1005L)) != 0) {
            Read(fh, &walk_death, 2L);
            Read(fh, population_add, 22L);
            Read(fh, mana_add, 22L);
            Read(fh, weapons_add, 22L);
            Read(fh, battle_add1, 22L);
            Read(fh, battle_add2, 6L);
            Read(fh, map_colour, 16L);
            Read(fh, &i, 2L);
            Read(fh, blk_data, 0x8340L);
            Close(fh);
            if (i != sprites_in)
                read_sprites(i);
            i = 0;
            do {
                map_colour[i + 16] = map_colour[i];
            } while (++i < 16);
            i = 0;
            do {
                weapons_order[i] = weapons_add[i];
            } while (++i < 11);
            i = 0;
            do {
                j = 0;
                do {
                    if (weapons_order[i] < weapons_order[j]) {
                        tmp = weapons_order[i];
                        weapons_order[i] = weapons_order[j];
                        weapons_order[j] = tmp;
                    }
                } while (++j < 11);
            } while (++i < 11);
            return 1;
        }
        if (do_message(g_text[16], mode_arg) == 2)
            break;
    } while (!fh);
    return 0;
}

unsigned short get_a_dir(dir_name, out)
char *dir_name;
char *out;
{
    unsigned short offset;
    unsigned short len;
    long lock;
    unsigned char *s;

    offset = 0;
    if ((lock = Lock(dir_name, -2L)) != 0) {
        if (Examine(lock, fb)) {
            for (ExNext(lock, fb); IoErr() != 232L; ExNext(lock, fb)) {
                if (fb->fib_DirEntryType <= 0L) {
                    s = (unsigned char *)fb->fib_FileName;
                    for (len = 0; len < 29 && *s; len++, s++)
                        out[offset + len] = (*s >= 'a' && *s <= 'z') ? (*s - 32) : *s;
                    out[offset + len] = 0;
                    if (len >= 4 && !strcmp(out + (unsigned short)(offset + len - 4), ".GAM")) {
                        out[(unsigned short)(offset + len - 4)] = 0;
                        offset += 32;
                    }
                }
            }
        }
        UnLock(lock);
    }
    return offset >> 5;
}

void display_debug()
{
    long *sig2_ptr;
    char buf[500];

    sig2_ptr = (long *)0x24L;
    requester(d_screen, 16, 5, 288, 190, &end_ok, 0L);
    sprintf(buf,
        "CHIP MEMORY = %ld\nFAST MEMORY = %ld\nSIG 1 = %lx SIG 2 = %lx\nSIG 3 =%lx SIG 4 = %lx\nSIG 5 = %lx\nGOOD POP = %ld BAD POP = %ld\nGOOD TOWNS = %d GOOD CASTLE = %d\nBAD TOWNS = %d BAD CASTLE = %d\nSEED = %d START SEED=%d\nGAME TURN=%d NO.PEOPLE=%d / %d\n BATTLE[0]=%d,BATTLE[1]=%d\nSCORE=%ld",
        AvailMem(2L), AvailMem(4L),
        the_prot1, *sig2_ptr, the_prot3, the_prot4, the_prot5,
        magnet[0].total_pop, magnet[1].total_pop,
        stats[0].walkers, stats[0].towns,
        stats[1].walkers, stats[1].towns,
        seed, start_seed, game_turn, no_peeps, 208,
        battle_won[0], battle_won[1], score);
    text(d_screen, 32, 16, buf);
    do {
        left_button = 2;
        while (1) {
            if (!left_button)
                break;
        }
    } while (!check_cancel(&end_ok, 0L));
}

short save_game(name)
char *name;
{
    long fh;
    long magic;
    short len;
    short err;
    short sum;

    magic = -18923L;
    err = 1;
    len = strlen(name);
    if (len >= 4) {
        if (strcmp(name + (len - 4), ".GAM"))
            strcat(name, ".GAM");
    } else {
        strcat(name, ".GAM");
    }
    if ((fh = Open(name, 1006L)) != 0) {
        sum = checksum(alt, 0x1081L);
        sum += checksum(map_alt, 0x800L);
        sum += checksum(map_blk, 0x800L);
        sum += checksum(map_bk2, 0x800L);
        sum += checksum(map_who, 0x800L);
        sum += magnet[0].total_pop + magnet[1].total_pop;
        land_checksum = sum;
        if (Write(fh, &magic, 4L) != 4)
            goto done;
        if (Write(fh, alt, 0x2102L) != 0x2102)
            goto done;
        if (Write(fh, map_alt, 0x1000L) != 0x1000)
            goto done;
        if (Write(fh, map_blk, 0x1000L) != 0x1000)
            goto done;
        if (Write(fh, map_bk2, 0x1000L) != 0x1000)
            goto done;
        if (Write(fh, map_who, 0x1000L) != 0x1000)
            goto done;
        if (Write(fh, magnet, 0x20L) != 0x20)
            goto done;
        if (Write(fh, peeps, 0x1222L) != 0x1222)
            goto done;
        if (Write(fh, &stats[0], 0x2eL) != 0x2e)
            goto done;
        if (Write(fh, &stats[1], 0x2eL) != 0x2e)
            goto done;
        if (Write(fh, &mode, 2L) != 2)
            goto done;
        if (Write(fh, &seed, 2L) != 2)
            goto done;
        if (Write(fh, &start_seed, 2L) != 2)
            goto done;
        if (Write(fh, &player, 2L) != 2)
            goto done;
        if (Write(fh, &ground_in, 2L) != 2)
            goto done;
        if (Write(fh, &war, 2L) != 2)
            goto done;
        if (Write(fh, &game_turn, 2L) != 2)
            goto done;
        if (Write(fh, &conquest, 10L) != 10)
            goto done;
        if (Write(fh, &in_conquest, 2L) != 2)
            goto done;
        if (Write(fh, &paint_map, 2L) != 2)
            goto done;
        if (Write(fh, battle_won, 4L) != 4)
            goto done;
        if (Write(fh, &game_mode, 2L) != 2)
            goto done;
        if (Write(fh, &level_number, 2L) != 2)
            goto done;
        if (Write(fh, &score, 4L) != 4)
            goto done;
        if (Write(fh, &sum, 2L) != 2)
            goto done;
        err = 0;
done:
        Close(fh);
    }
    return err;
}

void load_game(name)
char *name;
{
    long fh;
    short i;
    long magic;

    i = strlen(name);
    if (i >= 4) {
        if (strcmp(name + (i - 4), ".GAM"))
            strcat(name, ".GAM");
    } else {
        strcat(name, ".GAM");
    }
    if ((fh = Open(name, 1005L)) != 0) {
        Read(fh, &magic, 4L);
        if (magic == -18923L) {
            set_tend_icons(-1, -1);
            set_mode_icons(-1, -1);
            Read(fh, alt, 0x2102L);
            Read(fh, map_alt, 0x1000L);
            Read(fh, map_blk, 0x1000L);
            Read(fh, map_bk2, 0x1000L);
            Read(fh, map_who, 0x1000L);
            Read(fh, magnet, 0x20L);
            Read(fh, peeps, 0x1222L);
            Read(fh, &stats[0], 0x2eL);
            Read(fh, &stats[1], 0x2eL);
            Read(fh, &mode, 2L);
            Read(fh, &seed, 2L);
            Read(fh, &start_seed, 2L);
            Read(fh, &player, 2L);
            Read(fh, &ground_in, 2L);
            Read(fh, &war, 2L);
            Read(fh, &game_turn, 2L);
            Read(fh, &conquest, 10L);
            Read(fh, &in_conquest, 2L);
            Read(fh, &paint_map, 2L);
            Read(fh, battle_won, 4L);
            Read(fh, &game_mode, 2L);
            Read(fh, &level_number, 2L);
            Read(fh, &score, 4L);
            Read(fh, &land_checksum, 2L);
            Close(fh);
            load_ground(ground_in, 0);
            if (!player)
                not_player = 1;
            else
                not_player = 0;
            set_tend_icons(-1, -1);
            set_mode_icons(-1, -1);
            god_magnet = magnet[0].mode;
            devil_magnet = magnet[1].mode;
            Setscreen(back_scr, back_scr, -1);
            draw_map(0, 0, 63, 63);
            Setscreen(w_screen, -1L, -1);
            for (i = 207; i >= 0 && !peeps[i].population; i--)
                ;
            no_peeps = i + 1;
            i = 0;
            do {
                ((unsigned char *)&stats[1])[i] = 0;
                ((unsigned char *)&stats[0])[i] = 0;
            } while (++i < 3);
            for (i = 0; i < no_peeps; i++) {
                if (peeps[i].target)
                    get_heading(&peeps[i]);
            }
            if (mode == 2)
                pointer = (player == 1) * 3 + 1;
        } else {
            Close(fh);
        }
    }
}
