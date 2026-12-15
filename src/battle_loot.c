#include "battle_loot.h"
#include "utf8.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_battle_loot_gold_hit(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                            int target, int type_state, int32_t damage,
                            cg_battle_gold_hit_result *result)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *gold = NULL;

    if (characters == NULL || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->owner = -1;
    owner = cg_character_pool_get(characters, target);
    if (owner == NULL || owner->state.integers[0] != 1) {
        pet = cg_character_pool_pet_by_number(characters, target);
        if (pet != NULL && pet->pet.fields[0] == 3) {
            target = pet->owner_number;
            owner = cg_character_pool_get(characters, target);
            if (owner == NULL || owner->state.integers[0] != 1) return -1;
        } else {
            enemy = cg_battle_enemy_get(enemies, target);
            if (enemy == NULL || enemy->state.integers[0] == 2) return 0;
            gold = &enemy->state.integers[54];
        }
    }
    if (gold == NULL) gold = &owner->state.integers[54];
    result->owner = target;
    result->before = result->after = *gold;
    if (result->before < 1) return 0;
    if (type_state != 2) {
        result->amount = damage < result->before ? damage : result->before;
        result->after = signed_value((uint32_t)result->before - (uint32_t)result->amount);
        if (result->after < 0) result->after = 0;
    }
    *gold = result->after;
    return 1;
}

int cg_battle_loot_extort_transfer(cg_battle_enemy *enemy, int player, cg_character_pool *characters,
                                    cg_battle_gold_hit_result *result)
{
    cg_character_runtime *owner;

    if (enemy == NULL || !enemy->active || enemy->state.integers[0] != 2 ||
        characters == NULL || result == NULL) return -1;
    owner = cg_character_pool_get(characters, player);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    memset(result, 0, sizeof(*result));
    result->owner = player;
    result->before = result->after = owner->state.integers[54];
    if (enemy->work_780 != 0) return 0;
    result->amount = enemy->state.integers[8];
    result->after = signed_value((uint32_t)result->before + (uint32_t)result->amount);
    owner->state.integers[54] = result->after;
    enemy->work_780 = 1;
    return 1;
}

int cg_battle_loot_gold_notify(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                const cg_battle_gold_hit_result *result,
                                const cg_battle_gold_hit_notifications *notifications)
{
    cg_character_runtime *owner;
    cg_battle_enemy *enemy;
    const char *raw_name;
    const char *format;
    char name[33];
    char message[256];
    char chat[256];

    if (characters == NULL || result == NULL || notifications == NULL || notifications->chat == NULL ||
        notifications->updated == NULL) return -1;
    if (result->before < 1) return 0;
    owner = cg_character_pool_get(characters, result->owner);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (notifications->updated(notifications->context, result->owner, UINT32_C(0x8000000)) != 1) return -1;
        raw_name = owner->state.name;
    } else {
        enemy = cg_battle_enemy_get(enemies, result->owner);
        if (enemy == NULL || enemy->state.integers[0] == 2) return -1;
        raw_name = enemy->state.name;
    }
    memcpy(name, raw_name, 32);
    name[32] = '\0';
    format = result->amount > 0 ? notifications->lost : notifications->unchanged;
    if (snprintf(message, sizeof(message), format == NULL ? "" : format, name, result->amount) < 0 ||
        snprintf(chat, sizeof(chat), "CHT|14|%X|3|0|%s", 4u, message) < 0) return -1;
    return cg_battle_output_append_text(notifications->chat->deferred != NULL ?
        notifications->chat->deferred : notifications->chat, chat) < 0 ? -1 : 1;
}

static int valid_context(const cg_battle_loot_context *context)
{
    return context != NULL && context->battle != NULL && context->characters != NULL &&
            context->characters->characters != NULL && context->items != NULL &&
            context->random != NULL && context->maximum_items >= 0;
}

static int draw(const cg_battle_loot_context *context, int maximum, int *value)
{
    *value = context->random(context->context, 0, maximum);
    return *value >= 0 && *value <= maximum;
}

static int release_old(int number, const cg_battle_loot_context *context)
{
    int referenced;

    if (cg_item_pool_get(context->items, number) == NULL) return 1;
    referenced = cg_character_pool_carried_item_referenced(context->characters->characters,
                                                            number, context->maximum_items);
    if (referenced < 0) return 0;
    if (!referenced) cg_item_pool_release(context->items, number);
    return 1;
}

static int loot_assign(int number, const cg_battle_loot_context *context, int count_loot)
{
    cg_battle_character_view view;
    cg_battle_entry *entry;
    int candidates[5];
    int count = 0;
    int selected = 0;
    int old;
    int i;

    if (!valid_context(context) ||
        cg_item_pool_get(context->items, number) == NULL || cg_item_pool_owner(context->items, number) != -1)
        return -1;
    if (context->pooled == 1 && context->battle->pooled_items != NULL) {
        if (context->battle->loot_count < 0 || context->battle->loot_count > 15) return -1;
        if (context->battle->loot_count < 15) {
            context->battle->pooled_items[context->battle->loot_count++] = number;
            return 1;
        }
        if (!draw(context, 1, &selected)) return -1;
        if (selected == 0) cg_item_pool_release(context->items, number);
        else {
            if (!draw(context, 14, &selected)) return -1;
            old = context->battle->pooled_items[selected];
            if (!release_old(old, context)) return -1;
            context->battle->pooled_items[selected] = number;
        }
        return 1;
    }
    for (i = 0; i < 5; ++i) {
        entry = &context->battle->roster.entries[0][i];
        if (cg_battle_character_read(context->characters, entry->character, &view) == 1 &&
            (view.flags & 1u) == 0) candidates[count++] = i;
    }
    if (count == 0) return 0;
    if (count > 1 && !draw(context, count - 1, &selected)) return -1;
    entry = &context->battle->roster.entries[0][candidates[selected]];
    for (i = 73; i < 76; ++i) {
        if (entry->fields[i] != -1) continue;
        entry->fields[i] = number;
        if (count_loot) context->battle->loot_count = signed_value((uint32_t)context->battle->loot_count + 1u);
        return 1;
    }
    if (!draw(context, 1, &selected)) return -1;
    if (selected == 0) cg_item_pool_release(context->items, number);
    else {
        if (!draw(context, 2, &selected)) return -1;
        old = entry->fields[73 + selected];
        if (!release_old(old, context)) return -1;
        entry->fields[73 + selected] = number;
    }
    return 1;
}

int cg_battle_loot_assign(int number, const cg_battle_loot_context *context)
{
    return loot_assign(number, context, 1) == 1 ? 1 : -1;
}

static int loot_holder_valid(cg_character_pool *characters, int holder)
{
    const cg_character_pet_slot *pet;
    size_t pet_base = cg_character_pool_pet_number_base(characters);

    if (holder < 0) return 0;
    if (cg_character_pool_get(characters, holder) != NULL) return 1;
    if ((size_t)holder < pet_base || (size_t)holder - pet_base >= 2751) return 0;
    pet = cg_character_pool_get_pet(characters, holder);
    return pet != NULL && pet->pet.fields[0] == 3;
}

static int loot_enemy(cg_battle_enemy *enemy, const cg_battle_loot_context *context, int count_loot)
{
    int holder;
    int number;
    int slot;
    int status;

    if (enemy == NULL || !enemy->active || enemy->state.integers[0] != 2 || !valid_context(context)) return -1;
    if (count_loot && context->battle->accounting_mode == 1) return 0;
    for (slot = 23; slot < 28 && slot < context->maximum_items; ++slot) {
        number = enemy->items[slot];
        if (cg_item_pool_get(context->items, number) == NULL) continue;
        if (cg_item_pool_detach(context->items, enemy->items, 28, slot, NULL, 0) != number) return -1;
        cg_item_pool_release(context->items, number);
    }
    for (slot = 8; slot < 23 && slot < context->maximum_items; ++slot) {
        number = enemy->items[slot];
        if (cg_item_pool_get(context->items, number) == NULL) continue;
        holder = cg_item_pool_owner(context->items, number);
        if (loot_holder_valid(context->characters->characters, holder)) continue;
        if (cg_item_pool_detach(context->items, enemy->items, 28, slot, NULL, 0) != number) return -1;
        status = loot_assign(number, context, count_loot);
        if (status != 1) {
            enemy->items[slot] = number;
            cg_item_pool_set_owner(context->items, number, holder);
            if (status < 0) return -1;
        }
    }
    return 1;
}

int cg_battle_loot_enemy(cg_battle_enemy *enemy, const cg_battle_loot_context *context)
{
    return loot_enemy(enemy, context, 1);
}

int cg_battle_loot_reward_candidates(const cg_battle_loot_context *context,
                                        cg_battle_loot_candidate candidates[10], size_t *count)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    int limit;
    int available;
    int slot;
    int item;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->characters->characters == NULL || context->items == NULL || context->maximum_items < 0 ||
        candidates == NULL || count == NULL) return -1;
    characters = context->characters->characters;
    if (cg_character_pool_items(characters) != context->items) return -1;
    *count = 0;
    for (slot = 0; slot < 10; ++slot) {
        owner = cg_character_pool_get(characters, context->battle->roster.entries[0][slot].character);
        if (owner == NULL || owner->state.integers[0] != 1 ||
            (owner->state.data_flags & UINT32_C(1)) != 0 || owner->work_69c != context->battle->number) continue;
        limit = owner->state.integers[32] < context->maximum_items ? owner->state.integers[32] : context->maximum_items;
        if (limit > 0 && (size_t)limit > owner->inventory_count) return -1;
        available = 0;
        for (item = 8; item < limit; ++item) {
            if (cg_character_pool_inventory_number(characters, owner->number, 0, item) == -1) ++available;
        }
        if (available == 0) continue;
        candidates[*count].slot = slot;
        candidates[*count].available = available;
        ++*count;
    }
    return 1;
}

static uint32_t reward_shuffle_draw(uint32_t *state, uint32_t maximum)
{
    uint32_t range = maximum + 1u;
    uint32_t divisor = UINT32_C(2147483645) / range;
    uint32_t value;

    do {
        *state = (uint32_t)((uint64_t)*state * UINT32_C(48271) % UINT32_C(2147483647));
        value = *state - 1u;
    } while (value >= range * divisor);
    return value / divisor;
}

static void reward_shuffle(int *items, int count, uint32_t seed)
{
    uint32_t draw;
    uint32_t range;
    int other;
    int temporary;
    int i = 1;

    if ((count & 1) == 0) {
        other = (int)reward_shuffle_draw(&seed, 1);
        temporary = items[1];
        items[1] = items[other];
        items[other] = temporary;
        i = 2;
    }
    for (; i < count; i += 2) {
        range = (uint32_t)i + 2u;
        draw = reward_shuffle_draw(&seed, ((uint32_t)i + 1u) * range - 1u);
        other = (int)(draw / range);
        temporary = items[i];
        items[i] = items[other];
        items[other] = temporary;
        other = (int)(draw % range);
        temporary = items[i + 1];
        items[i + 1] = items[other];
        items[other] = temporary;
    }
}

int cg_battle_loot_reward_distribute(const cg_battle_loot_context *context)
{
    cg_battle_loot_candidate candidates[10];
    int assigned[10] = {0};
    int rewards[10][3];
    int pool[15];
    int capacity[15] = {0};
    cg_battle_runtime *battle;
    uint32_t seed;
    size_t count;
    size_t i;
    int selected;
    int slot;
    int item;

    if (!valid_context(context)) return -1;
    battle = context->battle;
    if (context->pooled != 1 || battle->pooled_items == NULL) return 0;
    if (battle->loot_count < 0 || battle->loot_count > 15) return -1;
    if (battle->loot_count == 0) return 1;
    if (cg_battle_loot_reward_candidates(context, candidates, &count) != 1) return -1;
    memcpy(pool, battle->pooled_items, (size_t)battle->loot_count * sizeof(pool[0]));
    for (i = 0; i < count; ++i) capacity[candidates[i].slot] = candidates[i].available;
    if ((size_t)battle->loot_count > count * 3u) {
        seed = (uint32_t)battle->created_time % UINT32_C(2147483647);
        if (seed == 0) seed = 1;
        reward_shuffle(pool, battle->loot_count, seed);
    }
    for (item = 0; item < battle->loot_count && count != 0; ++item) {
        selected = 0;
        if (count > 1 && !draw(context, (int)count - 1, &selected)) return -1;
        slot = candidates[selected].slot;
        rewards[slot][assigned[slot]++] = pool[item];
        pool[item] = -1;
        /* Native capacity lookup uses the pool index, independently of the chosen slot. */
        --capacity[item];
        if (assigned[slot] > 2 || capacity[item] < 1) {
            for (i = (size_t)selected + 1; i < count; ++i) candidates[i - 1] = candidates[i];
            --count;
        }
    }
    for (slot = 0; slot < 10; ++slot) {
        for (item = 0; item < assigned[slot]; ++item)
            battle->roster.entries[0][slot].fields[73 + item] = rewards[slot][item];
    }
    memcpy(battle->pooled_items, pool, (size_t)battle->loot_count * sizeof(pool[0]));
    return 1;
}

static void escape_reward_item(const char *source, char output[256])
{
    size_t used = 0;

    while (*source != '\0' && used < 255) {
        unsigned char byte = (unsigned char)*source++;
        char escape = '\0';

        if (byte >= 0x80) {
            size_t width = cg_utf8_next(source - 1);

            if (width == 0 || width > 255 - used) break;
            memcpy(output + used, source - 1, width);
            used += width;
            source += width - 1;
            continue;
        }
        switch (byte) {
        case '\n': escape = 'n'; break;
        case ',': escape = 'c'; break;
        case '|': escape = 'z'; break;
        case '\\': escape = 'y'; break;
        }
        if (escape != '\0') {
            if (used >= 254) break;
            output[used++] = '\\';
            output[used++] = escape;
        } else {
            output[used++] = (char)byte;
        }
    }
    output[used] = '\0';
}

int cg_battle_loot_reward(int side, int slot, const cg_battle_loot_reward_context *context,
                              cg_battle_output *output, cg_battle_loot_reward_result *result)
{
    const cg_battle_loot_context *loot;
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_battle_entry *entry;
    cg_character_inventory_entry *item;
    cg_character_inventory_entry pending;
    const char *name;
    char escaped[256];
    char record[272];
    int64_t start;
    int32_t image;
    int limit;
    int destination;
    int number;
    int i;

    if (context == NULL || context->loot == NULL || context->display == NULL || context->awarded == NULL ||
        output == NULL || output->data == NULL || output->used >= output->capacity ||
        output->data[output->used] != '\0' || result == NULL || side < 0 || side >= 2 || slot < 0 || slot >= 10)
        return -1;
    loot = context->loot;
    if (loot->battle == NULL || loot->characters == NULL || loot->characters->characters == NULL ||
        loot->items == NULL || loot->maximum_items < 8) return -1;
    characters = loot->characters->characters;
    if (cg_character_pool_items(characters) != loot->items) return -1;
    entry = &loot->battle->roster.entries[side][slot];
    owner = cg_character_pool_get(characters, entry->character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    memset(result, 0, sizeof(*result));
    if ((owner->state.data_flags & UINT32_C(1)) != 0) return 0;
    limit = owner->state.integers[32] < loot->maximum_items ? owner->state.integers[32] : loot->maximum_items;
    start = (int64_t)owner->inventory_page * 20 + 8;
    if (owner->inventory_page < 0 || start > INT_MAX ||
        (limit > 0 && (size_t)limit > owner->inventory_count)) return -1;
    for (i = 0; i < 3; ++i) {
        number = entry->fields[73 + i];
        item = cg_item_pool_get(loot->items, number);
        if (item != NULL) {
            pending = *item;
            destination = cg_character_pool_add_inventory(characters, owner->number, loot->maximum_items, &pending);
            if (destination >= 0 && destination < loot->maximum_items) {
                entry->fields[73 + i] = -1;
                result->slots[result->count++] = destination;
                context->awarded(context->context, owner->number, &item->item);
                name = cg_character_item_display_name(&item->item);
                if (name != NULL && memchr(name, '\0', sizeof(item->item.strings[0])) != NULL &&
                    cg_character_item_display_image(&item->item, context->display->extended_image,
                        context->display->image_context, &image)) {
                    escape_reward_item(name, escaped);
                    snprintf(record, sizeof(record), "%d|%s", (int)image, escaped);
                    escape_reward_item(record, escaped);
                    if (cg_battle_output_append_reward_fragment(output, escaped) < 0) return -1;
                }
            } else if (!cg_item_pool_release(loot->items, number)) return -1;
        }
        entry->fields[73 + i] = -1;
        if (cg_battle_output_append_reward_fragment(output, "|") < 0) return -1;
    }
    return 1;
}

int cg_battle_loot_steal_transfer(cg_battle_enemy *enemy, int player,
                                    const cg_battle_loot_context *context, int *slot)
{
    cg_character_runtime *owner;
    const cg_character_inventory_entry *source;
    cg_character_inventory_entry item;
    int number;
    int destination;

    if (enemy == NULL || !enemy->active || enemy->state.integers[0] != 2 || context == NULL ||
        context->characters == NULL || context->characters->characters == NULL || context->items == NULL ||
        context->maximum_items <= 23 || slot == NULL ||
        cg_character_pool_items(context->characters->characters) != context->items) return -1;
    owner = cg_character_pool_get(context->characters->characters, player);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    number = enemy->items[23];
    source = cg_item_pool_get(context->items, number);
    if (source == NULL) return 0;
    if (loot_holder_valid(context->characters->characters, cg_item_pool_owner(context->items, number))) return 0;
    item = *source;
    destination = cg_character_pool_add_inventory(context->characters->characters, player, context->maximum_items, &item);
    if (destination < 0) return -1;
    if (destination >= context->maximum_items) return 0;
    enemy->items[23] = -1;
    *slot = destination;
    return 1;
}

int cg_battle_loot_steal_start(int position, const cg_battle_steal_start_context *context,
                                cg_battle_steal_start_result *result)
{
    cg_character_runtime *owner;
    cg_battle_actor_state actor;
    cg_battle_enemy *enemy;
    const cg_tech_record *tech;
    int positions[21];
    int player;
    int target;
    int index;
    int32_t cost;

    if (context == NULL || result == NULL || context->loot == NULL || context->loot->battle == NULL ||
        context->loot->characters == NULL || context->targets == NULL || context->skills == NULL ||
        context->skills->actors == NULL || context->skills->techs == NULL || context->output == NULL ||
        context->chat == NULL || context->targets->roster != &context->loot->battle->roster ||
        context->targets->characters != context->loot->characters ||
        context->targets->actors != context->skills->actors ||
        context->skills->actors->characters != context->loot->characters->characters ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL)) return -1;
    memset(result, 0, sizeof(*result));
    result->player = result->target = result->target_position = result->tech = -1;
    player = cg_battle_roster_character(&context->loot->battle->roster, position, context->loot->characters);
    owner = cg_character_pool_get(context->skills->actors->characters, player);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (cg_battle_actor_read(context->skills->actors, player, &actor) != 1 || actor.action[0] != 64) return 0;
    if (!cg_battle_skill_fp_cost(player, context->skills, &cost)) return -1;
    if (cost > owner->state.integers[10]) return 0;
    if (cg_battle_target_select(context->targets, position, actor.target[0], 1, positions) < 0) return -1;
    target = cg_battle_roster_character(&context->loot->battle->roster, positions[0], context->loot->characters);
    enemy = cg_battle_enemy_get(context->enemies, target);
    if (enemy == NULL || enemy->state.integers[0] != 2) return 0;
    index = cg_tech_find_index(context->skills->techs, actor.tech[0]);
    if (index < 0) return 0;
    tech = context->skills->techs->entries + index;
    if (tech->fields[3] < 1 || (size_t)tech->fields[3] > owner->tech_limit) return 0;
    if (!cg_battle_skill_fp_cost(player, context->skills, &cost)) return -1;
    if (cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
                                (unsigned)actor.tech[0], (unsigned)cost,
                                (unsigned)context->header_value, (unsigned)position) < 0 ||
        cg_battle_output_append(context->chat, "CHT|14|%X|3|0|", 4u) < 0) return -1;
    result->player = player;
    result->target = target;
    result->target_position = positions[0];
    result->tech = actor.tech[0];
    result->cost = cost;
    return 1;
}

int cg_battle_loot_steal_attempt(cg_battle_enemy *enemy, int player,
                                    const cg_battle_loot_context *context,
                                    const cg_battle_skill_context *skills, cg_battle_steal_result *result)
{
    cg_character_runtime *owner;
    int64_t start;
    int limit;
    int slot;
    int draw;
    int transferred;

    if (enemy == NULL || !enemy->active || enemy->state.integers[0] != 2 || context == NULL ||
        context->characters == NULL || context->characters->characters == NULL || context->items == NULL ||
        context->maximum_items <= 23 || skills == NULL || skills->actors == NULL || result == NULL ||
        skills->actors->characters != context->characters->characters || skills->random == NULL ||
        cg_character_pool_items(skills->actors->characters) != context->items) return -1;
    owner = cg_character_pool_get(skills->actors->characters, player);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    result->outcome = CG_BATTLE_STEAL_NO_ITEM;
    result->item = enemy->items[23];
    result->slot = -1;
    result->rate = 0;
    if (cg_item_pool_get(context->items, result->item) == NULL) return 1;
    if (loot_holder_valid(skills->actors->characters, cg_item_pool_owner(context->items, result->item))) {
        result->outcome = CG_BATTLE_STEAL_RESERVED;
        return 1;
    }
    limit = owner->state.integers[32] < context->maximum_items ?
                owner->state.integers[32] : context->maximum_items;
    start = (int64_t)owner->inventory_page * 20 + 8;
    if (owner->inventory_page < 0 || start > INT_MAX ||
        (limit > 0 && (size_t)limit > owner->inventory_count)) return -1;
    for (slot = (int)start; slot < limit; ++slot) {
        if (cg_character_pool_inventory_number(skills->actors->characters, player, 0, slot) < 0) break;
    }
    if (slot >= limit) {
        for (slot = 8; slot < limit; ++slot) {
            if (cg_character_pool_inventory_number(skills->actors->characters, player, 0, slot) < 0) break;
        }
    }
    if (slot >= limit) {
        result->outcome = CG_BATTLE_STEAL_FULL;
        return 1;
    }
    if (!cg_battle_skill_steal_rate_read(player, result->item, skills, &result->rate)) return -1;
    draw = skills->random(skills->random_context, 0, 99);
    if (draw < 0 || draw > 99) return -1;
    if (draw >= result->rate) {
        result->outcome = CG_BATTLE_STEAL_MISSED;
        return 1;
    }
    transferred = cg_battle_loot_steal_transfer(enemy, player, context, &result->slot);
    if (transferred < 0) return -1;
    if (transferred == 0) {
        result->outcome = CG_BATTLE_STEAL_FULL;
        return 1;
    }
    result->outcome = CG_BATTLE_STEAL_SUCCESS;
    return 1;
}

int cg_battle_loot_steal_notify(cg_battle_enemy *enemy, int player, const cg_battle_steal_result *result,
                                const cg_battle_loot_context *context,
                                const cg_battle_steal_notifications *notifications)
{
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    const char *format;
    const char *item_name;
    char source[33];
    char target[33];
    char text[256];
    int length;

    if (enemy == NULL || result == NULL || context == NULL || context->characters == NULL ||
        notifications == NULL || notifications->chat == NULL || context->items == NULL) return -1;
    owner = cg_character_pool_get(context->characters->characters, player);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    memcpy(source, owner->state.name, 32);
    memcpy(target, enemy->state.name, 32);
    source[32] = target[32] = '\0';
    item = cg_item_pool_get(context->items, result->item);
    switch (result->outcome) {
    case CG_BATTLE_STEAL_RESERVED:
        if (notifications->diagnostic != NULL)
            notifications->diagnostic(notifications->context, 0x2ad, player, result->slot, result->item);
        return 1;
    case CG_BATTLE_STEAL_SUCCESS:
        if (notifications->item_updated == NULL) return -1;
        if ((uint32_t)result->slot < 8u) {
            if (notifications->diagnostic != NULL)
                notifications->diagnostic(notifications->context, 0x2a2, player, result->slot, result->item);
            length = 0;
            text[0] = '\0';
        }
        else {
            item_name = item == NULL ? "" : cg_character_item_display_name(&item->item);
            if (item_name == NULL) return -1;
            format = notifications->success == NULL ? "" : notifications->success;
            length = snprintf(text, sizeof(text), format, source, target, item_name);
        }
        break;
    case CG_BATTLE_STEAL_MISSED:
        format = notifications->missed == NULL ? "" : notifications->missed;
        length = snprintf(text, sizeof(text), format, source, target, item == NULL ? -1 : item->item.fields[11]);
        break;
    case CG_BATTLE_STEAL_FULL:
        format = notifications->full == NULL ? "" : notifications->full;
        length = snprintf(text, sizeof(text), format);
        break;
    case CG_BATTLE_STEAL_NO_ITEM:
        format = notifications->no_item == NULL ? "" : notifications->no_item;
        length = snprintf(text, sizeof(text), format, target);
        break;
    default:
        return -1;
    }
    if (length < 0 || (size_t)length >= sizeof(text) ||
        cg_battle_output_append_text(notifications->chat, text) < 0) return -1;
    if (result->outcome == CG_BATTLE_STEAL_SUCCESS &&
        notifications->item_updated(notifications->context, player, result->slot) != 1) return -1;
    return 1;
}

int cg_battle_loot_steal_finish(int player, int target_position, const cg_battle_steal_result *result,
                                const cg_battle_loot_context *context,
                                const cg_battle_skill_context *skills,
                                const cg_battle_skill_experience_context *experience,
                                const cg_battle_fame_context *fame)
{
    cg_character_runtime *owner;
    cg_battle_actor_state state;
    int position;

    if (result == NULL || context == NULL || context->battle == NULL || context->characters == NULL ||
        skills == NULL || skills->actors == NULL ||
        skills->actors->characters != context->characters->characters ||
        result->outcome < CG_BATTLE_STEAL_NO_ITEM || result->outcome > CG_BATTLE_STEAL_SUCCESS) return -1;
    owner = cg_character_pool_get(skills->actors->characters, player);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        cg_battle_actor_read(skills->actors, player, &state) != 1) return -1;
    if (cg_battle_skill_use(context->battle, player, skills, experience) != 1) return -1;
    if (result->outcome == CG_BATTLE_STEAL_SUCCESS && owner->state.integers[52] == 120) {
        position = cg_battle_roster_position(&context->battle->roster, player, context->characters);
        if (cg_battle_skill_steal_fame(context->battle, position, target_position, context->characters, fame) != 1)
            return -1;
    }
    return 1;
}

int cg_battle_loot_steal_execute(int position, const cg_battle_steal_execution_context *context,
                                cg_battle_steal_command_result *result)
{
    const cg_battle_steal_start_context *start;
    cg_battle_enemy *enemy;
    const cg_tech_record *tech;
    const char *marker;
    uint32_t equipment;
    uint32_t flags;
    int32_t rate;
    int mode = 0;
    int index;
    int status;
    int attacker_position = position;
    int target_position;
    int limit = 1;
    int temporary;
    int i;

    if (context == NULL || result == NULL || context->start == NULL || context->notifications == NULL ||
        context->attack == NULL || context->counter == NULL || context->damage_factor == NULL ||
        context->weather == NULL || context->notifications->chat != context->start->chat) return -1;
    memset(result, 0, sizeof(*result));
    start = context->start;
    status = cg_battle_loot_steal_start(position, start, &result->started);
    if (status != 1) return status;
    enemy = cg_battle_enemy_get(start->enemies, result->started.target);
    if (cg_battle_loot_steal_attempt(enemy, result->started.player, start->loot, start->skills, &result->attempt) != 1 ||
        cg_battle_loot_steal_notify(enemy, result->started.player, &result->attempt, start->loot,
                                    context->notifications) != 1 ||
        cg_battle_loot_steal_finish(result->started.player, result->started.target_position, &result->attempt,
                                    start->loot, start->skills, context->experience, context->fame) != 1) return -1;
    if (!cg_battle_cover_equipment_flags(start->skills->actors->characters, result->started.player, &equipment))
        return -1;
    flags = equipment & 1u;
    if (result->attempt.outcome == CG_BATTLE_STEAL_SUCCESS) flags |= UINT32_C(0x80000);
    index = cg_tech_find_index(start->skills->techs, result->started.tech);
    if (index >= 0) {
        tech = start->skills->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
        marker = strstr((const char *)tech->text[2], "MD:");
        if (marker != NULL) sscanf(marker + 3, "%d", &mode);
    }
    if (mode == 1) flags |= 1u;
    target_position = result->started.target_position;
    if (cg_battle_output_append(start->output, "d%X|f%X|A|", (unsigned)target_position, (unsigned)flags) < 0)
        return -1;
    if ((flags & 1u) != 0) {
        if (!cg_battle_skill_damage_rate(result->started.player, NULL, start->skills, &rate)) return -1;
        *context->damage_factor = (float)((double)(float)rate / 100.0 + 1.0);
        *context->weather = 0;
        result->attacked = 1;
        status = context->attack(context->attack_context == NULL ? context->context : context->attack_context,
                                    position, target_position, 6);
        if ((status < 0 && result->attempt.outcome == CG_BATTLE_STEAL_SUCCESS) || status == 2) goto finished;
        limit = 10;
    }
    else if (result->attempt.outcome == CG_BATTLE_STEAL_SUCCESS) goto finished;
    for (i = 0; i < limit; ++i) {
        status = context->counter(context->counter_context == NULL ? context->context : context->counter_context,
                                    target_position, attacker_position);
        if (status < 0) return -1;
        if (status == 0) break;
        ++result->counters;
        temporary = attacker_position;
        attacker_position = target_position;
        target_position = temporary;
    }
finished:
    if (cg_battle_output_append(start->output, "FF|") < 0) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_loot_extort_execute(int position, const cg_battle_extort_context *context,
                                    cg_battle_extort_result *result)
{
    const cg_battle_steal_start_context *start;
    cg_character_runtime *owner;
    cg_battle_actor_state actor;
    cg_battle_enemy *enemy;
    const cg_tech_record *tech;
    const char *format;
    int positions[21];
    int player;
    int target;
    int index;
    int status;
    int length;
    int32_t fp;
    int32_t cost;
    uint32_t flags = 0;
    char source[33];
    char name[33];
    char text[256];

    if (context == NULL || context->start == NULL || result == NULL || context->counter == NULL) return -1;
    start = context->start;
    if (start->loot == NULL || start->loot->battle == NULL || start->loot->characters == NULL ||
        start->targets == NULL || start->skills == NULL || start->skills->actors == NULL ||
        start->skills->techs == NULL || start->skills->random == NULL || start->output == NULL ||
        start->chat == NULL || context->experience == NULL || context->experience->skills != start->skills ||
        start->targets->roster != &start->loot->battle->roster ||
        start->targets->characters != start->loot->characters || start->targets->actors != start->skills->actors ||
        start->skills->actors->characters != start->loot->characters->characters ||
        (start->skills->techs->count != 0 && start->skills->techs->entries == NULL)) return -1;
    player = cg_battle_roster_character(&start->loot->battle->roster, position, start->loot->characters);
    owner = cg_character_pool_get(start->skills->actors->characters, player);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        cg_battle_actor_read(start->skills->actors, player, &actor) != 1 || actor.action[0] != 35) return 0;
    fp = owner->state.integers[10];
    if (!cg_battle_skill_fp_cost(player, start->skills, &cost)) return -1;
    if (cost > fp || (uint32_t)actor.target[0] >= 20u) return 0;
    status = cg_battle_target_select(start->targets, position, actor.target[0], 1, positions);
    if (status < 0) return -1;
    if (status == 0 || positions[0] < 0) return 0;
    target = cg_battle_roster_character(&start->loot->battle->roster, positions[0], start->loot->characters);
    enemy = cg_battle_enemy_get(start->enemies, target);
    if (enemy == NULL || enemy->state.integers[0] != 2) return 0;
    index = cg_tech_find_index(start->skills->techs, actor.tech[0]);
    if (index < 0) return 0;
    tech = start->skills->techs->entries + index;
    if (tech->fields[3] < 1 || tech->fields[3] > 10) return 0;
    if (!cg_battle_skill_fp_cost(player, start->skills, &cost)) return -1;
    memset(result, 0, sizeof(*result));
    result->draw = -1;
    result->started.player = player;
    result->started.target = target;
    result->started.target_position = positions[0];
    result->started.tech = actor.tech[0];
    result->started.cost = cost;
    if (cg_battle_output_append(start->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)start->header_value, (unsigned)position) < 0 ||
        cg_battle_output_append(start->chat, "CHT|14|%X|3|0|", 4u) < 0 ||
        !cg_battle_skill_extort_rate_read(player, enemy->state.integers[8], start->skills, &result->rate)) return -1;
    memcpy(source, owner->state.name, 32);
    source[32] = '\0';
    memcpy(name, enemy->state.name, 32);
    name[32] = '\0';
    result->already = enemy->work_780 != 0;
    if (!result->already) {
        result->draw = start->skills->random(start->skills->random_context, 0, 99);
        if (result->draw < 0 || result->draw > 99) return -1;
        if (result->draw < result->rate) {
            if (owner->state.integers[52] == 120 &&
                cg_battle_skill_steal_fame(start->loot->battle, position, positions[0],
                                            start->loot->characters, context->fame) != 1) return -1;
            if (cg_battle_loot_extort_transfer(enemy, player, start->skills->actors->characters, &result->gold) != 1)
                return -1;
            result->succeeded = 1;
            flags = UINT32_C(0x80000);
        } else {
            status = context->counter(context->context, positions[0], position);
            if (status < 0) return -1;
            result->countered = 1;
        }
    }
    if (result->succeeded) {
        format = context->success;
        length = snprintf(text, sizeof(text), format == NULL ? "" : format, source, name, result->gold.amount);
    } else if (result->already) {
        format = context->already;
        length = snprintf(text, sizeof(text), format == NULL ? "" : format, name);
    } else if (result->rate == 0) {
        format = context->blocked;
        length = snprintf(text, sizeof(text), format == NULL ? "" : format, source);
    } else {
        format = context->missed;
        length = snprintf(text, sizeof(text), format == NULL ? "" : format, source, name);
    }
    if (length < 0 || (size_t)length >= sizeof(text) || cg_battle_output_append_text(start->chat, text) < 0 ||
        cg_battle_output_append(start->output, "d%X|f%X|A|", (unsigned)positions[0], flags) < 0 ||
        cg_battle_output_append(start->output, "FF|") < 0) return -1;
    if (cg_battle_skill_use(start->loot->battle, player, start->skills, context->experience) < 0) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_loot_account_reflected(int victim, int attacker, int participants, int first,
                                      cg_battle_enemy_store *enemies, const cg_battle_death_context *death,
                                      const cg_battle_loot_context *context, int *recipient)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(enemies, victim);
    cg_battle_loot_context direct;
    int status;

    if (death == NULL || !valid_context(context) || death->battle != context->battle ||
        death->characters != context->characters || (first != 0 && first != 1)) return -1;
    status = cg_battle_death_reflected_experience(victim, attacker,
                enemy == NULL ? 0 : enemy->state.integers[41], participants, death, recipient);
    if (status != 1 || !first) return status;
    direct = *context;
    direct.pooled = 0;
    return loot_enemy(enemy, &direct, 0);
}

int cg_battle_loot_account_enemy(int victim, int attacker, cg_battle_enemy_store *enemies,
                                    const cg_battle_death_context *death,
                                    const cg_battle_loot_context *context, int *recipient)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(enemies, victim);
    int result;

    if (enemy == NULL || enemy->state.integers[0] != 2 || death == NULL || !valid_context(context) ||
        death->battle != context->battle || death->characters != context->characters) return -1;
    result = cg_battle_death_account_start(victim, attacker, enemy->state.integers[41], death, recipient);
    if (result != 1) return result;
    return cg_battle_loot_enemy(enemy, context);
}
