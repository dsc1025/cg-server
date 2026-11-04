#include "character_items.h"
#include "item_pool.h"

#include <string.h>

typedef struct {
    cg_character_inventory_entry *values;
    cg_item_pool *pool;
    int *numbers;
    size_t count;
    cg_character_inventory_entry empty;
} inventory_storage;

static cg_character_inventory_entry *at(inventory_storage *storage, int slot)
{
    cg_character_inventory_entry *item;

    if (storage->pool == NULL) return storage->values + slot;
    item = cg_item_pool_get(storage->pool, storage->numbers[slot]);
    return item == NULL ? &storage->empty : item;
}

static int empty_slot(inventory_storage *storage, int slot)
{
    return storage->pool == NULL ? !storage->values[slot].present : storage->numbers[slot] < 0;
}

static void exchange(inventory_storage *storage, int first, int second)
{
    if (storage->pool != NULL) {
        int number = storage->numbers[first];

        storage->numbers[first] = storage->numbers[second];
        storage->numbers[second] = number;
    } else {
        cg_character_inventory_entry temporary = storage->values[first];

        storage->values[first] = storage->values[second];
        storage->values[second] = temporary;
    }
    if (at(storage, first)->present) at(storage, first)->item.place = first;
    if (at(storage, second)->present) at(storage, second)->item.place = second;
}

static int category(const cg_character_item *item, const cg_character_inventory_move_context *context)
{
    int result = cg_character_item_category(item->fields[3], -1);

    if (result == -1 && context->extended_category != NULL) {
        result = context->extended_category(context->context, item->fields[3]);
    }
    return result;
}

static int can_equip(const cg_character_item *item, const cg_character_inventory_move_context *context)
{
    int result;

    if (!cg_character_item_use_check(context->character, item, context->jobs,
            category(item, context), context->level_limit, context->extended_rank,
            context->context, &result)) return -1;
    return result;
}

static int shield(const cg_character_item *item, const cg_character_inventory_move_context *context)
{
    if (item->fields[3] == 7) return 1;
    return item->fields[3] > 61 && category(item, context) == 2 &&
            context->extended_shield != NULL &&
            context->extended_shield(context->context, item->fields[3]);
}

static int equip(inventory_storage *storage, int source, int destination,
                    const cg_character_inventory_move_context *context,
                    cg_character_inventory_move_result *result)
{
    size_t count = storage->count;
    cg_character_inventory_entry *from = at(storage, source);
    int kind = category(&from->item, context);
    int allowed = can_equip(&from->item, context);
    int target = destination;

    if (allowed <= 0) return allowed;
    if (kind == 2) {
        int other;
        int both;

        if (destination != 2 && destination != 3) return 0;
        other = destination == 2 ? 3 : 2;
        both = at(storage, 2)->present && at(storage, 3)->present;
        if (from->item.fields[5] != 0) {
            if (both) {
                size_t free_slot;

                for (free_slot = 8; free_slot < count; ++free_slot) {
                    if ((int)free_slot != source && empty_slot(storage, (int)free_slot)) break;
                }
                if (free_slot == count) {
                    if (context->rejected != NULL) context->rejected(context->notification_context, 514);
                    return 0;
                }
                exchange(storage, other, (int)free_slot);
                if (context->detach != NULL) context->detach(context->context, &at(storage, (int)free_slot)->item);
                if (context->moved != NULL) context->moved(context->notification_context, other, (int)free_slot);
                result->displaced_source = other;
                result->displaced_destination = (int)free_slot;
            } else if ((at(storage, 2)->present || at(storage, 3)->present) && !at(storage, destination)->present) {
                target = other;
            }
        } else if (both) {
            if (shield(&from->item, context) != shield(&at(storage, destination)->item, context)) target = other;
        } else if ((at(storage, 2)->present || at(storage, 3)->present) && !at(storage, destination)->present) {
            if (at(storage, other)->item.fields[5] == 1 ||
                shield(&from->item, context) == shield(&at(storage, other)->item, context)) target = other;
        }
    } else if (kind == 5) {
        int other;

        if (destination != 5 && destination != 6) return 0;
        other = destination == 5 ? 6 : 5;
        if (at(storage, other)->present &&
            at(storage, other)->item.fields[3] == from->item.fields[3] && !at(storage, destination)->present) {
            if (context->rejected != NULL) context->rejected(context->notification_context, 517);
            return 0;
        }
    } else if (destination != kind) {
        return 0;
    }
    exchange(storage, source, target);
    if (at(storage, source)->present && context->detach != NULL) {
        context->detach(context->context, &at(storage, source)->item);
    }
    if (context->attach != NULL) context->attach(context->context, &at(storage, target)->item);
    if (context->moved != NULL) context->moved(context->notification_context, source, target);
    at(storage, target)->runtime_enabled = ((uint32_t)at(storage, target)->item.fields[4] & 0x40000000u) == 0;
    if (context->equipment_prepared != NULL) context->equipment_prepared(context->notification_context);
    if (context->updated != NULL) {
        int slot;

        context->updated(context->notification_context, source);
        for (slot = 0; slot < 8; ++slot) context->updated(context->notification_context, slot);
    }
    result->source = source;
    result->destination = target;
    return 1;
}

static int move_inventory(inventory_storage *storage,
                                int source, int destination, int32_t quantity,
                                const cg_character_inventory_move_context *context,
                                cg_character_inventory_move_result *result)
{
    size_t count = storage->count;
    int changed;

    if ((storage->pool == NULL ? storage->values == NULL : storage->numbers == NULL) ||
        count < 8 || count > INT32_MAX || context == NULL ||
        context->character == NULL || context->character->integers[0] != 1 || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->source = source;
    result->destination = destination;
    result->displaced_source = -1;
    result->displaced_destination = -1;
    if (source < 0 || destination < 0 || (size_t)source >= count || (size_t)destination >= count ||
        source == destination || !at(storage, source)->present || (context->character->data_flags & 1u) != 0) return 0;
    if (source >= 8 && destination >= 8) {
        changed = storage->pool == NULL ?
                    cg_character_inventory_move_backpack(storage->values, count, source, destination, quantity) :
                    cg_item_pool_move_backpack(storage->pool, storage->numbers, count, source, destination, quantity);
        if (changed <= 0) return changed;
        if (context->moved != NULL) {
            context->moved(context->notification_context,
                            changed == 2 ? source : -1, changed == 2 ? destination : -1);
        }
        if (changed == 1 && context->updated != NULL) {
            context->updated(context->notification_context, source);
            context->updated(context->notification_context, destination);
        }
        result->operations = 4;
        result->recalculate = 1;
        return 1;
    }
    if (((source == 7 && destination >= 8) || (destination == 7 && source >= 8)) && context->crystal_locked) return 0;
    if (source < 8 && destination < 8) {
        if (!((source >= 2 && source <= 3 && destination >= 2 && destination <= 3) ||
              (source >= 5 && source <= 6 && destination >= 5 && destination <= 6))) {
            result->recalculate = 1;
            return 0;
        }
        changed = can_equip(&at(storage, source)->item, context);
        if (changed <= 0) return changed;
        exchange(storage, source, destination);
        if (context->moved != NULL) context->moved(context->notification_context, source, destination);
        result->operations = 8;
        result->recalculate = 1;
        return 1;
    }
    result->recalculate = 1;
    result->equipment_attempted = 1;
    if (source < 8) {
        if (at(storage, destination)->present) {
            changed = equip(storage, destination, source, context, result);
            if (changed > 0) result->operations = 1;
            return changed;
        }
        exchange(storage, source, destination);
        at(storage, destination)->runtime_enabled = 0;
        if (context->detach != NULL) context->detach(context->context, &at(storage, destination)->item);
        if (context->moved != NULL) context->moved(context->notification_context, source, destination);
        if (context->equipment_prepared != NULL) context->equipment_prepared(context->notification_context);
        if (context->updated != NULL) {
            int slot;

            context->updated(context->notification_context, destination);
            for (slot = 0; slot < 8; ++slot) context->updated(context->notification_context, slot);
        }
        result->operations = 1;
        return 1;
    }
    changed = equip(storage, source, destination, context, result);
    if (changed > 0) result->operations = 2;
    return changed;
}

static int finish_move(inventory_storage *storage,
                                int source, int destination, int32_t quantity,
                                const cg_character_inventory_move_context *context,
                                cg_character_inventory_move_result *result)
{
    int changed = move_inventory(storage, source, destination, quantity, context, result);

    if (changed == 0 && !result->recalculate && context != NULL && context->moved != NULL) {
        context->moved(context->notification_context, -1, -1);
    }
    if (changed >= 0 && result->equipment_attempted && context->equipment_changed != NULL) {
        context->equipment_changed(context->notification_context);
    }
    return changed;
}

int cg_character_inventory_move(cg_character_inventory_entry *inventory, size_t count,
                                int source, int destination, int32_t quantity,
                                const cg_character_inventory_move_context *context,
                                cg_character_inventory_move_result *result)
{
    inventory_storage storage = {0};

    storage.values = inventory;
    storage.count = count;
    return finish_move(&storage, source, destination, quantity, context, result);
}

int cg_item_pool_move_inventory(cg_item_pool *pool, int *slots, size_t count,
                                int source, int destination, int32_t quantity,
                                const cg_character_inventory_move_context *context,
                                cg_character_inventory_move_result *result)
{
    inventory_storage storage = {0};

    if (pool == NULL) return -1;
    storage.pool = pool;
    storage.numbers = slots;
    storage.count = count;
    return finish_move(&storage, source, destination, quantity, context, result);
}
