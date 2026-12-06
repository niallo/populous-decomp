#include "populous.h"

void do_computer_effect();

void devil_effect(who)
short who;
{
    register struct s_stats *st;
    short enemy_leader;
    short my_leader;
    short flags;

    st = &stats[who];
    if (st->done)
        return;
    flags = st->flags;
    if ((flags & 0x0100) && magnet[who].mana > mana_values[8] + 999L &&
        magnet[who].total_pop > magnet[!who].total_pop) {
        st->type = 14;
        st->y = 3;
        st->done = 1;
        return;
    }
    if ((flags & 0x80) && magnet[who].mana > mana_values[7] + 1999L) {
        st->type = 14;
        st->y = 4;
        st->done = 1;
        return;
    }
    if ((flags & 0x20) && magnet[who].pos &&
        peeps[magnet[who].pos - 1].population > 3000) {
        if (magnet[who].mana > mana_values[5] + 500L) {
            st->type = 14;
            st->y = 5;
            st->done = 1;
        }
        return;
    }
    if (st->enemy_peep) {
        if (magnet[who].mana > mana_values[6] + 500L && (flags & 0x40)) {
            st->type = 6;
            do_computer_effect(who, st);
            st->done = 1;
            st->timer1 = 0;
            return;
        }
        if (magnet[who].mana > mana_values[4] + 500L && (flags & 0x10) &&
            (st->timer1 >= st->rand_val || !(flags & 0x08)) &&
            (st->timer1 <= st->next_action || !(flags & 0x40))) {
            enemy_leader = magnet[!who].pos - 1;
            my_leader = magnet[who].pos - 1;
            if (enemy_leader != -1 &&
                (my_leader == -1 || peeps[enemy_leader].population > peeps[my_leader].population)) {
                st->timer1++;
                st->type = 4;
                st->x = peeps[enemy_leader].pos & 0x3f;
                st->y = peeps[enemy_leader].pos >> 6;
                return;
            }
        }
        if (magnet[who].mana > mana_values[3] + 500L &&
            st->enemy_peep->flags == 1 && (flags & 0x08) &&
            (st->timer1 < st->rand_val || !(flags & 0x50))) {
            st->type = 3;
            do_computer_effect(who, st);
            st->done = 1;
            st->timer1++;
        }
    }
}

void do_computer_effect(who, st)
short who;
struct s_stats *st;
{
    short x;
    short y;

    if (!magnet[who].pos) {
        x = map_who[magnet[who].mode];
        if (x && peeps[x - 1].player != who) {
            st->x = magnet[who].mode & 0x3f;
            st->y = magnet[who].mode >> 6;
            return;
        }
    }
    x = (st->enemy_peep->pos & 0x3f) - 3;
    y = (st->enemy_peep->pos >> 6) - 3;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    st->x = x;
    st->y = y;
}

void set_devil_magnet(who)
short who;
{
    register struct s_stats *st;
    register struct s_peep *my;
    register struct s_peep *enemy;

    my = 0;
    enemy = 0;
    st = &stats[who];
    if (st->walkers + st->towns < (st->skill << 1) + 15 ||
        game_turn % 90 < st->skill + 10) {
        if (!magnet[who].tend) {
            st->type = 14;
            st->y = 1;
            st->x = newrand() % 3 + 1;
            st->done = 1;
        }
        return;
    }
    if (magnet[!who].pos)
        enemy = &peeps[magnet[!who].pos - 1];
    if (magnet[who].pos)
        my = &peeps[magnet[who].pos - 1];
    if (!my) {
        if (magnet[who].tend) {
            st->type = 14;
            st->y = 1;
            st->x = 0;
            st->done = 1;
            st->timer2 = 0;
        }
        return;
    }
    if (my->pos == st->magnet_pos && st->timer2)
        st->timer2--;
    if (my->population < 6000) {
        if (st->timer2) {
            if (magnet[who].mode != st->magnet_pos) {
                st->type = 5;
                st->x = st->magnet_pos & 0x3f;
                st->y = st->magnet_pos >> 6;
                st->done = 1;
                return;
            }
        } else if (magnet[who].mode != st->own_peep->pos) {
            st->type = 5;
            st->x = st->own_peep->pos & 0x3f;
            st->y = st->own_peep->pos >> 6;
            st->magnet_pos = st->own_peep->pos;
            st->timer2 = 2;
            st->done = 1;
            return;
        }
        if (magnet[who].tend) {
            st->type = 14;
            st->y = 1;
            st->x = 0;
            st->done = 1;
        }
        return;
    }
    if (enemy && my->population > enemy->population + 500 && !magnet[!who].tend) {
        if (st->flags & 4) {
            if (magnet[who].tend) {
                st->type = 14;
                st->y = 1;
                st->x = 0;
                st->done = 1;
            } else if (magnet[who].mode != magnet[!who].mode) {
                st->type = 5;
                st->x = magnet[!who].mode & 0x3f;
                st->y = magnet[!who].mode >> 6;
                st->done = 1;
            }
        }
        return;
    }
    if (st->flags & 2) {
        if (magnet[who].mode != st->best_target->pos && !st->timer2) {
            st->type = 5;
            st->x = st->best_target->pos & 0x3f;
            st->y = st->best_target->pos >> 6;
            st->magnet_pos = st->best_target->pos;
            st->timer2 = 2;
            st->done = 1;
        } else if (magnet[who].tend) {
            st->type = 14;
            st->y = 1;
            st->x = 0;
            st->done = 1;
        }
    }
}
