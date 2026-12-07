#include "battle_equipment.h"
#include "battle_turn.h"
#include "character_images.h"

#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_battle_equipment_sabotage_slot(const int items[8], int draw, int *slot)
{
    int remaining = draw;
    int i;

    if (items == NULL || slot == NULL || draw < 1 || draw > 20) return -1;
    *slot = -1;
    for (i = 0; i < 200; ++i) {
        if (items[i & 7] == -1) continue;
        if (--remaining != -1) continue;
        if (i + 1 == 200) return 0;
        *slot = i & 7;
        return 1;
    }
    return 0;
}

int cg_battle_equipment_sabotage_select(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                          int number, int draw, cg_battle_sabotage_selection *result)
{
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int items[8];
    int status;
    int i;

    if (characters == NULL || result == NULL) return -1;
    result->character = number;
    result->slot = result->item = -1;
    owner = cg_character_pool_get(characters, number);
    pet = cg_character_pool_pet_by_number(characters, number);
    if (pet != NULL && pet->work_858 != 0) {
        rider = cg_character_pool_get(characters, pet->work_85c);
        if (rider != NULL) {
            owner = rider;
            pet = NULL;
            result->character = rider->number;
        }
    }
    enemy = owner == NULL && pet == NULL ? cg_battle_enemy_get(enemies, number) : NULL;
    if (owner == NULL && pet == NULL && enemy == NULL) return -1;
    for (i = 0; i < 8; ++i) {
        if (owner != NULL) items[i] = cg_character_pool_inventory_number(characters, owner->number, 0, i);
        else if (enemy != NULL) items[i] = enemy->items[i];
        else if (i >= 5) items[i] = -1;
        else if (pet->equipment_numbered) items[i] = pet->equipment_numbers[i];
        else items[i] = pet->equipment[i].present ? pet->equipment[i].number : -1;
    }
    status = cg_battle_equipment_sabotage_slot(items, draw, &result->slot);
    if (status == 1) result->item = items[result->slot];
    return status;
}

int cg_battle_equipment_modifier_rate(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                        int number, int32_t base, int32_t *rate)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy = NULL;
    cg_character_inventory_entry *item;
    cg_item_pool *items;
    uint32_t flags = 0;
    int32_t maximum = 0;
    int slot;

    if (characters == NULL || rate == NULL) return 0;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet != NULL && pet->pet.fields[0] == 3) {
            *rate = base;
            return 1;
        }
        enemy = cg_battle_enemy_get(enemies, number);
        if (enemy == NULL || enemy->state.integers[0] != 2) return 0;
    }
    items = cg_character_pool_items(characters);
    if (items == NULL) return 0;
    for (slot = 0; slot < 8; ++slot) {
        item = enemy == NULL ? cg_character_pool_inventory_item(characters, number, 0, slot) :
                                cg_item_pool_get(items, enemy->items[slot]);
        if (item == NULL || item->item.fields[63] == 0 || item->runtime_enabled == 0 ||
            item->item.fields[45] != 13) continue;
        if (item->item.fields[65] != 0)
            flags |= UINT32_C(1) << ((uint32_t)item->item.fields[46] & 31u);
        if (item->item.fields[46] == 2 && item->item.fields[47] > maximum) maximum = item->item.fields[47];
    }
    *rate = cg_battle_skill_modifier_rate(base, flags, maximum);
    return 1;
}

int cg_battle_equipment_use_item(int position, const cg_battle_item_command_context *context)
{
    const cg_character_item_activation_context *activation;
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    cg_battle_actor_state actor;
    cg_battle_character_view target;
    int number;
    int target_number;
    int slot;
    int projectile;
    int magic_attack;
    int guild_charge;
    int recovery;
    int handler_valid;
    int status;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->actors == NULL ||
        context->characters->characters != context->actors->characters || context->activation == NULL ||
        context->registered == NULL) return -1;
    activation = context->activation;
    if (activation->invoke == NULL || activation->rejected == NULL) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->characters);
    owner = cg_character_pool_get(context->actors->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 || cg_battle_actor_read(context->actors, number, &actor) != 1)
        return 0;
    if (actor.target[0] < 20) position = actor.target[0];
    slot = actor.tech[0];
    if (slot >= 0) slot = signed_value((uint32_t)slot + (uint32_t)owner->inventory_page * 20u);
    target_number = cg_battle_roster_character(&context->battle->roster, position, context->characters);
    if (cg_battle_character_read(context->characters, target_number, &target) != 1) return 0;
    item = cg_character_pool_inventory_item(context->actors->characters, number, 0, slot);
    if (item == NULL) return 0;
    handler_valid = memchr(item->item.strings[7], '\0', sizeof(item->item.strings[7])) != NULL;
    projectile = context->projectile != NULL && handler_valid &&
        (strcmp(item->item.strings[7], "ITEM_useBomb") == 0 || strcmp(item->item.strings[7], "IuBb") == 0);
    magic_attack = context->magic_attack != NULL && handler_valid &&
        (strcmp(item->item.strings[7], "ITEM_useMagicAttack") == 0 || strcmp(item->item.strings[7], "IuMA") == 0);
    guild_charge = context->guild_charge != NULL && handler_valid &&
        (strcmp(item->item.strings[7], "ITEM_guildmon") == 0 || strcmp(item->item.strings[7], "IuGM") == 0);
    recovery = context->recovery != NULL && handler_valid &&
        (strcmp(item->item.strings[7], "ITEM_useRecovery") == 0 || strcmp(item->item.strings[7], "IuRc") == 0);
    if (item->item.fields[63] == 0) {
        activation->rejected(activation->context, owner, CG_CHARACTER_ITEM_ACTIVATION_UNIDENTIFIED);
        return 0;
    }
    if (!handler_valid) return -1;
    if (recovery) {
        if (actor.state == 0 || actor.state == 1) return 0;
        if (activation->audited != NULL) activation->audited(activation->context, owner, &item->item, "ItemUse");
        return context->recovery(context->recovery_context, number, slot);
    }
    if (guild_charge) {
        if ((uint32_t)actor.state < 2u) return 0;
        if (activation->audited != NULL) activation->audited(activation->context, owner, &item->item, "ItemUse");
        return context->guild_charge(context->guild_charge_context, number, slot,
                    cg_character_pool_inventory_number(context->actors->characters, number, 0, slot));
    }
    if (magic_attack) {
        if (!context->magic_attack_audits_use && activation->audited != NULL)
            activation->audited(activation->context, owner, &item->item, "ItemUse");
        return context->magic_attack(context->magic_attack_context, number, actor.target[0], slot,
                    cg_character_pool_inventory_number(context->actors->characters, number, 0, slot));
    }
    if (projectile) {
        if (actor.state < 2 || item->item.fields[3] != 51) return 0;
        if (activation->audited != NULL) activation->audited(activation->context, owner, &item->item, "ItemUse");
        return context->projectile(context->projectile_context, number, actor.target[0], slot,
                    cg_character_pool_inventory_number(context->actors->characters, number, 0, slot),
                    signed_value((uint32_t)item->item.fields[11] + 200199u));
    }
    if ((context->capture_execution != NULL || context->capture != NULL) &&
        (strcmp(item->item.strings[7], "ITEM_useSeal") == 0 || strcmp(item->item.strings[7], "IuSl") == 0)) {
        if (context->capture_execution != NULL && (context->capture_result == NULL ||
            context->capture_execution->battle != context->battle ||
            context->capture_execution->characters != context->characters)) return -1;
        if (activation->audited != NULL) activation->audited(activation->context, owner, &item->item, "ItemUse");
        if (context->capture_execution != NULL)
            return cg_battle_capture_execute(number, target_number, slot, context->capture_execution,
                                                context->capture_result);
        if (target.kind != 2) {
            cg_character_login_state state = {0};
            cg_character_pet_source source = {0};
            cg_battle_capture_target selected = {0};

            state.integers[0] = target.kind;
            source.state = &state;
            selected.number = target_number;
            selected.source = &source;
            return cg_battle_capture_use_card(context->actors->characters, number, slot, &selected, context->capture);
        }
        return cg_battle_capture_enemy_card(context->actors->characters, number, slot,
                    cg_battle_enemy_get(context->enemies, target_number), context->capture);
    }
    status = context->registered(context->context, item->item.strings[7]);
    if (status < 0) return -1;
    if (status == 0) {
        activation->rejected(activation->context, owner, CG_CHARACTER_ITEM_ACTIVATION_NO_HANDLER);
        return 0;
    }
    if (activation->audited != NULL) activation->audited(activation->context, owner, &item->item, "ItemUse");
    status = activation->invoke(activation->context, owner, target_number, slot, item->item.strings[7], -1);
    if (status < 0) return -1;
    return status != 0;
}

int cg_battle_equipment_escape_item(cg_character_pool *characters, int number, int maximum_items,
                                    cg_battle_escape_item_result *result)
{
    cg_character_runtime *owner;
    size_t count;
    int slot;

    if (characters == NULL || maximum_items < 0 || result == NULL) return -1;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL) return -1;
    result->slot = result->item = -1;
    result->quantity = 0;
    count = owner->inventory_count;
    if (count > (size_t)maximum_items) count = (size_t)maximum_items;
    for (slot = 8; (size_t)slot < count; ++slot) {
        cg_character_inventory_entry *item = cg_character_pool_inventory_item(characters, number, 0, slot);

        if (item == NULL || item->item.fields[63] == 0 || item->item.fields[45] != 16) continue;
        result->slot = slot;
        result->item = cg_character_pool_inventory_number(characters, number, 0, slot);
        result->quantity = item->item.fields[9];
        return 1;
    }
    return 0;
}

int cg_battle_equipment_use_escape_item(int number, const cg_battle_escape_item_context *context,
                                        cg_battle_escape_item_result *result)
{
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    int32_t remaining;
    int status;

    if (context == NULL || context->characters == NULL || context->used == NULL ||
        context->updated == NULL || result == NULL ||
        (context->released == NULL && cg_character_pool_items(context->characters) == NULL)) return -1;
    owner = cg_character_pool_get(context->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    status = cg_battle_equipment_escape_item(context->characters, number, context->maximum_items, result);
    if (status != 1) return status;
    item = cg_character_pool_inventory_item(context->characters, number, 0, result->slot);
    if (item == NULL || context->used(context->context, number, &item->item) != 1) return -1;
    remaining = signed_value((uint32_t)result->quantity - 1u);
    if (remaining > 0) {
        item->item.fields[9] = remaining;
    } else {
        if (cg_character_pool_detach_inventory(context->characters, number, result->slot, &detached) != 1) return -1;
        if (context->released != NULL) context->released(context->context, &detached.item);
        else if (!cg_character_pool_release_item(context->characters, detached.number)) return -1;
    }
    if (context->updated(context->context, number, result->slot) != 1) return -1;
    return 1;
}

int cg_battle_equipment_hand_kind(const cg_character_item *item,
                                    const cg_character_inventory_move_context *context)
{
    int type;

    if (item == NULL) return 0;
    type = item->fields[3];
    if (type <= 6) return 1;
    if (type == 7) return 2;
    if (type < 62) return 0;
    if (context == NULL || context->extended_category == NULL) return -1;
    if (context->extended_category(context->context, type) != 2) return 0;
    if (context->extended_shield == NULL) return -1;
    return context->extended_shield(context->context, type) ? 2 : 1;
}

int cg_battle_equipment_unequip_plan(const int *slots, int count, int maximum_items, int page,
                                    int main_shield, int off_shield, int *source, int *destination)
{
    int free_slots = 0;
    int first;
    int i;

    if (slots == NULL || count < 0 || maximum_items < 0 || page < 0 ||
        source == NULL || destination == NULL) return -1;
    *source = *destination = -1;
    if (maximum_items < count) count = maximum_items;
    if (count < 9 || (slots[2] == -1 && slots[3] == -1)) return 0;
    for (i = 8; i < count; ++i) {
        if (slots[i] == -1) ++free_slots;
    }
    if (free_slots == 0) return 0;
    if (slots[2] == -1 || slots[3] == -1) *source = slots[2] == -1 ? 3 : 2;
    else if (main_shield) *source = 3;
    else if (off_shield) *source = 2;
    else return 0;
    first = page <= (count - 9) / 20 ? page * 20 + 8 : count;
    for (i = first; i < count; ++i) {
        if (slots[i] < 0) {
            *destination = i;
            return 1;
        }
    }
    for (i = 8; i < count; ++i) {
        if (slots[i] < 0) {
            *destination = i;
            return 1;
        }
    }
    return -1;
}

int cg_battle_equipment_equip_plan(const int *slots, int count, int maximum_items, int page, int selection,
                                    cg_item_pool *items, const cg_character_inventory_move_context *context,
                                    int *source, int *destination)
{
    cg_character_inventory_entry *incoming;
    int kind;
    int free_slots = 0;
    int i;

    if (slots == NULL || count < 0 || maximum_items < 0 || page < 0 || selection < 0 || items == NULL ||
        source == NULL || destination == NULL || page > (INT_MAX - selection) / 20) return -1;
    *source = *destination = -1;
    if (maximum_items < count) count = maximum_items;
    if (count < 4 || selection + page * 20 >= count) return 0;
    *source = selection + page * 20;
    incoming = cg_item_pool_get(items, slots[*source]);
    if (incoming == NULL) return 0;
    if (slots[2] == -1 && slots[3] == -1) {
        *destination = 2;
        return 1;
    }
    if (slots[2] != -1 && slots[3] != -1) {
        if (incoming->item.fields[5] != 0) {
            for (i = 8; i < count; ++i) {
                if (slots[i] == -1) ++free_slots;
            }
            if (free_slots == 0) return 0;
        }
        *destination = 2;
        return 1;
    }
    kind = cg_battle_equipment_hand_kind(&incoming->item, context);
    if (kind < 0) return -1;
    if (kind == 0) return 0;
    *destination = kind == 2 ? 3 : 2;
    return 1;
}

int cg_battle_equipment_change_inventory(int number, int selection,
                                        const cg_battle_equipment_change_context *context,
                                        cg_battle_equipment_change_result *result)
{
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    cg_item_pool *items;
    int *slots;
    int count;
    int main_kind;
    int off_kind;
    int status;
    int free_slot = 0;
    int i;

    if (context == NULL || context->characters == NULL || context->movement == NULL ||
        context->calculation == NULL || context->maximum_items < 0 || result == NULL) return -1;
    owner = cg_character_pool_get(context->characters, number);
    items = cg_character_pool_items(context->characters);
    if (owner == NULL || owner->state.integers[0] != 1 || items == NULL || owner->inventory_count > INT_MAX) return -1;
    memset(result, 0, sizeof(*result));
    result->source = result->destination = -1;
    result->notify_slot = -1;
    count = (int)owner->inventory_count;
    if (context->maximum_items < count) count = context->maximum_items;
    if (count < 4) return 0;
    slots = malloc((size_t)count * sizeof(*slots));
    if (slots == NULL) return -1;
    for (i = 0; i < count; ++i) slots[i] = cg_character_pool_inventory_number(context->characters, number, 0, i);
    if (selection == 255) {
        main_kind = off_kind = 0;
        if (slots[2] != -1 && slots[3] != -1) {
            item = cg_item_pool_get(items, slots[2]);
            main_kind = cg_battle_equipment_hand_kind(item == NULL ? NULL : &item->item, context->movement);
            item = cg_item_pool_get(items, slots[3]);
            off_kind = cg_battle_equipment_hand_kind(item == NULL ? NULL : &item->item, context->movement);
        }
        status = main_kind < 0 || off_kind < 0 ? -1 :
                    cg_battle_equipment_unequip_plan(slots, count, context->maximum_items, owner->inventory_page,
                                                    main_kind == 2, off_kind == 2,
                                                    &result->source, &result->destination);
    } else status = cg_battle_equipment_equip_plan(slots, count, context->maximum_items, owner->inventory_page,
                                                    selection, items, context->movement,
                                                    &result->source, &result->destination);
    result->emit = status == 1;
    if (status == 0) {
        for (i = 8; i < count; ++i) {
            if (slots[i] == -1) free_slot = 1;
        }
        if (selection == 255) result->emit = (slots[2] == -1 && slots[3] == -1) || free_slot;
        else if (result->source >= 0 && result->source < count) {
            item = cg_item_pool_get(items, slots[result->source]);
            if (item != NULL && !(slots[2] != -1 && slots[3] != -1 &&
                                    item->item.fields[5] != 0 && !free_slot)) result->emit = 1;
        }
    }
    if (status == 1) {
        if (selection == 255) result->notify_slot = result->destination;
        else if (slots[2] == -1 && slots[3] == -1) result->notify_slot = 2;
        else if (slots[2] == -1 || slots[3] == -1) result->notify_slot = result->source;
    }
    free(slots);
    if (status != 1) return status;
    status = cg_character_pool_move_inventory(context->characters, number, result->source, result->destination, -1,
                                                context->movement, context->calculation, context->loyalty,
                                                &result->movement);
    if (status < 0) return -1;
    result->changed = status;
    if (result->notify_slot >= 0 && (context->updated == NULL ||
        context->updated(context->context, number, result->notify_slot) != 1)) return -1;
    return 1;
}

int cg_battle_equipment_change_output(cg_character_pool *characters, int number, int position,
                                        cg_battle_output *output)
{
    cg_character_runtime *owner;
    int32_t ordinary;
    int32_t current;

    if (characters == NULL || output == NULL) return -1;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (owner->work_7f8 == 0) ordinary = current = owner->state.integers[1];
    else {
        owner->work_7f8 = 0;
        if (!cg_character_pool_refresh_image(characters, number, NULL)) return -1;
        ordinary = owner->state.integers[1];
        owner->work_7f8 = 1;
        if (!cg_character_pool_refresh_image(characters, number, NULL)) return -1;
        current = owner->state.integers[1];
    }
    return cg_battle_output_append(output, "EQU|%X|%X|%X|", (unsigned)position,
                                    (unsigned)current, (unsigned)ordinary) < 0 ? -1 : 1;
}

int cg_battle_equipment_change_execute(int number, int battle, int position, int selection,
                                        const cg_battle_equipment_change_context *context,
                                        cg_battle_equipment_change_result *result)
{
    int status;

    if (context == NULL || context->output == NULL || result == NULL) return -1;
    status = cg_battle_equipment_change_inventory(number, selection, context, result);
    if (status < 0) return -1;
    if (!result->emit) return 0;
    if (cg_battle_equipment_change_output(context->characters, number, position, context->output) != 1) return -1;
    if (context->message != NULL) context->message(context->context, battle, number);
    return 1;
}

int cg_battle_equipment_attack_count(const cg_character_item *const equipment[2],
                                    const cg_battle_equipment_attack_count_context *context, int *count)
{
    const cg_character_item *item;
    int value = 1;
    int lower;
    int upper;
    int i;

    if (equipment == NULL || context == NULL || context->random == NULL || count == NULL) return 0;
    for (i = 0; i < 2; ++i) {
        item = equipment[i];
        if (item == NULL) continue;
        if (item->fields[3] > 6) {
            if (context->extended_enabled == NULL) return 0;
            if (!context->extended_enabled(context->context, item->fields[3])) continue;
        }
        lower = item->fields[14];
        upper = item->fields[15];
        value = context->random(context->context, lower, upper);
        if (value < (lower < upper ? lower : upper) || value > (lower > upper ? lower : upper)) return 0;
    }
    *count = value < 1 ? 1 : value > 40 ? 40 : value;
    return 1;
}

static int32_t percentage(int32_t value, int32_t rate)
{
    volatile double scaled = (double)rate * 0.01;

    scaled = scaled * (double)value;
    return scaled >= INT32_MIN && scaled < 2147483648.0 ? (int32_t)scaled : INT32_MIN;
}

static const char *display_name(const cg_character_item *item)
{
    if (((uint32_t)item->fields[4] & 1u) != 0 && item->strings[2][0] != '\0')
        return memchr(item->strings[2], '\0', sizeof(item->strings[2])) == NULL ? NULL : item->strings[2];
    return cg_character_item_display_name(item);
}

int cg_battle_equipment_floor_exempt(int32_t floor, const cg_battle_equipment_floor_context *context)
{
    size_t i;
    int found = 0;

    if (context == NULL) return -1;
    if (context->mode == 0)
        return floor == 0x81c5 || floor == 0x579 || floor == 0xa87b ||
                    (((uint32_t)floor - UINT32_C(0xe899)) & UINT32_C(0xfffffff7)) == 0;
    if (context->count != 0 && context->floors == NULL) return -1;
    for (i = 0; i < context->count; ++i) {
        if (context->floors[i] == floor) {
            found = 1;
            break;
        }
    }
    return context->mode < 0 ? !found : found;
}

int cg_battle_equipment_erode_all(cg_character_pool *characters, int number, uint32_t eligible)
{
    cg_character_runtime *owner = cg_character_pool_get(characters, number);
    cg_character_inventory_entry *item;
    int count = 0;
    int32_t durability;
    int slot;

    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    for (slot = 0; slot < 8; ++slot) {
        if ((eligible & (UINT32_C(1) << slot)) == 0) continue;
        item = cg_character_pool_inventory_item(characters, number, 0, slot);
        if (item == NULL || !item->present || item->item.fields[65] < 1) continue;
        durability = item->item.fields[65];
        item->item.fields[71] = durability;
        item->item.fields[65] = durability > 10 ? durability - 10 : 1;
        ++count;
    }
    return count;
}

int cg_battle_equipment_wear_defaults(cg_battle_equipment_wear_context *context)
{
    if (context == NULL) return 0;
    context->light_chance = 20000;
    context->light_change = -1;
    context->normal_chance = 10000;
    context->normal_change = -2;
    context->hard_chance = 100;
    context->hard_percent = 10;
    context->super_chance = 1;
    context->super_percent = 50;
    return 1;
}

static pthread_mutex_t wear_mutex = PTHREAD_MUTEX_INITIALIZER;
static cg_battle_equipment_wear_context configured_wear;
static int chances_set;
static int changes_set;

int cg_battle_equipment_configure_wear(int chances, const int32_t values[4], cg_battle_equipment_wear_context *out)
{
    if (values == NULL || out == NULL) return 0;
    if (chances) {
        int total = 0;
        for (int i = 0; i < 4; ++i) {
            if (values[i] < 0 || values[i] > 100000) return 0;
            total += values[i];
        }
        if (total > 100000) return 0;
    } else if (values[2] < 0 || values[2] > 100 || values[3] < 0 || values[3] > 100) return 0;
    if (pthread_mutex_lock(&wear_mutex) != 0) return 0;
    if (!changes_set && !chances_set) cg_battle_equipment_wear_defaults(&configured_wear);
    if (chances) {
        configured_wear.light_chance = values[0];
        configured_wear.normal_chance = values[1];
        configured_wear.hard_chance = values[2];
        configured_wear.super_chance = values[3];
        chances_set = 1;
    } else {
        configured_wear.light_change = values[0] > 0 ? -values[0] : values[0];
        configured_wear.normal_change = values[1] > 0 ? -values[1] : values[1];
        configured_wear.hard_percent = values[2];
        configured_wear.super_percent = values[3];
        changes_set = 1;
    }
    *out = configured_wear;
    pthread_mutex_unlock(&wear_mutex);
    return 1;
}

int cg_battle_equipment_wear_item(cg_character_inventory_entry *item,
                                    const cg_battle_equipment_wear_context *context, int *reason)
{
    int32_t current;
    int32_t threshold;
    int32_t amount;
    int draw;

    if (item == NULL || context == NULL || context->random == NULL || reason == NULL) return -1;
    *reason = 0;
    if (!item->present || item->runtime_enabled == 0 || ((uint32_t)item->item.fields[4] & UINT32_C(0x10)) != 0)
        return 0;
    cg_battle_equipment_wear_context effective = *context;
    if (pthread_mutex_lock(&wear_mutex) != 0) return -1;
    if (chances_set) {
        effective.light_chance = configured_wear.light_chance;
        effective.normal_chance = configured_wear.normal_chance;
        effective.hard_chance = configured_wear.hard_chance;
        effective.super_chance = configured_wear.super_chance;
    }
    if (changes_set) {
        effective.light_change = configured_wear.light_change;
        effective.normal_change = configured_wear.normal_change;
        effective.hard_percent = configured_wear.hard_percent;
        effective.super_percent = configured_wear.super_percent;
    }
    pthread_mutex_unlock(&wear_mutex);
    context = &effective;
    draw = context->random(context->context, 0, 99999);
    if (draw < 0 || draw > 99999) return -1;
    current = item->item.fields[65];
    item->item.fields[71] = current;
    threshold = context->super_chance;
    if (draw < threshold) {
        *reason = 1;
        amount = percentage(current, context->super_percent);
        if (amount < 1) amount = 1;
        current = signed_value((uint32_t)current - (uint32_t)amount);
    }
    else {
        threshold = signed_value((uint32_t)threshold + (uint32_t)context->hard_chance);
        if (draw < threshold) {
            *reason = 2;
            amount = percentage(item->item.fields[13], context->hard_percent);
            if (amount < 1) amount = 1;
            current = signed_value((uint32_t)current - (uint32_t)amount);
        }
        else {
            threshold = signed_value((uint32_t)threshold + (uint32_t)context->normal_chance);
            if (draw < threshold)
                current = signed_value((uint32_t)current + (uint32_t)context->normal_change);
            else {
                threshold = signed_value((uint32_t)threshold + (uint32_t)context->light_chance);
                if (draw < threshold) current = signed_value((uint32_t)current + (uint32_t)context->light_change);
            }
        }
    }
    item->item.fields[65] = current < 0 ? 0 : current;
    return 1;
}

int cg_battle_equipment_wear_character(cg_character_pool *characters, int number,
                                        const cg_battle_equipment_wear_context *context,
                                        cg_battle_equipment_wear_result results[8], size_t *count)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_pet_slot *candidate;
    cg_character_inventory_entry *item;
    cg_battle_equipment_wear_result *result;
    int pet_slot = -1;
    int slots = 8;
    int slot;
    int reason;
    int status;

    if (characters == NULL || context == NULL || context->random == NULL || results == NULL || count == NULL)
        return -1;
    *count = 0;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) return -1;
        owner = cg_character_pool_get(characters, pet->owner_number);
        if (owner == NULL || owner->state.integers[0] != 1) return -1;
        for (slot = 0; slot < 5; ++slot) {
            candidate = cg_character_pool_pet(characters, owner->number, 0, slot);
            if (candidate != NULL && candidate->number == number) {
                pet_slot = slot;
                break;
            }
        }
        if (pet_slot == -1) return -1;
        slots = 5;
    }
    for (slot = 0; slot < slots; ++slot) {
        item = pet_slot == -1 ? cg_character_pool_inventory_item(characters, number, 0, slot) :
                    cg_character_pool_pet_equipment_item(characters, owner->number, 0, pet_slot, slot);
        if (item == NULL) continue;
        status = cg_battle_equipment_wear_item(item, context, &reason);
        if (status < 0) return -1;
        if (status == 0) continue;
        result = &results[(*count)++];
        result->slot = slot;
        result->item = item->number;
        result->reason = reason;
        result->previous = item->item.fields[71];
        result->current = item->item.fields[65];
    }
    return 1;
}

static int wear_hit(cg_character_pool *characters, int number,
                                    const cg_battle_equipment_wear_context *wear,
                                    const cg_battle_equipment_floor_context *floors,
                                    const cg_battle_equipment_wear_output_context *hints,
                                    cg_battle_equipment_wear_scan scans[2], size_t *count)
{
    cg_character_runtime *owner;
    cg_character_runtime *rider = NULL;
    cg_character_pet_slot *pet = NULL;
    int32_t floor;
    int exempt;

    if (characters == NULL || wear == NULL || wear->random == NULL || floors == NULL || scans == NULL || count == NULL)
        return -1;
    if (hints != NULL && (hints->characters != characters || hints->output == NULL)) return -1;
    *count = 0;
    owner = cg_character_pool_get(characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) floor = owner->state.integers[4];
    else {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) return 0;
        owner = cg_character_pool_get(characters, pet->owner_number);
        if (owner == NULL || owner->state.integers[0] != 1) return -1;
        floor = pet->map_object == -1 ? owner->state.integers[4] : pet->pet.fields[4];
    }
    exempt = cg_battle_equipment_floor_exempt(floor, floors);
    if (exempt < 0) return -1;
    if (exempt) return 0;
    scans[0].character = number;
    scans[0].count = 0;
    *count = 1;
    if (cg_battle_equipment_wear_character(characters, number, wear, scans[0].items, &scans[0].count) != 1)
        return -1;
    if (hints != NULL && cg_battle_equipment_wear_output(&scans[0], hints) < 0) return -1;
    if (pet != NULL && pet->work_858 != 0) {
        rider = cg_character_pool_get(characters, pet->work_85c);
        if (rider != NULL && rider->state.integers[0] != 1) rider = NULL;
    }
    if (rider != NULL) {
        scans[1].character = rider->number;
        scans[1].count = 0;
        *count = 2;
        if (cg_battle_equipment_wear_character(characters, rider->number, wear, scans[1].items, &scans[1].count) != 1)
            return -1;
        if (hints != NULL && cg_battle_equipment_wear_output(&scans[1], hints) < 0) return -1;
    }
    return 1;
}

int cg_battle_equipment_wear_hit(cg_character_pool *characters, int number,
                                    const cg_battle_equipment_wear_context *wear,
                                    const cg_battle_equipment_floor_context *floors,
                                    cg_battle_equipment_wear_scan scans[2], size_t *count)
{
    return wear_hit(characters, number, wear, floors, NULL, scans, count);
}

int cg_battle_equipment_wear_hit_output(cg_character_pool *characters, int number,
                                        const cg_battle_equipment_wear_context *wear,
                                        const cg_battle_equipment_floor_context *floors,
                                        const cg_battle_equipment_wear_output_context *hints,
                                        cg_battle_equipment_wear_scan scans[2], size_t *count)
{
    if (hints == NULL) return -1;
    return wear_hit(characters, number, wear, floors, hints, scans, count);
}

static cg_character_inventory_entry *scan_item(cg_character_pool *characters, int number, int slot)
{
    cg_character_runtime *owner = cg_character_pool_get(characters, number);
    cg_character_pet_slot *pet;
    cg_character_pet_slot *candidate;
    int i;

    if (owner != NULL && owner->state.integers[0] == 1)
        return cg_character_pool_inventory_item(characters, number, 0, slot);
    pet = cg_character_pool_pet_by_number(characters, number);
    if (pet == NULL || pet->pet.fields[0] != 3) return NULL;
    owner = cg_character_pool_get(characters, pet->owner_number);
    if (owner == NULL || owner->state.integers[0] != 1) return NULL;
    for (i = 0; i < 5; ++i) {
        candidate = cg_character_pool_pet(characters, owner->number, 0, i);
        if (candidate != NULL && candidate->number == number)
            return cg_character_pool_pet_equipment_item(characters, owner->number, 0, i, slot);
    }
    return NULL;
}

int cg_battle_equipment_wear_output(const cg_battle_equipment_wear_scan *scan,
                                        const cg_battle_equipment_wear_output_context *context)
{
    cg_battle_output *output;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_inventory_entry *item;
    const cg_battle_equipment_wear_result *result;
    const char *name;
    const char *character_name;
    char copied[33];
    size_t i;
    int count = 0;

    if (scan == NULL || scan->count > 8 || context == NULL || context->characters == NULL || context->output == NULL)
        return -1;
    output = context->output->deferred != NULL ? context->output->deferred : context->output;
    owner = cg_character_pool_get(context->characters, scan->character);
    if (owner != NULL && owner->state.integers[0] == 1) character_name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(context->characters, scan->character);
        if (pet == NULL || pet->pet.fields[0] != 3) return -1;
        character_name = pet->pet.strings[0];
    }
    memcpy(copied, character_name, 32);
    copied[32] = '\0';
    for (i = 0; i < scan->count; ++i) {
        result = &scan->items[i];
        if (result->reason != 1) continue;
        item = scan_item(context->characters, scan->character, result->slot);
        if (item == NULL || item->number != result->item) return -1;
        name = display_name(&item->item);
        if (name == NULL) return -1;
        if (count == 0) {
            if (cg_battle_output_append(output, "CHT|14|%X|3|0|", 4u) < 0 ||
                cg_battle_output_append(output, cg_localized_message_get(context->messages, 660), copied) < 0 ||
                cg_battle_output_append(output, context->first_item_format == NULL ? "" :
                                            context->first_item_format, name) < 0) return -1;
        }
        else if (cg_battle_output_append_text(output, context->separator == NULL ? "" : context->separator) < 0 ||
                 cg_battle_output_append(output, cg_localized_message_get(context->messages, 661), name) < 0)
            return -1;
        ++count;
    }
    if (count != 0 && cg_battle_output_append_text(output, context->suffix == NULL ? "" : context->suffix) < 0)
        return -1;
    return count;
}

static int protect_enemy(cg_battle_enemy *enemy, const cg_character_item *equipment,
                            cg_battle_output *output,
                            const cg_battle_equipment_protection_context *context)
{
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    const char *equipment_name;
    char name[33];
    int32_t remaining;
    int slot;

    if (context->items == NULL || context->maximum_items > 28) return -1;
    for (slot = 8; slot < context->maximum_items; ++slot) {
        item = cg_item_pool_get(context->items, enemy->items[slot]);
        if (item == NULL || item->item.fields[63] == 0 || item->item.fields[45] != 17) continue;
        equipment_name = display_name(equipment);
        if (equipment_name == NULL || memchr(item->item.strings[1], '\0', sizeof(item->item.strings[1])) == NULL)
            return -1;
        memcpy(name, enemy->state.name, 32);
        name[32] = '\0';
        if (cg_battle_output_append(output, "CHT|14|%X|3|0|", 4u) < 0 ||
            cg_battle_output_append(output, cg_localized_message_get(context->messages, 355),
                                        name, equipment_name, item->item.strings[1]) < 0) return -1;
        remaining = signed_value((uint32_t)item->item.fields[9] - 1u);
        if (remaining < 1) {
            if (cg_item_pool_detach_inventory_entry(context->items, enemy->items, 28, slot, NULL, 0, &detached) != 1 ||
                !cg_item_pool_release(context->items, detached.number)) return -1;
        }
        else item->item.fields[9] = remaining;
        return 1;
    }
    return 0;
}

int cg_battle_equipment_protect(int number, const cg_character_item *equipment,
                                const cg_battle_equipment_protection_context *context)
{
    cg_battle_output *output;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    const cg_character_item_consumption_context *consumption;
    const char *equipment_name;
    char name[33];
    int32_t remaining;
    int slot;

    if (context == NULL || context->characters == NULL || context->maximum_items < 0 ||
        context->output == NULL || equipment == NULL) return -1;
    output = context->output->deferred != NULL ? context->output->deferred : context->output;
    owner = cg_character_pool_get(context->characters, number);
    pet = cg_character_pool_pet_by_number(context->characters, number);
    if ((owner == NULL || owner->state.integers[0] != 1) && (pet == NULL || pet->pet.fields[0] != 3)) {
        enemy = cg_battle_enemy_get(context->enemies, number);
        return enemy == NULL ? -1 : protect_enemy(enemy, equipment, output, context);
    }
    consumption = context->consumption;
    if (consumption == NULL || consumption->updated == NULL || (consumption->released == NULL &&
        cg_character_pool_items(context->characters) == NULL)) return -1;
    owner = cg_character_pool_get(context->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) {
        pet = cg_character_pool_pet_by_number(context->characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) return -1;
        owner = cg_character_pool_get(context->characters, pet->owner_number);
    }
    if (owner == NULL || owner->state.integers[0] != 1 ||
        (size_t)context->maximum_items > owner->inventory_count) return -1;
    for (slot = 8; slot < context->maximum_items; ++slot) {
        item = cg_character_pool_inventory_item(context->characters, owner->number, 0, slot);
        if (item == NULL || item->item.fields[63] == 0 || item->item.fields[45] != 17) continue;
        equipment_name = display_name(equipment);
        if (equipment_name == NULL || memchr(item->item.strings[1], '\0', sizeof(item->item.strings[1])) == NULL)
            return -1;
        memcpy(name, owner->state.name, 32);
        name[32] = '\0';
        if (cg_battle_output_append(output, "CHT|14|%X|3|0|", 4u) < 0 ||
            cg_battle_output_append(output, cg_localized_message_get(context->messages, 355),
                                        name, equipment_name, item->item.strings[1]) < 0) return -1;
        remaining = signed_value((uint32_t)item->item.fields[9] - 1u);
        if (remaining < 1) {
            if (cg_character_pool_detach_inventory(context->characters, owner->number, slot, &detached) != 1)
                return -1;
            if (consumption->released != NULL) consumption->released(consumption->context, &detached.item);
            else if (!cg_character_pool_release_item(context->characters, detached.number)) return -1;
        }
        else item->item.fields[9] = remaining;
        consumption->updated(consumption->context, owner, slot, context->current_time);
        return 1;
    }
    return 0;
}

void cg_battle_equipment_snapshot_durability(cg_character_pool *characters, int number, int slots)
{
    cg_character_inventory_entry *item;
    int slot;

    for (slot = 0; slot < slots; ++slot) {
        item = scan_item(characters, number, slot);
        if (item != NULL) item->item.fields[71] = item->item.fields[65];
    }
}

int cg_battle_equipment_restore(int number, const cg_battle_equipment_protection_context *context,
                                cg_battle_equipment_restore_result *result)
{
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy = NULL;
    cg_character_inventory_entry *item;
    int slots = 8;
    int slot;
    int status;
    int32_t previous;

    if (context == NULL || context->characters == NULL || result == NULL) return -1;
    result->character = number;
    result->broken_count = 0;
    result->flags = 0;
    owner = cg_character_pool_get(context->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) {
        pet = cg_character_pool_pet_by_number(context->characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) {
            enemy = cg_battle_enemy_get(context->enemies, number);
            if (enemy == NULL || context->items == NULL) return -1;
            slots = 5;
        }
        else {
            rider = pet->work_858 == 0 ? NULL : cg_character_pool_get(context->characters, pet->work_85c);
            if (rider != NULL && rider->state.integers[0] == 1) number = rider->number;
            else slots = 5;
        }
    }
    result->character = number;
    for (slot = 0; slot < slots; ++slot) {
        item = enemy == NULL ? scan_item(context->characters, number, slot) :
                                cg_item_pool_get(context->items, enemy->items[slot]);
        if (item == NULL || item->runtime_enabled == 0 || item->item.fields[65] > 0) continue;
        previous = item->item.fields[71];
        if (((uint32_t)item->item.fields[4] & UINT32_C(0x20)) != 0) item->item.fields[65] = 0;
        else {
            status = cg_battle_equipment_protect(number, &item->item, context);
            if (status < 0) return -1;
            if (status == 1) item->item.fields[65] = previous;
        }
        ++result->broken_count;
        result->flags = UINT32_C(0x2000000);
    }
    return 1;
}

static int durable(const cg_character_inventory_entry *item)
{
    return item != NULL && item->runtime_enabled != 0 &&
                (((uint32_t)item->item.fields[4] & UINT32_C(0x30)) == 0 ||
                    item->item.fields[65] > 0 || item->item.fields[71] > 0);
}

static int transition(const cg_character_inventory_entry *item, int rate)
{
    int32_t threshold = percentage(item->item.fields[13], rate);

    if (threshold < 1) threshold = 1;
    return item->item.fields[65] <= threshold && threshold < item->item.fields[71];
}

static int shield(const cg_character_inventory_entry *item, const cg_battle_equipment_flag_context *context)
{
    int type = item->item.fields[3];

    return type == 7 || (type > 61 && context->category(context->context, type) == 2 &&
                            (context->type_mask(context->context, type) & UINT32_C(0xff)) == 0);
}

int cg_battle_equipment_skill_8_allowed(int number, const cg_battle_equipment_flag_context *context)
{
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    int slot;

    if (context == NULL || context->characters == NULL) return -1;
    owner = cg_character_pool_get(context->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    for (slot = 2; slot <= 3; ++slot) {
        item = cg_character_pool_inventory_item(context->characters, number, 0, slot);
        if (item == NULL) continue;
        if (item->item.fields[3] > 61 && (context->category == NULL || context->type_mask == NULL)) return -1;
        if (shield(item, context)) return 1;
    }
    return 0;
}

int cg_battle_equipment_command_skill_masks(int number, const cg_battle_effects *player_effects,
                                              const cg_battle_effects *pet_effects, int inventory_space,
                                              int player_force, int pet_force,
                                              const cg_battle_command_skill_context *context,
                                              uint32_t *player_mask, uint32_t *pet_mask)
{
    cg_battle_command_player_skill_state state;
    cg_battle_ai_actor weapon;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int32_t *ids = NULL;
    uint32_t player;
    uint32_t companion = 0;
    size_t slot;
    int status;

    if (context == NULL || context->equipment == NULL || context->weapons == NULL ||
        context->weapons->battle == NULL || context->weapons->characters == NULL ||
        context->equipment->characters == NULL ||
        context->weapons->characters->characters != context->equipment->characters ||
        context->weapons->type_mask == NULL || player_mask == NULL || pet_mask == NULL ||
        player_mask == pet_mask) return -1;
    owner = cg_character_pool_get(context->equipment->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 || owner->skill_count > INT_MAX ||
        owner->skill_count > SIZE_MAX / sizeof(*ids) ||
        (owner->skill_count != 0 && owner->skills == NULL) ||
        !cg_battle_ai_read_actor(number, context->weapons, &weapon)) return -1;
    state.job = owner->state.integers[50];
    state.weapon_type = weapon.weapon_type;
    state.weapon_flags = weapon.weapon_type < 0 ?
        context->weapons->type_mask(context->weapons->context, 7) : weapon.weapon_flags;
    state.skill_8_allowed = cg_battle_equipment_skill_8_allowed(number, context->equipment);
    state.category_4_allowed = cg_battle_turn_command_riding_allowed(context->equipment->characters,
        number, context->calculation, context->rides, pet_effects);
    if (state.skill_8_allowed < 0 || state.category_4_allowed < 0) {
        return -1;
    }
    if (owner->skill_count != 0) {
        ids = malloc(owner->skill_count * sizeof(*ids));
        if (ids == NULL) return -1;
        for (slot = 0; slot < owner->skill_count; ++slot) ids[slot] = owner->skills[slot].id;
    }
    status = cg_battle_command_player_skill_mask(ids, owner->skill_count, &state,
        player_effects == NULL ? 0 : (uint32_t)player_effects->work_120,
        context->weapons->battle->magic_flags, context->weapons->battle->skill_flags,
        player_force, context->weapons->battle->type,
        inventory_space, context->skills, context->jobs, &player);
    free(ids);
    if (!status) return -1;
    pet = cg_character_pool_pet(context->equipment->characters, number, 0, owner->state.integers[64]);
    if (pet != NULL && pet->pet.fields[0] != 0) {
        if (!cg_battle_ai_read_actor(pet->number, context->weapons, &weapon) ||
            !cg_battle_command_pet_skill_mask(pet->pet.skills, weapon.weapon_type, weapon.weapon_flags,
                pet_effects == NULL ? 0 : (uint32_t)pet_effects->work_120,
                context->weapons->battle->magic_flags, context->weapons->battle->skill_flags, pet_force,
                context->techs, context->skills, &companion)) return -1;
    }
    *player_mask = player;
    *pet_mask = companion;
    return 1;
}

int cg_battle_equipment_join_skill_mask(int number, const cg_battle_command_skill_context *context,
                                           uint32_t *mask)
{
    cg_battle_command_player_skill_state state;
    cg_battle_ai_actor weapon;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_effects effects;
    const cg_battle_effects *pet_effects = NULL;
    int32_t *ids = NULL;
    size_t slot;
    int status;

    if (context == NULL || context->equipment == NULL || context->weapons == NULL ||
        context->weapons->characters == NULL || context->equipment->characters == NULL ||
        context->weapons->characters->characters != context->equipment->characters ||
        context->weapons->type_mask == NULL || mask == NULL) return -1;
    owner = cg_character_pool_get(context->equipment->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 || owner->skill_count > INT_MAX ||
        owner->skill_count > SIZE_MAX / sizeof(*ids) ||
        (owner->skill_count != 0 && owner->skills == NULL) ||
        !cg_battle_ai_read_actor(number, context->weapons, &weapon)) return -1;
    state.job = owner->state.integers[50];
    state.weapon_type = weapon.weapon_type;
    state.weapon_flags = weapon.weapon_type < 0 ?
        context->weapons->type_mask(context->weapons->context, 7) : weapon.weapon_flags;
    state.skill_8_allowed = cg_battle_equipment_skill_8_allowed(number, context->equipment);
    pet = cg_character_pool_pet(context->equipment->characters, number, 0, owner->state.integers[64]);
    if (pet != NULL && pet->work_820 != NULL) {
        cg_battle_entry_effects(pet->work_820, &effects);
        pet_effects = &effects;
    }
    state.category_4_allowed = cg_battle_turn_command_riding_allowed(context->equipment->characters,
        number, context->calculation, context->rides, pet_effects);
    if (state.skill_8_allowed < 0 || state.category_4_allowed < 0) return -1;
    if (owner->skill_count != 0) {
        ids = malloc(owner->skill_count * sizeof(*ids));
        if (ids == NULL) return -1;
        for (slot = 0; slot < owner->skill_count; ++slot) ids[slot] = owner->skills[slot].id;
    }
    status = cg_battle_command_player_skill_base_mask(ids, owner->skill_count, &state,
        context->skills, context->jobs, mask);
    free(ids);
    return status ? 1 : -1;
}

static int command_player(int side, int slot, const cg_battle_effects *player_effects,
                                         const cg_battle_effects *pet_effects, int inventory_space,
                                         const cg_battle_command_player_context *context, cg_battle_output *output,
                                         uint32_t *cycle_pet_mask)
{
    const cg_battle_ai_context *weapons;
    cg_battle_runtime *battle;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_ai_actor weapon;
    uint32_t flags;
    uint32_t player_mask;
    uint32_t pet_mask;
    int player_force;
    int pet_force = 0;
    int pet_number;
    int number;
    int status;

    if (context == NULL || context->skills == NULL || context->skills->weapons == NULL ||
        context->pet_details == NULL || output == NULL || side < 0 || side > 1 || slot < 0 || slot >= 10)
        return -1;
    weapons = context->skills->weapons;
    if (context->battle == NULL || weapons->battle != context->battle || weapons->characters == NULL ||
        weapons->characters->characters == NULL)
        return -1;
    battle = context->battle;
    status = cg_battle_turn_command_prepare_player(&battle->roster, side, slot, weapons->characters, &player_force);
    if (status != 1) return status;
    number = battle->roster.entries[side][slot].character;
    owner = cg_character_pool_get(weapons->characters->characters, number);
    if (cg_battle_turn_command_player_flags(&battle->roster, battle->side_flags, side, slot,
            weapons->characters, &flags) != 1) return -1;
    pet = cg_character_pool_pet(weapons->characters->characters, number, 0, owner->state.integers[64]);
    if (pet != NULL && pet->pet.fields[0] != 0 &&
        context->pet_details(context->context, number, owner->state.integers[64]) != 1) {
        return -1;
    }
    if (cg_battle_turn_command_pet_flags(&battle->roster, side, slot, weapons->characters,
            pet_effects, flags, &flags, &pet_number) != 1) return -1;
    if (pet_number >= 0) {
        cg_battle_entry *companion = &battle->roster.entries[side][(slot + 5) % 10];

        if (companion->character == pet_number) {
            pet_force = companion->fields[43];
            if (pet_force > 0) --companion->fields[43];
        }
    }
    if (!cg_battle_ai_read_actor(number, weapons, &weapon)) {
        return -1;
    }
    if (cg_battle_equipment_command_skill_masks(number, player_effects, pet_effects, inventory_space,
            player_force, pet_force, context->skills, &player_mask, &pet_mask) != 1) {
        return -1;
    }
    /* The native command loop leaves its pet mask slot untouched when no pet is selected. */
    if (owner->state.integers[64] >= 0) *cycle_pet_mask = pet_mask;
    flags = cg_battle_command_player_weapon_flags(flags, battle->side_flags[side], owner->state.data_flags,
        player_effects, weapon.weapon_type, weapon.weapon_flags);
    return cg_battle_output_command_request(output,
        signed_value((uint32_t)(side * 10) + (uint32_t)battle->roster.entries[side][slot].fields[0]),
        flags, player_mask, *cycle_pet_mask, owner->work_7fc, owner->work_7d8) < 0 ? -1 : 1;
}

int cg_battle_equipment_command_player(int side, int slot, const cg_battle_effects *player_effects,
                                         const cg_battle_effects *pet_effects, int inventory_space,
                                         const cg_battle_command_player_context *context, cg_battle_output *output)
{
    uint32_t pet_mask = 0;

    return command_player(side, slot, player_effects, pet_effects, inventory_space, context, output, &pet_mask);
}

int cg_battle_equipment_surprise(const cg_battle_runtime *battle, const cg_battle_character_access *characters,
                                    int independent_rates, cg_enemy_ai_random random, void *context)
{
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    uint32_t totals[2] = {0, 0};
    uint32_t total_luck = 0;
    int counts[2] = {0, 0};
    double luck_average;
    volatile float levels[2];
    int32_t luck;
    int32_t bonus = 0;
    int side;
    int slot;
    int draw;
    int lower;
    int upper;

    if (battle == NULL || characters == NULL || characters->characters == NULL) return -1;
    if (battle->type == 2 || (battle->skill_flags & UINT32_C(4)) != 0) return 0;
    owner = cg_character_pool_get(characters->characters, battle->initiator);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            if (cg_battle_character_read(characters, battle->roster.entries[side][slot].character, &view) != 1) continue;
            totals[side] += (uint32_t)view.level;
            if (side == 0) total_luck += (uint32_t)view.luck;
            ++counts[side];
        }
        levels[side] = counts[side] == 0 ? NAN : (float)((double)signed_value(totals[side]) / counts[side]);
    }
    luck_average = counts[0] == 0 ? NAN : (double)signed_value(total_luck) / counts[0];
    luck = luck_average >= INT32_MIN && luck_average < 2147483648.0 ?
        (int32_t)luck_average : INT32_MIN;
    for (slot = 0; slot < 8; ++slot) {
        item = cg_character_pool_inventory_item(characters->characters, owner->number, 0, slot);
        if (item == NULL || item->runtime_enabled == 0 || item->item.fields[65] <= 0 || item->item.fields[45] != 4)
            continue;
        lower = item->item.fields[46];
        upper = item->item.fields[47];
        if (lower > upper) {
            int bound = lower;

            lower = upper;
            upper = bound;
        }
        draw = lower;
        if (lower != upper) {
            if (random == NULL) return -1;
            draw = random(context, lower, upper);
            if (draw < lower || draw > upper) return -1;
        }
        if (independent_rates == 1) {
            if (draw < 0) draw = 0;
            if (draw > 100) draw = 100;
            bonus = 100 - (100 - draw) * (100 - bonus) / 100;
        } else bonus = signed_value((uint32_t)bonus + (uint32_t)draw);
    }
    return cg_battle_surprise(luck, levels[0], levels[1], bonus, random, context);
}

int cg_battle_equipment_initialize(const cg_battle_initialization_context *context)
{
    int result;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->characters->characters == NULL) return -1;
    if (cg_battle_runtime_initial_experience(context->battle, context->characters, context->messages_enabled,
            context->locked, context->message_context) < 0) return -1;
    result = cg_battle_equipment_surprise(context->battle, context->characters,
        context->independent_rates, context->random, context->random_context);
    if (result < 0 || cg_battle_runtime_apply_surprise(context->battle, result, context->position) < 0) return -1;
    return 1;
}

int cg_battle_equipment_command_inventory_space(cg_character_pool *characters, int number, int maximum_items)
{
    cg_character_runtime *owner;
    int limit;
    int slot;

    if (characters == NULL || maximum_items < 0) return -1;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    limit = owner->state.integers[32] < maximum_items ? owner->state.integers[32] : maximum_items;
    if (limit > 0 && (size_t)limit > owner->inventory_count) return -1;
    for (slot = 8; slot < limit; ++slot) {
        if (cg_character_pool_inventory_number(characters, number, 0, slot) < 0) return 1;
    }
    return 0;
}

int cg_battle_equipment_command_cycle(int32_t now, const cg_battle_command_cycle_context *context)
{
    cg_battle_runtime *battle;
    cg_character_pool *pool;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_effects player_effects;
    cg_battle_effects pet_effects;
    const cg_battle_effects *player_state;
    const cg_battle_effects *pet_state;
    char text[128];
    cg_battle_output request = {text, sizeof(text), 0, NULL};
    uint32_t pet_mask = 0;
    size_t visited = 0;
    int side;
    int slot;
    int status;
    int space;
    int watcher;

    if (context == NULL || context->scene == NULL || context->player == NULL || context->finish == NULL ||
        context->battles == NULL || context->effects == NULL || context->request == NULL ||
        context->scene_packet == NULL || context->watcher == NULL || context->scene->battle == NULL ||
        context->scene->weapons == NULL || context->scene->weapons->characters == NULL ||
        context->player->skills == NULL || context->player->skills->weapons != context->scene->weapons ||
        context->player->battle != context->scene->battle ||
        context->finish->characters != context->scene->weapons->characters ||
        context->finish->actors != context->scene->weapons->actors ||
        context->finish->enemies != context->scene->enemies || context->maximum_items < 0) return -1;
    battle = context->scene->battle;
    if (battle->number < 0 || (size_t)battle->number >= context->battle_count ||
        battle != &context->battles[battle->number]) return -1;
    pool = context->scene->weapons->characters->characters;
    if (pool == NULL || cg_battle_equipment_scene(0, context->scene) != 1) {
        return -1;
    }
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            owner = cg_character_pool_get(pool, battle->roster.entries[side][slot].character);
            if (owner == NULL || owner->state.integers[0] != 1) continue;
            status = context->effects(context->effects_context, owner->number, &player_effects);
            if (status < 0) return -1;
            player_state = status == 0 ? NULL : &player_effects;
            pet_state = NULL;
            pet = cg_character_pool_pet(pool, owner->number, 0, owner->state.integers[64]);
            if (pet != NULL && pet->pet.fields[0] != 0) {
                status = context->effects(context->effects_context, pet->number, &pet_effects);
                if (status < 0) return -1;
                if (status != 0) pet_state = &pet_effects;
            }
            space = cg_battle_equipment_command_inventory_space(pool, owner->number, context->maximum_items);
            if (space < 0) return -1;
            text[0] = '\0';
            request.used = 0;
            if (command_player(side, slot, player_state, pet_state, space,
                    context->player, &request, &pet_mask) != 1) {
                return -1;
            }
            if (context->request(context->context, owner->number, text) != 1) {
                return -1;
            }
            if (context->scene_packet(context->context, owner->number, context->scene->output->data) != 1) {
                return -1;
            }
        }
    }
    watcher = battle->watcher;
    while (watcher >= 0) {
        if ((size_t)watcher >= context->battle_count || ++visited > context->battle_count) return -1;
        if (context->watcher(context->context, watcher, context->scene->output->data) != 1 &&
            context->battles[watcher].phase != 7) return -1;
        watcher = context->battles[watcher].watcher;
    }
    status = cg_battle_runtime_commands_finish(battle, now, context->finish);
    return status;
}

static int scene_character(int side, int slot, const cg_battle_scene_context *context)
{
    cg_character_pool *pool = context->weapons->characters->characters;
    cg_battle_entry *entry = &context->battle->roster.entries[side][slot];
    cg_battle_scene_snapshot snapshot = {0};
    cg_battle_character_view view;
    cg_battle_character_view copied;
    cg_battle_actor_state actor;
    cg_battle_ai_actor weapon;
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    const int32_t *heads;
    char escaped[65];
    int number = entry->character;
    int status;
    int i;

    if (cg_battle_character_read(context->weapons->characters, number, &view) != 1) return 0;
    snapshot.character.level = view.level;
    owner = cg_character_pool_get(pool, number);
    pet = cg_character_pool_pet_by_number(pool, number);
    enemy = cg_battle_enemy_get(context->enemies, number);
    if (owner != NULL && view.kind == 1) {
        name = owner->state.name;
        heads = owner->head_effects;
        snapshot.character.image = owner->state.integers[1];
    } else if (pet != NULL && view.kind == 3) {
        name = pet->pet.strings[1][0] == '\0' ? pet->pet.strings[0] : pet->pet.strings[1];
        heads = pet->head_effects;
        snapshot.character.image = pet->pet.fields[1];
    } else {
        if (enemy == NULL) return -1;
        name = enemy->state.name;
        heads = enemy->head_effects;
        snapshot.character.image = enemy->state.integers[1];
    }
    if (memchr(name, '\0', 32) == NULL || !cg_battle_output_encode_name(name, escaped)) return -1;
    snapshot.character.name = escaped;
    for (i = 0; i < 3; ++i) snapshot.head_effects[i] = heads[i];
    if (enemy != NULL && view.kind != 2) {
        snapshot.head_effects[0] = enemy->work_844;
        snapshot.head_effects[1] = enemy->actor.command_count;
        snapshot.head_effects[2] = enemy->work_84c;
    }
    if (view.kind == 1 && view.mount >= 0) number = view.mount;
    if (cg_battle_actor_read(context->weapons->actors, number, &actor) != 1) return -1;
    if ((actor.flags & UINT32_C(1)) != 0) return 0;
    owner = cg_character_pool_get(pool, number);
    pet = cg_character_pool_pet_by_number(pool, number);
    enemy = cg_battle_enemy_get(context->enemies, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->work_7f4 != 0 || cg_battle_character_read(context->weapons->characters,
                owner->work_5390, &copied) == 1) {
            if (!cg_battle_ai_read_actor(number, context->weapons, &weapon)) return -1;
            snapshot.weapon_image = owner->state.integers[2];
            if ((uint32_t)weapon.weapon_type < 5u)
                snapshot.weapon_image = cg_character_weapon_image(snapshot.weapon_image, weapon.weapon_type);
        }
        if ((owner->state.data_flags & UINT32_C(1)) != 0) {
            if (owner->work_7f4 != 0) owner->work_7f4 = owner->work_7f8 = 0;
            owner->work_5390 = -1;
            owner->work_5398 = 0;
            if (!cg_character_pool_refresh_image(pool, number, NULL)) return -1;
        }
        snapshot.character.hp = owner->state.integers[9];
        snapshot.character.fp = owner->state.integers[10];
        snapshot.character.maximum_hp = owner->status.values[0];
        snapshot.character.maximum_fp = owner->status.values[1];
    } else if (pet != NULL && pet->pet.fields[0] == 3) {
        snapshot.character.hp = pet->pet.fields[9];
        snapshot.character.fp = pet->pet.fields[10];
        snapshot.character.maximum_hp = pet->status.values[0];
        snapshot.character.maximum_fp = pet->status.values[1];
        rider = pet->work_858 == 0 ? NULL : cg_character_pool_get(pool, pet->work_85c);
        if (rider != NULL) {
            snapshot.extra = pet->pet.fields[1];
            snapshot.character.level = signed_value((uint32_t)snapshot.character.level +
                (uint32_t)pet->pet.fields[8] + 1u) / 2;
        }
    } else {
        if (enemy == NULL) return -1;
        snapshot.character.hp = enemy->state.integers[9];
        snapshot.character.fp = enemy->state.integers[10];
        snapshot.character.maximum_hp = enemy->status.values[0];
        snapshot.character.maximum_fp = enemy->status.values[1];
        if (enemy->state.integers[0] == 2) snapshot.extra = enemy->work_84c;
    }
    status = cg_battle_turn_scene_flags(entry, number, context->battle->side_flags[side],
        context->weapons->actors, context->enemies, &snapshot.character.flags);
    if (status != 1) return status;
    snapshot.position = signed_value((uint32_t)(side * 10) + (uint32_t)entry->fields[0]);
    if (context->head_mode == 2) {
        snapshot.head_categories[0] = cg_head_gear_category(context->head_gear, snapshot.head_effects[1]);
        snapshot.head_categories[1] = cg_head_gear_category(context->head_gear, snapshot.head_effects[2]);
    }
    return cg_battle_output_scene_character(context->output, context->head_mode, &snapshot) < 0 ? -1 : 1;
}

int cg_battle_equipment_scene(uint32_t flags, const cg_battle_scene_context *context)
{
    int side;
    int slot;

    if (context == NULL || context->battle == NULL || context->weapons == NULL ||
        context->weapons->battle != context->battle || context->weapons->characters == NULL ||
        context->weapons->actors == NULL || context->weapons->characters->characters == NULL ||
        context->weapons->actors->characters != context->weapons->characters->characters ||
        cg_battle_runtime_scene_prepare(context->battle, flags, context->output) < 0) return -1;
    if (context->battle->phase == 3) return 1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            if (scene_character(side, slot, context) < 0) return -1;
        }
    }
    return 1;
}

static int armor(const cg_character_inventory_entry *item, const cg_battle_equipment_flag_context *context)
{
    int type = item->item.fields[3];

    return type > 6 && (context->type_mask(context->context, type) & UINT32_C(0xff)) == 0;
}

static cg_character_inventory_entry *flag_item(int number, int slot,
                                                const cg_battle_equipment_flag_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(context->characters, number);
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;

    if (owner != NULL && owner->state.integers[0] == 1) return scan_item(context->characters, number, slot);
    pet = cg_character_pool_pet_by_number(context->characters, number);
    if (pet != NULL && pet->pet.fields[0] == 3) return scan_item(context->characters, number, slot);
    enemy = cg_battle_enemy_get(context->enemies, number);
    if (enemy == NULL || slot < 0 || slot >= 28) return NULL;
    return cg_item_pool_get(context->items, enemy->items[slot]);
}

int cg_battle_equipment_sabotage_message(void *context, int number, const cg_character_item *item)
{
    const cg_battle_sabotage_message_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    const char *item_name;
    char copied[33];
    char text[8192];
    char packet[256];

    if (access == NULL || access->characters == NULL || access->output == NULL || item == NULL) return -1;
    owner = cg_character_pool_get(access->characters, number);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, number);
        if (pet != NULL) name = pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(access->enemies, number);
            if (enemy == NULL) return -1;
            name = enemy->state.name;
        }
    }
    item_name = display_name(item);
    if (item_name == NULL) return -1;
    memcpy(copied, name, 32);
    copied[32] = '\0';
    if (snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x165), copied, item_name) < 0 ||
        snprintf(packet, sizeof(packet), "CHT|14|4|3|0|%s", text) < 0) return -1;
    return cg_battle_output_append_text(access->output, packet) < 0 ? -1 : 1;
}

int cg_battle_equipment_sabotage_apply(const cg_battle_sabotage_selection *selection, int succeeded,
                                        const cg_battle_sabotage_context *context,
                                        cg_battle_sabotage_result *result)
{
    const cg_battle_equipment_flag_context *types;
    const cg_battle_actor_access *actors;
    cg_character_inventory_entry *item;
    cg_battle_actor_state actor;
    int is_shield;
    int weapon;
    int status;
    int i;

    if (selection == NULL || context == NULL || result == NULL ||
        (succeeded != 0 && succeeded != 1)) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = 1;
    if (!succeeded) return 1;
    types = context->types;
    if (types == NULL || types->characters == NULL || types->type_mask == NULL ||
        selection->slot < 0 || selection->slot >= 8) return -1;
    item = flag_item(selection->character, selection->slot, types);
    if (item == NULL) return -1;
    if (item->item.fields[3] > 61 && types->category == NULL) return -1;
    is_shield = shield(item, types);
    weapon = (types->type_mask(types->context, item->item.fields[3]) & UINT32_C(0xff)) != 0;
    result->flags = weapon ? UINT32_C(0x800001) : UINT32_C(0x2000001);
    result->appearance = weapon || item->item.fields[3] == 55;
    result->amount = 10;
    if (((uint32_t)item->item.fields[4] & UINT32_C(0x10)) != 0) return 1;
    if (context->protection == NULL || context->protection->characters != types->characters ||
        context->protection->enemies != types->enemies || context->protection->items != types->items ||
        context->removal == NULL || context->removal->skills == NULL ||
        context->removal->skills->actors == NULL || context->message == NULL) return -1;
    actors = context->removal->skills->actors;
    if (actors->characters != types->characters || context->removal->enemies != types->enemies ||
        context->removal->items != types->items) return -1;
    status = cg_battle_equipment_protect(selection->character, &item->item, context->protection);
    if (status < 0) return -1;
    if (status != 0) return 1;
    if (context->message(context->context, selection->character, &item->item) != 1) return -1;
    if (((uint32_t)item->item.fields[4] & UINT32_C(0x20)) != 0) item->item.fields[65] = 0;
    else if (cg_battle_equipment_finish_broken(selection->character, selection->slot, context->removal) != 1)
        return -1;
    if (is_shield) {
        if (cg_battle_actor_read(actors, selection->character, &actor) != 1) return -1;
        for (i = 0; i < 2; ++i) {
            if (actor.action[i] != 43) continue;
            actor.action[i] = 0;
            actor.tech[i] = -1;
        }
        if (cg_battle_actor_write(actors, selection->character, &actor) != 1) return -1;
    }
    result->changed = 1;
    return 1;
}

int cg_battle_equipment_attack_count_read(int number, const cg_battle_equipment_flag_context *equipment,
                                            const cg_battle_equipment_attack_count_context *context, int *count)
{
    const cg_character_item *selected[2];
    cg_character_inventory_entry *item;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int i;

    if (equipment == NULL || equipment->characters == NULL) return 0;
    owner = cg_character_pool_get(equipment->characters, number);
    pet = cg_character_pool_pet_by_number(equipment->characters, number);
    if ((owner == NULL || owner->state.integers[0] != 1) &&
        (pet == NULL || pet->pet.fields[0] != 3) && cg_battle_enemy_get(equipment->enemies, number) == NULL)
        return 0;
    for (i = 0; i < 2; ++i) {
        item = flag_item(number, i + 2, equipment);
        selected[i] = item == NULL ? NULL : &item->item;
    }
    return cg_battle_equipment_attack_count(selected, context, count);
}

int cg_battle_equipment_refresh_image(int number, const cg_battle_equipment_flag_context *context)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_character_inventory_entry *item;
    int32_t *image;
    int32_t base;
    uint32_t mask;
    int type = -1;
    int slot;
    int bit;

    if (context == NULL || context->characters == NULL) return 0;
    owner = cg_character_pool_get(context->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1)
        return cg_character_pool_refresh_image(context->characters, number, NULL);
    if (context->category == NULL || context->type_mask == NULL) return 0;
    pet = cg_character_pool_pet_by_number(context->characters, number);
    if (pet != NULL && pet->pet.fields[0] == 3) {
        image = &pet->pet.fields[1];
        base = pet->work_7f8 == 0 ? pet->pet.fields[2] : pet->work_804;
    }
    else {
        enemy = cg_battle_enemy_get(context->enemies, number);
        if (enemy == NULL || context->items == NULL) return 0;
        image = &enemy->state.integers[1];
        base = enemy->work_7f8 == 0 ? enemy->state.integers[2] : enemy->work_804;
    }
    for (slot = 2; slot <= 3; ++slot) {
        item = flag_item(number, slot, context);
        if (item == NULL || item->item.fields[3] == -1 || shield(item, context)) continue;
        if (item->runtime_enabled != 0) {
            type = item->item.fields[3];
            if (type > 61) {
                mask = context->type_mask(context->context, type);
                type = -1;
                for (bit = 0; bit < 7; ++bit) {
                    if ((mask & (UINT32_C(1) << bit)) == 0) continue;
                    type = bit;
                    break;
                }
            }
        }
        break;
    }
    *image = cg_character_weapon_image(base, type);
    return 1;
}

int cg_battle_equipment_flags(const cg_battle_equipment_restore_result *restored,
                                const cg_battle_equipment_flag_context *context,
                                cg_battle_equipment_flag_result *result)
{
    static const int special[2] = {5, 6};
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_character_inventory_entry *item;
    int slots = 8;
    int weapons = 1;
    int slot;
    int i;

    if (restored == NULL || context == NULL || context->characters == NULL || context->category == NULL ||
        context->type_mask == NULL || result == NULL) return -1;
    owner = cg_character_pool_get(context->characters, restored->character);
    if (owner == NULL || owner->state.integers[0] != 1) {
        pet = cg_character_pool_pet_by_number(context->characters, restored->character);
        if (pet == NULL || pet->pet.fields[0] != 3) {
            enemy = cg_battle_enemy_get(context->enemies, restored->character);
            if (enemy == NULL || context->items == NULL) return -1;
        }
        else weapons = 0;
        slots = 5;
    }
    result->flags = restored->flags;
    result->broken_count = 0;
    for (slot = 0; slot < slots; ++slot) {
        item = flag_item(restored->character, slot, context);
        if (durable(item) && transition(item, 50)) {
            result->flags += UINT32_C(0x4000000);
            break;
        }
    }
    if (weapons) {
        for (slot = 2; slot <= 3; ++slot) {
            item = flag_item(restored->character, slot, context);
            if (durable(item) && !shield(item, context) && transition(item, 10)) {
                result->flags += UINT32_C(0x400000);
                break;
            }
        }
    }
    for (slot = 0; slot < slots; ++slot) {
        item = flag_item(restored->character, slot, context);
        if (durable(item) && armor(item, context) && transition(item, 10)) {
            result->flags += UINT32_C(0x1000000);
            break;
        }
    }
    if (weapons) {
        for (slot = 2; slot <= 3; ++slot) {
            item = flag_item(restored->character, slot, context);
            if (durable(item) && !shield(item, context) && item->item.fields[65] < 1)
                result->broken_slots[result->broken_count++] = slot;
        }
        for (i = 0; i < 2; ++i) {
            slot = special[i];
            item = flag_item(restored->character, slot, context);
            if (durable(item) && item->item.fields[3] == 55 && item->item.fields[65] < 1)
                result->broken_slots[result->broken_count++] = slot;
        }
        if (result->broken_count != 0) result->flags += UINT32_C(0x800000);
    }
    for (slot = 0; slot < slots; ++slot) {
        item = flag_item(restored->character, slot, context);
        if (durable(item) && armor(item, context) && item->item.fields[65] < 1) {
            result->broken_slots[result->broken_count++] = slot;
            result->flags += UINT32_C(0x2000000);
            break;
        }
    }
    return 1;
}

int cg_battle_equipment_restore_hit(int number, int32_t attacker_floor, int32_t defender_floor,
                                    const cg_battle_equipment_floor_context *floors,
                                    const cg_battle_equipment_protection_context *protection,
                                    const cg_battle_equipment_flag_context *flags,
                                    cg_battle_equipment_restore_result *restored,
                                    cg_battle_equipment_flag_result *result)
{
    int exempt;

    if (protection == NULL || flags == NULL || protection->characters == NULL ||
        protection->characters != flags->characters || flags->category == NULL ||
        flags->type_mask == NULL || restored == NULL || result == NULL) return -1;
    restored->character = number;
    restored->broken_count = 0;
    restored->flags = 0;
    result->flags = 0;
    result->broken_count = 0;
    exempt = cg_battle_equipment_floor_exempt(attacker_floor, floors);
    if (exempt < 0) return -1;
    if (exempt != 0) {
        exempt = cg_battle_equipment_floor_exempt(defender_floor, floors);
        if (exempt < 0) return -1;
        if (exempt != 0) return 0;
    }
    if (cg_battle_equipment_restore(number, protection, restored) < 0) return -1;
    return cg_battle_equipment_flags(restored, flags, result);
}

static int actor_floor(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                        int number, int32_t *floor)
{
    cg_character_runtime *owner = cg_character_pool_get(characters, number);
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;

    if (owner != NULL && owner->state.integers[0] == 1) {
        *floor = owner->state.integers[4];
        return 1;
    }
    pet = cg_character_pool_pet_by_number(characters, number);
    if (pet != NULL && pet->pet.fields[0] == 3) {
        *floor = pet->pet.fields[4];
        if (pet->map_object == -1) {
            owner = cg_character_pool_get(characters, pet->owner_number);
            if (owner != NULL) *floor = owner->state.integers[4];
        }
        return 1;
    }
    enemy = cg_battle_enemy_get(enemies, number);
    if (enemy == NULL) return -1;
    *floor = enemy->state.integers[4];
    return 1;
}

int cg_battle_equipment_restore_actors(int attacker, int defender, cg_battle_enemy_store *enemies,
                                        const cg_battle_equipment_floor_context *floors,
                                        const cg_battle_equipment_protection_context *protection,
                                        const cg_battle_equipment_flag_context *flags,
                                        cg_battle_equipment_restore_result *restored,
                                        cg_battle_equipment_flag_result *result)
{
    int32_t attacker_floor;
    int32_t defender_floor = 0;
    int exempt;

    if (protection == NULL || protection->characters == NULL) return -1;
    if (actor_floor(protection->characters, enemies, attacker, &attacker_floor) < 0) return -1;
    exempt = cg_battle_equipment_floor_exempt(attacker_floor, floors);
    if (exempt < 0) return -1;
    if (exempt != 0 && actor_floor(protection->characters, enemies, defender, &defender_floor) < 0) return -1;
    return cg_battle_equipment_restore_hit(defender, attacker_floor, defender_floor, floors,
                                            protection, flags, restored, result);
}

int cg_battle_equipment_remove_broken(cg_character_pool *characters, int number, int slot,
                                        void (*released)(void *context, cg_character_item *item), void *context)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet = NULL;
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    cg_item_equipment_owner storage[6];
    cg_item_pool *items;
    int i;
    int found = 0;
    int status;

    if (characters == NULL || slot < 0) return -1;
    owner = cg_character_pool_get(characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (slot >= 8) return -1;
    }
    else {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3 || slot >= 5) return -1;
        owner = cg_character_pool_get(characters, pet->owner_number);
        if (owner == NULL || owner->state.integers[0] != 1) return -1;
    }
    item = scan_item(characters, number, slot);
    if (item == NULL) return -1;
    if (((uint32_t)item->item.fields[4] & UINT32_C(0x30)) != 0) {
        item->item.fields[71] = 0;
        return 0;
    }
    items = cg_character_pool_items(characters);
    if (released == NULL && (items == NULL || item->number <= 0)) return -1;
    if (pet == NULL) {
        item->runtime_enabled = 0;
        status = cg_character_pool_detach_inventory(characters, number, slot, &detached);
    }
    else if (items != NULL && cg_character_pool_pet_equipment_storage(characters, owner->number, &items, storage)) {
        for (i = 1; i < 6; ++i) {
            if (storage[i].number != number) continue;
            item->runtime_enabled = 0;
            status = cg_item_pool_detach_inventory_entry(items, storage[i].slots, storage[i].count,
                                                            slot, NULL, 0, &detached);
            found = 1;
            break;
        }
        if (!found) return -1;
    }
    else {
        if (item != &pet->equipment[slot]) return -1;
        item->runtime_enabled = 0;
        status = cg_character_inventory_detach(pet->equipment, 5, slot, &detached);
    }
    if (status != 1) return -1;
    if (released != NULL) released(context, &detached.item);
    else if (!cg_character_pool_release_item(characters, detached.number)) return -1;
    return 1;
}

static int finish_enemy_broken(int number, int slot, const cg_battle_equipment_removal_context *context)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(context->enemies, number);
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;

    if (enemy == NULL || context->items == NULL || slot < 0 || slot >= 28) return -1;
    item = cg_item_pool_get(context->items, enemy->items[slot]);
    if (item == NULL) return -1;
    if (((uint32_t)item->item.fields[4] & UINT32_C(0x30)) != 0) {
        item->item.fields[71] = 0;
        return 0;
    }
    if (context->recalculate == NULL) return -1;
    item->runtime_enabled = 0;
    if (cg_item_pool_detach_inventory_entry(context->items, enemy->items, 28, slot, NULL, 0, &detached) != 1)
        return -1;
    if (context->released != NULL) context->released(context->context, &detached.item);
    else if (!cg_item_pool_release(context->items, detached.number)) return -1;
    return context->recalculate(context->context, number) == 1 ? 1 : -1;
}

int cg_battle_equipment_finish_broken(int number, int slot,
                                        const cg_battle_equipment_removal_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_inventory_entry *item;
    int kind;
    int owner_number;
    int attacks;
    int status;
    int i;

    if (context == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->skills->actors->characters == NULL) return -1;
    characters = context->skills->actors->characters;
    owner = cg_character_pool_get(characters, number);
    pet = cg_character_pool_pet_by_number(characters, number);
    if ((owner == NULL || owner->state.integers[0] != 1) && (pet == NULL || pet->pet.fields[0] != 3))
        return finish_enemy_broken(number, slot, context);
    item = scan_item(characters, number, slot);
    if (item == NULL) return -1;
    if (((uint32_t)item->item.fields[4] & UINT32_C(0x30)) != 0)
        return cg_battle_equipment_remove_broken(characters, number, slot, context->released, context->context);
    owner = cg_character_pool_get(characters, number);
    kind = owner != NULL && owner->state.integers[0] == 1 ? 1 : 3;
    if (context->updated == NULL || context->recalculate == NULL) return -1;
    if (kind == 1) {
        if (context->player_primary == NULL || context->player_secondary == NULL) return -1;
        owner_number = number;
    }
    else {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet == NULL || context->pet_changed == NULL || context->pet_status == NULL) return -1;
        owner_number = pet->owner_number;
    }
    status = cg_battle_equipment_remove_broken(characters, number, slot, context->released, context->context);
    if (status != 1) return status;
    if (!context->updated(context->context, number, slot) ||
        !context->recalculate(context->context, number)) return -1;
    if (kind == 1) {
        if (!context->player_primary(context->context, number, -1) ||
            !context->player_secondary(context->context, number, -1) ||
            !cg_battle_skill_character_modifiers(number, context->skills, &attacks)) return -1;
    }
    else {
        for (i = 0; i < 5; ++i) {
            pet = cg_character_pool_pet(characters, owner_number, 0, i);
            if (pet == NULL || pet->number != number) continue;
            if (!context->pet_changed(context->context, owner_number, i, UINT32_MAX) ||
                !context->pet_status(context->context, owner_number, i)) return -1;
            break;
        }
    }
    return 1;
}

static int break_scan(int number, int selected, const cg_battle_equipment_break_context *context,
                                    cg_battle_equipment_break_result *result)
{
    cg_battle_output *output;
    static const int selected_slots[4] = {2, 3, 5, 6};
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet = NULL;
    cg_battle_enemy *enemy = NULL;
    cg_character_inventory_entry *item;
    const char *name;
    char actor_name[33];
    int32_t *action;
    int32_t *tech;
    int slots = 8;
    int slot;
    int i;
    int status;

    if (context == NULL || result == NULL || context->removal == NULL || context->types == NULL ||
        context->output == NULL || context->removal->skills == NULL ||
        context->removal->skills->actors == NULL || context->types->category == NULL ||
        context->types->type_mask == NULL) return -1;
    output = context->output->deferred != NULL ? context->output->deferred : context->output;
    characters = context->removal->skills->actors->characters;
    if (characters == NULL || context->types->characters != characters) return -1;
    memset(result, 0, sizeof(*result));
    owner = cg_character_pool_get(characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        memcpy(actor_name, owner->state.name, 32);
        action = &owner->work_6a4;
        tech = &owner->work_6ac;
    }
    else {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) {
            enemy = cg_battle_enemy_get(context->types->enemies, number);
            if (enemy == NULL || context->types->items == NULL ||
                context->removal->enemies != context->types->enemies ||
                context->removal->items != context->types->items) return -1;
            memcpy(actor_name, enemy->state.name, 32);
            action = &enemy->actor.action[0];
            tech = &enemy->actor.tech[0];
        }
        else {
            memcpy(actor_name, pet->pet.strings[0], 32);
            action = &pet->work_6a4;
            tech = &pet->work_6ac;
        }
        slots = 5;
    }
    actor_name[32] = '\0';
    for (i = 0; i < (selected ? 4 : slots); ++i) {
        slot = selected ? selected_slots[i] : i;
        if (slot >= slots && enemy == NULL) continue;
        item = enemy == NULL ? scan_item(characters, number, slot) : flag_item(number, slot, context->types);
        if (!durable(item) || item->item.fields[65] > 0) continue;
        if (selected && (i < 2 ? shield(item, context->types) : item->item.fields[3] != 55)) continue;
        name = display_name(&item->item);
        if (name == NULL) return -1;
        if (result->count == 0) {
            if (cg_battle_output_append(output, "CHT|14|%X|3|0|", 4u) < 0 ||
                cg_battle_output_append(output, context->actor_format == NULL ? "" :
                                            context->actor_format, actor_name) < 0) return -1;
        }
        else if (cg_battle_output_append_text(output, context->separator == NULL ? "" :
                                                context->separator) < 0) return -1;
        if (cg_battle_output_append(output, context->item_format == NULL ? "" :
                                        context->item_format, name) < 0) return -1;
        if (!selected && *action == 43 && shield(item, context->types)) {
            *action = 0;
            *tech = -1;
        }
        status = cg_battle_equipment_finish_broken(number, slot, context->removal);
        if (status < 0) return -1;
        result->slots[result->count++] = slot;
        if (status == 1) ++result->removed;
    }
    if (result->count != 0 && cg_battle_output_append_text(output, context->suffix == NULL ? "" :
                                                            context->suffix) < 0) return -1;
    if (result->count != 0) {
        cg_battle_equipment_snapshot_context snapshot;

        if (context->snapshot == NULL || context->snapshot->characters == NULL ||
            context->snapshot->characters->characters != characters || context->snapshot->output != context->output ||
            (enemy != NULL && context->snapshot->enemies != context->types->enemies)) return -1;
        snapshot = *context->snapshot;
        snapshot.output = output;
        if (cg_battle_equipment_snapshot(number, &snapshot) < 0) return -1;
    }
    return 1;
}

int cg_battle_equipment_break_scan(int number, const cg_battle_equipment_break_context *context,
                                    cg_battle_equipment_break_result *result)
{
    return break_scan(number, 0, context, result);
}

int cg_battle_equipment_selected_break_scan(int number, const cg_battle_equipment_break_context *context,
                                            cg_battle_equipment_break_result *result)
{
    int status = break_scan(number, 1, context, result);

    if (status < 0 || result->count == 0) return status;
    return cg_battle_equipment_appearance(number, context->snapshot, context->appearance_output);
}

static int snapshot(int number, int allow_dead, const cg_battle_equipment_snapshot_context *context)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const int32_t *effects;
    int32_t image;
    int32_t hp;
    int32_t mp;
    int32_t maximum_hp;
    int32_t maximum_mp;
    int32_t mount_image = 0;
    int position;
    int status;

    if (context == NULL || context->roster == NULL || context->characters == NULL || context->output == NULL)
        return -1;
    owner = cg_character_pool_get(context->characters->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (!allow_dead && (owner->work_6bc & 1u) != 0) return 0;
        image = owner->state.integers[1];
        hp = owner->state.integers[9];
        mp = owner->state.integers[10];
        maximum_hp = owner->status.values[0];
        maximum_mp = owner->status.values[1];
        effects = owner->head_effects;
        pet = cg_character_pool_pet(context->characters->characters, number, 0, owner->work_7d8);
        if (pet != NULL) {
            mount_image = pet->pet.fields[1];
            hp = pet->pet.fields[9];
            mp = pet->pet.fields[10];
            maximum_hp = pet->status.values[0];
            maximum_mp = pet->status.values[1];
        }
    }
    else {
        pet = cg_character_pool_pet_by_number(context->characters->characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) {
            enemy = cg_battle_enemy_get(context->enemies, number);
            if (enemy == NULL) return -1;
            if (!allow_dead && (enemy->actor.flags & 1u) != 0) return 0;
            image = enemy->state.integers[1];
            hp = enemy->state.integers[9];
            mp = enemy->state.integers[10];
            maximum_hp = enemy->status.values[0];
            maximum_mp = enemy->status.values[1];
            effects = enemy->head_effects;
        }
        else {
            if (!allow_dead && (pet->work_6bc & 1u) != 0) return 0;
            image = pet->pet.fields[1];
            hp = pet->pet.fields[9];
            mp = pet->pet.fields[10];
            maximum_hp = pet->status.values[0];
            maximum_mp = pet->status.values[1];
            effects = pet->head_effects;
        }
    }
    position = cg_battle_roster_position(context->roster, number, context->characters);
    if (context->head_mode == 2)
        status = cg_battle_output_append(context->output,
                    "CBC|%X|%X|%X|%X|%X|%X|%X|%X|%X|%X|%X|%X|%X|",
                    (unsigned)position, (unsigned)image, (unsigned)hp, (unsigned)maximum_hp,
                    (unsigned)mp, (unsigned)maximum_mp, (unsigned)mount_image,
                    (unsigned)effects[0], (unsigned)effects[1],
                    (unsigned)cg_head_gear_category(context->head_gear, effects[1]),
                    (unsigned)effects[0], (unsigned)effects[2],
                    (unsigned)cg_head_gear_category(context->head_gear, effects[2]));
    else
        status = cg_battle_output_append(context->output, "CBC|%X|%X|%X|%X|%X|%X|%X|%X|",
                    (unsigned)position, (unsigned)image, (unsigned)hp, (unsigned)maximum_hp,
                    (unsigned)mp, (unsigned)maximum_mp, (unsigned)mount_image, (unsigned)effects[0]);
    return status < 0 ? -1 : 1;
}

int cg_battle_equipment_snapshot(int number, const cg_battle_equipment_snapshot_context *context)
{
    return snapshot(number, 0, context);
}

int cg_battle_equipment_death_snapshot(int number, const cg_battle_equipment_snapshot_context *context)
{
    return snapshot(number, 1, context);
}

int cg_battle_equipment_appearance(int number, const cg_battle_equipment_snapshot_context *context,
                                    cg_battle_output *output)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const int32_t *effects;
    int32_t frame;
    int32_t mount_image = 0;
    int status;

    if (context == NULL || context->characters == NULL || output == NULL) return -1;
    owner = cg_character_pool_get(context->characters->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        frame = owner->work_7f8 == 0 ? owner->state.integers[2] : owner->work_804;
        effects = owner->head_effects;
        pet = cg_character_pool_pet(context->characters->characters, number, 0, owner->work_7d8);
        if (pet != NULL) mount_image = pet->pet.fields[1];
    }
    else {
        pet = cg_character_pool_pet_by_number(context->characters->characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) {
            enemy = cg_battle_enemy_get(context->enemies, number);
            if (enemy == NULL) return -1;
            frame = enemy->work_7f8 == 0 ? enemy->state.integers[2] : enemy->work_804;
            effects = enemy->head_effects;
        }
        else {
            frame = pet->work_7f8 == 0 ? pet->pet.fields[2] : pet->work_804;
            effects = pet->head_effects;
        }
    }
    if (context->head_mode == 2)
        status = cg_battle_output_append(output, "%X|%X|%X|%X|%X|%X|%X|%X|",
                    (unsigned)frame, (unsigned)mount_image, (unsigned)effects[0], (unsigned)effects[1],
                    (unsigned)cg_head_gear_category(context->head_gear, effects[1]),
                    (unsigned)effects[0], (unsigned)effects[2],
                    (unsigned)cg_head_gear_category(context->head_gear, effects[2]));
    else
        status = cg_battle_output_append(output, "%X|%X|%X|", (unsigned)frame,
                                            (unsigned)mount_image, (unsigned)effects[0]);
    return status < 0 ? -1 : 1;
}

static int threshold_hint(int number, int mode, const cg_battle_equipment_threshold_context *context)
{
    cg_battle_output *output;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy = NULL;
    cg_character_inventory_entry *item;
    const char *name;
    char actor_name[33];
    int first = 0;
    int slots = 8;
    int slot;
    int count = 0;

    if (context == NULL || context->characters == NULL || context->output == NULL) return -1;
    output = context->output->deferred != NULL ? context->output->deferred : context->output;
    if (mode != 0 && (context->types == NULL || context->types->characters != context->characters ||
                        context->types->type_mask == NULL)) return -1;
    if (mode == 2 && context->types->category == NULL) return -1;
    owner = cg_character_pool_get(context->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) memcpy(actor_name, owner->state.name, 32);
    else {
        pet = cg_character_pool_pet_by_number(context->characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) {
            if (context->types == NULL || context->types->characters != context->characters ||
                context->types->items == NULL) return -1;
            enemy = cg_battle_enemy_get(context->types->enemies, number);
            if (enemy == NULL) return -1;
            memcpy(actor_name, enemy->state.name, 32);
        }
        else memcpy(actor_name, pet->pet.strings[0], 32);
        slots = 5;
    }
    actor_name[32] = '\0';
    if (mode == 2) {
        first = 2;
        slots = 4;
    }
    for (slot = first; slot < slots; ++slot) {
        item = enemy == NULL ? scan_item(context->characters, number, slot) : flag_item(number, slot, context->types);
        if (!durable(item) || (mode == 1 && !armor(item, context->types)) ||
            (mode == 2 && shield(item, context->types)) || !transition(item, mode == 0 ? 50 : 10)) continue;
        name = display_name(&item->item);
        if (name == NULL) return -1;
        if (count == 0) {
            if (cg_battle_output_append(output, "CHT|14|%X|3|0|", 4u) < 0 ||
                cg_battle_output_append(output, context->actor_format == NULL ? "" :
                                            context->actor_format, actor_name) < 0) return -1;
        }
        else if (cg_battle_output_append_text(output, context->separator == NULL ? "" :
                                                context->separator) < 0) return -1;
        if (cg_battle_output_append(output, context->item_format == NULL ? "" :
                                        context->item_format, name) < 0) return -1;
        ++count;
    }
    if (count != 0 && cg_battle_output_append_text(output, context->suffix == NULL ? "" :
                                                    context->suffix) < 0) return -1;
    return count;
}

int cg_battle_equipment_half_hint(int number, const cg_battle_equipment_threshold_context *context)
{
    return threshold_hint(number, 0, context);
}

int cg_battle_equipment_armor_hint(int number, const cg_battle_equipment_threshold_context *context)
{
    return threshold_hint(number, 1, context);
}

int cg_battle_equipment_weapon_hint(int number, const cg_battle_equipment_threshold_context *context)
{
    return threshold_hint(number, 2, context);
}

static int aftermath_actor(int number, int complete, const cg_battle_equipment_aftermath_context *context,
                            cg_battle_equipment_aftermath_actor *result)
{
    result->character = number;
    result->half = cg_battle_equipment_half_hint(number, context->half);
    if (result->half < 0) return -1;
    if (complete) {
        result->weapon = cg_battle_equipment_weapon_hint(number, context->low);
        if (result->weapon < 0) return -1;
    }
    result->armor = cg_battle_equipment_armor_hint(number, context->low);
    if (result->armor < 0) return -1;
    if (complete && cg_battle_equipment_selected_break_scan(number, context->broken, &result->selected) < 0)
        return -1;
    return cg_battle_equipment_break_scan(number, context->broken, &result->all);
}

int cg_battle_equipment_aftermath(int attacker, int defender,
                                    const cg_battle_equipment_aftermath_context *context,
                                    cg_battle_equipment_aftermath_result *result)
{
    cg_character_pool *characters;
    cg_character_pet_slot *pet;
    cg_character_runtime *rider;
    int32_t floor;
    int exempt;

    if (context == NULL || result == NULL || context->half == NULL || context->low == NULL ||
        context->broken == NULL || context->broken->removal == NULL ||
        context->broken->removal->skills == NULL || context->broken->removal->skills->actors == NULL) return -1;
    characters = context->broken->removal->skills->actors->characters;
    if (characters == NULL || context->half->characters != characters || context->low->characters != characters ||
        context->half->output != context->broken->output || context->low->output != context->broken->output)
        return -1;
    memset(result, 0, sizeof(*result));
    if (actor_floor(characters, context->enemies, attacker, &floor) < 0) return -1;
    exempt = cg_battle_equipment_floor_exempt(floor, context->floors);
    if (exempt < 0) return -1;
    if (exempt != 0) {
        if (actor_floor(characters, context->enemies, defender, &floor) < 0) return -1;
        exempt = cg_battle_equipment_floor_exempt(floor, context->floors);
        if (exempt < 0) return -1;
        if (exempt != 0) return 0;
    }
    pet = cg_character_pool_pet_by_number(characters, defender);
    if (pet != NULL && pet->pet.fields[0] == 3 && pet->work_858 != 0) {
        rider = cg_character_pool_get(characters, pet->work_85c);
        if (rider != NULL && rider->state.integers[0] == 1) {
            result->count = 1;
            if (aftermath_actor(defender, 0, context, &result->actors[0]) < 0) return -1;
            defender = rider->number;
        }
    }
    ++result->count;
    return aftermath_actor(defender, 1, context, &result->actors[result->count - 1]);
}

int cg_battle_equipment_exit_updates(cg_character_pool *characters, int number,
                                        int (*updated)(void *context, int number, int slot), void *context)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_inventory_entry *item;
    int slots = 8;
    int slot;
    int count = 0;

    if (characters == NULL || updated == NULL) return -1;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) return 0;
        slots = 5;
    }
    for (slot = 0; slot < slots; ++slot) {
        item = scan_item(characters, number, slot);
        if (item == NULL || item->item.fields[65] >= item->item.fields[71]) continue;
        (void)updated(context, number, slot);
        ++count;
    }
    return count;
}
