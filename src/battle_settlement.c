#include "battle_settlement.h"
#include "protocol_fields.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_battle_settlement_reward_eligible(int number, const cg_battle_death_context *context)
{
    static const int32_t limits[30] = {
        0, 1, 1, 1, 2, 2, 3, 4, 4, 5,
        5, 6, 6, 7, 7, 8, 9, 10, 11, 12,
        13, 14, 15, 16, 17, 18, 18, 18, 19, 19
    };
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    int32_t round;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->skills == NULL || context->skills->actors == NULL ||
        context->characters->characters != context->skills->actors->characters ||
        cg_battle_character_read(context->characters, number, &view) != 1) return -1;
    if ((view.flags & UINT32_C(1)) != 0 || view.hp <= 0) return 0;
    round = context->battle->round;
    if (round == 1 || round >= 30) return 1;
    if (round < 0 || cg_battle_actor_read(context->skills->actors, number, &actor) != 1) return -1;
    return actor.pass_count <= limits[round];
}

int cg_battle_settlement_reward_prepare(const cg_battle_death_context *context,
                                           cg_battle_reward_preparation *result)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_pet_slot *previous;
    cg_battle_entry *entry;
    int32_t level;
    int owner_eligible;
    int pet_eligible;
    int selected;
    int mode;
    int slot;
    int i;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->characters->characters == NULL || result == NULL) return -1;
    characters = context->characters->characters;
    result->participants = 0;
    result->eligible_players = 0;
    for (slot = 0; slot < 5; ++slot) {
        entry = &context->battle->roster.entries[0][slot];
        owner = cg_character_pool_get(characters, entry->character);
        if (owner == NULL || owner->state.integers[0] != 1) continue;
        owner_eligible = cg_battle_settlement_reward_eligible(owner->number, context);
        if (owner_eligible < 0) return -1;
        if (owner_eligible) {
            ++result->participants;
            ++result->eligible_players;
        } else {
            if (owner->work_778 > 0)
                context->battle->experience_total = signed_value((uint32_t)context->battle->experience_total -
                                                                 (uint32_t)owner->work_778);
            owner->work_778 = 0;
        }
        selected = -1;
        for (i = 0; i < 5; ++i) {
            pet = cg_character_pool_pet(characters, owner->number, 0, i);
            if (pet == NULL) continue;
            mode = (int)((uint32_t)pet->pet.fields[70] & 15u);
            if (mode == 0) continue;
            pet_eligible = cg_battle_settlement_reward_eligible(pet->number, context);
            if (pet_eligible < 0) return -1;
            if (pet_eligible && (pet->work_848 > 1 || (pet->work_848 == 1 && mode == 2))) {
                if (selected >= 0) {
                    previous = cg_character_pool_pet(characters, owner->number, 0, selected);
                    if (previous == NULL) continue;
                    if (previous->work_778 > 0)
                        context->battle->experience_total = signed_value((uint32_t)context->battle->experience_total -
                                                                         (uint32_t)previous->work_778);
                    previous->work_778 = 0;
                } else if (!owner_eligible) ++result->participants;
                selected = i;
            } else {
                if (pet->work_778 > 0)
                    context->battle->experience_total = signed_value((uint32_t)context->battle->experience_total -
                                                                     (uint32_t)pet->work_778);
                pet->work_778 = 0;
            }
        }
        entry->fields[10] = selected;
    }
    for (slot = 0; slot < 5; ++slot) {
        entry = &context->battle->roster.entries[0][slot];
        owner = cg_character_pool_get(characters, entry->character);
        if (owner == NULL || owner->state.integers[0] != 1 ||
            (owner->state.data_flags & UINT32_C(1)) != 0 || owner->state.integers[9] <= 0) continue;
        owner_eligible = cg_battle_settlement_reward_eligible(owner->number, context);
        if (owner_eligible < 0) return -1;
        level = owner->state.integers[8];
        pet = cg_character_pool_pet(characters, owner->number, 0, entry->fields[10]);
        if (pet != NULL) {
            if (!owner_eligible || level <= pet->pet.fields[8]) level = pet->pet.fields[8];
        } else if (!owner_eligible) continue;
        context->battle->work_60 = signed_value((uint32_t)context->battle->work_60 + (uint32_t)level);
    }
    return 1;
}

static int32_t reward_integer(double value)
{
    return value >= -2147483648.0 && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

static int32_t reward_amount(int32_t base, int solo, int fever, int32_t enemy_level,
                                int32_t level, int32_t multiplier)
{
    volatile float value;
    volatile float penalty;
    volatile double bonus;
    int32_t distance;
    int32_t amount;
    int adjust;

    if (fever == 1) base = signed_value((uint32_t)base * 2u);
    if (solo) {
        bonus = (double)base * 1.2;
        base = reward_integer(bonus);
    }
    value = (float)base;
    distance = signed_value((uint32_t)enemy_level - (uint32_t)level);
    if (distance >= 6) {
        distance = signed_value((uint32_t)distance + 5u);
        adjust = 1;
    } else {
        distance = signed_value((uint32_t)level - (uint32_t)enemy_level);
        adjust = distance > 0;
    }
    if (adjust) {
        penalty = value / 30.0f;
        penalty = penalty * (float)distance;
        value = value - penalty;
    }
    amount = signed_value((uint32_t)reward_integer(value) * (uint32_t)multiplier);
    return amount < 1 ? 1 : amount;
}

int cg_battle_settlement_reward_amounts(const cg_battle_reward_context *context)
{
    const cg_battle_death_context *death;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *entry;
    volatile float rate;
    volatile float share;
    volatile float value;
    int32_t pool;
    int32_t base;
    int eligible;
    int fever;
    int solo;
    int participants;
    int index;
    int slot;

    if (context == NULL || context->death == NULL || context->preparation == NULL ||
        context->party_rates == NULL || context->fever == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL) return -1;
    death = context->death;
    participants = context->preparation->participants;
    if (participants < 0 || participants > 5 || context->preparation->eligible_players < 0 ||
        context->preparation->eligible_players > 5) return -1;
    if (participants == 0) participants = 1;
    index = context->preparation->eligible_players - 1;
    if (index < 0 || index > 4) index = 0;
    for (slot = 0; slot < 5; ++slot) {
        entry = &death->battle->roster.entries[0][slot];
        owner = cg_character_pool_get(death->characters->characters, entry->character);
        if (owner == NULL || owner->state.integers[0] != 1 || (owner->state.data_flags & UINT32_C(1)) != 0) continue;
        pet = cg_character_pool_pet(death->characters->characters, owner->number, 0, entry->fields[10]);
        if (entry->fields[10] >= 0 && pet == NULL) continue;
        eligible = cg_battle_settlement_reward_eligible(owner->number, death);
        if (eligible < 0) return -1;
        solo = pet == NULL || !eligible;
        pool = death->battle->experience_total < 0 ? 0 : death->battle->experience_total;
        share = (float)(pool / participants);
        rate = (float)((double)context->party_rates[index] * 0.01);
        value = rate * share;
        base = reward_integer(value);
        if (eligible) {
            fever = context->fever(context->context, owner->number);
            if (fever < 0 || fever > 1) return -1;
            owner->work_778 = reward_amount(base, solo, fever, death->battle->counters[1],
                                           owner->state.integers[8], context->experience_rate);
        }
        if (entry->fields[10] != -1 && pet != NULL) {
            pet->work_778 = 0;
            fever = context->fever(context->context, owner->number);
            if (fever < 0 || fever > 1) return -1;
            pet->work_778 = reward_amount(base, solo, fever, death->battle->counters[1],
                                         pet->pet.fields[8], context->experience_rate);
        }
    }
    return 1;
}

int cg_battle_settlement_reward_distribution(const cg_battle_reward_context *context,
                                               const cg_battle_loot_context *loot,
                                               cg_battle_reward_preparation *preparation)
{
    cg_battle_reward_context amounts;
    cg_battle_runtime *battle;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL ||
        context->party_rates == NULL || context->fever == NULL || loot == NULL || preparation == NULL ||
        loot->battle != context->death->battle || loot->characters != context->death->characters ||
        loot->items == NULL || loot->random == NULL || loot->maximum_items < 0 ||
        cg_character_pool_items(loot->characters->characters) != loot->items) return -1;
    battle = context->death->battle;
    memset(preparation, 0, sizeof(*preparation));
    if (battle->type == 2 || battle->accounting_mode == 1) return 0;
    if (cg_battle_settlement_reward_prepare(context->death, preparation) != 1) return -1;
    amounts = *context;
    amounts.preparation = preparation;
    if (cg_battle_settlement_reward_amounts(&amounts) != 1) return -1;
    if (preparation->eligible_players != 0 && cg_battle_loot_reward_distribute(loot) < 0) return -1;
    return 1;
}

int cg_battle_settlement_reward_credit(int number, const cg_battle_reward_credit_context *context,
                                          cg_battle_reward_credit *result)
{
    static const int32_t defaults[10] = {1000, 1000, 1030, 970, 1040, 980, 1060, 980, 1060, 985};
    cg_character_runtime *owner;
    cg_character_pet_slot *pet = NULL;
    int32_t *experience;
    int32_t *credit;
    const int32_t *rates;
    volatile float scaled;
    volatile double rounded;
    int32_t amount;
    int32_t rate;
    int64_t total;
    int count;
    int i;

    if (context == NULL || context->characters == NULL || result == NULL ||
        (context->custom_party_rates == 1 && context->party_rates == NULL)) return -1;
    owner = cg_character_pool_get(context->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        experience = &owner->state.integers[41];
        credit = &owner->work_778;
    } else {
        pet = cg_character_pool_pet_by_number(context->characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) return 0;
        experience = &pet->pet.fields[41];
        credit = &pet->work_778;
        owner = cg_character_pool_get(context->characters, pet->owner_number);
        if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    }
    result->owner = owner == NULL ? -1 : owner->number;
    result->original = *credit;
    amount = *credit;
    if (owner != NULL && owner->work_82c != 0) {
        count = 0;
        for (i = 0; i < 5; ++i) {
            if (cg_character_pool_party_member(context->characters, owner->number, i) != NULL) ++count;
        }
        if (count != 0) {
            rates = context->custom_party_rates == 1 ? context->party_rates : defaults;
            rate = rates[(count - 1) * 2 + (owner->work_82c != 1)];
            if (amount < 2000000) {
                amount = signed_value((uint32_t)rate * (uint32_t)amount + 500u) / 1000;
            } else {
                scaled = (float)amount / 1000.0f;
                scaled = scaled * (float)rate;
                rounded = (double)scaled + 0.5;
                amount = reward_integer(rounded);
            }
            *credit = amount;
            if (context->debug != NULL && (owner->other_flags & UINT32_C(1)) != 0 &&
                (pet == NULL || amount > 0))
                (void)context->debug(context->context, owner->number, number, result->original, amount);
        }
    }
    *credit = amount;
    result->credited = amount;
    total = (int64_t)*experience + amount;
    result->total = total > INT32_C(0x79d7747f) ? INT32_C(0x79d7747f) : signed_value((uint32_t)total);
    *experience = result->total;
    return 1;
}

static int reward_player_recalculate(cg_character_runtime *owner, const cg_battle_reward_player_context *context,
                                         cg_battle_reward_player_result *result)
{
    int number = owner->number;

    result->recalculate_pending = 1;
    if (context->recalculate(context->context, number) != 1) return -1;
    result->recalculate_pending = 0;
    (void)context->primary(context->context, number, UINT32_C(0xe000));
    (void)context->secondary(context->context, number, UINT32_C(0x800));
    (void)context->map_updated(context->context, number);
    owner->work_7e8 = 1;
    return 1;
}

int cg_battle_settlement_reward_player(int number, const cg_battle_reward_player_context *context,
                                          cg_battle_reward_player_result *result)
{
    cg_character_runtime *owner;
    int32_t previous_experience;
    int32_t value;
    int status;

    if (context == NULL || context->credit == NULL || context->growth == NULL || result == NULL ||
        context->points_updated == NULL || context->recalculate == NULL || context->primary == NULL ||
        context->secondary == NULL || context->map_updated == NULL ||
        (context->messages_enabled && context->message == NULL)) return -1;
    owner = cg_character_pool_get(context->credit->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 || (owner->state.data_flags & UINT32_C(1)) != 0) return 0;
    memset(result, 0, sizeof(*result));
    previous_experience = owner->state.integers[41];
    status = cg_battle_settlement_reward_credit(number, context->credit, &result->credit);
    if (status != 1) return status;
    if (!cg_character_gain_levels(&owner->state, context->growth, &result->levels)) {
        owner->state.integers[41] = previous_experience;
        owner->work_778 = result->credit.original;
        return -1;
    }
    owner->work_778 = 0;
    if (context->messages_enabled && (owner->state.data_flags & UINT32_C(2)) != 0 && result->credit.credited > 0)
        (void)context->message(context->context, number, 0, result->credit.credited);
    if ((owner->work_6bc & UINT32_C(0x10000)) != 0) {
        value = signed_value((uint32_t)owner->state.integers[60] + 1u);
        owner->state.integers[60] = value > 100 ? 100 : value;
        owner->work_6bc &= ~UINT32_C(0x10000);
    }
    if (result->levels == 0) {
        (void)context->primary(context->context, number, UINT32_C(0x2000));
        return 1;
    }
    if (context->messages_enabled && (owner->state.data_flags & UINT32_C(2)) != 0)
        (void)context->message(context->context, number, 1, owner->state.integers[8]);
    owner->state.integers[42] = signed_value((uint32_t)owner->state.integers[42] +
        (uint32_t)context->growth->character_points * (uint32_t)result->levels);
    (void)context->points_updated(context->context, number);
    value = signed_value((uint32_t)owner->state.integers[60] + 2u);
    owner->state.integers[60] = value > 100 ? 100 : value;
    return reward_player_recalculate(owner, context, result);
}

static int reward_pet_recalculate(int number, int slot, cg_character_pet_slot *pet,
                                      const cg_battle_reward_pet_context *context, cg_battle_reward_pet_result *result)
{
    result->recalculate_pending = 1;
    if (context->recalculate(context->context, number, slot) != 1) return -1;
    result->recalculate_pending = 0;
    if (!result->processed) (void)context->changed(context->context, number, slot, UINT32_MAX);
    else if (result->levels > 0 && (pet->work_858 == 0 ||
        cg_character_pool_get(context->credit->characters, pet->work_85c) == NULL)) {
        (void)context->changed(context->context, number, slot, UINT32_MAX);
        (void)context->details(context->context, number, slot);
    }
    return 1;
}

int cg_battle_settlement_reward_pet(int number, int slot, const cg_battle_reward_pet_context *context,
                                       cg_battle_reward_pet_result *result)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_pet previous_pet;
    int32_t previous_credit;
    int32_t previous_option;
    unsigned mode;
    int i;

    if (context == NULL || context->credit == NULL || context->growth == NULL || context->loyalty == NULL ||
        context->skills == NULL || context->skills->actors == NULL || result == NULL || slot < 0 || slot >= 5 ||
        context->points_updated == NULL || context->recalculate == NULL || context->changed == NULL ||
        context->details == NULL || (context->messages_enabled && context->message == NULL)) return -1;
    characters = context->credit->characters;
    if (characters == NULL || context->skills->actors->characters != characters) return -1;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    memset(result, 0, sizeof(*result));
    pet = cg_character_pool_pet(characters, number, 0, slot);
    if (pet == NULL) return 0;
    if ((pet->pet.data_flags & UINT32_C(1)) != 0) pet->work_778 = 0;
    mode = (uint32_t)pet->pet.fields[70] & 15u;
    if (mode != 1 && mode != 2) {
        pet->work_778 = 0;
        return reward_pet_recalculate(number, slot, pet, context, result);
    }
    previous_pet = pet->pet;
    previous_credit = pet->work_778;
    previous_option = owner->work_a94;
    if (pet->work_778 > 0 && cg_battle_skill_pet_experience_bonus(number, slot, context->skills) < 0) goto failed;
    if (cg_battle_settlement_reward_credit(pet->number, context->credit, &result->credit) != 1 ||
        !cg_character_pet_gain_levels(&pet->pet, context->growth, &result->levels)) goto failed;
    if (result->levels > 0) {
        for (i = 0; i < result->levels; ++i) {
            if (!cg_character_pet_grow(&pet->pet, context->growth->maximum_allocation,
                context->growth->pet_points, context->growth->random, context->growth->random_context) ||
                !cg_character_pool_adjust_pet_loyalty(characters, pet->number, 500, context->loyalty)) goto failed;
        }
        pet->work_7e8 = 1;
    }
    if (context->messages_enabled && (owner->state.data_flags & UINT32_C(2)) != 0) {
        if (result->credit.credited > 0)
            (void)context->message(context->context, number, slot, 0, result->credit.credited);
        if (result->levels > 0)
            (void)context->message(context->context, number, slot, 1, pet->pet.fields[8]);
    }
    result->processed = 1;
    (void)context->points_updated(context->context, number, slot);
    i = reward_pet_recalculate(number, slot, pet, context, result);
    pet->work_778 = 0;
    return i;

failed:
    pet->pet = previous_pet;
    pet->work_778 = previous_credit;
    owner->work_a94 = previous_option;
    return -1;
}

int cg_battle_settlement_reward_skills(int side, int slot, const cg_battle_death_context *context,
                                          cg_battle_output *output)
{
    cg_battle_entry *entry;
    cg_character_runtime *owner;
    char number[8];
    uint32_t flags;
    size_t i;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->characters->characters == NULL || output == NULL || output->data == NULL ||
        output->used >= output->capacity || output->data[output->used] != '\0' ||
        side < 0 || side >= 2 || slot < 0 || slot >= 10) return -1;
    entry = &context->battle->roster.entries[side][slot];
    owner = cg_character_pool_get(context->characters->characters, entry->character);
    if (owner == NULL || owner->state.integers[0] != 1 || owner->skill_count > 30) return -1;
    if ((owner->state.data_flags & UINT32_C(1)) != 0) return 0;
    for (i = 0; i < owner->skill_count; ++i) {
        if (entry->fields[11 + i] > 0) {
            flags = (uint32_t)entry->fields[41];
            if (!cg_protocol_integer_encode(entry->fields[11 + i], number, sizeof(number)) ||
                cg_battle_output_append(output, "%X|%s", (unsigned)((flags >> i) & 1u), number) < 0)
                return -1;
            entry->fields[11 + i] = 0;
            entry->fields[41] = signed_value(flags & ~(UINT32_C(1) << i));
        }
        if (cg_battle_output_append_text(output, ",") < 0) return -1;
    }
    return 1;
}

int cg_battle_settlement_reward_tail(int side, int slot, const cg_battle_reward_player_result *player,
                                        const cg_battle_reward_pet_result pets[5],
                                        const cg_battle_reward_tail_context *context)
{
    cg_battle_reward_record records[4] = {{0, -1, 0}, {0, -1, 0}, {0, -1, 0}, {0, -1, 0}};
    cg_battle_loot_reward_result items;
    cg_battle_runtime *battle;
    cg_character_runtime *owner;
    uint32_t position_bit;
    char item_text[512] = {0};
    char skill_text[512] = {0};
    char text[1024] = {0};
    cg_battle_output item_output = {item_text, sizeof(item_text), 0, NULL};
    cg_battle_output skill_output = {skill_text, sizeof(skill_text), 0, NULL};
    cg_battle_output output = {text, sizeof(text), 0, NULL};
    int index = 1;
    int i;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL ||
        context->loot == NULL || context->loot->loot == NULL || context->deliver == NULL ||
        context->passive == NULL || context->experience == NULL || context->experience->skills == NULL ||
        context->experience->skills->actors == NULL ||
        context->experience->skills->actors->characters != context->death->characters->characters ||
        context->inventory == NULL || player == NULL || pets == NULL ||
        side < 0 || side >= 2 || slot < 0 || slot >= 10 ||
        context->death->battle->side_kind[side] != 0 ||
        context->loot->loot->battle != context->death->battle ||
        context->loot->loot->characters != context->death->characters) return -1;
    owner = cg_character_pool_get(context->death->characters->characters,
        context->death->battle->roster.entries[side][slot].character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if ((owner->state.data_flags & UINT32_C(1)) != 0 || context->death->battle->type == 2) return 0;
    if (cg_battle_skill_reward_passives(context->death->battle, owner->number,
        context->passive, context->experience) != 1) return -1;
    battle = context->death->battle;
    position_bit = UINT32_C(1) << (side * 10 + slot);
    if ((battle->settlement_reward_fame_positions & position_bit) == 0) {
        if (((uint32_t)battle->roster.entries[side][slot].fields[3] & UINT32_C(4)) == 0 &&
            cg_battle_skill_reward_fame(owner, context->death->fame) != 1) return -1;
        battle->settlement_reward_fame_positions |= position_bit;
    }
    records[0].slot = -2;
    records[0].experience = player->credit.credited;
    records[0].level_up = player->levels > 0;
    for (i = 0; i < 5 && index < 4; ++i) {
        if (!pets[i].processed) continue;
        records[index].slot = i;
        records[index].experience = pets[i].credit.credited;
        records[index].level_up = pets[i].levels > 0;
        ++index;
    }
    if (cg_battle_loot_reward(side, slot, context->loot, &item_output, &items) != 1 ||
        cg_battle_settlement_reward_skills(side, slot, context->death, &skill_output) != 1 ||
        cg_battle_output_reward(&output, records, item_text, skill_text) != 1) return -1;
    (void)context->deliver(context->context, owner->number, text);
    if (items.count != 0)
        (void)context->inventory(context->context, owner->number, items.slots, items.count);
    return 1;
}

int cg_battle_settlement_reward_grant(int side, int slot, const cg_battle_reward_grant_context *context,
                                         cg_battle_reward_grant_result *result)
{
    static const int equipment[8] = {0, 1, 2, 3, 4, 5, 7, 0};
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_battle_runtime *battle;
    cg_battle_reward_grant_result *saved;
    uint8_t *progress;
    uint8_t pet_bit;
    int inventory[28];
    uint32_t page;
    size_t skill;
    int i;
    int status;

    if (context == NULL || context->player == NULL || context->player->credit == NULL ||
        context->pet == NULL || context->pet->credit == NULL || context->tail == NULL ||
        context->tail->death == NULL || context->tail->death->battle == NULL ||
        context->tail->death->characters == NULL || context->level_updated == NULL ||
        context->skill_updated == NULL || context->inventory == NULL || result == NULL ||
        side < 0 || side >= 2 || slot < 0 || slot >= 10) return -1;
    characters = context->tail->death->characters->characters;
    if (characters == NULL || context->player->credit->characters != characters ||
        context->pet->credit->characters != characters) return -1;
    battle = context->tail->death->battle;
    memset(result, 0, sizeof(*result));
    if (battle->type == 2 || battle->side_kind[side] != 0) return 0;
    owner = cg_character_pool_get(characters, battle->roster.entries[side][slot].character);
    if (owner == NULL || owner->state.integers[0] != 1 || (owner->state.data_flags & UINT32_C(1)) != 0) return 0;
    if (owner->skill_count > 30 || (owner->skill_count != 0 && owner->skills == NULL)) return -1;
    saved = &battle->settlement_rewards[side][slot];
    progress = &battle->settlement_reward_progress[side][slot];
    if ((*progress & 1u) != 0) result->player = saved->player;
    else {
        if (saved->player.recalculate_pending) {
            result->player = saved->player;
            status = reward_player_recalculate(owner, context->player, &result->player);
        } else status = cg_battle_settlement_reward_player(owner->number, context->player, &result->player);
        saved->player = result->player;
        if (status != 1) return -1;
    }
    if ((*progress & 1u) == 0 && result->player.levels > 0) {
        (void)context->level_updated(context->context, owner->number);
        for (skill = 0; skill < owner->skill_count; ++skill) {
            if (owner->skills[skill].id != -1)
                (void)context->skill_updated(context->context, owner->number, (int)skill);
        }
        memcpy(inventory, equipment, sizeof(equipment));
        page = (uint32_t)owner->inventory_page * 20u;
        for (i = 8; i < 28; ++i) inventory[i] = signed_value(page + (uint32_t)i);
        (void)context->inventory(context->context, owner->number, inventory, 28);
    }
    *progress |= 1u;
    for (i = 0; i < 5; ++i) {
        pet_bit = (uint8_t)(2u << i);
        if ((*progress & pet_bit) != 0) result->pets[i] = saved->pets[i];
        else {
            if (saved->pets[i].recalculate_pending) {
                cg_character_pet_slot *pet = cg_character_pool_pet(characters, owner->number, 0, i);

                if (pet == NULL) return -1;
                result->pets[i] = saved->pets[i];
                status = reward_pet_recalculate(owner->number, i, pet, context->pet, &result->pets[i]);
            } else status = cg_battle_settlement_reward_pet(owner->number, i, context->pet, &result->pets[i]);
            saved->pets[i] = result->pets[i];
            if (status < 0) return -1;
            *progress |= pet_bit;
        }
    }
    return cg_battle_settlement_reward_tail(side, slot, &result->player, result->pets, context->tail);
}

int cg_battle_settlement_finish_actor(void *context, int side, int slot)
{
    const cg_battle_finish_actor_context *access = context;
    cg_battle_runtime *battle;
    cg_character_runtime *owner;
    cg_battle_reward_grant_result reward;
    cg_battle_duel_update score;
    int notify;
    int status;
    uint32_t position_bit;

    if (access == NULL || access->death == NULL || access->death->battle == NULL ||
        access->death->characters == NULL || access->death->characters->characters == NULL ||
        access->enemies == NULL || side < 0 || side >= 2 || slot < 0 || slot >= 10) return -1;
    if (access->death->battle->accounting_mode == 1) {
        if (access->duel_updated == NULL) return -1;
    } else if (access->death->battle->type == 2) return 1;
    else if (access->grant == NULL || access->grant->tail == NULL ||
        access->grant->tail->death != access->death) return -1;
    battle = access->death->battle;
    position_bit = UINT32_C(1) << (side * 10 + slot);
    owner = cg_character_pool_get(access->death->characters->characters,
        battle->roster.entries[side][slot].character);
    if (owner != NULL && owner->state.integers[0] == 1 &&
        (battle->settlement_fame_positions & position_bit) == 0) {
        if (cg_battle_skill_finish_fame(battle, owner, access->death->fame) != 1) return -1;
        battle->settlement_fame_positions |= position_bit;
    }
    if (access->death->battle->accounting_mode == 1) {
        status = cg_battle_settlement_duel_score(side, slot, access->enemies, access->death, &score, &notify);
        if (status < 0) return -1;
        if (notify) (void)access->duel_updated(access->context, &score);
        return 1;
    }
    return cg_battle_settlement_reward_grant(side, slot, access->grant, &reward) < 0 ? -1 : 1;
}

int cg_battle_settlement_finish(const cg_battle_finish_context *context)
{
    const cg_battle_death_context *death;
    cg_battle_runtime *battle;
    cg_battle_reward_preparation preparation;

    if (context == NULL || context->actors == NULL || context->actors->death == NULL ||
        context->actors->death->battle == NULL || context->exit == NULL ||
        context->exit->death != context->actors->death || context->battles == NULL ||
        context->speed_check == NULL || context->maximum_items < 0 || context->maximum_items > 28) return -1;
    death = context->actors->death;
    battle = death->battle;
    if (battle->number < 0 || (size_t)battle->number >= context->count ||
        battle != &context->battles[battle->number] || !battle->active) return -1;
    if (battle->winner == 0 && battle->type == 1 && battle->completion != NULL) {
        void (*completion)(int battle, void *context) = battle->completion;
        void *completion_context = battle->completion_context;

        battle->completion = NULL;
        battle->completion_context = NULL;
        completion(battle->number, completion_context);
    }
    if (!battle->settlement_prepared) {
        if (context->speed_check(context->context, battle->number) != 1) return -1;
        if (battle->type != 2 && battle->accounting_mode != 1) {
            if (context->rewards == NULL || context->rewards->death != death || context->loot == NULL ||
                context->loot->pooled != context->pooled || context->loot->maximum_items != context->maximum_items ||
                cg_battle_settlement_reward_distribution(context->rewards, context->loot, &preparation) != 1) return -1;
        } else if (battle->type == 2 && cg_battle_settlement_duel_distribution(death) < 0) return -1;
        battle->settlement_prepared = 1;
    }
    return cg_battle_exit_finished(context->exit, context->battles, context->count,
        context->actors->enemies, context->maximum_items, context->pooled,
        cg_battle_settlement_finish_actor, (void *)context->actors);
}

int cg_battle_settlement_credit_tag(void *context, int character, int32_t *value)
{
    const cg_battle_settlement_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;

    if (access == NULL || access->death == NULL || access->death->characters == NULL || value == NULL) return 0;
    owner = cg_character_pool_get(access->death->characters->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1) {
        *value = owner->work_830;
        return 1;
    }
    pet = cg_character_pool_pet_by_number(access->death->characters->characters, character);
    if (pet != NULL && pet->pet.fields[0] == 3) {
        *value = 0;
        return 1;
    }
    enemy = cg_battle_enemy_get(access->enemies, character);
    if (enemy == NULL) return 0;
    *value = enemy->work_830;
    return 1;
}

static int fields(int number, cg_character_pool *characters, cg_battle_enemy_store *enemies,
                    int32_t **integers, uint32_t **flags)
{
    cg_character_runtime *owner = cg_character_pool_get(characters, number);
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;

    if (owner != NULL) {
        *integers = owner->state.integers;
        *flags = &owner->state.data_flags;
        return 1;
    }
    pet = cg_character_pool_pet_by_number(characters, number);
    if (pet != NULL) {
        *integers = pet->pet.fields;
        *flags = &pet->pet.data_flags;
        return 1;
    }
    enemy = cg_battle_enemy_get(enemies, number);
    if (enemy == NULL) return 0;
    *integers = enemy->state.integers;
    *flags = &enemy->state.data_flags;
    return 1;
}

int cg_battle_settlement_combination_credit(int victim, const int positions[11], int credit_index,
                                              const cg_battle_settlement_context *context,
                                              cg_battle_combination_credit_result *result)
{
    const cg_battle_death_context *death;
    cg_battle_character_view target;
    cg_battle_character_view source;
    cg_battle_actor_state actor;
    int32_t work_830;
    int victim_position;
    int number;
    int i;

    if (context == NULL || context->death == NULL || positions == NULL || result == NULL) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->characters->characters != death->skills->actors->characters ||
        cg_battle_character_read(death->characters, victim, &target) != 1) return -1;
    memset(result, 0, sizeof(*result));
    result->last_member = -1;
    for (i = 0; i < 10; ++i) result->recipients[i] = -1;
    if (target.hp > 0) return 0;
    while (result->participants < 10 && positions[result->participants] != -1) ++result->participants;
    if (result->participants == 0) return 0;
    if (credit_index < 0 || credit_index >= result->participants ||
        (death->battle->type != 2 && (context->loot == NULL || context->loot->battle != death->battle ||
            context->loot->characters != death->characters)) ||
        cg_battle_settlement_credit_tag((void *)context, victim, &work_830) != 1) return -1;
    victim_position = cg_battle_roster_position(&death->battle->roster, victim, death->characters);
    for (i = 0; i < result->participants; ++i) {
        number = cg_battle_roster_character(&death->battle->roster, positions[i], death->characters);
        result->last_member = number;
        if (cg_battle_character_read(death->characters, number, &source) != 1) continue;
        if (source.kind == 3 && !cg_battle_skill_pet_loyalty(number, source.level < target.level ? 20 : 2,
                                                               death->loyalty_job_rate, death->skills)) return -1;
        if (source.level <= target.level && cg_battle_skill_kill_fame(death->battle, positions[i], victim_position,
                work_830, death->characters, death->skills->jobs, death->fame) != 1) return -1;
        if (death->battle->type != 2) {
            if (cg_battle_loot_account_reflected(victim, number, result->participants, credit_index == i,
                    context->enemies, death, context->loot, &result->recipients[i]) < 0 ||
                cg_battle_actor_read(death->skills->actors, number, &actor) != 1) return -1;
            actor.defeat_count = signed_value((uint32_t)actor.defeat_count + 1u);
            if (cg_battle_actor_write(death->skills->actors, number, &actor) != 1) return -1;
        }
        ++result->processed;
    }
    return 1;
}

int cg_battle_settlement_combination_target_death(int victim, int last_attacker, int severity,
                                                    const int positions[11],
                                                    const cg_battle_death_resolution_context *context,
                                                    const cg_battle_magic_death_notifications *notifications,
                                                    cg_battle_physical_death_result *result)
{
    const cg_battle_settlement_context *settlement;
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_battle_enemy *enemy;
    int32_t *integers;
    uint32_t *data_flags;
    int32_t work_830;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        result == NULL || positions == NULL || severity < 0 || severity > 2) return -1;
    settlement = context->settlement;
    death = settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->skills->actors->characters != death->characters->characters ||
        cg_battle_character_read(death->characters, victim, &view) != 1) return -1;
    memset(result, 0, sizeof(*result));
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    if (view.hp > 0) return 0;
    if (notifications == NULL || notifications->appearance == NULL ||
        (severity != 0 && view.kind == 3 && notifications->pet_changed == NULL) ||
        !fields(victim, death->characters->characters, settlement->enemies, &integers, &data_flags) ||
        cg_battle_settlement_credit_tag((void *)settlement, victim, &work_830) != 1 ||
        cg_battle_actor_read(death->skills->actors, victim, &actor) != 1) return -1;
    integers[9] = 0;
    actor.state = 6;
    if (severity != 0) actor.flags |= 1u;
    if (cg_battle_actor_write(death->skills->actors, victim, &actor) != 1) return -1;
    if (severity != 0 && view.kind == 3) {
        if (!cg_battle_actor_death_prepare(death->characters->characters, victim, 1, &result->pet_change)) return -1;
        if (result->pet_change.owner != -1)
            notifications->pet_changed(notifications->context, result->pet_change.owner,
                                      result->pet_change.previous_pet, UINT32_C(0x1000000));
    }
    if ((death->battle->type == 2 || death->battle->accounting_mode == 1) &&
        cg_battle_settlement_account(victim, last_attacker, positions, settlement, &result->accounting) != 1) return -1;
    *data_flags |= 1u;
    if (view.kind == 1 || view.kind == 3) {
        if (!cg_battle_actor_death_cleanup(death->characters->characters, victim)) return -1;
        if (view.kind == 1) {
            owner = cg_character_pool_get(death->characters->characters, victim);
            if (owner == NULL) return -1;
            owner->work_5390 = -1;
        }
    } else {
        enemy = cg_battle_enemy_get(settlement->enemies, victim);
        if (enemy == NULL) return -2;
        if (enemy->work_7f4 != 0) enemy->work_7f4 = enemy->work_7f8 = 0;
    }
    notifications->appearance(notifications->context, victim);
    return cg_battle_settlement_resolve(victim, severity == 0 ? victim : -1, severity != 0,
                                           work_830, context, &result->resolution);
}

int cg_battle_settlement_combination_reflected_death(int victim, int attacker, int last_victim, int severity,
                                                       int positions[11],
                                                       const cg_battle_death_resolution_context *context,
                                                       const cg_battle_magic_death_notifications *notifications,
                                                       cg_battle_physical_death_result *result)
{
    const cg_battle_settlement_context *settlement;
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_battle_character_view source;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *integers;
    uint32_t *data_flags;
    int32_t work_830;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        result == NULL || positions == NULL || severity < 0 || severity > 2) return -1;
    settlement = context->settlement;
    death = settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->skills->actors->characters != death->characters->characters)
        return -1;
    memset(result, 0, sizeof(*result));
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    if (cg_battle_character_read(death->characters, victim, &view) != 1 ||
        cg_battle_character_read(death->characters, attacker, &source) != 1 || view.hp > 0) return 0;
    if (notifications == NULL || notifications->appearance == NULL || death->injury == NULL ||
        death->injury->battle != death->battle || death->injury->characters != death->characters ||
        (severity != 0 && view.kind == 3 && notifications->pet_changed == NULL) ||
        !fields(victim, death->characters->characters, settlement->enemies, &integers, &data_flags) ||
        cg_battle_settlement_credit_tag((void *)settlement, victim, &work_830) != 1) return -1;
    integers[9] = 0;
    if (severity != 0) {
        if (cg_battle_actor_read(death->skills->actors, victim, &actor) != 1) return -1;
        actor.flags |= 1u;
        actor.state = 6;
        if (cg_battle_actor_write(death->skills->actors, victim, &actor) != 1) return -1;
        if (view.kind == 3) {
            if (!cg_battle_actor_death_prepare(death->characters->characters, victim, 1, &result->pet_change)) return -1;
            if (result->pet_change.owner != -1)
                notifications->pet_changed(notifications->context, result->pet_change.owner,
                                          result->pet_change.previous_pet, UINT32_C(0x1000000));
        }
    }
    positions[0] = cg_battle_roster_position(&death->battle->roster, attacker, death->characters);
    positions[1] = -1;
    if (cg_battle_settlement_account(victim, attacker, positions, settlement, &result->accounting) != 1) return -1;
    *data_flags |= 1u;
    owner = cg_character_pool_get(death->characters->characters, victim);
    if (owner != NULL) {
        if (owner->work_7f4 != 0) owner->work_7f4 = owner->work_7f8 = 0;
    } else {
        pet = cg_character_pool_pet_by_number(death->characters->characters, victim);
        if (pet != NULL) {
            if (pet->work_7f4 != 0) pet->work_7f4 = pet->work_7f8 = 0;
        } else {
            enemy = cg_battle_enemy_get(settlement->enemies, victim);
            if (enemy == NULL) return -2;
            if (enemy->work_7f4 != 0) enemy->work_7f4 = enemy->work_7f8 = 0;
        }
    }
    owner = cg_character_pool_get(death->characters->characters, last_victim);
    if (owner != NULL && owner->state.integers[0] == 1) {
        owner->work_5390 = -1;
        owner->work_5398 = 0;
    }
    notifications->appearance(notifications->context, victim);
    if (cg_battle_injury_apply(victim, attacker, 0, 0, death->injury) == -2) return -1;
    return cg_battle_settlement_resolve(victim, attacker, severity != 0, work_830, context, &result->resolution);
}

int cg_battle_settlement_special(const int positions[10], cg_battle_enemy_store *enemies,
                                    const cg_battle_death_context *context,
                                    cg_battle_special_settlement_result *result)
{
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    cg_battle_duel_update *update;
    int recipients[10];
    int32_t *integers;
    uint32_t *flags;
    int32_t experience;
    int32_t total;
    int source_side;
    int number;
    int side;
    int slot;
    int status;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->characters->characters == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->skills->actors->characters != context->characters->characters || result == NULL) return -1;
    result->deaths = 0;
    result->update_count = 0;
    status = cg_battle_death_special_recipients(positions, &source_side, recipients, context);
    if (status != 1) return status;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            number = context->battle->roster.entries[side][slot].character;
            if (cg_battle_character_read(context->characters, number, &view) != 1 ||
                view.hp > 0 || (view.flags & 1u) != 0) continue;
            if (!fields(number, context->characters->characters, enemies, &integers, &flags)) return -1;
            experience = view.kind == 1 ? integers[245] : view.kind == 2 ? integers[48] : 0;
            status = cg_battle_death_special_experience(number, side, source_side, recipients, experience, context);
            if (status < 0) return -1;
            *flags |= 1u;
            if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1) return -1;
            actor.death_count = signed_value((uint32_t)actor.death_count + 1u);
            if (cg_battle_actor_write(context->skills->actors, number, &actor) != 1) return -1;
            ++result->deaths;
            if ((actor.flags & 1u) == 0 || view.kind == 3 || context->battle->side_kind[side] != 0) continue;
            total = signed_value((uint32_t)integers[245] + (uint32_t)actor.experience_credit);
            if (total < 0) total = 0;
            integers[245] = total > 100000000 ? 100000000 : total;
            if (context->battle->round == 1 && actor.experience_credit == 0) continue;
            update = &result->updates[result->update_count++];
            update->character = number;
            update->change = actor.experience_credit;
            update->total = total;
        }
    }
    return 1;
}

int cg_battle_settlement_duel_escape(int character, const cg_battle_death_context *context,
                                    cg_battle_duel_escape_result *result)
{
    cg_character_runtime *owner;
    cg_battle_actor_state actor;
    cg_battle_actor_state recipient;
    cg_battle_character_view view;
    int number;
    int slot;
    int side;
    int32_t amount;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->skills == NULL || context->skills->actors == NULL || result == NULL ||
        context->characters->characters != context->skills->actors->characters) return -1;
    memset(result, 0, sizeof(*result));
    if (context->battle->type != 2) return 0;
    owner = cg_character_pool_get(context->characters->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        cg_battle_actor_read(context->skills->actors, character, &actor) != 1 ||
        actor.side < 0 || actor.side > 1) return -1;
    if ((context->battle->skill_flags & 1u) != 0) {
        actor.experience_credit = 0;
        return cg_battle_actor_write(context->skills->actors, character, &actor) == 1 ? 1 : -1;
    }
    side = 1 - actor.side;
    context->battle->skill_flags |= 2u;
    for (slot = 0; slot < 10; ++slot) {
        number = context->battle->roster.entries[side][slot].character;
        if (cg_battle_character_read(context->characters, number, &view) == 1 &&
            view.kind != 3 && (view.flags & 1u) == 0) ++result->recipients;
    }
    if (result->recipients == 0) return 1;
    amount = (int32_t)((double)owner->state.integers[245] * 0.1);
    if (amount < 1) amount = 1;
    result->penalty = signed_value(0u - (uint32_t)amount * 2u);
    actor.experience_credit = result->penalty;
    if (cg_battle_actor_write(context->skills->actors, character, &actor) != 1) return -1;
    result->share = amount / result->recipients;
    if (result->share < 1) result->share = 1;
    for (slot = 0; slot < 10; ++slot) {
        number = context->battle->roster.entries[side][slot].character;
        if (cg_battle_character_read(context->characters, number, &view) != 1 ||
            view.kind == 3 || (view.flags & 1u) != 0) continue;
        if (cg_battle_actor_read(context->skills->actors, number, &recipient) != 1) return -1;
        recipient.experience_credit = signed_value((uint32_t)recipient.experience_credit + (uint32_t)result->share);
        if (cg_battle_actor_write(context->skills->actors, number, &recipient) != 1) return -1;
    }
    return 1;
}

int cg_battle_settlement_duel_sacrifice(int character, const cg_battle_settlement_context *context,
                                         cg_battle_duel_escape_result *result)
{
    const cg_battle_death_context *death;
    cg_battle_actor_state actor;
    cg_battle_actor_state recipient;
    cg_battle_character_view view;
    cg_character_pet_slot *pet;
    int32_t *integers;
    uint32_t *flags;
    int32_t amount;
    int number;
    int side;
    int slot;

    if (context == NULL || context->death == NULL || result == NULL) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->characters->characters != death->skills->actors->characters)
        return -1;
    memset(result, 0, sizeof(*result));
    if (death->battle->type != 2) return 0;
    if (!fields(character, death->characters->characters, context->enemies, &integers, &flags) ||
        cg_battle_actor_read(death->skills->actors, character, &actor) != 1 ||
        actor.side < 0 || actor.side > 1) return -1;
    if ((death->battle->skill_flags & 1u) != 0) {
        actor.experience_credit = 0;
        return cg_battle_actor_write(death->skills->actors, character, &actor) == 1 ? 1 : -1;
    }
    side = 1 - actor.side;
    death->battle->skill_flags |= 2u;
    for (slot = 0; slot < 10; ++slot) {
        number = death->battle->roster.entries[side][slot].character;
        if (cg_battle_character_read(death->characters, number, &view) == 1 &&
            view.kind != 3 && (view.flags & 1u) == 0) ++result->recipients;
    }
    if (result->recipients == 0) return 1;
    pet = cg_character_pool_pet_by_number(death->characters->characters, character);
    amount = (int32_t)((double)(pet == NULL ? integers[245] : pet->work_3e0) * 0.1);
    if (amount < 1) amount = 1;
    result->penalty = signed_value(0u - (uint32_t)amount);
    actor.experience_credit = result->penalty;
    if (cg_battle_actor_write(death->skills->actors, character, &actor) != 1) return -1;
    result->share = amount / result->recipients;
    if (result->share < 1) result->share = 1;
    for (slot = 0; slot < 10; ++slot) {
        number = death->battle->roster.entries[side][slot].character;
        if (cg_battle_character_read(death->characters, number, &view) != 1 ||
            view.kind == 3 || (view.flags & 1u) != 0) continue;
        if (cg_battle_actor_read(death->skills->actors, number, &recipient) != 1) return -1;
        recipient.experience_credit = signed_value((uint32_t)recipient.experience_credit + (uint32_t)result->share);
        if (cg_battle_actor_write(death->skills->actors, number, &recipient) != 1) return -1;
    }
    return 1;
}

int cg_battle_settlement_duel_score(int side, int slot, cg_battle_enemy_store *enemies,
                                    const cg_battle_death_context *context,
                                    cg_battle_duel_update *result, int *notify)
{
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    int32_t *integers;
    uint32_t *flags;
    int number;
    int32_t total;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->skills == NULL || context->skills->actors == NULL || result == NULL || notify == NULL ||
        context->characters->characters != context->skills->actors->characters ||
        side < 0 || side > 1 || slot < 0 || slot >= 10) return -1;
    memset(result, 0, sizeof(*result));
    result->character = -1;
    *notify = 0;
    number = context->battle->roster.entries[side][slot].character;
    if (cg_battle_character_read(context->characters, number, &view) != 1 || view.kind == 3 ||
        context->battle->side_kind[side] != 0) return 0;
    if (!fields(number, context->characters->characters, enemies, &integers, &flags) ||
        cg_battle_actor_read(context->skills->actors, number, &actor) != 1) return -1;
    total = signed_value((uint32_t)integers[245] + (uint32_t)actor.experience_credit);
    if (total < 0) total = 0;
    integers[245] = total > 100000000 ? 100000000 : total;
    result->character = number;
    result->change = actor.experience_credit;
    result->total = total;
    *notify = context->battle->round != 1 || actor.experience_credit != 0;
    return 1;
}

int cg_battle_settlement_duel_distribution(const cg_battle_death_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_battle_runtime *battle;
    int32_t amount;
    int32_t total = 0;
    int32_t share;
    int32_t credit;
    int players = 0;
    int winner;
    int slot;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->characters->characters == NULL) return -1;
    battle = context->battle;
    winner = battle->winner;
    if (winner < 0 || winner >= 2) return 0;
    characters = context->characters->characters;
    for (slot = 0; slot < 10; ++slot) {
        owner = cg_character_pool_get(characters, battle->roster.entries[winner ^ 1][slot].character);
        if (owner == NULL || owner->state.integers[0] != 1) continue;
        amount = (int32_t)((double)owner->state.integers[245] * 0.1);
        owner->work_778 = signed_value((uint32_t)owner->work_778 - (uint32_t)amount);
        total = signed_value((uint32_t)total + (uint32_t)amount);
    }
    for (slot = 0; slot < 10; ++slot) {
        owner = cg_character_pool_get(characters, battle->roster.entries[winner][slot].character);
        if (owner != NULL && owner->state.integers[0] == 1) ++players;
    }
    if (players == 0) return 1;
    share = signed_value((uint32_t)battle->side_bonus[winner] + (uint32_t)total) / players;
    if (share < 1) share = 1;
    for (slot = 0; slot < 10; ++slot) {
        owner = cg_character_pool_get(characters, battle->roster.entries[winner][slot].character);
        if (owner == NULL || owner->state.integers[0] != 1) continue;
        credit = signed_value((uint32_t)owner->work_778 + (uint32_t)share);
        owner->work_778 = battle->round == 1 && credit < 2 ? 0 : credit;
    }
    return 1;
}

int cg_battle_settlement_account(int victim, int attacker, const int positions[10],
                                    const cg_battle_settlement_context *context,
                                    cg_battle_settlement_result *result)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    const cg_battle_death_context *death;
    int status;
    size_t i;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->skills == NULL ||
        context->death->skills->actors == NULL ||
        context->death->characters->characters != context->death->skills->actors->characters || result == NULL)
        return -1;
    death = context->death;
    result->recipient = -1;
    result->special.deaths = 0;
    result->special.update_count = 0;
    if (death->battle->accounting_mode == 1) {
        status = cg_battle_settlement_special(positions, context->enemies, death, &result->special);
        if (status != 1 || context->duel_updated == NULL) return status;
        for (i = 0; i < result->special.update_count; ++i)
            (void)context->duel_updated(context->duel_context, &result->special.updates[i]);
        return 1;
    }
    if (cg_battle_character_read(death->characters, attacker, &source) != 1 ||
        cg_battle_character_read(death->characters, victim, &target) != 1) return -1;
    if (source.kind != 2 && target.kind == 2 && attacker != victim)
        return cg_battle_loot_account_enemy(victim, attacker, context->enemies, death,
                                            context->loot, &result->recipient);
    status = cg_battle_death_account_start(victim, attacker, 0, death, &result->recipient);
    return status < 0 ? -1 : 1;
}

static int magic_prepare(int attacker, cg_battle_hit_actor *victim,
                                        const cg_battle_magic_hit_result *hit, int32_t work_830,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        int award_fame, cg_battle_magic_death_preparation *result)
{
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    const cg_battle_death_context *death;
    const cg_battle_injury_context *injury;
    int32_t *integers;
    uint32_t *flags;
    int positions[10];
    int victim_position;
    int status;
    int slot;

    if (victim == NULL || hit == NULL || context == NULL || context->death == NULL || result == NULL)
        return -1;
    if (hit->death_mode == -1 || hit->deferred) return 0;
    if (hit->death_mode < 0 || hit->death_mode > 1 || victim->hp > 0) return -1;
    death = context->death;
    injury = death->injury;
    if (death->battle == NULL || death->characters == NULL || death->characters->characters == NULL ||
        death->skills == NULL || death->skills->actors == NULL || injury == NULL ||
        injury->battle != death->battle || injury->characters != death->characters ||
        death->skills->actors->characters != death->characters->characters ||
        cg_battle_character_read(death->characters, victim->number, &view) != 1 || view.kind != victim->kind ||
        cg_battle_actor_read(death->skills->actors, victim->number, &actor) != 1 ||
        !fields(victim->number, death->characters->characters, context->enemies, &integers, &flags)) return -1;
    if ((view.kind == 1 && (notifications == NULL || notifications->appearance == NULL)) ||
        (view.kind == 3 && hit->death_mode == 1 &&
            (notifications == NULL || notifications->pet_changed == NULL))) return -1;
    result->flags = hit->flags;
    result->appearance_refreshes = 0;
    result->pet_change.owner = -1;
    result->pet_change.previous_pet = -1;
    result->accounting.recipient = -1;
    result->accounting.special.deaths = 0;
    result->accounting.special.update_count = 0;
    for (slot = 0; slot < 10; ++slot) positions[slot] = -1;
    positions[0] = cg_battle_roster_position(&death->battle->roster, attacker, death->characters);
    victim_position = cg_battle_roster_position(&death->battle->roster, victim->number, death->characters);
    if (award_fame && cg_battle_skill_kill_fame(death->battle, positions[0], victim_position, work_830,
                                    death->characters, death->skills->jobs, death->fame) != 1) return -1;
    victim->hp = 0;
    integers[9] = 0;
    if (hit->death_mode == 1) {
        if (view.kind == 1 || view.kind == 3) {
            if (!cg_battle_actor_death_prepare(death->characters->characters, victim->number, 1,
                                                &result->pet_change)) return -1;
            if (result->pet_change.owner != -1)
                notifications->pet_changed(notifications->context, result->pet_change.owner,
                    result->pet_change.previous_pet, UINT32_C(0x1000000));
        }
        else {
            if (cg_battle_actor_read(death->skills->actors, victim->number, &actor) != 1) return -1;
            actor.flags |= 1u;
            actor.state = 6;
            if (cg_battle_actor_write(death->skills->actors, victim->number, &actor) != 1) return -1;
        }
    }
    if (cg_battle_settlement_account(victim->number, attacker, positions, context, &result->accounting) != 1)
        return -1;
    *flags |= 1u;
    owner = cg_character_pool_get(death->characters->characters, victim->number);
    if (owner != NULL && view.kind == 1) {
        if (owner->work_7f4 != 0) {
            owner->work_7f4 = 0;
            owner->work_7f8 = 0;
        }
        owner->work_5390 = -1;
        owner->work_5398 = 0;
        if (notifications->appearance(notifications->context, victim->number) == 1)
            ++result->appearance_refreshes;
    }
    status = cg_battle_injury_apply(victim->number, attacker, hit->death_mode == 0 ? 1 : 0, 0, injury);
    if (status == -2) return -1;
    result->flags |= hit->death_mode == 0 ? UINT32_C(0x20) : UINT32_C(0x60);
    if (status == 0) result->flags |= UINT32_C(0x200000);
    return 1;
}

int cg_battle_settlement_magic_prepare(int attacker, cg_battle_hit_actor *victim,
                                        const cg_battle_magic_hit_result *hit, int32_t work_830,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_magic_death_preparation *result)
{
    return magic_prepare(attacker, victim, hit, work_830, context, notifications, 1, result);
}

int cg_battle_settlement_reflected_prepare(int caster, const cg_battle_magic_reflections *reflections,
                                            const cg_battle_magic_hit_result *hit, int32_t work_830,
                                            const cg_battle_settlement_context *context,
                                            const cg_battle_magic_death_notifications *notifications,
                                            cg_battle_magic_death_preparation *result)
{
    const cg_battle_death_context *death;
    cg_battle_hit_actor victim;
    cg_battle_character_view view;
    int caster_position;
    int position;
    int number;
    size_t i;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->skills == NULL ||
        context->death->skills->actors == NULL || reflections == NULL || reflections->count > 20 ||
        hit == NULL || result == NULL) return -1;
    if (reflections->count == 0 || hit->death_mode == -1 || hit->deferred) return 0;
    death = context->death;
    if (death->characters->characters != death->skills->actors->characters ||
        (!cg_battle_hit_character_read(death->characters->characters, caster, 0, 0, NULL, &victim) &&
         !cg_battle_enemy_hit_read(context->enemies, caster, 0, 0, NULL, &victim)) ||
        victim.hp > 0 || hit->death_mode < 0 || hit->death_mode > 1) return -1;
    caster_position = cg_battle_roster_position(&death->battle->roster, caster, death->characters);
    for (i = 0; i < reflections->count; ++i) {
        number = cg_battle_roster_character(&death->battle->roster, reflections->entries[i].position,
                                            death->characters);
        if (cg_battle_character_read(death->characters, number, &view) != 1) continue;
        position = cg_battle_roster_position(&death->battle->roster, number, death->characters);
        if (cg_battle_skill_kill_fame(death->battle, position, caster_position, work_830,
                                        death->characters, death->skills->jobs, death->fame) != 1) return -1;
    }
    return magic_prepare(caster, &victim, hit, work_830, context, notifications, 0, result);
}

int cg_battle_settlement_character_normal(int victim, int attacker,
                                            const cg_battle_settlement_context *context,
                                            const cg_battle_ai_context *ai, const cg_battle_talk_context *talk,
                                            const cg_battle_death_messages *messages,
                                            const cg_battle_normal_death_notifications *notifications,
                                            cg_battle_death_penalty_result *result)
{
    const cg_battle_death_context *death;
    cg_battle_character_view target;
    cg_battle_character_view source;
    cg_battle_actor_state actor;
    cg_battle_actor_state attacker_state;
    int status;

    if (context == NULL || context->death == NULL || result == NULL) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL || death->skills->actors == NULL ||
        death->characters->characters != death->skills->actors->characters || ai == NULL || talk == NULL ||
        ai->battle != death->battle || ai->characters != death->characters || ai->actors != death->skills->actors ||
        (messages != NULL && messages->enabled && messages->emit == NULL) ||
        cg_battle_character_read(death->characters, victim, &target) != 1 ||
        cg_battle_character_read(death->characters, attacker, &source) != 1 ||
        (target.kind != 1 && target.kind != 3)) return -1;
    if (death->battle->type != 2 && (death->battle->type != 1 || death->battle->work_18 != 0)) return -2;
    if (cg_battle_actor_read(death->skills->actors, attacker, &attacker_state) != 1) return -1;
    if (target.kind == 1 && death->battle->type == 1 &&
        (notifications == NULL || notifications->soul_lost == NULL || notifications->recalculate == NULL ||
            ((attacker_state.flags & 1u) == 0 && notifications->snapshot == NULL))) return -1;
    if (cg_battle_death_fame(victim, attacker, death) != 1 ||
        cg_battle_ai_talk_death(victim, death->battle->side_markers[1], ai, talk) < 0) return -1;
    status = cg_battle_death_normal_penalties(victim, attacker, death, result);
    if (status < 0) return -1;
    if (result->soul_lost) {
        if (!notifications->soul_lost(notifications->context, victim) ||
            !notifications->recalculate(notifications->context, victim)) return -1;
        if (cg_battle_actor_read(death->skills->actors, attacker, &attacker_state) != 1) return -1;
        if ((attacker_state.flags & 1u) == 0 && !notifications->snapshot(notifications->context, victim)) return -1;
    }
    if (death->battle->type == 2 && death->battle->work_18 == 0) {
        if (cg_battle_actor_read(death->skills->actors, victim, &actor) != 1) return -1;
        actor.action[0] = 0;
        if (cg_battle_actor_write(death->skills->actors, victim, &actor) != 1) return -1;
    }
    if (!cg_battle_death_clear_effects(victim, death)) return -1;
    if (messages != NULL && messages->enabled)
        messages->emit(messages->context, death->battle->number, victim, 0x2ba);
    return 1;
}

int cg_battle_settlement_enemy_normal(int victim, int attacker,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_ai_context *ai, const cg_battle_talk_context *talk,
                                        const cg_battle_death_messages *messages, int *removed)
{
    cg_battle_enemy *enemy;
    cg_battle_character_view source;
    const cg_battle_death_context *death;
    int status;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->skills == NULL ||
        context->death->skills->actors == NULL || removed == NULL ||
        (messages != NULL && messages->enabled && messages->emit == NULL)) return -1;
    death = context->death;
    *removed = 0;
    enemy = cg_battle_enemy_get(context->enemies, victim);
    if (enemy == NULL || enemy->state.integers[0] != 2 ||
        death->characters->characters != death->skills->actors->characters ||
        cg_battle_character_read(death->characters, attacker, &source) != 1) return -1;
    if (death->battle->type == 2) {
        if (!cg_battle_death_clear_effects(victim, death)) return -1;
        if (messages != NULL && messages->enabled)
            messages->emit(messages->context, death->battle->number, victim, 0x2ba);
        return 1;
    }
    if (context->loot == NULL || context->loot->battle != death->battle ||
        context->loot->characters != death->characters || context->loot->items == NULL ||
        context->loot->maximum_items < 0 || context->loot->maximum_items > 28 || ai == NULL || talk == NULL ||
        ai->battle != death->battle || ai->characters != death->characters || ai->actors != death->skills->actors)
        return -1;
    status = cg_battle_ai_talk_death(victim, death->battle->side_markers[1], ai, talk);
    if (status < 0 || cg_battle_death_credit(victim, attacker, 0, enemy->work_830, death) != 1) return -1;
    if (messages != NULL && messages->enabled)
        messages->emit(messages->context, death->battle->number, victim, 0x2b9);
    status = cg_battle_enemy_leave(victim, death->battle, context->enemies, context->loot->items,
                                    context->loot->maximum_items);
    if (status < 0) return -1;
    *removed = status;
    return 1;
}

int cg_battle_settlement_normal(int victim, int attacker, int32_t work_830,
                                    const cg_battle_settlement_context *context,
                                    const cg_battle_ai_context *ai, const cg_battle_talk_context *talk,
                                    const cg_battle_death_messages *messages,
                                    const cg_battle_normal_death_notifications *notifications,
                                    const cg_battle_exit_context *exit_context,
                                    cg_battle_normal_death_result *result)
{
    const cg_battle_death_context *death;
    cg_battle_character_view target;
    cg_battle_character_view source;
    int status;

    if (context == NULL || context->death == NULL || result == NULL) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL ||
        death->characters->characters != death->skills->actors->characters ||
        cg_battle_character_read(death->characters, victim, &target) != 1) return -1;
    memset(result, 0, sizeof(*result));
    if (target.kind == 2)
        return cg_battle_settlement_enemy_normal(victim, attacker, context, ai, talk, messages, &result->removed);
    if (target.kind != 1 && target.kind != 3) return -2;
    if (death->battle->type == 2 || (death->battle->type == 1 && death->battle->work_18 == 0))
        return cg_battle_settlement_character_normal(victim, attacker, context, ai, talk, messages,
                                                        notifications, &result->penalties);
    if (exit_context == NULL || exit_context->death != death || ai == NULL || talk == NULL ||
        ai->battle != death->battle || ai->characters != death->characters || ai->actors != death->skills->actors ||
        (messages != NULL && messages->enabled && messages->emit == NULL) ||
        cg_battle_character_read(death->characters, attacker, &source) != 1) return -1;
    if (cg_battle_death_fame(victim, attacker, death) != 1 ||
        cg_battle_ai_talk_death(victim, death->battle->side_markers[1], ai, talk) < 0 ||
        cg_battle_death_credit(victim, attacker, 0, work_830, death) != 1) return -1;
    if (messages != NULL && messages->enabled)
        messages->emit(messages->context, death->battle->number, victim, 0x2b9);
    status = cg_battle_exit_complete(victim, exit_context, &result->exit);
    result->removed = result->exit.count != 0;
    return status < 0 ? -1 : 1;
}

static void broadcast(const cg_battle_death_context *death, const cg_battle_death_messages *messages,
                        const char *text)
{
    cg_character_runtime *owner;
    int number;
    int side;
    int slot;

    if (messages == NULL || !messages->enabled) return;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            number = death->battle->roster.entries[side][slot].character;
            owner = cg_character_pool_get(death->characters->characters, number);
            if (owner == NULL || owner->state.integers[0] != 1 ||
                (owner->state.data_flags & 2u) == 0 || owner->work_4148 != 0) continue;
            messages->text(messages->context, number, text);
        }
    }
}

int cg_battle_settlement_enemy_severe(int victim, int attacker,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_ai_context *ai, const cg_battle_talk_context *talk,
                                        const cg_battle_death_messages *messages, int *removed)
{
    cg_battle_enemy *enemy;
    cg_battle_actor_state actor;
    const cg_battle_death_context *death;
    char name[33];
    char message[256];
    int status;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->skills == NULL ||
        context->death->skills->actors == NULL || context->loot == NULL || removed == NULL ||
        attacker < -1 || (messages != NULL && messages->text == NULL)) return -1;
    death = context->death;
    *removed = 0;
    enemy = cg_battle_enemy_get(context->enemies, victim);
    if (enemy == NULL || enemy->state.integers[0] != 2 || context->loot->battle != death->battle ||
        context->loot->characters != death->characters || context->loot->items == NULL ||
        context->loot->maximum_items < 0 || context->loot->maximum_items > 28 ||
        death->characters->characters != death->skills->actors->characters) return -1;
    if (death->battle->type != 2 && (ai == NULL || talk == NULL || ai->battle != death->battle ||
        ai->characters != death->characters || ai->actors != death->skills->actors)) return -1;
    for (status = 0; status < 32; ++status) name[status] = enemy->state.name[status];
    name[32] = '\0';
    status = snprintf(message, sizeof(message), messages == NULL || messages->fly_format == NULL ? "" :
                        messages->fly_format, name);
    if (status < 0 || (size_t)status >= sizeof(message)) return -1;
    if (attacker != -1 && cg_battle_death_credit(victim, attacker, 1, enemy->work_830, death) != 1) return -1;
    if (cg_battle_actor_read(death->skills->actors, victim, &actor) != 1) return -1;
    actor.flags |= 1u;
    if (cg_battle_actor_write(death->skills->actors, victim, &actor) != 1) return -1;
    if (death->battle->type != 2 &&
        cg_battle_ai_talk_death(victim, death->battle->side_markers[1], ai, talk) < 0) return -1;
    status = cg_battle_enemy_leave(victim, death->battle, context->enemies, context->loot->items,
                                    context->loot->maximum_items);
    if (status < 0) return -1;
    *removed = status;
    broadcast(death, messages, message);
    return 1;
}

static int pet_severe(int victim, int attacker, int self_exit,
                                    const cg_battle_settlement_context *context,
                                    const cg_battle_death_messages *messages,
                                    const cg_battle_exit_context *exit_context,
                                    cg_battle_normal_death_result *result)
{
    const cg_battle_death_context *death;
    cg_battle_character_view target;
    cg_battle_character_view rider;
    cg_character_pet_slot *pet;
    const char *source_name;
    char name[33];
    char message[256];
    int status;

    if (context == NULL || context->death == NULL || result == NULL || attacker < -1 ||
        exit_context == NULL || exit_context->death != context->death ||
        (messages != NULL && messages->text == NULL)) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL ||
        death->characters->characters != death->skills->actors->characters ||
        cg_battle_character_read(death->characters, victim, &target) != 1) return -1;
    if (target.kind != 3 || cg_battle_character_read(death->characters, target.rider, &rider) == 1) return -2;
    pet = cg_character_pool_pet_by_number(death->characters->characters, victim);
    if (pet == NULL) return -1;
    memset(result, 0, sizeof(*result));
    source_name = pet->pet.strings[1][0] == '\0' ? pet->pet.strings[0] : pet->pet.strings[1];
    memcpy(name, source_name, 32);
    name[32] = '\0';
    status = snprintf(message, sizeof(message), messages == NULL || messages->fly_format == NULL ? "" :
                        messages->fly_format, name);
    if (status < 0 || (size_t)status >= sizeof(message)) return -1;
    if (self_exit) {
        cg_character_runtime *owner = cg_character_pool_get(death->characters->characters, pet->owner_number);

        if (owner == NULL || owner->state.integers[0] != 1) return -1;
        owner->state.integers[64] = -1;
        result->penalties.victim = victim;
    } else if (cg_battle_death_severe_penalties(victim, attacker, death, &result->penalties) != 1) return -1;
    if (pet->work_778 > 0)
        death->battle->experience_total = signed_value((uint32_t)death->battle->experience_total -
                                                        (uint32_t)pet->work_778);
    pet->work_778 = 0;
    pet->pet.fields[70] = 0;
    status = cg_battle_exit_complete(victim, exit_context, &result->exit);
    result->removed = result->exit.count != 0;
    if (status < 0) return -1;
    broadcast(death, messages, message);
    return 1;
}

int cg_battle_settlement_pet_severe(int victim, int attacker,
                                    const cg_battle_settlement_context *context,
                                    const cg_battle_death_messages *messages,
                                    const cg_battle_exit_context *exit_context,
                                    cg_battle_normal_death_result *result)
{
    return pet_severe(victim, attacker, 0, context, messages, exit_context, result);
}

int cg_battle_settlement_forced_pet_exit(int victim, const cg_battle_exit_context *exit_context,
                                            cg_battle_exit_result *result)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int slot;
    int status;

    if (exit_context == NULL || exit_context->death == NULL || exit_context->death->characters == NULL ||
        exit_context->pet_changed == NULL || result == NULL) return -1;
    characters = exit_context->death->characters->characters;
    pet = cg_character_pool_pet_by_number(characters, victim);
    if (pet == NULL || pet->pet.fields[0] != 3) return 0;
    owner = cg_character_pool_get(characters, pet->owner_number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    slot = owner->state.integers[64];
    pet->work_778 = 0;
    pet->pet.fields[70] = 0;
    if (exit_context->pet_changed(exit_context->context, owner->number, slot, UINT32_C(0x1000000)) != 1)
        return -1;
    owner->state.integers[64] = -1;
    status = cg_battle_exit_complete(victim, exit_context, result);
    return status < 0 ? -1 : 1;
}

int cg_battle_settlement_forced_player_exit(int victim, const cg_battle_exit_context *exit_context,
                                               const cg_battle_player_fly_context *fly,
                                               cg_battle_player_fly_result *result)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_login_state destination;
    int status;

    if (exit_context == NULL || exit_context->death == NULL || exit_context->death->characters == NULL ||
        exit_context->recalculate == NULL || fly == NULL || fly->points == NULL || fly->party == NULL ||
        fly->move == NULL || fly->map_updated == NULL || result == NULL) return -1;
    characters = exit_context->death->characters->characters;
    owner = cg_character_pool_get(characters, victim);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    memset(result, 0, sizeof(*result));
    if (cg_battle_exit_battle_pet(victim, exit_context, &result->pet_exit) < 0) return -1;
    if (owner->work_8a8 > 0) {
        owner->state.integers[77] = signed_value((uint32_t)owner->state.integers[77] & ~UINT32_C(2));
        owner->work_8a8 = 0;
        owner->state.integers[2] = owner->state.integers[262];
        if (exit_context->recalculate(exit_context->context, victim) != 1) return -1;
    }
    owner->work_5390 = -1;
    owner->work_5398 = 0;
    if (!cg_character_pool_refresh_image(characters, victim, NULL)) return -1;
    destination = owner->state;
    if (cg_character_login_choose_point(&destination, fly->points, fly->random, fly->random_context)) {
        if (fly->move(fly->context, victim, destination.integers + 3) != 1 ||
            fly->map_updated(fly->context, victim) != 1) return -1;
    }
    if (cg_character_pool_leave_party(characters, victim, 0, fly->party) < 0) return -1;
    status = cg_battle_exit_complete(victim, exit_context, &result->player.exit);
    result->player.removed = result->player.exit.count != 0;
    return status < 0 ? -1 : 1;
}

static int player_severe(int victim, int attacker, int self_exit,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_death_messages *messages,
                                        const cg_battle_normal_death_notifications *notifications,
                                        const cg_battle_exit_context *exit_context,
                                        const cg_battle_player_fly_context *fly,
                                        cg_battle_player_fly_result *result)
{
    const cg_battle_death_context *death;
    cg_battle_character_view target;
    cg_battle_character_view rider;
    cg_character_runtime *owner;
    cg_character_login_state destination;
    char name[33];
    char message[256];
    int status;

    if (context == NULL || context->death == NULL || result == NULL || attacker < -1 ||
        exit_context == NULL || exit_context->death != context->death || fly == NULL ||
        (messages != NULL && messages->text == NULL)) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL ||
        death->characters->characters != death->skills->actors->characters ||
        cg_battle_character_read(death->characters, victim, &target) != 1) return -1;
    if (target.kind == 3 && cg_battle_character_read(death->characters, target.rider, &rider) == 1) {
        victim = target.rider;
        target = rider;
    }
    if (target.kind != 1) return -2;
    owner = cg_character_pool_get(death->characters->characters, victim);
    if (owner == NULL || fly->party == NULL || exit_context->dismount == NULL ||
        exit_context->recalculate == NULL || (death->battle->type != 2 &&
            (fly->points == NULL || fly->move == NULL || fly->map_updated == NULL ||
                (!self_exit && (notifications == NULL || notifications->soul_lost == NULL ||
                    notifications->recalculate == NULL || notifications->snapshot == NULL))))) return -1;
    memset(result, 0, sizeof(*result));
    if (cg_battle_exit_battle_pet(victim, exit_context, &result->pet_exit) < 0 ||
        (!self_exit && attacker != -1 && cg_battle_death_fame(victim, attacker, death) != 1)) return -1;
    if (death->battle->type == 2 && owner->work_7d8 != -1 &&
        cg_character_pool_dismount(death->characters->characters, victim, exit_context->dismount) != 1) return -1;
    memcpy(name, owner->state.name, 32);
    name[32] = '\0';
    status = snprintf(message, sizeof(message), fly->player_format == NULL ? "" : fly->player_format, name);
    if (status < 0 || (size_t)status >= sizeof(message)) return -1;
    if (self_exit) result->player.penalties.victim = victim;
    else if (cg_battle_death_severe_penalties(victim, attacker, death, &result->player.penalties) != 1) return -1;
    if (result->player.penalties.soul_lost) {
        if (!notifications->soul_lost(notifications->context, victim) ||
            !notifications->recalculate(notifications->context, victim)) return -1;
        if ((owner->work_6bc & 1u) == 0 && !notifications->snapshot(notifications->context, victim)) return -1;
    }
    if (death->battle->type != 2) {
        if (owner->work_8a8 > 0) {
            owner->state.integers[77] = signed_value((uint32_t)owner->state.integers[77] & ~UINT32_C(2));
            owner->work_8a8 = 0;
            owner->state.integers[2] = owner->state.integers[262];
            if (!exit_context->recalculate(exit_context->context, victim)) return -1;
        }
        if (owner->work_7f4 != 0) {
            owner->work_7f4 = 0;
            owner->work_7f8 = 0;
        }
        owner->work_5390 = -1;
        owner->work_5398 = 0;
        if (!cg_character_pool_refresh_image(death->characters->characters, victim, NULL)) return -1;
        if (owner->work_7d8 != -1 &&
            cg_character_pool_dismount(death->characters->characters, victim, exit_context->dismount) != 1) return -1;
        destination = owner->state;
        if (cg_character_login_choose_point(&destination, fly->points, fly->random, fly->random_context)) {
            if (fly->move(fly->context, victim, destination.integers + 3) != 1 ||
                fly->map_updated(fly->context, victim) != 1) return -1;
        }
    }
    status = cg_battle_exit_complete(victim, exit_context, &result->player.exit);
    result->player.removed = result->player.exit.count != 0;
    if (status < 0 || cg_character_pool_leave_party(death->characters->characters, victim, 0, fly->party) < 0) return -1;
    if (messages != NULL && messages->enabled && (owner->state.data_flags & 2u) != 0 &&
        owner->work_4148 == 0)
        messages->text(messages->context, victim, message);
    broadcast(death, messages, message);
    return 1;
}

int cg_battle_settlement_player_severe(int victim, int attacker,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_death_messages *messages,
                                        const cg_battle_normal_death_notifications *notifications,
                                        const cg_battle_exit_context *exit_context,
                                        const cg_battle_player_fly_context *fly,
                                        cg_battle_player_fly_result *result)
{
    return player_severe(victim, attacker, 0, context, messages, notifications, exit_context, fly, result);
}

int cg_battle_settlement_random_self_prepare(int caster, const cg_battle_death_resolution_context *context,
                                               const cg_battle_magic_death_notifications *notifications,
                                               cg_battle_death_pet_change *pet_change)
{
    const cg_battle_settlement_context *settlement;
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    int32_t *integers;
    uint32_t *data_flags;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        pet_change == NULL) return -1;
    settlement = context->settlement;
    death = settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->skills->actors->characters != death->characters->characters ||
        death->injury == NULL || death->injury->battle != death->battle ||
        death->injury->characters != death->characters ||
        cg_battle_character_read(death->characters, caster, &view) != 1 ||
        cg_battle_actor_read(death->skills->actors, caster, &actor) != 1 ||
        !fields(caster, death->characters->characters, settlement->enemies, &integers, &data_flags) ||
        (view.kind == 1 && (notifications == NULL || notifications->appearance == NULL)) ||
        (view.kind == 3 && (notifications == NULL || notifications->pet_changed == NULL))) return -1;
    pet_change->owner = pet_change->previous_pet = -1;
    actor.flags |= 1u;
    actor.state = 6;
    if (cg_battle_actor_write(death->skills->actors, caster, &actor) != 1) return -1;
    integers[9] = 0;
    if (view.kind == 3) {
        if (!cg_battle_actor_death_prepare(death->characters->characters, caster, 1, pet_change)) return -1;
        if (pet_change->owner != -1)
            notifications->pet_changed(notifications->context, pet_change->owner,
                                       pet_change->previous_pet, UINT32_C(0x1000000));
    }
    *data_flags |= 1u;
    if (view.kind == 1) {
        if (!cg_battle_actor_death_cleanup(death->characters->characters, caster)) return -1;
        owner = cg_character_pool_get(death->characters->characters, caster);
        if (owner == NULL) return -1;
        owner->work_5390 = -1;
        notifications->appearance(notifications->context, caster);
    }
    return cg_battle_injury_apply(caster, caster, 0, 0, death->injury) == -2 ? -1 : 1;
}

int cg_battle_settlement_random_self_exit(int caster, const cg_battle_death_resolution_context *context,
                                            cg_battle_death_resolution_result *result)
{
    const cg_battle_settlement_context *settlement;
    cg_battle_character_view target;
    cg_battle_character_view rider;
    int status;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        result == NULL) return -1;
    settlement = context->settlement;
    memset(result, 0, sizeof(*result));
    if (cg_battle_character_read(settlement->death->characters, caster, &target) != 1) return -1;
    if (target.kind == 3 && cg_battle_character_read(settlement->death->characters, target.rider, &rider) == 1)
        target = rider;
    if (target.kind == 1) {
        status = player_severe(caster, caster, 1, settlement, context->messages,
                                  context->notifications, context->exit, context->fly, &result->player_fly);
        result->removed = result->player_fly.player.removed;
        return status;
    }
    if (target.kind == 3) {
        status = pet_severe(caster, caster, 1, settlement, context->messages, context->exit, &result->normal);
        result->removed = result->normal.removed;
        return status;
    }
    if (target.kind == 2)
        return cg_battle_settlement_enemy_severe(caster, caster, settlement, context->ai, context->talk,
                                                    context->messages, &result->removed);
    return -2;
}

int cg_battle_settlement_resolve(int victim, int attacker, int mode, int32_t work_830,
                                    const cg_battle_death_resolution_context *context,
                                    cg_battle_death_resolution_result *result)
{
    const cg_battle_settlement_context *settlement;
    cg_battle_character_view target;
    cg_battle_character_view rider;
    int status;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        result == NULL || mode < 0 || mode > 1) return -1;
    settlement = context->settlement;
    memset(result, 0, sizeof(*result));
    if (mode == 0) {
        status = cg_battle_settlement_normal(victim, attacker, work_830, settlement, context->ai, context->talk,
                                                context->messages, context->notifications, context->exit, &result->normal);
        result->removed = result->normal.removed;
        return status;
    }
    if (cg_battle_character_read(settlement->death->characters, victim, &target) != 1) return -1;
    if (target.kind == 3 && cg_battle_character_read(settlement->death->characters, target.rider, &rider) == 1)
        target = rider;
    if (target.kind == 1) {
        status = cg_battle_settlement_player_severe(victim, attacker, settlement, context->messages,
                    context->notifications, context->exit, context->fly, &result->player_fly);
        result->removed = result->player_fly.player.removed;
        return status;
    }
    if (target.kind == 3) {
        status = cg_battle_settlement_pet_severe(victim, attacker, settlement, context->messages,
                                                    context->exit, &result->normal);
        result->removed = result->normal.removed;
        return status;
    }
    if (target.kind == 2)
        return cg_battle_settlement_enemy_severe(victim, attacker, settlement, context->ai, context->talk,
                                                    context->messages, &result->removed);
    return -2;
}

int cg_battle_settlement_direct_death(int position, int target,
                                        const cg_battle_direct_death_context *context,
                                        cg_battle_direct_death_result *result)
{
    const cg_battle_death_context *death;
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    int32_t *integers;
    uint32_t *flags;
    int32_t work_830;
    int positions[10];
    int attacker;
    int victim;
    int changed;
    int i;

    if (context == NULL || context->death == NULL || context->death->settlement == NULL ||
        context->death->settlement->death == NULL || context->output == NULL || result == NULL) return -1;
    death = context->death->settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->characters->characters == NULL ||
        death->characters->characters != death->skills->actors->characters) return -1;
    memset(result, 0, sizeof(*result));
    attacker = cg_battle_roster_character(&death->battle->roster, position, death->characters);
    victim = cg_battle_roster_character(&death->battle->roster, target, death->characters);
    if (position == target || cg_battle_actor_read(death->skills->actors, attacker, &actor) != 1 ||
        cg_battle_character_read(death->characters, victim, &view) != 1) return 0;
    if (!fields(victim, death->characters->characters, context->death->settlement->enemies, &integers, &flags)) return -1;
    if (cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], 0u, (unsigned)context->animation, (unsigned)position) < 0) return -1;
    result->performed = 1;
    integers[9] = 0;
    pet = cg_character_pool_pet_by_number(death->characters->characters, victim);
    if (pet != NULL && pet->work_858 != 0) {
        rider = cg_character_pool_get(death->characters->characters, pet->work_85c);
        if (rider != NULL) {
            rider->state.integers[9] = 0;
            pet->work_860 = 0;
        }
    }
    for (i = 0; i < 10; ++i) positions[i] = -1;
    positions[0] = cg_battle_roster_position(&death->battle->roster, attacker, death->characters);
    if (cg_battle_settlement_account(victim, attacker, positions, context->death->settlement,
                                        &result->accounting) < 0 ||
        !cg_battle_settlement_credit_tag((void *)context->death->settlement, victim, &work_830) ||
        cg_battle_skill_kill_fame(death->battle, positions[0],
            cg_battle_roster_position(&death->battle->roster, victim, death->characters), work_830,
            death->characters, death->skills->jobs, death->fame) < 0) return -1;
    *flags |= 1u;
    owner = cg_character_pool_get(death->characters->characters, victim);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->work_7f4 != 0) owner->work_7f4 = owner->work_7f8 = 0;
        owner->work_5390 = -1;
        owner->work_5398 = 0;
        if (!cg_character_pool_refresh_image(death->characters->characters, victim, &changed)) return -1;
    }
    if (cg_battle_settlement_resolve(victim, attacker, 0, work_830, context->death, &result->death) < 0 ||
        cg_battle_output_append(context->output, "d%X|f%X|A|", (unsigned)target, UINT32_C(0x80020)) < 0 ||
        cg_battle_output_append(context->output, "FF|") < 0) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_settlement_magic_death(int victim, int attacker, int32_t work_830,
                                        const cg_battle_magic_hit_result *hit,
                                        const cg_battle_magic_reflections *reflections,
                                        const cg_battle_magic_death_notifications *notifications,
                                        const cg_battle_death_resolution_context *context,
                                        cg_battle_magic_death_result *result)
{
    const cg_battle_settlement_context *settlement;
    cg_battle_hit_actor actor;
    int status;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        context->settlement->death->characters == NULL || hit == NULL || result == NULL ||
        (reflections != NULL && (victim != attacker || reflections->count > 20))) return -1;
    settlement = context->settlement;
    memset(result, 0, sizeof(*result));
    result->flags = hit->flags;
    if (hit->deferred || hit->death_mode == -1 || (reflections != NULL && reflections->count == 0)) return 0;
    if (reflections == NULL) {
        if (!cg_battle_hit_character_read(settlement->death->characters->characters, victim, 0, 0, NULL, &actor) &&
            !cg_battle_enemy_hit_read(settlement->enemies, victim, 0, 0, NULL, &actor)) return -1;
        status = cg_battle_settlement_magic_prepare(attacker, &actor, hit, work_830, settlement,
                                                    notifications, &result->preparation);
    }
    else status = cg_battle_settlement_reflected_prepare(victim, reflections, hit, work_830, settlement,
                                                            notifications, &result->preparation);
    if (status != 1) return status;
    result->flags = result->preparation.flags;
    return cg_battle_settlement_resolve(victim, attacker, hit->death_mode, work_830, context, &result->resolution);
}

int cg_battle_settlement_magic_attack_death(int caster, int target, const cg_battle_magic_hit_result *hit,
                                              const cg_battle_magic_death_notifications *notifications,
                                              const cg_battle_death_resolution_context *context,
                                              cg_battle_physical_death_result *result)
{
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    int attacker;
    int victim;
    int attacker_position;
    int victim_position;
    int32_t work_830;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        hit == NULL || result == NULL || hit->death_mode < -1 || hit->death_mode > 1) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = hit->flags;
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    if (hit->deferred || hit->death_mode == -1) return 0;
    death = context->settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL) return -1;
    attacker = (hit->flags & UINT32_C(0x10000)) != 0 ? target : caster;
    victim = (hit->flags & UINT32_C(0x10000)) != 0 ? caster : target;
    if (cg_battle_character_read(death->characters, victim, &view) != 1) return -1;
    if (view.hp > 0) return 0;
    if (cg_battle_settlement_credit_tag((void *)context->settlement, victim, &work_830) != 1) return -1;
    attacker_position = cg_battle_roster_position(&death->battle->roster, attacker, death->characters);
    victim_position = cg_battle_roster_position(&death->battle->roster, victim, death->characters);
    if (cg_battle_skill_kill_fame(death->battle, attacker_position, victim_position, work_830,
                                    death->characters, death->skills->jobs, death->fame) != 1) return -1;
    return cg_battle_settlement_physical_death(victim, attacker, hit->death_mode, hit->flags,
                                                work_830, context, notifications, result);
}

int cg_battle_settlement_magic_attack_reflected_fame(int caster, const cg_battle_magic_reflections *reflections,
                                                      const cg_battle_settlement_context *context)
{
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    int caster_position;
    int attacker_position;
    int number;
    int32_t work_830;
    size_t i;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->skills == NULL || reflections == NULL ||
        reflections->count == 0 || reflections->count > 20) return -1;
    death = context->death;
    if (cg_battle_character_read(death->characters, caster, &view) != 1) return -1;
    if (view.hp > 0) return 0;
    if (cg_battle_settlement_credit_tag((void *)context, caster, &work_830) != 1) return -1;
    caster_position = cg_battle_roster_position(&death->battle->roster, caster, death->characters);
    for (i = 0; i < reflections->count; ++i) {
        number = cg_battle_roster_character(&death->battle->roster, reflections->entries[i].position, death->characters);
        if (cg_battle_character_read(death->characters, number, &view) != 1) continue;
        attacker_position = cg_battle_roster_position(&death->battle->roster, number, death->characters);
        if (cg_battle_skill_kill_fame(death->battle, attacker_position, caster_position, work_830,
                                        death->characters, death->skills->jobs, death->fame) != 1) return -1;
    }
    return 1;
}

int cg_battle_settlement_magic_attack_reflected_account(int caster, cg_battle_magic_reflections *reflections,
                                                          uint32_t (*random)(void *context), void *random_context,
                                                          const cg_battle_settlement_context *context,
                                                          cg_battle_settlement_result *result, int *last_attacker)
{
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    int positions[10];
    int number;
    int status;
    size_t i;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->skills == NULL || reflections == NULL ||
        reflections->count == 0 || reflections->count > 20 || random == NULL || result == NULL || last_attacker == NULL)
        return -1;
    death = context->death;
    memset(result, 0, sizeof(*result));
    result->recipient = -1;
    *last_attacker = caster;
    if (cg_battle_character_read(death->characters, caster, &view) != 1) return -1;
    if (view.hp > 0) return 0;
    if (cg_battle_magic_attack_reflection_recipient(reflections, random, random_context) != 1) return -1;
    if (death->battle->accounting_mode == 1) {
        for (i = 0; i < 10; ++i) positions[i] = i < reflections->count ? reflections->entries[i].position : -1;
        status = cg_battle_settlement_account(caster, caster, positions, context, result);
        return status < 0 ? status : 1;
    }
    for (i = 0; i < reflections->count; ++i) {
        number = cg_battle_roster_character(&death->battle->roster, reflections->entries[i].position, death->characters);
        *last_attacker = number;
        if (cg_battle_character_read(death->characters, number, &view) != 1) continue;
        status = cg_battle_loot_account_reflected(caster, number, (int)reflections->count, i == 0,
                                                    context->enemies, death, context->loot, &result->recipient);
        if (status < 0) return status;
    }
    return 1;
}

int cg_battle_settlement_magic_attack_reflected_severe_prepare(int caster, int32_t maximum_level,
                                                                const cg_battle_settlement_context *context,
                                                                const cg_battle_magic_death_notifications *notifications,
                                                                cg_battle_physical_death_result *result)
{
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    int32_t *integers;
    uint32_t *data_flags;
    int status;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->skills == NULL ||
        context->death->skills->actors == NULL || result == NULL) return -1;
    death = context->death;
    memset(result, 0, sizeof(*result));
    result->flags = UINT32_C(0x10061);
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    if (cg_battle_character_read(death->characters, caster, &view) != 1) return -1;
    if (view.hp > 0) return 0;
    if (death->injury == NULL || death->injury->battle != death->battle || death->injury->characters != death->characters ||
        (view.kind == 3 && (notifications == NULL || notifications->pet_changed == NULL)) ||
        !fields(caster, death->characters->characters, context->enemies, &integers, &data_flags)) return -1;
    integers[9] = 0;
    if (view.kind == 1 || view.kind == 3) {
        if (!cg_battle_actor_death_prepare(death->characters->characters, caster, 1, &result->pet_change)) return -1;
        if (result->pet_change.owner != -1)
            notifications->pet_changed(notifications->context, result->pet_change.owner,
                                       result->pet_change.previous_pet, UINT32_C(0x1000000));
    } else {
        if (cg_battle_actor_read(death->skills->actors, caster, &actor) != 1) return -1;
        actor.flags |= 1u;
        actor.state = 6;
        if (cg_battle_actor_write(death->skills->actors, caster, &actor) != 1) return -1;
    }
    status = cg_battle_injury_apply(caster, caster, 0, maximum_level, death->injury);
    if (status == -2) return -1;
    if (status == 0) result->flags |= UINT32_C(0x200000);
    return 1;
}

int cg_battle_settlement_magic_attack_reflected_cleanup(int caster, const cg_battle_settlement_context *context,
                                                          const cg_battle_magic_death_notifications *notifications)
{
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_battle_enemy *enemy;
    int32_t *integers;
    uint32_t *data_flags;

    if (context == NULL || context->death == NULL || context->death->characters == NULL ||
        notifications == NULL || notifications->appearance == NULL) return -1;
    death = context->death;
    if (cg_battle_character_read(death->characters, caster, &view) != 1) return -1;
    if (view.hp > 0) return 0;
    if (!fields(caster, death->characters->characters, context->enemies, &integers, &data_flags)) return -1;
    *data_flags |= 1u;
    if (view.kind == 1 || view.kind == 3) {
        if (!cg_battle_actor_death_cleanup(death->characters->characters, caster)) return -1;
        if (view.kind == 1) {
            owner = cg_character_pool_get(death->characters->characters, caster);
            if (owner == NULL) return -1;
            owner->work_5390 = -1;
        }
    } else {
        enemy = cg_battle_enemy_get(context->enemies, caster);
        if (enemy == NULL) return -2;
        if (enemy->work_7f4 != 0) enemy->work_7f4 = enemy->work_7f8 = 0;
    }
    notifications->appearance(notifications->context, caster);
    return 1;
}

int cg_battle_settlement_instant_death(int victim, int attacker, uint32_t flags,
                                        const cg_battle_death_resolution_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_physical_death_result *result)
{
    const cg_battle_settlement_context *settlement;
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *integers;
    uint32_t *data_flags;
    int32_t work_830;
    int positions[10];
    int status;
    int i;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        result == NULL || notifications == NULL || notifications->appearance == NULL) return -1;
    settlement = context->settlement;
    death = settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->skills->actors->characters != death->characters->characters ||
        death->injury == NULL || death->injury->battle != death->battle ||
        death->injury->characters != death->characters ||
        cg_battle_character_read(death->characters, victim, &view) != 1 ||
        !fields(victim, death->characters->characters, settlement->enemies, &integers, &data_flags) ||
        !cg_battle_settlement_credit_tag((void *)settlement, victim, &work_830) ||
        cg_battle_actor_read(death->skills->actors, victim, &actor) != 1) return -1;
    if (view.kind == 3 && notifications->pet_changed == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = flags;
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    actor.flags |= 1u;
    actor.state = 6;
    if (cg_battle_actor_write(death->skills->actors, victim, &actor) != 1) return -1;
    if (view.kind == 3) {
        pet = cg_character_pool_pet_by_number(death->characters->characters, victim);
        owner = pet == NULL ? NULL : cg_character_pool_get(death->characters->characters, pet->owner_number);
        if (owner == NULL || owner->state.integers[0] != 1) return -1;
        result->pet_change.owner = owner->number;
        result->pet_change.previous_pet = owner->state.integers[64];
        owner->state.integers[64] = -1;
        pet->pet.fields[70] = 0;
        notifications->pet_changed(notifications->context, owner->number,
                                   result->pet_change.previous_pet, UINT32_C(0x1000000));
    }
    for (i = 0; i < 10; ++i) positions[i] = -1;
    positions[0] = cg_battle_roster_position(&death->battle->roster, attacker, death->characters);
    if (cg_battle_settlement_account(victim, attacker, positions, settlement, &result->accounting) != 1) return -1;
    *data_flags |= 1u;
    if (view.kind == 1 || view.kind == 3) {
        if (!cg_battle_actor_death_cleanup(death->characters->characters, victim)) return -1;
        if (view.kind == 1) {
            owner = cg_character_pool_get(death->characters->characters, victim);
            if (owner == NULL) return -1;
            owner->work_5390 = -1;
        }
    } else {
        enemy = cg_battle_enemy_get(settlement->enemies, victim);
        if (enemy == NULL) return -2;
        if (enemy->work_7f4 != 0) enemy->work_7f4 = enemy->work_7f8 = 0;
    }
    notifications->appearance(notifications->context, victim);
    status = cg_battle_injury_apply(victim, attacker, 0, 0, death->injury);
    if (status == -2) return -1;
    if (status == -1) result->flags &= ~UINT32_C(0x200000);
    return cg_battle_settlement_resolve(victim, attacker, 1, work_830, context, &result->resolution);
}

int cg_battle_settlement_counter_death(int victim, int attacker, int mode, uint32_t flags,
                                        int32_t work_830, const cg_battle_death_resolution_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_physical_death_result *result)
{
    const cg_battle_settlement_context *settlement;
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_battle_enemy *enemy;
    int32_t *integers;
    uint32_t *data_flags;
    int positions[10];
    int status;
    int i;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        result == NULL || mode < 0 || mode > 1) return -1;
    settlement = context->settlement;
    death = settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->skills->actors->characters != death->characters->characters ||
        cg_battle_character_read(death->characters, victim, &view) != 1) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = flags;
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    if (view.hp > 0) return 0;
    if (notifications == NULL || notifications->appearance == NULL || death->injury == NULL ||
        death->injury->battle != death->battle || death->injury->characters != death->characters ||
        (mode == 1 && view.kind == 3 && notifications->pet_changed == NULL) ||
        !fields(victim, death->characters->characters, settlement->enemies, &integers, &data_flags)) return -1;
    for (i = 0; i < 10; ++i) positions[i] = -1;
    positions[0] = cg_battle_roster_position(&death->battle->roster, attacker, death->characters);
    if (cg_battle_settlement_account(victim, attacker, positions, settlement, &result->accounting) != 1) return -1;
    *data_flags |= 1u;
    if (view.kind == 1 || view.kind == 3) {
        if (!cg_battle_actor_death_cleanup(death->characters->characters, victim)) return -1;
        if (view.kind == 1) {
            owner = cg_character_pool_get(death->characters->characters, victim);
            if (owner == NULL) return -1;
            owner->work_5390 = -1;
        }
    }
    else {
        enemy = cg_battle_enemy_get(settlement->enemies, victim);
        if (enemy == NULL) return -2;
        if (enemy->work_7f4 != 0) enemy->work_7f4 = enemy->work_7f8 = 0;
    }
    notifications->appearance(notifications->context, victim);
    if (mode == 1) {
        if (cg_battle_actor_read(death->skills->actors, victim, &actor) != 1) return -1;
        actor.flags |= 1u;
        actor.state = 6;
        if (cg_battle_actor_write(death->skills->actors, victim, &actor) != 1) return -1;
    }
    status = cg_battle_injury_apply(victim, attacker, mode == 0 ? 1 : 0, 0, death->injury);
    if (status == -2) return -1;
    result->flags |= mode == 0 ? UINT32_C(0x20) : UINT32_C(0x60);
    if (status == 0) result->flags |= UINT32_C(0x200000);
    if (mode == 1 && view.kind == 3) {
        if (!cg_battle_actor_death_prepare(death->characters->characters, victim, 1, &result->pet_change)) return -1;
        if (result->pet_change.owner != -1)
            notifications->pet_changed(notifications->context, result->pet_change.owner,
                                       result->pet_change.previous_pet, UINT32_C(0x1000000));
    }
    return cg_battle_settlement_resolve(victim, attacker, mode, work_830, context, &result->resolution);
}

static int physical_death(int victim, int attacker, int mode, uint32_t flags, int account, int zero_rider,
                                        int count_death, int player_cleanup_only,
                                        int32_t work_830, const cg_battle_death_resolution_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_physical_death_result *result)
{
    const cg_battle_settlement_context *settlement;
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_battle_enemy *enemy;
    int32_t *integers;
    uint32_t *data_flags;
    int positions[10];
    int status;
    int i;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        result == NULL || mode < 0 || mode > 1) return -1;
    settlement = context->settlement;
    death = settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->skills->actors->characters != death->characters->characters ||
        cg_battle_character_read(death->characters, victim, &view) != 1) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = flags;
    result->pet_change.owner = -1;
    result->pet_change.previous_pet = -1;
    if (view.hp > 0) return 0;
    if (notifications == NULL || ((!player_cleanup_only || view.kind == 1) && notifications->appearance == NULL) ||
        death->injury == NULL ||
        death->injury->battle != death->battle || death->injury->characters != death->characters ||
        (mode == 1 && view.kind == 3 && notifications->pet_changed == NULL) ||
        !fields(victim, death->characters->characters, settlement->enemies, &integers, &data_flags)) return -1;
    integers[9] = 0;
    if (mode == 1) {
        if (view.kind == 1 || view.kind == 3) {
            if (!cg_battle_actor_death_prepare(death->characters->characters, victim, 1, &result->pet_change)) return -1;
            if (result->pet_change.owner != -1)
                notifications->pet_changed(notifications->context, result->pet_change.owner,
                                           result->pet_change.previous_pet, UINT32_C(0x1000000));
        }
        else {
            if (cg_battle_actor_read(death->skills->actors, victim, &actor) != 1) return -1;
            actor.flags |= 1u;
            actor.state = 6;
            if (cg_battle_actor_write(death->skills->actors, victim, &actor) != 1) return -1;
        }
    }
    if (account) {
        for (i = 0; i < 10; ++i) positions[i] = -1;
        positions[0] = cg_battle_roster_position(&death->battle->roster, attacker, death->characters);
        if (cg_battle_settlement_account(victim, attacker, positions, settlement, &result->accounting) != 1) return -1;
    }
    *data_flags |= 1u;
    if (view.kind == 1 || (view.kind == 3 && !player_cleanup_only)) {
        if (!cg_battle_actor_death_cleanup(death->characters->characters, victim)) return -1;
        if (view.kind == 1) {
            owner = cg_character_pool_get(death->characters->characters, victim);
            if (owner == NULL) return -1;
            owner->work_5390 = -1;
        }
    }
    else if (!player_cleanup_only) {
        enemy = cg_battle_enemy_get(settlement->enemies, victim);
        if (enemy == NULL) return -2;
        if (enemy->work_7f4 != 0) {
            enemy->work_7f4 = 0;
            enemy->work_7f8 = 0;
        }
    }
    if (!player_cleanup_only || view.kind == 1)
        notifications->appearance(notifications->context, victim);
    if (count_death) integers[34] = signed_value((uint32_t)integers[34] + 1u);
    if (zero_rider && view.kind == 3) {
        cg_character_pet_slot *pet = cg_character_pool_pet_by_number(death->characters->characters, victim);
        cg_character_runtime *rider = pet == NULL || pet->work_858 == 0 ? NULL :
                                        cg_character_pool_get(death->characters->characters, pet->work_85c);

        if (rider != NULL) {
            rider->state.integers[9] = 0;
            pet->work_860 = 0;
        }
    }
    status = cg_battle_injury_apply(victim, attacker, mode == 0 ? 1 : 0, 0, death->injury);
    if (status == -2) return -1;
    result->flags |= mode == 0 ? UINT32_C(0x20) : UINT32_C(0x60);
    if (status == 0) result->flags |= UINT32_C(0x200000);
    return cg_battle_settlement_resolve(victim, attacker, mode, work_830, context, &result->resolution);
}

int cg_battle_settlement_physical_death(int victim, int attacker, int mode, uint32_t flags,
                                        int32_t work_830, const cg_battle_death_resolution_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_physical_death_result *result)
{
    return physical_death(victim, attacker, mode, flags, 1, 0, 0, 0, work_830, context, notifications, result);
}

int cg_battle_settlement_riding_death(int victim, int attacker, int mode, uint32_t flags,
                                         int32_t work_830, const cg_battle_death_resolution_context *context,
                                         const cg_battle_magic_death_notifications *notifications,
                                         cg_battle_physical_death_result *result)
{
    const cg_battle_settlement_context *settlement;
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    int32_t *integers;
    uint32_t *data_flags;
    int positions[10];
    int status;
    int i;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        result == NULL || mode < 0 || mode > 1) return -1;
    settlement = context->settlement;
    death = settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL || death->skills->actors->characters != death->characters->characters ||
        cg_battle_character_read(death->characters, victim, &view) != 1) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = flags;
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    if (view.hp > 0) return 0;
    if (death->injury == NULL || death->injury->battle != death->battle ||
        death->injury->characters != death->characters ||
        (view.kind == 1 && (notifications == NULL || notifications->appearance == NULL)) ||
        (mode == 1 && view.kind == 3 && (notifications == NULL || notifications->pet_changed == NULL)) ||
        !fields(victim, death->characters->characters, settlement->enemies, &integers, &data_flags)) return -1;
    integers[9] = 0;
    for (i = 0; i < 10; ++i) positions[i] = -1;
    positions[0] = cg_battle_roster_position(&death->battle->roster, attacker, death->characters);
    if (cg_battle_settlement_account(victim, attacker, positions, settlement, &result->accounting) != 1) return -1;
    *data_flags |= UINT32_C(1);
    if (view.kind == 1) {
        owner = cg_character_pool_get(death->characters->characters, victim);
        if (owner == NULL) return -1;
        if (owner->work_7f4 != 0) {
            owner->work_7f4 = owner->work_7f8 = 0;
            notifications->appearance(notifications->context, victim);
        }
        owner->work_5390 = -1;
        owner->work_5398 = 0;
        notifications->appearance(notifications->context, victim);
    }
    if (mode == 1) {
        if (cg_battle_actor_read(death->skills->actors, victim, &actor) != 1) return -1;
        actor.flags |= UINT32_C(1);
        actor.state = 6;
        if (cg_battle_actor_write(death->skills->actors, victim, &actor) != 1) return -1;
        if (view.kind == 3) {
            if (!cg_battle_actor_death_prepare(death->characters->characters, victim, 1, &result->pet_change)) return -1;
            notifications->pet_changed(notifications->context, result->pet_change.owner,
                                       result->pet_change.previous_pet, UINT32_C(0x1000000));
        }
    }
    status = cg_battle_injury_apply(victim, attacker, mode == 0 ? 1 : 0, 0, death->injury);
    if (status == -2) return -1;
    result->flags |= mode == 0 ? UINT32_C(0x20) : UINT32_C(0x60);
    if (status != -1) result->flags |= UINT32_C(0x200000);
    return cg_battle_settlement_resolve(victim, attacker, mode, work_830, context, &result->resolution);
}

int cg_battle_settlement_collateral_death(int victim, int attacker, int mode, uint32_t flags,
                                            int32_t work_830, const cg_battle_death_resolution_context *context,
                                            const cg_battle_magic_death_notifications *notifications,
                                            cg_battle_physical_death_result *result)
{
    return physical_death(victim, attacker, mode, flags, 0, 0, 0, 0, work_830, context, notifications, result);
}

int cg_battle_settlement_forced_normal_death(int victim, int attacker,
                                              const cg_battle_death_resolution_context *context,
                                              const cg_battle_magic_death_notifications *notifications,
                                              cg_battle_physical_death_result *result)
{
    const cg_battle_settlement_context *settlement;
    int32_t *integers;
    uint32_t *data_flags;
    int32_t work_830;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        context->settlement->death->characters == NULL || result == NULL) return -1;
    settlement = context->settlement;
    if (!fields(victim, settlement->death->characters->characters, settlement->enemies, &integers, &data_flags) ||
        cg_battle_settlement_credit_tag((void *)settlement, victim, &work_830) != 1) return -1;
    integers[9] = 0;
    return physical_death(victim, attacker, 0, UINT32_C(0x80000), 1, 1, 0, 0, work_830, context, notifications, result);
}

int cg_battle_settlement_random_death_prepare(int victim, int attacker,
                                                const cg_battle_settlement_context *context,
                                                const cg_battle_magic_death_notifications *notifications,
                                                cg_battle_physical_death_result *result)
{
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    int32_t *integers;
    uint32_t *data_flags;
    int positions[10];
    int i;

    if (context == NULL || context->death == NULL || result == NULL) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL || death->skills->actors == NULL ||
        death->characters->characters != death->skills->actors->characters ||
        cg_battle_character_read(death->characters, victim, &view) != 1 ||
        !fields(victim, death->characters->characters, context->enemies, &integers, &data_flags) ||
        (view.kind == 1 && (notifications == NULL || notifications->appearance == NULL))) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = UINT32_C(0x80020);
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    integers[9] = 0;
    if (view.kind == 3) {
        pet = cg_character_pool_pet_by_number(death->characters->characters, victim);
        rider = pet == NULL || pet->work_858 == 0 ? NULL :
                    cg_character_pool_get(death->characters->characters, pet->work_85c);
        if (rider != NULL) {
            rider->state.integers[9] = 0;
            pet->work_860 = 0;
        }
    }
    for (i = 0; i < 10; ++i) positions[i] = -1;
    positions[0] = cg_battle_roster_position(&death->battle->roster, attacker, death->characters);
    if (cg_battle_settlement_account(victim, attacker, positions, context, &result->accounting) != 1) return -1;
    *data_flags |= 1u;
    if (view.kind == 1) {
        if (!cg_battle_actor_death_cleanup(death->characters->characters, victim)) return -1;
        owner = cg_character_pool_get(death->characters->characters, victim);
        if (owner == NULL) return -1;
        owner->work_5390 = -1;
        notifications->appearance(notifications->context, victim);
    }
    return 1;
}

int cg_battle_settlement_random_death_resolve(int victim, int attacker,
                                                const cg_battle_death_resolution_context *context,
                                                cg_battle_death_resolution_result *result)
{
    const cg_battle_settlement_context *settlement;
    const cg_battle_death_context *death;
    cg_battle_character_view target;
    cg_battle_character_view source;
    cg_battle_actor_state actor;
    cg_character_pet_slot *pet;
    cg_character_runtime *owner;
    int keep;
    int status;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL || result == NULL)
        return -1;
    settlement = context->settlement;
    death = settlement->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL || death->skills->actors == NULL ||
        death->characters->characters != death->skills->actors->characters ||
        (context->messages != NULL && context->messages->enabled && context->messages->emit == NULL) ||
        cg_battle_character_read(death->characters, victim, &target) != 1 ||
        cg_battle_character_read(death->characters, attacker, &source) != 1) return -1;
    memset(result, 0, sizeof(*result));
    if (target.kind == 2 && death->battle->type != 2) {
        if (context->ai == NULL || context->talk == NULL || context->ai->battle != death->battle ||
            context->ai->characters != death->characters || context->ai->actors != death->skills->actors ||
            cg_battle_ai_talk_death(victim, death->battle->side_markers[1], context->ai, context->talk) < 0) return -1;
    }
    keep = death->battle->type == 2 || ((target.kind == 1 || target.kind == 3) &&
                                          death->battle->type == 1 && death->battle->work_18 == 0);
    if (keep) {
        if (target.kind == 3 && death->battle->type == 1) {
            pet = cg_character_pool_pet_by_number(death->characters->characters, victim);
            owner = pet == NULL ? NULL : cg_character_pool_get(death->characters->characters, pet->owner_number);
            if (owner == NULL) return -1;
            owner->state.integers[73] = signed_value((uint32_t)owner->state.integers[73] + 1u);
        }
        if ((target.kind == 1 || target.kind == 3) && death->battle->work_18 == 0) {
            if (cg_battle_actor_read(death->skills->actors, victim, &actor) != 1) return -1;
            actor.action[0] = 0;
            if (cg_battle_actor_write(death->skills->actors, victim, &actor) != 1) return -1;
        }
        if (!cg_battle_death_clear_effects(victim, death)) return -1;
        if (context->messages != NULL && context->messages->enabled)
            context->messages->emit(context->messages->context, death->battle->number, victim, 0x2ba);
        return 1;
    }
    if (cg_battle_actor_read(death->skills->actors, attacker, &actor) != 1) return -1;
    actor.defeat_count = signed_value((uint32_t)actor.defeat_count + 1u);
    if (cg_battle_actor_write(death->skills->actors, attacker, &actor) != 1) return -1;
    if (context->messages != NULL && context->messages->enabled)
        context->messages->emit(context->messages->context, death->battle->number, victim, 0x2b9);
    if (target.kind == 1 || target.kind == 3) {
        if (context->exit == NULL || context->exit->death != death) return -1;
        status = cg_battle_exit_complete(victim, context->exit, &result->normal.exit);
        if (status < 0) return -1;
        result->removed = result->normal.removed = result->normal.exit.count != 0;
        return 1;
    }
    if (target.kind != 2) return -2;
    if (settlement->loot == NULL || settlement->loot->battle != death->battle ||
        settlement->loot->characters != death->characters) return -1;
    status = cg_battle_enemy_leave(victim, death->battle, settlement->enemies,
                                     settlement->loot->items, settlement->loot->maximum_items);
    if (status < 0) return -1;
    result->removed = result->normal.removed = status;
    return 1;
}

int cg_battle_settlement_sacrifice_death(int caster, const cg_battle_death_resolution_context *context,
                                           const cg_battle_magic_death_notifications *notifications,
                                           cg_battle_physical_death_result *result)
{
    const cg_battle_settlement_context *settlement;
    int32_t *integers;
    uint32_t *data_flags;
    int32_t work_830;

    if (context == NULL || context->settlement == NULL || context->settlement->death == NULL ||
        context->settlement->death->characters == NULL || result == NULL) return -1;
    settlement = context->settlement;
    if (!fields(caster, settlement->death->characters->characters, settlement->enemies, &integers, &data_flags) ||
        cg_battle_settlement_credit_tag((void *)settlement, caster, &work_830) != 1) return -1;
    integers[9] = 0;
    return physical_death(caster, caster, 1, 0, 0, 0, 0, 0, work_830, context, notifications, result);
}

int cg_battle_settlement_sacrifice_target_death(int victim, int caster, int mode, uint32_t flags,
                                                 const cg_battle_death_resolution_context *context,
                                                 const cg_battle_magic_death_notifications *notifications,
                                                 cg_battle_physical_death_result *result)
{
    int32_t work_830;

    if (context == NULL || context->settlement == NULL ||
        cg_battle_settlement_credit_tag((void *)context->settlement, victim, &work_830) != 1) return -1;
    return physical_death(victim, caster, mode, flags, 0, 0, 1, 0, work_830, context, notifications, result);
}

int cg_battle_settlement_random_sacrifice_target_death(int victim, int caster, int mode, uint32_t flags,
                                                        const cg_battle_death_resolution_context *context,
                                                        const cg_battle_magic_death_notifications *notifications,
                                                        cg_battle_physical_death_result *result)
{
    int32_t work_830;

    if (context == NULL || context->settlement == NULL ||
        cg_battle_settlement_credit_tag((void *)context->settlement, victim, &work_830) != 1) return -1;
    return physical_death(victim, caster, mode, flags, 0, 0, 1, 1, work_830, context, notifications, result);
}
