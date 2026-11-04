#include "battle_ai.h"
#include "battle_enemy.h"
#include "battle_output.h"

#include <limits.h>
#include <string.h>

static cg_battle_entry *enemy_effects_entry(const cg_battle_ai_context *context, int number,
                                            const cg_battle_actor_state *state)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(context->characters->context, number);
    int slot;

    if (enemy == NULL || enemy->work_820 == NULL || state->battle != context->battle->number ||
        state->side < 0 || state->side > 1) return NULL;
    for (slot = 0; slot < 11; ++slot) {
        if (enemy->work_820 == &context->battle->roster.entries[state->side][slot]) return enemy->work_820;
    }
    enemy->work_820 = NULL;
    return NULL;
}

int cg_battle_ai_read_actor(int number, const cg_battle_ai_context *context, cg_battle_ai_actor *out)
{
    static const int styles[6] = {1, 2, 4, 3, 6, 5};
    cg_battle_ai_actor pending = {0};
    cg_character_runtime *owner;
    const cg_character_pet_slot *pet;
    const cg_character_inventory_entry *item;
    const char *name;
    int types[2] = {-1, -1};
    int index;
    int i;

    if (context == NULL || context->characters == NULL || context->type_mask == NULL || out == NULL) return 0;
    pending.talk_id = pending.previous_rule = pending.ai_id = -1;
    owner = cg_character_pool_get(context->characters->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (!owner->status_valid) return 0;
        pending.self.hp = owner->state.integers[9];
        pending.self.fp = owner->state.integers[10];
        pending.self.maximum_hp = owner->status.values[0];
        pending.self.maximum_fp = owner->status.values[1];
        pending.image = owner->state.integers[1];
        for (i = 0; i < 2; ++i) {
            item = cg_character_pool_inventory_item(context->characters->characters, number, 0, 2 + i);
            if (item != NULL && item->runtime_enabled == 1) types[i] = item->item.fields[3];
        }
        if ((uint32_t)types[0] < 7u) pending.weapon_type = types[0];
        else if ((uint32_t)types[1] < 7u) pending.weapon_type = types[1];
        else if ((context->type_mask(context->context, types[0]) & 0xffu) != 0) pending.weapon_type = types[0];
        else if ((context->type_mask(context->context, types[1]) & 0xffu) != 0) pending.weapon_type = types[1];
        else pending.weapon_type = -1;
        name = owner->state.name;
    }
    else {
        pet = cg_character_pool_pet_by_number(context->characters->characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) {
            *out = pending;
            return context->other == NULL ? 0 : context->other(context->context, number, out);
        }
        if (!pet->status_valid || context->bases == NULL ||
            (context->bases->count != 0 && context->bases->entries == NULL)) return 0;
        pending.self.hp = pet->pet.fields[9];
        pending.self.fp = pet->pet.fields[10];
        pending.self.maximum_hp = pet->status.values[0];
        pending.self.maximum_fp = pet->status.values[1];
        pending.image = pet->pet.fields[1];
        index = cg_enemy_base_find_index(context->bases, pet->pet.fields[69]);
        if (index >= 0) {
            int style = context->bases->entries[index].style;

            if ((uint32_t)style - 2u < 6u) pending.weapon_type = styles[style - 2];
        }
        name = pet->pet.strings[0];
    }
    pending.weapon_flags = context->type_mask(context->context, pending.weapon_type);
    memcpy(pending.name, name, 32);
    *out = pending;
    return 1;
}

int cg_battle_ai_ranged(void *context, int number)
{
    const cg_battle_ai_context *access = context;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_ai_actor actor;

    if (access == NULL || cg_battle_character_read(access->characters, number, &view) != 1 ||
        cg_battle_actor_read(access->actors, number, &state) != 1) return -1;
    if (view.kind == 1 && state.action[0] == 38 &&
        (uint32_t)state.tech[0] - UINT32_C(0x30e08) <= 10u) return 1;
    if (!cg_battle_ai_read_actor(number, access, &actor)) return -1;
    return (uint32_t)actor.weapon_type - 4u <= 2u || (actor.weapon_flags & UINT32_C(0x70)) != 0;
}

int cg_battle_ai_snapshot(int self_side, const cg_battle_ai_context *context, cg_enemy_ai_battle_state *out)
{
    cg_enemy_ai_battle_state pending = {0};
    cg_battle_character_view view;
    cg_battle_actor_state state;
    cg_battle_ai_actor actor;
    const cg_battle_entry *entry;
    const cg_battle_entry *extended;
    cg_character_runtime *owner;
    const cg_character_pet_slot *pet;
    cg_enemy_ai_member *member;
    int side;
    int slot;
    int effect_slot;
    int i;
    int64_t position;

    if (self_side < 0 || self_side > 1 || context == NULL || context->battle == NULL ||
        context->characters == NULL || context->actors == NULL || out == NULL ||
        context->characters->characters != context->actors->characters) return 0;
    pending.self_side = self_side;
    pending.round = context->battle->round;
    memcpy(pending.counters, context->battle->counters, sizeof(pending.counters));
    pending.side_markers[0] = context->battle->barriers[0].tech;
    pending.side_markers[1] = context->battle->barriers[1].tech;
    if (context->clock != NULL) pending.timestamp = *context->clock;
    else if (context->battle->phase == 2 && context->battle->last_poll != 0)
        pending.timestamp = (uint32_t)context->battle->last_poll;
    else pending.timestamp = context->timestamp;
    pending.battle_flags = context->battle->magic_flags;
    pending.block_count = context->battle->magic_duration;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            entry = &context->battle->roster.entries[side][slot];
            member = &pending.members[side][slot];
            if (cg_battle_character_read(context->characters, entry->character, &view) != 1) continue;
            if (cg_battle_actor_read(context->actors, entry->character, &state) != 1 ||
                cg_battle_ai_read_actor(entry->character, context, &actor) != 1) return 0;
            member->valid = member->active = 1;
            member->kind = view.kind;
            member->flags = view.flags;
            member->hp = actor.self.hp;
            member->maximum_hp = actor.self.maximum_hp;
            member->action = state.action[0];
            member->tech_id = state.tech[0];
            member->action_state = state.state;
            member->weapon_type = actor.weapon_type;
            member->weapon_flags = actor.weapon_flags;
            member->image = actor.image;
            position = (int64_t)entry->fields[0] + (int64_t)entry->fields[1] * 10;
            if (position < INT_MIN || position > INT_MAX) return 0;
            member->position = (int)position;
            for (i = 0; i < 6; ++i) member->status[i] = entry->fields[65 + i];
            extended = entry;
            if (view.kind == 1) {
                owner = cg_character_pool_get(context->characters->characters, entry->character);
                extended = owner == NULL ? NULL : owner->work_820;
            } else if (view.kind == 3) {
                pet = cg_character_pool_pet_by_number(context->characters->characters, entry->character);
                extended = pet == NULL ? NULL : pet->work_820;
            } else if ((view.kind == 2 || view.kind == 70) &&
                       context->characters->other == cg_battle_enemy_character_read) {
                extended = enemy_effects_entry(context, entry->character, &state);
            }
            if (extended != NULL && state.battle == context->battle->number &&
                state.side >= 0 && state.side < 2) {
                for (effect_slot = 0; effect_slot < 11; ++effect_slot) {
                    if (extended != &context->battle->roster.entries[state.side][effect_slot]) continue;
                    member->has_extended_state = 1;
                    for (i = 0; i < 6; ++i) member->extended_state[i] = extended->fields[59 + i];
                    member->extended_state[6] = extended->fields[71];
                    break;
                }
            }
        }
    }
    *out = pending;
    return 1;
}

int cg_battle_ai_talk_event(int number, int condition_side, int event, const cg_battle_ai_context *context,
                            const cg_battle_talk_context *talk)
{
    cg_battle_talk_context current;
    cg_enemy_ai_battle_state state;
    cg_battle_ai_actor source;
    cg_battle_character_view view;
    cg_battle_talk_actor actor = {0};
    int position;

    if (event < 1 || event > 25 || context == NULL || context->battle == NULL || context->characters == NULL || talk == NULL ||
        cg_battle_character_read(context->characters, number, &view) != 1) return -1;
    if (view.kind != 2 || context->battle->type == 2) return 0;
    if (cg_battle_ai_read_actor(number, context, &source) != 1) return -1;
    if (source.talk_id < 0 || (event >= 5 && (source.previous_rule == -1 ||
        (event < 25 && source.previous_rule != (event - 5) / 2)))) return 0;
    if (!cg_battle_ai_snapshot(condition_side, context, &state)) return -1;
    actor.kind = view.kind;
    actor.talk_id = source.talk_id;
    actor.previous_rule = source.previous_rule;
    actor.self = source.self;
    memcpy(actor.name, source.name, sizeof(actor.name));
    current = *talk;
    current.battle = context->battle;
    current.state = &state;
    if (event == 25 && context->battle->action_death_talk != NULL)
        current.output = context->battle->action_death_talk;
    position = cg_battle_roster_position(&context->battle->roster, number, context->characters);
    return cg_battle_talk_event(position, event, &actor, &current);
}

int cg_battle_ai_talk_encounter(int number, int condition_side, const cg_battle_ai_context *context,
                                   const cg_battle_talk_context *talk,
                                   int (*emit)(void *context, int position, const char *text, int color, int mode),
                                   void *emit_context)
{
    cg_battle_talk_context current;
    cg_enemy_ai_battle_state state;
    cg_battle_ai_actor source;
    cg_battle_character_view view;
    cg_battle_talk_actor actor = {0};
    int position;

    if (context == NULL || context->battle == NULL || context->characters == NULL || talk == NULL || emit == NULL ||
        cg_battle_character_read(context->characters, number, &view) != 1) return -1;
    if (view.kind != 2 || context->battle->type == 2) return 0;
    if (cg_battle_ai_read_actor(number, context, &source) != 1) return -1;
    if (source.talk_id < 0) return 0;
    if (!cg_battle_ai_snapshot(condition_side, context, &state)) return -1;
    actor.kind = view.kind;
    actor.talk_id = source.talk_id;
    actor.previous_rule = source.previous_rule;
    actor.self = source.self;
    memcpy(actor.name, source.name, sizeof(actor.name));
    current = *talk;
    current.battle = context->battle;
    current.state = &state;
    position = cg_battle_roster_position(&context->battle->roster, number, context->characters);
    return cg_battle_talk_encounter(position, &actor, &current, emit, emit_context);
}

static int level_average_encounter(void *context, int character, int position)
{
    const cg_battle_level_average_context *access = context;

    (void)position;
    return cg_battle_ai_talk_encounter(character, access->battle->side_markers[1], access->ai,
        access->talk, access->emit, access->context);
}

int cg_battle_ai_level_averages(const cg_battle_level_average_context *context)
{
    cg_battle_level_average_context current;

    if (context == NULL || context->battle == NULL || context->ai == NULL || context->talk == NULL ||
        context->emit == NULL || context->ai->battle != context->battle || context->ai->characters == NULL)
        return -1;
    current = *context;
    return cg_battle_runtime_level_averages(context->battle, context->ai->characters,
        context->ignore_level_one, level_average_encounter, &current);
}

int cg_battle_ai_talk_side(int event, const cg_battle_ai_context *context, const cg_battle_talk_context *talk)
{
    cg_battle_character_view view;
    int slot;
    int number;
    int status;
    int emitted = 0;

    if ((event != 1 && event != 2) || context == NULL || context->battle == NULL ||
        context->characters == NULL) return -1;
    if (context->battle->type == 2) return 0;
    for (slot = 0; slot < 10; ++slot) {
        number = context->battle->roster.entries[1][slot].character;
        if (cg_battle_character_read(context->characters, number, &view) != 1 || view.kind != 2) continue;
        status = cg_battle_ai_talk_event(number, context->battle->side_markers[1], event, context, talk);
        if (status < 0) return -1;
        if (status > 0) emitted = 1;
    }
    return emitted;
}

int cg_battle_ai_talk_death(int number, int condition_side, const cg_battle_ai_context *context,
                            const cg_battle_talk_context *talk)
{
    return cg_battle_ai_talk_event(number, condition_side, 25, context, talk);
}

static int flush_action_talk(int emitted, int (*flush)(void *), void *context)
{
    int status;

    if (emitted <= 0) return emitted;
    status = flush(context);
    if (status == CG_BATTLE_OUTPUT_TRANSCRIPT_FULL) return status;
    return status == 1 ? emitted : -1;
}

int cg_battle_ai_talk_before_action(int number, int condition_side, const cg_battle_ai_context *context,
                                    const cg_battle_talk_context *talk,
                                    int (*flush)(void *context), void *flush_context)
{
    cg_battle_ai_actor actor;
    cg_battle_character_view view;
    int emitted;
    int status;

    if (context == NULL || context->battle == NULL || context->characters == NULL || flush == NULL ||
        cg_battle_character_read(context->characters, number, &view) != 1) return -1;
    if (view.kind != 2 || context->battle->type == 2) return 0;
    status = cg_battle_ai_talk_event(number, condition_side, 3, context, talk);
    status = flush_action_talk(status, flush, flush_context);
    if (status < 0) return status;
    emitted = status;
    if (cg_battle_ai_read_actor(number, context, &actor) != 1) return -1;
    if (actor.previous_rule < 0 || actor.previous_rule > 9) return emitted;
    status = cg_battle_ai_talk_event(number, condition_side, actor.previous_rule * 2 + 5, context, talk);
    status = flush_action_talk(status, flush, flush_context);
    if (status < 0) return status;
    return emitted || status;
}

int cg_battle_ai_talk_after_action(int number, int condition_side, const cg_battle_ai_context *context,
                                    const cg_battle_talk_context *talk,
                                    int (*flush)(void *context), void *flush_context)
{
    cg_battle_ai_actor actor;
    cg_battle_character_view view;
    int emitted;
    int status;

    if (context == NULL || context->battle == NULL || context->characters == NULL || flush == NULL ||
        cg_battle_character_read(context->characters, number, &view) != 1) return -1;
    if (view.kind != 2 || context->battle->type == 2) return 0;
    emitted = cg_battle_ai_talk_event(number, condition_side, 4, context, talk);
    if (emitted < 0 || cg_battle_ai_read_actor(number, context, &actor) != 1) return -1;
    if (actor.previous_rule < 0 || actor.previous_rule > 9) return emitted;
    status = cg_battle_ai_talk_event(number, condition_side, actor.previous_rule * 2 + 6, context, talk);
    status = flush_action_talk(status, flush, flush_context);
    if (status < 0) return status;
    return emitted || status;
}

static void convert_enemy_target(const cg_tech_table *techs, cg_enemy_ai_command *command)
{
    int index = cg_tech_find_index(techs, command->tech_id);
    uint32_t flags;
    uint32_t target;

    if (index >= 0) {
        flags = (uint32_t)techs->entries[index].fields[5];
        if ((flags & UINT32_C(0x40)) == 0) {
            if (flags & UINT32_C(0x80)) {
                target = (uint32_t)command->target + 20u;
                command->target = target <= INT_MAX ? (int)target : -1 - (int)(UINT32_MAX - target);
            }
            else if (flags & UINT32_C(0x100)) command->target = (command->target > 9) + 40;
        }
    }
}

static int choose_enemy(int number, const cg_enemy_ai_table *tactics,
                                const cg_tech_table *techs, const cg_skill_table *skills,
                                cg_enemy_ai_random random, void *random_context,
                                const cg_battle_ai_context *context, cg_enemy_ai_command *command, int *raw_target)
{
    cg_battle_ai_actor actor;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_enemy_ai_battle_state battle;
    const cg_battle_entry *entry = NULL;
    cg_battle_effects effects;
    int position;
    int slot;
    int index;
    int selected;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->actors == NULL ||
        tactics == NULL || techs == NULL || skills == NULL || random == NULL || command == NULL ||
        (tactics->count != 0 && tactics->entries == NULL) ||
        (techs->count != 0 && techs->entries == NULL) || (skills->count != 0 && skills->entries == NULL) ||
        cg_battle_character_read(context->characters, number, &view) != 1 ||
        cg_battle_actor_read(context->actors, number, &state) != 1 ||
        cg_battle_ai_read_actor(number, context, &actor) != 1) return -2;
    if (view.kind == 1 || view.kind == 3) return -1;
    position = cg_battle_roster_position(&context->battle->roster, number, context->characters);
    context->battle->side_markers[1] = position == 50;
    index = cg_enemy_ai_find_index(tactics, actor.ai_id);
    if (index < 0) return -1;
    if (!cg_battle_ai_snapshot(position == 50, context, &battle)) return -2;
    slot = cg_battle_roster_slot(&context->battle->roster, number, context->characters);
    if (state.side >= 0 && state.side < 2) {
        if (slot == 50 + state.side) slot = 10;
        if (slot >= 0 && slot < 11) entry = &context->battle->roster.entries[state.side][slot];
    }
    if ((view.kind == 2 || view.kind == 70) && context->characters->other == cg_battle_enemy_character_read)
        entry = enemy_effects_entry(context, number, &state);
    selected = cg_enemy_ai_choose(tactics->entries + index, &actor.self, &battle, position,
                                    entry == NULL ? 0 : entry->fields[70], techs, skills,
                                    random, random_context, command);
    if (selected < -1) return -2;
    if (actor.previous_rule == -1 && selected != -1 &&
        (context->rule_selected == NULL || context->rule_selected(context->context, number, selected) != 1)) return -2;
    if (raw_target != NULL) *raw_target = command->target;
    if (entry != NULL) {
        cg_battle_entry_effects(entry, &effects);
        if (!cg_battle_effects_can_act(&effects)) command->action = 0;
    }
    if (selected < 0) return selected;
    convert_enemy_target(techs, command);
    return selected;
}

int cg_battle_ai_choose_enemy(int number, const cg_enemy_ai_table *tactics,
                                const cg_tech_table *techs, const cg_skill_table *skills,
                                cg_enemy_ai_random random, void *random_context,
                                const cg_battle_ai_context *context, cg_enemy_ai_command *command)
{
    return choose_enemy(number, tactics, techs, skills, random, random_context, context, command, NULL);
}

int cg_battle_ai_guardian_command(int position, const cg_battle_enemy_command_context *context)
{
    const cg_battle_ai_context *access;
    cg_battle_character_view view;
    cg_battle_actor_state state;
    cg_enemy_ai_command command = {0};
    int number;
    int selected;

    if (context == NULL || (position != 50 && position != 51) || context->actors.battle == NULL ||
        context->actors.characters == NULL || context->actors.actors == NULL ||
        context->actors.rule_selected == NULL || context->tactics == NULL ||
        (context->tactics->count != 0 && context->tactics->entries == NULL)) return -1;
    access = &context->actors;
    number = cg_battle_roster_character(&access->battle->roster, position, access->characters);
    if (cg_battle_character_read(access->characters, number, &view) != 1 || view.kind != 70 ||
        access->rule_selected(access->context, number, -1) != 1 ||
        cg_battle_actor_read(access->actors, number, &state) != 1) return -1;
    selected = cg_battle_ai_choose_enemy(number, context->tactics, context->techs, context->skills,
                                           context->random, context->random_context, access, &command);
    if (selected < -1) return -1;
    state.state = 3;
    if (selected == -1) {
        state.action[0] = 0;
        state.target[0] = state.tech[0] = -1;
    } else {
        state.action[0] = command.action;
        state.target[0] = command.target;
        state.tech[0] = command.tech_id;
        state.action[1] = state.target[1] = state.tech[1] = -1;
    }
    return cg_battle_actor_write(access->actors, number, &state) == 1 ? 1 : -1;
}

int cg_battle_ai_enemy_commands(int position, const cg_battle_enemy_command_context *context)
{
    const cg_battle_ai_context *access;
    cg_battle_character_view view;
    cg_battle_actor_state state;
    cg_battle_ai_actor actor;
    cg_enemy_ai_command command;
    int number;
    int slot;
    int selected = 0;
    int raw_action = 0;
    int raw_target = 0;
    int raw_tech = 0;
    int has_tactics;

    if (context == NULL || context->actors.battle == NULL || context->actors.characters == NULL ||
        context->actors.actors == NULL || context->actors.rule_selected == NULL || context->tactics == NULL ||
        context->techs == NULL || context->skills == NULL || context->random == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        (context->tactics->count != 0 && context->tactics->entries == NULL)) return -1;
    access = &context->actors;
    if (access->battle->side_kind[1] != 1) return 1;
    for (slot = 0; slot < 10; ++slot) {
        number = access->battle->roster.entries[1][slot].character;
        if (cg_battle_character_read(access->characters, number, &view) != 1 || view.kind == 1 || view.kind == 3) continue;
        if (access->rule_selected(access->context, number, -1) != 1) return -1;
        if (position > 0 && cg_battle_roster_position(&access->battle->roster, number, access->characters) != position) continue;
        if (cg_battle_actor_read(access->actors, number, &state) != 1) return -1;
        if (access->battle->side_flags[1] & UINT32_C(1)) {
            state.action[0] = 0;
            state.tech[0] = -1;
            state.state = 3;
            if (cg_battle_actor_write(access->actors, number, &state) != 1) return -1;
            continue;
        }
        if (cg_battle_ai_read_actor(number, access, &actor) != 1) return -1;
        command.action = raw_action;
        command.target = raw_target;
        command.tech_id = raw_tech;
        has_tactics = cg_enemy_ai_find_index(context->tactics, actor.ai_id) >= 0;
        if (has_tactics) {
            selected = choose_enemy(number, context->tactics, context->techs, context->skills,
                                    context->random, context->random_context, access, &command, &raw_target);
            if (selected < -1) return -1;
            raw_action = command.action;
            raw_tech = command.tech_id;
        } else if (selected >= 0) convert_enemy_target(context->techs, &command);
        state.state = 3;
        state.action[0] = selected == -1 ? 0 : command.action;
        state.target[0] = selected == -1 ? -1 : command.target;
        state.tech[0] = selected == -1 ? -1 : command.tech_id;
        if (cg_battle_actor_write(access->actors, number, &state) != 1) return -1;
        if (selected == -1 || position == 1 || actor.two_actions != 1) continue;
        command.target = raw_target;
        selected = choose_enemy(number, context->tactics, context->techs, context->skills,
                                context->random, context->random_context, access, &command, &raw_target);
        if (selected < -1) return -1;
        raw_action = command.action;
        raw_tech = command.tech_id;
        if (selected == -1) continue;
        state.action[1] = command.action;
        state.target[1] = command.target;
        state.tech[1] = command.tech_id;
        if (cg_battle_actor_write(access->actors, number, &state) != 1) return -1;
    }
    return 1;
}
