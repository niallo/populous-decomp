#include "populous.h"

#define SIGN(x) (((x) > 0) - ((x) < 0))

void get_heading(p)
register struct s_peep *p;
{
    register short i;
    register struct s_peep *q;
    short px, py, dist, best, dx, dy;

    best = 9999;
    px = p->pos & 0x3f;
    py = p->pos >> 6;
    p->target = p;
    for (i = 0, q = peeps; i < no_peeps; q++, i++) {
        if (p->player != q->player && q->population > 0 && !(q->flags & 0x80)) {
            dx = (q->pos & 0x3f) - px;
            dy = (q->pos >> 6) - py;
            dist = ABS(dx) + ABS(dy);
            if (dist < best) {
                best = dist;
                p->target = q;
            }
        }
    }
}

void join_forces(a, b)
short a, b;
{
    struct s_peep *pa, *pb;
    short leader;

    pa = &peeps[a];
    pb = &peeps[b];
    leader = magnet[pa->player].pos - 1;
    if (pa->target) {
        if (pb->flags == 1)
            return;
        pb->target = pa->target;
    }
    if ((long)pa->population + (long)pb->population > 32000L)
        pb->population = 32000;
    else
        pb->population += pa->population;
    if (a == leader)
        magnet[pa->player].pos = b + 1;
    if (view_who - 1 == a)
        view_who = b + 1;
    if (b > a)
        magnet[pa->player].total_pop -= pa->population;
    if (pa->weapons > pb->weapons)
        pb->weapons = pa->weapons;
    pa->population = 0;
    pb->flags &= 0x9f;
    pb->frame = 0;
}

void zero_population(p, idx)
register struct s_peep *p;
short idx;
{
    short who;

    who = p->player;
    p->population = 0;
    if (p->flags == 8)
        peeps[p->opponent].flags &= 0xf7;
    if (p->flags & 1)
        set_town(p, 1);
    if (map_who[p->pos] - 1 == idx)
        map_who[p->pos] = 0;
    if (map_who[p->pos - p->move_delta] - 1 == idx)
        map_who[p->pos - p->move_delta] = 0;
    if (magnet[p->player].pos - 1 == idx) {
        magnet[p->player].pos = 0;
        set_magnet_to(p->player, p->pos);
    }
    if (view_who - 1 == idx)
        view_who = 0;
}

short set_frame(p)
register struct s_peep *p;
{
    register short base;
    register struct s_peep *opp;

    if (p->population) {
        if (p->flags == 2) {
            if (p->frame++ >= 7) {
                p->frame = 0;
                return 1;
            }
        } else if (p->flags & 0x10) {
            p->frame++;
            if (p->frame > 0x60 || p->frame < 0x5d) {
                p->frame = 0x5d;
                return 1;
            }
        } else if (p->flags & 8) {
            opp = &peeps[p->opponent];
            if (p->target) {
                if (opp->target)
                    base = 0x8a;
                else if (!p->player)
                    base = 0x82;
                else
                    base = 0x86;
            } else if (opp->target) {
                if (!opp->player)
                    base = 0x82;
                else
                    base = 0x86;
            } else {
                base = 0x46;
            }
            p->frame++;
            if (p->frame >= base + 3 || p->frame < base) {
                p->frame = base;
                return 1;
            }
        } else if (p->flags == 1) {
            base = check_life(p->player, p->pos);
            if (base >= 0xbea)
                p->frame = 0x2a;
            else
                p->frame = (base * 10) / 0x131 + 0x20;
        } else if (p->flags & 4) {
            p->frame++;
            if (p->frame >= 0x58 || p->frame < 0x55)
                return 1;
        } else if (p->flags & 0x60) {
            p->frame++;
            if (p->frame > 0x66 || p->frame < 0x65) {
                p->frame = 0x65;
                return 1;
            }
        }
    }
    return 0;
}

void set_battle(a, b)
short a, b;
{
    struct s_peep *pa, *pb;

    pa = &peeps[a];
    pb = &peeps[b];
    pa->flags = 8;
    pb->flags = (pb->flags & 7) | 8;
    pa->opponent = b;
    pb->opponent = a;
    set_frame(pa);
    set_frame(pb);
    if (view_who - 1 == b)
        view_who = b + 1;
    if (map_who[pb->pos - pb->move_delta] - 1 == b)
        map_who[pb->pos - pb->move_delta] = 0;
    if (map_who[pb->pos] - 1 == b)
        map_who[pb->pos] = 0;
    if (pb->flags & 1) {
        map_who[pb->pos] = a + 1;
    } else {
        pb->pos = pa->pos;
        map_who[pa->pos] = a + 1;
    }
}

void join_battle(a, b)
short a, b;
{
    struct s_peep *pa, *pb;

    pa = &peeps[a];
    pb = &peeps[b];
    if (pa->player != pb->player) {
        b = pb->opponent;
        pb = &peeps[b];
    }
    if ((long)pa->population + (long)pb->population > 32000L)
        pb->population = 32000;
    else
        pb->population += pa->population;
    if (magnet[pa->player].pos - 1 == a)
        magnet[pa->player].pos = b + 1;
    if (view_who - 1 == a)
        view_who = b + 1;
    if (b > a)
        magnet[pa->player].total_pop -= pa->population;
    if (pa->target)
        pb->target = pa->target;
    if (pa->weapons > pb->weapons)
        pb->weapons = pa->weapons;
    pa->population = 0;
}

void battle_over();

void move_explorer(p, idx)
struct s_peep *p;
short idx;
{
    struct s_peep *other;
    short other_idx;
    short mv;

    if (!magnet[p->player].tend || p->target || war)
        mv = move_magnet_peeps(p, idx);
    else
        mv = where_do_i_go(p, idx);
    if (mv == 999) {
        p->flags |= 0x40;
        p->opponent = 7;
        return;
    }
    p->flags &= 0xbf;
    if (map_who[p->pos - p->move_delta] - 1 == idx)
        map_who[p->pos - p->move_delta] = 0;
    if (stats[p->player].computer == 1 && map_blk[p->pos] == 0x42 &&
        !stats[p->player].done && !(game_mode & 12)) {
        stats[p->player].type = 2;
        stats[p->player].x = p->pos & 0x3f;
        stats[p->player].y = p->pos >> 6;
    }
    other_idx = map_who[p->pos] - 1;
    if (other_idx != -1 && other_idx != idx && other_idx < 208) {
        other = &peeps[other_idx];
        if (!(other->flags & 0x80)) {
            if (other->flags & 8) {
                join_battle(idx, other_idx);
            } else if (other->player == p->player) {
                join_forces(idx, other_idx);
            } else {
                set_battle(idx, other_idx);
                return;
            }
        }
    }
    if (p->population > 0) {
        if (!mv && !p->target) {
            if (!map_who[p->pos])
                map_who[p->pos] = idx + 1;
            p->flags = 1;
            p->opponent = game_turn;
            set_frame(p);
            set_town(p, 0);
        } else {
            map_steps[p->pos]++;
            if (!map_who[p->pos])
                map_who[p->pos] = idx + 1;
            p->pos += mv;
            p->move_delta = mv;
        }
    }
}

short where_do_i_go(p, idx)
struct s_peep *p;
short idx;
{
    register short dist;
    register short dir;
    register short j;
    short tries;
    struct s_peep *other;
    short blk;
    short pos;
    unsigned short best_steps;
    short best_dist[5];
    short best_move[5];

    best_steps = 9999;
    dir = 0;
    do {
        best_dist[dir] = 5;
    } while (++dir != 5);
    dir = -1;
    tries = 0;
    for (; tries != 9; tries++) {
        if (!dir && tries == 1)
            dir = (newrand() & 7) + 1;
        else
            dir++;
        if (dir == 9)
            dir = 0;
        pos = p->pos;
        for (dist = 0; dist != p->dir; dist++) {
            j = valid_move(pos, offset_vector[dir]);
            if (j)
                break;
            pos += offset_vector[dir];
            if (map_blk[pos] == 15 && dist < best_dist[0]) {
                if (!dir) {
                    if ((blk = check_life(p->player, pos)) != 0) {
                        best_dist[0] = dist;
                        best_move[0] = 0;
                        continue;
                    }
                } else {
                    j = 9;
                    do {
                        if (!valid_move(pos, offset_vector[j])) {
                            blk = map_bk2[offset_vector[j] + pos];
                            if (blk > 32 && blk <= 44)
                                break;
                        }
                    } while (++j < 17);
                    if (j == 17) {
                        best_dist[0] = dist;
                        best_move[0] = offset_vector[dir];
                        continue;
                    }
                }
            }
            if (!dir)
                continue;
            if (map_who[pos] && map_who[pos] - 1 != idx) {
                other = &peeps[map_who[pos] - 1];
                if ((other->flags & 8) && dist < best_dist[1]) {
                    best_dist[1] = dist;
                    best_move[1] = offset_vector[dir];
                    continue;
                }
                if (other->player != p->player && dist < best_dist[2]) {
                    best_dist[2] = dist;
                    best_move[2] = offset_vector[dir];
                    continue;
                }
                if ((other->flags & 2) && dist < best_dist[3]) {
                    best_dist[3] = dist;
                    best_move[3] = offset_vector[dir];
                    continue;
                }
            }
            if (offset_vector[dir] != p->move_delta &&
                (map_steps[pos] < best_steps ||
                 (map_steps[pos] == best_steps && dist < best_dist[4]))) {
                best_steps = map_steps[pos];
                best_dist[4] = dist;
                best_move[4] = offset_vector[dir];
            }
        }
    }
    if (magnet[p->player].tend == 3 && best_dist[2] != 5)
        return best_move[2];
    if (magnet[p->player].tend == 2 && best_dist[3] != 5)
        return best_move[3];
    dir = 0;
    do {
        if (best_dist[dir] != 5)
            return best_move[dir];
    } while (++dir != 5);
    return 999;
}

void set_town(p, clear_flag)
struct s_peep *p;
short clear_flag;
{
    register short i;
    register short pos;
    register short *ov;
    short base;

    base = p->pos;
    ov = offset_vector;
    if (clear_flag) {
        if (map_bk2[base] == 0x2a) {
            i = 0;
            do {
                if (valid_move(base, *ov) != 1) {
                    pos = *ov + base;
                    map_bk2[pos] = 0;
                    if (p->player + 31 == map_blk[pos])
                        map_blk[pos] = 15;
                }
                i++;
                ov++;
            } while (i < 25);
        } else {
            i = 0;
            do {
                if (valid_move(base, *ov) != 1) {
                    pos = *ov + base;
                    if (i < 9)
                        map_bk2[pos] = 0;
                    if (p->player + 31 == map_blk[pos])
                        map_blk[pos] = 15;
                }
                i++;
                ov++;
            } while (i < 17);
            map_bk2[base] = 0;
        }
    } else if (p->frame == 0x2a) {
        i = 0;
        do {
            if (valid_move(base, *ov) != 1) {
                pos = *ov + base;
                if (i < 9)
                    map_bk2[pos] = big_city[i];
                if (map_blk[pos] == 15)
                    map_blk[pos] = p->player + 31;
            }
            i++;
            ov++;
        } while (i < 25);
    } else {
        if (map_bk2[base] == 0x2a) {
            i = 0;
            do {
                if (valid_move(base, *ov) != 1) {
                    pos = *ov + base;
                    map_bk2[pos] = 0;
                    if (p->player + 31 == map_blk[pos])
                        map_blk[pos] = 15;
                }
                i++;
                ov++;
            } while (i < 25);
            ov = offset_vector;
        }
        i = 0;
        do {
            if (valid_move(base, *ov) != 1) {
                pos = *ov + base;
                if (i < 9)
                    map_bk2[pos] = 0;
                if (map_blk[pos] == 15)
                    map_blk[pos] = p->player + 31;
            }
            i++;
            ov++;
        } while (i < 17);
        if (p->player + 31 == map_blk[base])
            map_bk2[base] = p->frame;
    }
}

void do_battle(p, idx)
struct s_peep *p;
short idx;
{
    short pad02;
    long roll_b;
    long roll_a;
    short pad0c;
    struct s_peep *opp;

    opp = &peeps[p->opponent];
    a_putpixel(p->pos, toggle * 7 + 8);
    roll_b = (long)opp->population * (newrand() % 3 + 1);
    roll_a = (long)p->population * (newrand() % 3 + 1);
    if (roll_b > roll_a) {
        opp->population -= p->weapons * (roll_a / 100L) + 10L;
        p->population -= opp->weapons * (roll_a / 100L) + 10L;
    } else {
        p->population -= opp->weapons * (roll_b / 100L) + 10L;
        opp->population -= p->weapons * (roll_b / 100L) + 10L;
    }
    set_frame(p);
    set_frame(opp);
    if (p->population <= 0 && opp->population <= 0) {
        zero_population(opp, p->opponent);
        zero_population(p, idx);
    } else if (p->population <= 0) {
        battle_over(p->opponent, idx);
    } else if (opp->population <= 0) {
        battle_over(idx, p->opponent);
    }
}

void battle_over(winner, loser)
short winner;
short loser;
{
    struct s_peep *pw;
    struct s_peep *pl;
    short mana_bonus;
    short i;
    short pos;

    mana_bonus = 0;
    pw = &peeps[winner];
    pl = &peeps[loser];
    battle_won[pw->player]++;
    if (pl->flags & 1) {
        pl->flags = 1;
        set_frame(pl);
        mana_bonus = pl->frame - 32;
        if (mana_bonus >= 0 && mana_bonus <= 10)
            mana_bonus = battle_add1[mana_bonus];
        else
            mana_bonus = 100;
        if (pw->target && pw->population) {
            pl->flags = 0x80;
            pl->population = 1;
            pl->opponent = 40;
            pw->flags = 2;
            if (map_bk2[pl->pos] == 0x2a) {
                i = 0;
                do {
                    pos = offset_vector[i] + pl->pos;
                    if (i < 9 && i && map_bk2[pos] >= 0x29 && map_bk2[pos] <= 0x2c)
                        map_bk2[pos] += 21;
                    if (pl->player + 31 == map_blk[pos])
                        map_blk[pos] = 0x42;
                } while (++i < 25);
            } else {
                i = 0;
                do {
                    if (!valid_move(pl->pos, offset_vector[i])) {
                        pos = offset_vector[i] + pl->pos;
                        if (pl->player + 31 == map_blk[pos])
                            map_blk[pos] = 0x42;
                    }
                } while (++i < 17);
            }
            pos = pl->pos;
            if (map_bk2[pos] >= 32 && map_bk2[pos] <= 42)
                map_bk2[pos] += 21;
            if (map_who[pos] - 1 == loser)
                map_who[pos] = 0;
        } else {
            set_town(pl, 1);
            if (check_life(pw->player, pw->pos) > 0) {
                pl->flags = 8;
                pw->flags = 1;
                pw->opponent = game_turn;
                set_frame(pw);
                set_town(pw, 0);
            } else {
                pw->flags = (pw->flags & 1) ? 1 : 2;
            }
        }
    } else {
        pw->flags = (pw->flags & 1) ? 1 : 2;
        if (pl->target)
            mana_bonus = battle_add2[1];
        else if (magnet[pl->player].pos - 1 == loser)
            mana_bonus = battle_add2[2];
        else
            mana_bonus = battle_add2[0];
    }
    if (map_who[pw->pos] - 1 == loser || !map_who[pw->pos])
        map_who[pw->pos] = winner + 1;
    if (pw->is_knight) {
        stats[pw->player].magnet_pos = pw->pos;
        stats[pw->player].timer2 = 2;
        pw->is_knight--;
    }
    if (pl->is_knight)
        stats[pl->player].timer2 = 0;
    pw->move_delta = 0;
    pw->flags |= 4;
    pw->frame = 85;
    magnet[pw->player].mana += mana_bonus;
    magnet[pl->player].mana -= mana_bonus;
    if (magnet[pl->player].mana < mana_values[0])
        magnet[pl->player].mana = mana_values[0];
    if (view_who - 1 == loser)
        view_who = winner + 1;
    if (pl->population <= 0)
        zero_population(pl, loser);
}

short move_magnet_peeps(peep_arg, idx)
struct s_peep *peep_arg;
short idx;
{
    register short d;
    register struct s_peep *p;
    short dir;
    short res;
    short dx;
    short dy;
    short diff_x;
    short diff_y;
    short who;

    p = peep_arg;
    who = p->player;
    if (p->target) {
        if (p->target->pos == p->pos || p->target->population <= 0 ||
            p->target->player == p->player || (p->target->flags & 0x80))
            get_heading(p);
        diff_x = (p->target->pos & 0x3f) - (p->pos & 0x3f);
        diff_y = (p->target->pos >> 6) - (p->pos >> 6);
        dx = SIGN(diff_x);
        dy = SIGN(diff_y);
    } else if (!magnet[who].pos) {
        if (magnet[who].mode == p->pos) {
            magnet[who].pos = idx + 1;
            if (!view_who)
                view_who = idx + 1;
            p->player = who;
        }
        dx = SIGN((magnet[who].mode & 0x3f) - (p->pos & 0x3f));
        dy = SIGN((magnet[who].mode >> 6) - (p->pos >> 6));
    } else if (magnet[who].pos - 1 == idx) {
        dx = SIGN((magnet[who].mode & 0x3f) - (p->pos & 0x3f));
        dy = SIGN((magnet[who].mode >> 6) - (p->pos >> 6));
    } else {
        diff_x = (peeps[magnet[who].pos - 1].pos & 0x3f) - (p->pos & 0x3f);
        diff_y = (peeps[magnet[who].pos - 1].pos >> 6) - (p->pos >> 6);
        dx = SIGN(diff_x);
        dy = SIGN(diff_y);
    }
    dir = to_delta[(dx + 1) * 3 + dy + 1];
    if ((res = valid_move(p->pos, to_offset[dir])) == 0 &&
        (!p->target || map_blk[to_offset[dir] + p->pos] != 0x35))
        return p->frame_dir = to_offset[dir];
    if (res == 2 && war)
        return p->frame_dir = to_offset[dir];
    if ((stats[p->player].computer == 1 || war) && (!(game_mode & 4) || war)) {
        if (res == 3) {
            stats[p->player].type = 1;
            stats[p->player].x = p->pos & 0x3f;
            stats[p->player].y = p->pos >> 6;
            stats[p->player].done = 1;
        } else if (map_blk[to_offset[dir] + p->pos] == 0x35 && !(game_mode & 8) && !war) {
            stats[p->player].type = 1;
            stats[p->player].x = (to_offset[dir] + p->pos) & 0x3f;
            stats[p->player].y = (to_offset[dir] + p->pos) >> 6;
            stats[p->player].done = 1;
        }
    }
    for (d = dir - 1, res = 0; res < 8; d++, res++) {
        if (d < 0)
            d = 7;
        if (d > 7)
            d = 0;
        if (!valid_move(p->pos, to_offset[d]) && to_offset[d] != p->frame_dir &&
            (!p->target || map_blk[to_offset[d] + p->pos] != 0x35)) {
            p->frame_dir = to_offset[opposite[d]];
            return to_offset[d];
        }
    }
    if (res == 8) {
        p->frame_dir = to_offset[opposite[d]];
        return 999;
    }
}

void move_peeps()
{
    short i;
    short j;
    unsigned char *blk_ptr;
    short level;
    short life;
    struct s_peep *p;
    struct s_peep *child;
    short max_life[2];
    unsigned short max_age[2];
    short total_towns[2];
    unsigned short min_age[2];
    short castles[2];
    short unused_a;
    short unused_b;
    short old_frame;
    char unused_buf[100];

    unused_a = 0;
    unused_b = 0;
    game_turn++;
    i = 0;
    do {
        if (!stats[i].done)
            set_devil_magnet(i);
        if (!stats[i].done)
            devil_effect(i);
    } while (++i < 2);
    i = 0;
    do {
        total_towns[i] = stats[i].towns * 3 + stats[i].walkers;
        magnet[i].total_pop = magnet[i].population = 0;
        if (toggle)
            magnet[i].mana++;
        stats[i].own_peep = 0;
        stats[i].enemy_peep = 0;
        stats[i].best_target = 0;
        castles[i] = 0;
        max_age[i] = 0;
        max_life[i] = 0;
        min_age[i] = 19999;
    } while (++i < 2);
    for (; !peeps[no_peeps - 1].population && no_peeps > 0; no_peeps--)
        ;
    if (magnet[player].pos && peeps[magnet[player].pos - 1].target) {
        set_magnet_to(player, peeps[magnet[player].pos - 1].pos);
        magnet[player].pos = 0;
    }
    if (magnet[not_player].pos && peeps[magnet[not_player].pos - 1].target) {
        set_magnet_to(not_player, peeps[magnet[not_player].pos - 1].pos);
        magnet[not_player].pos = 0;
    }
    if (war) {
        i = 0x0820;
        magnet[1].mode = i;
        magnet[0].mode = i;
        god_magnet = i;
        devil_magnet = i;
    }
    if (sound_effect & 8)
        effect = toggle + 0x43;
    if (sound_effect & 0x80) {
        if (!last_fire)
            effect = 0x46;
        last_fire = 3;
    } else if (last_fire) {
        last_fire--;
    }
    i = 0;
    p = peeps;
    while (i < no_peeps) {
        if (p->population > 0) {
            magnet[p->player].total_pop += p->population;
            blk_ptr = &map_blk[p->pos];
            if (p->flags & 0x10) {
                if (game_mode & 1) {
                    zero_population(p, i);
                    goto next_peep;
                }
                if ((stats[p->player].computer == 1 && !(game_mode & 4)) || war) {
                    stats[p->player].type = 1;
                    stats[p->player].x = p->pos & 0x3f;
                    stats[p->player].y = p->pos >> 6;
                    stats[p->player].done = 1;
                }
                p->population -= walk_death << 1;
                if (*blk_ptr) {
                    p->flags &= 0xef;
                    set_frame(p);
                } else {
                    goto check_dead;
                }
            } else if (!*blk_ptr) {
                if (p->flags & 1)
                    set_town(p, 1);
                p->flags = 0x12;
                if (p->frame >= 8)
                    p->frame = 0;
            }
            if (p->flags & 4) {
                if (set_frame(p)) {
                    p->flags &= 0xfb;
                    set_frame(p);
                }
            } else if (p->flags == 1) {
                if ((life = check_life(p->player, p->pos)) <= 0 || p->target || war) {
                    p->flags &= 0xfe;
                    p->flags |= 2;
                    p->frame = 0;
                    p->move_delta = 0;
                    set_town(p, 1);
                    goto next_peep;
                }
                old_frame = p->frame;
                if (life >= 3050) {
                    castles[p->player]++;
                    p->frame = 42;
                } else {
                    p->frame = (life * 10) / 305 + 32;
                    magnet[p->player].population++;
                }
                level = p->frame - 32;
                if (!map_who[p->pos])
                    map_who[p->pos] = i + 1;
                if (max_life[p->player] < life) {
                    max_life[p->player] = life;
                    stats[!p->player].best_target = p;
                }
                if (max_age[p->player] <= (unsigned short)(game_turn - p->opponent)) {
                    max_age[p->player] = game_turn - p->opponent;
                    stats[!p->player].enemy_peep = p;
                }
                if (min_age[p->player] > (unsigned short)(game_turn - p->opponent)) {
                    min_age[p->player] = game_turn - p->opponent;
                    stats[p->player].own_peep = p;
                }
                if (!stats[p->player].done) {
                    if (!map_alt[p->pos]) {
                        if (!p->is_knight || p->frame != old_frame || a_flat_block)
                            p->is_knight = make_level(p->pos, p->player);
                    } else if (total_towns[p->player] < 3 && game_turn > 250) {
                        make_level(p->pos, p->player);
                    }
                }
                if (!(game_turn & 7)) {
                    if (p->frame == 42 && stats[p->player].computer == 1 &&
                        p->population > 305 && !stats[p->player].done) {
                        life = 305;
                        stats[p->player].done = 1;
                    }
                    if (cheat && p->player == cheat - 1)
                        life = 50;
                    magnet[p->player].mana += mana_add[level];
                    p->weapons = weapons_add[level];
                    if (p->population > life) {
                        for (j = 0, child = peeps; j < 208; j++, child++) {
                            if (child->population <= 0) {
                                if (j >= no_peeps)
                                    no_peeps = j + 1;
                                child->population = p->population - (life >> 1);
                                p->population = life >> 1;
                                if (magnet[p->player].pos - 1 == i)
                                    magnet[p->player].pos = j + 1;
                                if (view_who - 1 == i)
                                    view_who = j + 1;
                                child->dir = p->dir;
                                child->pos = p->pos;
                                child->flags = 2;
                                child->player = p->player;
                                child->move_delta = 0;
                                child->frame = 0;
                                child->weapons = p->weapons;
                                child->target = 0;
                                child->timer = p->pos;
                                child->is_knight = 0;
                                if (map_who[child->pos] - 1 == i || !map_who[child->pos])
                                    map_who[child->pos] = j + 1;
                                if (p->dir < 4)
                                    p->dir++;
                                break;
                            }
                        }
                    }
                    if (j == 208 && !funny_done) {
                        do_place_funny(1);
                        funny_done = 1;
                    }
                    p->population += population_add[level];
                }
                if (!toggle && (p->player == player || serial_off))
                    a_putpixel(p->pos, stats[p->player].town_colour);
                if (p->frame != old_frame || a_flat_block ||
                    (p->frame == 42 && all_of_city < 9))
                    set_town(p, 0);
            } else if (p->flags == 2) {
                if (p->population > 0) {
                    if (set_frame(p)) {
                        if (*blk_ptr == 0x35) {
                            zero_population(p, i);
                            effect = 0x42;
                            if (!(game_mode & 2))
                                *blk_ptr = 15;
                            goto next_peep;
                        }
                        if (!stats[!p->player].enemy_peep)
                            stats[!p->player].enemy_peep = p;
                        if (!stats[p->player].done)
                            one_block_flat(p->pos, p->player);
                        move_explorer(p, i);
                        if (p->timer && p->pos - p->move_delta != p->timer)
                            p->timer = 0;
                        p->population -= walk_death;
                    }
                    if (p->population > 0) {
                        j = map_who[p->pos] - 1;
                        if (j != i && j != -1 && !peeps[j].frame && j < 208 &&
                            !(peeps[j].flags & 0x10)) {
                            peeps[j].flags |= 0x20;
                            peeps[j].frame = 101;
                            peeps[j].opponent = 0;
                        }
                        if (toggle && (p->player == player || serial_off))
                            a_putpixel(p->pos, (!p->player) * 7 + 8);
                    }
                }
            } else if (p->flags & 0x60) {
                set_frame(p);
                if (toggle && (p->player == player || serial_off))
                    a_putpixel(p->pos, (!p->player) * 7 + 8);
                p->population -= walk_death;
                if (p->opponent++ > 14) {
                    p->flags &= 0x9f;
                    set_frame(p);
                    if (p->flags == 2)
                        move_explorer(p, i);
                }
            } else if (p->flags & 8) {
                if (p->flags == 8) {
                    do_battle(p, i);
                    goto next_peep;
                }
            } else if (p->flags & 0x80) {
                if (!map_who[p->pos])
                    map_who[p->pos] = i + 1;
                if (p->opponent-- <= 0)
                    p->population = 0;
            }
check_dead:
            if (p->population <= 0)
                zero_population(p, i);
        }
next_peep:
        p++;
        i++;
    }
    if (!magnet[player].total_pop || player == surender)
        end_game(1);
    else if (!magnet[not_player].total_pop || not_player == surender)
        end_game(0);
    i = 0;
    do {
        stats[i].walkers = magnet[i].population;
        stats[i].towns = castles[i];
    } while (++i < 2);
    if (!(game_turn & 7)) {
        if (cheat)
            text(w_screen, 0, 0, "CHEAT");
        cheat = 0;
    }
}
