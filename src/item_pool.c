#include "item_pool.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct cg_item_pool {
    cg_character_inventory_entry *entries;
    int *owners;
    int *objects;
    unsigned char *reserved;
    size_t *available;
    size_t capacity;
    size_t head;
    size_t count;
};

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_item_pool_create(size_t capacity, cg_item_pool **out)
{
    cg_item_pool *pool;
    size_t i;

    if (out == NULL || capacity == 0 || capacity > INT_MAX ||
        capacity > SIZE_MAX / sizeof(cg_character_inventory_entry) ||
        capacity > SIZE_MAX / sizeof(size_t)) return 0;
    pool = calloc(1, sizeof(*pool));
    if (pool == NULL) return 0;
    pool->entries = calloc(capacity, sizeof(*pool->entries));
    pool->owners = malloc(capacity * sizeof(*pool->owners));
    pool->objects = malloc(capacity * sizeof(*pool->objects));
    pool->reserved = calloc(capacity, sizeof(*pool->reserved));
    pool->available = malloc(capacity * sizeof(*pool->available));
    if (pool->entries == NULL || pool->owners == NULL || pool->objects == NULL || pool->reserved == NULL || pool->available == NULL) {
        cg_item_pool_free(pool);
        return 0;
    }
    pool->capacity = capacity;
    pool->count = capacity - 1;
    for (i = 0; i < pool->count; ++i) pool->available[i] = i + 1;
    for (i = 0; i < capacity; ++i) {
        pool->owners[i] = -1;
        pool->objects[i] = -1;
    }
    *out = pool;
    return 1;
}

void cg_item_pool_free(cg_item_pool *pool)
{
    if (pool == NULL) return;
    free(pool->entries);
    free(pool->owners);
    free(pool->objects);
    free(pool->reserved);
    free(pool->available);
    free(pool);
}

void cg_item_pool_usage(const cg_item_pool *pool, size_t *used, size_t *capacity)
{
    size_t slots = pool == NULL ? 0 : pool->capacity - 1;

    *capacity = slots;
    *used = pool == NULL ? 0 : slots - pool->count;
}

int cg_item_pool_reserve(cg_item_pool *pool)
{
    size_t number;

    if (pool == NULL || pool->count == 0) return -1;
    number = pool->available[pool->head];
    pool->head = (pool->head + 1) % pool->capacity;
    --pool->count;
    pool->reserved[number] = 1;
    pool->entries[number].number = (int)number;
    return (int)number;
}

int cg_item_pool_generate_auto(cg_item_pool *pool, const cg_item_auto_record *record, int32_t level,
                               cg_item_template_random random, void *context)
{
    static const int slots[5] = {18, 19, 20, 21, 13};
    cg_character_inventory_entry pending = {0};
    cg_character_item *item = &pending.item;
    if (pool == NULL || record == NULL || random == NULL || level < 1) return -1;
    memcpy(item->fields, cg_item_default_fields, sizeof(item->fields));
    for (size_t i = 0; i < 5; ++i) {
        int base = record->fields[6 + i];
        int whole = base / 10;
        double growth = (base - whole) / 100.0;
        double scale = record->fields[1 + i] / 100.0;
        float value = (float)((float)((whole + growth) * scale) + growth * scale * (level - 1));
        double low = value * 0.9, high = value * 1.1;
        if (low < INT_MIN || low > INT_MAX || high < INT_MIN || high > INT_MAX) return -1;
        int minimum = (int)low;
        int maximum = (int)high + ((int)high < high);
        if (minimum > maximum) {
            int swap = minimum;
            minimum = maximum;
            maximum = swap;
        }
        int roll = random(context, minimum, maximum);
        if (roll < minimum || roll > maximum) return -1;
        item->fields[slots[i]] = roll;
    }
    item->fields[0] = 99;
    item->fields[1] = record->fields[13];
    item->fields[3] = record->fields[12];
    item->fields[5] = record->fields[14];
    item->fields[6] = 1;
    item->fields[7] = item->fields[5] == 1 ? 10 : 6;
    item->fields[70] = level;
    memcpy(item->strings[0], record->name, sizeof(record->name));
    memcpy(item->strings[1], record->name, sizeof(record->name));
    strcpy(item->strings[6], "ITEM_DeleteTimeWatched");
    int number = cg_item_pool_reserve(pool);
    if (number < 0) return -1;
    pending.number = number;
    pending.present = 1;
    pending.runtime_enabled = -1;
    pool->entries[number] = pending;
    pool->owners[number] = -1;
    pool->objects[number] = -1;
    return number;
}

int cg_item_pool_generate(cg_item_pool *pool, const cg_character_item_factory *factory,
                            int id, uint32_t current_time)
{
    cg_character_inventory_entry pending = {0};
    int number = cg_item_pool_reserve(pool);

    if (number < 0) return -1;
    if (!cg_character_item_create(factory, id, current_time, &pending.item)) {
        cg_item_pool_cancel(pool, number);
        return -1;
    }
    pending.present = 1;
    pending.runtime_enabled = -1;
    pending.number = number;
    pool->entries[number] = pending;
    pool->owners[number] = -1;
    pool->objects[number] = -1;
    return number;
}

int cg_item_pool_read(cg_item_pool *pool, const cg_character_snapshot *row)
{
    cg_character_inventory_entry pending = {0};
    int number = cg_item_pool_reserve(pool);

    if (number < 0) return -1;
    if (!cg_character_item_read(row, &pending.item)) {
        cg_item_pool_cancel(pool, number);
        return -1;
    }
    pending.present = 1;
    pending.runtime_enabled = -1;
    pending.number = number;
    pool->entries[number] = pending;
    pool->owners[number] = -1;
    pool->objects[number] = -1;
    return number;
}

int cg_item_pool_load_inventory(cg_item_pool *pool, const cg_character_rows *rows, int storage,
                                int item_limit, int maximum_items, int **out, size_t *count)
{
    int limit = item_limit < maximum_items ? item_limit : maximum_items;
    int *numbers;
    size_t i;

    if (pool == NULL || rows == NULL || out == NULL || count == NULL || storage < 0 || limit < 1 ||
        (size_t)limit > SIZE_MAX / sizeof(*numbers) || (rows->count != 0 && rows->rows == NULL)) return 0;
    numbers = malloc((size_t)limit * sizeof(*numbers));
    if (numbers == NULL) return 0;
    for (i = 0; i < (size_t)limit; ++i) numbers[i] = -1;
    for (i = 0; i < rows->count; ++i) {
        const cg_character_snapshot *row = rows->rows[i];
        int row_storage;
        int place;
        int number;

        if (row == NULL || row->count != 96 || row->values == NULL || row->lengths == NULL) goto failure;
        row_storage = row->values[90] == NULL ? 0 : atoi((const char *)row->values[90]);
        place = row->values[93] == NULL ? 0 : atoi((const char *)row->values[93]);
        if ((storage == 0 ? row_storage > 0 : row_storage != storage) ||
            place < 0 || place >= limit || numbers[place] >= 0) continue;
        number = cg_item_pool_read(pool, row);
        if (number < 0) goto failure;
        numbers[place] = number;
    }
    *out = numbers;
    *count = (size_t)limit;
    return 1;

failure:
    cg_item_pool_clear_inventory(pool, numbers, (size_t)limit);
    free(numbers);
    return 0;
}

int cg_item_pool_load_pet_equipment(cg_item_pool *pool, const cg_character_rows *rows, int bank,
                                    cg_item_equipment_owner *pets, size_t count)
{
    int storage = bank ? 25 : 20;
    int base = bank ? 2500 : 2000;
    size_t i;

    if (pool == NULL || rows == NULL || (bank != 0 && bank != 1) ||
        (count != 0 && pets == NULL) || (!bank && count > 5) ||
        count > (size_t)(INT32_MAX - base - 4) / 10 + 1 ||
        (rows->count != 0 && rows->rows == NULL)) return 0;
    for (i = 0; i < count; ++i) {
        if (pets[i].number >= 0 && (pets[i].kind != 3 || pets[i].slots == NULL ||
            pets[i].count < 5 || pets[i].weight == NULL)) return 0;
    }
    for (i = 0; i < rows->count; ++i) {
        const cg_character_snapshot *row = rows->rows[i];
        cg_character_inventory_entry *item;
        cg_item_equipment_owner *pet;
        int number;
        int place;
        int pet_slot;
        int slot;

        if (row == NULL || row->count != 96 || row->values == NULL || row->lengths == NULL) continue;
        if ((row->values[90] == NULL ? 0 : atoi((const char *)row->values[90])) != storage) continue;
        number = cg_item_pool_read(pool, row);
        if (number < 0) continue;
        item = cg_item_pool_get(pool, number);
        place = item->item.place;
        if (place < base) {
            cg_item_pool_release(pool, number);
            continue;
        }
        pet_slot = (place - base) / 10;
        slot = (place - base) % 10;
        if ((size_t)pet_slot >= count || slot >= 5 || pets[pet_slot].number < 0) {
            cg_item_pool_release(pool, number);
            continue;
        }
        pet = pets + pet_slot;
        pet->slots[slot] = number;
        *pet->weight = signed_value((uint32_t)*pet->weight + (uint32_t)item->item.fields[78]);
        pool->owners[number] = pet->number;
    }
    return 1;
}

int cg_item_pool_inventory_view(cg_item_pool *pool, const int *numbers, size_t count, int storage,
                                cg_character_inventory_entry *out)
{
    size_t i;

    if (pool == NULL || (count != 0 && (numbers == NULL || out == NULL)) || count > INT32_MAX ||
        count > SIZE_MAX / sizeof(*out) || storage < 0) return 0;
    for (i = 0; i < count; ++i) {
        cg_character_inventory_entry *entry;

        if (numbers[i] < 0) {
            memset(out + i, 0, sizeof(*out));
            continue;
        }
        entry = cg_item_pool_get(pool, numbers[i]);
        if (entry == NULL) return 0;
        out[i] = *entry;
        out[i].item.pool = storage;
        out[i].item.place = (int)i;
    }
    return 1;
}

int cg_item_pool_pet_equipment_view(cg_item_pool *pool, const int numbers[5], int bank, int pet_slot,
                                    cg_character_inventory_entry out[5])
{
    int base = bank ? 2500 : 2000;
    int slot;

    if ((bank != 0 && bank != 1) || pet_slot < 0 || (!bank && pet_slot >= 5) ||
        pet_slot > (INT32_MAX - base - 4) / 10) return 0;
    if (!cg_item_pool_inventory_view(pool, numbers, 5, bank ? 25 : 20, out)) return 0;
    for (slot = 0; slot < 5; ++slot) {
        if (out[slot].present) out[slot].item.place = base + pet_slot * 10 + slot;
    }
    return 1;
}

int cg_item_pool_write_inventory(cg_item_pool *pool, const int *numbers, size_t count, int storage,
                                const cg_character_rows *retained, const char *cdkey,
                                int registration, cg_character_rows **out)
{
    cg_character_inventory_entry *inventory = NULL;
    int result;

    if (pool == NULL || (count != 0 && numbers == NULL) || count > INT32_MAX ||
        count > SIZE_MAX / sizeof(*inventory) || (unsigned)storage > 2u ||
        (storage == 2 && count > 20)) return 0;
    if (count != 0) {
        inventory = calloc(count, sizeof(*inventory));
        if (inventory == NULL) return 0;
    }
    if (!cg_item_pool_inventory_view(pool, numbers, count, storage, inventory)) {
        free(inventory);
        return 0;
    }
    result = storage == 0 ? cg_character_inventory_write(inventory, count, retained, cdkey, registration, out) :
             storage == 1 ? cg_character_bank_inventory_write(inventory, count, retained, cdkey, registration, out) :
                            cg_character_storage2_inventory_write(inventory, count, retained, cdkey, registration, out);
    free(inventory);
    return result;
}

int cg_item_pool_clone(cg_item_pool *pool, int number)
{
    cg_character_inventory_entry *source = cg_item_pool_get(pool, number);
    int copy;

    if (source == NULL) return -1;
    copy = cg_item_pool_reserve(pool);
    if (copy < 0) return -1;
    pool->entries[copy] = *source;
    pool->entries[copy].number = copy;
    pool->owners[copy] = pool->owners[number];
    pool->objects[copy] = pool->objects[number];
    return copy;
}

int cg_item_pool_move_bank(cg_item_pool *pool, int *source, int source_bank, int source_place,
                            int *destination, int destination_bank, int destination_place,
                            int32_t quantity, int32_t gold)
{
    cg_character_inventory_entry empty = {0};
    cg_character_inventory_entry *from;
    cg_character_inventory_entry *to;
    cg_character_bank_item_plan plan;
    int result;
    int number;

    if (pool == NULL || source == NULL || destination == NULL) return -1;
    if (source_place < (source_bank ? 0 : 8) || destination_place < (destination_bank ? 0 : 8)) return 0;
    from = cg_item_pool_get(pool, *source);
    to = cg_item_pool_get(pool, *destination);
    result = cg_character_bank_plan_item(from == NULL ? &empty : from, source_bank,
                                            to == NULL ? &empty : to, destination_bank, quantity, gold, &plan);
    if (result != 1) return result;
    if (plan.operation == CG_CHARACTER_BANK_ITEM_SPLIT) {
        number = cg_item_pool_clone(pool, *source);
        if (number < 0) return 0;
        pool->entries[number].item.fields[9] = plan.destination_quantity;
        from->item.fields[9] = plan.source_quantity;
        *destination = number;
    } else if (plan.operation == CG_CHARACTER_BANK_ITEM_EXCHANGE) {
        number = *source;
        *source = *destination;
        *destination = number;
    } else {
        if (plan.operation == CG_CHARACTER_BANK_ITEM_STACK_RELEASE) {
            cg_item_pool_release(pool, *source);
            *source = -1;
        } else from->item.fields[9] = plan.source_quantity;
        to->item.fields[9] = plan.destination_quantity;
    }
    from = cg_item_pool_get(pool, *source);
    to = cg_item_pool_get(pool, *destination);
    if (from != NULL) {
        from->item.pool = source_bank;
        from->item.place = source_place;
    }
    if (to != NULL) {
        to->item.pool = destination_bank;
        to->item.place = destination_place;
    }
    return 1;
}

int cg_item_pool_move_backpack(cg_item_pool *pool, int *slots, size_t count,
                                int source, int destination, int32_t quantity)
{
    cg_character_inventory_entry *from;
    cg_character_inventory_entry *to;
    int32_t combined;
    int result = 1;
    int number;

    if (pool == NULL || slots == NULL || count > INT32_MAX) return -1;
    if (source < 8 || destination < 8 || source == destination ||
        (size_t)source >= count || (size_t)destination >= count) return 0;
    from = cg_item_pool_get(pool, slots[source]);
    to = cg_item_pool_get(pool, slots[destination]);
    if (from == NULL) return 0;
    if (quantity < 1 || quantity >= from->item.fields[9]) quantity = -1;
    if (to != NULL && from->item.fields[0] == to->item.fields[0] &&
        from->item.fields[63] != 0 && from->item.fields[63] == to->item.fields[63] &&
        to->item.fields[9] < to->item.fields[10] && from->item.fields[9] < from->item.fields[10]) {
        if (quantity < 1) quantity = from->item.fields[9];
        combined = signed_value((uint32_t)to->item.fields[9] + (uint32_t)quantity);
        if (combined > to->item.fields[10]) {
            int32_t moved = signed_value((uint32_t)quantity -
                                            ((uint32_t)combined - (uint32_t)to->item.fields[10]));

            from->item.fields[9] = signed_value((uint32_t)from->item.fields[9] - (uint32_t)moved);
            to->item.fields[9] = to->item.fields[10];
        } else {
            int32_t remaining = signed_value((uint32_t)from->item.fields[9] - (uint32_t)quantity);

            if (remaining < 1) {
                cg_item_pool_release(pool, slots[source]);
                slots[source] = -1;
            } else from->item.fields[9] = remaining;
            to->item.fields[9] = combined;
        }
    } else if (quantity != -1 && to == NULL) {
        number = cg_item_pool_clone(pool, slots[source]);
        if (number < 0) return 1;
        pool->entries[number].item.fields[9] = quantity;
        from->item.fields[9] = signed_value((uint32_t)from->item.fields[9] - (uint32_t)quantity);
        slots[destination] = number;
    } else {
        number = slots[source];
        slots[source] = slots[destination];
        slots[destination] = number;
        result = 2;
    }
    from = cg_item_pool_get(pool, slots[source]);
    to = cg_item_pool_get(pool, slots[destination]);
    if (from != NULL) {
        from->item.pool = 0;
        from->item.place = source;
    }
    if (to != NULL) {
        to->item.pool = 0;
        to->item.place = destination;
    }
    return result;
}

int cg_item_pool_sample_id(const cg_item_pool *pool, int index, int *id)
{
    if (pool == NULL || id == NULL || index < 0 || (size_t)index >= pool->capacity) return 0;
    *id = pool->entries[index].item.fields[0];
    return 1;
}

cg_character_inventory_entry *cg_item_pool_entry(cg_item_pool *pool, int number)
{
    if (pool == NULL || number < 1 || (size_t)number >= pool->capacity || !pool->reserved[number]) return NULL;
    return pool->entries + number;
}

cg_character_inventory_entry *cg_item_pool_get(cg_item_pool *pool, int number)
{
    cg_character_inventory_entry *entry = cg_item_pool_entry(pool, number);

    return entry != NULL && entry->present ? entry : NULL;
}

int cg_item_pool_object(cg_item_pool *pool, int number)
{
    return cg_item_pool_get(pool, number) == NULL ? -1 : pool->objects[number];
}

int cg_item_pool_set_object(cg_item_pool *pool, int number, int object)
{
    if (object < -1 || cg_item_pool_get(pool, number) == NULL) return 0;
    pool->objects[number] = object;
    return 1;
}

int cg_item_pool_owner(cg_item_pool *pool, int number)
{
    return cg_item_pool_get(pool, number) == NULL ? -1 : pool->owners[number];
}

int cg_item_pool_set_owner(cg_item_pool *pool, int number, int owner)
{
    if (owner < -1 || cg_item_pool_get(pool, number) == NULL) return 0;
    pool->owners[number] = owner;
    return 1;
}

int cg_item_pool_detach(cg_item_pool *pool, int *slots, size_t count, int slot,
                        const cg_item_references *other, size_t other_count)
{
    int number;
    size_t i;
    size_t j;

    if (pool == NULL || slots == NULL || slot < 0 || (size_t)slot >= count ||
        (other_count != 0 && other == NULL)) return -1;
    for (i = 0; i < other_count; ++i) {
        if (other[i].count != 0 && other[i].numbers == NULL) return -1;
    }
    number = slots[slot];
    if (number < 0) return -1;
    slots[slot] = -1;
    for (i = 0; i < count; ++i) {
        if (slots[i] == number) return number;
    }
    for (i = 0; i < other_count; ++i) {
        for (j = 0; j < other[i].count; ++j) {
            if (other[i].numbers[j] == number) return number;
        }
    }
    cg_item_pool_set_owner(pool, number, -1);
    return number;
}

int cg_item_pool_attach(cg_item_pool *pool, int owner, int *slots, size_t count, int slot, int number,
                        const cg_item_references *other, size_t other_count)
{
    int previous;

    if (pool == NULL || owner < 0 || slots == NULL || slot < 0 || (size_t)slot >= count) return -1;
    if (number < 0) return cg_item_pool_detach(pool, slots, count, slot, other, other_count);
    if (cg_item_pool_get(pool, number) == NULL) return -1;
    previous = slots[slot];
    slots[slot] = number;
    pool->owners[number] = owner;
    return previous;
}

int cg_item_pool_add_inventory(cg_item_pool *pool, int owner, int *slots, size_t count,
                                int item_limit, int maximum_items, int page, int number)
{
    cg_character_inventory_entry *entry = cg_item_pool_get(pool, number);
    int limit = item_limit < maximum_items ? item_limit : maximum_items;
    int64_t start = (int64_t)page * 20 + 8;
    int slot;

    if (entry == NULL || owner < 0 || slots == NULL || maximum_items < 1 ||
        (limit > 0 && (size_t)limit > count) || page < 0 || start > INT_MAX) return -1;
    for (slot = (int)start; slot < limit && slots[slot] >= 0; ++slot) {}
    if (slot >= limit) {
        for (slot = 8; slot < limit && slots[slot] >= 0; ++slot) {}
    }
    if (slot >= limit) return maximum_items;
    slots[slot] = number;
    pool->owners[number] = owner;
    pool->objects[number] = -1;
    entry->item.pool = 0;
    entry->item.place = slot;
    return slot;
}

static int pool_entry_address(const cg_item_pool *pool, const cg_character_inventory_entry *entry)
{
    uintptr_t address = (uintptr_t)entry;
    uintptr_t start = (uintptr_t)pool->entries;

    return address >= start && address - start < pool->capacity * sizeof(*pool->entries);
}

int cg_item_pool_add_inventory_entry(cg_item_pool *pool, int owner, int *slots, size_t count,
                                    int item_limit, int maximum_items, int page,
                                    cg_character_inventory_entry *item)
{
    int slot;

    if (pool == NULL || item == NULL || !item->present || pool_entry_address(pool, item) ||
        cg_item_pool_get(pool, item->number) == NULL) return -1;
    slot = cg_item_pool_add_inventory(pool, owner, slots, count, item_limit, maximum_items, page, item->number);
    if (slot >= 0 && slot < maximum_items) memset(item, 0, sizeof(*item));
    return slot;
}

int cg_item_pool_detach_inventory_entry(cg_item_pool *pool, int *slots, size_t count, int slot,
                                        const cg_item_references *other, size_t other_count,
                                        cg_character_inventory_entry *out)
{
    cg_character_inventory_entry *item;
    cg_character_inventory_entry pending;
    int number;

    if (pool == NULL || slots == NULL || out == NULL || slot < 0 || (size_t)slot >= count ||
        pool_entry_address(pool, out)) return -1;
    item = cg_item_pool_get(pool, slots[slot]);
    if (item == NULL) {
        if (slots[slot] >= 0 && cg_item_pool_detach(pool, slots, count, slot, other, other_count) < 0) return -1;
        return 0;
    }
    pending = *item;
    number = cg_item_pool_detach(pool, slots, count, slot, other, other_count);
    if (number < 0) return -1;
    *out = pending;
    return 1;
}

static int pet_equipment_empty(const cg_item_equipment_owner *owner, int maximum_items)
{
    int limit = owner->item_limit < maximum_items ? owner->item_limit : maximum_items;
    int64_t start = (int64_t)owner->page * 20 + 8;
    int slot;

    if (owner->slots == NULL || owner->page < 0 || start > INT_MAX ||
        (limit > 0 && (size_t)limit > owner->count)) return -1;
    for (slot = (int)start; slot < limit && owner->slots[slot] >= 0; ++slot) {}
    if (slot >= limit) {
        for (slot = 8; slot < limit && owner->slots[slot] >= 0; ++slot) {}
    }
    return slot < limit ? slot : -1;
}

static int pet_equipment_detach(cg_item_pool *pool, cg_item_equipment_owner *pet, int number,
                                int source, cg_item_equipment_owner *other, int *destination,
                                const cg_item_pet_equipment_context *context)
{
    cg_character_inventory_entry *item = cg_item_pool_get(pool, number);
    int slot = *destination;

    if (slot < 0) slot = pet_equipment_empty(other, context->maximum_items);
    if (slot < 0 || (size_t)slot >= other->count || (number >= 0 && item == NULL)) return 0;
    if (context->detach != NULL) context->detach(context->context, pet->number, number);
    other->slots[slot] = number;
    if (number >= 0) {
        pool->owners[number] = other->number;
        item->runtime_enabled = 0;
        *pet->weight = signed_value((uint32_t)*pet->weight - (uint32_t)item->item.fields[78]);
    }
    if (source >= 0) pet->slots[source] = -1;
    *destination = slot;
    return 1;
}

static int pet_equipment_attach(cg_item_pool *pool, cg_item_equipment_owner *pet, int incoming,
                                int *destination, cg_item_equipment_owner *other, int outgoing,
                                int *source, int reverse, const cg_item_pet_equipment_context *context)
{
    cg_character_inventory_entry *item = cg_item_pool_get(pool, incoming);
    cg_character_inventory_entry *previous;
    uint32_t flags = 0;
    int32_t required = 0;
    int type;
    int conflict;
    int slot;
    int32_t replaced_weight = 0;

    if (pet->kind == 3 && item != NULL && item->item.fields[63] != 0) {
        flags = (uint32_t)(context->type_flags == NULL ?
                    cg_character_pet_item_type_flags(item->item.fields[3]) :
                    context->type_flags(context->context, item->item.fields[3]));
        if (item->item.fields[11] > 0) {
            required = item->item.fields[11] == 1 ? 1 :
                        signed_value(((uint32_t)item->item.fields[11] * 5u - 5u) * 2u);
        }
        if (item->item.fields[11] > 0 && pet->level < required) flags = 0;
    }
    if (flags == 0) {
        if (!reverse) return 0;
        if (*source >= 0 && other->slots[*source] >= 0) *source = -1;
        return pet_equipment_detach(pool, pet, outgoing, *destination, other, source, context);
    }
    type = item->item.fields[3];
    if ((flags & (UINT32_C(1) << ((unsigned)*destination & 31u))) == 0) return 0;
    if (context->attach != NULL && context->attach(context->context, pet->number, incoming) < 0) return 0;
    conflict = *destination == 3 ? 4 : (*destination == 4 ? 3 : -1);
    if (conflict >= 0 && (size_t)conflict < pet->count) {
        previous = cg_item_pool_get(pool, pet->slots[conflict]);
        if (previous != NULL && previous->item.fields[3] == type) {
            slot = -1;
            if (!pet_equipment_detach(pool, pet, pet->slots[conflict], conflict, other, &slot, context)) return 0;
            if (context->updated != NULL) {
                context->updated(context->context, pet->number, conflict);
                context->updated(context->context, other->number, slot);
            }
        }
    }
    previous = cg_item_pool_get(pool, pet->slots[*destination]);
    if (previous != NULL) replaced_weight = previous->item.fields[78];
    if (*pet->capacity < signed_value((uint32_t)*pet->weight - (uint32_t)replaced_weight +
                                    (uint32_t)item->item.fields[78])) return 0;
    *pet->weight = signed_value((uint32_t)*pet->weight + (uint32_t)item->item.fields[78]);
    pet->slots[*destination] = incoming;
    item->runtime_enabled = 1;
    pool->owners[incoming] = pet->number;
    if (*source >= 0) return pet_equipment_detach(pool, pet, outgoing, -1, other, source, context);
    return 1;
}

int cg_item_pool_move_pet_equipment(cg_item_pool *pool, cg_item_equipment_owner owners[6],
                                    int source_owner, int source, int destination_owner, int destination,
                                    const cg_item_pet_equipment_context *context)
{
    cg_item_equipment_owner *from;
    cg_item_equipment_owner *to;
    int incoming;
    int outgoing;
    int changed;
    int i;

    if (pool == NULL || owners == NULL || context == NULL || context->maximum_items < 1) return -1;
    if (source_owner == destination_owner && source == destination) return 1;
    source_owner = source_owner >= 1 && source_owner <= 5 ? source_owner : 0;
    destination_owner = destination_owner >= 1 && destination_owner <= 5 ? destination_owner : 0;
    from = owners + source_owner;
    to = owners + destination_owner;
    for (i = 0; i < 2; ++i) {
        cg_item_equipment_owner *owner = i == 0 ? from : to;

        if (owner->number < 0 || owner->slots == NULL || owner->count > INT_MAX ||
            (owner->kind != 1 && owner->kind != 3) ||
            owner->weight == NULL || (owner->kind == 3 && (owner->count < 5 || owner->capacity == NULL))) return -1;
    }
    if (source < 0) return -1;
    if (destination < 0) {
        if (to != owners) return -1;
        destination = pet_equipment_empty(to, context->maximum_items);
        if (destination < 0) {
            if (context->rejected != NULL) context->rejected(context->context, 1);
            return 0;
        }
    }
    if (source >= from->item_limit || (size_t)source >= from->count ||
        (from->kind == 1 && source < 8) || destination >= to->item_limit ||
        (size_t)destination >= to->count || (to->kind == 1 && destination < 8)) return 0;
    incoming = from->slots[source];
    if (cg_item_pool_get(pool, incoming) == NULL) return 0;
    outgoing = to->slots[destination];
    if (to == owners) {
        changed = pet_equipment_attach(pool, from, outgoing, &source, to, incoming, &destination, 1, context);
    } else {
        changed = pet_equipment_attach(pool, to, incoming, &destination, from, outgoing, &source, 0, context);
    }
    if (!changed) {
        if (context->rejected != NULL) context->rejected(context->context, 0);
        return 0;
    }
    if (context->recalculate != NULL) {
        if (from->kind == 3) context->recalculate(context->context, from->number);
        if (to->kind == 3) context->recalculate(context->context, to->number);
    }
    if (context->updated != NULL) {
        context->updated(context->context, to->number, destination);
        context->updated(context->context, from->number, source);
    }
    if (context->pet_updated != NULL) {
        if (from->kind == 3) context->pet_updated(context->context, source_owner - 1);
        if (to->kind == 3) context->pet_updated(context->context, destination_owner - 1);
    }
    return 1;
}

int cg_item_pool_cancel(cg_item_pool *pool, int number)
{
    cg_character_inventory_entry *entry = cg_item_pool_entry(pool, number);

    if (entry == NULL) return 0;
    entry->present = 0;
    pool->reserved[number] = 0;
    pool->available[(pool->head + pool->count) % pool->capacity] = (size_t)number;
    ++pool->count;
    return 1;
}

int cg_item_pool_release(cg_item_pool *pool, int number)
{
    if (cg_item_pool_get(pool, number) == NULL) return 0;
    return cg_item_pool_cancel(pool, number);
}

int cg_item_pool_clear_inventory(cg_item_pool *pool, int *slots, size_t count)
{
    size_t i;

    if (pool == NULL || (count != 0 && slots == NULL)) return 0;
    for (i = 0; i < count; ++i) {
        int number = slots[i];

        if (cg_item_pool_get(pool, number) == NULL) continue;
        slots[i] = -1;
        pool->owners[number] = -1;
        cg_item_pool_release(pool, number);
    }
    return 1;
}
