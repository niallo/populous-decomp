#include "populous.h"

void clear_send();
short write_full();
short read_full();
void serial_message();

short check_serial(n)
short n;
{
    short diff;

    diff = ABS(serial.head - serial.tail);
    if (diff >= n)
        return 1;
    return 0;
}

void get_message()
{
    register short i;
    unsigned char *my_msg;
    unsigned char *other_msg;
    short val;
    short type;
    short x;
    short y;
    short pad18;
    unsigned char *who_ptr;
    short send_code;
    short recv_code;
    short recv_seed;

    if (!serial_off) {
        my_msg = (unsigned char *)&stats[player];
        other_msg = (unsigned char *)&stats[not_player];
        if (my_msg[1] > 63)
            my_msg[1] = 63;
        if (my_msg[2] > 63)
            my_msg[2] = 63;
        if (quick_io) {
            send_code = compress(my_msg);
            recv_seed = seed;
            if (!player) {
                if (!(game_turn & 15)) {
                    write_serial(&seed, 2, 0L);
                    if (read_serial(&recv_seed, 2, 27L)) {
                        serial_message(g_text[13]);
                        goto dispatch;
                    }
                }
                write_serial(&send_code, 2, 0L);
                if (read_serial(&recv_code, 2, 27L)) {
                    serial_message(g_text[13]);
                    goto dispatch;
                }
                decompress(other_msg, recv_code);
            } else {
                if (!(game_turn & 15)) {
                    if (read_serial(&recv_seed, 2, 27L)) {
                        serial_message(g_text[13]);
                        goto dispatch;
                    }
                    write_serial(&seed, 2, 0L);
                }
                if (read_serial(&recv_code, 2, 27L)) {
                    serial_message(g_text[13]);
                    goto dispatch;
                }
                write_serial(&send_code, 2, 0L);
                decompress(other_msg, recv_code);
            }
            if (recv_seed != seed)
                serial_message(g_text[15]);
        } else {
            my_msg[3] = seed;
            for (i = 0, my_msg[4] = 0; i <= 3; i++)
                my_msg[4] += my_msg[i];
            if (!player) {
                if ((i = write_full(my_msg)) != 0) {
                    serial_message(g_text[i + 12]);
                    goto dispatch;
                }
                if ((i = read_full(other_msg, my_msg)) != 0) {
                    serial_message(g_text[i + 12]);
                    goto dispatch;
                }
            } else {
                if ((i = read_full(other_msg, my_msg)) != 0) {
                    serial_message(g_text[i + 12]);
                    goto dispatch;
                }
                if ((i = write_full(my_msg)) != 0) {
                    serial_message(g_text[i + 12]);
                    goto dispatch;
                }
            }
            if (my_msg[3] != other_msg[3])
                serial_message(g_text[15]);
        }
    }
dispatch:
    i = 0;
    do {
        if (stats[i].computer == 1 && !(game_turn % stats[i].speed))
            stats[i].done = 0;
        if ((type = stats[i].type) != 0) {
            x = stats[i].x;
            y = stats[i].y;
            switch (type) {
            case 5:
                do_magnet(i, x, y);
                break;
            case 1:
                do_raise_point(i, x, y);
                break;
            case 2:
                do_lower_point(i, x, y);
                break;
            case 3:
                do_quake(i, x, y);
                break;
            case 4:
                do_swamp(i, x, y);
                break;
            case 6:
                do_volcano(i, x, y);
                break;
            case 7:
                place_people(0, x, y, 0);
                break;
            case 8:
                place_people(1, x, y, 0);
                break;
            case 9:
                place_people(0, x, y, 1);
                break;
            case 10:
                place_people(1, x, y, 1);
                break;
            case 11:
                if (map_alt[(y << 6) + x] < 7) {
                    val = map_bk2[(y << 6) + x];
                    if (val < 50 || val > 52)
                        val = last_tree;
                    else if (val == 52)
                        val = 50;
                    else
                        val++;
                    last_tree = val;
                    map_bk2[(y << 6) + x] = val;
                }
                break;
            case 12:
                if (map_alt[(y << 6) + x] < 7) {
                    val = map_blk[(y << 6) + x];
                    if (val < 47 || val > 49)
                        val = last_rock;
                    else if (val == 49)
                        val = 47;
                    else
                        val++;
                    last_rock = val;
                    map_blk[(y << 6) + x] = val;
                }
                break;
            case 13:
                val = (y << 6) + x;
                if (map_blk[val] >= 47 && map_blk[val] <= 49) {
                    map_blk[val] = 15;
                    make_map(x, y, x + 1, y + 1);
                }
                map_bk2[val] = 0;
                who_ptr = &map_who[val];
                if (*who_ptr) {
                    zero_population(&peeps[*who_ptr - 1], *who_ptr - 1);
                    map_bk2[(y << 6) + x] = 0;
                    *who_ptr = 0;
                }
                break;
            case 14:
                if (do_action(i, x, y)) {
                    clear_send();
                    return;
                }
                break;
            default:
                break;
            }
        }
    } while (++i < 2);
    clear_send();
}

void clear_send()
{
    short i;

    i = 0;
    do {
        stats[i].type = 0;
        stats[i].x = 0;
        stats[i].y = 0;
    } while (++i < 2);
}

short write_full(buf)
char *buf;
{
    char ack;
    char pad[5];
    char go;
    char pad2;

    go = 'g';
    for (;;) {
        write_serial(buf, 5, 0L);
        do {
            if (read_serial(&ack, 1, 27L))
                return 1;
            if (ack == '|')
                return 0;
            clear_serial();
        } while (ack != 'b');
        write_serial(&go, 1, 0L);
    }
    return 2;
}

short read_full(buf)
unsigned char *buf;
{
    char pad[4];
    char ok;
    char bad;
    short i;
    unsigned char sum;
    char pad2;

    ok = '|';
    bad = 'b';
    for (;;) {
        if (read_serial(buf, 5, 27L))
            return 1;
        for (i = (sum = 0); i <= 3; i++)
            sum += buf[i];
        if (buf[4] != sum) {
            clear_serial();
            sum = 0;
            do {
                if (write_serial(&bad, 1, 27L))
                    return 1;
                if (check_serial(1))
                    read_serial(&sum, 1, 0L);
            } while (sum != 'g');
        } else {
            write_serial(&ok, 1, 0L);
            return 0;
        }
    }
    return 2;
}

void serial_message(msg)
char *msg;
{
    short code_val;
    short i;

    requester(d_screen, 40, 60, 256, 80, &end_ok, 0L);
    text(d_screen, 56, 76, msg);
    text(d_screen, 56, 86, g_text[3]);
    if (quick_io) {
        message[0] = 15;
        code_val = compress(message);
        i = 0;
        do {
            write_serial(&code_val, 5, 0L);
        } while (++i < 10);
    }
    do {
        left_button = 2;
        while (1) {
            if (!left_button)
                break;
        }
    } while (!check_cancel(&end_ok, 0L));
    clear_serial();
    left_button = 2;
    serial_off = 1;
    if (!pause)
        pause = 1;
    else
        pause = 0;
    toggle = 0;
    toggle_icon(back_scr, 1, 3, 0x17e4);
    clear_send();
    stats[not_player].computer = 1;
}

short two_players(reconnect)
short reconnect;
{
    short i;
    short j;
    char str[33];
    short status;
    short who;
    short new_game;
    struct s_button *btn;
    struct s_button cont_btn;

    status = 999;
    new_game = 1;
    if (bring_up_two) {
        strcpy(cont_btn.text, "CONTINUE");
        btn = &cont_btn;
        clear_serial();
    } else {
        btn = &end_cancel;
    }
    who = player;
    for (;;) {
        if (status) {
            requester(d_screen, 32, 46, 256, 128, btn, 0L);
            if (status == 2) {
                text(d_screen, serial_text[who + 12].x + 32, serial_text[who + 12].y + 46, serial_text[who + 12].text);
            } else if (status == 3) {
                text(d_screen, serial_text[new_game + 14].x + 32, serial_text[new_game + 14].y + 46, serial_text[new_game + 14].text);
            } else if (status == 4) {
                text(d_screen, serial_text[16].x + 32, serial_text[16].y + 46, serial_text[16].text);
            } else if (status == 5) {
                text(d_screen, serial_text[quick_io + 17].x + 32, serial_text[quick_io + 17].y + 46, serial_text[quick_io + 17].text);
            } else if (status == 6) {
                text(d_screen, serial_text[19].x + 32, serial_text[19].y + 46, serial_text[19].text);
                new_game = 1;
                word_asc(str, land_checksum);
                text(d_screen, 0, 0, str);
            }
            j = serial_text[1].x + 120;
            word_asc(str, baud_rate);
            if (use_modem) {
                text(d_screen, j, serial_text[1].y + 46, &blank_box[strlen(blank_box) - 17]);
                text(d_screen, j, serial_text[1].y + 46, login);
            }
            text(d_screen, j, serial_text[2].y + 46, &blank_box[strlen(blank_box) - 6]);
            text(d_screen, j, serial_text[2].y + 46, str);
        } else {
            text(d_screen, serial_text[16].x + 32, serial_text[16].y + 46, blank);
        }
        i = 0;
        do {
            if (!use_modem && (i == 1 || i == 4))
                continue;
            if (i == 3)
                j = use_modem * 5 + i;
            else if (i == 4)
                j = quick_io * 5 + i;
            else if (i == 5)
                j = who * 5 + i;
            else if (i == 6)
                j = (!new_game) * 5 + i;
            else
                j = i;
            text(d_screen, serial_text[j].x + 32, serial_text[j].y + 46, serial_text[j].text);
        } while (++i < 8);
        status = 0;
        left_button = 2;
        while (1) {
            if (!left_button)
                break;
        }
        i = 1;
        do {
            if (mousex >= serial_text[i].x + 32 &&
                mousex <= serial_text[i].x + serial_text[i].x2 + 32 &&
                mousey >= serial_text[i].y + 46 &&
                mousey <= serial_text[i].y + 54)
                break;
        } while (++i < 8);
        j = serial_text[1].x + 120;
        switch (i) {
        case 1:
            if (use_modem) {
                get_name(d_screen, login, j, serial_text[i].y + 46, 17, btn, 0L);
                if (login[0]) {
                    for (j = 0; login[j]; j++) {
                        waittof();
                        write_serial(&login[j], 1, 0L);
                        waittof();
                    }
                    waitfor(75);
                    write_serial("\r", 1, 0L);
                }
            }
            break;
        case 2:
            get_name(d_screen, str, j, serial_text[i].y + 46, 6, btn, 0L);
            if (str[0]) {
                baud_rate = atoi(str);
                for (j = 0; j < 16 && baud_rate < b_rates[j]; j++)
                    ;
                baud_rate = b_rates[j];
                set_baud_rate();
            }
            break;
        case 3:
            if (!use_modem)
                use_modem = 1;
            else
                use_modem = 0;
            status = 1;
            break;
        case 4:
            if (use_modem) {
                if (!quick_io)
                    quick_io = 1;
                else
                    quick_io = 0;
            }
            break;
        case 5:
            if (!who)
                who = 1;
            else
                who = 0;
            break;
        case 6:
            if (new_game) {
                if (save_load(0)) {
                    j = player;
                    player = who;
                    new_game = 0;
                    Setscreen(w_screen, d_screen, -1);
                    player = j;
                }
                status = 1;
            } else {
                new_game = 1;
            }
            break;
        case 7:
try_connect:
            if ((status = try_serial(who, new_game)) == 1) {
                if (!new_game) {
                    set_tend_icons(-1, -1);
                    set_mode_icons(-1, -1);
                }
                player = who;
                if (!player)
                    not_player = 1;
                else
                    not_player = 0;
                if (!reconnect || new_game) {
                    seed = start_seed;
                    game_turn = 0;
                }
                serial_off = 0;
                if (pause)
                    toggle_icon(back_scr, 1, 3, 0x17e4);
                pause = 0;
                toggle = 0;
                stats[1].computer = 0;
                stats[0].computer = 0;
                if (new_game && !reconnect) {
                    setup_display(0, -2);
                } else if (!new_game) {
                    set_tend_icons(-1, -1);
                    set_mode_icons(-1, -1);
                }
                return 1;
            }
            break;
        default:
            break;
        }
        if (i >= 3 && i <= 6)
            text(d_screen, serial_text[i].x + 32, serial_text[i].y + 46, blank);
        if ((i = check_cancel(btn, 0L)) != 0) {
            if (i == 1 && reconnect)
                goto try_connect;
            break;
        }
    }
    return 0;
}

short try_serial(who, game_type)
short who;
short game_type;
{
    short send_buf[15];
    short recv_buf[15];
    char num_str[12];
    char ch;
    unsigned short tries;
    short pad78;

    tries = 1;
    send_buf[0] = who;
    send_buf[1] = start_seed;
    send_buf[2] = game_mode;
    send_buf[3] = stats[who].skill;
    send_buf[4] = stats[who].flags;
    send_buf[5] = stats[who].speed;
    send_buf[6] = game_type;
    send_buf[7] = ground_in;
    send_buf[8] = paint_map;
    send_buf[9] = quick_io;
    send_buf[10] = land_checksum;
    requester(d_screen, 48, 70, 228, 64, &end_cancel, 0L);
    text(d_screen, 64, 88, "TRY NUMBER ");
    left_button = 2;
    for (;;) {
        word_asc(num_str, tries++);
        if (tries > 30000)
            tries = 1;
        text(d_screen, 152, 88, &blank[strlen(blank) - 12]);
        text(d_screen, 152, 88, num_str);
        if (write_serial("r", 1, &end_cancel))
            goto fail;
        if (check_serial(1)) {
            if (read_serial(&ch, 1, &end_cancel))
                goto fail;
            if (ch == 'r') {
                if (write_serial("z", 1, &end_cancel))
                    goto fail;
                do {
                    if (read_serial(&ch, 1, &end_cancel))
                        goto fail;
                } while (ch != 'z');
                break;
            } else if (ch == 'z')
                goto connected;
        }
    }
connected:
    if (write_serial(send_buf, 22, &end_cancel))
        goto fail;
    if (read_serial(recv_buf, 22, &end_cancel))
        goto fail;
    clear_serial();
    text(d_screen, 64, 96, "CONNECTION MADE");
    if (recv_buf[0] == send_buf[0])
        return 2;
    if (recv_buf[6] != send_buf[6])
        return 3;
    if (recv_buf[9] != send_buf[9])
        return 5;
    if (recv_buf[10] != send_buf[10] && !game_type)
        return 6;
    if (recv_buf[0] == 1) {
        start_seed = recv_buf[1];
        game_mode = recv_buf[2];
        stats[1].skill = recv_buf[3];
        stats[1].flags = recv_buf[4];
        stats[1].speed = recv_buf[5];
        ground_in = recv_buf[7];
        paint_map = recv_buf[8];
        quick_io = recv_buf[9];
        return 1;
    }
    if (!recv_buf[0]) {
        stats[0].skill = recv_buf[3];
        stats[0].flags = recv_buf[4];
        stats[0].speed = recv_buf[5];
        return 1;
    }
fail:
    clear_serial();
    left_button = 2;
    return 99;
}
