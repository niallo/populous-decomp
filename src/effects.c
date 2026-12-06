#include "populous.h"

void set_magnet_to();

void do_magnet(who, x, y)
short who, x, y;
{
    if (magnet[who].mana >= mana_values[2] && magnet[who].pos && !war) {
        effect = 0x4d;
        magnet[who].mana -= mana_values[2];
        if (x >= 64)
            x = 63;
        if (x < 0)
            x = 0;
        if (y >= 64)
            y = 63;
        if (y < 0)
            y = 0;
        set_magnet_to(who, (y << 6) + x);
    }
}

void rotate_all_map()
{
    register short i, max;
    short unused;

    max = 4224;
    for (i = 0; i < (max >> 1); i++) {
        if (alt[i] < alt[max - i])
            alt[i] = alt[max - i];
        alt[max - i] = alt[i];
    }
    max = 4095;
    for (i = 0; i < (max >> 1); i++) {
        if (map_bk2[i] >= 0x32 && map_bk2[i] <= 0x37)
            map_bk2[max - i] = map_bk2[i];
        else if (map_bk2[max - i] >= 0x32 && map_bk2[max - i] <= 0x37)
            map_bk2[i] = map_bk2[max - i];
    }
    make_map(0, 0, 63, 63);
    draw_map(0, 0, 63, 63);
}

void clear_all_map()
{
    register short i;

    i = 0;
    do {
        alt[i] = 0;
        if (i < 4096) {
            map_who[i] = 0;
            map_bk2[i] = 0;
            map_blk[i] = 0;
        }
    } while (++i < 4225);
    for (i = 0; i < no_peeps; i++)
        zero_population(&peeps[i], i);
    no_peeps = 0;
    make_map(0, 0, 63, 63);
    draw_map(0, 0, 63, 63);
}

void place_people(who, x, y, is_leader)
short who, x, y, is_leader;
{
    short idx;

    if (no_peeps >= 208)
        return;
    if (is_leader && magnet[who].pos) {
        idx = magnet[who].pos - 1;
        zero_population(&peeps[idx], idx);
    } else {
        idx = no_peeps++;
    }
    peeps[idx].opponent = 0;
    peeps[idx].population = 45;
    peeps[idx].pos = (y << 6) + x;
    map_who[peeps[idx].pos] = idx + 1;
    peeps[idx].player = who;
    peeps[idx].flags = 2;
    peeps[idx].frame = 0xff;
    peeps[idx].dir = 1;
    peeps[idx].move_delta = 0;
    peeps[idx].weapons = 1;
    peeps[idx].target = 0;
    if (is_leader)
        magnet[who].pos = idx + 1;
    set_frame(&peeps[idx]);
}

void do_lower_point(who, x, y)
short who, x, y;
{
    xmin = x;
    xmax = x;
    ymin = y;
    ymax = y;
    if (magnet[who].mana < mana_values[1] && !paint_map)
        return;
    build_count = 0;
    lower_point(x, y);
    if (!paint_map && !war)
        magnet[who].mana -= (build_count << 2) + 10;
    if (xmin < 1)
        xmin = 1;
    if (xmax > 63)
        xmax = 63;
    if (ymin < 1)
        ymin = 1;
    if (ymax > 63)
        ymax = 63;
    make_map(xmin - 1, ymin - 1, xmax, ymax);
    Setscreen(back_scr, -1L, -1);
    draw_map(xmin - 1, ymin - 1, xmax, ymax);
    Setscreen(w_screen, -1L, -1);
}

void do_raise_point(who, x, y)
short who, x, y;
{
    if (magnet[who].mana < mana_values[1] && !paint_map && !war)
        return;
    xmin = x;
    xmax = x;
    ymin = y;
    ymax = y;
    build_count = 0;
    raise_point(x, y);
    if (!paint_map && !war)
        magnet[who].mana -= (build_count << 2) + 10;
    if (xmin < 1)
        xmin = 1;
    if (xmax > 63)
        xmax = 63;
    if (ymin < 1)
        ymin = 1;
    if (ymax > 63)
        ymax = 63;
    make_map(xmin - 1, ymin - 1, xmax, ymax);
    Setscreen(back_scr, -1L, -1);
    draw_map(xmin - 1, ymin - 1, xmax, ymax);
    Setscreen(w_screen, -1L, -1);
}

void do_flood(who)
short who;
{
    short i;

    if (!paint_map) {
        if (magnet[who].mana < mana_values[7] || war || pause || !(stats[who].flags & 0x80))
            return;
        magnet[who].mana -= mana_values[7];
    }
    if (who == player)
        score += 250L;
    effect = 0x4a;
    i = 0;
    do {
        if (alt[i] > 0)
            alt[i]--;
    } while (++i < 4225);
    make_map(0, 0, 63, 63);
    effect = 0x4a;
    effect = 0x4a;
    Setscreen(back_scr, -1L, -1);
    draw_map(0, 0, 63, 63);
    Setscreen(w_screen, -1L, -1);
    effect = 0x4a;
}

void set_magnet_to(who, mode)
short who;
short mode;
{
    if (pause)
        return;
    magnet[who].mode = mode;
    if (!who)
        god_magnet = mode;
    else
        devil_magnet = mode;
}

void do_swamp(who, cx, cy)
short who, cx, cy;
{
    short x, y, i, blk;

    if (!paint_map) {
        if (magnet[who].mana < mana_values[4] || war || pause || !(stats[who].flags & 0x10))
            return;
        magnet[who].mana -= mana_values[4];
    }
    if (who == player)
        score += 50L;
    i = 0;
    do {
        x = (newrand() % 7) + cx - 3;
        y = (newrand() % 7) + cy - 3;
        blk = map_blk[(y << 6) + x];
        if (x >= 0 && x < 64 && y >= 0 && y < 64 &&
            (blk == 0x0f || blk == 0x1f || blk == 0x20 || blk == 0x42) &&
            !map_who[(y << 6) + x]) {
            map_blk[(y << 6) + x] = 0x35;
        }
    } while (++i != 30);
}

void do_knight(who)
short who;
{
    if (!magnet[who].pos)
        return;
    if (!paint_map) {
        if (magnet[who].mana < mana_values[5] || war || pause || !(stats[who].flags & 0x20))
            return;
        magnet[who].mana -= mana_values[5];
    }
    if (who == player)
        score += 150L;
    peeps[magnet[who].pos - 1].is_knight = 1;
    get_heading(&peeps[magnet[who].pos - 1]);
    set_magnet_to(who, peeps[magnet[who].pos - 1].pos);
    magnet[who].pos = 0;
    effect = 0x45;
}

void do_war(who)
short who;
{
    short i;

    if (!paint_map) {
        if (magnet[who].mana < mana_values[8] || pause || !(stats[who].flags & 0x0100))
            return;
        magnet[who].mana -= mana_values[8];
        if (who == player)
            score += 5000L;
    }
    for (i = 0; i < no_peeps; i++)
        peeps[i].target = 0;
    effect = 0x49;
    war = 1;
}

void make_woods_rocks()
{
    short x, y, cx, cy, i, j, base;

    i = 0;
    do {
        base = 50 - (i < 7) * 3;
        cx = newrand() % 59;
        cy = newrand() % 59;
        j = 0;
        do {
            x = (newrand() % 9) + cx;
            y = (newrand() % 9) + cy;
            if (x >= 0 && x < 64 && y >= 0 && y < 64 &&
                map_blk[(y << 6) + x] && map_blk[(y << 6) + x] != 0x2f) {
                if (base == 0x2f)
                    map_blk[(y << 6) + x] = (newrand() % 3) + base;
                else
                    map_bk2[(y << 6) + x] = (newrand() % 3) + base;
            }
        } while (++j != 30);
    } while (++i != 22);
}

void place_first_people()
{
    short i;
    short count;

    if (in_conquest != -1 || start_of_game == 3)
        count = conquest.your_pop;
    else if (!serial_off)
        count = 1;
    else
        count = ((stats[0].skill > 4) << 1) + 1;
    if (!player)
        score += count * 10;
    i = 128;
    do {
        if (map_blk[i] == 15) {
            count--;
            place_people(0, i & 0x3f, i >> 6, count <= 0);
            if (!count)
                break;
        }
    } while (++i < 4096);
    if (count) {
        i = 0;
        do {
            if (map_blk[i] && !map_who[i]) {
                count--;
                place_people(0, i & 0x3f, i >> 6, count <= 0);
                if (!count)
                    break;
            }
        } while (++i < 4096);
    }
    if (in_conquest != -1 || start_of_game == 3)
        count = conquest.enemy_pop;
    else if (!serial_off)
        count = 1;
    else
        count = ((stats[1].skill > 4) << 1) + 1;
    if (player == 1)
        score += count * 10;
    i = 3968;
    do {
        if (map_blk[i] == 15) {
            count--;
            place_people(1, i & 0x3f, i >> 6, count <= 0);
            if (!count)
                break;
        }
    } while (--i >= 128);
    if (count) {
        i = 4096;
        do {
            if (map_blk[i] && !map_who[i]) {
                place_people(1, i & 0x3f, i >> 6, count <= 0);
                count--;
                if (!count)
                    break;
            }
            i--;
        } while (i);
    }
}

void do_place_funny(type, edge)
short type;
short edge;
{
    short i;
    short *st_me;
    short *st_enemy;
    short pad12;
    short pad14;
    struct s_peep *p;

    if (type > 2)
        return;
    st_me = &stats[player].computer;
    st_enemy = &stats[!player].computer;
    for (i = 209, p = &peeps[i]; i < 211; i++, p++) {
        if (!p->population) {
            p->population = 1;
            p->flags = 2;
            if (!edge) {
                p->pos = ((newrand() % 125) >> 1) + 0x0fc0;
            } else if (edge == 1) {
                if (newrand() & 1)
                    p->pos = (((newrand() % 43) + 20) << 6) + 63;
                else
                    p->pos = (((newrand() % 43) + 20) << 6) + 0x0fc0;
            } else if (edge == 2) {
                if (newrand() & 1)
                    p->pos = (newrand() % 43) << 6;
                else
                    p->pos = newrand() % 43;
            }
            map_who[p->pos] = i + 1;
            p->move_delta = funny[type].move_delta;
            p->dir = funny[type].dir;
            p->weapons = funny[type].weapons;
            p->frame_dir = 1;
            p->opponent = p->weapons;
            p->is_knight = type;
            break;
        }
    }
}

short make_level(pos, who)
short pos;
short who;
{
    register short x;
    register short y;
    register short i;
    short bx;
    short by;
    short diff;
    short p;
    short base_alt;
    struct s_stats *st;

    st = &stats[who];
    if (!(st->flags & 1) || (game_mode & 4))
        return;
    bx = pos & 0x3f;
    by = pos >> 6;
    base_alt = alt[by * 65 + bx];
    i = 0;
    do {
        x = a_flat[i] + bx;
        y = a_flat[i + 1] + by;
        if (x >= 0 && x <= 64 && y >= 0 && y <= 64) {
            p = (y << 6) + x;
            if (map_blk[p] == 0x2f && !(game_mode & 8)) {
                map_blk[p]++;
                st->type = 2;
                st->x = x;
                st->y = y;
                st->done = 1;
                return 0;
            }
            diff = base_alt - alt[y * 65 + x];
            if (diff > 0) {
                st->type = 1;
                st->x = x;
                st->y = y;
                st->done = 1;
                return 0;
            }
            if ((diff < 0 || map_blk[p] == 0x42 || map_blk[p] == 0x35) &&
                !(game_mode & 8)) {
                st->type = 2;
                st->x = x;
                st->y = y;
                st->done = 1;
                return 0;
            }
        }
        i += 2;
    } while (i < 162);
    return 1;
}

void do_quake(who, px, py)
short who;
short px;
short py;
{
    short x;
    short y;
    short i;
    short pad08;

    if (!paint_map) {
        if (magnet[who].mana < mana_values[3] || war || pause || !(stats[who].flags & 8))
            return;
        magnet[who].mana -= mana_values[3];
    }
    xmin = px;
    xmax = px;
    ymin = py;
    ymax = py;
    screen_origin -= 40L;
    effect = 0x4c;
    if (who == player)
        score += 25L;
    i = 0;
    do {
        if (i & 1)
            screen_origin += 120L;
        else
            screen_origin -= 120L;
        draw_it(xoff, yoff);
        swap_screens();
    } while (++i != 20);
    screen_origin += 40L;
    i = 0;
    do {
        for (x = px; x < px + 9; x++) {
            for (y = py; y < py + 9; y++) {
                if (alt[y * 65 + x]) {
                    switch (newrand() % 5) {
                    case 1:
                        raise_point(x, y);
                        break;
                    case 2:
                    case 3:
                    case 4:
                        lower_point(x, y);
                        break;
                    default:
                        break;
                    }
                }
            }
        }
    } while (++i != 2);
    if (xmin < 1)
        xmin = 1;
    if (xmax > 63)
        xmax = 63;
    if (ymin < 1)
        ymin = 1;
    if (ymax > 63)
        ymax = 63;
    make_map(xmin - 1, ymin - 1, xmax, ymax);
    Setscreen(back_scr, -1L, -1);
    draw_map(xmin - 1, ymin - 1, xmax, ymax);
    Setscreen(w_screen, -1L, -1);
    kill_effect(2, 4);
}

void do_volcano(who, px, py)
short who;
short px;
short py;
{
    short x;
    short y;
    short i;
    short pad08;
    short pos;
    short l0;
    short l1;

    if (!paint_map) {
        if (magnet[who].mana < mana_values[6] || war || pause || !(stats[who].flags & 0x40))
            return;
        magnet[who].mana -= mana_values[6];
    }
    if (who == player)
        score += 100L;
    xmin = px;
    xmax = px;
    ymin = py;
    ymax = py;
    effect = 0x4b;
    i = 0;
    do {
        for (x = i; x < 9 - i; x++) {
            for (y = i; y < 9 - i; y++) {
                switch (newrand() % 5) {
                case 1:
                case 2:
                case 4:
                    raise_point(x + px, y + py);
                    break;
                default:
                    break;
                }
            }
        }
    } while (++i <= 4);
    l0 = magnet[0].pos;
    if (l0)
        l0 = peeps[l0 - 1].pos;
    l1 = magnet[0].pos;
    if (l1)
        l1 = peeps[l1 - 1].pos;
    for (x = px; x < px + 8; x++) {
        for (y = py; y < py + 8; y++) {
            if (x >= 0 && x < 64 && y >= 0 && y < 64) {
                pos = (y << 6) + x;
                if (!(newrand() % 5) && l0 != pos && pos != l1 &&
                    pos != magnet[0].mode && pos != magnet[1].mode) {
                    map_blk[(y << 6) + x] = 0x2f;
                    map_bk2[(y << 6) + x] = 0;
                }
            }
        }
    }
    if (xmin < 1)
        xmin = 1;
    if (xmax > 63)
        xmax = 63;
    if (ymin < 1)
        ymin = 1;
    if (ymax > 63)
        ymax = 63;
    make_map(xmin - 1, ymin - 1, xmax, ymax);
    Setscreen(back_scr, -1L, -1);
    draw_map(xmin - 1, ymin - 1, xmax, ymax);
    Setscreen(w_screen, -1L, -1);
    effect = 0x4b;
}

void do_funny()
{
    struct s_peep *p;
    short i;
    short j;
    short pos;
    short vm;

    p = &peeps[209];
    i = 209;
    do {
        if (p->population) {
            p->frame++;
            j = p->frame_dir;
            p->opponent += j;
            if (p->opponent >= p->dir || p->opponent <= p->weapons) {
                j = -j;
                p->frame_dir = j;
            }
            if (p->frame > 7) {
                p->frame = 0;
                if (map_who[p->pos] - 1 == i)
                    map_who[p->pos] = 0;
                if (!p->move_delta)
                    p->move_delta = funny[p->is_knight].move_delta;
                j = valid_move(p->pos, p->move_delta);
                if (j == 1) {
                    p->population = 0;
                } else {
                    p->pos += p->move_delta;
                    j = 0;
                    do {
                        if ((vm = valid_move(p->pos, funny[p->is_knight].offsets[j])) != 1) {
                            pos = funny[p->is_knight].offsets[j] + p->pos;
                            if (!p->is_knight) {
                                if (map_blk[pos] && map_blk[pos] != 16)
                                    map_bk2[pos] = j + 50;
                            } else if (p->is_knight == 1) {
                                if (map_blk[pos] == 15 || map_blk[pos] == 31 ||
                                    map_blk[pos] == 32 || map_blk[pos] == 66)
                                    map_blk[pos] = 53;
                            } else {
                                if (map_blk[pos] && map_blk[pos] != 16) {
                                    map_blk[pos] = j + 47;
                                    a_putpixel(pos, map_colour[map_blk[pos]]);
                                }
                            }
                            if (map_who[pos])
                                zero_population(&peeps[map_who[pos] - 1], map_who[pos] - 1);
                        }
                    } while (++j < 3);
                    map_who[p->pos] = i + 1;
                }
            }
        }
        i++;
        p++;
    } while (i < 211);
}

short sculpt()
{
    register short mx;
    register short my;
    register short i;
    short x;
    short y;
    short count;
    short ys[9];
    short xo;
    short yo;
    short idx;
    short base_y;
    short best_y;
    short best_i;
    short pad38;

    best_i = -1;
    if (pause)
        return;
    mx = mousex;
    my = mousey;
    x = (mx >> 1) + my - 32;
    y = my - (mx >> 1) + 32;
    if (war || x < 62 || x > 266 || y < -64 || y > 136 || mx < 64 ||
        (!ok_to_build && mode == 2 && !paint_map))
        return 0;
    mx -= 56;
    mx >>= 4;
    xo = xoff;
    yo = yoff;
    idx = yo * 65 + xo;
    count = 9;
    base_y = 72;
    if (mx > 8) {
        count = 17 - mx;
        idx += mx - 8;
        base_y += (mx - 8) << 3;
    }
    if (mx < 8) {
        count = mx + 1;
        idx += (8 - mx) * 65;
        base_y += (8 - mx) << 3;
    }
    for (i = 0; i < count; i++) {
        ys[i] = base_y - (alt[i * 66 + idx] << 3);
        base_y += 16;
        if (ys[i] <= my + 4) {
            best_i = i;
            best_y = ys[i] - 3;
        }
    }
    if (best_i < 0)
        return 0;
    idx += best_i * 66;
    cur_y = y = idx / 65;
    cur_x = x = idx - y * 65;
    if (!paint_map && !(mode & 12)) {
        if (game_mode & 4)
            return 0;
        if (alt[idx] > 0 && (game_mode & 16) && !(ok_to_build & 1))
            return 0;
    }
    if (best_y < 192)
        draw_sprite(d_screen, (mx << 4) + 61, best_y, 84);
    if (!left_button) {
        if (mode & 8) {
            set_mode_icons(6, (mode & 3) - 1);
            stats[player].type = 4;
            stats[player].x = x - 1;
            stats[player].y = y - 1;
            mode &= ~8;
            pointer = mode - 1;
            if (pointer == 1 && player == 1)
                pointer = 4;
        } else if (mode & 4) {
            set_mode_icons(6, (mode & 3) - 1);
            stats[player].type = 5;
            stats[player].x = x - 1;
            stats[player].y = y - 1;
            mode &= ~4;
            pointer = mode - 1;
            if (pointer == 1 && player == 1)
                pointer = 4;
        } else {
            stats[player].type = 1;
            stats[player].x = x;
            stats[player].y = y;
        }
    } else if (!right_button && mode == 2 && !(game_mode & 8)) {
        right_button = 2;
        stats[player].type = 2;
        stats[player].x = x;
        stats[player].y = y;
    }
}
