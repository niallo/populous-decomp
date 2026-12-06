#include "populous.h"

void show_the_shield()
{
    register short i;
    register struct s_peep *p;
    short bar2;
    unsigned short pop_scaled;
    unsigned short life;
    struct s_peep *good_p;
    struct s_peep *bad_p;

    if (view_who) {
        p = &peeps[view_who - 1];
        if (p->population <= 0) {
            view_who = 0;
            return;
        }
        draw_icon(w_screen, 17, 4, p->player);
        for (i = 1; weapons_order[i] != p->weapons && i < 11; i++)
            ;
        if (i < 11)
            draw_icon(w_screen, 18, 4, i + 1);
        if (p->flags & 8) {
            draw_sprite(w_screen, 272, 22, p->frame);
            if (!p->player) {
                good_p = p;
                bad_p = &peeps[p->opponent];
            } else {
                good_p = &peeps[p->opponent];
                bad_p = p;
            }
            i = ((long)good_p->population << 4) / (good_p->population + bad_p->population);
            bar2 = ((long)bad_p->population << 4) / (good_p->population + bad_p->population);
            draw_bar(w_screen, 36, 37, 16, i, 15);
            draw_bar(w_screen, 37, 37, 16, bar2, 8);
        } else if (p->flags == 1) {
            draw_sprite(w_screen, 268, 22, (p->player << 1) + toggle + 64);
            life = check_life(p->player, p->pos);
            if (!life)
                life = 1;
            if (life == 3050)
                draw_bar(w_screen, 36, 37, 16, 16, 10);
            else
                draw_bar(w_screen, 36, 37, 16, (unsigned short)(life << 4) / 305, 10);
            pop_scaled = p->population << 4;
            i = pop_scaled / life;
            if (i > 16)
                i = 16;
            if (i < 0)
                i = 0;
            draw_bar(w_screen, 37, 37, 16, i, 12);
        } else {
            if (p->flags & 0x60) {
                if (p->target)
                    i = 0x7d;
                else
                    i = 0x65;
                i += (p->player << 1) + toggle;
            } else if (p->flags & 0x10) {
                if (p->target)
                    i = 0x6d;
                else
                    i = 0x5d;
                i += (p->player << 2) + (game_turn & 3);
            } else {
                for (i = 0; i < 9 && dir_sprite[i] != p->move_delta; i++)
                    ;
                if (i > 7)
                    i = 4;
                i = (i * 2) + toggle;
                if (p->target)
                    i += 32;
                i += p->player << 4;
            }
            draw_sprite(w_screen, 272, 22, i);
            i = p->population;
            if (i > 4096) {
                draw_bar(w_screen, 36, 37, 16, i / 1024, 10);
                draw_bar(w_screen, 37, 37, 16, i % 1024, 9);
            } else {
                draw_bar(w_screen, 36, 37, 16, i / 256, 9);
                draw_bar(w_screen, 37, 37, 16, (i % 256) / 16, 9);
            }
        }
    }
    if (magnet[0].total_pop)
        draw_bar(w_screen, 32, 31, 32, (short)(((magnet[0].total_pop * 31) / 50000L) + 1), 15);
    else
        draw_bar(w_screen, 32, 31, 32, 0, 15);
    if (magnet[1].total_pop)
        draw_bar(w_screen, 39, 31, 32, (short)(((magnet[1].total_pop * 31) / 50000L) + 1), 8);
    else
        draw_bar(w_screen, 39, 31, 32, 0, 8);
}

void end_game(lost)
short lost;
{
    unsigned short i;
    unsigned short j;
    short pad06;
    long enemy_cnt;
    long own_cnt;
    struct s_button btn;
    char buf1[10];
    char buf2[10];

    for (i = 0; i < 7; i++) {
        switch (i) {
        case 0:
            if (lost == 1)
                strcpy(&end_text[i].text[5], "LOST");
            else
                strcpy(&end_text[i].text[5], "WON");
            break;
        case 2:
            word_asc(buf1, battle_won[player]);
            word_asc(buf2, battle_won[not_player]);
            break;
        case 3:
            enemy_cnt = 0;
            own_cnt = 0;
            for (j = 0; j < no_peeps; j++) {
                if (peeps[j].target && peeps[j].population) {
                    if (peeps[j].player == player)
                        own_cnt++;
                    else
                        enemy_cnt++;
                }
            }
            word_asc(buf1, (short)own_cnt);
            word_asc(buf2, (short)enemy_cnt);
            break;
        case 4:
            enemy_cnt = 0;
            own_cnt = 0;
            for (j = 0; j < no_peeps; j++) {
                if (peeps[j].flags == 1 && peeps[j].population && peeps[j].frame != 42) {
                    if (peeps[j].player == player)
                        own_cnt++;
                    else
                        enemy_cnt++;
                }
            }
            word_asc(buf1, (short)own_cnt);
            word_asc(buf2, (short)enemy_cnt);
            break;
        case 5:
            enemy_cnt = 0;
            own_cnt = 0;
            for (j = 0; j < no_peeps; j++) {
                if (peeps[j].flags == 1 && peeps[j].population && peeps[j].frame == 42) {
                    if (peeps[j].player == player)
                        own_cnt++;
                    else
                        enemy_cnt++;
                }
            }
            word_asc(buf1, (short)own_cnt);
            word_asc(buf2, (short)enemy_cnt);
            enemy_cnt = own_cnt;
            break;
        case 6:
            if (battle_won[player] > battle_won[not_player])
                score += 5000;
            for (j = 8; j <= 256; j <<= 1) {
                if (!(stats[player].flags & j))
                    score += 1000;
                if (stats[not_player].flags & j)
                    score += 1000;
            }
            if (serial_off)
                score += (10 - stats[not_player].speed) * 15;
            if (!lost)
                score *= 10;
            if (score < 500)
                score = 500;
            if (score > 555555L)
                score = 515090L;
            long_asc(&end_text[i].text[19], score);
            break;
        default:
            break;
        }
        if (i >= 2 && i <= 5) {
            for (j = strlen(buf1); j < 5; j++)
                buf1[j] = ' ';
            buf1[j] = 0;
            strcpy(&end_text[i].text[19], buf1);
            strcat(&end_text[i].text[19], buf2);
        }
    }
    if (lost && in_conquest != -1)
        strcpy(btn.text, "TRY IT AGAIN");
    else
        strcpy(btn.text, "NEW GAME");
    requester(d_screen, 16, 16, 288, 166, &btn, 0L);
    for (i = 0; i < 7; i++)
        text(d_screen, end_text[i].x + 16, end_text[i].y + 16, end_text[i].text);
    while (1) {
        left_button = 2;
        while (1) {
            if (!left_button)
                break;
        }
        if (check_cancel(&btn, 0L))
            break;
    }
    if (!lost && in_conquest != -1)
        won_conquest(score);
    stats[player].computer = 0;
    copy_screen(w_screen, d_screen);
    setup_display(0, -1);
    go_protect = 0;
    left_button = 2;
}

void won_conquest(pts)
long pts;
{
    char buf[100];
    short unused1;
    short unused2;
    short old_level;
    short mouth_frame;
    short mouth_dir;
    short unused3;
    short rank;
    short old_music;
    short old_effect;
    short step;
    short won_all;

    won_all = 0;
    old_level = level_number;
    level_number += (pts / 5000) + 1;
    if (level_number % 5)
        level_number += 5 - (level_number % 5);
    if (level_number > 2470) {
        if (old_level == 2470) {
            old_level = 0;
            level_number = 0;
            won_all = 1;
        } else {
            level_number = 2470;
        }
    }
    seed = level_number;
    code(message, newrand());
    old_music = music_off;
    music_off = 0;
    old_effect = effect_off;
    effect_off = 0;
    kill_effect(0, 4);
    if (read_lord()) {
        read_mouth();
        free_all_sounds();
        load_sound("gwords");
        seed = old_level;
        if (won_all) {
            text(w_screen, 8, 178, con_text[37]);
            strcpy(buf, con_text[38]);
        } else {
            strcpy(buf, con_text[34]);
            rank = level_number / 250;
            strcat(buf, con_text[rank + 24]);
            strcat(buf, con_text[35]);
            text(w_screen, 8, 178, buf);
            if (!seed)
                strcpy(buf, "GENESIS");
            else
                code(buf, newrand());
            strcat(buf, con_text[36]);
        }
        strcat(buf, message);
        text(w_screen, 8, 186, buf);
        for (mouth_frame = 0; mouth_frame < 16; mouth_frame++)
            tcmap[mouth_frame + 16] = palette[mouth_frame];
        make_copper(spare_cl, w_screen, tcmap, sprite_list, 4);
        show_screen(spare_cl);
        left_button = 2;
        mouth_dir = 1;
        mouth_frame = 0;
        step = 0;
        while (left_button) {
            if (won_all) {
                if (step >= 10 && step <= 14) {
                    if (check_effect(2)) {
                        PlaySound(end_words[step - 10], 2);
                        step++;
                    }
                } else {
                    if (step > 200)
                        step = 0;
                    if (step == 16)
                        draw_mouth(w_screen, 16, 75, 35, 5);
                    step++;
                    mouth_frame = 0;
                    mouth_dir = 1;
                }
            } else {
                if (step >= 10 && step <= 12) {
                    if (step == 10) {
                        PlaySound(0, 2);
                        step++;
                    } else if (check_effect(2)) {
                        if (words[(rank * 2) + step - 11] >= 0)
                            PlaySound(words[(rank * 2) + step - 11], 2);
                        step++;
                    }
                } else {
                    if (step > 250)
                        step = 0;
                    step++;
                    mouth_frame = 0;
                    mouth_dir = 1;
                }
            }
            waittof();
            waittof();
            waittof();
            waittof();
            draw_mouth(w_screen, 18, 135, 35, mouth_frame);
            if (!check_effect(2)) {
                mouth_frame += mouth_dir;
                if (mouth_frame >= 4 || mouth_frame <= 0)
                    mouth_dir = -mouth_dir;
            }
        }
        left_button = 2;
        kill_effect(0, 4);
        clr_wsc();
        Setscreen(d_screen, d_screen, -1);
        free_all_sounds();
        load_sound("gmusic1");
    } else {
        level_number = old_level;
        message[0] = 0;
    }
    music_off = old_music;
    effect_off = old_effect;
    while ((in_conquest = show_world()) == -1)
        ;
    return_to_game();
    swap_screens();
}
