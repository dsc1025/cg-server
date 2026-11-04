#include "battle_death.h"
#include "battle_enemy.h"

#include <limits.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_battle_death_exit_experience(int number, const cg_battle_death_context *context)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int slot;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->characters->characters == NULL) return -1;
    owner = cg_character_pool_get(context->characters->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (owner->work_778 > 0)
        context->battle->experience_total = signed_value((uint32_t)context->battle->experience_total -
                                                        (uint32_t)owner->work_778);
    for (slot = 0; slot < 5; ++slot) {
        pet = cg_character_pool_pet(context->characters->characters, number, 0, slot);
        if (pet == NULL) continue;
        if (pet->work_778 > 0)
            context->battle->experience_total = signed_value((uint32_t)context->battle->experience_total -
                                                            (uint32_t)pet->work_778);
        pet->work_778 = 0;
    }
    return 1;
}

int cg_battle_death_fame(int victim, int attacker, const cg_battle_death_context *context)
{
    cg_battle_character_view target;
    int source_position;
    int target_position;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        cg_battle_character_read(context->characters, victim, &target) != 1) return -1;
    if (target.kind != 1) return 1;
    source_position = cg_battle_roster_position(&context->battle->roster, attacker, context->characters);
    target_position = cg_battle_roster_position(&context->battle->roster, victim, context->characters);
    return cg_battle_skill_death_fame(context->battle, source_position, target_position,
                                        context->characters, context->fame);
}

int cg_battle_death_account_start(int victim, int attacker, int32_t experience,
                                    const cg_battle_death_context *context, int *recipient)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    cg_battle_character_view candidate;
    cg_battle_actor_state state;
    const cg_battle_entry *special;
    int credited;
    int slot;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->skills == NULL ||
        context->skills->actors == NULL || recipient == NULL) return -1;
    *recipient = -1;
    if (context->battle->accounting_mode == 1) return 0;
    if (cg_battle_character_read(context->characters, attacker, &source) != 1 ||
        cg_battle_character_read(context->characters, victim, &target) != 1 ||
        cg_battle_actor_read(context->skills->actors, victim, &state) != 1) return -1;
    state.death_count = signed_value((uint32_t)state.death_count + 1u);
    if (cg_battle_actor_write(context->skills->actors, victim, &state) != 1) return -1;
    if (source.kind == 2 || target.kind != 2 || attacker == victim) return 0;
    context->battle->experience_total = signed_value((uint32_t)context->battle->experience_total +
                                                    (uint32_t)experience);
    credited = attacker;
    special = &context->battle->roster.entries[0][10];
    if (special->character == attacker) {
        credited = special->fields[0] >= 0 && special->fields[0] < 10 ?
                    context->battle->roster.entries[0][special->fields[0]].character : -1;
        if (cg_battle_character_read(context->characters, credited, &candidate) != 1) {
            for (slot = 0; slot < 10; ++slot) {
                credited = context->battle->roster.entries[0][slot].character;
                if (cg_battle_character_read(context->characters, credited, &candidate) == 1 && candidate.kind == 1) break;
            }
            if (slot == 10) return 1;
        }
    }
    for (slot = 0; slot < 10; ++slot) {
        if (context->battle->roster.entries[0][slot].character != credited) continue;
        if (cg_battle_actor_read(context->skills->actors, credited, &state) != 1) return -1;
        state.experience_credit = signed_value((uint32_t)state.experience_credit + (uint32_t)experience);
        if (cg_battle_actor_write(context->skills->actors, credited, &state) != 1) return -1;
    }
    *recipient = credited;
    return 1;
}

int cg_battle_death_reflected_experience(int victim, int attacker, int32_t experience, int participants,
                                          const cg_battle_death_context *context, int *recipient)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    cg_battle_character_view rider;
    cg_battle_actor_state state;
    int32_t amount;
    int slot;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->skills == NULL || context->skills->actors == NULL || recipient == NULL ||
        context->skills->actors->characters != context->characters->characters ||
        participants < 1 || participants > 20) return -1;
    *recipient = -1;
    if (cg_battle_character_read(context->characters, attacker, &source) != 1) return -1;
    if (source.kind == 3 && source.rider >= 0 &&
        cg_battle_character_read(context->characters, source.rider, &rider) == 1) {
        attacker = source.rider;
        source = rider;
    }
    if (cg_battle_character_read(context->characters, victim, &target) != 1 ||
        cg_battle_actor_read(context->skills->actors, victim, &state) != 1) return -1;
    state.death_count = signed_value((uint32_t)state.death_count + 1u);
    if (cg_battle_actor_write(context->skills->actors, victim, &state) != 1) return -1;
    if (source.kind == 2 || target.kind != 2 || attacker == victim) return 0;
    amount = experience / participants;
    context->battle->experience_total = signed_value((uint32_t)context->battle->experience_total + (uint32_t)amount);
    for (slot = 0; slot < 10; ++slot) {
        if (context->battle->roster.entries[0][slot].character != attacker) continue;
        if (cg_battle_actor_read(context->skills->actors, attacker, &state) != 1) return -1;
        state.experience_credit = signed_value((uint32_t)state.experience_credit + (uint32_t)amount);
        if (cg_battle_actor_write(context->skills->actors, attacker, &state) != 1) return -1;
    }
    *recipient = attacker;
    return 1;
}

static int add_experience(int number, int32_t amount, const cg_battle_actor_access *actors)
{
    cg_battle_actor_state state;

    if (cg_battle_actor_read(actors, number, &state) != 1) return 0;
    state.experience_credit = signed_value((uint32_t)state.experience_credit + (uint32_t)amount);
    return cg_battle_actor_write(actors, number, &state) == 1;
}

int cg_battle_death_special_recipients(const int positions[10], int *source_side, int recipients[10],
                                        const cg_battle_death_context *context)
{
    cg_battle_character_view view;
    int position;
    int number;
    int side;
    int slot;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        positions == NULL || source_side == NULL || recipients == NULL) return -1;
    if (context->battle->accounting_mode != 1) return 0;
    position = positions[0];
    if (position >= 0 && position < 20) side = position / 10;
    else if (position == 50 || position == 51) {
        side = position - 50;
        position = context->battle->roster.entries[side][10].fields[0];
        if (position < 0 || position > 9) return -1;
    }
    else return -1;
    *source_side = side;
    for (slot = 0; slot < 10; ++slot) recipients[slot] = -1;
    for (slot = 0; slot < 10 && positions[slot] != -1; ++slot) {
        number = cg_battle_roster_character(&context->battle->roster, positions[slot], context->characters);
        if (cg_battle_character_read(context->characters, number, &view) != 1) return -1;
        if (view.kind == 2) continue;
        if (view.kind == 3) {
            number = view.owner;
            if (cg_battle_character_read(context->characters, number, &view) != 1) return -1;
        }
        recipients[slot] = number;
    }
    return 1;
}

int cg_battle_death_special_experience(int victim, int side, int source_side,
                                        const int recipients[10], int32_t stored_experience,
                                        const cg_battle_death_context *context)
{
    cg_battle_character_view target;
    cg_battle_character_view candidate;
    cg_battle_actor_state state;
    const cg_battle_actor_access *actors;
    int32_t amount;
    int count;
    int number;
    int slot;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->skills == NULL || context->skills->actors == NULL || side < 0 || side > 1 ||
        source_side < 0 || source_side > 1 || (side != source_side && recipients == NULL)) return -1;
    if (context->battle->accounting_mode != 1) return 0;
    if (cg_battle_character_read(context->characters, victim, &target) != 1) return -1;
    if (target.hp > 0 || (target.flags & 1u) != 0 || (target.kind != 1 && target.kind != 2)) return 0;
    actors = context->skills->actors;
    if (cg_battle_actor_read(actors, victim, &state) != 1) return -1;
    amount = (int32_t)((double)stored_experience * 0.1);
    if (target.kind == 1) context->battle->skill_flags |= 2u;
    state.experience_credit = signed_value((uint32_t)state.experience_credit - (uint32_t)amount);
    if (cg_battle_actor_write(actors, victim, &state) != 1) return -1;
    if (side == source_side) {
        count = cg_battle_roster_count(&context->battle->roster, source_side ^ 1, context->characters);
        if (count < 1) count = 1;
        amount /= count;
        if (amount < 1) amount = 1;
        for (slot = 0; slot < 10; ++slot) {
            number = context->battle->roster.entries[source_side ^ 1][slot].character;
            if (cg_battle_character_read(context->characters, number, &candidate) != 1 ||
                candidate.kind == 3 || (candidate.flags & 1u) != 0) continue;
            if (!add_experience(number, amount, actors)) return -1;
        }
    }
    else {
        for (count = 0; count < 10 && recipients[count] != -1; ++count) {}
        if (count == 0) return 1;
        amount /= count;
        if (amount < 1) amount = 1;
        for (slot = 0; slot < count; ++slot) {
            if (!add_experience(recipients[slot], amount, actors)) return -1;
        }
    }
    return 1;
}

int cg_battle_death_credit(int victim, int attacker, int severe, int32_t work_830,
                            const cg_battle_death_context *context)
{
    cg_battle_character_view target;
    cg_battle_character_view source;
    cg_battle_character_view rider;
    cg_battle_actor_state state;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->skills == NULL ||
        context->skills->actors == NULL ||
        cg_battle_character_read(context->characters, victim, &target) != 1) return -1;
    if (severe) {
        if (target.kind == 3 && cg_battle_character_read(context->characters, target.rider, &rider) == 1)
            target = rider;
        if (target.kind == 1 || target.kind == 3) return 0;
    }
    else {
        if (context->battle->type == 2 || ((target.kind == 1 || target.kind == 3) &&
            context->battle->type == 1 && context->battle->work_18 == 0)) return 0;
    }
    if (cg_battle_character_read(context->characters, attacker, &source) != 1 ||
        cg_battle_actor_read(context->skills->actors, attacker, &state) != 1) return -1;
    state.defeat_count = signed_value((uint32_t)state.defeat_count + 1u);
    if (source.kind == 1 && work_830 == 1) state.flags |= UINT32_C(0x10000);
    if (cg_battle_actor_write(context->skills->actors, attacker, &state) != 1) return -1;
    if (source.kind == 3 && !cg_battle_skill_pet_loyalty(attacker, source.level < target.level ? 10 : 1,
                                                        context->loyalty_job_rate, context->skills)) return -1;
    return 1;
}

int cg_battle_death_normal_penalties(int victim, int attacker, const cg_battle_death_context *context,
                                    cg_battle_death_penalty_result *result)
{
    cg_battle_character_view source;
    cg_battle_actor_state source_state;
    cg_character_runtime *owner;
    cg_character_runtime *killer;
    cg_character_pet_slot *pet;
    cg_character_pool *pool;
    int32_t charm;
    int32_t souls;
    int protected;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->skills == NULL ||
        context->skills->actors == NULL || result == NULL) return -1;
    result->soul_lost = 0;
    result->soul_capped = 0;
    result->victim = victim;
    if (context->battle->type != 1 || context->battle->work_18 != 0) return 0;
    if (cg_battle_character_read(context->characters, attacker, &source) != 1 ||
        cg_battle_actor_read(context->skills->actors, attacker, &source_state) != 1) return -1;
    pool = context->characters->characters;
    if (pool != context->skills->actors->characters) return -1;
    owner = cg_character_pool_get(pool, victim);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if ((source_state.flags & UINT32_C(0x8000)) == 0) {
            charm = signed_value((uint32_t)owner->state.integers[60] - 2u);
            owner->state.integers[60] = charm < 0 ? 0 : charm;
            if ((uint32_t)owner->state.integers[64] < 5u) {
                pet = cg_character_pool_pet(pool, victim, 0, owner->state.integers[64]);
                if (pet != NULL && !cg_battle_skill_pet_loyalty(pet->number,
                        owner->state.integers[8] > 10 ? -100 : -50, context->loyalty_job_rate,
                        context->skills)) return -1;
            }
        }
        owner->work_6a4 = 0;
        if (source.kind == 2 && owner->state.integers[8] > 9) {
            if (context->injury == NULL || context->injury->characters == NULL ||
                context->injury->characters->characters != pool) return -1;
            protected = cg_battle_injury_soul_protected(victim, context->injury);
            if (protected < 0) return -1;
            if (!protected && (owner->work_6bc & UINT32_C(0x100)) == 0) {
                souls = signed_value((uint32_t)owner->state.integers[254] + 1u);
                owner->work_6bc |= UINT32_C(0x4000);
                if (souls < 6) {
                    owner->state.integers[254] = souls;
                    result->soul_lost = 1;
                }
                else {
                    owner->state.integers[254] = 5;
                    owner->work_6bc |= UINT32_C(0x800);
                    result->soul_capped = 1;
                }
            }
        }
        return 1;
    }
    pet = cg_character_pool_pet_by_number(pool, victim);
    if (pet == NULL || pet->pet.fields[0] != 3) return 0;
    owner = cg_character_pool_get(pool, pet->owner_number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (source.kind == 2 || (source_state.flags & UINT32_C(0x8000)) == 0) {
        if (!cg_battle_skill_pet_loyalty(victim, owner->state.integers[8] > 10 ? -500 : -250,
                                            context->loyalty_job_rate, context->skills)) return -1;
    }
    owner->state.integers[73] = signed_value((uint32_t)owner->state.integers[73] + 1u);
    pet->work_6a4 = 0;
    if (source.kind == 1 && (source_state.flags & UINT32_C(0x8000)) == 0) {
        killer = cg_character_pool_get(pool, attacker);
        if (killer == NULL) return -1;
        if (killer->state.integers[60] < 0) killer->state.integers[60] = 0;
    }
    return 1;
}

int cg_battle_death_severe_penalties(int victim, int attacker, const cg_battle_death_context *context,
                                    cg_battle_death_penalty_result *result)
{
    cg_battle_character_view target;
    cg_battle_character_view rider;
    cg_battle_character_view source;
    cg_battle_actor_state source_state;
    cg_character_runtime *owner;
    cg_character_runtime *killer;
    cg_character_pet_slot *pet;
    cg_character_pool *pool;
    int source_valid;
    int protected;
    int32_t charm;
    int32_t souls;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->skills == NULL ||
        context->skills->actors == NULL || result == NULL ||
        cg_battle_character_read(context->characters, victim, &target) != 1) return -1;
    result->soul_lost = 0;
    result->soul_capped = 0;
    if (target.kind == 3 && cg_battle_character_read(context->characters, target.rider, &rider) == 1) {
        victim = target.rider;
        target = rider;
    }
    result->victim = victim;
    pool = context->characters->characters;
    if (pool != context->skills->actors->characters) return -1;
    source_valid = cg_battle_character_read(context->characters, attacker, &source) == 1;
    if (source_valid && cg_battle_actor_read(context->skills->actors, attacker, &source_state) != 1) return -1;
    owner = cg_character_pool_get(pool, victim);
    if (owner != NULL && target.kind == 1) {
        if (context->battle->type == 2 || context->battle->work_18 != 0) return 1;
        if (!source_valid || (source_state.flags & UINT32_C(0x8000)) == 0) {
            charm = signed_value((uint32_t)owner->state.integers[60] - 5u);
            owner->state.integers[60] = charm < 0 ? 0 : charm;
            if ((uint32_t)owner->state.integers[64] < 5u) {
                pet = cg_character_pool_pet(pool, victim, 0, owner->state.integers[64]);
                if (pet != NULL && !cg_battle_skill_pet_loyalty(pet->number,
                        owner->state.integers[8] > 10 ? -1000 : -500,
                        context->loyalty_job_rate, context->skills)) return -1;
            }
        }
        if (source_valid && source.kind == 2 && owner->state.integers[8] > 9) {
            if (context->injury == NULL || context->injury->characters == NULL ||
                context->injury->characters->characters != pool) return -1;
            protected = cg_battle_injury_soul_protected(victim, context->injury);
            if (protected < 0) return -1;
            if (!protected && (owner->work_6bc & UINT32_C(0x100)) == 0) {
                souls = signed_value((uint32_t)owner->state.integers[254] + 1u);
                if (souls < 6) {
                    owner->state.integers[254] = souls;
                    result->soul_lost = 1;
                }
                else {
                    owner->state.integers[254] = 5;
                    result->soul_capped = 1;
                }
            }
        }
        return 1;
    }
    pet = cg_character_pool_pet_by_number(pool, victim);
    if (pet == NULL || target.kind != 3) return 0;
    owner = cg_character_pool_get(pool, pet->owner_number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    owner->state.integers[64] = -1;
    if (context->battle->type != 2) {
        if (context->battle->work_18 == 0 && (!source_valid || source.kind == 2 ||
                    (source_state.flags & UINT32_C(0x8000)) == 0)) {
            if (!cg_battle_skill_pet_loyalty(victim, owner->state.integers[8] > 10 ? -1000 : -500,
                                                context->loyalty_job_rate, context->skills)) return -1;
        }
        owner->state.integers[73] = signed_value((uint32_t)owner->state.integers[73] + 1u);
        if (source_valid && source.kind == 1 && (source_state.flags & UINT32_C(0x8000)) == 0) {
            killer = cg_character_pool_get(pool, attacker);
            if (killer == NULL) return -1;
            if (killer->state.integers[60] < 0) killer->state.integers[60] = 0;
        }
    }
    return 1;
}

int cg_battle_death_clear_effects(int victim, const cg_battle_death_context *context)
{
    cg_battle_actor_state state;
    cg_battle_actor_state normalized;
    cg_battle_character_view view;
    cg_battle_character_view rider;
    cg_battle_effects effects;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry **cached = NULL;
    cg_battle_entry *entry = NULL;
    int slot;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->skills == NULL ||
        context->skills->actors == NULL ||
        cg_battle_actor_read(context->skills->actors, victim, &state) != 1 ||
        cg_battle_character_read(context->characters, victim, &view) != 1) return 0;
    if (state.side >= 0 && state.side < 2) {
        if (view.kind == 1 || view.kind == 3) {
            owner = cg_character_pool_get(context->characters->characters, victim);
            pet = cg_character_pool_pet_by_number(context->characters->characters, victim);
            if (view.kind == 1 && owner != NULL) cached = &owner->work_820;
            if (view.kind == 3 && pet != NULL) cached = &pet->work_820;
        } else if (context->characters->other == cg_battle_enemy_character_read) {
            cg_battle_enemy *enemy = cg_battle_enemy_get(context->characters->context, victim);

            if (enemy != NULL) cached = &enemy->work_820;
        } else {
            slot = cg_battle_roster_slot(&context->battle->roster, victim, context->characters);
            if (slot == 50 + state.side) slot = 10;
            if (slot >= 0 && slot < 11) entry = &context->battle->roster.entries[state.side][slot];
        }
    }
    if (cached != NULL && *cached != NULL && state.battle == context->battle->number) {
        for (slot = 0; slot < 11; ++slot) {
            if (*cached != &context->battle->roster.entries[state.side][slot]) continue;
            entry = *cached;
            break;
        }
        if (entry == NULL) *cached = NULL;
    }
    if (entry != NULL) {
        cg_battle_entry_effects(entry, &effects);
        cg_battle_effects_clear(&effects, &state.flags);
        cg_battle_entry_set_effects(entry, &effects);
    }
    else state.flags &= ~UINT32_C(4);
    if (cg_battle_actor_write(context->skills->actors, victim, &state) != 1) return 0;
    normalized = state;
    if (view.kind == 3 && cg_battle_character_read(context->characters, view.rider, &rider) == 1 &&
        cg_battle_actor_read(context->skills->actors, view.rider, &normalized) != 1) return 0;
    cg_battle_roster_clear_action_counts(&context->battle->roster, normalized.side, victim, context->characters);
    return 1;
}
