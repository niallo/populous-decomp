#include "populous.h"

void make_thing();
short raise_point();

void clear_map()
{
    register short i;
    register short unused;

    if (!start_of_game) {
        set_mode_icons(6, 1);
        set_tend_icons(4, 3);
    }
    i = 0;
    do {
        peeps[i].population = 0;
    } while (++i != 211);
    no_peeps = 0;
    pointer = (player == 1) * 3 + 1;
    funny_done = 0;
    score = 0;
    i = 0;
    do {
        magnet[i].tend = 1;
        magnet[i].mana = 399L;
        magnet[i].mode = 0x820;
        devil_magnet = 0x820;
        god_magnet = 0x820;
        magnet[i].pos = 0;
        battle_won[i] = 0;
        stats[i].rand_val = newrand() % 3;
        stats[i].next_action = stats[i].rand_val + (newrand() % 5) + 1;
        stats[i].timer1 = 0;
        stats[i].timer2 = 0;
    } while (++i != 2);
    clear_send();
    if (start_of_game == 3)
        magnet[0].mana = mana_values[6];
    if (in_conquest != -1 && level_number > 1235)
        magnet[1].mana = mana_values[3] + 200L;
    game_turn = 0;
    mode = 2;
    surender = -1;
    war = 0;
    right_button = 2;
    left_button = 2;
    inkey = 0;
    the_prot3 = the_prot1;
    i = 0;
    do {
        alt[i] = 0;
    } while (++i < 4225);
    i = 0;
    do {
        map_blk[i] = 0;
        map_alt[i] = 0;
        map_bk2[i] = 0;
        map_steps[i] = 0;
        map_who[i] = 0;
    } while (++i < 4096);
}

void make_alt()
{
    make_thing(2, 4);
    make_thing(4, 2);
    make_thing(3, 3);
}

void make_thing(dx, dy)
short dx, dy;
{
    register short x, y;

    x = newrand() % 64;
    y = newrand() % 64;
    while (raise_point(x, y) != 6) {
        x += (newrand() % (dx * 2 + 1)) + (-dx);
        y += (newrand() % (dy * 2 + 1)) + (-dy);
        if (x < 0)
            x = 0;
        if (x > 64)
            x = 64;
        if (y < 0)
            y = 0;
        if (y > 64)
            y = 64;
    }
}

short raise_point(x, y)
short x, y;
{
    register short rx, ry;
    register short *p, *q;

    rx = x;
    ry = y;
    if (rx > 64 || rx < 0 || ry > 64 || ry < 0)
        return 0;
    p = &alt[ry * 65 + rx];
    if (*p < 8) {
        build_count++;
        (*p)++;
        q = p;
        q++;
        rx++;
        if (*p - *q > 1)
            raise_point(rx, ry);
        q += 65;
        ry++;
        if (*p - *q > 1)
            raise_point(rx, ry);
        q--;
        rx--;
        if (*p - *q > 1)
            raise_point(rx, ry);
        q--;
        rx--;
        if (*p - *q > 1)
            raise_point(rx, ry);
        q -= 65;
        ry--;
        if (*p - *q > 1)
            raise_point(rx, ry);
        q -= 65;
        ry--;
        if (*p - *q > 1)
            raise_point(rx, ry);
        q++;
        rx++;
        if (*p - *q > 1)
            raise_point(rx, ry);
        q++;
        rx++;
        if (*p - *q > 1)
            raise_point(rx, ry);
        if (x < xmin)
            xmin = x;
        if (x > xmax)
            xmax = x;
        if (y < ymin)
            ymin = y;
        if (y > ymax)
            ymax = y;
    }
    return *p;
}

void make_map(x1, y1, x2, y2)
short x1, y1, x2, y2;
{
    register short x, y, blk, a, pos;
    short *p;

    for (x = x1; x <= x2; x++) {
        for (y = y1; y <= y2; y++) {
            blk = 0;
            pos = (y << 6) + x;
            p = &alt[y * 65 + x];
            a = (p[1] + p[65] + p[66] + p[0]) >> 2;
            if (p[0] > a)
                blk += 1;
            if (p[1] > a)
                blk += 2;
            if (p[66] > a)
                blk += 4;
            if (p[65] > a)
                blk += 8;
            if (map_blk[pos] != 0x2f || (!blk && !a))
                map_blk[pos] = blk;
            else
                blk = map_blk[pos];
            if (a && !blk) {
                a--;
                blk = 15;
            }
            if (!a && blk != 15 && blk)
                blk += 16;
            map_alt[pos] = a;
            if (map_blk[pos] != 0x2f)
                map_blk[pos] = blk;
            else
                blk = 0x2f;
            if (!blk)
                map_bk2[pos] = 0;
            map_steps[pos] = 0;
        }
    }
}

void draw_map(x1, y1, x2, y2)
short x1, y1, x2, y2;
{
    register short x, y;
    short col;

    for (x = x1; x <= x2; x++) {
        for (y = y1; y <= y2; y++) {
            if ((col = map_colour[map_blk[(y << 6) + x]]) == 25)
                col = map_colour[31];
            pixel(back_scr, x + 64 - y, (x + y) >> 1, col);
        }
    }
}

void mod_map(x1, y1, x2, y2)
short x1, y1, x2, y2;
{
    register short x, y, pos, a, b;

    for (x = x1; x <= x2; x++) {
        for (y = y1; y <= y2; y++) {
            pos = (y << 6) + x;
            a = map_alt[pos];
            b = map_blk[pos];
            if (a && !b) {
                a--;
                b = 15;
            }
            if (!a && b != 15 && b) {
                b += 16;
            }
            map_alt[pos] = a;
            if (map_blk[pos] != 0x2f)
                map_blk[pos] = b;
            map_steps[pos] = 0;
        }
    }
}

short lower_point(x, y)
short x, y;
{
    register short rx, ry;
    register short *p, *q;

    rx = x;
    ry = y;
    if (rx > 64 || rx < 0 || ry > 64 || ry < 0)
        return 0;
    p = &alt[ry * 65 + rx];
    if (*p) {
        build_count++;
        (*p)--;
        q = p;
        q++;
        rx++;
        if (*q - *p > 1)
            lower_point(rx, ry);
        q += 65;
        ry++;
        if (*q - *p > 1)
            lower_point(rx, ry);
        q--;
        rx--;
        if (*q - *p > 1)
            lower_point(rx, ry);
        q--;
        rx--;
        if (*q - *p > 1)
            lower_point(rx, ry);
        q -= 65;
        ry--;
        if (*q - *p > 1)
            lower_point(rx, ry);
        q -= 65;
        ry--;
        if (*q - *p > 1)
            lower_point(rx, ry);
        q++;
        rx++;
        if (*q - *p > 1)
            lower_point(rx, ry);
        q++;
        rx++;
        if (*q - *p > 1)
            lower_point(rx, ry);
        if (x < xmin)
            xmin = x;
        if (x > xmax)
            xmax = x;
        if (y < ymin)
            ymin = y;
        if (y > ymax)
            ymax = y;
    }
    return *p;
}

void one_block_flat(pos, who)
short pos;
short who;
{
    register short x, y;
    short bx, by;
    short rem;
    short avg;
    struct s_stats *st;

    st = &stats[who];
    if (st->done || magnet[who].mana < 20L || magnet[who].population > 50 ||
        !(st->flags & 1) || (game_mode & 4))
        return;

    bx = pos & 0x3f;
    by = pos >> 6;
    avg = alt[by * 65 + bx] + alt[by * 65 + bx + 1] +
          alt[by * 65 + bx + 66] + alt[by * 65 + bx + 65];
    if (avg == 1)
        return;

    rem = avg % 4;
    avg = avg / 4;

    for (x = bx; x <= bx + 1; x++) {
        for (y = by; y <= by + 1; y++) {
            if (rem == 3) {
                if (alt[y * 65 + x] == avg) {
                    st->type = 1;
                    st->x = x;
                    st->y = y;
                    st->done = 1;
                    return;
                }
            } else if (rem == 1) {
                if (alt[y * 65 + x] > avg && !(game_mode & 8)) {
                    st->type = 2;
                    st->x = x;
                    st->y = y;
                    st->done = 1;
                    return;
                }
            }
        }
    }
}

void paint_the_map(st)
register struct s_stats *st;
{
    if (paint_map) {
        st->x = cur_x;
        st->y = cur_y;
        switch (inkey) {
        case 0x5f:
            st->type = shift ? 9 : 7;
            break;
        case 0x5d:
            st->type = shift ? 10 : 8;
            break;
        case 0x5b:
            st->type = 11;
            break;
        case 0x59:
            st->type = 12;
            break;
        case 0x57:
            st->type = 13;
            break;
        case 0x55:
            st->x = shift;
            st->type = 14;
            st->y = 9;
            break;
        case 0x53:
            st->x = shift;
            st->type = 14;
            st->y = 10;
            break;
        case 0x51:
            st->type = 14;
            st->y = 11;
            break;
        case 0x73:
            st->type = 14;
            st->y = 12;
            break;
        default:
            if (inkey >= 0xed && inkey <= 0xfd) {
                st->x = (unsigned short)(16 - (inkey - 0xed)) >> 1;
                st->type = 14;
                st->y = 13;
            }
            break;
        }
    }
}

void zoom_map(button)
short button;
{
    short x;
    short y;
    short i;
    short wrapped;
    short pad10;
    struct s_stats *st;

    x = (mousex >> 1) + mousey - 32;
    y = mousey - (mousex >> 1) + 32;
    if (x >= 0 && x < 64 && y >= 0 && y < 64) {
        x -= 3;
        y -= 3;
        if (x < 0)
            x = 0;
        if (x > 56)
            x = 56;
        if (y < 0)
            y = 0;
        if (y > 56)
            y = 56;
        xoff = x;
        yoff = y;
    } else {
        st = &stats[player];
        if (x > 274) {
            x = (x - 272) / 16;
            y = (y - 32) / 16;
            if (!x) {
                if (!y) {
                    toggle_icon(d_screen, x, y, 0x17e4);
                    st->type = 14;
                    st->y = 7;
                    st->x = button;
                } else if (y == 3) {
                    toggle_icon(back_scr, x, y, 0x17e4);
                    if (!music_off)
                        music_off = 1;
                    else
                        music_off = 0;
                    if (music_off)
                        kill_effect(0, 4);
                } else if (y == 4) {
                    toggle_icon(back_scr, x, y, 0x17e4);
                    if (!effect_off)
                        effect_off = 1;
                    else
                        effect_off = 0;
                    if (effect_off)
                        kill_effect(0, 4);
                }
            } else if (x == 1) {
                if (y == 1) {
                    toggle_icon(d_screen, x, y, 0x17e4);
                    st->y = 8;
                    st->type = 14;
                } else if (y == 3) {
                    st->type = 14;
                    st->y = 6;
                }
            } else if (x == 2 && y == 2) {
                toggle_icon(d_screen, x, y, 0x17e4);
                st->y = 2;
                st->type = 14;
            }
        } else if (y >= 146) {
            y = (y - 144) / 16;
            x = (x - 96) / 16;
            if (x <= 5 && x >= 3 && y >= 0 && y <= 2) {
                toggle_icon(d_screen, x, y, 0x12c0);
                if (x == 4 && y == 1) {
                    if (view_who) {
                        xoff = (peeps[view_who - 1].pos & 0x3f) - 3;
                        yoff = (peeps[view_who - 1].pos >> 6) - 3;
                    }
                } else {
                    xoff = (x == 5) + xoff - (x == 3);
                    yoff = (y == 2) + yoff - (y == 0);
                    if (xoff < 0)
                        xoff = 0;
                    if (xoff > 56)
                        xoff = 56;
                    if (yoff < 0)
                        yoff = 0;
                    if (yoff > 56)
                        yoff = 56;
                }
            } else {
                switch (x) {
                case 0:
                    if (!y) {
                        toggle_icon(d_screen, x, y, 0x12c0);
                        st->type = 14;
                        st->y = 4;
                    }
                    break;
                case 1:
                    if (!y && !paint_map) {
                        toggle_icon(d_screen, x, y, 0x12c0);
                        st->type = 14;
                        st->y = 3;
                    }
                    if (y == 1) {
                        toggle_icon(d_screen, x, y, 0x12c0);
                        st->type = 6;
                        st->x = xoff;
                        st->y = yoff;
                    }
                    break;
                case 2:
                    if (!y) {
                        toggle_icon(d_screen, x, y, 0x12c0);
                        st->type = 3;
                        st->x = xoff;
                        st->y = yoff;
                    } else if (y == 1) {
                        toggle_icon(d_screen, x, y, 0x12c0);
                        st->type = 14;
                        st->y = 5;
                    } else if (y == 2) {
                        toggle_icon(d_screen, x, y, 0x12c0);
                        if ((magnet[player].mana > mana_values[4] &&
                             (stats[player].flags & 0x10)) ||
                            paint_map) {
                            set_mode_icons(x, y);
                            mode = (mode & 3) | 8;
                            pointer = 5;
                        }
                    }
                    break;
                case 3:
                    if (y == 3) {
                        st->type = 14;
                        st->y = 1;
                        st->x = 0;
                    }
                    break;
                case 4:
                    if (y == 3) {
                        st->type = 14;
                        st->y = 1;
                        st->x = 1;
                    } else if (y == 4) {
                        st->type = 14;
                        st->y = 1;
                        st->x = 3;
                    }
                    break;
                case 5:
                    if (y == 3) {
                        st->type = 14;
                        st->y = 1;
                        st->x = 2;
                    }
                    break;
                case 6:
                    if (!y || y == 1) {
                        set_mode_icons(x, y);
                        mode = y + 1;
                        if (y == 1)
                            pointer = (player == 1) * 3 + 1;
                        else
                            pointer = y;
                    } else if (y == 2) {
                        set_mode_icons(x, y);
                        mode = (mode & 3) | 4;
                        pointer = player + 2;
                    }
                    break;
                case 7:
                    if (!y) {
                        toggle_icon(d_screen, x, y, 0x12c0);
                        if (!button) {
                            if (magnet[player].mode) {
                                xoff = (magnet[player].mode & 0x3f) - 3;
                                yoff = (magnet[player].mode >> 6) - 3;
                            }
                        } else if (magnet[player].pos) {
                            xoff = (peeps[magnet[player].pos - 1].pos & 0x3f) - 3;
                            yoff = (peeps[magnet[player].pos - 1].pos >> 6) - 3;
                            set_temp_view(magnet[player].pos);
                        } else {
                            xoff = (magnet[player].mode & 0x3f) - 3;
                            yoff = (magnet[player].mode >> 6) - 3;
                        }
                    } else if (y == 1) {
                        toggle_icon(d_screen, x, y, 0x12c0);
                        if (no_peeps) {
                            if (view_fight >= no_peeps)
                                view_fight = 0;
                            i = view_fight + 1;
                            wrapped = 0;
                            for (;;) {
                                if (i >= no_peeps)
                                    i = 0;
                                if (view_fight + 1 == i && wrapped)
                                    break;
                                wrapped = 1;
                                if ((peeps[i].flags & 8) && peeps[i].population) {
                                    xoff = (peeps[i].pos & 0x3f) - 3;
                                    yoff = (peeps[i].pos >> 6) - 3;
                                    view_fight = i;
                                    set_temp_view(i + 1);
                                    break;
                                }
                                i++;
                            }
                        }
                    }
                    break;
                case 8:
                    if (!y) {
                        toggle_icon(d_screen, x, y, 0x12c0);
                        if (button)
                            ;
                        if (no_peeps) {
                            if (view_people >= no_peeps)
                                view_people = 0;
                            i = view_people + 1;
                            wrapped = 0;
                            while (view_people + 1 != i || !wrapped) {
                                if (i == no_peeps)
                                    i = 0;
                                wrapped = 1;
                                if (peeps[i].player == player && peeps[i].population > 0) {
                                    if (!button && peeps[i].flags == 1) {
                                        xoff = (peeps[i].pos & 0x3f) - 3;
                                        yoff = (peeps[i].pos >> 6) - 3;
                                        view_people = i;
                                        set_temp_view(i + 1);
                                        break;
                                    }
                                    if (button && peeps[i].target) {
                                        xoff = (peeps[i].pos & 0x3f) - 3;
                                        yoff = (peeps[i].pos >> 6) - 3;
                                        view_people = i;
                                        set_temp_view(i + 1);
                                        break;
                                    }
                                }
                                i++;
                            }
                        }
                    }
                    break;
                default:
                    break;
                }
            }
        }
    }
    if (xoff < 0)
        xoff = 0;
    if (xoff > 56)
        xoff = 56;
    if (yoff < 0)
        yoff = 0;
    if (yoff > 56)
        yoff = 56;
    if (!left_button)
        left_button = 2;
    if (!right_button)
        right_button = 2;
}

