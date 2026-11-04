#include "battle_position.h"

int cg_battle_position_random_plan(int caster_position, int battle_type, const int positions[21],
                                     const cg_battle_position_context *context, cg_battle_random_position_plan *result)
{
    cg_battle_character_view view;
    cg_battle_character_view occupant;
    int caster;
    int caster_slot;
    int number;
    int slot;
    int paired;
    int i;

    if (context == NULL || context->roster == NULL || context->characters == NULL || positions == NULL ||
        result == NULL || caster_position < 0 || caster_position >= 20) return -1;
    for (i = 0; i < 10; ++i) result->positions[i] = result->caster_positions[i] = -1;
    caster = cg_battle_roster_character(context->roster, caster_position, context->characters);
    if (cg_battle_character_read(context->characters, caster, &view) != 1) return 0;
    caster_slot = cg_battle_roster_slot(context->roster, caster, context->characters);
    for (i = 0; i < 20 && positions[i] != -1; ++i) {
        number = cg_battle_roster_character(context->roster, positions[i], context->characters);
        if (cg_battle_character_read(context->characters, number, &view) != 1 ||
            (view.flags & 1u) != 0 || (view.kind == 3 &&
            cg_battle_character_read(context->characters, view.rider, &occupant) != 1)) continue;
        slot = cg_battle_roster_slot(context->roster, number, context->characters);
        if (slot < 0 || slot >= 10 || cg_battle_character_read(context->characters,
                context->roster->entries[positions[i] >= 10][slot].character, &occupant) != 1) continue;
        if (view.kind == 1 && slot == caster_slot - 5) {
            result->positions[slot] = result->caster_positions[slot] = caster_position;
            continue;
        }
        paired = slot < 5 ? slot + 5 : slot - 5;
        if (battle_type != 2 && occupant.kind == 2 && result->positions[paired] != -1) continue;
        result->positions[slot] = positions[i];
    }
    return 1;
}

static int swap_position(int position, int silent, int random_effect,
                            const cg_battle_position_context *context, int *output_position)
{
    cg_battle_character_view actor;
    cg_battle_character_view owner;
    cg_battle_character_view view;
    cg_battle_entry *source = NULL;
    cg_battle_entry *destination = NULL;
    cg_battle_entry *entry;
    cg_battle_turn_action *first = NULL;
    cg_battle_turn_action *second = NULL;
    cg_battle_turn_action *other = NULL;
    cg_battle_turn_action *action;
    int number;
    int delta;
    int side;
    int slot;
    int64_t absolute;
    int source_side = 0;
    int from;
    int to;
    int32_t value;
    int32_t row;
    size_t i;

    if (context == NULL || context->roster == NULL || context->characters == NULL ||
        context->position_values == NULL || context->message == NULL || position < 0 || position >= 20 ||
        (!silent && (context->order == NULL || context->order->count > 42 || context->output == NULL))) return 0;
    number = cg_battle_roster_character(context->roster, position, context->characters);
    if (cg_battle_character_read(context->characters, number, &actor) != 1) return 0;
    if (actor.kind == 3 && cg_battle_character_read(context->characters, actor.rider, &owner) != 1) {
        if (!random_effect && cg_battle_character_read(context->characters, actor.owner, &owner) != 1) return 0;
        number = actor.owner;
        position += position < 5 || (position >= 10 && position < 15) ? 5 : -5;
    }
    delta = position < 5 || (position >= 10 && position < 15) ? 5 : -5;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            entry = &context->roster->entries[side][slot];
            if (cg_battle_character_read(context->characters, entry->character, &view) != 1) continue;
            absolute = (int64_t)entry->fields[0] + (int64_t)entry->fields[1] * 10;
            if (absolute == position) {
                source = entry;
                source_side = side;
            }
            if (absolute == position + delta) destination = entry;
        }
    }
    if (source == NULL || source->fields[0] < 0 || source->fields[0] > 9) return 0;
    if (destination != NULL && (destination->fields[0] < 0 || destination->fields[0] > 9)) return 0;
    from = (random_effect ? 0 : source_side * 10) + source->fields[0];
    to = destination == NULL ? from + delta : (random_effect ? 0 : source_side * 10) + destination->fields[0];
    if (to < 0 || to >= 20) return 0;
    if (!silent) {
        for (i = 0; i < context->order->count; ++i) {
            action = context->order->actions + i;
            absolute = (int64_t)action->side * 10 + action->position;
            if (absolute == position) {
                if (first == NULL) first = action;
                else second = action;
            }
            if (absolute == position + delta) other = action;
        }
        if (first == NULL) return 0;
        if (other != NULL) {
            value = other->position;
            other->position = first->position;
            first->position = value;
            value = other->row_changed;
            other->row_changed = first->row_changed;
            first->row_changed = value;
        }
        else if (second != NULL) {
            first->position = position + delta - first->side * 10;
            second->position = first->position;
        }
        else {
            first->position += delta;
            first->row_changed = first->row_changed == 0;
        }
    }
    row = source->fields[4];
    if (destination == NULL) {
        context->position_values[to] = context->position_values[from];
        source->fields[0] += delta;
        source->fields[4] = row == 0;
    }
    else {
        value = context->position_values[to];
        context->position_values[to] = context->position_values[from];
        context->position_values[from] = value;
        value = source->fields[0];
        source->fields[0] = destination->fields[0];
        destination->fields[0] = value;
        source->fields[4] = destination->fields[4];
        destination->fields[4] = row;
    }
    context->message(context->context, number);
    if (!silent && !random_effect && cg_battle_output_append(context->output, "POS|%X|", (unsigned)position) < 0)
        return 0;
    if (output_position != NULL) *output_position = position;
    return 1;
}

int cg_battle_position_swap(int position, int silent, const cg_battle_position_context *context)
{
    return swap_position(position, silent, 0, context, NULL);
}

int cg_battle_position_random_swap(int position, const cg_battle_position_context *context, int *output_position)
{
    if (output_position == NULL) return 0;
    return swap_position(position, 0, 1, context, output_position);
}
