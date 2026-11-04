#include "enemy_ai.h"

static int available(const cg_enemy_ai_member *member)
{
    return member->valid && member->active && (member->flags & 1) == 0;
}

static int weapon_matches(const cg_enemy_ai_member *member)
{
    return (member->kind == 1 && member->action == 38 &&
            (uint32_t)member->tech_id - UINT32_C(200200) <= 10) ||
           ((uint32_t)member->weapon_type - 4 <= 2) || (member->weapon_flags & 0x70) != 0;
}

static int image_matches(int image, int second)
{
    uint32_t value = (uint32_t)image;

    if (!second) {
        return value - UINT32_C(100000) < UINT32_C(0xae) ||
               value - UINT32_C(0x18849) < UINT32_C(0x1f) ||
               value - UINT32_C(0x188ad) < UINT32_C(0x6a) ||
               value - UINT32_C(0x189c0) < 6;
    }
    return value - UINT32_C(0x1879a) < UINT32_C(0xae) ||
           value - UINT32_C(0x1887b) < UINT32_C(0x1f) ||
           value - UINT32_C(0x1892a) < UINT32_C(0x6a);
}

static int extended_matches(const cg_enemy_ai_member *member, int group, int absent)
{
    int present;

    if (group == 6) {
        present = member->has_extended_state && member->extended_state[6] > 0;
    }
    else {
        if (!member->has_extended_state) return 0;
        present = member->extended_state[group] > 0 ||
                  member->extended_state[group + 1] > 0 ||
                  member->extended_state[group + 2] > 0;
    }
    return absent ? !present : present;
}

static int circular_target(const cg_enemy_ai_battle_state *battle, int opposing,
                             int actor_position, cg_enemy_ai_random random, void *context)
{
    const cg_enemy_ai_member *members = battle->members[battle->self_side ^ opposing];
    int count = 0;
    int eligible = 0;
    int position;
    int remaining;
    int i;

    for (i = 0; i < 10; ++i) {
        if (available(&members[i]) && (!opposing || members[i].position != actor_position)) {
            ++count;
            if (members[i].action_state != 5) ++eligible;
        }
    }
    if (count == 0) return -1;
    if (opposing) {
        position = random(context, 0, 9);
        remaining = count;
    }
    else {
        position = 0;
        remaining = random(context, 10, 20);
    }
    if (position < 0 || position >= 10 || remaining < 1 || eligible == 0) return -1;
    for (i = 0; i < (opposing ? 100 : 200); ++i) {
        const cg_enemy_ai_member *member = &members[position];

        if (available(member) && member->action_state != 5 &&
            (!opposing || member->position != actor_position)) {
            if (--remaining == 0) return member->position;
        }
        position = (position + 1) % 10;
    }
    return -1;
}

int cg_enemy_ai_select_target(int type, const cg_enemy_ai_battle_state *battle,
                               int actor_position, cg_enemy_ai_random random, void *context)
{
    static const int statuses[6] = {0, 4, 2, 1, 3, 5};
    int candidates[10];
    int count = 0;
    int side;
    int mode;
    int value = 0;
    int absent = 0;
    int best = 0;
    int selected;
    int i;

    if (battle == 0 || random == 0 || battle->self_side < 0 || battle->self_side > 1) return -1;
    if (type == 0) return actor_position;
    if (type == 1 || type == 7) return circular_target(battle, 1, actor_position, random, context);
    if (type == 2 || type == 8) return circular_target(battle, 0, actor_position, random, context);
    side = battle->self_side;
    if (type >= 3 && type <= 6) {
        side ^= type == 3 || type == 5;
        mode = type < 5 ? 0 : 1;
        best = mode == 0 ? 1 : 1000000;
    }
    else if (type >= 9 && type <= 20) {
        side ^= (type & 1) != 0;
        mode = 2;
        value = statuses[(type - 9) / 2];
    }
    else if (type == 21 || type == 22) {
        mode = 3;
        absent = type == 22;
    }
    else if (type == 23 || type == 24 || type == 33 || type == 42) {
        side ^= type == 23 || type == 42;
        mode = 4;
        value = 3;
        absent = 1;
    }
    else if (type == 25 || type == 26 || type == 34 || type == 43) {
        side ^= type == 25 || type == 43;
        mode = 4;
        value = 0;
        absent = 1;
    }
    else if (type == 27 || type == 28 || type == 41) {
        side ^= type != 28;
        mode = 4;
        value = 6;
        absent = type != 28;
    }
    else if (type == 29 || type == 30) {
        mode = 5;
        value = type == 30;
    }
    else if (type == 31 || type == 32) mode = 6;
    else if (type >= 35 && type <= 40) {
        mode = 2;
        value = statuses[type - 35];
        absent = 1;
    }
    else return -1;
    for (i = 0; i < 10; ++i) {
        const cg_enemy_ai_member *member = &battle->members[side][i];
        int matches;

        if (!available(member)) continue;
        if (mode == 0 || mode == 1) {
            if (mode == 1 && member->hp < 1) continue;
            if ((mode == 0 && member->hp > best) || (mode == 1 && member->hp < best)) {
                best = member->hp;
                count = 0;
            }
            matches = member->hp == best;
        }
        else {
            if (member->hp <= 0) continue;
            if (mode == 2) matches = absent ? member->status[value] < 1 : member->status[value] > 0;
            else if (mode == 3) matches = weapon_matches(member) != absent;
            else if (mode == 4) matches = extended_matches(member, value, absent);
            else if (mode == 5) matches = image_matches(member->image, value);
            else matches = member->kind == 3;
        }
        if (matches) candidates[count++] = member->position;
    }
    if (count == 0) return -1;
    selected = count == 1 ? 0 : random(context, 0, count - 1);
    if (selected < 0 || selected >= count) return -1;
    return candidates[selected];
}

