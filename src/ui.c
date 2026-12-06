#include "populous.h"

void set_tend_icons(x, y)
short x, y;
{
    if (magnet[player].tend == 0)
        toggle_icon(back_scr, 3, 3, 0x12c0);
    else if (magnet[player].tend == 1)
        toggle_icon(back_scr, 4, 3, 0x12c0);
    else if (magnet[player].tend == 2)
        toggle_icon(back_scr, 5, 3, 0x12c0);
    else if (magnet[player].tend == 3)
        toggle_icon(back_scr, 4, 4, 0x12c0);
    if (x >= 0)
        toggle_icon(back_scr, x, y, 0x12c0);
}

void set_mode_icons(x, y)
short x, y;
{
    if (mode & 4)
        toggle_icon(back_scr, 6, 2, 0x12c0);
    else if (mode & 8)
        toggle_icon(back_scr, 2, 2, 0x12c0);
    else
        toggle_icon(back_scr, 6, mode - 1, 0x12c0);
    if (x >= 0)
        toggle_icon(back_scr, x, y, 0x12c0);
}

void set_temp_view();

void interogate()
{
    register short i;
    register struct s_sprite *sp;

    for (i = 0, sp = sprite; i < no_sprites; i++, sp++) {
        if (mousex >= sp->x && mousex <= sp->x + 12 &&
            mousey >= sp->y && mousey <= sp->y + 8) {
            if (mode == 1) {
                if (!right_button)
                    set_temp_view(sp->who);
                else {
                    view_timer = 0;
                    view_who = sp->who;
                }
            }
            break;
        }
    }
}

void move_mana()
{
    register short i, step;

    for (i = 0; magnet[player].mana > mana_values[i]; i++)
        ;
    if (i <= 9) {
        step = ((magnet[player].mana - mana_values[i - 1]) << 3) /
               (mana_values[i] - mana_values[i - 1]);
        draw_sprite(w_screen, ((i - 1) << 4) + (step << 1) + 160,
                    ((i - 1) << 3) + step + 8, 0x45);
    } else {
        draw_sprite(w_screen, 0x137, 0x57, 0x45);
    }
}

void set_temp_view(who)
short who;
{
    if (!view_timer)
        old_view_who = view_who;
    view_timer = 10;
    view_who = who;
}

void put_in_string(dst, src, skip)
char *dst;
char *src;
short skip;
{
    while (skip) {
        *dst++;
        skip--;
    }
    while (*src) {
        *dst++ = *src++;
    }
    *dst = 0;
}

void toggle_button(x, y, btn)
short x, y;
struct s_button *btn;
{
    btn->text[0] = (btn->text[0] == 0x80) ? 0x81 : 0x80;
    text(d_screen, x + btn->x, y + btn->y, btn->text);
}

short check_cancel(b1, b2)
struct s_button *b1, *b2;
{
    if (!left_button) {
        if (b1 && mousex >= b1->x && mousex <= b1->x2 &&
            mousey >= b1->y && mousey <= b1->y + 16)
            return 1;
        if (b2 && mousex >= b2->x && mousex <= b2->x2 &&
            mousey >= b2->y && mousey <= b2->y + 16)
            return 2;
    }
    return 0;
}

void sort(n, names)
short n;
char *names;
{
    register short j, i, k, limit;
    short gap;
    char tmp[40];

    gap = n;
    while ((gap >>= 1) != 0) {
        limit = n - gap;
        k = 1;
        do {
            i = k;
            do {
                j = i + gap;
                if (strcmp(names + ((i - 1) << 5), names + ((j - 1) << 5)) > 0) {
                    strcpy(tmp, names + ((i - 1) << 5));
                    strcpy(names + ((i - 1) << 5), names + ((j - 1) << 5));
                    strcpy(names + ((j - 1) << 5), tmp);
                    i -= gap;
                } else {
                    break;
                }
            } while (i >= 1);
        } while (++k <= limit);
    }
}

short do_message(msg, has_cancel)
char *msg;
short has_cancel;
{
    struct s_button *cancel;
    short res;

    if (has_cancel)
        cancel = &end_cancel;
    else
        cancel = 0;
    requester(d_screen, 40, 60, 256, 48, &end_ok, cancel);
    text(d_screen, 56, 72, msg);
    do {
        left_button = 2;
        while (left_button)
            ;
    } while (!(res = check_cancel(&end_ok, cancel)));
    left_button = 2;
    return res;
}

void get_a_message(buf)
char *buf;
{
    requester(d_screen, 40, 60, 256, 80, &end_ok, &end_cancel);
    text(d_screen, 168 - (strlen(g_text[0]) << 3) / 2, 76, g_text[0]);
    *buf = 0;
    get_name(d_screen, buf, 48, 100, 28, &end_ok, &end_cancel);
    left_button = 2;
}

void start_game()
{
    short unused;

    CloseWorkBench();
    open_channels();
    load_sound("gmusic1");
    read_back_scr();
    create_mouse();
    if (start_of_game == 3) {
        stats[0] = tutorial[0];
        stats[1] = tutorial[1];
        pause = 1;
        toggle_icon(back_scr, 1, 3, 0x17e4);
        seed = 0x69bc;
        start_seed = 0x69bc;
        game_mode = tutorial_game_mode;
    }
    pointer = 1;
    left_button = 2;
    Setscreen(back_scr, back_scr, -1);
    the_prot5 = the_prot4;
}

void code(buf, num)
char *buf;
short num;
{
    register short i, j;

    for (i = 0; start[num & 31][i]; i++)
        buf[i] = start[num & 31][i];
    for (j = 0; mid[(num >> 5) & 31][j]; j++, i++)
        buf[i] = mid[(num >> 5) & 31][j];
    for (j = 0; end[(num >> 10) & 31][j]; j++, i++)
        buf[i] = end[(num >> 10) & 31][j];
    buf[i] = 0;
}

short decode(buf)
unsigned char *buf;
{
    register unsigned short i, j;
    short code_val;
    short pos;

    pos = 0;
    i = 0;
    do {
        j = 0;
        for (; start[i][j] && buf[pos + j] == start[i][j]; j++)
            ;
        if (!start[i][j]) {
            pos += j;
            break;
        }
    } while (++i < 32);
    if (i == 32)
        return -1;
    code_val = i;

    i = 0;
    do {
        j = 0;
        for (; mid[i][j] && buf[pos + j] == mid[i][j]; j++)
            ;
        if (!mid[i][j]) {
            pos += j;
            break;
        }
    } while (++i < 32);
    if (i == 32)
        return -2;
    code_val |= (i << 5);

    i = 0;
    do {
        j = 0;
        for (; end[i][j] && buf[pos + j] == end[i][j]; j++)
            ;
        if (!end[i][j]) {
            pos += j;
            break;
        }
    } while (++i < 32);
    if (i == 32)
        return -3;
    if (strlen(buf) != pos)
        return -4;
    code_val |= (i << 10);

    for (i = 0; i <= 5000; i += 5) {
        seed = i;
        j = newrand();
        if (j == code_val)
            return i;
    }
    return -5;
}

void get_name(scr, buf, x, y, len, ok, cancel)
void *scr;
unsigned char *buf;
short x, y, len;
struct s_button *ok, *cancel;
{
    char clear[40];
    short i;
    short flag;
    short pos;

    pos = strlen(buf);
    flag = 0;
    for (i = 0; i != len; i++) {
        if (!buf[i])
            flag = 1;
        if (buf[i] <= ' ' || flag)
            buf[i] = 0x82;
        clear[i] = 0x82;
    }
    buf[i] = 0;
    clear[i] = 0;
    left_button = 2;
    text(scr, x, y, clear);
    flag = 0;
    while (1) {
        if (!((flag++) % (len + 20)))
            buf[pos] = (buf[pos] == 0x82) + 0x82;
        text(scr, x, y, buf);
        if (keyboard()) {
            if (asckey >= ' ' && asckey <= 'z' && pos < len - 1) {
                buf[pos] = 0x82;
                text(scr, x, y, buf);
                if (asckey >= 'a' && asckey <= 'z')
                    asckey -= ' ';
                buf[pos++] = asckey;
            } else if ((asckey == 8 || asckey == 127) && pos) {
                buf[pos--] = 0x82;
            } else if (asckey == 13) {
                break;
            }
        }
        if (i = check_cancel(ok, cancel)) {
            if (i == 2) {
                buf[0] = 0;
                return;
            }
            break;
        }
        if (!left_button)
            left_button = 2;
    }
    buf[pos] = 0x82;
    text(scr, x, y, buf);
    for (i = len - 1; buf[i] > 0x80 && i >= 0; i--)
        buf[i] = 0;
}

void set_options()
{
    short i;
    short j;
    char buf[40];
    short old_mode;

    old_mode = game_mode;
    requester(d_screen, 32, 24, 256, 112, &end_ok, &end_cancel);
    text(d_screen, set_text[0].x + 32, set_text[0].y + 24, set_text[0].text);
    for (i = 0; i < 5; i++) {
        j = (((1 << i) & game_mode) != 0) + 1;
        text(d_screen, set_text[(i * 2) + j].x + 32, set_text[(i * 2) + j].y + 24, blank);
        text(d_screen, set_text[(i * 2) + j].x + 32, set_text[(i * 2) + j].y + 24, set_text[(i * 2) + j].text);
    }
    strcpy(buf, "LANDSCAPE NO ");
    word_asc(&buf[13], start_seed);
    i--;
    text(d_screen, set_text[(i * 2) + j].x + 32, set_text[(i * 2) + j].y + 34, buf);
    while (1) {
        left_button = 2;
        while (1) {
            if (!left_button)
                break;
        }
        for (i = 1; i < 10; i += 2) {
            if (mousex >= set_text[i].x + 32 && in_conquest == -1 &&
                mousex <= set_text[i].x + set_text[i].x2 + 32 &&
                mousey >= set_text[i].y + 24 && mousey <= set_text[i].y + 32) {
                j = 1 << (i >> 1);
                game_mode ^= j;
                if (game_mode & j)
                    j = i + 1;
                else
                    j = i;
                text(d_screen, set_text[j].x + 32, set_text[j].y + 24, blank);
                text(d_screen, set_text[j].x + 32, set_text[j].y + 24, set_text[j].text);
                break;
            }
        }
        if (i = check_cancel(&end_ok, &end_cancel)) {
            if (i == 2)
                game_mode = old_mode;
            break;
        }
    }
    return_to_game();
}

void requester(scr, x, y, w, h, ok, cancel)
void *scr;
register short x, y;
short w, h;
struct s_button *ok, *cancel;
{
    register short i, j;
    short saved_j;
    short k;
    short ok_len;

    tempo = 0;
    x >>= 4;
    w >>= 4;
    ok_len = strlen(ok->text) >> 1;
    draw_icon(scr, x, y, 12);
    for (i = 1; i < w - 1; i++)
        draw_icon(scr, x + i, y, 13);
    draw_icon(scr, x + i, y, 14);
    for (i = y + 16; i < (y + h) - 16; i += 16) {
        draw_icon(scr, x, i, 18);
        for (j = 1; j < w - 1; j++)
            draw_icon(scr, x + j, i, 20);
        draw_icon(scr, x + j, i, 19);
    }
    draw_icon(scr, x, i, 15);
    j = 1;
    ok->y = i;
    if (cancel) {
        ok->x = (x + j) << 4;
        cancel->y = ok->y;
        draw_icon(scr, (j++) + x, i, 21);
        for (k = 0; k < ok_len; k++, j++)
            draw_icon(scr, x + j, i, 22);
        draw_icon(scr, (j++) + x, i, 23);
        text(scr, ok->x + 16, i + 3, ok->text);
        for (; j < (w - (strlen(cancel->text) >> 1)) - 3; j++)
            draw_icon(scr, x + j, i, 16);
        cancel->x = (x + j) << 4;
        draw_icon(scr, (j++) + x, i, 21);
        for (k = 0; k < (strlen(cancel->text) >> 1); k++, j++)
            draw_icon(scr, x + j, i, 22);
        draw_icon(scr, (j++) + x, i, 23);
        cancel->x2 = ((strlen(cancel->text) + 4) << 3) + cancel->x;
        text(scr, cancel->x + 16, i + 3, cancel->text);
    } else {
        for (j = 1; j < ((w >> 1) - (ok_len >> 1)) - 1; j++)
            draw_icon(scr, x + j, i, 16);
        ok->x = (x + j) << 4;
        draw_icon(scr, (j++) + x, i, 21);
        saved_j = j;
        for (k = 0; k < ok_len; k++, j++)
            draw_icon(scr, x + j, i, 22);
        draw_icon(scr, (j++) + x, i, 23);
        for (; j < w - 1; j++)
            draw_icon(scr, x + j, i, 16);
    }
    ok->x2 = ((strlen(ok->text) + 4) << 3) + ok->x;
    draw_icon(scr, x + j, i, 17);
    text(scr, ok->x + 16, i + 3, ok->text);
}

void options(who)
short who;
{
    short i;
    short j;
    char dot[2];
    short w;
    short x;
    struct s_stats old_stats;

    w = 288;
    x = 16;
    old_stats = stats[who];
    dot[0] = 0x87;
    dot[1] = 0;
    requester(d_screen, x, 16, w, 166, &end_ok, &end_cancel);
    stats[who].skill = 10 - stats[who].skill;
    stats[who].speed = 10 - stats[who].speed;
    do {
        left_button = 2;
        for (i = 0, j = 1; i < 14; i++) {
            if (!i) {
                if (!who)
                    strcpy(&option_text[i].text[12], "GOOD");
                else
                    strcpy(&option_text[i].text[12], "EVIL");
            }
            if (i >= 1 && i < 10) {
                option_text[i].text[0] = ((stats[who].flags & j) != 0) + 0x80;
                j <<= 1;
            }
            text(d_screen, option_text[i].x + 16, option_text[i].y + 16, option_text[i].text);
            if (i == 11)
                text(d_screen, (stats[who].skill * 8) + option_text[i].x + 40, option_text[i].y + 16, dot);
            else if (i == 13)
                text(d_screen, (stats[who].speed * 8) + option_text[i].x + 48, option_text[i].y + 16, dot);
        }
        while (1) {
            if (!left_button)
                break;
        }
        for (i = 1; i < 14; i++) {
            if (mousex < option_text[i].x + 16 ||
                mousex > option_text[i].x + option_text[i].x2 + 16 ||
                mousey < option_text[i].y + 16 ||
                mousey > option_text[i].y + 24)
                continue;
            break;
        }
        if (in_conquest == -1) {
            if (i < 10) {
                i = 1 << (i - 1);
                stats[who].flags ^= i;
            } else if (i == 11) {
                j = (mousex - (option_text[i].x + 40)) / 8;
                if (j >= 0 && j <= 9)
                    stats[who].skill = j;
            } else if (i == 13) {
                j = (mousex - (option_text[i].x + 48)) / 8;
                if (j >= 0 && j <= 9)
                    stats[who].speed = j;
            }
        }
        if (i = check_cancel(&end_ok, &end_cancel)) {
            if (i == 2)
                stats[who] = old_stats;
            else {
                stats[who].skill = 10 - stats[who].skill;
                stats[who].speed = 10 - stats[who].speed;
            }
            break;
        }
    } while (!i);
    return_to_game();
}

void return_to_game()
{
    long unused;

    copy_screen(w_screen, d_screen);
    left_button = 2;
}

void waitfor(ticks)
short ticks;
{
    long end_time;

    end_time = ticks + vbi_timer;
    do {
    } while (end_time > vbi_timer);
}
