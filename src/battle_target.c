#include "battle_target.h"
#include "battle_ai.h"

static const int cross[10][4] = {
    {0, 5, 1, 2}, {1, 6, 3, 0}, {2, 7, 0, 4}, {3, 8, 1, -1}, {4, 9, 2, -1},
    {5, 0, 6, 7}, {6, 1, 8, 5}, {7, 2, 5, 9}, {8, 3, 6, -1}, {9, 7, 4, -1}
};

static const int sweep_order[5][10] = {
    {0, 7, 1, 6, 2, 8, 5, 4, 3, 9},
    {1, 8, 5, 6, 0, 7, 3, 2, 9, 4},
    {2, 6, 9, 0, 7, 4, 5, 1, 3, 8},
    {3, 5, 6, 0, 1, 8, 7, 2, 4, 9},
    {4, 2, 0, 7, 9, 5, 6, 3, 8, 1}
};

static int valid(const cg_battle_target_context *context)
{
    return context != NULL && context->roster != NULL && context->characters != NULL &&
                context->actors != NULL && context->techs != NULL && context->random != NULL &&
                (context->ranged != NULL || context->weapons != NULL) && (context->techs->count == 0 || context->techs->entries != NULL);
}

static int character(const cg_battle_target_context *context, int position, cg_battle_character_view *view)
{
    int number = cg_battle_roster_character(context->roster, position, context->characters);

    return cg_battle_character_read(context->characters, number, view) == 1 ? number : -1;
}

static int normalized(const cg_battle_target_context *context, int number)
{
    cg_battle_character_view view;

    if (cg_battle_character_read(context->characters, number, &view) != 1) return -1;
    return view.kind == 3 && view.rider >= 0 ? view.rider : number;
}

int cg_battle_target_random_effect(const cg_battle_target_context *context, int side, int effect)
{
    int primary[10];
    int fallback[10];
    cg_battle_character_view view;
    const cg_battle_entry *entry;
    int count = 0;
    int position;
    int draw;
    int supported;
    int affected;
    int i;
    int j;

    if (context == NULL || context->roster == NULL || context->characters == NULL || context->random == NULL ||
        side < 0 || side > 1) return -2;
    for (i = 0; i < 10; ++i) primary[i] = fallback[i] = -1;
    supported = (effect >= 0 && effect <= 10) || effect == 12 || effect == 13;
    for (i = 0; supported && i < 10; ++i) {
        entry = &context->roster->entries[side][i];
        if (cg_battle_character_read(context->characters, entry->character, &view) != 1 ||
            (view.flags & 1u) != 0 || (effect == 8 && view.kind != 3)) continue;
        position = cg_battle_roster_position(context->roster, entry->character, context->characters);
        if (effect == 6 && entry->fields[44] > 0) {
            fallback[count] = position;
            continue;
        }
        primary[count] = position;
        if (effect <= 5 || effect == 12 || effect == 13) fallback[count] = position;
        else if (effect == 10) {
            affected = 0;
            for (j = 65; j <= 70; ++j) if (entry->fields[j] > 0) affected = 1;
            if (affected) fallback[count] = position;
        }
        ++count;
    }
    draw = context->random(context->random_context, 0, count - 1);
    if (draw < (count == 0 ? -1 : 0) || draw > (count == 0 ? 0 : count - 1)) return -2;
    if (draw < 0) return -1;
    return primary[draw] == -1 ? fallback[draw] : primary[draw];
}

int cg_battle_target_random_effect_mode(const cg_battle_target_context *context, int actor, int mode, int effect)
{
    int side;

    if (actor < 0 || actor >= 20) return -2;
    side = actor >= 10;
    switch (mode) {
    case 0: return actor;
    case 1: return cg_battle_target_random_effect(context, side, effect);
    case 2: return 40 + side;
    case 3: return cg_battle_target_random_effect(context, 1 - side, effect);
    case 4: return 41 - side;
    case 5: return 42;
    default: return -1;
    }
}

int cg_battle_target_repeat(const cg_battle_target_context *context, int target, int count,
                            int randomize, int positions[41])
{
    cg_battle_character_view view;
    int candidates[10];
    int available = 0;
    int first;
    int selected;
    int i;

    if (!valid(context) || positions == NULL || count < 0) return -1;
    if (count > 40) count = 40;
    positions[0] = target;
    if (!randomize) {
        for (i = 1; i < count; ++i) positions[i] = target;
        return count;
    }
    first = target < 10 ? 0 : 10;
    for (i = first; i < first + 10; ++i) {
        if (character(context, i, &view) >= 0 && (view.flags & 1u) == 0) candidates[available++] = i;
    }
    for (i = 1; i < count; ++i) {
        if (available == 0) return -1;
        selected = available == 1 ? 0 : context->random(context->random_context, 0, available - 1);
        if (selected < 0 || selected >= available) return -1;
        positions[i] = candidates[selected];
    }
    return count;
}

int cg_battle_target_combo(const cg_battle_target_context *context, int actor, int target,
                            int count, int positions[41])
{
    cg_battle_character_view view;
    cg_battle_actor_state state;
    int number;

    if (!valid(context)) return -1;
    number = character(context, actor, &view);
    if (number < 0 || cg_battle_actor_read(context->actors, number, &state) != 1 || state.action[0] != 24)
        return -1;
    count = cg_battle_target_repeat(context, target, count, 1, positions);
    if (count >= 0) positions[count] = -1;
    return count;
}

int cg_battle_target_combo_spread(const cg_battle_target_context *context, int side,
                                    int count, int positions[41])
{
    cg_battle_character_view view;
    int candidates[10];
    int available;
    int previous;
    int selected;
    int attempt;
    int slot;
    int i;

    if (!valid(context) || positions == NULL || side < 0 || side > 1 || count < 0) return -1;
    if (count > 40) count = 40;
    for (i = 0; i + 1 < count; ++i) {
        previous = positions[i];
        if (previous != positions[i + 1]) continue;
        available = 0;
        for (slot = side * 10; slot < side * 10 + 10; ++slot) {
            if (character(context, slot, &view) >= 0 && (view.flags & 1u) == 0)
                candidates[available++] = slot;
        }
        if (available < 2) continue;
        for (attempt = 0; attempt < 1000; ++attempt) {
            if (context->random_u32 != NULL) {
                uint32_t range = (uint32_t)available;
                uint32_t threshold = (0u - range) % range;
                uint64_t product;

                do {
                    product = (uint64_t)context->random_u32(context->random_context) * range;
                } while ((uint32_t)product < threshold);
                selected = (int)(product >> 32);
            } else {
                selected = context->random(context->random_context, 0, available - 1);
                if (selected < 0 || selected >= available) return -1;
            }
            positions[i + 1] = candidates[selected];
            if (positions[i + 1] != previous) break;
        }
    }
    return 1;
}

int cg_battle_target_column(const cg_battle_target_context *context, int actor, int positions[41])
{
    cg_battle_character_view view;
    int target;
    int paired;
    int target_alive;
    int paired_alive;
    int i;

    if (!valid(context) || positions == NULL || actor < 0 || (actor >= 20 && actor != 50 && actor != 51))
        return -2;
    target = positions[0];
    if (target < -1 || (target >= 20 && target != 50 && target != 51)) return -2;
    paired = target + (target % 10 < 5 ? 5 : -5);
    for (i = 0; i < 11; ++i) positions[i] = -1;
    target_alive = character(context, target, &view) >= 0 && (view.flags & 1u) == 0;
    if (!target_alive) {
        paired_alive = character(context, paired, &view) >= 0 && (view.flags & 1u) == 0;
        if (!paired_alive) {
            positions[0] = target;
            return -1;
        }
        if (paired == actor) return -1;
        positions[0] = paired;
        return 1;
    }
    if (target != actor) positions[0] = target;
    paired_alive = character(context, paired, &view) >= 0 && (view.flags & 1u) == 0;
    if (paired_alive && paired != actor) {
        if (target == actor) positions[0] = paired;
        else positions[1] = paired;
    }
    return 1;
}

int cg_battle_target_weather(const cg_battle_target_context *context, int actor, int weather,
                                int attack_count, int positions[41])
{
    int target;
    int status;
    int i;

    if (!valid(context) || positions == NULL) return -2;
    if (weather == 5) {
        status = cg_battle_target_column(context, actor, positions);
        if (status == -1) {
            target = cg_battle_target_retarget(context, actor, positions[0]);
            if (target == -2) return target;
            positions[0] = target;
            status = cg_battle_target_column(context, actor, positions);
        }
        return status;
    }
    if (weather == 6) {
        target = positions[0];
        return cg_battle_target_magic(context, actor, target, positions) < 0 ? -2 : 1;
    }
    if (weather != 4) return 2;
    if (attack_count < 1 || attack_count > 40) return -2;
    target = positions[0];
    for (i = 0; i < attack_count; ++i) positions[i] = target;
    return 1;
}

int cg_battle_target_sweep(const cg_battle_target_context *context, int actor, int target,
                            int limit, int arc, int positions[41])
{
    cg_battle_character_view view;
    int base;
    int slot;
    int candidate;
    int own;
    int count = 0;
    int i;

    if (!valid(context) || context->random_u32 == NULL || positions == NULL ||
        actor < 0 || (actor >= 20 && actor != 50 && actor != 51) ||
        target < 0 || (target >= 20 && target != 50 && target != 51)) return -1;
    base = target < 10 ? 0 : 10;
    slot = target % 10;
    own = actor % 10 + (actor < 10 ? 0 : 10);
    for (i = 0; i < 11; ++i) positions[i] = -1;
    context->random_u32(context->random_context);
    for (i = 0; i < 10; ++i) {
        candidate = sweep_order[slot % 5][i];
        if (slot >= 5) candidate += candidate < 5 ? 5 : -5;
        candidate += base;
        if (character(context, candidate, &view) >= 0 && (view.flags & 1u) == 0 && candidate != own) {
            positions[count++] = candidate;
            if (count == limit) break;
        }
        if (arc && i >= 5 && count != 0) break;
    }
    return count;
}

int cg_battle_target_collateral(const cg_battle_target_context *context, int actor, int side, int index)
{
    static const int order[5] = {3, 1, 0, 2, 4};
    cg_battle_character_view view;
    int position;

    if (!valid(context) || actor < 0 || (actor >= 20 && actor != 50 && actor != 51) ||
        side < 0 || side > 1 || index < 0 || index >= 5)
        return -2;
    position = side * 10 + (actor % 10 < 5 ? 0 : 5) + order[index];
    if (position == actor || character(context, position, &view) < 0 || (view.flags & 1u) != 0 || view.hp < 1)
        return -1;
    return position;
}

static void row(const cg_battle_target_context *context, int number, int *front, int *blocked)
{
    cg_battle_character_view view;
    int side;
    int slot;
    int paired;

    *front = -1;
    *blocked = 0;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 11; ++slot) {
            const cg_battle_entry *entry = &context->roster->entries[side][slot];

            if (entry->character != number ||
                cg_battle_character_read(context->characters, number, &view) != 1) continue;
            *front = entry->fields[4];
            paired = slot < 5 ? slot + 5 : slot - 5;
            if (*front == 1 && cg_battle_character_read(context->characters,
                    context->roster->entries[side][paired].character, &view) == 1 && (view.flags & 1u) == 0) {
                *blocked = 1;
            }
        }
    }
}

int cg_battle_target_ranged(const cg_battle_target_context *context, int actor)
{
    const cg_battle_ai_context *weapons;

    if (context == NULL) return -1;
    if (context->ranged != NULL) return context->ranged(context->context, actor);
    weapons = context->weapons;
    if (weapons == NULL || weapons->battle == NULL || &weapons->battle->roster != context->roster ||
        weapons->characters != context->characters || weapons->actors != context->actors) return -1;
    return cg_battle_ai_ranged((void *)weapons, actor);
}

int cg_battle_target_reachable(const cg_battle_target_context *context, int actor, int target)
{
    cg_battle_character_view view;
    int number;
    int destination;
    int position;
    int source_row;
    int target_row;
    int source_blocked;
    int target_blocked;
    int ranged;

    if (!valid(context)) return -1;
    if (cg_battle_character_read(context->characters, actor, &view) != 1) return 0;
    destination = character(context, target, &view);
    if (destination < 0) return 0;
    ranged = cg_battle_target_ranged(context, actor);
    if (ranged < 0) return -1;
    if (ranged == 1) return 1;
    position = cg_battle_roster_position(context->roster, actor, context->characters);
    if (target < 10 ? position < 10 || position == 50 : position > 9 && position != 50) return 1;
    number = normalized(context, actor);
    destination = normalized(context, destination);
    row(context, number, &source_row, &source_blocked);
    row(context, destination, &target_row, &target_blocked);
    if (target_row == 0 && (source_row == 0 || source_row == 1)) return 1;
    if (source_row == 0 && target_row == 1) return 1;
    if (source_row != 1 || target_row != 1) return 0;
    if (!source_blocked || !target_blocked) return 1;
    ranged = cg_battle_target_ranged(context, number);
    return ranged < 0 ? -1 : ranged == 1;
}

static uint32_t tech_flags(const cg_battle_target_context *context, int tech)
{
    int index = cg_tech_find_index(context->techs, tech);

    return index < 0 ? UINT32_MAX : (uint32_t)context->techs->entries[index].fields[5];
}

int cg_battle_target_retarget(const cg_battle_target_context *context, int actor, int target)
{
    cg_battle_character_view view;
    cg_battle_actor_state state;
    int candidates[10];
    int count = 0;
    int number;
    int side;
    int mode = -1;
    int own_side;
    int slot;
    int position;
    int draw;
    int reachable;

    if (!valid(context)) return -2;
    if ((uint32_t)target > 19u) return -1;
    if (actor == target) {
        number = character(context, actor, &view);
        if (number < 0 || cg_battle_actor_read(context->actors, number, &state) != 1) return -1;
        if (state.tech[0] != -1 && (tech_flags(context, state.tech[0]) & 0x20u) == 0) return -1;
        side = actor < 10;
    }
    else if ((actor < 10 && target < 10) || (actor > 9 && actor != 50 && target > 9)) {
        own_side = actor > 9;
        if (cg_battle_roster_count(context->roster, own_side ^ 1, context->characters) == 0) return -1;
        side = own_side;
        mode = own_side ^ 1;
        if (cg_battle_roster_count(context->roster, own_side, context->characters) == 1) {
            number = character(context, actor, &view);
            if (number < 0 || cg_battle_actor_read(context->actors, number, &state) != 1) return -1;
            if (state.tech[0] != -1) {
                return (tech_flags(context, state.tech[0]) & 8u) != 0 ?
                            cg_battle_roster_position(context->roster, number, context->characters) : -1;
            }
            side = target < 10;
        }
    }
    else side = target >= 10;
    /* Native 0x140002730(1, 10) consumes a draw before the candidate scan. */
    draw = context->random(context->random_context, 1, 10);
    if (draw < 1 || draw > 10) return -2;
    number = character(context, actor, &view);
    draw = cg_battle_roster_count(context->roster, side, context->characters);
    if (draw == 0 || (draw == 1 && mode >= 0)) return -1;
    for (slot = 0; slot < 10; ++slot) {
        const cg_battle_entry *entry = &context->roster->entries[side][slot];

        if (cg_battle_character_read(context->characters, entry->character, &view) != 1 ||
            (view.flags & 1u) != 0 || view.state == 5) continue;
        if (entry->fields[0] < 0 || entry->fields[0] > 9 || entry->fields[1] < 0 || entry->fields[1] > 1) return -2;
        position = entry->fields[0] + entry->fields[1] * 10;
        if (position == actor) continue;
        reachable = cg_battle_target_reachable(context, number, position);
        if (reachable < 0) return -2;
        if (reachable) candidates[count++] = position;
    }
    if (count == 0) return -1;
    if (count == 1) return candidates[0];
    draw = context->random(context->random_context, 0, count - 1);
    return draw >= 0 && draw < count ? candidates[draw] : -2;
}

static int expand_cross(const cg_battle_target_context *context, int target, int positions[21])
{
    int side = target >= 30;
    int index = target - 20 - side * 10;
    int count = 0;
    int i;
    int position;

    if (index < 0 || index > 9) {
        positions[0] = -1;
        return 0;
    }
    for (i = 0; i < 4; ++i) {
        if (cross[index][i] == -1) continue;
        position = side * 10 + cross[index][i];
        if (cg_battle_roster_alive(context->roster, position, context->characters)) positions[count++] = position;
    }
    positions[count] = -1;
    return count;
}

int cg_battle_target_select(const cg_battle_target_context *context, int actor, int target,
                            int retarget, int positions[21])
{
    int count = 0;
    int replacement;
    int first;
    int last;
    int position;

    if (!valid(context) || positions == NULL) return -1;
    positions[0] = -1;
    if ((uint32_t)target < 20u) {
        positions[1] = -1;
        if (cg_battle_roster_alive(context->roster, target, context->characters)) positions[count++] = target;
        else {
            replacement = cg_battle_target_retarget(context, actor, target);
            if (replacement == -2) return -1;
            if (replacement >= 0 && (retarget & 1) != 0) positions[count++] = replacement;
        }
    }
    else if (target >= 20 && target < 40) {
        count = expand_cross(context, target, positions);
        if (count != 0) return count;
        replacement = cg_battle_target_retarget(context, actor, target);
        if (replacement == -2) return -1;
        if (replacement >= 0 && (retarget & 1) != 0) count = expand_cross(context, replacement + 20, positions);
        if (count != 0) return count;
        replacement = cg_battle_target_retarget(context, actor, target - 20);
        if (replacement == -2) return -1;
        if (replacement >= 0) return expand_cross(context, replacement + 20, positions);
        /* The native fallback adds 20 to -1 and reads the four zero entries before the cross table. */
        if (cg_battle_roster_alive(context->roster, 0, context->characters)) {
            for (count = 0; count < 4; ++count) positions[count] = 0;
        }
        else {
            replacement = cg_battle_target_retarget(context, actor, 19);
            if (replacement == -2) return -1;
            if (replacement >= 0 && (retarget & 1) != 0)
                return expand_cross(context, replacement + 20, positions);
        }
    }
    else if (target >= 40 && target <= 42) {
        first = target == 41 ? 10 : 0;
        last = target == 40 ? 10 : 20;
        for (position = first; position < last; ++position) {
            if (cg_battle_roster_alive(context->roster, position, context->characters)) positions[count++] = position;
        }
    }
    else {
        positions[0] = target;
        positions[1] = -1;
        return target == -1 ? 0 : 1;
    }
    positions[count] = -1;
    return count;
}

static int revive_present(const cg_battle_target_context *context, int position)
{
    cg_battle_character_view view;

    return character(context, position, &view) >= 0 && view.state != 0 && view.state != 5;
}

static int revive_cross(const cg_battle_target_context *context, int target, int *positions)
{
    int side = target >= 30;
    int index = target - (side ? 30 : 20);
    int count = 0;
    int position;
    int i;

    if (index < 0 || index >= 10) return -1;
    for (i = 0; i < 4; ++i) {
        if (cross[index][i] < 0) continue;
        position = cross[index][i] + side * 10;
        if (revive_present(context, position)) positions[count++] = position;
    }
    positions[count] = -1;
    return count;
}

int cg_battle_target_revive(const cg_battle_target_context *context, int actor, int target, int positions[41])
{
    int count = 0;
    int replacement;
    int first;
    int last;
    int position;

    if (!valid(context) || positions == NULL) return -1;
    if ((uint32_t)target < 20u) {
        positions[0] = revive_present(context, target) ? target : -1;
        positions[1] = -1;
        return positions[0] == -1 ? 0 : 1;
    }
    if (target >= 20 && target < 40) {
        count = revive_cross(context, target, positions);
        if (count != 0) return count;
        replacement = cg_battle_target_retarget(context, actor, target - 20);
        if (replacement == -2) return -1;
        if (replacement >= 0) return revive_cross(context, replacement + 20, positions);
        /* Target 19 reads the four zero entries immediately before the native cross table. */
        if (revive_present(context, 0)) {
            for (count = 0; count < 4; ++count) positions[count] = 0;
        }
        positions[count] = -1;
        return count;
    }
    if (target == 40 || target == 41) {
        first = target == 40 ? 0 : 10;
        last = first + 10;
        for (position = first; position < last; ++position) {
            if (revive_present(context, position)) positions[count++] = position;
        }
        positions[count] = -1;
        return count;
    }
    if (target == 42) {
        for (position = 0; position < 20; ++position) {
            if (revive_present(context, position)) positions[count++] = position;
            ++count;
        }
        positions[20] = -1;
        for (count = 0; count < 20 && positions[count] != -1; ++count) {}
        return count;
    }
    positions[0] = target;
    positions[1] = -1;
    return target == -1 ? 0 : 1;
}

static const int magic_order[10] = {3, 1, 0, 2, 4, 8, 6, 5, 7, 9};

static int magic_row(const cg_battle_target_context *context, int actor, int target, int positions[21])
{
    cg_battle_character_view view;
    int base = target < 10 ? 0 : 10;
    int index = target % 10;
    int first = index >= 5 && index <= 9 ? 5 : 0;
    int own = actor % 10 + (actor < 10 ? 0 : 10);
    int forward;
    int count = 0;
    int position;
    int i;

    for (i = 0; i < 21; ++i) positions[i] = -1;
    if (actor >= 10 && actor <= 14) forward = target < 16 && actor < target;
    else if (actor >= 15 && actor <= 19 && target >= 10 && target <= 14) forward = 1;
    else forward = actor < target;
    for (i = 0; i < 5; ++i) {
        position = base + magic_order[first + (forward ? i : 4 - i)];
        if (character(context, position, &view) < 0 || (view.flags & 1u) != 0) continue;
        if (position == own) return -1;
        positions[count++] = position;
    }
    return count;
}

int cg_battle_target_magic(const cg_battle_target_context *context, int actor, int target,
                            int positions[21])
{
    cg_battle_character_view view;
    cg_battle_actor_state state;
    int count;
    int number;
    int base;
    int replacement;
    int position;
    int i;

    if (!valid(context) || positions == NULL) return -1;
    for (i = 0; i < 21; ++i) positions[i] = -1;
    number = character(context, actor, &view);
    if (number < 0 || cg_battle_actor_read(context->actors, number, &state) != 1) return -1;
    if (state.action[0] == 4002) {
        base = state.side == 0 ? 10 : 0;
        count = 0;
        for (i = 0; i < 10; ++i) {
            position = base + magic_order[i];
            if (character(context, position, &view) >= 0 && (view.flags & 1u) == 0)
                positions[count++] = position;
        }
        return count;
    }
    count = magic_row(context, actor, target, positions);
    if (count > 0) return count;
    for (i = 0; i < 21; ++i) positions[i] = -1;
    replacement = cg_battle_target_retarget(context, actor, actor < 10 ? 10 : 0);
    if (replacement == -2) return -1;
    /* Native expands the fallback row even when retargeting returns -1. */
    count = magic_row(context, actor, replacement, positions);
    if (count >= 0) return count;
    for (i = 0; i < 21; ++i) positions[i] = -1;
    return 0;
}
