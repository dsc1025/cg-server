#include "battle_magic_execution.h"
#include "localized_messages.h"

#include <limits.h>
#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int death_context_matches(const cg_battle_magic_calculation_context *context,
                                    const cg_battle_death_resolution_context *death)
{
    const cg_battle_death_context *actors;

    if (context == NULL || context->start == NULL || context->start->targets == NULL ||
        death == NULL || death->settlement == NULL || death->settlement->death == NULL) return 0;
    actors = death->settlement->death;
    return actors->battle == context->start->battle && actors->characters == context->start->targets->characters &&
            actors->skills == context->start->skills && death->settlement->enemies == context->enemies;
}

static cg_battle_entry *magic_effects_entry(int number, const cg_battle_magic_start_context *context,
                                            int side, cg_battle_entry *roster_entry)
{
    cg_character_pool *pool = context->skills->actors->characters;
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;
    cg_battle_entry **cached;
    int battle;
    int slot;

    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->work_6a0 != side) return NULL;
        cached = &owner->work_820;
        battle = owner->work_69c;
    } else {
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet != NULL && pet->pet.fields[0] == 3) {
            if (pet->work_6a0 != side) return NULL;
            cached = &pet->work_820;
            battle = pet->work_69c;
        } else if (context->targets->characters->other == cg_battle_enemy_character_read) {
            cg_battle_enemy *enemy = cg_battle_enemy_get(context->targets->characters->context, number);

            if (enemy == NULL || (enemy->state.integers[0] != 2 && enemy->state.integers[0] != 70))
                return roster_entry;
            if (enemy->actor.side != side) return NULL;
            cached = &enemy->work_820;
            battle = enemy->actor.battle;
        } else return roster_entry;
    }
    if (*cached == NULL || battle != context->battle->number) return NULL;
    for (slot = 0; slot < 11; ++slot) {
        if (*cached == &context->battle->roster.entries[side][slot]) return *cached;
    }
    *cached = NULL;
    return NULL;
}

static int32_t *magic_effect_parameter(int number, const cg_battle_magic_start_context *context)
{
    cg_battle_actor_state actor;
    cg_battle_entry *entry;
    cg_battle_entry *cached;
    int slot;

    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 ||
        actor.side < 0 || actor.side > 1) return NULL;
    slot = cg_battle_roster_slot(context->targets->roster, number, context->targets->characters);
    if (slot < 0 || slot >= 10) return NULL;
    entry = &context->battle->roster.entries[actor.side][slot];
    cached = magic_effects_entry(number, context, actor.side, entry);
    return cached == NULL || cached == entry ? NULL : &entry->fields[7];
}

static int effects(int number, const cg_battle_magic_start_context *context,
                    cg_battle_effects *out, const cg_battle_effects **selected)
{
    cg_battle_actor_state actor;
    cg_battle_entry *entry;
    int slot;

    *selected = NULL;
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1) return 0;
    slot = cg_battle_roster_slot(context->targets->roster, number, context->targets->characters);
    if (actor.side < 0 || actor.side > 1) return 1;
    if (slot == 50 + actor.side) slot = 10;
    if (slot < 0 || slot > 10) return 1;
    entry = magic_effects_entry(number, context, actor.side, &context->battle->roster.entries[actor.side][slot]);
    if (entry == NULL) return 1;
    cg_battle_entry_effects(entry, out);
    *selected = out;
    return 1;
}

int cg_battle_magic_attack_reflection_count(const int positions[21],
                                              const cg_battle_magic_start_context *context, int *count)
{
    cg_battle_character_view view;
    cg_battle_effects values;
    const cg_battle_effects *selected;
    int number;
    int i;

    if (positions == NULL || context == NULL || context->battle == NULL || context->targets == NULL ||
        context->targets->characters == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->targets->roster != &context->battle->roster ||
        context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters || count == NULL) return -1;
    *count = 0;
    for (i = 0; i < 21; ++i) {
        if (positions[i] == -1) return 1;
        number = cg_battle_roster_character(context->targets->roster, positions[i], context->targets->characters);
        if (cg_battle_character_read(context->targets->characters, number, &view) != 1 || view.type_state == 2) continue;
        if (!effects(number, context, &values, &selected)) return -1;
        if (selected != NULL && selected->magic_reflect > 0 && ++*count == 2) return 1;
    }
    return -1;
}

int cg_battle_magic_attack_start(int position, int target, const cg_battle_magic_start_context *context,
                                    cg_battle_magic_start_result *result, int *reflection_count)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    const char *name;
    char copied[33];
    int32_t cost = 0;
    int count;
    int number;
    int i;

    if (context == NULL || context->battle == NULL || context->targets == NULL ||
        context->targets->characters == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->output == NULL || result == NULL || reflection_count == NULL ||
        context->targets->roster != &context->battle->roster ||
        context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters) return -1;
    result->caster = -1;
    result->target_count = 0;
    *reflection_count = 0;
    for (i = 0; i < 21; ++i) result->positions[i] = -1;
    number = cg_battle_roster_character(context->targets->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1 ||
        (state.action[0] != 46 && state.action[0] != 47 && state.action[0] != 9)) return 0;
    result->caster = number;
    count = cg_battle_target_select(context->targets, position, target, 1, result->positions);
    if (count < 0) return -1;
    result->target_count = count;
    if (state.action[0] == 9) {
        state.tech[0] = 0x76c;
        if (cg_battle_actor_write(context->skills->actors, number, &state) != 1) return -1;
    } else {
        if (count == 0) return 0;
        if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    }
    if (cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)state.tech[0], (unsigned)cost, (unsigned)context->animation, (unsigned)position) < 0) return -1;
    owner = cg_character_pool_get(context->skills->actors->characters, number);
    if (state.action[0] != 9) {
        if ((context->battle->magic_flags & UINT32_C(0x10)) != 0 && context->battle->magic_duration > 0) {
            name = context->caster_name;
            if (owner != NULL) {
                memcpy(copied, owner->state.name, 32);
                copied[32] = '\0';
                name = copied;
            }
            else {
                pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
                if (pet != NULL) {
                    memcpy(copied, pet->pet.strings[0], 32);
                    copied[32] = '\0';
                    name = copied;
                }
            }
            if (name == NULL) return -1;
            if (cg_battle_output_append_text(context->output, "FF|") < 0 ||
                cg_battle_output_append_text(context->output, "CHT|14|4|3|0|") < 0 ||
                cg_battle_output_append(context->output, context->blocked_format == NULL ?
                    cg_localized_message_get(NULL, 740) : context->blocked_format, name) < 0) return -1;
            return 0;
        }
        if (state.action[0] == 46 && owner != NULL && owner->state.integers[0] == 1 &&
            owner->state.integers[52] == 70 &&
            cg_battle_skill_magic_fame(context->battle, position, result->positions[0],
                                        context->targets->characters, context->fame) != 1) return -1;
    }
    return cg_battle_magic_attack_reflection_count(result->positions, context, reflection_count);
}

static int read_actor(int number, const cg_battle_magic_parameters *parameters,
                        const cg_battle_effects *effects, const cg_battle_magic_calculation_context *context,
                        cg_battle_magic_actor *actor)
{
    const cg_battle_magic_start_context *start = context->start;
    cg_character_pool *pool = start->skills->actors->characters;
    const cg_battle_entry *cached = NULL;
    cg_battle_actor_state state;

    if (cg_battle_magic_character_read(pool, number, parameters, effects, actor)) {
        if (cg_battle_actor_read(start->skills->actors, number, &state) != 1) return 0;
        if (state.battle == start->battle->number && state.side >= 0 && state.side < 2)
            cached = magic_effects_entry(number, start, state.side, NULL);
        actor->elements.reverse = cached == NULL ? 0 : cached->fields[72];
        return 1;
    }
    return cg_battle_enemy_magic_read(context->enemies, number, parameters, effects, actor);
}

int cg_battle_magic_attack_calculate_target(int position, const cg_battle_magic_start_result *started,
                                              int32_t base, const cg_battle_magic_calculation_context *actors,
                                              const cg_battle_magic_attack_calculation_context *formula,
                                              cg_battle_magic_target_result *result)
{
    cg_battle_magic_parameters parameters = {0};
    cg_battle_magic_attack_calculation_context calculation;
    cg_battle_magic_target_result pending;
    cg_battle_magic_actor caster;
    cg_battle_magic_actor target;
    cg_battle_effects caster_effects;
    cg_battle_effects target_effects;
    const cg_battle_effects *caster_selected;
    const cg_battle_effects *target_selected;
    cg_battle_character_view view;
    cg_battle_actor_state state;
    cg_battle_strike_actor tribe_source = {0};
    cg_battle_strike_actor tribe_target = {0};
    cg_battle_ai_actor weapon;
    const cg_battle_magic_start_context *start;
    const cg_battle_entry *entry;
    int32_t percent;
    double adjusted;
    int target_position;
    int slot;
    int index;

    if (actors == NULL || actors->start == NULL || actors->tribes == NULL || actors->position_values == NULL || formula == NULL ||
        formula->calculation == NULL || started == NULL || result == NULL) return -1;
    start = actors->start;
    if (start->battle == NULL || start->targets == NULL || start->targets->characters == NULL ||
        start->skills == NULL || start->skills->actors == NULL || start->skills->techs == NULL ||
        (start->skills->techs->count != 0 && start->skills->techs->entries == NULL) ||
        formula->battle != start->battle || formula->skills != start->skills ||
        formula->calculation != actors->calculation || start->targets->roster != &start->battle->roster ||
        start->targets->actors != start->skills->actors ||
        start->targets->characters->characters != start->skills->actors->characters ||
        actors->tribes->characters != start->skills->actors->characters) return -1;
    pending.caster = started->caster;
    pending.position = position;
    pending.target = cg_battle_roster_character(start->targets->roster, position, start->targets->characters);
    if (cg_battle_character_read(start->targets->characters, pending.target, &view) != 1) return 0;
    if (cg_battle_actor_read(start->skills->actors, started->caster, &state) != 1 ||
        (state.action[0] != 46 && state.action[0] != 47 && state.action[0] != 9) ||
        !effects(started->caster, start, &caster_effects, &caster_selected) ||
        !effects(pending.target, start, &target_effects, &target_selected) ||
        !read_actor(started->caster, &parameters, caster_selected, actors, &caster) ||
        !read_actor(pending.target, &parameters, target_selected, actors, &target)) return -1;
    calculation = *formula;
    calculation.tech = state.tech[0];
    calculation.grade = 0;
    index = cg_tech_find_index(start->skills->techs, state.tech[0]);
    if (index >= 0) calculation.grade = start->skills->techs->entries[index].fields[3];
    tribe_source.number = caster.number;
    tribe_source.damage.kind = caster.kind;
    tribe_source.damage.tribe = caster.tribe;
    tribe_source.effective_tribe = caster.effective_tribe;
    tribe_target.number = target.number;
    tribe_target.damage.kind = target.kind;
    tribe_target.damage.tribe = target.tribe;
    tribe_target.effective_tribe = target.effective_tribe;
    if (!cg_battle_strike_tribe_rate((void *)actors->tribes, &tribe_source, &tribe_target,
                                    &calculation.tribe_rate)) return -1;
    calculation.critical_rate = 0;
    if (calculation.calculation->critical_enabled) {
        if (caster.kind == 1) {
            if (actors->ai == NULL || actors->weapon == NULL || actors->ai->battle != start->battle ||
                actors->ai->characters != start->targets->characters || actors->ai->actors != start->skills->actors ||
                cg_battle_ai_read_actor(started->caster, actors->ai, &weapon) != 1) return -1;
            calculation.critical_rate = cg_battle_magic_critical_rate(&caster, weapon.weapon_type, weapon.weapon_flags,
                                            actors->weapon->weapon_class, actors->weapon->class_flags);
        }
        else calculation.critical_rate = cg_battle_magic_critical_rate(&caster, 0, 0, 0, 0);
    }
    if (!cg_battle_magic_attack_calculate(&caster, &target, base, &calculation, &pending.damage)) return -1;
    target_position = cg_battle_roster_position(start->targets->roster, pending.target, start->targets->characters);
    if (target_position >= 0 && target_position < 20)
        actors->position_values[target_position] = signed_value((uint32_t)actors->position_values[target_position] + 1u);
    if (state.side < 0 || state.side > 1) return -1;
    for (slot = 0; slot < 10; ++slot) {
        entry = &start->battle->roster.entries[state.side][slot];
        if (entry->character != pending.caster || entry->fields[53] == 0) continue;
        percent = signed_value((uint32_t)entry->fields[52] + 100u);
        adjusted = ((double)percent * (double)pending.damage.damage) / 100.0;
        if (adjusted >= 2147483646.0) pending.damage.damage = INT32_MAX - 1;
        else pending.damage.damage = adjusted >= INT32_MIN ? (int32_t)adjusted : INT32_MIN;
    }
    *result = pending;
    return 1;
}

int cg_battle_magic_calculate_target(int position, const cg_battle_magic_start_result *started,
                                        const cg_battle_magic_calculation_context *context,
                                        cg_battle_magic_target_result *result)
{
    const cg_battle_magic_start_context *start;
    cg_battle_character_view view;
    cg_battle_magic_parameters parameters;
    cg_battle_magic_actor caster;
    cg_battle_magic_actor target;
    cg_battle_effects caster_effects;
    cg_battle_effects target_effects;
    const cg_battle_effects *caster_selected;
    const cg_battle_effects *target_selected;
    cg_battle_strike_actor tribe_source = {0};
    cg_battle_strike_actor tribe_target = {0};
    cg_battle_ai_actor weapon;
    cg_battle_magic_target_result pending;
    cg_battle_magic_context calculation;
    int32_t tribe;
    int32_t critical = 0;
    int counter_position;
    int status;

    if (context == NULL || context->start == NULL || context->calculation == NULL ||
        context->tribes == NULL || context->position_values == NULL || started == NULL || result == NULL ||
        started->target_count < 1 || started->target_count > 20) return -1;
    start = context->start;
    if (start->battle == NULL || start->targets == NULL || start->targets->characters == NULL ||
        start->skills == NULL || start->skills->actors == NULL ||
        start->targets->actors != start->skills->actors || start->targets->roster != &start->battle->roster ||
        start->targets->characters->characters != start->skills->actors->characters ||
        context->tribes->characters != start->skills->actors->characters) return -1;
    pending.caster = started->caster;
    pending.position = position;
    pending.target = cg_battle_roster_character(start->targets->roster, position, start->targets->characters);
    if (cg_battle_character_read(start->targets->characters, pending.target, &view) != 1) return 0;
    counter_position = cg_battle_roster_position(start->targets->roster, pending.target, start->targets->characters);
    if (counter_position >= 0 && counter_position < 20)
        context->position_values[counter_position] = signed_value((uint32_t)context->position_values[counter_position] + 1u);
    if (!cg_battle_magic_parameters_read(started->caster, context->maximum_level, start->skills, &parameters) ||
        !effects(started->caster, start, &caster_effects, &caster_selected) ||
        !effects(pending.target, start, &target_effects, &target_selected) ||
        !read_actor(started->caster, &parameters, caster_selected, context, &caster) ||
        !read_actor(pending.target, &parameters, target_selected, context, &target)) return -1;
    tribe_source.number = caster.number;
    tribe_source.damage.kind = caster.kind;
    tribe_source.damage.tribe = caster.tribe;
    tribe_source.effective_tribe = caster.effective_tribe;
    tribe_target.number = target.number;
    tribe_target.damage.kind = target.kind;
    tribe_target.damage.tribe = target.tribe;
    tribe_target.effective_tribe = target.effective_tribe;
    if (!cg_battle_strike_tribe_rate((void *)context->tribes, &tribe_source, &tribe_target, &tribe)) return -1;
    if (context->calculation->critical_enabled) {
        if (caster.kind == 1) {
            if (context->ai == NULL || context->weapon == NULL || context->ai->battle != start->battle ||
                context->ai->characters != start->targets->characters || context->ai->actors != start->skills->actors ||
                cg_battle_ai_read_actor(started->caster, context->ai, &weapon) != 1) return -1;
            critical = cg_battle_magic_critical_rate(&caster, weapon.weapon_type, weapon.weapon_flags,
                            context->weapon->weapon_class, context->weapon->class_flags);
        }
        else critical = cg_battle_magic_critical_rate(&caster, 0, 0, 0, 0);
    }
    calculation = *context->calculation;
    calculation.damage.field_element = signed_value(start->battle->magic_flags);
    calculation.damage.field_rate = start->battle->work_3c;
    status = cg_battle_magic_damage(&caster, &target, started->target_count, tribe, critical,
                                    &calculation, &pending.damage);
    context->calculation->attacker_rate = calculation.attacker_rate;
    context->calculation->defender_rate = calculation.defender_rate;
    if (!status) return -1;
    *result = pending;
    return 1;
}

typedef struct {
    const cg_battle_magic_calculation_context *actors;
    const cg_battle_hit_context *gates;
    int synchronized;
} application_context;

static int barrier(void *context, int attacker, int defender)
{
    application_context *access = context;

    return access->gates->barrier(access->gates->context, attacker, defender);
}

static int guard_rate(void *context, int defender, int32_t *rate)
{
    application_context *access = context;

    return access->gates->guard_rate(access->gates->context, defender, rate);
}

static void synchronize(void *context, cg_battle_hit_actor *actor)
{
    application_context *access = context;

    if (actor->kind == 1 || actor->kind == 3)
        cg_battle_hit_character_synchronize(access->actors->start->skills->actors->characters, actor);
    else cg_battle_enemy_hit_synchronize(access->actors->enemies, actor);
    access->synchronized = actor->number;
}

static int read_hit(int number, cg_battle_effects *effects,
                        const cg_battle_magic_calculation_context *context, cg_battle_hit_actor *actor)
{
    if (cg_battle_hit_character_read(context->start->skills->actors->characters, number, 0, 0, effects, actor)) return 1;
    return cg_battle_enemy_hit_read(context->enemies, number, 0, 0, effects, actor);
}

static int save_effects(int number, const cg_battle_effects *effects,
                            const cg_battle_magic_start_context *context)
{
    cg_battle_actor_state actor;
    int slot;

    if (effects == NULL) return 1;
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1) return 0;
    slot = cg_battle_roster_slot(context->targets->roster, number, context->targets->characters);
    if (slot == 50 + actor.side) slot = 10;
    if (actor.side < 0 || actor.side > 1 || slot < 0 || slot > 10) return 0;
    cg_battle_entry_set_effects(magic_effects_entry(number, context, actor.side,
        &context->battle->roster.entries[actor.side][slot]), effects);
    return 1;
}

static int save_hit(const cg_battle_hit_actor *actor, const cg_battle_magic_calculation_context *context)
{
    if (actor->kind == 1 || actor->kind == 3)
        return cg_battle_hit_character_write(context->start->skills->actors->characters, actor);
    return cg_battle_enemy_hit_write(context->enemies, actor);
}

static int effective_tribe(int number, const cg_battle_magic_calculation_context *context, int32_t *tribe)
{
    cg_character_pool *pool = context->start->skills->actors->characters;
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;

    if (owner != NULL && owner->state.integers[0] == 1) *tribe = owner->details.fields[10];
    else {
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet != NULL && pet->pet.fields[0] == 3) *tribe = pet->pet.fields[17];
        else {
            enemy = cg_battle_enemy_get(context->enemies, number);
            if (enemy == NULL) return 0;
            *tribe = enemy->details.fields[10];
        }
    }
    return 1;
}

typedef struct {
    application_context common;
    cg_battle_hit_actor *source;
    int failed;
} attack_application_context;

static void attack_synchronize(void *context, cg_battle_hit_actor *actor)
{
    attack_application_context *access = context;
    cg_character_pool *pool = access->common.actors->start->skills->actors->characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;

    if (access->source != NULL && access->source != actor) {
        owner = cg_character_pool_get(pool, access->source->number);
        pet = cg_character_pool_pet_by_number(pool, access->source->number);
        enemy = cg_battle_enemy_get(access->common.actors->enemies, access->source->number);
        if (owner != NULL && access->source->kind == 1) owner->state.integers[9] = access->source->hp;
        else if (pet != NULL && access->source->kind == 3) pet->pet.fields[9] = access->source->hp;
        else if (enemy != NULL && access->source->kind == enemy->state.integers[0])
            enemy->state.integers[9] = access->source->hp;
        else {
            access->failed = 1;
            return;
        }
    }
    synchronize(&access->common, actor);
}

static int attack_dummy(void *context, int defender, int32_t damage, int type)
{
    application_context *access = context;

    return access->gates->dummy_doll(access->gates->context, defender, damage, type);
}

int cg_battle_magic_attack_apply_target(const cg_battle_magic_target_result *calculated,
                                          const cg_battle_magic_calculation_context *context,
                                          const cg_battle_hit_context *gates, int combined_reflections,
                                          cg_battle_magic_reflections *reflections, cg_battle_magic_hit_result *result)
{
    const cg_battle_magic_start_context *start;
    cg_battle_effects caster_effects;
    cg_battle_effects target_effects;
    const cg_battle_effects *caster_selected;
    const cg_battle_effects *target_selected;
    cg_battle_hit_actor caster;
    cg_battle_hit_actor target;
    cg_battle_hit_actor *defender;
    cg_battle_hit_actor *changed;
    cg_battle_strike_actor tribe_source = {0};
    cg_battle_strike_actor tribe_target = {0};
    cg_battle_hit_context hit = {0};
    attack_application_context access = {0};
    int32_t equipment_rate;
    int position;

    if (calculated == NULL || context == NULL || context->start == NULL || gates == NULL ||
        gates->barrier == NULL || gates->guard_rate == NULL || gates->dummy_doll == NULL ||
        context->position_values == NULL || context->tribes == NULL || reflections == NULL || result == NULL) return -1;
    start = context->start;
    if (start->battle == NULL || start->targets == NULL || start->targets->characters == NULL ||
        start->skills == NULL || start->skills->actors == NULL || start->targets->actors != start->skills->actors ||
        start->targets->roster != &start->battle->roster ||
        start->targets->characters->characters != start->skills->actors->characters ||
        context->tribes->characters != start->skills->actors->characters) return -1;
    if (!effects(calculated->caster, start, &caster_effects, &caster_selected) ||
        !read_hit(calculated->caster, caster_selected == NULL ? NULL : &caster_effects, context, &caster)) return -1;
    if (calculated->caster == calculated->target) defender = &caster;
    else {
        if (!effects(calculated->target, start, &target_effects, &target_selected) ||
            !read_hit(calculated->target, target_selected == NULL ? NULL : &target_effects, context, &target)) return -1;
        defender = &target;
    }
    access.common.actors = context;
    access.common.gates = gates;
    access.common.synchronized = -1;
    access.source = caster.action == 47 ? &caster : NULL;
    hit.barrier = barrier;
    hit.guard_rate = guard_rate;
    hit.dummy_doll = attack_dummy;
    hit.synchronize = attack_synchronize;
    hit.context = &access.common;
    hit.magic_effect_parameter = magic_effect_parameter(defender->number, start);
    if (!cg_battle_magic_attack_apply(&caster, defender, calculated->position, &calculated->damage, 0,
                                        combined_reflections, reflections, &hit, result) || access.failed) return -1;
    if (access.common.synchronized != -1) {
        changed = access.common.synchronized == caster.number ? &caster : defender;
        if (!save_hit(changed, context)) return -1;
    }
    if (!save_effects(caster.number, caster.effects, start) ||
        (defender != &caster && !save_effects(defender->number, defender->effects, start))) return -1;
    if (result->deferred) return 1;
    tribe_source.number = caster.number;
    tribe_source.damage.kind = caster.kind;
    tribe_target.damage.kind = defender->kind;
    if ((caster.kind == 1 && !effective_tribe(defender->number, context, &tribe_target.effective_tribe)) ||
        !cg_battle_equipment_tribe_rate(context->tribes, &tribe_source, &tribe_target, &equipment_rate)) return -1;
    if (equipment_rate > 0) result->flags |= UINT32_C(0x40000000);
    else if (equipment_rate < 0) result->flags |= UINT32_C(0x80000000);
    if ((result->flags & UINT32_C(0x10000)) != 0) {
        position = cg_battle_roster_position(start->targets->roster, defender->number, start->targets->characters);
        if (position >= 0 && position < 20)
            context->position_values[position] = signed_value((uint32_t)context->position_values[position] + 1u);
    }
    return 1;
}

int cg_battle_magic_apply_target(const cg_battle_magic_target_result *calculated,
                                    const cg_battle_magic_calculation_context *context,
                                    const cg_battle_hit_context *gates,
                                    cg_battle_magic_reflections *reflections, cg_battle_magic_hit_result *result)
{
    const cg_battle_magic_start_context *start;
    cg_battle_effects caster_effects;
    cg_battle_effects target_effects;
    const cg_battle_effects *caster_selected;
    const cg_battle_effects *target_selected;
    cg_battle_hit_actor caster;
    cg_battle_hit_actor target;
    cg_battle_hit_actor *defender;
    cg_battle_hit_actor *changed;
    cg_battle_strike_actor tribe_source = {0};
    cg_battle_strike_actor tribe_target = {0};
    cg_battle_hit_context hit = {0};
    application_context access;
    int32_t equipment_rate;
    int position;

    if (calculated == NULL || context == NULL || context->start == NULL || gates == NULL ||
        gates->barrier == NULL || gates->guard_rate == NULL || reflections == NULL || result == NULL ||
        context->position_values == NULL || context->tribes == NULL) return -1;
    start = context->start;
    if (start->battle == NULL || start->targets == NULL || start->targets->characters == NULL ||
        start->skills == NULL || start->skills->actors == NULL || start->targets->actors != start->skills->actors ||
        start->targets->roster != &start->battle->roster ||
        start->targets->characters->characters != start->skills->actors->characters ||
        context->tribes->characters != start->skills->actors->characters) return -1;
    if (!effects(calculated->caster, start, &caster_effects, &caster_selected) ||
        !read_hit(calculated->caster, caster_selected == NULL ? NULL : &caster_effects, context, &caster)) return -1;
    if (calculated->caster == calculated->target) defender = &caster;
    else {
        if (!effects(calculated->target, start, &target_effects, &target_selected) ||
            !read_hit(calculated->target, target_selected == NULL ? NULL : &target_effects, context, &target)) return -1;
        defender = &target;
    }
    access.actors = context;
    access.gates = gates;
    access.synchronized = -1;
    hit.barrier = barrier;
    hit.guard_rate = guard_rate;
    hit.synchronize = synchronize;
    hit.context = &access;
    hit.magic_effect_parameter = magic_effect_parameter(defender->number, start);
    if (!cg_battle_magic_hit(&caster, defender, calculated->position, &calculated->damage, 0,
                                reflections, &hit, result)) return -1;
    if (access.synchronized != -1) {
        changed = access.synchronized == caster.number ? &caster : defender;
        if (!save_hit(changed, context)) return -1;
    }
    if (!save_effects(caster.number, caster.effects, start) ||
        (defender != &caster && !save_effects(defender->number, defender->effects, start))) return -1;
    tribe_source.number = caster.number;
    tribe_source.damage.kind = caster.kind;
    tribe_target.damage.kind = defender->kind;
    if ((caster.kind == 1 && !effective_tribe(defender->number, context, &tribe_target.effective_tribe)) ||
        !cg_battle_equipment_tribe_rate(context->tribes, &tribe_source, &tribe_target, &equipment_rate)) return -1;
    if (equipment_rate > 0) result->flags |= UINT32_C(0x40000000);
    else if (equipment_rate < 0) result->flags |= UINT32_C(0x80000000);
    if (result->deferred) {
        position = cg_battle_roster_position(start->targets->roster, defender->number, start->targets->characters);
        if (position >= 0 && position < 20)
            context->position_values[position] = signed_value((uint32_t)context->position_values[position] + 1u);
    }
    return 1;
}

int cg_battle_magic_attack_apply_reflections(int caster, const cg_battle_magic_calculation_context *context,
                                              const cg_battle_hit_context *gates,
                                              const cg_battle_magic_reflections *reflections,
                                              cg_battle_magic_hit_result *result)
{
    const cg_battle_magic_start_context *start;
    cg_battle_effects caster_effects;
    const cg_battle_effects *selected;
    cg_battle_hit_actor actor;
    cg_battle_hit_context hit = {0};
    application_context access;
    int status;

    if (context == NULL || context->start == NULL || gates == NULL || gates->dummy_doll == NULL ||
        reflections == NULL || reflections->count > 20 || result == NULL) return -1;
    if (reflections->count == 0) return 0;
    start = context->start;
    if (start->battle == NULL || start->targets == NULL || start->targets->characters == NULL ||
        start->skills == NULL || start->skills->actors == NULL || start->targets->actors != start->skills->actors ||
        start->targets->roster != &start->battle->roster ||
        start->targets->characters->characters != start->skills->actors->characters ||
        !effects(caster, start, &caster_effects, &selected) ||
        !read_hit(caster, selected == NULL ? NULL : &caster_effects, context, &actor)) return -1;
    access.actors = context;
    access.gates = gates;
    access.synchronized = -1;
    hit.dummy_doll = attack_dummy;
    hit.synchronize = synchronize;
    hit.context = &access;
    status = cg_battle_magic_attack_finish_reflections(reflections, &actor, &hit, result);
    if (status != 1) return status;
    if (!save_hit(&actor, context) || !save_effects(caster, actor.effects, start)) return -1;
    return 1;
}

int cg_battle_magic_apply_reflections(int caster, const cg_battle_magic_calculation_context *context,
                                        const cg_battle_hit_context *gates,
                                        cg_battle_magic_reflections *reflections, cg_battle_magic_hit_result *result)
{
    const cg_battle_magic_start_context *start;
    cg_battle_effects caster_effects;
    const cg_battle_effects *selected;
    cg_battle_hit_actor actor;
    cg_battle_hit_context hit = {0};
    cg_battle_magic_hit_result pending = {0};
    application_context access;
    int32_t flags;

    if (context == NULL || context->start == NULL || gates == NULL || gates->barrier == NULL ||
        gates->guard_rate == NULL || reflections == NULL || reflections->count > 20 || result == NULL) return -1;
    if (reflections->count == 0) return 0;
    start = context->start;
    if (start->battle == NULL || start->targets == NULL || start->targets->characters == NULL ||
        start->skills == NULL || start->skills->actors == NULL || start->targets->actors != start->skills->actors ||
        start->targets->roster != &start->battle->roster ||
        start->targets->characters->characters != start->skills->actors->characters ||
        !effects(caster, start, &caster_effects, &selected) ||
        !read_hit(caster, selected == NULL ? NULL : &caster_effects, context, &actor)) return -1;
    access.actors = context;
    access.gates = gates;
    access.synchronized = -1;
    hit.barrier = barrier;
    hit.guard_rate = guard_rate;
    hit.synchronize = synchronize;
    hit.context = &access;
    hit.magic_effect_parameter = magic_effect_parameter(caster, start);
    pending.hit_result = cg_battle_magic_finish_reflections(reflections, &actor, &hit, &flags);
    if (pending.hit_result < 0) return -1;
    if ((access.synchronized != -1 && !save_hit(&actor, context)) ||
        !save_effects(caster, actor.effects, start)) return -1;
    pending.damage = reflections->total;
    pending.flags = 1u;
    pending.death_mode = -1;
    if (actor.hp < 1) pending.death_mode = pending.hit_result == 0 ? 0 : 1;
    *result = pending;
    return 1;
}

int cg_battle_magic_output_target(const cg_battle_magic_target_result *calculated,
                                    const cg_battle_magic_hit_result *hit, uint32_t outcome_flags,
                                    const cg_battle_magic_calculation_context *context,
                                    const cg_battle_magic_equipment_context *equipment,
                                    cg_battle_magic_equipment_result *result)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy = NULL;
    cg_battle_output *output;
    uint32_t flags;
    int status;

    if (calculated == NULL || hit == NULL || context == NULL || context->start == NULL || result == NULL)
        return -1;
    memset(result, 0, sizeof(*result));
    if (hit->deferred) return 0;
    output = context->start->output;
    if (output == NULL) return -1;
    flags = outcome_flags;
    if ((hit->flags & UINT32_C(0x3007e000)) == 0) {
        if (context->start->skills == NULL || context->start->skills->actors == NULL || equipment == NULL ||
            equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
            equipment->protection == NULL || equipment->flags == NULL || equipment->aftermath == NULL ||
            equipment->aftermath->floors != equipment->floors || equipment->aftermath->enemies != context->enemies ||
            equipment->aftermath->broken == NULL || equipment->aftermath->broken->removal == NULL ||
            equipment->aftermath->broken->removal->skills != context->start->skills ||
            equipment->aftermath->broken->appearance_output != output) return -1;
        characters = context->start->skills->actors->characters;
        if (characters == NULL || equipment->hints->characters != characters ||
            equipment->hints->output != output || equipment->protection->characters != characters ||
            equipment->protection->output != output || equipment->flags->characters != characters) return -1;
        owner = cg_character_pool_get(characters, calculated->target);
        if (owner == NULL || owner->state.integers[0] != 1) {
            pet = cg_character_pool_pet_by_number(characters, calculated->target);
            if (pet == NULL || pet->pet.fields[0] != 3) {
                enemy = cg_battle_enemy_get(context->enemies, calculated->target);
                if (enemy == NULL) return -2;
                if (equipment->protection->enemies != context->enemies ||
                    equipment->flags->enemies != context->enemies || equipment->protection->items == NULL ||
                    equipment->protection->items != equipment->flags->items) return -1;
            }
        }
        if (enemy == NULL) {
            status = cg_battle_equipment_wear_hit_output(characters, calculated->target, equipment->wear,
                                                    equipment->floors, equipment->hints,
                                                    result->scans, &result->count);
            if (status < 0) return -1;
        }
        status = cg_battle_equipment_restore_actors(calculated->caster, calculated->target, context->enemies,
                                                    equipment->floors, equipment->protection, equipment->flags,
                                                    &result->restored, &result->durability);
        if (status < 0) return -1;
        flags += result->durability.flags;
    }
    status = cg_battle_output_append(output, "%X|f%X|d%X|", (unsigned)calculated->position,
                                        (unsigned)flags, (unsigned)hit->damage);
    if (status < 0) return -1;
    if ((hit->flags & UINT32_C(0x3007e000)) == 0 &&
        cg_battle_equipment_aftermath(calculated->caster, calculated->target,
                                        equipment->aftermath, &result->aftermath) < 0) return -1;
    return 1;
}

int cg_battle_magic_attack_output_target(const cg_battle_magic_target_result *calculated,
                                            const cg_battle_magic_hit_result *hit, uint32_t outcome_flags,
                                            const cg_battle_magic_calculation_context *context,
                                            const cg_battle_magic_equipment_context *equipment,
                                            cg_battle_magic_equipment_result *result)
{
    cg_battle_magic_target_result roles;
    cg_battle_magic_hit_result prepared;

    if (calculated == NULL || hit == NULL) return -1;
    roles = *calculated;
    prepared = *hit;
    if (!hit->deferred && (hit->flags & UINT32_C(0x10000)) != 0) {
        roles.caster = calculated->target;
        roles.target = calculated->caster;
        prepared.flags &= ~UINT32_C(0x10000);
    }
    return cg_battle_magic_output_target(&roles, &prepared, outcome_flags, context, equipment, result);
}

int cg_battle_magic_attack_execute_target(const cg_battle_magic_target_result *calculated,
                                            const cg_battle_magic_calculation_context *context,
                                            const cg_battle_hit_context *gates, int combined_reflections,
                                            cg_battle_magic_reflections *reflections,
                                            const cg_battle_death_resolution_context *death,
                                            const cg_battle_magic_death_notifications *notifications,
                                            const cg_battle_magic_equipment_context *equipment,
                                            cg_battle_magic_attack_execution_result *result)
{
    int victim;
    int status;

    if (calculated == NULL || result == NULL || !death_context_matches(context, death)) return -1;
    memset(result, 0, sizeof(*result));
    status = cg_battle_magic_attack_apply_target(calculated, context, gates, combined_reflections, reflections, &result->hit);
    if (status != 1) return status;
    status = cg_battle_settlement_magic_attack_death(calculated->caster, calculated->target, &result->hit,
                                                        notifications, death, &result->death);
    if (status < 0) return status;
    if (result->hit.deferred) return 1;
    victim = (result->hit.flags & UINT32_C(0x10000)) != 0 ? calculated->caster : calculated->target;
    if (result->death.resolution.removed && cg_character_pool_get(context->start->skills->actors->characters, victim) == NULL &&
        cg_character_pool_pet_by_number(context->start->skills->actors->characters, victim) == NULL) {
        status = cg_battle_output_append(context->start->output, "%X|f%X|d%X|", (unsigned)calculated->position,
                                            (unsigned)result->death.flags, (unsigned)result->hit.damage);
        return status < 0 ? -1 : 1;
    }
    status = cg_battle_magic_attack_output_target(calculated, &result->hit, result->death.flags,
                                                    context, equipment, &result->equipment);
    return status < 0 ? status : 1;
}

static int replay_reflections(int caster, int attacker, int attack, const cg_battle_magic_reflections *reflections,
                                        uint32_t outcome_flags,
                                        const cg_battle_magic_calculation_context *context,
                                        const cg_battle_magic_equipment_context *equipment,
                                        cg_battle_magic_equipment_result *result)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy = NULL;
    cg_battle_output *output;
    const cg_battle_magic_reflection *entry;
    uint32_t flags;
    size_t i;

    if (reflections == NULL || reflections->count > 20 || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    if (reflections->count == 0) return 0;
    if (context == NULL || context->start == NULL || context->start->skills == NULL ||
        context->start->skills->actors == NULL || context->start->output == NULL || equipment == NULL ||
        equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->flags == NULL || equipment->aftermath == NULL ||
        equipment->aftermath->floors != equipment->floors || equipment->aftermath->enemies != context->enemies ||
        equipment->aftermath->broken == NULL || equipment->aftermath->broken->removal == NULL ||
        equipment->aftermath->broken->removal->skills != context->start->skills) return -1;
    characters = context->start->skills->actors->characters;
    output = context->start->output;
    if (characters == NULL || equipment->hints->characters != characters || equipment->hints->output != output ||
        equipment->protection->characters != characters || equipment->protection->output != output ||
        equipment->flags->characters != characters || equipment->aftermath->broken->appearance_output != output)
        return -1;
    owner = cg_character_pool_get(characters, caster);
    if (owner == NULL || owner->state.integers[0] != 1) {
        pet = cg_character_pool_pet_by_number(characters, caster);
        if (pet == NULL || pet->pet.fields[0] != 3) {
            enemy = cg_battle_enemy_get(context->enemies, caster);
            if (enemy == NULL) return -2;
            if (equipment->protection->enemies != context->enemies ||
                equipment->flags->enemies != context->enemies || equipment->protection->items == NULL ||
                equipment->protection->items != equipment->flags->items) return -1;
        }
    }
    for (i = 0; i < reflections->count; ++i) {
        entry = &reflections->entries[i];
        flags = attack ? outcome_flags : entry->flags | outcome_flags;
        if (i + 1 == reflections->count) {
            if (enemy == NULL && cg_battle_equipment_wear_hit_output(characters, caster, equipment->wear,
                                    equipment->floors, equipment->hints, result->scans, &result->count) < 0) return -1;
            if (cg_battle_equipment_restore_actors(attacker, caster, context->enemies, equipment->floors,
                                                    equipment->protection, equipment->flags,
                                                    &result->restored, &result->durability) < 0) return -1;
            if (attack) flags += result->durability.flags;
            else flags |= result->durability.flags;
        }
        if (cg_battle_output_append(output, "%X|f%X|d%X|", (unsigned)entry->position,
                                        (unsigned)flags, (unsigned)entry->damage) < 0) return -1;
    }
    if (cg_battle_equipment_aftermath(attacker, caster, equipment->aftermath, &result->aftermath) < 0) return -1;
    return 1;
}

int cg_battle_magic_attack_replay_reflections(int caster, int attacker,
                                                const cg_battle_magic_reflections *reflections, uint32_t outcome_flags,
                                                const cg_battle_magic_calculation_context *context,
                                                const cg_battle_magic_equipment_context *equipment,
                                                cg_battle_magic_equipment_result *result)
{
    return replay_reflections(caster, attacker, 1, reflections, outcome_flags, context, equipment, result);
}

int cg_battle_magic_replay_reflections(int caster, const cg_battle_magic_reflections *reflections,
                                        uint32_t outcome_flags,
                                        const cg_battle_magic_calculation_context *context,
                                        const cg_battle_magic_equipment_context *equipment,
                                        cg_battle_magic_equipment_result *result)
{
    return replay_reflections(caster, caster, 0, reflections, outcome_flags, context, equipment, result);
}

int cg_battle_magic_attack_execute_reflections(int caster, int32_t maximum_level,
                                                 const cg_battle_magic_calculation_context *context,
                                                 const cg_battle_hit_context *gates,
                                                 cg_battle_magic_reflections *reflections,
                                                 const cg_battle_death_resolution_context *death,
                                                 const cg_battle_magic_death_notifications *notifications,
                                                 const cg_battle_magic_equipment_context *equipment,
                                                 cg_battle_magic_attack_execution_result *result)
{
    const cg_battle_settlement_context *settlement;
    const cg_battle_target_context *targets;
    int last_attacker = caster;
    int32_t work_830;
    int status;
    int mode;

    if (result == NULL || !death_context_matches(context, death)) return -1;
    memset(result, 0, sizeof(*result));
    result->death.pet_change.owner = result->death.pet_change.previous_pet = -1;
    status = cg_battle_magic_attack_apply_reflections(caster, context, gates, reflections, &result->hit);
    if (status != 1) return status;
    result->death.flags = result->hit.flags;
    mode = result->hit.death_mode;
    if (mode == -1)
        return cg_battle_magic_attack_replay_reflections(caster, caster, reflections, result->death.flags,
                                                            context, equipment, &result->equipment);
    settlement = death->settlement;
    targets = context->start->targets;
    if (cg_battle_settlement_credit_tag((void *)settlement, caster, &work_830) != 1 ||
        cg_battle_settlement_magic_attack_reflected_fame(caster, reflections, settlement) != 1) return -1;
    if (mode == 1) {
        status = cg_battle_settlement_magic_attack_reflected_severe_prepare(caster, maximum_level, settlement,
                                                                                notifications, &result->death);
        if (status != 1) return status;
        status = cg_battle_magic_attack_replay_reflections(caster, caster, reflections, result->death.flags,
                                                            context, equipment, &result->equipment);
        if (status != 1) return status;
    }
    status = cg_battle_settlement_magic_attack_reflected_account(caster, reflections, targets->random_u32,
                targets->random_context, settlement, &result->death.accounting, &last_attacker);
    if (status != 1) return status;
    status = cg_battle_settlement_magic_attack_reflected_cleanup(caster, settlement, notifications);
    if (status != 1) return status;
    if (mode == 0) {
        if (settlement->death->injury == NULL || settlement->death->injury->battle != context->start->battle ||
            settlement->death->injury->characters != targets->characters) return -1;
        status = cg_battle_injury_apply(caster, last_attacker, 1, maximum_level, settlement->death->injury);
        if (status == -2) return -1;
        result->death.flags = UINT32_C(0x10021);
        if (status == 0) result->death.flags |= UINT32_C(0x200000);
        status = cg_battle_magic_attack_replay_reflections(caster, last_attacker, reflections, result->death.flags,
                                                            context, equipment, &result->equipment);
        if (status != 1) return status;
    }
    return cg_battle_settlement_resolve(caster, last_attacker, mode, work_830, death, &result->death.resolution);
}

int cg_battle_magic_execute_target(const cg_battle_magic_target_result *calculated, int32_t work_830,
                                    const cg_battle_magic_calculation_context *context,
                                    const cg_battle_hit_context *gates, cg_battle_magic_reflections *reflections,
                                    const cg_battle_death_resolution_context *death,
                                    const cg_battle_magic_death_notifications *notifications,
                                    const cg_battle_magic_equipment_context *equipment,
                                    cg_battle_magic_execution_result *result)
{
    int enemy;
    int status;

    if (calculated == NULL || result == NULL || !death_context_matches(context, death)) return -1;
    memset(result, 0, sizeof(*result));
    enemy = cg_battle_enemy_get(context->enemies, calculated->target) != NULL;
    status = cg_battle_magic_apply_target(calculated, context, gates, reflections, &result->hit);
    if (status != 1) return status;
    status = cg_battle_settlement_magic_death(calculated->target, calculated->caster, work_830, &result->hit,
                                                NULL, notifications, death, &result->death);
    if (status < 0) return status;
    if (enemy && result->death.resolution.removed) {
        status = cg_battle_output_append(context->start->output, "%X|f%X|d%X|", (unsigned)calculated->position,
                                            (unsigned)result->death.flags, (unsigned)result->hit.damage);
        return status < 0 ? -1 : 1;
    }
    status = cg_battle_magic_output_target(calculated, &result->hit, result->death.flags, context,
                                            equipment, &result->equipment);
    return status < 0 ? status : 1;
}

int cg_battle_magic_execute_reflections(int caster, int32_t work_830,
                                        const cg_battle_magic_calculation_context *context,
                                        const cg_battle_hit_context *gates, cg_battle_magic_reflections *reflections,
                                        const cg_battle_death_resolution_context *death,
                                        const cg_battle_magic_death_notifications *notifications,
                                        const cg_battle_magic_equipment_context *equipment,
                                        cg_battle_magic_execution_result *result)
{
    int enemy;
    int status;

    if (result == NULL || !death_context_matches(context, death)) return -1;
    memset(result, 0, sizeof(*result));
    enemy = cg_battle_enemy_get(context->enemies, caster) != NULL;
    status = cg_battle_magic_apply_reflections(caster, context, gates, reflections, &result->hit);
    if (status != 1) return status;
    status = cg_battle_settlement_magic_death(caster, caster, work_830, &result->hit, reflections,
                                                notifications, death, &result->death);
    if (status < 0) return status;
    if (enemy && result->death.resolution.removed) {
        status = cg_battle_magic_output_reflections(reflections, result->death.flags, 0, context->start->output);
        return status < 0 ? -1 : 1;
    }
    return cg_battle_magic_replay_reflections(caster, reflections, result->death.flags, context,
                                                equipment, &result->equipment);
}

static int credit_tag(int character, const cg_battle_magic_execution_context *context, int32_t *value)
{
    if (context->work_830 != NULL) return context->work_830(context->context, character, value);
    return cg_battle_settlement_credit_tag((void *)context->death->settlement, character, value);
}

int cg_battle_magic_attack_execute(int position, int target, int32_t base,
                                      const cg_battle_magic_execution_context *context,
                                      const cg_battle_magic_attack_calculation_context *formula,
                                      cg_battle_magic_attack_command_result *result)
{
    const cg_battle_magic_calculation_context *calculation;
    cg_battle_character_view view;
    int status;
    int i;

    if (context == NULL || context->calculation == NULL || context->calculation->calculation == NULL ||
        formula == NULL || result == NULL || !death_context_matches(context->calculation, context->death)) return -1;
    calculation = context->calculation;
    if (calculation->start == NULL || formula->battle != calculation->start->battle ||
        formula->skills != calculation->start->skills || formula->calculation != calculation->calculation) return -1;
    memset(result, 0, sizeof(*result));
    result->maximum_level = 1;
    status = cg_battle_magic_attack_start(position, target, calculation->start, &result->started, &result->reflection_count);
    if (status != 1) return status;
    calculation->calculation->attacker_rate = 100;
    calculation->calculation->defender_rate = 100;
    for (i = 0; i < 20 && result->started.positions[i] != -1; ++i) {
        status = cg_battle_magic_attack_calculate_target(result->started.positions[i], &result->started, base,
                                                            calculation, formula, &result->last_target);
        if (status < 0) return status;
        if (status == 0) {
            ++result->skipped;
            continue;
        }
        status = cg_battle_magic_attack_execute_target(&result->last_target, calculation, context->gates,
                    result->reflection_count == 2, &result->reflections, context->death, context->notifications,
                    context->equipment, &result->last);
        if (status != 1) return status;
        if (result->last.hit.deferred &&
            cg_battle_character_read(calculation->start->targets->characters, result->last_target.target, &view) == 1 &&
            result->maximum_level < view.level) result->maximum_level = view.level;
        ++result->processed;
    }
    if (result->reflections.count != 0) {
        status = cg_battle_magic_attack_execute_reflections(result->started.caster, result->maximum_level,
                    calculation, context->gates, &result->reflections, context->death, context->notifications,
                    context->equipment, &result->reflected);
        if (status != 1) return status;
    }
    if (cg_battle_output_append(calculation->start->output, "FF|") < 0) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_magic_attack_skill_dispatch(int character, const cg_battle_magic_execution_context *context,
                                            const cg_battle_magic_attack_calculation_context *formula,
                                            cg_battle_magic_attack_command_result *result)
{
    const cg_battle_magic_start_context *start;
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t base;
    int32_t cost;
    int32_t fp;
    int position;

    if (context == NULL || context->calculation == NULL || context->calculation->start == NULL ||
        formula == NULL || result == NULL) return -1;
    start = context->calculation->start;
    if (start->battle == NULL || start->skills == NULL || start->skills->actors == NULL ||
        start->targets == NULL || start->targets->characters == NULL ||
        start->targets->roster != &start->battle->roster || start->targets->actors != start->skills->actors ||
        start->targets->characters->characters != start->skills->actors->characters) return -1;
    memset(result, 0, sizeof(*result));
    if (cg_battle_actor_read(start->skills->actors, character, &state) != 1 ||
        (state.action[0] != 46 && state.action[0] != 47)) return 0;
    if (!cg_battle_skill_magic_attack_option(character, start->skills, &base)) return 0;
    owner = cg_character_pool_get(start->skills->actors->characters, character);
    pet = cg_character_pool_pet_by_number(start->skills->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1) fp = owner->state.integers[10];
    else if (pet != NULL && pet->pet.fields[0] == 3) fp = pet->pet.fields[10];
    else {
        enemy = cg_battle_enemy_get(context->calculation->enemies, character);
        if (enemy == NULL || enemy->state.integers[0] != 2) return -1;
        fp = enemy->state.integers[10];
    }
    if (!cg_battle_skill_fp_cost(character, start->skills, &cost)) return -1;
    if (fp < cost) return 0;
    if (cg_battle_skill_use(start->battle, character, start->skills, context->experience) < 0) return -1;
    position = cg_battle_roster_position(start->targets->roster, character, start->targets->characters);
    if (position < 0) return 0;
    if (cg_battle_actor_read(start->skills->actors, character, &state) != 1) return -1;
    return cg_battle_magic_attack_execute(position, state.target[0], base, context, formula, result);
}

int cg_battle_magic_execute(int position, const cg_battle_magic_execution_context *context,
                                cg_battle_magic_command_result *result)
{
    const cg_battle_magic_calculation_context *calculation;
    int32_t work_830;
    int status;
    int i;

    if (context == NULL || result == NULL || context->calculation == NULL ||
        context->calculation->calculation == NULL ||
        !death_context_matches(context->calculation, context->death)) return -1;
    calculation = context->calculation;
    memset(result, 0, sizeof(*result));
    status = cg_battle_magic_start(position, calculation->start, &result->started);
    if (status != 1) return status;
    calculation->calculation->attacker_rate = 100;
    calculation->calculation->defender_rate = 100;
    for (i = 0; i < 20 && result->started.positions[i] != -1; ++i) {
        status = cg_battle_magic_calculate_target(result->started.positions[i], &result->started,
                                                    calculation, &result->last_target);
        if (status < 0) return status;
        if (status == 0) {
            ++result->skipped;
            continue;
        }
        if (credit_tag(result->last_target.target, context, &work_830) != 1) return -1;
        status = cg_battle_magic_execute_target(&result->last_target, work_830, calculation, context->gates,
                    &result->reflections, context->death, context->notifications, context->equipment, &result->last);
        if (status != 1) return status;
        ++result->processed;
    }
    if (result->reflections.count != 0) {
        if (credit_tag(result->started.caster, context, &work_830) != 1) return -1;
        status = cg_battle_magic_execute_reflections(result->started.caster, work_830, calculation, context->gates,
                    &result->reflections, context->death, context->notifications, context->equipment, &result->reflected);
        if (status != 1) return status;
    }
    status = cg_battle_magic_finish(&result->started, calculation->start, context->experience);
    if (status != 1) return status;
    result->finished = 1;
    return 1;
}
