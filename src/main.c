#include "populous.h"

void
animate()
{
    register short i;
    register struct s_sprite *sp;
    short unused1 = 0;
    short unused_arr[5];
    short unused2 = 0;
    char unused_buf[104];
    struct s_peep *p;

    xoff = 0;
    yoff = 0;
    setup_display(0, 1);
    toggle_icon(back_scr, 0, 3, 0x17e4);
    toggle_icon(back_scr, 0, 4, 0x17e4);
    toggle_icon(back_scr, 6, 1, 0x12c0);
    toggle_icon(back_scr, 4, 3, 0x12c0);
    if (start_of_game == 2) {
        start_of_game = 0;
        clr_wsc();
        swap_screens();
        while ((in_conquest = show_world()) == -1)
            ;
        return_to_game();
        setup_display(0, -1);
    }
    start_of_game = 0;
    while (1) {
        if (magnet[player].total_pop) {
            tempo = 50 - ((magnet[!player].total_pop / magnet[player].total_pop) * 2);
            if (tempo < 7)
                tempo = 7;
            beat_two = tempo / 3;
        } else {
            tempo = 0;
            beat_two = 1;
        }
        if (tempo_now > tempo)
            tempo_now = tempo;
        if (!toggle)
            toggle = 1;
        else
            toggle = 0;
        clr_wsc();
        no_sprites = 0;
        ok_to_build = 0;
        sound_effect = 0;
        if (mode == 2)
            pointer = (player * 3) + 1;
        move_mana();
        draw_it(xoff, yoff);
        for (i = 0, sp = sprite; i < no_sprites; i++, sp++) {
            if (sp->who >= 209)
                draw_s_32(w_screen, sp->x - 8, sp->y - 16, sp->frame);
            else
                draw_sprite(w_screen, sp->x, sp->y, sp->frame);
        }
        draw_sprite(w_screen, (xoff + 67) - (yoff + 3) - 3, ((xoff + yoff + 6) / 2) - 3, 0x54);
        if (!pause && !paint_map) {
            do_funny();
            move_peeps();
        } else {
            for (i = 0, p = peeps; i < no_peeps; i++, p++) {
                if (p->population && (p->player == player || serial_off)) {
                    if (p->flags & 1)
                        a_putpixel(p->pos, stats[p->player].town_colour);
                    if (p->flags & 2)
                        a_putpixel(p->pos, (!p->player * 7) + 8);
                }
            }
        }
        if (view_timer) {
            view_timer--;
            if (!left_button || !right_button || !view_timer)
                view_who = old_view_who;
        }
        if (game_turn == 0x1000)
            do_place_funny(start_seed & 3);
        show_the_shield();
        swap_screens();
        keyboard();
        if (inkey) {
            switch (inkey) {
            case 0x85:
                if (xoff)
                    xoff--;
                break;
            case 0x83:
                if (xoff)
                    xoff--;
                if (yoff)
                    yoff--;
                break;
            case 0x81:
                if (yoff)
                    yoff--;
                break;
            case 0xa5:
                if (xoff)
                    xoff--;
                if (yoff < 56)
                    yoff++;
                break;
            case 0xa1:
                if (xoff < 56)
                    xoff++;
                if (yoff)
                    yoff--;
                break;
            case 0xc5:
                if (yoff < 56)
                    yoff++;
                break;
            case 0xc3:
                if (xoff < 56)
                    xoff++;
                if (yoff < 56)
                    yoff++;
                break;
            case 0xc1:
                if (xoff < 56)
                    xoff++;
                break;
            case 0xbf:
                for (i = 0; i < no_peeps; i++) {
                    if (peeps[i].player == not_player)
                        peeps[i].population = 0;
                }
                break;
            case 0x75:
                return;
            case 0x4f:
                display_debug();
                break;
            case 0x45:
                if (mousex > 310 && mousey >= 10 && mousey <= 20 && (mode & 1)) {
                    text(w_screen, 0, 10, "CHEAT");
                    stats[player].type = 0;
                    stats[player].y = 15;
                    stats[player].x = player;
                }
                break;
            default:
                paint_the_map(&stats[player]);
                break;
            }
        }
        if (mode & 14)
            sculpt();
        else if (!left_button || !right_button)
            interogate();
        if (!left_button || !right_button)
            zoom_map(!left_button);
        left_button = (left_button == 2) + 1;
        right_button = (right_button == 2) + 1;
        get_message(0);
    }
}

short
do_action(who, x, y)
short who;
short x;
short y;
{
    short i;

    switch (y) {
    case 1:
        if (who == player)
            set_tend_icons(tend_x[x], tend_y[x]);
        magnet[who].tend = x;
        break;
    case 2:
        if (serial_off)
            break;
        if (stats[!who].y == 2 && stats[!who].type == 14)
            break;
        if (who == player) {
            get_a_message(message);
            for (i = 0; message[i]; i++)
                write_serial(&message[i], 1, 0L);
            message[i] = 0x65;
            write_serial(&message[i], 1, 0L);
            message[i] = 0;
        } else {
            requester(d_screen, 40, 60, 256, 80, &end_ok, 0L);
            text(d_screen, 168 - ((strlen(g_text[not_player + 1]) * 8) / 2), 76, g_text[not_player + 1]);
            i = 0;
            do {
                if (read_serial(&message[i], 1, 27L)) {
                    serial_message(g_text[13]);
                    return 1;
                }
                if (message[i] == 0x65)
                    break;
                message[i + 1] = 0;
                text(d_screen, (i * 8) + 48, 100, &message[i]);
                i++;
            } while (i < 100);
            while (i) {
                left_button = 2;
                while (1) {
                    if (!left_button)
                        break;
                }
                if (check_cancel(&end_ok, 0L))
                    break;
                keyboard();
                if (inkey == 0x77 || inkey == 0x79)
                    break;
            }
            left_button = 2;
            message[0] = 0;
        }
        break;
    case 3:
        do_war(who);
        break;
    case 4:
        do_flood(who);
        break;
    case 5:
        do_knight(who);
        break;
    case 6:
        toggle_icon(back_scr, 1, 3, 0x17e4);
        if (!pause)
            pause = 1;
        else
            pause = 0;
        toggle = 0;
        break;
    case 7:
        if (stats[!who].y == 7 && stats[!who].type == 14)
            break;
        if (player == who) {
            if (x) {
                options(player);
                i = player;
            } else {
                options(not_player);
                i = not_player;
            }
            if (!serial_off) {
                *(short *)message = stats[i].flags;
                message[2] = i;
                message[3] = stats[i].skill;
                message[4] = stats[i].speed;
                write_serial(message, 5, 0L);
            }
        } else if (!serial_off) {
            if (read_serial(message, 5, 27L)) {
                serial_message(g_text[13]);
                return 1;
            }
            i = message[2];
            if (stats[i].flags != *(short *)message)
                do_message(g_text[(i == player) + 8], 0);
            stats[i].flags = *(short *)message;
            stats[i].skill = message[3];
            stats[i].speed = message[4];
        }
        break;
    case 8:
        if (who == player) {
            new_map = 0;
            i = serial_off;
            game_options();
            if (!i) {
                *(short *)message = game_mode;
                message[2] = serial_off;
                message[3] = paint_map;
                message[4] = player;
                message[5] = stats[0].computer;
                message[6] = stats[1].computer;
                message[7] = new_map;
                message[8] = surender;
                message[9] = saved;
                message[10] = serial_off;
                message[11] = bring_up_two;
                write_serial(message, 12, 0L);
            }
        } else if (!serial_off) {
            if (read_serial(message, 12, 27L)) {
                serial_message(g_text[13]);
                return;
            }
            if (game_mode != *(short *)message)
                do_message(g_text[5], 0);
            game_mode = *(short *)message;
            if (!paint_map && message[3])
                do_message(g_text[6], 0);
            if (message[2] != serial_off)
                do_message(g_text[12], 0);
            else {
                if (message[5] != stats[0].computer) {
                    if (message[5] == 1)
                        do_message(g_text[10], 0);
                    else
                        do_message(g_text[11], 0);
                }
                if (message[6] != stats[1].computer) {
                    if (message[6] == 1)
                        do_message(g_text[10], 0);
                    else
                        do_message(g_text[11], 0);
                }
            }
            serial_off = message[2];
            paint_map = message[3];
            if (message[4] != not_player) {
                do_message(g_text[7], 0);
                if (mode == 2)
                    pointer = (not_player * 3) + 1;
            }
            not_player = message[4];
            if (!not_player)
                player = 1;
            else
                player = 0;
            stats[0].computer = message[5];
            stats[1].computer = message[6];
            new_map = message[7];
            surender = message[8];
            serial_off = message[10];
            bring_up_two = message[11];
            if (message[9]) {
                requester(d_screen, 32, 60, 256, 80, &end_ok, &end_cancel);
                text(d_screen, 48, 76, g_text[4]);
                do {
                    left_button = 2;
                    while (1) {
                        if (!left_button)
                            break;
                    }
                } while (!(i = check_cancel(&end_ok, &end_cancel)));
                if (i == 1)
                    save_load(1);
            }
        }
        if (new_map) {
            if (new_map != 1)
                seed = start_seed;
            setup_display(0, new_map - 2);
            return 1;
        }
        if (bring_up_two) {
            two_players(1);
            return_to_game();
            return 1;
        }
        break;
    case 9:
        if (x)
            magnet[0].mana /= 2;
        else if (magnet[0].mana < 100000L)
            magnet[0].mana = (magnet[0].mana * 2) + 500;
        break;
    case 10:
        if (x)
            magnet[1].mana /= 2;
        else if (magnet[1].mana < 100000L)
            magnet[1].mana = (magnet[1].mana * 2) + 500;
        break;
    case 11:
        rotate_all_map();
        break;
    case 12:
        clear_all_map();
        break;
    case 13:
        ground_in = x;
        if (load_ground(x, 1))
            ground_in = x;
        draw_map(0, 0, 63, 63);
        break;
    case 15:
        cheat = x + 1;
        break;
    default:
        break;
    }
    return 0;
}
