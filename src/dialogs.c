#include "populous.h"

short save_load(is_save)
short is_save;
{
    char title[10];
    char path[70];
    char *dir_buf;
    struct s_button ok_btn;
    short num_files;
    short top;
    short i;
    short j;
    short k;
    short len;
    short dirty;
    long fh;

    dir_buf = (char *)w_screen;
    dirty = 15;
    set_pri(0);
    if (is_save) {
        strcpy(ok_btn.text, "SAVE");
        strcpy(title, "SAVE GAME");
    } else {
        strcpy(ok_btn.text, "LOAD");
        strcpy(title, "LOAD GAME");
    }
    requester(d_screen, 72, 16, 176, 176, &ok_btn, &end_cancel);
    text(d_screen, 88, 24, title);
    text(d_screen, 216, 34, "\210");
    text(d_screen, 216, 122, "\211");
    text(d_screen, 88, 132, "DIRECTORY");
    text(d_screen, 88, 151, "FILE NAME");
    text(d_screen, 88, 141, &blank_box[3]);
    text(d_screen, 88, 160, &blank_box[3]);
    do {
        if (dirty & 1) {
            for (i = 0; i < 12; i++)
                text(d_screen, 88, (i << 3) + 34, &blank_box[3]);
            if (num_files = get_a_dir(drawer, dir_buf))
                sort(num_files, dir_buf);
            top = 0;
        }
        if (dirty & 2) {
            for (i = 0; i < 12; i++)
                text(d_screen, 88, (i << 3) + 34, &blank_box[3]);
            for (i = 0, j = top; i < 12; i++, j++) {
                len = (j < num_files) ? strlen(dir_buf + (j << 5)) : 0;
                for (k = 0; k < 16; k++) {
                    if (k < len)
                        path[k] = dir_buf[(j << 5) + k];
                    else
                        path[k] = 0x82;
                }
                path[k] = 0;
                text(d_screen, 88, (i << 3) + 34, path);
            }
        }
        if (dirty & 4) {
            len = strlen(drawer);
            for (k = 0; k < 16; k++) {
                if (k < len)
                    path[k] = drawer[k];
                else
                    path[k] = 0x82;
            }
            path[k] = 0;
            text(d_screen, 88, 141, path);
        }
        if (dirty & 8) {
            len = strlen(filename);
            for (k = 0; k < 16; k++) {
                if (k < len)
                    path[k] = filename[k];
                else
                    path[k] = 0x82;
            }
            path[k] = 0;
            text(d_screen, 88, 160, &blank_box[3]);
            text(d_screen, 88, 160, path);
        }
        dirty = 0;
        left_button = 2;
        while (1) {
            if (!left_button)
                break;
        }
        if (mousex >= 88 && mousex <= 216) {
            if (mousey >= 34 && mousey <= 130) {
                i = ((mousey - 34) >> 3) + top;
                if (i < num_files) {
                    strcpy(filename, dir_buf + (i << 5));
                    dirty = 8;
                }
            } else if (mousey >= 141 && mousey <= 149) {
                get_name(d_screen, drawer, 88, 141, 16, &ok_btn, &end_cancel);
                dirty = 3;
            } else if (mousey >= 160 && mousey <= 168) {
                get_name(d_screen, filename, 88, 160, 16, &ok_btn, &end_cancel);
            }
        } else if (mousex >= 216 && mousex <= 224) {
            if (mousey >= 34 && mousey <= 42 && top) {
                top--;
                dirty = 2;
            } else if (mousey >= 122 && mousey <= 130 && top + 5 < num_files) {
                top++;
                dirty = 2;
            }
        }
        if (i = check_cancel(&ok_btn, &end_cancel)) {
            left_button = 2;
            if (i == 1 && filename[0]) {
                strcpy(path, drawer);
                j = strlen(path) - 1;
                if (j > 0) {
                    if (path[j] != ':' && path[j] != '/')
                        path[++j] = '/';
                    path[++j] = 0;
                }
                strcat(path, filename);
                if (is_save) {
                    if (save_game(path)) {
                        text(d_screen, 88, 151, &blank[11]);
                        text(d_screen, 88, 151, "ERROR IN SAVING");
                        left_button = 2;
                        right_button = 2;
                        while (1) {
                            if (!left_button || !right_button)
                                break;
                        }
                        text(d_screen, 88, 151, &blank[11]);
                        text(d_screen, 88, 151, "FILE NAME");
                        continue;
                    }
                    saved = 1;
                    do {
                        if ((fh = Open("level.dat", 1005L)) > 0)
                            Close(fh);
                        else
                            do_message(g_text[16], 0);
                    } while (fh <= 0);
                } else {
                    load_game(path);
                }
                set_pri(127);
                return 1;
            }
            set_pri(127);
            return 0;
        }
    } while (1);
}

short show_world()
{
    char num_buf[10];
    char *str;
    short unused16;
    short level;
    short i;
    short edit_mode;
    long fh;
    struct s_button ok_btn;
    struct s_button cancel_btn;

    edit_mode = 0;
    strcpy(ok_btn.text, "START GAME");
    strcpy(cancel_btn.text, "NEW GAME");
    if (!message[0])
        strcpy(message, "GENESIS");
restart:
    requester(d_screen, 16, 24, 288, 160, &ok_btn, &cancel_btn);
    text(d_screen, c_text[0].x + 16, c_text[0].y + 24, c_text[0].text);
    do {
        text(d_screen, 32, 44, &blank_box[3]);
        text(d_screen, 32, 44, message);
        if (edit_mode) {
            get_name(d_screen, message, 32, 44, 16, &ok_btn, &cancel_btn);
            text(d_screen, c_text[1].x + 16, c_text[1].y + 24, blank);
        }
        if (atoi(message)) {
            seed = start_seed = atoi(message);
            message[0] = 0;
            return -1;
        }
        if (message[0]) {
            if (!strcmp(message, "GENESIS"))
                level = 0;
            else
                level = decode(message);
            if (level < 0)
                text(d_screen, c_text[1].x + 16, c_text[1].y + 24, "NO SUCH WORLD");
        }
    } while (level < 0);
    edit_mode = 1;
    i = level / 25;
    if ((fh = Open("level.dat", 1005L)) > 0) {
        if (Seek(fh, (long)(i * sizeof(struct s_conquest)), -1L) != -1L)
            Read(fh, &conquest, 10L);
        Close(fh);
    } else {
        edit_mode = 0;
        do_message(g_text[16], 0);
        goto restart;
    }
    do {
        left_button = 2;
        for (i = 1; i < 15; i++) {
            switch (i) {
            case 1:
                word_asc(num_buf, level / 5);
                put_in_string(c_text[i].text, num_buf, c_text[i].x2);
                break;
            case 2:
                put_in_string(c_text[i].text, con_text[conquest.terrain], c_text[i].x2);
                break;
            case 3:
                put_in_string(c_text[i].text, con_text[((unsigned short)(10 - conquest.speed) >> 1) + 4], c_text[i].x2);
                break;
            case 4:
                put_in_string(c_text[i].text, con_text[((unsigned short)(10 - conquest.enemy_skill) >> 1) + 9], c_text[i].x2);
                break;
            case 5:
                if (conquest.mode & 4)
                    str = con_text[14];
                else if (conquest.mode & 16)
                    str = con_text[15];
                else if (conquest.mode & 8)
                    str = con_text[16];
                else
                    str = con_text[17];
                put_in_string(c_text[i].text, str, c_text[i].x2);
                break;
            case 6:
                if (conquest.mode & 2)
                    str = con_text[19];
                else
                    str = con_text[18];
                put_in_string(c_text[i].text, str, c_text[i].x2);
                break;
            case 7:
                if (conquest.mode & 1)
                    str = con_text[21];
                else
                    str = con_text[20];
                put_in_string(c_text[i].text, str, c_text[i].x2);
                break;
            case 8:
                break;
            case 9:
                word_asc(num_buf, conquest.your_pop);
                text(d_screen, c_text[i].x + c_text[i].x2 + 16, c_text[i].y + 24, num_buf);
                word_asc(num_buf, conquest.enemy_pop);
                text(d_screen, c_text[i].x + c_text[i].x2 + 72, c_text[i].y + 24, num_buf);
                break;
            default:
                if (conquest.player_powers & (1 << (i - 10)))
                    str = con_text[22];
                else
                    str = con_text[23];
                text(d_screen, c_text[i].x + c_text[i].x2 + 16, c_text[i].y + 24, str);
                if (conquest.enemy_powers & (1 << (i - 10)))
                    str = con_text[22];
                else
                    str = con_text[23];
                text(d_screen, c_text[i].x + c_text[i].x2 + 72, c_text[i].y + 24, str);
                break;
            }
            text(d_screen, c_text[i].x + 16, c_text[i].y + 24, c_text[i].text);
        }
        while (1) {
            if (!left_button)
                break;
        }
        if ((i = check_cancel(&ok_btn, &cancel_btn)) && i == 2) {
            message[0] = 0;
            goto restart;
        }
    } while (i != 1);
    player = 0;
    not_player = 1;
    stats[1].computer = 1;
    stats[0].computer = 0;
    stats[0].done = 1;
    stats[1].done = 0;
    serial_off = 1;
    paint_map = 0;
    war = 0;
    level_number = level;
    return level;
}

void game_options()
{
    short i;
    short redraw;
    short old_serial;
    short old_paint;
    short old_player;
    short old_comp;
    short old_conquest;
    short tmp;

    redraw = 1;
    old_serial = serial_off;
    old_paint = paint_map;
    old_player = player;
    old_comp = stats[player].computer;
    old_conquest = in_conquest;
    bring_up_two = 0;
    game_text[1].text[0] = serial_off + 0x80;
    game_text[2].text[0] = (!serial_off) + 0x80;
    game_text[3].text[0] = (!paint_map) + 0x80;
    game_text[4].text[0] = paint_map + 0x80;
    game_text[5].text[0] = (!player) + 0x80;
    game_text[6].text[0] = player + 0x80;
    game_text[7].text[0] = (!stats[player].computer) + 0x80;
    game_text[8].text[0] = stats[player].computer + 0x80;
    game_text[9].text[0] = (in_conquest != -1) + 0x80;
    game_text[10].text[0] = (in_conquest == -1) + 0x80;
    saved = 0;
    while (1) {
        if (redraw) {
            requester(d_screen, 16, 16, 288, 176, &end_ok, &end_cancel);
            redraw = 0;
        }
        for (i = 0; i < 17; i++)
            text(d_screen, game_text[i].x + 16, game_text[i].y + 16, game_text[i].text);
        left_button = 2;
        while (1) {
            if (!left_button)
                break;
        }
        for (i = 0; i < 17; i++) {
            if (mousex >= game_text[i].x + 16 &&
                mousex <= game_text[i].x + game_text[i].x2 + 16 &&
                mousey >= game_text[i].y + 16 &&
                mousey <= game_text[i].y + 24)
                break;
        }
        if (i < 9 && in_conquest != -1)
            i = 19;
        switch (i) {
        case 1:
            game_text[i].text[0] = 0x81;
            game_text[i + 1].text[0] = 0x80;
            if (!serial_off) {
                stats[player].computer = 0;
                stats[player].computer = 1;
                game_text[7].text[0] = 0x81;
                game_text[8].text[0] = 0x80;
                serial_off = 1;
            }
            break;
        case 2:
            if (serial_off) {
                game_text[i].text[0] = 0x81;
                game_text[i - 1].text[0] = 0x80;
                if (two_players(0))
                    goto done;
                redraw = 1;
            } else {
                bring_up_two = 1;
                return;
            }
            break;
        case 3:
            game_text[i].text[0] = 0x81;
            game_text[i + 1].text[0] = 0x80;
            paint_map = 0;
            break;
        case 4:
            game_text[i].text[0] = 0x81;
            game_text[i - 1].text[0] = 0x80;
            paint_map = 1;
            break;
        case 5:
            game_text[i].text[0] = 0x81;
            game_text[i + 1].text[0] = 0x80;
            set_tend_icons(-1, -1);
            set_mode_icons(-1, -1);
            tmp = stats[not_player].computer;
            stats[0].computer = stats[player].computer;
            stats[1].computer = tmp;
            player = 0;
            if (mode == 2)
                pointer = 1;
            else if (mode & 4)
                pointer = player + 2;
            if (!player)
                not_player = 1;
            else
                not_player = 0;
            set_tend_icons(-1, -1);
            set_mode_icons(-1, -1);
            break;
        case 6:
            game_text[i].text[0] = 0x81;
            game_text[i - 1].text[0] = 0x80;
            set_tend_icons(-1, -1);
            set_mode_icons(-1, -1);
            tmp = stats[not_player].computer;
            stats[1].computer = stats[player].computer;
            stats[0].computer = tmp;
            player = 1;
            if (mode == 2)
                pointer = 4;
            else if (mode & 4)
                pointer = player + 2;
            if (!player)
                not_player = 1;
            else
                not_player = 0;
            set_tend_icons(-1, -1);
            set_mode_icons(-1, -1);
            break;
        case 7:
            game_text[i].text[0] = 0x81;
            game_text[i + 1].text[0] = 0x80;
            stats[player].computer = 0;
            if (serial_off)
                stats[!player].computer = 1;
            break;
        case 8:
            game_text[i].text[0] = 0x81;
            game_text[i - 1].text[0] = 0x80;
            stats[player].computer = 1;
            if (serial_off)
                stats[!player].computer = 1;
            break;
        case 9:
            if (serial_off) {
                game_text[i].text[0] = 0x81;
                game_text[i + 1].text[0] = 0x80;
                message[0] = 0;
                in_conquest = show_world();
                new_map = 1;
                goto done;
            }
            break;
        case 10:
            game_text[i].text[0] = 0x81;
            game_text[i - 1].text[0] = 0x80;
            in_conquest = -1;
            break;
        case 11:
            set_options();
            redraw = 1;
            break;
        case 12:
            if (save_load(1))
                goto done;
            redraw = 1;
            break;
        case 13:
            if (serial_off) {
                if (save_load(0))
                    goto done;
                redraw = 1;
            }
            break;
        case 14:
            new_map = 1;
            goto done;
        case 15:
            new_map = ground_in + 2;
            goto done;
        case 16:
            surender = player;
            goto done;
        default:
            break;
        }
        if (i = check_cancel(&end_ok, &end_cancel)) {
            if (i == 2) {
                serial_off = old_serial;
                paint_map = old_paint;
                if (player != old_player) {
                    set_tend_icons(-1, -1);
                    set_mode_icons(-1, -1);
                    player = old_player;
                }
                if (!player)
                    not_player = 1;
                else
                    not_player = 0;
                stats[player].computer = old_comp;
                in_conquest = old_conquest;
            }
            break;
        }
    }
done:
    return_to_game();
}
