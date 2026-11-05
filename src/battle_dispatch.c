#include "battle_dispatch.h"
#include "battle_guild.h"

#include <string.h>

int cg_battle_dispatch_combination(const cg_battle_turn_order *order, size_t index, int target,
                                      const cg_battle_dispatch_combination_context *context,
                                      cg_battle_dispatch_combination_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_action_context *action;
    cg_battle_actor_state actor;
    int number;
    int position;
    int status;

    if (context == NULL || context->header == NULL || context->members == NULL ||
        context->members->action == NULL || context->execution == NULL || context->execution->calculation == NULL ||
        order == NULL || order->count > 42 || index >= order->count || result == NULL) return -1;
    actors = context->header->actors;
    action = context->members->action;
    if (actors == NULL || actors->battle == NULL || actors->targets == NULL || actors->skills == NULL ||
        actors->skills->actors == NULL || actors != context->execution->calculation->actors ||
        action->battle != actors->battle || action->targets != actors->targets || action->skills != actors->skills ||
        context->header->output == NULL || context->header->output != context->execution->output) return -1;
    memset(result, 0, sizeof(*result));
    result->target = target;
    result->next_index = index + 1;
    number = order->actions[index].character;
    if (cg_battle_actor_read(actors->skills->actors, number, &actor) != 1 || actor.action[0] != 11) return 0;
    position = cg_battle_roster_position(&actors->battle->roster, number, actors->targets->characters);
    status = cg_battle_physical_header(position, target, 4, context->header);
    if (status == -1) return 0;
    if (status == 100 || position == target) {
        result->target = cg_battle_target_retarget(actors->targets, position, target);
        if (result->target == -2) return -1;
        if (cg_battle_actor_read(actors->skills->actors, number, &actor) != 1) return -1;
        actor.action[0] = 4;
        if (cg_battle_actor_write(actors->skills->actors, number, &actor) != 1) return -1;
        result->retry = 1;
        result->next_index = index;
        return 2;
    }
    if (cg_battle_action_combination_members(order, index, target, context->members, &result->members) < 0 ||
        cg_battle_output_append(context->execution->output, "CMB|d%X|", (unsigned)target) < 0 ||
        cg_battle_physical_combination_execute(result->members.positions, target, result->members.credit_index,
            context->execution, &result->execution) < 0 ||
        cg_battle_output_append(context->execution->output, "FF|") < 0) return -1;
    return 1;
}

static int projectile(void *opaque, int number, int target, int slot, int item, int tech)
{
    const cg_battle_dispatch_context *context = opaque;
    const cg_battle_dispatch_physical_context *command = context->physical;
    const cg_battle_physical_retry_context *retry;
    const cg_battle_physical_actor_context *actors;
    cg_character_pool *pool = context->actors->characters;
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_battle_physical_preparation_result prepared = {0};
    cg_battle_actor_state actor;
    cg_battle_actor_state victim;
    cg_battle_character_view view;
    const cg_character_item_consumption_context *consumption = context->item->projectile_consumption;
    int targets[41];
    int32_t cost;
    int32_t attack_bonus;
    int32_t critical;
    int position;
    int attacker;
    int defender;
    int current;
    int learned = 0;
    int attempt;
    int i;
    int status = 1;
    size_t skill;
    size_t level;

    if (consumption == NULL || consumption->used == NULL || consumption->updated == NULL ||
        (consumption->released == NULL && cg_character_pool_items(pool) == NULL) ||
        owner == NULL || item < 0 || (uint32_t)tech - 200200u > 10u ||
        command == NULL || command->preparation == NULL || command->preparation->calculation == NULL ||
        command->groups == NULL || command->groups->header == NULL || command->groups->retry == NULL)
        return -1;
    retry = command->groups->retry;
    actors = command->preparation->calculation->actors;
    if (actors == NULL || actors->battle != context->battle || actors->targets == NULL ||
        actors->targets->characters != context->characters || actors->skills == NULL ||
        actors->skills->actors != context->actors || retry->attack == NULL || retry->scratch == NULL ||
        retry->attack->resolution == NULL || retry->attack->resolution->hit == NULL ||
        retry->attack->resolution->hit->calculation != command->preparation->calculation ||
        retry->attack->finish == NULL || retry->attack->finish->actors != actors ||
        retry->attack->finish->output != context->output ||
        command->groups->header->output != context->output || command->groups->header->weather_base == NULL ||
        (owner->skill_count != 0 && owner->skill_tech_counts == NULL) ||
        (owner->tech_limit != 0 && owner->skill_count > SIZE_MAX / owner->tech_limit)) return -1;
    for (skill = 0; skill < owner->skill_count && !learned; ++skill) {
        if (owner->skill_tech_counts[skill] > owner->tech_limit ||
            (owner->skill_tech_counts[skill] != 0 && owner->skill_techs == NULL)) return -1;
        for (level = 0; level < owner->skill_tech_counts[skill]; ++level) {
            int known = owner->skill_techs[skill * owner->tech_limit + level];

            if (known == -1) break;
            if (known == 200200) {
                learned = 1;
                break;
            }
        }
    }
    if (!learned) return 0;
    position = cg_battle_roster_position(&context->battle->roster, number, context->characters);
    if (position < 0 || cg_battle_actor_read(context->actors, number, &actor) != 1) return -1;
    actor.action[0] = 38;
    actor.target[0] = item;
    actor.tech[0] = tech;
    if (cg_battle_actor_write(context->actors, number, &actor) != 1) return -1;
    for (i = 0; i < 41; ++i) targets[i] = -1;
    targets[0] = target;
    prepared.positions = targets;
    if (cg_battle_physical_prepare(position, 1, command->preparation, &prepared) < 0 ||
        !cg_battle_skill_fp_cost(number, actors->skills, &cost)) return -1;
    if (owner->state.integers[10] < cost) return 0;
    if (context->battle->type != 2 &&
        (command->experience == NULL || command->experience->skills != actors->skills)) return -1;
    status = cg_battle_skill_use(context->battle, number, actors->skills, command->experience);
    if (status != 1) return status;
    if (!cg_battle_skill_fp_cost(number, actors->skills, &cost) ||
        cg_battle_output_physical_header(context->output, position, 6, tech, cost,
                                         *command->groups->header->weather_base) != 1) return -1;
    attack_bonus = owner->work_70c;
    critical = owner->details.fields[0];
    owner->work_70c = 0;
    owner->details.fields[0] = 0;
    for (i = 0; i < 40 && targets[i] >= 0 && status > 0; ++i) {
        current = targets[i];
        defender = cg_battle_roster_character(&context->battle->roster, current, context->characters);
        if (cg_battle_actor_read(context->actors, defender, &victim) == 1) {
            victim.flags |= UINT32_C(0x80);
            if (cg_battle_actor_write(context->actors, defender, &victim) != 1) {
                status = -1;
                break;
            }
        }
        for (attempt = 0; attempt < 200 && current >= 0; ++attempt) {
            status = cg_battle_physical_attack_allowed(position, current, actors, &attacker, &defender);
            if (status < 0) break;
            if (status == 1) {
                status = cg_battle_physical_attack_callback((void *)retry->attack, position, current, prepared.format);
                if (status >= 0) status = 1;
                break;
            }
            if (cg_battle_character_read(context->characters, number, &view) != 1 ||
                (view.flags & 1u) != 0 || view.hp < 1) break;
            current = cg_battle_target_retarget(actors->targets, position, target);
            status = current == -2 ? -1 : 1;
        }
        if (attempt == 200 || (attempt == 199 && current >= 0) ||
            cg_battle_character_read(context->characters, number, &view) != 1 ||
            (view.flags & 1u) != 0 || view.hp < 1) break;
    }
    if (cg_battle_output_append(context->output, "FF|") < 0) status = -1;
    if (cg_character_pool_inventory_number(pool, number, 0, slot) != item ||
        !cg_character_pool_consume_battle_item(pool, number, slot, context->item->projectile_time,
                                               consumption)) status = -1;
    owner->work_70c = attack_bonus;
    owner->details.fields[0] = critical;
    return status;
}

static int magic_item(void *opaque, int number, int target, int slot, int item)
{
    const cg_battle_dispatch_context *context = opaque;
    const cg_battle_magic_start_context *start;
    cg_battle_magic_attack_calculation_context formula;
    cg_character_item_consumption_context consume;
    const cg_character_item_consumption_context *consumption = context->item->projectile_consumption;
    cg_character_pool *pool = context->actors->characters;
    const cg_character_item_activation_context *activation = context->item->activation;
    const cg_character_inventory_entry *entry;
    cg_character_runtime *owner;
    int position;
    int status;

    if (context->magic == NULL || context->magic->calculation == NULL ||
        context->magic_attack_formula == NULL || context->magic_attack_result == NULL ||
        consumption == NULL || consumption->updated == NULL ||
        (consumption->released == NULL && cg_character_pool_items(pool) == NULL)) return CG_BATTLE_DISPATCH_INVALID;
    start = context->magic->calculation->start;
    if (start == NULL || start->battle != context->battle || start->skills == NULL ||
        start->skills->actors != context->actors || start->targets == NULL ||
        start->targets->characters != context->characters || start->output != context->output)
        return CG_BATTLE_DISPATCH_INVALID;
    position = cg_battle_roster_position(&context->battle->roster, number, context->characters);
    if (position < 0) return CG_BATTLE_DISPATCH_SKIPPED;
    formula = *context->magic_attack_formula;
    if (context->secondary_factor != NULL) formula.scale = *context->secondary_factor;
    status = cg_battle_magic_attack_execute(position, target, 0, context->magic,
                                            &formula, context->magic_attack_result);
    if (status < 0) return status;
    if (cg_character_pool_inventory_number(pool, number, 0, slot) != item) return CG_BATTLE_DISPATCH_INVALID;
    owner = cg_character_pool_get(pool, number);
    entry = cg_character_pool_inventory_item(pool, number, 0, slot);
    if (owner == NULL || entry == NULL) return CG_BATTLE_DISPATCH_INVALID;
    if (activation != NULL && activation->audited != NULL)
        activation->audited(activation->context, owner, &entry->item, "Use");
    consume = *consumption;
    consume.used = NULL;
    if (cg_character_pool_inventory_number(pool, number, 0, slot) != item ||
        !cg_character_pool_consume_battle_item(pool, number, slot, context->item->projectile_time, &consume))
        return CG_BATTLE_DISPATCH_INVALID;
    return 1;
}

static int recovery_item(void *opaque, int number, int slot)
{
    const cg_battle_dispatch_context *context = opaque;
    const cg_battle_heal_execution_context *heal = context->heal;
    const cg_character_item_consumption_context *consumption = context->item->projectile_consumption;
    int position;

    if (heal == NULL || heal->battle != context->battle || heal->targets == NULL ||
        heal->targets->roster != &context->battle->roster || heal->targets->characters != context->characters ||
        heal->targets->actors != context->actors || heal->skills == NULL || heal->skills->actors != context->actors ||
        heal->access == NULL || heal->access->characters != context->actors->characters ||
        heal->output != context->output || consumption == NULL || consumption->used == NULL ||
        consumption->updated == NULL ||
        (consumption->released == NULL && cg_character_pool_items(context->actors->characters) == NULL))
        return CG_BATTLE_DISPATCH_INVALID;
    position = cg_battle_roster_position(heal->targets->roster, number, context->characters);
    if (position < 0) return CG_BATTLE_DISPATCH_SKIPPED;
    return cg_battle_heal_item_dispatch(position, slot, context->item->projectile_time, consumption, heal);
}

static int guild_item(void *opaque, int number, int slot, int item)
{
    const cg_battle_dispatch_context *context = opaque;
    const cg_battle_target_context *targets = context->item_targets;
    const cg_character_item_consumption_context *consumption = context->item->projectile_consumption;
    cg_character_pool *pool = context->actors->characters;
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int position;
    int status;

    if (owner == NULL || owner->state.integers[0] != 1 || (uint32_t)owner->work_698 < 2u)
        return CG_BATTLE_DISPATCH_SKIPPED;
    if (targets == NULL || targets->roster != &context->battle->roster ||
        targets->characters != context->characters || targets->actors != context->actors ||
        context->output == NULL || consumption == NULL || consumption->used == NULL ||
        consumption->updated == NULL || (consumption->released == NULL && cg_character_pool_items(pool) == NULL))
        return CG_BATTLE_DISPATCH_INVALID;
    if (cg_character_pool_inventory_number(pool, number, 0, slot) != item ||
        cg_character_pool_inventory_item(pool, number, 0, slot) == NULL)
        return CG_BATTLE_DISPATCH_SKIPPED;
    position = cg_battle_roster_position(targets->roster, number, targets->characters);
    if (position < 0) return CG_BATTLE_DISPATCH_SKIPPED;
    status = cg_battle_guild_item_charge(context->battle, position, targets->random, targets->random_context);
    if (status < 0) return status;
    status = cg_battle_output_append(context->output, "ITM|e7|r%X|", (unsigned)position);
    if (!cg_character_pool_consume_battle_item(pool, number, slot, context->item->projectile_time, consumption))
        return CG_BATTLE_DISPATCH_INVALID;
    return status < 0 ? CG_BATTLE_DISPATCH_INVALID : CG_BATTLE_DISPATCH_EXECUTED;
}

static int physical(int number, int position, int target, const cg_battle_dispatch_context *context)
{
    const cg_battle_dispatch_physical_context *command = context->physical;
    const cg_battle_physical_actor_context *actors;
    cg_battle_physical_groups_options options = {0};
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int source;

    if (command == NULL || command->preparation == NULL || command->preparation->calculation == NULL ||
        command->groups == NULL || command->groups->header == NULL || command->prepared == NULL ||
        command->workspace == NULL || context->physical_result == NULL) return CG_BATTLE_DISPATCH_INVALID;
    actors = command->preparation->calculation->actors;
    if (actors == NULL || actors->skills == NULL || actors->targets == NULL ||
        actors->battle != context->battle || actors->skills->actors != context->actors ||
        (context->secondary_factor != NULL &&
         command->preparation->calculation->secondary_factor != context->secondary_factor) ||
        actors->targets->characters != context->characters || command->groups->header->output != context->output ||
        (context->close_action != NULL && command->groups->started != context->close_action))
        return CG_BATTLE_DISPATCH_INVALID;
    options.position = position;
    options.original_target = target;
    source = cg_battle_roster_character(&context->battle->roster, position, context->characters);
    owner = cg_character_pool_get(context->actors->characters, source);
    pet = cg_character_pool_pet_by_number(context->actors->characters, source);
    if (owner != NULL && owner->state.integers[0] == 1) options.source_job = owner->state.integers[50];
    else if (pet != NULL && pet->pet.fields[0] == 3) options.source_job = pet->pet.fields[50];
    else {
        enemy = cg_battle_enemy_get(actors->enemies, source);
        if (enemy == NULL) return CG_BATTLE_DISPATCH_INVALID;
        options.source_job = enemy->state.integers[50];
    }
    options.prepared = command->prepared;
    options.prepared->positions = command->workspace->targets;
    options.prepared->format = 0;
    return cg_battle_physical_command(&options, number, command->counter_limit,
                                        cg_battle_turn_target_slot(command->workspace, -1),
                                        command->preparation, command->experience, command->groups,
                                        command->tail, context->physical_result);
}

int cg_battle_dispatch_queue(const cg_battle_dispatch_queued_action *actions, size_t capacity,
                                int *count, const cg_battle_dispatch_context *context, size_t *processed)
{
    int status;
    int result = CG_BATTLE_DISPATCH_EXECUTED;

    if (count == NULL || processed == NULL || context == NULL) return CG_BATTLE_DISPATCH_INVALID;
    *processed = 0;
    while (*count > 0 && *processed < (size_t)*count) {
        if (actions == NULL || (size_t)*count > capacity) return CG_BATTLE_DISPATCH_INVALID;
        status = cg_battle_dispatch_queued(actions + *processed, context);
        ++*processed;
        if (status == CG_BATTLE_DISPATCH_INVALID) result = CG_BATTLE_DISPATCH_INVALID;
        else if (status == CG_BATTLE_DISPATCH_UNIMPLEMENTED && result != CG_BATTLE_DISPATCH_INVALID)
            result = CG_BATTLE_DISPATCH_UNIMPLEMENTED;
    }
    *count = 0;
    return result;
}

static int turn_action(int character, int position, const cg_battle_turn_order *order, size_t index,
                          const cg_battle_dispatch_combination_context *combination,
                          cg_battle_dispatch_combination_result *combined,
                          const cg_battle_dispatch_context *context,
                          const cg_battle_dispatch_queued_action *actions, size_t capacity,
                          int *count, size_t *processed)
{
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    size_t after;
    size_t member;
    int number;
    int remaining;
    int32_t amount;
    int before_status;
    int status;
    int after_status;

    if (context == NULL || context->battle == NULL || context->actors == NULL || count == NULL ||
        processed == NULL || context->secondary_factor == NULL || context->charge_actor == NULL ||
        cg_battle_actor_read(context->actors, character, &actor) != 1)
        return CG_BATTLE_DISPATCH_INVALID;
    *processed = 0;
    if (cg_battle_turn_secondary_factor(&context->battle->roster, position, context->characters,
                                        context->secondary_factor) < 0) return CG_BATTLE_DISPATCH_INVALID;
    context->battle->work_70 = -1;
    before_status = cg_battle_dispatch_queue(actions, capacity, count, context, processed);
    if (*count != 0) return CG_BATTLE_DISPATCH_INVALID;
    if (cg_battle_actor_read(context->actors, character, &actor) != 1) return CG_BATTLE_DISPATCH_INVALID;
    context->battle->work_70 = -1;
    if (cg_battle_character_read(context->characters, character, &view) == 1 && view.kind == 70) {
        if (context->guardian_appearance == NULL || context->guardian_appearance->battle != context->battle ||
            context->guardian_appearance->characters != context->characters ||
            context->guardian_appearance->output != context->output ||
            cg_battle_enemy_guardian_appearance(position, context->guardian_appearance) != 1)
            return CG_BATTLE_DISPATCH_INVALID;
    }
    after_status = CG_BATTLE_DISPATCH_EXECUTED;
    if (actor.action[0] == 11) {
        if (order == NULL || combination == NULL || combined == NULL)
            return before_status == CG_BATTLE_DISPATCH_INVALID ? before_status : CG_BATTLE_DISPATCH_UNIMPLEMENTED;
        if (combination->members == NULL || combination->members->action == NULL ||
            combination->members->action->battle != context->battle ||
            combination->members->action->targets == NULL ||
            combination->members->action->targets->characters != context->characters ||
            combination->members->action->targets->actors != context->actors ||
            combination->execution == NULL || combination->execution->output != context->output ||
            combination->execution->calculation == NULL ||
            combination->execution->calculation->secondary_factor != context->secondary_factor ||
            combination->execution->calculation->damage_factor != context->action_factor ||
            combination->secondary == NULL || combination->workspace == NULL ||
            combination->secondary->action != combination->members->action ||
            combination->secondary->action_factor != context->action_factor || combination->fever == NULL ||
            combination->fever->action != combination->members->action)
            return CG_BATTLE_DISPATCH_INVALID;
        status = cg_battle_dispatch_combination(order, index, actor.target[0], combination, combined);
        if (status == 1) {
            for (member = 0; member < combined->members.count; ++member) {
                number = cg_battle_roster_character(&context->battle->roster, combined->members.positions[member],
                                                       context->characters);
                if (cg_battle_character_read(context->characters, number, &view) != 1) continue;
                after_status = cg_battle_dispatch_queue(actions, capacity, count, context, &after);
                *processed += after;
                if (after_status < 0) break;
            }
            if (after_status >= 0) {
                for (member = 0; member < combined->members.count; ++member) {
                    number = cg_battle_roster_character(&context->battle->roster, combined->members.positions[member],
                                                           context->characters);
                    if (cg_battle_character_read(context->characters, number, &view) != 1 || view.type_state != 1) continue;
                    if (cg_battle_action_fever(combined->members.positions[member], 8, combination->fever, &amount) < 0)
                        return CG_BATTLE_DISPATCH_INVALID;
                }
                remaining = cg_battle_roster_count(&context->battle->roster, 1, context->characters);
                combined->suppress_secondary = remaining == 0;
                if (remaining < 0 || cg_battle_action_combination_advance(order, index, remaining == 0,
                    combination->workspace, combination->secondary, &combined->next_index) < 0)
                    return CG_BATTLE_DISPATCH_INVALID;
                *context->charge_actor = 0;
            }
        }
    } else {
        status = cg_battle_dispatch_character(character, position, context);
        after_status = cg_battle_dispatch_queue(actions, capacity, count, context, &after);
        *processed += after;
    }
    if (before_status == CG_BATTLE_DISPATCH_INVALID || status == CG_BATTLE_DISPATCH_INVALID ||
        after_status == CG_BATTLE_DISPATCH_INVALID) return CG_BATTLE_DISPATCH_INVALID;
    if (before_status == CG_BATTLE_DISPATCH_UNIMPLEMENTED || status == CG_BATTLE_DISPATCH_UNIMPLEMENTED ||
        after_status == CG_BATTLE_DISPATCH_UNIMPLEMENTED) return CG_BATTLE_DISPATCH_UNIMPLEMENTED;
    return status;
}

int cg_battle_dispatch_turn_action(int character, int position, const cg_battle_dispatch_context *context,
                                    const cg_battle_dispatch_queued_action *actions, size_t capacity,
                                    int *count, size_t *processed)
{
    return turn_action(character, position, NULL, 0, NULL, NULL, context, actions, capacity, count, processed);
}

int cg_battle_dispatch_order_action(const cg_battle_turn_order *order, size_t index,
                                      const cg_battle_dispatch_context *context,
                                      const cg_battle_dispatch_combination_context *combination,
                                      cg_battle_dispatch_combination_result *combined,
                                      const cg_battle_dispatch_queued_action *actions, size_t capacity,
                                      int *count, size_t *processed)
{
    int character;
    int position;

    if (order == NULL || order->count > 42 || index >= order->count || context == NULL ||
        context->battle == NULL || context->characters == NULL) return CG_BATTLE_DISPATCH_INVALID;
    character = order->actions[index].character;
    position = cg_battle_roster_position(&context->battle->roster, character, context->characters);
    return turn_action(character, position, order, index, combination, combined,
                           context, actions, capacity, count, processed);
}

static int same_queue(const cg_battle_action_position_queue *first, const cg_battle_action_position_queue *second)
{
    return first->positions == second->positions && first->count == second->count && first->capacity == second->capacity;
}

int cg_battle_dispatch_step(cg_battle_turn_order *order, size_t index,
                               const cg_battle_dispatch_step_context *context, cg_battle_dispatch_step_result *result)
{
    const cg_battle_action_context *action;
    const cg_battle_dispatch_context *dispatch;
    cg_battle_dispatch_context bound_dispatch;
    cg_battle_item_command_context bound_item;
    cg_battle_capture_context bound_capture;
    cg_battle_capture_execution_context bound_capture_execution;
    cg_battle_heal_execution_context bound_heal;
    char bound_heal_name[33];
    cg_battle_direct_death_context bound_direct_death;
    cg_battle_steal_execution_context bound_steal;
    cg_battle_steal_start_context bound_steal_start;
    cg_battle_steal_notifications bound_steal_notifications;
    cg_battle_extort_context bound_extort;
    cg_battle_steal_start_context bound_extort_start;
    cg_battle_magic_execution_context bound_magic;
    cg_battle_magic_calculation_context bound_magic_calculation;
    cg_battle_magic_start_context bound_magic_start;
    cg_battle_magic_weapon bound_magic_weapon;
    cg_battle_magic_equipment_context bound_magic_equipment;
    cg_battle_equipment_protection_context bound_magic_protection;
    char bound_magic_name[33];
    cg_battle_support_context bound_support;
    cg_battle_revive_context bound_revive;
    cg_battle_support_context bound_revive_command;
    cg_battle_status_skill_context bound_status_skill;
    cg_battle_support_context bound_status_skill_command;
    cg_battle_cure_context bound_cure;
    cg_battle_support_context bound_cure_command;
    cg_battle_reverse_context bound_reverse;
    cg_battle_support_context bound_reverse_command;
    cg_battle_forced_death_context bound_forced_death;
    cg_battle_support_context bound_forced_death_command;
    cg_battle_sacrifice_context bound_sacrifice;
    cg_battle_support_context bound_sacrifice_command;
    cg_battle_sacrifice_damage_context bound_sacrifice_damage;
    cg_battle_sacrifice_context bound_damage_sacrifice;
    cg_battle_support_context bound_damage_command;
    cg_battle_sacrifice_damage_context bound_direct_damage;
    cg_battle_sacrifice_damage_context bound_protected_damage[3];
    cg_battle_equipment_protection_context bound_damage_protection[3];
    cg_battle_random_effect_context bound_random_effect;
    cg_battle_random_sacrifice_context bound_random_sacrifice;
    cg_battle_sacrifice_context bound_direct_sacrifice;
    cg_battle_support_context bound_direct_command;
    cg_battle_support_context bound_summon_command;
    cg_battle_sabotage_command_context bound_sabotage;
    cg_battle_support_context bound_sabotage_command;
    cg_battle_aid_context bound_aid;
    cg_battle_support_context bound_aid_command;
    cg_battle_aid_context bound_surgery;
    cg_battle_support_context bound_surgery_command;
    cg_battle_instant_context bound_instant;
    cg_battle_support_context bound_instant_command;
    cg_battle_summon_context bound_summon;
    cg_battle_enemy_generation_access bound_summon_access;
    cg_battle_enemy_generation_context bound_summon_generation;
    const cg_battle_dispatch_combination_context *combination;
    const cg_battle_skill_experience_context *experience;
    cg_battle_action_finish_context finish;
    cg_battle_output *previous_death_talk;
    cg_battle_output *previous_deferred;
    cg_battle_output *deferred;
    size_t deferred_start;
    const cg_battle_action_position_queue *queues[3];
    int character;
    int position;
    int combined;
    int status;
    size_t i;
    size_t j;

    if (order == NULL || order->count > 42 || index >= order->count || context == NULL || result == NULL ||
        context->open == NULL || context->open->begin == NULL || context->open->begin->action == NULL ||
        context->dispatch == NULL || context->finish == NULL || context->close == NULL ||
        context->close->secondary == NULL || context->hit_counts == NULL || context->queued_count == NULL) return -1;
    action = context->open->begin->action;
    dispatch = context->dispatch;
    combination = context->combination;
    deferred = context->finish->deferred;
    if (action->output == NULL || deferred == NULL || deferred == action->output || deferred->data == NULL ||
        deferred->data == action->output->data || deferred->used >= deferred->capacity ||
        deferred->data[deferred->used] != '\0') return -1;
    if (action->targets == NULL || dispatch->battle != action->battle ||
        dispatch->characters != action->targets->characters || dispatch->actors != action->targets->actors ||
        dispatch->output != action->output || dispatch->action_factor != context->open->begin->action_factor ||
        dispatch->secondary_factor != context->open->begin->secondary_factor || dispatch->charge_actor == NULL ||
        dispatch->close_action == NULL || context->finish->action != action ||
        context->finish->hit_counts != context->hit_counts || context->close->secondary->action != action ||
        context->close->secondary->action_factor != dispatch->action_factor || context->close->workspace == NULL ||
        context->open->begin->animation == NULL) return -1;
    experience = action->experience;
    bound_dispatch = *dispatch;
    bound_dispatch.item_targets = action->targets;
    if (dispatch->item != NULL && context->finish->fever != NULL) {
        uint32_t now = context->finish->fever->current_time;

        bound_item = *dispatch->item;
        bound_item.projectile_time = now <= INT32_MAX ? (int32_t)now : -1 - (int32_t)(UINT32_MAX - now);
        bound_dispatch.item = &bound_item;
        if (bound_item.capture_execution != NULL && bound_item.capture_execution->capture != NULL) {
            bound_capture_execution = *bound_item.capture_execution;
            bound_capture = *bound_capture_execution.capture;
            bound_capture.current_time = bound_item.projectile_time;
            bound_capture_execution.capture = &bound_capture;
            bound_item.capture_execution = &bound_capture_execution;
        } else if (bound_item.capture != NULL) {
            bound_capture = *bound_item.capture;
            bound_capture.current_time = bound_item.projectile_time;
            bound_item.capture = &bound_capture;
        }
    }
    if (dispatch->summon != NULL && dispatch->summon->generate == cg_battle_enemy_summon_generate &&
        context->finish->fever != NULL) {
        const cg_battle_enemy_generation_access *access = dispatch->summon->context;

        if (access == NULL || access->generation == NULL) return -1;
        bound_summon_generation = *access->generation;
        bound_summon_generation.current_time = context->finish->fever->current_time;
        bound_summon_access = *access;
        bound_summon_access.generation = &bound_summon_generation;
        bound_summon = *dispatch->summon;
        bound_summon.context = &bound_summon_access;
        bound_dispatch.summon = &bound_summon;
    }
    dispatch = &bound_dispatch;
    if (dispatch->item != NULL && dispatch->item->capture_execution != NULL &&
        (experience == NULL || dispatch->item->capture_execution->experience != experience ||
         dispatch->item->capture_execution->output != dispatch->output)) return -1;
    if (dispatch->erosion != NULL && dispatch->erosion->hit_counts != context->hit_counts) return -1;
    if (dispatch->banish != NULL && dispatch->banish->hit_counts != context->hit_counts) return -1;
    if (dispatch->magic != NULL && (dispatch->magic->calculation == NULL ||
        dispatch->magic->calculation->position_values != context->hit_counts)) return -1;
    if (dispatch->treatment != NULL && (dispatch->treatment->fever == NULL ||
        dispatch->treatment->fever->action != action || dispatch->treatment_hits != context->hit_counts)) return -1;
    if (experience != NULL && (experience->updates != context->finish->updates.positions ||
        experience->update_count != context->finish->updates.count ||
        experience->update_capacity != context->finish->updates.capacity)) return -1;
    if (dispatch->physical != NULL && (dispatch->physical->groups == NULL ||
        dispatch->physical->groups->started != dispatch->close_action ||
        dispatch->physical->workspace != context->close->workspace || dispatch->physical->preparation == NULL ||
        dispatch->physical->preparation->calculation == NULL ||
        dispatch->physical->preparation->calculation->position_values != context->hit_counts)) return -1;
    if (combination != NULL && (combination->members == NULL || combination->members->action != action ||
        !same_queue(&combination->members->secondary, &context->finish->secondary) ||
        !same_queue(&combination->members->modifiers, &context->finish->modifiers) ||
        combination->workspace != context->close->workspace || combination->secondary != context->close->secondary ||
        combination->execution == NULL || combination->execution->calculation == NULL ||
        combination->execution->calculation->position_values != context->hit_counts)) return -1;
    queues[0] = &context->finish->updates;
    queues[1] = &context->finish->secondary;
    queues[2] = &context->finish->modifiers;
    for (i = 0; i < 3; ++i) {
        if (queues[i]->positions == NULL || queues[i]->count == NULL || queues[i]->capacity < 20) return -1;
        for (j = 0; j < i; ++j) {
            if (queues[i]->positions == queues[j]->positions || queues[i]->count == queues[j]->count) return -1;
        }
    }
    memset(result, 0, sizeof(*result));
    result->next_index = index + 1;
    for (i = 0; i < 3; ++i) {
        for (j = 0; j < 20; ++j) queues[i]->positions[j] = -1;
        *queues[i]->count = 0;
    }
    for (i = 0; i < 20; ++i) context->hit_counts[i] = 0;
    *context->open->begin->animation = 0;
    *dispatch->charge_actor = 1;
    *dispatch->close_action = 0;
    status = cg_battle_action_open(order, index, context->open);
    if (status <= 0) return status;
    bound_dispatch.rider_break_animation = *context->open->begin->animation;
    if (dispatch->physical != NULL && dispatch->physical->groups->header != NULL &&
        dispatch->physical->groups->header->weather_base != NULL) {
        *dispatch->physical->groups->header->weather_base = *context->open->begin->animation;
    }
    if (combination != NULL && combination->header != NULL && combination->header->weather_base != NULL) {
        *combination->header->weather_base = *context->open->begin->animation;
    }
    if (dispatch->support != NULL) {
        bound_support = *dispatch->support;
        bound_support.animation = *context->open->begin->animation;
        bound_dispatch.support = &bound_support;
    }
    if (dispatch->magic != NULL && dispatch->magic->calculation != NULL &&
        dispatch->magic->calculation->start != NULL) {
        bound_magic = *dispatch->magic;
        bound_magic_calculation = *bound_magic.calculation;
        bound_magic_start = *bound_magic_calculation.start;
        bound_magic_start.animation = *context->open->begin->animation;
        if (bound_magic_start.caster_name == NULL &&
            (action->battle->magic_flags & UINT32_C(0x10)) != 0 && action->battle->magic_duration > 0) {
            cg_battle_ai_actor caster;

            if (cg_battle_ai_read_actor(order->actions[index].character,
                context->open->begin->weapons, &caster) != 1) return -1;
            memcpy(bound_magic_name, caster.name, 32);
            bound_magic_name[32] = '\0';
            bound_magic_start.caster_name = bound_magic_name;
        }
        bound_magic_weapon.animation = *context->open->begin->animation;
        if (cg_battle_magic_weapon_read(order->actions[index].character,
            context->open->begin->weapons, &bound_magic_weapon) != 1) return -1;
        bound_magic_calculation.weapon = &bound_magic_weapon;
        bound_magic_calculation.start = &bound_magic_start;
        bound_magic.calculation = &bound_magic_calculation;
        if (bound_magic.equipment != NULL && bound_magic.equipment->protection != NULL &&
            context->finish->fever != NULL) {
            uint32_t now = context->finish->fever->current_time;

            bound_magic_equipment = *bound_magic.equipment;
            bound_magic_protection = *bound_magic_equipment.protection;
            bound_magic_protection.current_time = now <= INT32_MAX ? (int32_t)now : -1 - (int32_t)(UINT32_MAX - now);
            bound_magic_equipment.protection = &bound_magic_protection;
            bound_magic.equipment = &bound_magic_equipment;
        }
        bound_dispatch.magic = &bound_magic;
    }
    if (dispatch->steal != NULL && dispatch->steal->start != NULL) {
        bound_steal = *dispatch->steal;
        bound_steal_start = *bound_steal.start;
        bound_steal_start.header_value = *context->open->begin->animation;
        if (bound_steal_start.chat != NULL && bound_steal.notifications != NULL &&
            bound_steal.notifications->chat == bound_steal_start.chat) {
            bound_steal_notifications = *bound_steal.notifications;
            bound_steal_notifications.chat = deferred;
            bound_steal_start.chat = deferred;
            bound_steal.notifications = &bound_steal_notifications;
        }
        bound_steal.start = &bound_steal_start;
        bound_dispatch.steal = &bound_steal;
    }
    if (dispatch->extort != NULL && dispatch->extort->start != NULL) {
        bound_extort = *dispatch->extort;
        bound_extort_start = *bound_extort.start;
        bound_extort_start.header_value = *context->open->begin->animation;
        if (bound_extort_start.chat != NULL) bound_extort_start.chat = deferred;
        bound_extort.start = &bound_extort_start;
        bound_dispatch.extort = &bound_extort;
    }
    if (dispatch->direct_death != NULL) {
        bound_direct_death = *dispatch->direct_death;
        bound_direct_death.animation = *context->open->begin->animation;
        bound_dispatch.direct_death = &bound_direct_death;
    }
    if (dispatch->heal != NULL) {
        bound_heal = *dispatch->heal;
        bound_heal.animation = *context->open->begin->animation;
        if (bound_heal.caster_name == NULL &&
            (action->battle->magic_flags & UINT32_C(0x10)) != 0 && action->battle->magic_duration > 0) {
            cg_battle_ai_actor caster;

            if (cg_battle_ai_read_actor(order->actions[index].character,
                context->open->begin->weapons, &caster) != 1) return -1;
            memcpy(bound_heal_name, caster.name, 32);
            bound_heal_name[32] = '\0';
            bound_heal.caster_name = bound_heal_name;
        }
        bound_dispatch.heal = &bound_heal;
    }
    if (dispatch->status_skill != NULL && dispatch->status_skill->command != NULL) {
        bound_status_skill = *dispatch->status_skill;
        bound_status_skill_command = *bound_status_skill.command;
        bound_status_skill_command.animation = *context->open->begin->animation;
        bound_status_skill.command = &bound_status_skill_command;
        bound_dispatch.status_skill = &bound_status_skill;
    }
    if (dispatch->cure != NULL && dispatch->cure->command != NULL) {
        bound_cure = *dispatch->cure;
        bound_cure_command = *bound_cure.command;
        bound_cure_command.animation = *context->open->begin->animation;
        bound_cure.command = &bound_cure_command;
        bound_dispatch.cure = &bound_cure;
    }
    if (dispatch->reverse != NULL && dispatch->reverse->command != NULL) {
        bound_reverse = *dispatch->reverse;
        bound_reverse_command = *bound_reverse.command;
        bound_reverse_command.animation = *context->open->begin->animation;
        bound_reverse.command = &bound_reverse_command;
        bound_dispatch.reverse = &bound_reverse;
    }
    if (dispatch->forced_death != NULL && dispatch->forced_death->command != NULL) {
        bound_forced_death = *dispatch->forced_death;
        bound_forced_death_command = *bound_forced_death.command;
        bound_forced_death_command.animation = *context->open->begin->animation;
        bound_forced_death.command = &bound_forced_death_command;
        bound_dispatch.forced_death = &bound_forced_death;
    }
    if (dispatch->sacrifice != NULL && dispatch->sacrifice->command != NULL) {
        bound_sacrifice = *dispatch->sacrifice;
        bound_sacrifice_command = *bound_sacrifice.command;
        bound_sacrifice_command.animation = *context->open->begin->animation;
        bound_sacrifice.command = &bound_sacrifice_command;
        bound_dispatch.sacrifice = &bound_sacrifice;
    }
    if (dispatch->sacrifice_damage != NULL && dispatch->sacrifice_damage->sacrifice != NULL &&
        dispatch->sacrifice_damage->sacrifice->command != NULL) {
        bound_sacrifice_damage = *dispatch->sacrifice_damage;
        bound_damage_sacrifice = *bound_sacrifice_damage.sacrifice;
        bound_damage_command = *bound_damage_sacrifice.command;
        bound_damage_command.animation = *context->open->begin->animation;
        bound_damage_sacrifice.command = &bound_damage_command;
        bound_sacrifice_damage.sacrifice = &bound_damage_sacrifice;
        bound_dispatch.sacrifice_damage = &bound_sacrifice_damage;
    }
    if (dispatch->direct_damage != NULL && dispatch->direct_damage->sacrifice != NULL &&
        dispatch->direct_damage->sacrifice->command != NULL) {
        bound_direct_damage = *dispatch->direct_damage;
        bound_direct_sacrifice = *bound_direct_damage.sacrifice;
        bound_direct_command = *bound_direct_sacrifice.command;
        bound_direct_command.animation = *context->open->begin->animation;
        bound_direct_sacrifice.command = &bound_direct_command;
        bound_direct_damage.sacrifice = &bound_direct_sacrifice;
        bound_dispatch.direct_damage = &bound_direct_damage;
    }
    if (dispatch->summon != NULL && dispatch->summon->command != NULL) {
        bound_summon = *dispatch->summon;
        bound_summon_command = *bound_summon.command;
        bound_summon_command.animation = *context->open->begin->animation;
        bound_summon.command = &bound_summon_command;
        bound_dispatch.summon = &bound_summon;
    }
    if (dispatch->sabotage != NULL && dispatch->sabotage->command != NULL) {
        bound_sabotage = *dispatch->sabotage;
        bound_sabotage_command = *bound_sabotage.command;
        bound_sabotage_command.animation = *context->open->begin->animation;
        bound_sabotage.command = &bound_sabotage_command;
        bound_dispatch.sabotage = &bound_sabotage;
    }
    if (dispatch->aid != NULL && dispatch->aid->command != NULL) {
        bound_aid = *dispatch->aid;
        bound_aid_command = *bound_aid.command;
        bound_aid_command.animation = *context->open->begin->animation;
        bound_aid.command = &bound_aid_command;
        bound_dispatch.aid = &bound_aid;
    }
    if (dispatch->surgery != NULL && dispatch->surgery->command != NULL) {
        bound_surgery = *dispatch->surgery;
        bound_surgery_command = *bound_surgery.command;
        bound_surgery_command.animation = *context->open->begin->animation;
        bound_surgery.command = &bound_surgery_command;
        bound_dispatch.surgery = &bound_surgery;
    }
    if (dispatch->instant != NULL && dispatch->instant->command != NULL) {
        bound_instant = *dispatch->instant;
        bound_instant_command = *bound_instant.command;
        bound_instant_command.animation = *context->open->begin->animation;
        bound_instant.command = &bound_instant_command;
        bound_dispatch.instant = &bound_instant;
    }
    if (dispatch->revive != NULL && dispatch->revive->command != NULL) {
        bound_revive = *dispatch->revive;
        bound_revive_command = *bound_revive.command;
        bound_revive_command.animation = *context->open->begin->animation;
        bound_revive.command = &bound_revive_command;
        bound_dispatch.revive = &bound_revive;
    }
    if (context->finish->fever != NULL) {
        const cg_battle_sacrifice_damage_context *damages[3] = {
            bound_dispatch.sacrifice_damage, bound_dispatch.direct_damage,
            bound_dispatch.random_effect != NULL && bound_dispatch.random_effect->sacrifice != NULL ?
                bound_dispatch.random_effect->sacrifice->damage : NULL
        };
        uint32_t now = context->finish->fever->current_time;
        size_t i;

        for (i = 0; i < 3; ++i) {
            if (damages[i] == NULL || damages[i]->protection == NULL) continue;
            bound_protected_damage[i] = *damages[i];
            bound_damage_protection[i] = *damages[i]->protection;
            bound_damage_protection[i].current_time = now <= INT32_MAX ? (int32_t)now : -1 - (int32_t)(UINT32_MAX - now);
            bound_protected_damage[i].protection = &bound_damage_protection[i];
            if (i == 0) bound_dispatch.sacrifice_damage = &bound_protected_damage[i];
            else if (i == 1) bound_dispatch.direct_damage = &bound_protected_damage[i];
            else {
                bound_random_effect = *bound_dispatch.random_effect;
                bound_random_sacrifice = *bound_random_effect.sacrifice;
                bound_random_sacrifice.damage = &bound_protected_damage[i];
                bound_random_effect.sacrifice = &bound_random_sacrifice;
                bound_dispatch.random_effect = &bound_random_effect;
            }
        }
    }
    character = order->actions[index].character;
    position = cg_battle_roster_position(&action->battle->roster, character, action->targets->characters);
    deferred_start = deferred->used;
    previous_death_talk = action->battle->action_death_talk;
    previous_deferred = action->output->deferred;
    action->battle->action_death_talk = deferred;
    action->output->deferred = deferred;
    status = cg_battle_dispatch_order_action(order, index, dispatch, combination, &result->combination,
                                               context->queued, context->queued_capacity, context->queued_count,
                                               &result->queued_processed);
    action->battle->action_death_talk = previous_death_talk;
    action->output->deferred = previous_deferred;
    result->dispatched = status;
    if (status < 0 || status == 2) {
        deferred->used = deferred_start;
        deferred->data[deferred_start] = '\0';
    }
    if (status < 0) return status;
    if (status == 2) {
        result->retry = 1;
        result->next_index = index;
        return 2;
    }
    combined = result->combination.members.count != 0 && status == 1;
    if (combined) result->next_index = result->combination.next_index;
    finish = *context->finish;
    finish.charge_actor = *dispatch->charge_actor;
    finish.original_position = position;
    status = cg_battle_action_finish(character, *dispatch->close_action, &finish, &result->finish);
    if (status < 0) {
        if (deferred->used > deferred_start) {
            deferred->used = deferred_start;
            deferred->data[deferred_start] = '\0';
        }
        return status;
    }
    status = cg_battle_action_close(order, result->next_index - 1, character,
            combined ? result->combination.suppress_secondary : 0, context->close, &result->close);
    if (status < 0) return status;
    return 1;
}

int cg_battle_dispatch_order(cg_battle_turn_order *order, const cg_battle_dispatch_step_context *context,
                                cg_battle_dispatch_order_result *result)
{
    size_t index = 0;
    size_t i;
    int status;

    if (order == NULL || order->count > 42 || context == NULL || context->finish == NULL ||
        context->finish->position_counts == NULL || context->hit_counts == context->finish->position_counts ||
        result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    for (i = 0; i < 20; ++i) context->finish->position_counts[i] = 0;
    while (index < order->count) {
        status = cg_battle_dispatch_step(order, index, context, &result->last);
        ++result->attempts;
        if (status < 0) return status;
        if (status == 2) {
            if (!result->last.retry || result->last.next_index != index) return -1;
            ++result->retries;
            continue;
        }
        if (result->last.next_index <= index || result->last.next_index > order->count) return -1;
        if (status == 0) ++result->skipped;
        else ++result->completed;
        index = result->last.next_index;
        result->next_index = index;
        result->stop = result->last.close.stop;
        if (result->stop != 0) break;
    }
    return 1;
}

int cg_battle_dispatch_finalize(const cg_battle_turn_order *order,
                                   const cg_battle_dispatch_finalize_context *context,
                                   cg_battle_dispatch_finalize_result *result)
{
    const cg_battle_action_context *action;
    const cg_battle_runtime_context *runtime;
    cg_battle_runtime *watching;
    cg_battle_character_view view;
    int character;
    int watcher;
    int slot;
    int flushed;
    size_t i;

    if (order == NULL || order->player_count > 20 || context == NULL || result == NULL ||
        context->end == NULL || context->end->treatment == NULL || context->end->treatment->fever == NULL ||
        context->ai == NULL || context->talk == NULL || context->runtime == NULL ||
        context->transcript == NULL || context->flush == NULL || context->deliver == NULL) return -1;
    action = context->end->treatment->fever->action;
    runtime = context->runtime;
    if (action == NULL || action->battle == NULL || action->targets == NULL ||
        context->ai->battle != action->battle || context->ai->characters != action->targets->characters ||
        action->output == NULL || context->talk->output != action->output ||
        runtime->characters != action->targets->characters ||
        (runtime->count != 0 && runtime->battles == NULL) || context->transcript == action->output ||
        context->transcript->data == NULL || context->transcript->data == action->output->data ||
        context->transcript->used >= context->transcript->capacity ||
        context->transcript->data[context->transcript->used] != '\0') return -1;
    memset(result, 0, sizeof(*result));
    if (cg_battle_action_end(context->end, &result->end) < 0) return -1;
    if (result->end.treatments_disabled == 0) {
        result->talk = cg_battle_ai_talk_side(2, context->ai, context->talk);
        if (result->talk < 0) return -1;
    }
    if (result->talk != 0) {
        flushed = context->flush(context->flush_context);
        if (flushed == CG_BATTLE_OUTPUT_TRANSCRIPT_FULL) {
            action->output->used = 0;
            action->output->data[0] = '\0';
        } else if (flushed != 1) return -1;
    }
    flushed = context->flush(context->flush_context);
    if ((flushed != 1 && flushed != CG_BATTLE_OUTPUT_TRANSCRIPT_FULL) || context->transcript->data == NULL ||
        context->transcript->used >= context->transcript->capacity ||
        context->transcript->data[context->transcript->used] != '\0') return -1;
    for (i = 0; i < order->player_count; ++i) {
        character = order->players[i];
        if (cg_battle_character_read(action->targets->characters, character, &view) != 1 || view.state == 5) continue;
        if (context->deliver(context->deliver_context, character, context->transcript->data) == 1)
            ++result->recipients;
    }
    watcher = action->battle->watcher;
    while (watcher >= 0 && (size_t)watcher < runtime->count) {
        if (++result->watchers > runtime->count) return -1;
        watching = runtime->battles + watcher;
        for (slot = 0; slot < 10; ++slot) {
            character = watching->roster.entries[0][slot].character;
            if (cg_battle_character_read(action->targets->characters, character, &view) != 1) continue;
            if (context->deliver(context->deliver_context, character, context->transcript->data) == 1)
                ++result->recipients;
        }
        watching->phase = 10;
        watcher = watching->watcher;
    }
    action->battle->side_flags[0] &= ~UINT32_C(1);
    action->battle->side_flags[1] &= ~UINT32_C(1);
    return 1;
}

int cg_battle_dispatch_bind_output(cg_battle_output_flush_context *storage,
                                      cg_battle_action_open_context *open, cg_battle_action_finish_context *finish,
                                      cg_battle_action_close_context *close, cg_battle_dispatch_finalize_context *finalize,
                                      cg_battle_combination_members_context *members)
{
    const cg_battle_action_context *action;

    if (storage == NULL || open == NULL || open->begin == NULL || finish == NULL ||
        close == NULL || close->secondary == NULL || finalize == NULL || finalize->end == NULL ||
        finalize->end->treatment == NULL || finalize->end->treatment->fever == NULL) return 0;
    action = open->begin->action;
    if (action == NULL || action->output == NULL || finish->action != action || close->secondary->action != action ||
        finalize->end->treatment->fever->action != action || finalize->transcript == NULL ||
        finalize->transcript == action->output ||
        (storage->source != NULL && storage->source != action->output) ||
        (storage->transcript != NULL && storage->transcript != finalize->transcript) ||
        (open->context != NULL && open->context != storage) ||
        (finish->context != NULL && finish->context != storage) ||
        (close->context != NULL && close->context != storage) ||
        (finalize->flush_context != NULL && finalize->flush_context != storage) ||
        (open->flush != NULL && open->flush != cg_battle_output_flush) ||
        (finish->flush != NULL && finish->flush != cg_battle_output_flush) ||
        (close->flush != NULL && close->flush != cg_battle_output_flush) ||
        (finalize->flush != NULL && finalize->flush != cg_battle_output_flush)) return 0;
    if (members != NULL && (members->action != action ||
        (members->context != NULL && members->context != storage) ||
        (members->flush != NULL && members->flush != cg_battle_output_flush))) return 0;
    storage->source = action->output;
    storage->transcript = finalize->transcript;
    open->flush = finish->flush = close->flush = finalize->flush = cg_battle_output_flush;
    open->context = finish->context = close->context = finalize->flush_context = storage;
    if (members != NULL) {
        members->flush = cg_battle_output_flush;
        members->context = storage;
    }
    return 1;
}

static int collect_guardians(cg_battle_turn_order *order, const cg_battle_dispatch_turn_context *context, int *count)
{
    const cg_battle_dispatch_guardian_context *options = context->guardians;
    const cg_battle_action_context *action = context->step->open->begin->action;
    cg_battle_guild_selection selected;
    cg_battle_enemy *enemy;
    cg_battle_turn_action current;
    cg_battle_actor_state actor;
    cg_battle_effects effects;
    cg_battle_character_view player;
    cg_battle_character_view mount;
    cg_battle_character_view owner;
    int side;
    int slot;
    int number;
    int status;

    *count = 0;
    if ((action->battle->skill_flags & UINT32_C(0x10)) == 0) return 1;
    if (options == NULL || options->guild == NULL || options->generation == NULL || options->source == NULL ||
        options->commands == NULL || options->guild->battle != action->battle ||
        options->guild->characters != action->targets->characters ||
        options->commands->actors.battle != action->battle ||
        options->commands->actors.characters != action->targets->characters ||
        options->commands->actors.actors != action->targets->actors ||
        options->generation->store != context->step->finish->fever->enemies ||
        options->generation != context->step->finish->guardians ||
        context->step->dispatch->guardian_appearance == NULL ||
        context->step->dispatch->guardian_appearance->store != options->generation->store ||
        context->step->dispatch->guardian_appearance->definitions != options->source->definitions) return -1;
    if (action->battle->round == 2) {
        for (side = 0; side < 2; ++side) {
            for (slot = 0; slot < 5; ++slot) {
                number = action->battle->roster.entries[side][slot].character;
                if (cg_battle_character_read(action->targets->characters, number, &player) != 1 ||
                    player.kind != 1) continue;
                if (player.mounted) {
                    if (cg_battle_character_read(action->targets->characters, player.mount, &mount) != 1) continue;
                    if (mount.kind == 3 &&
                        (cg_battle_character_read(action->targets->characters, mount.owner, &owner) != 1 ||
                         (owner.flags & UINT32_C(1)) != 0)) continue;
                }
                if (cg_battle_guild_enter(number, side, slot, options->guild) != 1) return -1;
            }
        }
    }
    for (side = 0; side < 2; ++side) {
        status = cg_battle_guild_select(side, options->guild, options->source->random,
                                           options->source->random_context, &selected);
        if (status < 0) return -1;
        if (status == 0) continue;
        if (order->count >= 42) return -1;
        status = cg_battle_enemy_guardian_generate(options->generation, selected.guardian, options->source, &number);
        if (status < 0) return -1;
        if (status == 0) continue;
        if (cg_battle_guild_place(side, number, &selected, options->guild) != 1) {
            options->generation->release(options->generation->context, number);
            return -1;
        }
        enemy = cg_battle_enemy_get(options->generation->store, number);
        if (enemy == NULL) return -1;
        enemy->work_820 = &action->battle->roster.entries[side][10];
        if (cg_battle_actor_read(action->targets->actors, number, &actor) != 1) return -1;
        actor.battle = action->battle->number;
        actor.side = side;
        actor.flags = 0;
        if (cg_battle_actor_write(action->targets->actors, number, &actor) != 1 ||
            cg_battle_ai_guardian_command(50 + side, options->commands) != 1) return -1;
        memset(&current, 0, sizeof(current));
        current.character = number;
        current.side = side;
        current.position = side + 10;
        current.side_flags = action->battle->side_flags[side];
        cg_battle_entry_effects(&action->battle->roster.entries[side][10], &effects);
        if (!cg_battle_actor_action_speed(action->targets->actors, number, 0, order->mode,
                                             &effects, context->collection->speed, &current.speed) ||
            cg_battle_guild_consume(side, &selected, options->guild) != 1) return -1;
        order->actions[order->count++] = current;
        ++*count;
    }
    return 1;
}

static int release_pending_guardians(cg_battle_runtime *battle, const cg_battle_dispatch_guardian_context *options)
{
    int side;
    int result = 1;

    if (options == NULL || options->generation == NULL || options->generation->release == NULL) return 1;
    for (side = 0; side < 2; ++side) {
        cg_battle_entry *entry = &battle->roster.entries[side][10];
        cg_battle_enemy *enemy = cg_battle_enemy_get(options->generation->store, entry->character);

        if (enemy == NULL || enemy->state.integers[0] != 70) continue;
        if (options->generation->release(options->generation->context, enemy->number) != 1) {
            result = -1;
            continue;
        }
        enemy->active = 0;
        cg_battle_entry_reset(entry);
    }
    return result;
}

int cg_battle_dispatch_turn(cg_battle_turn_order *order, const cg_battle_dispatch_turn_context *context,
                               cg_battle_dispatch_turn_result *result)
{
    const cg_battle_dispatch_step_context *step;
    const cg_battle_dispatch_finalize_context *finalize;
    const cg_battle_action_context *action;
    cg_battle_action_position_queue updates;
    cg_battle_output *output;
    cg_battle_output *deferred;
    cg_battle_output *transcript;
    size_t i;
    int status;

    if (order == NULL || context == NULL || result == NULL || context->collection == NULL ||
        context->step == NULL || context->finalize == NULL) return -1;
    step = context->step;
    finalize = context->finalize;
    if (step->open == NULL || step->open->begin == NULL || step->dispatch == NULL || step->finish == NULL ||
        step->close == NULL || step->close->workspace == NULL || step->queued_count == NULL ||
        finalize->end == NULL || finalize->end->treatment == NULL || finalize->end->treatment->fever == NULL ||
        finalize->ai == NULL || finalize->talk == NULL || finalize->transcript == NULL) return -1;
    action = step->open->begin->action;
    if (action == NULL || action->battle == NULL || action->targets == NULL || action->output == NULL ||
        step->finish->action != action || step->dispatch->battle != action->battle ||
        context->collection->characters != action->targets->characters ||
        context->collection->actors != action->targets->actors ||
        finalize->end->treatment->fever != step->finish->fever || step->finish->fever == NULL ||
        step->finish->fever->action != action || finalize->end->riding != step->finish->riding ||
        finalize->end->position_counts != step->finish->position_counts ||
        finalize->ai->battle != action->battle || finalize->ai->characters != action->targets->characters ||
        finalize->talk->output != action->output || finalize->flush != step->open->flush ||
        finalize->flush_context != step->open->context || finalize->flush != step->finish->flush ||
        finalize->flush_context != step->finish->context || finalize->flush != step->close->flush ||
        finalize->flush_context != step->close->context || step->dispatch->action_factor == NULL ||
        step->dispatch->action_factor != step->open->begin->action_factor) return -1;
    output = action->output;
    deferred = step->finish->deferred;
    transcript = finalize->transcript;
    updates = step->finish->updates;
    if (output->data == NULL || output->capacity < 3 || deferred == NULL || deferred->data == NULL ||
        deferred->capacity == 0 || transcript->data == NULL || transcript->capacity == 0 ||
        output == deferred || output == transcript || deferred == transcript ||
        output->data == deferred->data || output->data == transcript->data || deferred->data == transcript->data ||
        updates.positions == NULL || updates.capacity < 20 || updates.count == NULL ||
        (action->experience != NULL && (action->experience->updates != updates.positions ||
            action->experience->update_count != updates.count ||
            action->experience->update_capacity != updates.capacity))) return -1;
    memset(result, 0, sizeof(*result));
    *step->queued_count = 0;
    *updates.count = 0;
    for (i = 0; i < 20; ++i) updates.positions[i] = -1;
    if (!cg_battle_turn_collect(&action->battle->roster, action->battle->type, action->battle->round,
            action->battle->side_flags, context->override_mode, context->mode_chance, context->collection, order)) return -1;
    if (collect_guardians(order, context, &result->guardians) < 0) goto failed;
    result->riding_experience = cg_battle_action_riding_prepare(step->finish->fever,
                                        context->riding_experience, &result->riding_duration);
    if (result->riding_experience < 0) goto failed;
    memcpy(output->data, "M|", 3);
    output->used = 2;
    deferred->data[0] = transcript->data[0] = '\0';
    deferred->used = transcript->used = 0;
    result->opening_talk = cg_battle_ai_talk_side(1, finalize->ai, finalize->talk);
    if (result->opening_talk < 0 || cg_battle_action_prepare_order(order, step->close->workspace, action,
            step->finish->fever->enemies, step->dispatch->action_factor) < 0) goto failed;
    result->updates = cg_battle_output_sup(output, updates.positions, updates.capacity, updates.count);
    if (result->updates < 0) goto failed;
    status = cg_battle_dispatch_order(order, step, &result->order);
    if (release_pending_guardians(action->battle, context->guardians) < 0) return -1;
    if (status < 0 && status != CG_BATTLE_OUTPUT_TRANSCRIPT_FULL) return status;
    return cg_battle_dispatch_finalize(order, finalize, &result->finalize);

failed:
    release_pending_guardians(action->battle, context->guardians);
    return -1;
}

int cg_battle_dispatch_set_time(cg_battle_dispatch_execution_context *context, uint32_t current_time)
{
    const cg_battle_action_context *action;

    if (context == NULL || context->turn == NULL || context->turn->step == NULL ||
        context->turn->step->finish == NULL || context->fever == NULL ||
        context->turn->step->finish->fever != context->fever) return 0;
    action = context->turn->step->finish->action;
    if (action == NULL || context->fever->action != action || action->experience != context->experience) return 0;
    context->current_time = current_time;
    if (context->time_mirror != NULL) *context->time_mirror = current_time;
    context->fever->current_time = current_time;
    if (context->experience != NULL) context->experience->current_time = current_time;
    return 1;
}

int cg_battle_dispatch_bind_ai_clock(cg_battle_dispatch_execution_context *context, cg_battle_ai_context *ai)
{
    const cg_battle_action_context *action;
    uint32_t *clock;

    if (context == NULL || ai == NULL || context->turn == NULL || context->turn->step == NULL ||
        context->turn->step->finish == NULL) return 0;
    clock = context->time_mirror != NULL ? context->time_mirror : &context->current_time;
    if (ai->clock != NULL && ai->clock != clock && ai->clock != &context->current_time) return 0;
    action = context->turn->step->finish->action;
    if (action == NULL || action->targets == NULL || ai->battle != action->battle ||
        ai->characters != action->targets->characters || ai->actors != action->targets->actors) return 0;
    ai->clock = clock;
    return 1;
}

int cg_battle_dispatch_execute(void *context, int battle)
{
    cg_battle_dispatch_execution_context *access = context;
    const cg_battle_action_context *action;

    if (access == NULL || access->turn == NULL || access->order == NULL || access->result == NULL ||
        access->turn->step == NULL || access->turn->step->open == NULL ||
        access->turn->step->open->begin == NULL) return 0;
    action = access->turn->step->open->begin->action;
    if (action == NULL || action->battle == NULL || action->battle->number != battle ||
        !action->battle->active) return 0;
    return cg_battle_dispatch_turn(access->order, access->turn, access->result) == 1;
}

int cg_battle_dispatch_queued(const cg_battle_dispatch_queued_action *action,
                                const cg_battle_dispatch_context *context)
{
    cg_battle_dispatch_context dispatch;
    cg_battle_actor_state saved;
    cg_battle_actor_state current;
    int position;
    int status;

    if (action == NULL || context == NULL || context->battle == NULL || context->characters == NULL ||
        context->actors == NULL || context->characters->characters != context->actors->characters ||
        cg_battle_actor_read(context->actors, action->character, &saved) != 1)
        return CG_BATTLE_DISPATCH_INVALID;
    current = saved;
    current.action[0] = action->action;
    current.target[0] = action->target;
    current.tech[0] = action->tech;
    if (cg_battle_actor_write(context->actors, action->character, &current) != 1)
        return CG_BATTLE_DISPATCH_INVALID;
    dispatch = *context;
    position = cg_battle_roster_position(&context->battle->roster, action->character, context->characters);
    status = cg_battle_dispatch_character(action->character, position, &dispatch);
    if (cg_battle_actor_read(context->actors, action->character, &current) != 1)
        return CG_BATTLE_DISPATCH_INVALID;
    current.action[0] = saved.action[0];
    current.target[0] = saved.target[0];
    current.tech[0] = saved.tech[0];
    if (cg_battle_actor_write(context->actors, action->character, &current) != 1)
        return CG_BATTLE_DISPATCH_INVALID;
    return status;
}

int cg_battle_dispatch_bind_sabotage_counter(cg_battle_physical_counter_execution_context *counter,
                                                cg_battle_sabotage_command_context *sabotage)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_support_context *command;
    const cg_battle_equipment_flag_context *types;

    if (counter == NULL || counter->calculation == NULL || sabotage == NULL || sabotage->command == NULL ||
        sabotage->equipment == NULL || sabotage->equipment->types == NULL ||
        sabotage->equipment->removal == NULL || sabotage->equipment->protection == NULL ||
        sabotage->snapshot == NULL) return 0;
    actors = counter->calculation->actors;
    command = sabotage->command;
    types = sabotage->equipment->types;
    if (actors == NULL || actors->battle == NULL || actors->targets == NULL || actors->skills == NULL ||
        actors->skills->actors == NULL || actors->targets->characters == NULL ||
        actors->targets->roster != &actors->battle->roster || actors->targets->actors != actors->skills->actors ||
        actors->targets->characters->characters != actors->skills->actors->characters ||
        command->battle != actors->battle || command->targets != actors->targets || command->skills != actors->skills ||
        command->output == NULL || command->output != counter->output ||
        types->characters != actors->skills->actors->characters || types->enemies != actors->enemies ||
        types->items != actors->items || sabotage->equipment->removal->skills != actors->skills ||
        sabotage->equipment->removal->enemies != actors->enemies ||
        sabotage->equipment->removal->items != actors->items ||
        sabotage->equipment->protection->characters != types->characters ||
        sabotage->equipment->protection->enemies != actors->enemies ||
        sabotage->equipment->protection->items != actors->items ||
        sabotage->snapshot->roster != &actors->battle->roster ||
        sabotage->snapshot->characters != actors->targets->characters ||
        sabotage->snapshot->enemies != actors->enemies || sabotage->snapshot->output != counter->output) return 0;
    sabotage->counter = cg_battle_physical_counter_callback;
    sabotage->counter_context = counter;
    return 1;
}

int cg_battle_dispatch_action(int position, const cg_battle_dispatch_context *context)
{
    int number;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->actors == NULL || context->characters->characters != context->actors->characters)
        return CG_BATTLE_DISPATCH_INVALID;
    number = cg_battle_roster_character(&context->battle->roster, position, context->characters);
    return cg_battle_dispatch_character(number, position, context);
}

int cg_battle_dispatch_bind_treatment(cg_battle_dispatch_context *context,
                                         const cg_battle_action_treatment_context *treatment,
                                         int32_t hit_counts[20])
{
    const cg_battle_action_context *action;

    if (context == NULL || treatment == NULL || treatment->fever == NULL ||
        treatment->appearance == NULL || hit_counts == NULL) return 0;
    action = treatment->fever->action;
    if (action == NULL || action->targets == NULL || action->battle != context->battle ||
        action->targets->characters != context->characters || action->targets->actors != context->actors ||
        action->output != context->output ||
        (context->treatment != NULL && context->treatment != treatment) ||
        (context->treatment_hits != NULL && context->treatment_hits != hit_counts)) return 0;
    context->treatment = treatment;
    context->treatment_hits = hit_counts;
    return 1;
}

int cg_battle_dispatch_character(int number, int position, const cg_battle_dispatch_context *context)
{
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_riding_separation_result separated;
    cg_battle_entry *entry;
    cg_battle_character_view mount;
    int occupant;
    int slot;
    int status;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->actors == NULL || context->characters->characters != context->actors->characters)
        return CG_BATTLE_DISPATCH_INVALID;
    if (number < 0 || cg_battle_actor_read(context->actors, number, &actor) != 1)
        return CG_BATTLE_DISPATCH_SKIPPED;
    switch (actor.action[0]) {
    case 2602:
        if (context->support == NULL || context->support->battle != context->battle ||
            context->support->skills == NULL || context->support->skills->actors != context->actors ||
            context->support->targets == NULL || context->support->targets->characters != context->characters ||
            context->support->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_barrier(position, context->support);
    case 2601:
        if (context->banish == NULL || context->banish->command == NULL ||
            context->banish->command->battle != context->battle || context->banish->command->skills == NULL ||
            context->banish->command->skills->actors != context->actors || context->banish->command->targets == NULL ||
            context->banish->command->targets->characters != context->characters ||
            context->banish->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_banish(position, context->banish);
    case 2600:
        if (context->erosion == NULL || context->erosion->command == NULL ||
            context->erosion->command->battle != context->battle || context->erosion->command->skills == NULL ||
            context->erosion->command->skills->actors != context->actors || context->erosion->command->targets == NULL ||
            context->erosion->command->targets->characters != context->characters ||
            context->erosion->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_erosion(position, context->erosion);
    case 2507:
        if (cg_battle_character_read(context->characters, number, &view) != 1)
            return CG_BATTLE_DISPATCH_SKIPPED;
        if (view.kind == 1) {
            if (context->mount == NULL || context->mount->entry == NULL ||
                context->mount->entry->battle != context->battle ||
                context->mount->entry->characters != context->characters ||
                context->mount->entry->actors != context->actors || context->mount->output != context->output)
                return CG_BATTLE_DISPATCH_INVALID;
            return cg_battle_entry_mount(position, context->mount);
        }
        if (view.kind != 3) {
            if (context->action_factor == NULL) return CG_BATTLE_DISPATCH_INVALID;
            *context->action_factor = 1.0f;
            return CG_BATTLE_DISPATCH_SKIPPED;
        }
        if (cg_battle_character_read(context->characters, view.rider, &mount) != 1)
            return CG_BATTLE_DISPATCH_SKIPPED;
        if (context->riding == NULL || context->riding->entry == NULL ||
            context->riding->entry->battle != context->battle ||
            context->riding->entry->characters != context->characters ||
            context->riding->entry->actors != context->actors || context->riding->output != context->output ||
            context->riding->dismount == NULL || context->riding->recalculate == NULL)
            return CG_BATTLE_DISPATCH_INVALID;
        if (cg_battle_output_append_text(context->output, "RID|0|") < 0) return CG_BATTLE_DISPATCH_INVALID;
        status = cg_battle_entry_separate_riding(position, context->riding->entry, context->riding->dismount,
            context->riding->recalculate, context->riding->context, &separated);
        if (status != 1) return status;
        return cg_battle_entry_riding_snapshot(&separated, context->riding->entry, context->output);
    case 2505:
        if (context->substitute == NULL || context->substitute->command == NULL ||
            context->substitute->command->battle != context->battle ||
            context->substitute->command->skills == NULL ||
            context->substitute->command->skills->actors != context->actors ||
            context->substitute->command->targets == NULL ||
            context->substitute->command->targets->characters != context->characters ||
            context->substitute->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_substitute(position, context->substitute);
    case 3000:
        if (context->treatment == NULL || context->treatment->fever == NULL ||
            context->treatment->fever->action == NULL ||
            context->treatment->fever->action->battle != context->battle ||
            context->treatment->fever->action->targets == NULL ||
            context->treatment->fever->action->targets->characters != context->characters ||
            context->treatment->fever->action->targets->actors != context->actors ||
            context->treatment->fever->action->output != context->output ||
            context->treatment_hits == NULL || context->charge_actor == NULL || position < 0 || position >= 20)
            return CG_BATTLE_DISPATCH_INVALID;
        status = cg_battle_action_treatment(position, actor.target[0] != 0, context->treatment);
        if (status == 1) context->treatment_hits[position] = 0;
        *context->charge_actor = 0;
        return status;
    case 5: case 8: case 10: case 11: case 12: case 13: case 15: case 19: case 20: case 21:
    case 37: case 40: case 42: case 43: case 44: case 61: case 62: case 63: case 65: case 2502: case 8000:
        if (context->action_factor == NULL) return CG_BATTLE_DISPATCH_INVALID;
        *context->action_factor = 1.0f;
        return CG_BATTLE_DISPATCH_SKIPPED;
    case 4: case 41: case 16: case 17: case 18: case 22: case 23: case 24: case 25: case 27: case 28:
    case 32: case 33: case 38: case 74: case 76: case 77: case 80:
    case 2500: case 2501: case 2503: case 2506: case 4000: case 4001: case 4002: case 4003:
        return physical(number, position, actor.target[0], context);
    case 2504:
        if (context->charge_actor == NULL || actor.side < 0 || actor.side > 1)
            return CG_BATTLE_DISPATCH_INVALID;
        for (slot = 0; slot < 10; ++slot) {
            entry = &context->battle->roster.entries[actor.side][slot];
            occupant = entry->character;
            if (cg_battle_character_read(context->characters, occupant, &view) != 1) continue;
            if (view.kind == 1 && cg_battle_character_read(context->characters, view.mount, &mount) == 1)
                occupant = view.mount;
            if (occupant != number) continue;
            entry->fields[48] = entry->fields[48] > 0 ? entry->fields[48] - 1 : 0;
        }
        *context->charge_actor = 0;
        return CG_BATTLE_DISPATCH_EXECUTED;
    case 0:
        if (context->charge_actor == NULL) return CG_BATTLE_DISPATCH_INVALID;
        *context->charge_actor = 0;
        return CG_BATTLE_DISPATCH_SKIPPED;
    case 1:
        if (context->charge_actor == NULL || context->output == NULL)
            return CG_BATTLE_DISPATCH_INVALID;
        number = cg_battle_roster_character(&context->battle->roster, position, context->characters);
        if (number < 0) {
            *context->charge_actor = 0;
            return CG_BATTLE_DISPATCH_SKIPPED;
        }
        if (context->guard_message != NULL)
            context->guard_message(context->guard_context, context->battle->number, number, position);
        if (cg_battle_output_append(context->output, "bg|") < 0 ||
            cg_battle_output_append(context->output, "%x|", (unsigned)position) < 0)
            return CG_BATTLE_DISPATCH_INVALID;
        *context->charge_actor = 0;
        return CG_BATTLE_DISPATCH_EXECUTED;
    case 2:
        if (context->charge_actor == NULL || context->position == NULL ||
            context->position->roster != &context->battle->roster ||
            context->position->characters != context->characters) return CG_BATTLE_DISPATCH_INVALID;
        if (!cg_battle_position_swap(position, 0, context->position)) return CG_BATTLE_DISPATCH_INVALID;
        *context->charge_actor = 0;
        return CG_BATTLE_DISPATCH_EXECUTED;
    case 14:
        if (context->charge_actor == NULL || context->clear_side == NULL || context->clear_side->exit == NULL ||
            context->clear_side->exit->death == NULL || context->clear_side->exit->death->skills == NULL ||
            context->clear_side->exit->death->battle != context->battle ||
            context->clear_side->exit->death->characters != context->characters ||
            context->clear_side->exit->death->skills->actors != context->actors ||
            context->clear_side->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        status = cg_battle_exit_clear_side(position, context->clear_side);
        if (status < 0) return CG_BATTLE_DISPATCH_INVALID;
        *context->charge_actor = 0;
        return status;
    case 6:
        if (context->charge_actor == NULL || context->escape == NULL || context->escape_result == NULL ||
            context->escape->decision == NULL || context->escape->decision->actors == NULL ||
            context->escape->decision->actors->battle != context->battle ||
            context->escape->decision->actors->skills == NULL ||
            context->escape->decision->actors->skills->actors != context->actors ||
            context->escape->decision->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        status = cg_battle_physical_escape_execute(position, context->escape, context->escape_result);
        *context->charge_actor = 0;
        return status;
    case 7:
        if (context->charge_actor == NULL || context->pet_entry == NULL || context->pet_exit == NULL ||
            context->pet_change_result == NULL || context->pet_entry->battle != context->battle ||
            context->pet_entry->characters != context->characters || context->pet_entry->actors != context->actors)
            return CG_BATTLE_DISPATCH_INVALID;
        number = cg_battle_roster_character(&context->battle->roster, position, context->characters);
        if (cg_battle_actor_read(context->actors, number, &actor) != 1) return CG_BATTLE_DISPATCH_SKIPPED;
        status = cg_battle_pet_change(position, actor.target[0], context->pet_entry, context->pet_exit,
                                        context->output, context->pet_change_result);
        *context->charge_actor = 0;
        return status;
    case 9:
        if (context->charge_actor == NULL || context->item == NULL || context->item->battle != context->battle ||
            context->item->characters != context->characters || context->item->actors != context->actors)
            return CG_BATTLE_DISPATCH_INVALID;
        {
            cg_battle_item_command_context item = *context->item;
            cg_battle_dispatch_context dispatch = *context;
            const cg_battle_physical_execution_context *attack;
            const cg_battle_equipment_protection_context *protection;

            if (item.projectile_consumption == NULL && context->physical != NULL &&
                context->physical->groups != NULL && context->physical->groups->retry != NULL) {
                attack = context->physical->groups->retry->attack;
                if (attack != NULL && attack->finish != NULL && attack->finish->equipment != NULL) {
                    protection = attack->finish->equipment->protection;
                    if (protection != NULL && protection->characters == context->actors->characters &&
                        protection->consumption != NULL && protection->consumption->used != NULL &&
                        protection->consumption->updated != NULL) {
                        item.projectile_consumption = protection->consumption;
                        item.projectile_time = protection->current_time;
                    }
                }
            }
            if (item.projectile == NULL && item.projectile_consumption != NULL) {
                dispatch.item = &item;
                item.projectile = projectile;
                item.projectile_context = &dispatch;
            }
            if (item.magic_attack == NULL) {
                dispatch.item = &item;
                item.magic_attack = magic_item;
                item.magic_attack_context = &dispatch;
                item.magic_attack_audits_use = 1;
            }
            if (item.guild_charge == NULL) {
                dispatch.item = &item;
                item.guild_charge = guild_item;
                item.guild_charge_context = &dispatch;
            }
            if (item.recovery == NULL) {
                dispatch.item = &item;
                item.recovery = recovery_item;
                item.recovery_context = &dispatch;
            }
            status = cg_battle_equipment_use_item(position, &item);
        }
        *context->charge_actor = 0;
        return status;
    case 3:
        if (context->charge_actor == NULL || context->equipment_change == NULL ||
            context->equipment_change_result == NULL ||
            context->equipment_change->characters != context->actors->characters ||
            context->equipment_change->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        number = cg_battle_roster_character(&context->battle->roster, position, context->characters);
        if (cg_battle_actor_read(context->actors, number, &actor) != 1) return CG_BATTLE_DISPATCH_SKIPPED;
        status = cg_battle_equipment_change_execute(number, context->battle->number, position, actor.target[0],
                                                    context->equipment_change, context->equipment_change_result);
        *context->charge_actor = 0;
        return status;
    case 26:
        if (context->direct_death == NULL || context->direct_death_result == NULL ||
            context->direct_death->death == NULL || context->direct_death->death->settlement == NULL ||
            context->direct_death->death->settlement->death == NULL ||
            context->direct_death->death->settlement->death->battle != context->battle ||
            context->direct_death->death->settlement->death->characters != context->characters ||
            context->direct_death->death->settlement->death->skills == NULL ||
            context->direct_death->death->settlement->death->skills->actors != context->actors ||
            context->direct_death->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        number = cg_battle_roster_character(&context->battle->roster, position, context->characters);
        if (cg_battle_actor_read(context->actors, number, &actor) != 1) return CG_BATTLE_DISPATCH_SKIPPED;
        return cg_battle_settlement_direct_death(position, actor.target[0], context->direct_death,
                                                context->direct_death_result);
    case 45:
        if (context->heal == NULL || context->heal->battle != context->battle ||
            context->heal->skills == NULL || context->heal->skills->actors != context->actors ||
            context->heal->targets == NULL || context->heal->targets->characters != context->characters ||
            context->heal->output != context->output)
            return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_heal_skill_dispatch(position, context->heal);
    case 60:
        if (context->heal == NULL || context->heal->battle != context->battle ||
            context->heal->skills == NULL || context->heal->skills->actors != context->actors ||
            context->heal->targets == NULL || context->heal->targets->characters != context->characters ||
            context->heal->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_heal_percent_dispatch(position, context->heal, context->percent_enemies,
                                                context->percent_scratch);
    case 64:
        if (context->steal == NULL || context->steal_result == NULL || context->steal->start == NULL ||
            context->steal->start->loot == NULL || context->steal->start->loot->battle != context->battle ||
            context->steal->start->loot->characters != context->characters ||
            context->steal->start->skills == NULL || context->steal->start->skills->actors != context->actors ||
            context->steal->start->targets == NULL ||
            context->steal->start->targets->characters != context->characters ||
            context->steal->start->output != context->output)
            return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_loot_steal_execute(position, context->steal, context->steal_result);
    case 46: case 47: {
        cg_battle_magic_attack_calculation_context formula;

        if (context->charge_actor == NULL || context->magic == NULL || context->magic_attack_formula == NULL ||
            context->magic_attack_result == NULL || context->magic->calculation == NULL ||
            context->magic->calculation->start == NULL || context->magic->calculation->start->battle != context->battle ||
            context->magic->calculation->start->skills == NULL ||
            context->magic->calculation->start->skills->actors != context->actors ||
            context->magic->calculation->start->targets == NULL ||
            context->magic->calculation->start->targets->characters != context->characters ||
            context->magic->calculation->start->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        formula = *context->magic_attack_formula;
        if (context->secondary_factor != NULL) formula.scale = *context->secondary_factor;
        status = cg_battle_magic_attack_skill_dispatch(number, context->magic, &formula,
                                                        context->magic_attack_result);
        *context->charge_actor = 0;
        return status;
    }
    case 2509:
        if (context->magic == NULL || context->magic_result == NULL ||
            context->magic->calculation == NULL || context->magic->calculation->start == NULL ||
            context->magic->calculation->start->battle != context->battle ||
            context->magic->calculation->start->skills == NULL ||
            context->magic->calculation->start->skills->actors != context->actors ||
            context->magic->calculation->start->targets == NULL ||
            context->magic->calculation->start->targets->characters != context->characters ||
            context->magic->calculation->start->output != context->output)
            return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_magic_execute(position, context->magic, context->magic_result);
    case 35:
        if (context->extort == NULL || context->extort_result == NULL || context->extort->start == NULL ||
            context->extort->start->loot == NULL || context->extort->start->loot->battle != context->battle ||
            context->extort->start->loot->characters != context->characters ||
            context->extort->start->skills == NULL || context->extort->start->skills->actors != context->actors ||
            context->extort->start->targets == NULL ||
            context->extort->start->targets->characters != context->characters ||
            context->extort->start->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_loot_extort_execute(position, context->extort, context->extort_result);
    case 34:
        if (context->instant == NULL || context->instant_result == NULL || context->instant_scratch == NULL ||
            context->instant->command == NULL || context->instant->command->battle != context->battle ||
            context->instant->command->skills == NULL ||
            context->instant->command->skills->actors != context->actors ||
            context->instant->command->targets == NULL ||
            context->instant->command->targets->characters != context->characters ||
            context->instant->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_instant(position, context->instant, context->instant_scratch, context->instant_result);
    case 31:
        if (context->surgery == NULL || context->surgery_result == NULL || context->surgery->command == NULL ||
            context->surgery->command->battle != context->battle || context->surgery->command->skills == NULL ||
            context->surgery->command->skills->actors != context->actors || context->surgery->command->targets == NULL ||
            context->surgery->command->targets->characters != context->characters ||
            context->surgery->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_aid(position, context->surgery, context->surgery_result);
    case 30:
        if (context->aid == NULL || context->aid_result == NULL || context->aid->command == NULL ||
            context->aid->command->battle != context->battle || context->aid->command->skills == NULL ||
            context->aid->command->skills->actors != context->actors || context->aid->command->targets == NULL ||
            context->aid->command->targets->characters != context->characters ||
            context->aid->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_aid(position, context->aid, context->aid_result);
    case 39:
        if (context->support == NULL || context->support->battle != context->battle ||
            context->support->skills == NULL || context->support->skills->actors != context->actors ||
            context->support->targets == NULL || context->support->targets->characters != context->characters ||
            context->support->output != context->output || context->mark_scratch == NULL ||
            context->mark_result == NULL) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_mark(position, context->support, context->mark_enemies,
                                        context->mark_scratch, context->mark_result);
    case 29:
        if (context->support == NULL || context->support->battle != context->battle ||
            context->support->skills == NULL || context->support->skills->actors != context->actors ||
            context->support->targets == NULL || context->support->targets->characters != context->characters ||
            context->support->output != context->output || context->chance_scratch == NULL ||
            context->chance_result == NULL) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_chance(position, context->support, context->chance_scratch, context->chance_result);
    case 82:
        if (context->direct_damage == NULL || context->direct_damage->sacrifice == NULL ||
            context->direct_damage->sacrifice->command == NULL ||
            context->direct_damage->sacrifice->command->battle != context->battle ||
            context->direct_damage->sacrifice->command->skills == NULL ||
            context->direct_damage->sacrifice->command->skills->actors != context->actors ||
            context->direct_damage->sacrifice->command->targets == NULL ||
            context->direct_damage->sacrifice->command->targets->characters != context->characters ||
            context->direct_damage->sacrifice->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_direct_damage(position, context->direct_damage);
    case 81:
        if (context->summon == NULL || context->summon->command == NULL ||
            context->summon->command->battle != context->battle || context->summon->command->skills == NULL ||
            context->summon->command->skills->actors != context->actors || context->summon->command->targets == NULL ||
            context->summon->command->targets->characters != context->characters ||
            context->summon->command->output != context->output || context->charge_actor == NULL)
            return CG_BATTLE_DISPATCH_INVALID;
        status = cg_battle_support_summon(position, context->summon);
        *context->charge_actor = 0;
        return status;
    case 78:
        if (context->sacrifice_damage == NULL || context->sacrifice_damage->sacrifice == NULL ||
            context->sacrifice_damage->sacrifice->command == NULL ||
            context->sacrifice_damage->sacrifice->command->battle != context->battle ||
            context->sacrifice_damage->sacrifice->command->skills == NULL ||
            context->sacrifice_damage->sacrifice->command->skills->actors != context->actors ||
            context->sacrifice_damage->sacrifice->command->targets == NULL ||
            context->sacrifice_damage->sacrifice->command->targets->characters != context->characters ||
            context->sacrifice_damage->sacrifice->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_sacrifice_damage(position, context->sacrifice_damage);
    case 79:
        if (context->sacrifice == NULL || context->sacrifice->command == NULL ||
            context->sacrifice->command->battle != context->battle || context->sacrifice->command->skills == NULL ||
            context->sacrifice->command->skills->actors != context->actors ||
            context->sacrifice->command->targets == NULL ||
            context->sacrifice->command->targets->characters != context->characters ||
            context->sacrifice->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_sacrifice_heal(position, context->sacrifice);
    case 75:
        if (context->sabotage == NULL || context->sabotage->command == NULL ||
            context->sabotage->command->battle != context->battle || context->sabotage->command->skills == NULL ||
            context->sabotage->command->skills->actors != context->actors ||
            context->sabotage->command->targets == NULL ||
            context->sabotage->command->targets->characters != context->characters ||
            context->sabotage->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_sabotage(position, context->sabotage);
    case 73:
        if (context->forced_death == NULL || context->forced_death->command == NULL ||
            context->forced_death->command->battle != context->battle || context->forced_death->command->skills == NULL ||
            context->forced_death->command->skills->actors != context->actors ||
            context->forced_death->command->targets == NULL ||
            context->forced_death->command->targets->characters != context->characters ||
            context->forced_death->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_forced_death(position, context->forced_death);
    case 66:
        if (context->random_effect == NULL || context->random_effect->command == NULL ||
            context->random_effect->command->battle != context->battle ||
            context->random_effect->command->skills == NULL ||
            context->random_effect->command->skills->actors != context->actors ||
            context->random_effect->command->targets == NULL ||
            context->random_effect->command->targets->characters != context->characters ||
            context->random_effect->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_random_effect(position, context->random_effect);
    case 59:
        if (context->reverse == NULL || context->reverse->command == NULL ||
            context->reverse->command->battle != context->battle || context->reverse->command->skills == NULL ||
            context->reverse->command->skills->actors != context->actors || context->reverse->command->targets == NULL ||
            context->reverse->command->targets->characters != context->characters ||
            context->reverse->command->output != context->output || context->reverse_scratch == NULL)
            return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_reverse(position, context->reverse, context->reverse_scratch);
    case 58:
        if (context->support == NULL || context->support->battle != context->battle ||
            context->support->skills == NULL || context->support->skills->actors != context->actors ||
            context->support->targets == NULL || context->support->targets->characters != context->characters ||
            context->support->output != context->output || context->field_scratch == NULL)
            return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_field(position, context->support, context->field_scratch);
    case 50:
        if (context->revive == NULL || context->revive->command == NULL ||
            context->revive->command->battle != context->battle || context->revive->command->skills == NULL ||
            context->revive->command->skills->actors != context->actors || context->revive->command->targets == NULL ||
            context->revive->command->targets->characters != context->characters ||
            context->revive->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_revive(position, context->revive);
    case 49:
        if (context->cure == NULL || context->cure->command == NULL ||
            context->cure->command->battle != context->battle || context->cure->command->skills == NULL ||
            context->cure->command->skills->actors != context->actors || context->cure->command->targets == NULL ||
            context->cure->command->targets->characters != context->characters ||
            context->cure->command->output != context->output) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_cure(position, context->cure);
    case 48:
        if (context->status_skill == NULL || context->status_skill->command == NULL ||
            context->status_skill->command->battle != context->battle ||
            context->status_skill->command->skills == NULL ||
            context->status_skill->command->skills->actors != context->actors ||
            context->status_skill->command->targets == NULL ||
            context->status_skill->command->targets->characters != context->characters ||
            context->status_skill->command->output != context->output || context->status_option_scratch == NULL ||
            context->status_resistance_scratch == NULL) return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_status(position, context->status_skill,
                                            context->status_option_scratch, context->status_resistance_scratch);
    case 36: case 67: case 68: case 69: case 70: case 71: case 72: case 83:
        if (context->support == NULL || context->support->battle != context->battle ||
            context->support->skills == NULL || context->support->skills->actors != context->actors ||
            context->support->targets == NULL || context->support->targets->characters != context->characters ||
            context->support->output != context->output || context->modifier_scratch == NULL)
            return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_modifier(position, context->support, context->modifier_enemies,
                                            context->modifier_scratch);
    case 51: case 52: case 53: case 54: case 55: case 56: case 57:
        if (context->support == NULL || context->support->battle != context->battle ||
            context->support->skills == NULL || context->support->skills->actors != context->actors ||
            context->support->targets == NULL || context->support->targets->characters != context->characters ||
            context->support->output != context->output)
            return CG_BATTLE_DISPATCH_INVALID;
        return cg_battle_support_execute(position, context->support);
    case 2508: {
        const cg_battle_dispatch_physical_context *physical = context->physical;
        const cg_battle_physical_execution_context *attack;
        const cg_battle_physical_actor_context *actors;
        cg_battle_riding_targets_context targets;
        cg_battle_riding_separation_context separation;
        cg_battle_riding_command_context riding;
        cg_battle_riding_command_result result;

        if (physical == NULL || physical->groups == NULL || physical->groups->retry == NULL ||
            (attack = physical->groups->retry->attack) == NULL || attack->finish == NULL ||
            attack->resolution == NULL || attack->resolution->hit == NULL ||
            attack->resolution->hit->calculation == NULL ||
            (actors = attack->resolution->hit->calculation->actors) == NULL ||
            actors->battle != context->battle || actors->skills == NULL ||
            actors->skills->actors != context->actors || actors->targets == NULL ||
            actors->targets->characters != context->characters || context->riding == NULL ||
            physical->experience == NULL || context->action_factor == NULL ||
            context->output == NULL) return CG_BATTLE_DISPATCH_INVALID;
        targets = (cg_battle_riding_targets_context){attack->resolution, attack->finish->equipment, context->output};
        separation = (cg_battle_riding_separation_context){&targets, physical->experience, context->riding};
        riding = (cg_battle_riding_command_context){&separation, context->rider_break_animation, context->action_factor};
        return cg_battle_physical_riding_command(position, &riding, &result);
    }
    default:
        if (context->action_factor == NULL) return CG_BATTLE_DISPATCH_INVALID;
        *context->action_factor = 1.0f;
        return CG_BATTLE_DISPATCH_SKIPPED;
    }
}
