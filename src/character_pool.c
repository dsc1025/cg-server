#include "character_pool.h"
#include "character_images.h"
#include "npc_warp.h"

#include <limits.h>
#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static void read_pet_equipment_view(cg_character_pool *pool, int number, int bank, int pet_slot,
                                    cg_character_pet_slot *view);
static int release_pet_object(cg_character_pool *pool, int pet_number, int require_stored);
static void profile_adjust_counts(cg_character_pool *pool, const cg_character_runtime *owner, int add);

struct cg_character_pool {
    cg_character_runtime *entries;
    size_t *available;
    int *profile_numbers;
    size_t profile_cursor;
    cg_profile_table *profile_categories;
    cg_profile_table *about_categories;
    size_t capacity;
    size_t head;
    size_t count;
    size_t player_capacity;
    size_t pet_base;
    size_t npc_base;
    size_t npc_capacity;
    size_t npc_head;
    size_t npc_count;
    unsigned char *other_reserved;
    int partitioned;
    cg_map_objects *objects;
    cg_character_item_access item_access;
    int item_slots_owned;
    size_t *pet_available;
    unsigned char *pet_used;
    cg_character_pet_slot **pet_detached;
    cg_character_pet_slot **pet_objects;
    size_t pet_capacity;
    size_t pet_head;
    size_t pet_count;
    uint64_t *stall_positions;
    size_t stall_count;
    cg_character_pet_mail_message *pet_mail;
    size_t pet_mail_capacity;
    size_t pet_mail_cursor;
};

int cg_character_pool_carried_item_referenced(cg_character_pool *pool, int number, int maximum_items)
{
    cg_character_runtime *owner;
    const int *numbers;
    size_t i;
    size_t slot;
    size_t count;

    if (pool == NULL || number < 1 || maximum_items < 0) return -1;
    for (i = 0; i < pool->capacity; ++i) {
        owner = pool->entries + i;
        if (!owner->active) continue;
        count = owner->inventory_count;
        if (count > (size_t)maximum_items) count = (size_t)maximum_items;
        numbers = NULL;
        if (pool->item_access.items != NULL) {
            if (pool->item_access.inventory == NULL) return -1;
            numbers = pool->item_access.inventory(pool->item_access.context, owner, 0);
        }
        for (slot = 0; slot < count; ++slot) {
            if (pool->item_access.items != NULL) {
                if (numbers != NULL && numbers[slot] == number) return 1;
            }
            else if (owner->inventory != NULL && owner->inventory[slot].present &&
                     owner->inventory[slot].number == number) return 1;
        }
    }
    return 0;
}

static void clear_numbered_pet_equipment(cg_character_pool *pool, cg_character_pet_slot *pet)
{
    if (!pool->item_slots_owned || !pet->equipment_numbered) return;
    cg_item_pool_clear_inventory(pool->item_access.items, pet->equipment_numbers, 5);
    cg_item_pool_clear_inventory(pool->item_access.items, &pet->mail_attachment_number, 1);
    pet->equipment_numbered = 0;
}

static const cg_character_item *item_by_number(const cg_character_pool *pool, int number,
                                                const cg_character_item *(*lookup)(void *, int), void *context)
{
    cg_character_inventory_entry *entry;

    if (lookup != NULL) return lookup(context, number);
    entry = cg_item_pool_get(pool->item_access.items, number);
    return entry == NULL ? NULL : &entry->item;
}

static int acquire_pet_number(cg_character_pool *pool)
{
    size_t index;

    if (pool->pet_count == 0) return -1;
    index = pool->pet_available[pool->pet_head];
    if (pool->pet_objects[index] == NULL) {
        pool->pet_objects[index] = calloc(1, sizeof(*pool->pet_objects[index]));
        if (pool->pet_objects[index] == NULL) return -1;
    }
    free(pool->pet_detached[index]);
    pool->pet_detached[index] = NULL;
    pool->pet_objects[index]->present = 0;
    pool->pet_head = (pool->pet_head + 1) % pool->pet_capacity;
    --pool->pet_count;
    pool->pet_used[index] = 1;
    return (int)(pool->pet_base + index);
}

static int release_pet_number(cg_character_pool *pool, int number)
{
    size_t index;

    if (number < 0 || (size_t)number < pool->pet_base) return 0;
    index = (size_t)number - pool->pet_base;
    if (index >= pool->pet_capacity || !pool->pet_used[index]) return 0;
    pool->pet_used[index] = 0;
    if (pool->pet_objects[index] != NULL) {
        pool->pet_objects[index]->present = 0;
        pool->pet_objects[index]->owner_number = -1;
        pool->pet_objects[index]->equipment_numbered = 0;
    }
    pool->pet_available[(pool->pet_head + pool->pet_count) % pool->pet_capacity] = index;
    ++pool->pet_count;
    return 1;
}

int cg_character_pool_configure_pet_numbers(cg_character_pool *pool, size_t capacity)
{
    size_t *available;
    unsigned char *used;
    cg_character_pet_slot **detached;
    cg_character_pet_slot **objects;
    size_t i;

    if (pool == NULL || pool->pet_capacity != 0 || capacity == 0 ||
        capacity > (size_t)INT_MAX - pool->pet_base || capacity > SIZE_MAX / sizeof(*available) ||
        capacity > SIZE_MAX / sizeof(*detached)) return 0;
    for (i = 0; i < pool->capacity; ++i) {
        if (pool->entries[i].active && (pool->entries[i].pets_loaded || pool->entries[i].bank_pets != NULL)) return 0;
    }
    available = malloc(capacity * sizeof(*available));
    used = calloc(capacity, sizeof(*used));
    detached = calloc(capacity, sizeof(*detached));
    objects = calloc(capacity, sizeof(*objects));
    if (available == NULL || used == NULL || detached == NULL || objects == NULL) {
        free(available);
        free(used);
        free(detached);
        free(objects);
        return 0;
    }
    for (i = 0; i < capacity; ++i) available[i] = i;
    pool->pet_available = available;
    pool->pet_used = used;
    pool->pet_detached = detached;
    pool->pet_objects = objects;
    pool->pet_capacity = capacity;
    pool->pet_count = capacity;
    return 1;
}

size_t cg_character_pool_capacity(const cg_character_pool *pool)
{
    return pool == NULL ? 0 : pool->capacity;
}

void cg_character_pool_player_usage(const cg_character_pool *pool, size_t *used, size_t *capacity)
{
    *capacity = pool == NULL || !pool->partitioned ? 0 : pool->player_capacity;
    *used = *capacity == 0 ? 0 : *capacity - pool->count;
}

size_t cg_character_pool_pet_capacity(const cg_character_pool *pool)
{
    return pool == NULL ? 0 : pool->pet_capacity;
}

size_t cg_character_pool_pet_used(const cg_character_pool *pool)
{
    return pool == NULL ? 0 : pool->pet_capacity - pool->pet_count;
}

static cg_character_pet_slot *managed_pet(const cg_character_pool *pool, int number)
{
    size_t index;

    if (pool == NULL || number < 0 || (size_t)number < pool->pet_base) return NULL;
    index = (size_t)number - pool->pet_base;
    if (index >= pool->pet_capacity || !pool->pet_used[index] || pool->pet_objects[index] == NULL ||
        !pool->pet_objects[index]->present) return NULL;
    return pool->pet_objects[index];
}

static void publish_pet(cg_character_pool *pool, const cg_character_pet_slot *pet)
{
    size_t index;

    if (pet == NULL || !pet->present || pet->number < 0 || (size_t)pet->number < pool->pet_base) return;
    index = (size_t)pet->number - pool->pet_base;
    if (index < pool->pet_capacity && pool->pet_used[index] && pool->pet_objects[index] != NULL) {
        *pool->pet_objects[index] = *pet;
    }
}

static cg_character_pet_slot *pet_storage_slot(const cg_character_pool *pool, int owner_number, int bank, int slot)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;

    if (pool == NULL || owner_number < 0 || (size_t)owner_number >= pool->capacity ||
        slot < 0 || (bank != 0 && bank != 1)) return NULL;
    owner = pool->entries + owner_number;
    if (!owner->active) return NULL;
    if (bank) {
        if (owner->bank_pets == NULL || (size_t)slot >= owner->bank_pet_count) return NULL;
        pet = owner->bank_pets + slot;
    } else {
        if (!owner->pets_loaded || slot >= 5) return NULL;
        pet = owner->pets + slot;
    }
    return pet;
}

static int pet_slot_empty(const cg_character_pool *pool, int owner_number, int bank, int slot)
{
    const cg_character_pet_slot *reference = pet_storage_slot(pool, owner_number, bank, slot);

    return reference != NULL && !reference->present;
}

int cg_character_pool_carried_pet_free_slots(const cg_character_pool *pool, int number)
{
    int count = 0;

    for (int slot = 0; slot < 5; ++slot) {
        if (pet_slot_empty(pool, number, 0, slot)) ++count;
    }
    return count;
}

static cg_character_pet_slot *pet_reference_body(const cg_character_pool *pool, cg_character_pet_slot *reference)
{
    if (reference == NULL || !reference->present) return NULL;
    if (reference->number >= 0 && (size_t)reference->number >= pool->pet_base) {
        size_t index = (size_t)reference->number - pool->pet_base;

        if (index < pool->pet_capacity && pool->pet_objects[index] != NULL) return pool->pet_objects[index];
    }
    return reference;
}

static cg_character_pet_slot *pet_referenced_object(const cg_character_pool *pool,
                                                    int owner_number, int bank, int slot)
{
    return pet_reference_body(pool, pet_storage_slot(pool, owner_number, bank, slot));
}

cg_character_pet_slot *cg_character_pool_pet(const cg_character_pool *pool, int owner_number, int bank, int slot)
{
    cg_character_pet_slot *pet = pet_storage_slot(pool, owner_number, bank, slot);

    if (pet == NULL || !pet->present) return NULL;
    if (pet->number >= 0 && (size_t)pet->number >= pool->pet_base &&
        (size_t)pet->number - pool->pet_base < pool->pet_capacity) return managed_pet(pool, pet->number);
    return pet;
}

int cg_character_pool_pet_number(void *context, const cg_character_runtime *owner, int slot)
{
    cg_character_pool *pool = context;
    const cg_character_pet_slot *pet;

    if (owner == NULL || cg_character_pool_get(pool, owner->number) != owner) return -1;
    pet = cg_character_pool_pet(pool, owner->number, 0, slot);
    return pet == NULL ? -1 : pet->number;
}

static cg_character_pet_slot *get_pet_slot(const cg_character_pool *pool, int number)
{
    size_t i;

    if (pool == NULL || number < 0) return NULL;
    if ((size_t)number >= pool->pet_base &&
        (size_t)number - pool->pet_base < pool->pet_capacity) return managed_pet(pool, number);
    for (i = 0; i < pool->capacity; ++i) {
        cg_character_runtime *owner = pool->entries + i;
        size_t slot;

        if (!owner->active) continue;
        if (owner->pets_loaded) {
            for (slot = 0; slot < 5; ++slot) {
                cg_character_pet_slot *pet = cg_character_pool_pet(pool, owner->number, 0, (int)slot);

                if (pet != NULL && pet->number == number) return pet;
            }
        }
        for (slot = 0; slot < owner->bank_pet_count; ++slot) {
            cg_character_pet_slot *pet = cg_character_pool_pet(pool, owner->number, 1, (int)slot);

            if (pet != NULL && pet->number == number) return pet;
        }
    }
    return NULL;
}

cg_character_pet_slot *cg_character_pool_pet_by_number(cg_character_pool *pool, int number)
{
    return get_pet_slot(pool, number);
}

cg_character_runtime *cg_character_pool_pet_owner(cg_character_pool *pool, int number)
{
    const cg_character_pet_slot *pet = get_pet_slot(pool, number);

    return pet == NULL || pet->pet.fields[0] != 3 ? NULL : cg_character_pool_get(pool, pet->owner_number);
}

const cg_character_pet_slot *cg_character_pool_get_pet(const cg_character_pool *pool, int number)
{
    return get_pet_slot(pool, number);
}

static int pet_is_attached(const cg_character_pool *pool, int number)
{
    size_t i;

    for (i = 0; i < pool->capacity; ++i) {
        const cg_character_runtime *owner = pool->entries + i;
        size_t slot;

        if (!owner->active) continue;
        for (slot = 0; slot < 5; ++slot) {
            const cg_character_pet_slot *pet = cg_character_pool_pet(pool, owner->number, 0, (int)slot);

            if (pet != NULL && pet->number == number) return 1;
        }
        for (slot = 0; slot < owner->bank_pet_count; ++slot) {
            const cg_character_pet_slot *pet = cg_character_pool_pet(pool, owner->number, 1, (int)slot);

            if (pet != NULL && pet->number == number) return 1;
        }
    }
    return 0;
}

int cg_character_pool_store_pet(cg_character_pool *pool, cg_character_pet_slot *pet)
{
    cg_character_pet_slot *stored;
    size_t index;

    if (pool == NULL || pet == NULL || !pet->present || pet->pet.fields[0] != 3 ||
        pet->number < 0 || (size_t)pet->number < pool->pet_base) return 0;
    index = (size_t)pet->number - pool->pet_base;
    if (index >= pool->pet_capacity || !pool->pet_used[index] ||
        pool->pet_detached[index] != NULL || pet_is_attached(pool, pet->number)) return 0;
    stored = malloc(sizeof(*stored));
    if (stored == NULL) return 0;
    *stored = *pet;
    stored->owner_number = -1;
    pool->pet_detached[index] = stored;
    publish_pet(pool, stored);
    if (managed_pet(pool, stored->number) == pet) return 1;
    memset(pet, 0, sizeof(*pet));
    pet->number = -1;
    pet->map_object = -1;
    return 1;
}

static int attach_carried_pet(cg_character_pool *pool, int owner_number, const cg_character_pet_slot *pet)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    int slot;

    if (owner == NULL || !owner->pets_loaded || owner->state.integers[0] != 1) return -1;
    slot = cg_character_pets_add(owner->pets, &owner->state, pet);
    if (slot >= 0) {
        owner->pets[slot].owner_number = owner_number;
        publish_pet(pool, owner->pets + slot);
    }
    return slot;
}

int cg_character_pool_store_carried_pet(cg_character_pool *pool, int owner_number, int slot)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_pet_slot *pet;
    cg_character_pet_slot *stored;
    size_t index;
    int number;
    int allocated;

    if (owner == NULL || !owner->pets_loaded || owner->state.integers[0] != 1 ||
        slot < 0 || slot >= 5) return -1;
    pet = cg_character_pool_pet(pool, owner_number, 0, slot);
    if (pet == NULL || pet->pet.fields[0] != 3 || pet->number < 0 ||
        (size_t)pet->number < pool->pet_base) return -1;
    number = pet->number;
    index = (size_t)number - pool->pet_base;
    if (index >= pool->pet_capacity || !pool->pet_used[index] ||
        cg_character_pool_get_pet(pool, number) != pet) return -1;
    stored = pool->pet_detached[index];
    allocated = stored == NULL;
    if (allocated) stored = malloc(sizeof(*stored));
    if (stored == NULL) return -1;
    if (cg_character_pool_detach_pet(pool, owner_number, slot, stored) != 1) {
        if (allocated) free(stored);
        return -1;
    }
    pool->pet_detached[index] = stored;
    return number;
}

int cg_character_pool_attach_pet(cg_character_pool *pool, int owner_number, int pet_number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_pet_slot *stored;
    cg_character_pet_slot *pet;
    size_t index;
    int slot;

    if (owner == NULL || !owner->pets_loaded || owner->state.integers[0] != 1 ||
        pet_number < 0 || (size_t)pet_number < pool->pet_base) return -1;
    index = (size_t)pet_number - pool->pet_base;
    if (index >= pool->pet_capacity || !pool->pet_used[index]) return -1;
    stored = pool->pet_detached[index];
    pet = managed_pet(pool, pet_number);
    if (pet == NULL) return -1;
    slot = attach_carried_pet(pool, owner_number, pet);
    if (slot < 0) return -1;
    pool->pet_detached[index] = NULL;
    free(stored);
    return slot;
}

int cg_character_pool_pickup_pet(cg_character_pool *pool, int owner_number, int object_number,
                                    const cg_character_pet_pickup_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    const cg_map_object *object;
    const cg_character_pet_slot *candidate;
    cg_character_pet_slot *pet;
    cg_character_pet_slot pending;
    size_t index;
    int slot;
    int number;

    if (owner == NULL || !owner->pets_loaded || owner->state.integers[0] != 1 ||
        owner->work_698 != 0 || context == NULL || pool->objects == NULL) return -1;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[0] != 1 ||
        object->fields[2] != owner->state.integers[3] || object->fields[5] != owner->state.integers[4]) return -1;
    number = object->fields[1];
    candidate = cg_character_pool_get_pet(pool, number);
    if (candidate == NULL || candidate->pet.fields[0] != 3 || candidate->map_object != object_number) return -1;
    if ((uint32_t)candidate->pet.fields[70] - 1u < 3u) {
        for (slot = 0; slot < 5; ++slot) {
            if (cg_character_pool_pet_number(pool, owner, slot) == number) break;
        }
        if (slot == 5) return -1;
        pet = cg_character_pool_pet(pool, owner_number, 0, slot);
        if (!cg_character_pool_recall_pet(pool, owner_number, slot,
                                        context->object_removed, NULL, context->context)) return -1;
        if (context->pet_updated != NULL) context->pet_updated(context->context, slot, 0x1000000u);
    } else {
        if (context->recalculate == NULL ||
            cg_character_pet_pickup_allowed(&candidate->pet, &owner->state,
                    context->maximum_level_difference, context->alternate_pass, context->allow_other_named) != 1 ||
            number < 0 || (size_t)number < pool->pet_base) return -1;
        index = (size_t)number - pool->pet_base;
        if (index >= pool->pet_capacity || pool->pet_detached[index] == NULL) return -1;
        pending = *candidate;
        if (!context->alternate_pass || pending.pet.fields[56] != 0) {
            pending.pet.fields[56] = 0;
            pending.pet.fields[58] = 0;
        }
        if (!context->alternate_pass) {
            pending.mail_watch = 0;
            pending.work_988 = 0;
            pending.work_98c = 0;
        }
        slot = attach_carried_pet(pool, owner_number, &pending);
        if (slot < 0) return -1;
        free(pool->pet_detached[index]);
        pool->pet_detached[index] = NULL;
        pet = cg_character_pool_pet(pool, owner_number, 0, slot);
        pet->pet.data_flags &= ~1u;
        context->recalculate(context->context, owner, slot);
        if (context->pet_loaded != NULL) context->pet_loaded(context->context, owner, slot, !context->alternate_pass);
    }
    pet->pet.fields[55] = 0;
    if (pet->map_object >= 0) {
        object = cg_map_objects_get(pool->objects, pet->map_object);
        if (object != NULL && context->object_removed != NULL) context->object_removed(context->context, object);
        cg_map_objects_remove(pool->objects, pet->map_object);
        pet->map_object = -1;
    }
    if (context->picked != NULL) context->picked(context->context, owner, slot);
    return slot;
}

int cg_character_pool_pickup_search(cg_character_pool *pool, int owner_number, int32_t direction,
                                    const cg_character_pickup_search_context *context)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    int cell;
    int cells = direction < 0 ? 1 : 2;

    if (owner == NULL || owner->state.integers[0] != 1 || !owner->pets_loaded ||
        context == NULL || context->visit == NULL || pool->objects == NULL) return -1;
    if (direction >= 0 && direction != owner->state.integers[7]) {
        owner->state.integers[7] = (int32_t)((uint32_t)direction & 7u);
        if (context->turned != NULL) context->turned(context->context, owner);
    }
    for (cell = 0; cell < cells; ++cell) {
        unsigned facing = (uint32_t)owner->state.integers[7] & 7u;
        uint32_t x_bits = (uint32_t)owner->state.integers[5];
        uint32_t y_bits = (uint32_t)owner->state.integers[6];
        int x;
        int y;
        int pass;
        int next_cell = 0;

        if (direction >= 0 && cell == 0) {
            x_bits += (uint32_t)offsets[facing][0];
            y_bits += (uint32_t)offsets[facing][1];
        }
        x = x_bits <= INT32_MAX ? (int32_t)x_bits : -1 - (int32_t)(UINT32_MAX - x_bits);
        y = y_bits <= INT32_MAX ? (int32_t)y_bits : -1 - (int32_t)(UINT32_MAX - y_bits);
        for (pass = 0; pass < 2 && !next_cell; ++pass) {
            const cg_map_object *object = cg_map_objects_first(pool->objects,
                        (unsigned)owner->state.integers[3], owner->state.integers[4], x, y);

            while (object != NULL) {
                size_t next = object->next;
                int result = 0;

                if (pass == 0) {
                    const cg_character_pet_slot *pet = object->fields[0] == 1 ?
                                                cg_character_pool_get_pet(pool, object->fields[1]) : NULL;

                    if (pet != NULL && pet->pet.fields[0] == 3) {
                        result = context->visit(context->context, owner, object, pass);
                    }
                } else {
                    result = context->visit(context->context, owner, object, pass);
                }
                if (result == 1) return 1;
                if (result < 0) {
                    next_cell = 1;
                    break;
                }
                object = next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)next);
            }
        }
    }
    return 0;
}

int cg_character_pool_pickup_gold(cg_character_pool *pool, int owner_number, int object_number,
                                    const cg_character_gold_pickup_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    const cg_map_object *object;
    uint32_t bits;
    int32_t total;
    int32_t limit;
    int32_t remaining;
    int32_t picked;
    int32_t effect[2] = {1, 0};

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL || pool->objects == NULL) return -1;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[0] != 3 ||
        object->fields[2] != owner->state.integers[3] || object->fields[5] != owner->state.integers[4]) return -1;
    if (object->fields[1] < 0) return 0;
    effect[1] = object->fields[1];
    bits = (uint32_t)owner->state.integers[54] + (uint32_t)effect[1];
    total = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    bits = (uint32_t)context->limit_units * 10000u;
    limit = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    bits = (uint32_t)total - (uint32_t)limit;
    remaining = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    if (remaining < 1) remaining = 0;
    bits = (uint32_t)effect[1] - (uint32_t)remaining;
    picked = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    if (!cg_map_objects_set_gold(pool->objects, object_number, remaining)) return -1;
    owner->state.integers[54] = total < limit ? total : limit;
    if (context->effect != NULL) context->effect(context->context, owner, effect);
    if (context->owner_updated != NULL) context->owner_updated(context->context, 0x88000000u);
    if (remaining == 0) {
        if (context->object_removed != NULL) context->object_removed(context->context, object);
        cg_map_objects_remove(pool->objects, object_number);
    } else if (context->object_updated != NULL) {
        context->object_updated(context->context, object);
    }
    if (context->completed != NULL) context->completed(context->context, owner, picked);
    return 1;
}

int cg_character_pool_drop_gold(cg_character_pool *pool, int owner_number, int32_t amount,
                                    const cg_character_gold_drop_context *context)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    const cg_map_file *map;
    uint32_t bits;
    int32_t limit;
    int32_t current_time;
    int i;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        context->maps == NULL || pool->objects == NULL) return -1;
    if (owner->work_698 != 0) return 0;
    if (owner->state.integers[3] == 3) {
        if (context->rejected != NULL) context->rejected(context->notification_context, owner, 531);
        return 0;
    }
    if (amount > 0 && (uint32_t)owner->state.integers[54] < (uint32_t)amount) return 0;
    bits = (uint32_t)context->limit_units * 10000u;
    limit = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    current_time = context->current_time <= INT32_MAX ? (int32_t)context->current_time :
                                            -1 - (int32_t)(UINT32_MAX - context->current_time);
    map = cg_map_registry_find(context->maps, (unsigned)owner->state.integers[3], owner->state.integers[4]);
    for (i = 0; i < 9; ++i) {
        unsigned direction = ((uint32_t)owner->state.integers[7] + (unsigned)(i > 1 ? i - 1 : 0)) & 7u;
        uint32_t x_bits = (uint32_t)owner->state.integers[5] + (i == 1 ? 0u : (uint32_t)offsets[direction][0]);
        uint32_t y_bits = (uint32_t)owner->state.integers[6] + (i == 1 ? 0u : (uint32_t)offsets[direction][1]);
        int fields[12] = {0};
        const cg_map_object *object;
        int object_number = -1;
        int blocked = 0;
        int32_t effect[2] = {1, amount};

        fields[0] = 3;
        fields[1] = amount;
        fields[2] = owner->state.integers[3];
        fields[3] = x_bits <= INT32_MAX ? (int32_t)x_bits : -1 - (int32_t)(UINT32_MAX - x_bits);
        fields[4] = y_bits <= INT32_MAX ? (int32_t)y_bits : -1 - (int32_t)(UINT32_MAX - y_bits);
        fields[5] = owner->state.integers[4];
        if (amount < 1 || amount > limit || !cg_map_cell_walkable(map, context->tiles, fields[3], fields[4], -1)) continue;
        object = cg_map_objects_first(pool->objects, (unsigned)fields[2], fields[5], fields[3], fields[4]);
        while (object != NULL) {
            if (object->fields[0] == 3) {
                int32_t combined;

                bits = (uint32_t)object->fields[1] + (uint32_t)amount;
                combined = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
                if (combined > limit) blocked = 1;
                else {
                    object_number = object->number;
                    if (!cg_map_objects_set_gold(pool->objects, object_number, combined)) return -1;
                }
                break;
            }
            if (object->fields[0] == 2 && object->fields[1] > 0) {
                const cg_character_item *item;

                if (context->item == NULL && pool->item_access.items == NULL) return -1;
                item = item_by_number(pool, object->fields[1], context->item, context->context);
                if (item != NULL && ((uint32_t)item->fields[4] & 4u) == 0) {
                    blocked = 1;
                    break;
                }
            }
            object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
        }
        if (blocked) continue;
        if (object_number < 0) object_number = cg_map_objects_add(pool->objects, fields);
        if (object_number < 0) return 0;
        cg_map_objects_set_time(pool->objects, object_number, current_time);
        bits = (uint32_t)owner->state.integers[54] - (uint32_t)amount;
        owner->state.integers[54] = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
        object = cg_map_objects_get(pool->objects, object_number);
        if (context->placed != NULL) context->placed(context->notification_context, owner, object, amount);
        if (context->object_updated != NULL) context->object_updated(context->notification_context, object);
        if (context->effect != NULL) context->effect(context->notification_context, owner, effect);
        if (context->owner_updated != NULL) context->owner_updated(context->notification_context, 0x88000000u);
        if (context->completed != NULL) context->completed(context->notification_context, owner, amount);
        return 1;
    }
    if (context->rejected != NULL) context->rejected(context->notification_context, owner, 528);
    return 0;
}

static int item_drop_house_allowed(cg_character_pool *pool, int group, int floor,
                                    const cg_character_item_drop_position_context *context)
{
    const cg_map_file *map;
    int room;
    int limit;
    size_t count = 0;
    int x;
    int y;

    if (group != 3) return 1;
    if (context->rooms == NULL || (context->rooms->count != 0 && context->rooms->entries == NULL)) return -2;
    map = cg_map_registry_find(context->maps, 3, floor);
    if (map == NULL || map->house_room_id < 1) return -3;
    room = cg_house_rooms_find_index(context->rooms, map->house_room_id);
    if (room < 0) return -3;
    limit = context->rooms->entries[room].fields[9];
    if (limit <= 0) return -3;
    if (context->rooms->entries[room].fields[1] != 0 || map->house_room_id == 1) {
        if (limit > 20) limit = 20;
        for (size_t i = 0; i < pool->capacity; ++i) {
            const cg_character_runtime *owner = pool->entries + i;
            int64_t instance = context->rooms->entries[room].fields[15];

            if (!owner->active || owner->state.integers[0] != 1 ||
                owner->state.integers[258] != map->house_room_id) continue;
            if (context->rooms->entries[room].fields[1] == 0) instance += (int64_t)owner->number + 1;
            if (instance != floor) continue;
            for (int slot = 0; slot < 20 && (size_t)slot < owner->storage2_inventory_count; ++slot) {
                if (cg_character_pool_storage2_item(pool, owner->number, slot) != NULL &&
                    ++count >= (size_t)limit) return -3;
            }
        }
    }
    for (y = 0; y < map->height; ++y) {
        for (x = 0; x < map->width; ++x) {
            const cg_map_object *object = cg_map_objects_first(pool->objects, 3, floor, x, y);

            while (object != NULL) {
                if (object->fields[0] == 2 && ++count >= (size_t)limit) return -3;
                object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
            }
        }
    }
    return 1;
}

static int item_drop_position(cg_character_pool *pool, int owner_number, int item_number,
                                    const cg_character_item_drop_position_context *context, int *x, int *y,
                                    int slot, const cg_character_item_drop_context *drop, int *selected_number)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    const cg_map_file *map;
    int i;
    int allowed;

    if (owner == NULL || owner->state.integers[0] != 1 || item_number < 1 || context == NULL ||
        context->maps == NULL || pool->objects == NULL || x == NULL || y == NULL) return -2;
    allowed = item_drop_house_allowed(pool, owner->state.integers[3], owner->state.integers[4], context);
    if (allowed != 1) return allowed;
    map = cg_map_registry_find(context->maps, (unsigned)owner->state.integers[3], owner->state.integers[4]);
    for (i = 0; i < 9; ++i) {
        unsigned direction = ((uint32_t)owner->state.integers[7] + (unsigned)i) & 7u;
        uint32_t x_bits = (uint32_t)owner->state.integers[5] + (i == 8 ? 0u : (uint32_t)offsets[direction][0]);
        uint32_t y_bits = (uint32_t)owner->state.integers[6] + (i == 8 ? 0u : (uint32_t)offsets[direction][1]);
        int candidate_x = x_bits <= INT32_MAX ? (int32_t)x_bits : -1 - (int32_t)(UINT32_MAX - x_bits);
        int candidate_y = y_bits <= INT32_MAX ? (int32_t)y_bits : -1 - (int32_t)(UINT32_MAX - y_bits);
        const cg_map_object *object;
        int blocked = 0;

        if (drop != NULL) {
            if (cg_character_pool_inventory_item(pool, owner_number, 0, slot) == NULL) return -1;
            item_number = drop->number == NULL ? cg_character_pool_inventory_number(pool, owner_number, 0, slot) :
                                                drop->number(drop->context, owner, slot);
            if (item_number < 1) return -1;
        }
        if (!cg_map_cell_walkable(map, context->tiles, candidate_x, candidate_y, -1)) continue;
        object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3],
                                        owner->state.integers[4], candidate_x, candidate_y);
        while (object != NULL) {
            size_t next = object->next;

            if (object->fields[0] == 3) blocked = 1;
            else if (object->fields[0] == 2 && object->fields[1] > 0) {
                const cg_character_item *item;

                if (context->item == NULL && pool->item_access.items == NULL) return -2;
                item = item_by_number(pool, object->fields[1], context->item, context->context);
                if (item != NULL && ((uint32_t)item->fields[4] & 4u) == 0) blocked = 1;
            } else if (object->fields[0] == 1 && context->character_drop != NULL &&
                       context->character_drop(context->context, object->fields[1], item_number) == 1) {
                return -1;
            }
            if (blocked) break;
            object = next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)next);
        }
        if (!blocked) {
            if (selected_number != NULL) *selected_number = item_number;
            *x = candidate_x;
            *y = candidate_y;
            return 1;
        }
    }
    return 0;
}

int cg_character_pool_item_drop_position(cg_character_pool *pool, int owner_number, int item_number,
                                    const cg_character_item_drop_position_context *context, int *x, int *y)
{
    return item_drop_position(pool, owner_number, item_number, context, x, y, -1, NULL, NULL);
}

static int item_bury_position(cg_character_pool *pool, cg_character_runtime *owner, int number,
                                    const cg_character_item_drop_position_context *context)
{
    const cg_map_file *map;
    const cg_map_object *object;
    int allowed;

    if (context == NULL || context->maps == NULL || context->tiles == NULL || pool->objects == NULL) return -2;
    allowed = item_drop_house_allowed(pool, owner->state.integers[3], owner->state.integers[4], context);
    if (allowed != 1) return allowed;
    map = cg_map_registry_find(context->maps, (unsigned)owner->state.integers[3], owner->state.integers[4]);
    if (!cg_map_cell_walkable(map, context->tiles, owner->state.integers[5], owner->state.integers[6], -1)) return 0;
    object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3], owner->state.integers[4],
                                    owner->state.integers[5], owner->state.integers[6]);
    while (object != NULL) {
        size_t next = object->next;

        if (object->fields[0] == 2 && object->fields[1] > 0) {
            const cg_character_item *item = item_by_number(pool, object->fields[1], context->item, context->context);

            if (item != NULL && ((uint32_t)item->fields[4] & 4u) != 0) return 0;
        } else if (object->fields[0] == 1 && context->character_drop != NULL &&
                    context->character_drop(context->context, object->fields[1], number) == 1) return -1;
        object = next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)next);
    }
    return 1;
}

int cg_character_pool_bury_item(cg_character_pool *pool, int owner_number, int slot,
                                    const cg_character_item_drop_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_inventory_entry *entry;
    cg_character_inventory_entry detached;
    cg_character_item_ground_context ground;
    int number;
    int result;
    int object_number;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL || pool->item_access.items == NULL ||
        context->position == NULL || context->ground == NULL) return -1;
    if (owner->work_698 != 0) return 0;
    entry = cg_character_pool_inventory_item(pool, owner_number, 0, slot);
    if (entry == NULL) return 0;
    number = entry->number;
    if (context->on_drop != NULL) context->on_drop(context->context, owner, slot, number);
    else {
        const char *handler = entry->item.strings[10];

        if (memchr(handler, '\0', sizeof(entry->item.strings[10])) == NULL) return -1;
        if ((strcmp(handler, "ITEM_dropDice") == 0 || strcmp(handler, "IdDc") == 0) &&
            !cg_character_item_drop_dice(&entry->item, context->messages, context->random, context->random_context)) return -1;
    }
    entry = cg_item_pool_get(pool->item_access.items, number);
    if (entry == NULL) return 1;
    if (entry->item.fields[53] == 1) {
        if (context->deleting != NULL) context->deleting(context->notification_context, owner, &entry->item);
        if (cg_character_pool_detach_inventory(pool, owner_number, slot, &detached) != 1) return -1;
        if (context->detached != NULL) context->detached(context->context, owner, number, &detached, -1, 1);
        else if (!cg_item_pool_release(pool->item_access.items, number)) return -1;
        return 1;
    }
    result = item_bury_position(pool, owner, number, context->position);
    if (result == -2) return -1;
    if (result == -1) return 1;
    if (result != 1) {
        if (context->rejected != NULL) context->rejected(context->notification_context, owner, result);
        return 0;
    }
    ground = *context->ground;
    ground.object_updated = NULL;
    object_number = cg_character_pool_place_item(pool, number, (unsigned)owner->state.integers[3], owner->state.integers[4],
                                                owner->state.integers[5], owner->state.integers[6], context->current_time, &ground);
    if (object_number < 0) return 0;
    entry->item.fields[4] |= INT32_C(4);
    if (cg_character_pool_detach_inventory(pool, owner_number, slot, &detached) != 1) return -1;
    if (context->detached != NULL) context->detached(context->context, owner, number, &detached, object_number, 0);
    if (context->inventory_updated != NULL) context->inventory_updated(context->notification_context, owner, slot);
    if (context->completed != NULL) context->completed(context->notification_context, owner, slot, number, 0);
    return 1;
}

int cg_character_pool_drop_item(cg_character_pool *pool, int owner_number, int slot,
                                    const cg_character_item_drop_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_inventory_entry *entry;
    cg_character_inventory_entry detached;
    cg_character_item_ground_context ground;
    int32_t effect[2] = {0, -1};
    int number;
    int event_number;
    int object_number = -1;
    int deleted;
    int x;
    int y;
    int result;
    int recalculate;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        ((context->number == NULL || context->detached == NULL) && pool->item_access.items == NULL) ||
        context->recalculate == NULL) return -1;
    if (owner->work_698 != 0) return 0;
    entry = cg_character_pool_inventory_item(pool, owner_number, 0, slot);
    if (entry == NULL) return 0;
    if (slot == 7 && (owner->work_7f4 != 0 || owner->work_7f8 != 0)) return 0;
    if ((slot < 8 && context->unequip == NULL) ||
        (slot == 7 && owner->work_7d8 != -1 && context->dismount == NULL)) return -1;
    number = context->number == NULL ? cg_character_pool_inventory_number(pool, owner_number, 0, slot) :
                                        context->number(context->context, owner, slot);
    if (number < 1) return -1;
    if (context->on_drop == NULL) {
        const char *handler = entry->item.strings[10];

        if (memchr(handler, '\0', sizeof(entry->item.strings[10])) == NULL) return -1;
        if ((strcmp(handler, "ITEM_dropDice") == 0 || strcmp(handler, "IdDc") == 0) && context->random == NULL) return -1;
    }
    event_number = number;
    if (slot < 8) context->unequip(context->context, owner, slot);
    if (context->on_drop != NULL) context->on_drop(context->context, owner, slot, number);
    else {
        entry = cg_character_pool_inventory_item(pool, owner_number, 0, slot);
        if (entry != NULL) {
            const char *handler = entry->item.strings[10];

            if (memchr(handler, '\0', sizeof(entry->item.strings[10])) == NULL) return -1;
            if ((strcmp(handler, "ITEM_dropDice") == 0 || strcmp(handler, "IdDc") == 0) &&
                !cg_character_item_drop_dice(&entry->item, context->messages, context->random, context->random_context)) return -1;
        }
    }
    if (pool->item_access.items != NULL) entry = cg_item_pool_get(pool->item_access.items, event_number);
    else entry = cg_character_pool_inventory_item(pool, owner_number, 0, slot);
    deleted = entry != NULL && entry->item.fields[53] == 1;
    if (deleted) detached = *entry;
    if (deleted && context->deleting != NULL) {
        context->deleting(context->notification_context, owner, &entry->item);
    }
    if (!deleted) {
        entry = cg_character_pool_inventory_item(pool, owner_number, 0, slot);
        if (entry == NULL) return 0;
        detached = *entry;
        if (pool->item_access.items != NULL) number = cg_character_pool_inventory_number(pool, owner_number, 0, slot);
        if (context->position == NULL || context->ground == NULL) return -1;
        result = item_drop_position(pool, owner_number, number, context->position, &x, &y,
                                    slot, context, &number);
        if (result != 1) {
            if (result == -2) return -1;
            if (result != -1 && context->rejected != NULL) context->rejected(context->notification_context, owner, result);
            return 0;
        }
        ground = *context->ground;
        ground.object_updated = NULL;
        object_number = cg_character_pool_place_item(pool, number, (unsigned)owner->state.integers[3],
                            owner->state.integers[4], x, y, context->current_time, &ground);
        if (object_number < 0) return 0;
    }
    result = cg_character_pool_detach_inventory(pool, owner_number, slot, &detached);
    if (result < 0 || (result == 0 && pool->item_access.items == NULL)) return -1;
    if (context->detached != NULL) context->detached(context->context, owner, number, &detached, object_number, deleted);
    else if (deleted) cg_item_pool_release(pool->item_access.items, number);
    if (!deleted && context->ground->object_updated != NULL) {
        context->ground->object_updated(context->ground->notification_context, cg_map_objects_get(pool->objects, object_number));
    }
    effect[1] = object_number;
    if (context->effect != NULL) context->effect(context->notification_context, owner, effect);
    if (pool->item_access.items != NULL && cg_character_pool_inventory_number(pool, owner_number, 0, slot) > 0) {
        cg_character_inventory_entry unplaced;

        if (cg_character_pool_detach_inventory(pool, owner_number, slot, &unplaced) < 0) return -1;
    }
    recalculate = slot < 8;
    if (!recalculate && !deleted) {
        const cg_character_item *item = item_by_number(pool, event_number, context->ground->item, context->ground->context);

        recalculate = item != NULL && item->fields[63] != 0 && item->fields[16] != 0;
    }
    if (recalculate) {
        result = context->recalculate(context->context, owner);
        if (result != 0 && context->appearance_updated != NULL) context->appearance_updated(context->notification_context, owner);
        if (context->owner_updated != NULL) context->owner_updated(context->notification_context, owner);
    }
    if (slot == 7 && owner->work_7d8 != -1 && (context->dismount == NULL ||
        context->dismount(context->notification_context, owner) != 1 || owner->work_7d8 != -1)) return -1;
    if (context->inventory_updated != NULL) context->inventory_updated(context->notification_context, owner, slot);
    if (context->completed != NULL) context->completed(context->notification_context, owner, slot, number, deleted);
    return 1;
}

int cg_character_pool_place_item(cg_character_pool *pool, int item_number, unsigned group, int floor,
                                    int x, int y, uint32_t current_time,
                                    const cg_character_item_ground_context *context)
{
    int fields[12] = {0};
    int number;

    if (pool == NULL || pool->objects == NULL || context == NULL ||
        (context->object_assigned == NULL && pool->item_access.items == NULL) || item_number < 1 ||
        item_by_number(pool, item_number, context->item, context->context) == NULL) return -1;
    fields[0] = 2;
    fields[1] = item_number;
    fields[2] = group <= INT32_MAX ? (int32_t)group : -1 - (int32_t)(UINT32_MAX - group);
    fields[3] = x;
    fields[4] = y;
    fields[5] = floor;
    fields[10] = current_time <= INT32_MAX ? (int32_t)current_time :
                                            -1 - (int32_t)(UINT32_MAX - current_time);
    fields[11] = fields[10] < 0 ? -1 : 0;
    number = cg_map_objects_add(pool->objects, fields);
    if (context->object_assigned != NULL) context->object_assigned(context->context, item_number, number);
    else cg_item_pool_set_object(pool->item_access.items, item_number, number);
    if (number >= 0 && context->object_updated != NULL) {
        context->object_updated(context->notification_context, cg_map_objects_get(pool->objects, number));
    }
    return number;
}

int cg_character_pool_watch_pet(cg_character_pool *pool, int object_number, int watcher_object,
                                    int event, int32_t current_time, const cg_character_pet_watch_expiry_context *context)
{
    const cg_character_pet_watch_reaction_context *reaction;
    const cg_map_object *object;
    const cg_map_object *watcher;
    const cg_character_runtime *player;
    cg_character_pet_slot *pet;
    cg_character_login_state position = {0};
    int mail;
    int action;

    if (!cg_character_pool_expire_watched_pet(pool, object_number, watcher_object, current_time, context)) return 0;
    reaction = context->reaction;
    if (reaction == NULL) return 1;
    watcher = cg_map_objects_get(pool->objects, watcher_object);
    player = watcher == NULL || watcher->fields[0] != 1 ? NULL :
                    cg_character_pool_get(pool, watcher->fields[1]);
    if (player == NULL || player->state.integers[0] != 1) return 1;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[0] != 1) return 1;
    pet = cg_character_pool_pet_by_number(pool, object->fields[1]);
    if (pet == NULL || pet->pet.fields[0] != 3 || pet->map_object != object_number) return 1;
    memcpy(position.integers + 3, pet->pet.fields + 3, 5 * sizeof(*position.integers));
    mail = pet->pet.fields[56];
    if (mail == 2 || mail == 4) {
        if (event != 5 || !cg_character_position_in_front(&player->state, &position, 1)) return 1;
        if (reaction->random == NULL || reaction->action == NULL) return 0;
        action = reaction->random(reaction->context, 0, 1) == 0 ? 8 : 9;
        reaction->action(reaction->context, pet, action);
        pet->work_77c = 5;
        return 1;
    }
    if (mail != 0) return 1;
    if (!pet->status_valid) return 0;
    if (pet->status.loyalty < 100) {
        int direction;

        if (object->fields[2] == 3) return 1;
        if (reaction->random == NULL) return 0;
        if (reaction->random(reaction->context, 0, 30) != 1 || pet->work_850 != 0) return 1;
        if (reaction->walk == NULL) return 0;
        direction = reaction->random(reaction->context, 0, 7);
        reaction->walk(reaction->context, pet, direction);
        return 1;
    }
    if (!cg_character_position_in_front(&position, &player->state, 2) ||
        !cg_character_position_in_front(&player->state, &position, 2) ||
        strncmp(pet->pet.strings[3], player->state.cdkey, 32) != 0 ||
        (unsigned)event > 31u || ((UINT32_C(0xc0000769) >> (unsigned)event) & 1u) == 0) return 1;
    if (reaction->action == NULL) return 0;
    pet->work_850 = 1;
    reaction->action(reaction->context, pet, event);
    pet->work_77c = event;
    return 1;
}

int cg_character_pool_expire_watched_pet(cg_character_pool *pool, int object_number, int watcher_object,
                                    int32_t current_time, const cg_character_pet_watch_expiry_context *context)
{
    const cg_map_object *object;
    const cg_map_object *watcher;
    const cg_character_runtime *player;
    const cg_character_pet_slot *pet;
    uint32_t bits;
    int32_t elapsed;
    int number;

    if (pool == NULL || pool->objects == NULL || context == NULL) return 0;
    watcher = cg_map_objects_get(pool->objects, watcher_object);
    player = watcher == NULL || watcher->fields[0] != 1 ? NULL :
                    cg_character_pool_get(pool, watcher->fields[1]);
    if (player == NULL || player->state.integers[0] != 1) return 1;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[0] != 1) return 1;
    pet = cg_character_pool_pet_by_number(pool, object->fields[1]);
    if (pet == NULL || pet->pet.fields[0] != 3 || pet->map_object != object_number ||
        pet->pet.fields[3] == 3 || pet->pet.fields[70] == 3 || pet->pet.fields[56] != 0) return 1;
    bits = (uint32_t)current_time - (uint32_t)object->fields[10];
    elapsed = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    if (elapsed <= context->delete_time) return 1;
    if (context->expired == NULL || pet->number < 0 || (size_t)pet->number < pool->pet_base) return 0;
    number = pet->number;
    context->expired(context->context, pet);
    return release_pet_object(pool, number, 0);
}

int cg_character_pool_watch_gold(cg_character_pool *pool, int object_number, int32_t current_time,
                                    const cg_character_gold_watch_context *context)
{
    const cg_map_object *object;
    uint64_t timestamp;
    uint64_t bits;
    int64_t elapsed;

    if (pool == NULL || pool->objects == NULL || context == NULL) return 0;
    if (context->delete_time == 0) return 1;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[0] != 3) return 1;
    timestamp = (uint64_t)(uint32_t)object->fields[10] |
                    ((uint64_t)(uint32_t)object->fields[11] << 32);
    bits = (uint64_t)(int64_t)current_time - timestamp;
    elapsed = bits <= INT64_MAX ? (int64_t)bits : -1 - (int64_t)(UINT64_MAX - bits);
    if (elapsed <= context->delete_time) return 1;
    if (context->expired == NULL) return 0;
    context->expired(context->context, object);
    return cg_map_objects_remove(pool->objects, object_number);
}

int cg_character_pool_watch_item(cg_character_pool *pool, int object_number, int watcher_object,
                                    uint32_t current_time, const cg_character_item_watch_context *context)
{
    const cg_map_object *object;
    const cg_character_item *item;
    int number;
    int retained = 0;
    int timed;
    size_t i;

    if (pool == NULL || pool->objects == NULL || context == NULL || context->maximum_items < 0) return 0;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[0] != 2) return 1;
    number = object->fields[1];
    if (number < 1) return 1;
    item = item_by_number(pool, number, context->item, context->context);
    if (item == NULL) return 1;
    if (memchr(item->strings[6], '\0', sizeof(item->strings[6])) == NULL) return 0;
    timed = strcmp(item->strings[6], "ITEM_DeleteTimeWatched") == 0 ||
                strcmp(item->strings[6], "IDTW") == 0;
    if (timed) {
        uint32_t elapsed = current_time - (uint32_t)object->fields[10];
        size_t count = context->scan_characters < pool->capacity ? context->scan_characters : pool->capacity;

        if (object->fields[2] == 3 ||
            (object->fields[2] == 1 ? (elapsed > INT32_MAX || elapsed < 1200u) : elapsed < context->delete_time)) return 1;
        for (i = 0; i < count && !retained; ++i) {
            const cg_character_runtime *owner = cg_character_pool_get(pool, (int)i);
            int slot;

            if (owner == NULL || owner->work_784 != 1) continue;
            for (slot = 0; slot < context->maximum_items && (size_t)slot < owner->inventory_count; ++slot) {
                if (cg_character_pool_inventory_number(pool, (int)i, 0, slot) == number) {
                    retained = 1;
                    break;
                }
            }
        }
    } else if (strcmp(item->strings[6], "ITEM_DeleteByWatched") != 0 &&
                strcmp(item->strings[6], "IDBW") != 0) return 1;
    if (!retained) {
        if ((context->released == NULL && pool->item_access.items == NULL) ||
            (timed && (context->expired == NULL ||
                (item->fields[3] == 27 && object->fields[2] != -1 && context->house_key_expired == NULL)))) return 0;
        if (timed) {
            if (item->fields[3] == 27 && object->fields[2] != -1) {
                context->house_key_expired(context->context, object->fields[2], object->fields[5]);
            }
            context->expired(context->context, item, object);
        } else {
            const cg_map_object *watcher = cg_map_objects_get(pool->objects, watcher_object);
            const cg_character_runtime *owner = watcher == NULL || watcher->fields[0] != 1 ? NULL :
                                                    cg_character_pool_get(pool, watcher->fields[1]);

            if (owner != NULL && owner->state.integers[0] == 1) {
                if (context->deleted_by_watch == NULL) return 0;
                context->deleted_by_watch(context->context, item, owner);
            }
        }
        if (context->released != NULL) context->released(context->context, number);
        else if (!cg_item_pool_release(pool->item_access.items, number)) return 0;
    }
    if (pool->item_access.items != NULL && cg_item_pool_object(pool->item_access.items, number) == object_number) {
        cg_item_pool_set_object(pool->item_access.items, number, -1);
    }
    return cg_map_objects_remove(pool->objects, object_number);
}

int cg_character_pool_pickup_show_window(cg_character_pool *pool, int owner_number, cg_character_item *item,
                                            int maximum_items, int *changed)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_runtime *registered = NULL;
    const cg_character_inventory_entry *selected;
    const char *name;
    int cursor;
    int attempts;
    size_t i;

    if (owner == NULL || item == NULL || changed == NULL ||
        memchr(item->strings[3], '\0', sizeof(item->strings[3])) == NULL) return -1;
    *changed = 0;
    if (strlen(item->strings[3]) < 2) return 1;
    if (memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) == NULL) return -1;
    if (strcmp(item->strings[3], owner->state.cdkey) == 0 && item->fields[70] == owner->state.integers[49]) {
        if (memchr(item->strings[0], '\0', sizeof(item->strings[0])) == NULL) return -1;
        item->fields[1] = item->fields[72];
        memcpy(item->strings[1], item->strings[0], sizeof(item->strings[1]));
        return 1;
    }
    for (i = 0; i < pool->capacity; ++i) {
        if (pool->entries[i].active && pool->entries[i].state.integers[49] == item->fields[70]) {
            registered = pool->entries + i;
            break;
        }
    }
    if (registered == NULL || maximum_items < 9) return 0;
    if ((size_t)maximum_items > registered->inventory_count) return -1;
    cursor = item->fields[71];
    for (attempts = 8; attempts < maximum_items; ++attempts) {
        cursor = cursor == INT32_MAX ? INT32_MIN : cursor + 1;
        if (cursor >= maximum_items) cursor = 8;
        selected = cg_character_pool_inventory_item(pool, registered->number, 0, cursor);
        if (selected == NULL) continue;
        name = cg_character_item_display_name(&selected->item);
        if (name == NULL) return -1;
        item->fields[71] = cursor;
        item->fields[1] = selected->item.fields[1];
        {
            size_t length = strlen(name);

            if (length > sizeof(item->strings[1]) - 3) length = sizeof(item->strings[1]) - 3;
            memcpy(item->strings[1], "##", 2);
            memcpy(item->strings[1] + 2, name, length);
            item->strings[1][length + 2] = '\0';
        }
        *changed = 1;
        return 0;
    }
    return 0;
}

static int pickup_ground_item(cg_character_pool *pool, int owner_number, int object_number,
                                    const cg_character_item_pickup_context *context, int buried)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    const cg_map_object *object;
    cg_character_inventory_entry *item;
    cg_character_inventory_entry carried;
    int32_t effect[2] = {0, object_number};
    int number;
    int slot;
    int result;
    int open_after = 0;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL || context == NULL ||
        ((context->item == NULL || context->attached == NULL) && pool->item_access.items == NULL) ||
        context->recalculate == NULL ||
        context->maximum_items < 1 || owner->inventory == NULL) return -2;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[0] != 2 ||
        object->fields[2] != owner->state.integers[3] || object->fields[5] != owner->state.integers[4]) return -2;
    number = object->fields[1];
    if (number < 1) return 0;
    item = context->item == NULL ? cg_item_pool_get(pool->item_access.items, number) :
                                    context->item(context->context, number);
    if (item == NULL || !item->present || (((uint32_t)item->item.fields[4] & 4u) != 0) != buried) return 0;
    if (context->before != NULL) {
        result = context->before(context->context, owner, number);
        if (result < 0) return 1;
        if (result == 0) return -1;
    } else {
        const char *handler = item->item.strings[11];

        if (memchr(handler, '\0', sizeof(item->item.strings[11])) == NULL) return -2;
        if (strcmp(handler, "ITEMBOX_prepickupfunc") == 0 || strcmp(handler, "IBpp") == 0) {
            if (item->item.fields[3] == 27) return 1;
            return cg_character_pool_open_box(pool, owner_number, number, context->boxes) == 1 ? 1 : -2;
        }
        if ((strcmp(handler, "ITEM_pickupDice") == 0 || strcmp(handler, "IpDc") == 0) &&
            !cg_character_item_pickup_dice(&item->item)) return -2;
        if (strcmp(handler, "PickupShowWindow") == 0 || strcmp(handler, "PSWn") == 0) {
            int changed;

            result = cg_character_pool_pickup_show_window(pool, owner_number, &item->item, context->maximum_items, &changed);
            if (result < 0) return -2;
            if (changed && context->displayed != NULL) context->displayed(context->notification_context, object);
            if (result == 0) return 1;
        }
    }
    if (context->after == NULL) {
        const char *handler = item->item.strings[12];

        if (memchr(handler, '\0', sizeof(item->item.strings[12])) == NULL) return -2;
        open_after = strcmp(handler, "ITEMBOX_pickupfunc") == 0 || strcmp(handler, "IBpf") == 0;
        if (open_after && (context->boxes == NULL || pool->item_access.items == NULL)) return -2;
    }
    carried = *item;
    slot = cg_character_pool_add_inventory(pool, owner_number, context->maximum_items, &carried);
    if (slot == context->maximum_items) {
        if (context->full != NULL) context->full(context->notification_context, owner);
        return -1;
    }
    if (slot < 0) return 0;
    if (context->attached != NULL) context->attached(context->context, owner, slot, number);
    if (context->after != NULL) context->after(context->context, owner, slot, number);
    else if (open_after && cg_character_pool_open_box(pool, owner_number, number, context->boxes) != 1) return -2;
    if (context->inventory_updated != NULL) context->inventory_updated(context->notification_context, owner, slot);
    if (context->effect != NULL) context->effect(context->notification_context, owner, effect);
    item = context->item == NULL ? cg_item_pool_get(pool->item_access.items, number) :
                                    context->item(context->context, number);
    if (item == NULL || !item->present || (item->item.fields[63] != 0 && item->item.fields[16] != 0)) {
        context->recalculate(context->context, owner);
        if (context->owner_updated != NULL) context->owner_updated(context->notification_context, owner);
    }
    if (buried && item != NULL && item->present) item->item.fields[4] &= ~INT32_C(4);
    if (context->collected != NULL) context->collected(context->notification_context, owner, slot, number);
    object = cg_map_objects_get(pool->objects, object_number);
    if (object != NULL && object->fields[0] == 2 && object->fields[1] == number) {
        if (context->object_removed != NULL) context->object_removed(context->notification_context, object);
        cg_map_objects_remove(pool->objects, object_number);
    }
    if (context->completed != NULL) context->completed(context->notification_context, owner, slot, number);
    return 1;
}

int cg_character_pool_pickup_item(cg_character_pool *pool, int owner_number, int object_number,
                                    const cg_character_item_pickup_context *context)
{
    return pickup_ground_item(pool, owner_number, object_number, context, 0);
}

int cg_character_pool_dig_item(cg_character_pool *pool, int owner_number, int object_number,
                                    const cg_character_item_pickup_context *context)
{
    return pickup_ground_item(pool, owner_number, object_number, context, 1);
}

typedef struct {
    cg_character_pool *pool;
    const cg_character_pickup_context *base;
    int error;
} pickup_search;

static int pickup_rejected(pickup_search *search, cg_character_runtime *owner,
                            const cg_character_pet_slot *pet, cg_character_pet_pickup_rejection reason)
{
    if (search->base->rejected != NULL) search->base->rejected(search->base->notification_context, owner, pet, reason);
    return -1;
}

static int pickup_visit(void *context, cg_character_runtime *owner,
                        const cg_map_object *object, int alternate_pass)
{
    pickup_search *search = context;
    const cg_character_pet_slot *pet = object->fields[0] == 1 ?
                                    cg_character_pool_get_pet(search->pool, object->fields[1]) : NULL;
    cg_character_pet_pickup_context current;
    size_t slot;

    if (pet == NULL || pet->pet.fields[0] != 3) {
        if (object->fields[0] == 1) {
            const cg_character_runtime *character = cg_character_pool_get(search->pool, object->fields[1]);

            if (character != NULL && character->state.integers[0] == 1) return 0;
        } else if (object->fields[0] != 2 && object->fields[0] != 3) {
            return 0;
        }
        if (object->fields[0] == 2 && search->base->item != NULL) {
            int result = cg_character_pool_pickup_item(search->pool, owner->number, object->number, search->base->item);

            if (result == -2) {
                search->error = 1;
                return 1;
            }
            return result;
        }
        if (object->fields[0] == 3 && search->base->gold != NULL) {
            int result = cg_character_pool_pickup_gold(search->pool, owner->number, object->number, search->base->gold);

            if (result < 0) search->error = 1;
            return result == 0 ? -1 : 1;
        }
        if (search->base->other != NULL) return search->base->other(search->base->context, owner, object);
        search->error = 1;
        return 1;
    }
    current = *search->base->pet;
    current.alternate_pass = alternate_pass;
    current.allow_other_named = (owner->other_flags & 1u) != 0;
    if ((uint32_t)pet->pet.fields[70] - 1u < 3u) {
        for (slot = 0; slot < 5; ++slot) {
            if (cg_character_pool_pet_number(search->pool, owner, (int)slot) == pet->number) break;
        }
        if (slot == 5) return pickup_rejected(search, owner, pet, CG_PET_PICKUP_OTHER_OWNER);
    } else {
        for (slot = 0; slot < 5 && !pet_slot_empty(search->pool, owner->number, 0, (int)slot); ++slot) {}
        if (slot == 5) return pickup_rejected(search, owner, pet, CG_PET_PICKUP_FULL);
        if (alternate_pass) {
            uint32_t difference_bits = (uint32_t)pet->pet.fields[8] - (uint32_t)owner->state.integers[8];
            int32_t difference = difference_bits <= INT32_MAX ? (int32_t)difference_bits :
                                                    -1 - (int32_t)(UINT32_MAX - difference_bits);

            if (difference > 5) return pickup_rejected(search, owner, pet, CG_PET_PICKUP_LEVEL);
            if (!current.allow_other_named && pet->pet.strings[1][0] != '\0' &&
                pet->pet.strings[2][0] != '\0' && strncmp(pet->pet.strings[2], owner->state.cdkey, 32) != 0) {
                return pickup_rejected(search, owner, pet, CG_PET_PICKUP_NAMED);
            }
            if (pet->pet.fields[56] != 0 && (pet->pet.fields[56] < 6 ||
                strcmp(pet->pet.strings[3], owner->state.cdkey) != 0)) {
                return pickup_rejected(search, owner, pet, CG_PET_PICKUP_RESTRICTED);
            }
        } else if (cg_character_pet_pickup_allowed(&pet->pet, &owner->state,
                        current.maximum_level_difference, 0, current.allow_other_named) != 1) {
            return 0;
        }
    }
    if (cg_character_pool_pickup_pet(search->pool, owner->number, object->number, &current) < 0) search->error = 1;
    return 1;
}

static void pickup_turned(void *context, cg_character_runtime *owner)
{
    pickup_search *search = context;

    if (search->base->turned != NULL) search->base->turned(search->base->notification_context, owner);
}

int cg_character_pool_pickup(cg_character_pool *pool, int owner_number, int32_t direction,
                                    const cg_character_pickup_context *context)
{
    pickup_search search = {0};
    cg_character_pickup_search_context current = {0};
    int result;

    if (context == NULL || context->pet == NULL || context->pet->recalculate == NULL) return -1;
    search.pool = pool;
    search.base = context;
    current.visit = pickup_visit;
    current.turned = pickup_turned;
    current.context = &search;
    result = cg_character_pool_pickup_search(pool, owner_number, direction, &current);
    return search.error ? -1 : result;
}

static int release_pet_object(cg_character_pool *pool, int pet_number, int require_stored)
{
    cg_character_pet_slot *stored;
    cg_character_pet_slot *record;
    size_t index;

    if (pool == NULL || pet_number < 0 || (size_t)pet_number < pool->pet_base) return 0;
    index = (size_t)pet_number - pool->pet_base;
    if (index >= pool->pet_capacity || (require_stored && pool->pet_detached[index] == NULL)) return 0;
    record = pool->pet_detached[index];
    stored = managed_pet(pool, pet_number);
    if (stored == NULL) {
        pool->pet_detached[index] = NULL;
        free(record);
        return 1;
    }
    if (stored->map_object >= 0) cg_map_objects_remove(pool->objects, stored->map_object);
    pool->pet_detached[index] = NULL;
    clear_numbered_pet_equipment(pool, stored);
    release_pet_number(pool, pet_number);
    free(record);
    return 1;
}

int cg_character_pool_release_stored_pet(cg_character_pool *pool, int pet_number)
{
    return release_pet_object(pool, pet_number, 1);
}

int cg_character_pool_release_ground_pet(cg_character_pool *pool, int pet_number)
{
    const cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);

    if (pet == NULL || pet->map_object < 0 || pet->pet.fields[70] == 3 || pet->pet.fields[56] != 0 ||
        cg_character_pool_pet_owner(pool, pet_number) != NULL) return 0;
    return release_pet_object(pool, pet_number, 0);
}

int cg_character_pool_free_detached_pet(cg_character_pool *pool, cg_character_pet_slot *pet)
{
    size_t i;

    if (pool == NULL || pet == NULL || !pet->present) return 0;
    if (pet->number >= 0 && (size_t)pet->number >= pool->pet_base &&
        (size_t)pet->number - pool->pet_base < pool->pet_capacity &&
        pool->pet_detached[(size_t)pet->number - pool->pet_base] != NULL) return 0;
    for (i = 0; i < pool->capacity; ++i) {
        const cg_character_runtime *owner = pool->entries + i;
        size_t slot;

        if (!owner->active) continue;
        if (owner->pets_loaded) {
            for (slot = 0; slot < 5; ++slot) {
                const cg_character_pet_slot *current = cg_character_pool_pet(pool, owner->number, 0, (int)slot);

                if (pet == owner->pets + slot || pet == current ||
                    (pet->number >= 0 && current != NULL && pet->number == current->number)) return 0;
            }
        }
        for (slot = 0; slot < owner->bank_pet_count; ++slot) {
            const cg_character_pet_slot *current = cg_character_pool_pet(pool, owner->number, 1, (int)slot);

            if (pet == owner->bank_pets + slot || pet == current ||
                (pet->number >= 0 && current != NULL && pet->number == current->number)) return 0;
        }
    }
    if (pet->map_object >= 0) cg_map_objects_remove(pool->objects, pet->map_object);
    clear_numbered_pet_equipment(pool, pet);
    release_pet_number(pool, pet->number);
    memset(pet, 0, sizeof(*pet));
    pet->number = -1;
    pet->map_object = -1;
    return 1;
}

int cg_character_pool_create(size_t capacity, cg_map_objects *objects, cg_character_pool **out)
{
    cg_character_pool *pool;
    size_t i;

    if (out == NULL || capacity == 0 || capacity > INT_MAX ||
        capacity > SIZE_MAX / sizeof(cg_character_runtime) ||
        capacity > SIZE_MAX / sizeof(size_t)) return 0;
    pool = calloc(1, sizeof(*pool));
    if (pool == NULL) return 0;
    pool->entries = calloc(capacity, sizeof(*pool->entries));
    pool->available = malloc(capacity * sizeof(*pool->available));
    pool->profile_numbers = calloc(capacity, sizeof(*pool->profile_numbers));
    if (pool->entries == NULL || pool->available == NULL || pool->profile_numbers == NULL) {
        free(pool->entries);
        free(pool->available);
        free(pool->profile_numbers);
        free(pool);
        return 0;
    }
    pool->capacity = capacity;
    pool->player_capacity = capacity;
    pool->pet_base = capacity;
    pool->count = capacity;
    pool->objects = objects;
    for (i = 0; i < capacity; ++i) {
        pool->available[i] = i;
        pool->entries[i].number = (int)i;
        pool->entries[i].map_object = -1;
    }
    *out = pool;
    return 1;
}

int cg_character_pool_create_partitioned(size_t players, size_t pets, size_t npcs,
                                            cg_map_objects *objects, cg_character_pool **out)
{
    cg_character_pool *pool;
    size_t total;

    if (out == NULL) return 0;
    *out = NULL;
    if (players == 0 || pets == 0 || players > INT_MAX || pets > (size_t)INT_MAX - players ||
        npcs > (size_t)INT_MAX - players - pets) return 0;
    total = players + pets + npcs;
    if (!cg_character_pool_create(total, objects, &pool)) return 0;
    pool->player_capacity = players;
    pool->pet_base = players;
    pool->npc_base = players + pets;
    pool->npc_capacity = npcs;
    pool->npc_count = npcs;
    pool->count = players;
    pool->partitioned = 1;
    if (npcs != 0) {
        pool->other_reserved = calloc(npcs, sizeof(*pool->other_reserved));
        if (pool->other_reserved == NULL) {
            cg_character_pool_free(pool);
            return 0;
        }
    }
    if (!cg_character_pool_configure_pet_numbers(pool, pets)) {
        cg_character_pool_free(pool);
        return 0;
    }
    *out = pool;
    return 1;
}

size_t cg_character_pool_pet_number_base(const cg_character_pool *pool)
{
    return pool == NULL ? 0 : pool->pet_base;
}

size_t cg_character_pool_other_capacity(const cg_character_pool *pool)
{
    return pool == NULL || !pool->partitioned ? 0 : pool->npc_capacity;
}

size_t cg_character_pool_other_used(const cg_character_pool *pool)
{
    return pool == NULL || !pool->partitioned ? 0 : pool->npc_capacity - pool->npc_count;
}

size_t cg_character_pool_other_number_base(const cg_character_pool *pool)
{
    return pool == NULL || !pool->partitioned ? 0 : pool->npc_base;
}

int cg_character_pool_reserve_other(cg_character_pool *pool, int *number)
{
    size_t selected;
    size_t index;

    if (pool == NULL || number == NULL || !pool->partitioned) return -1;
    *number = -1;
    if (pool->npc_count == 0) return 0;
    selected = pool->available[pool->npc_base + pool->npc_head];
    if (selected < pool->npc_base || selected >= pool->capacity || pool->other_reserved == NULL) return -1;
    index = selected - pool->npc_base;
    if (pool->other_reserved[index] || pool->entries[selected].active) return -1;
    pool->npc_head = (pool->npc_head + 1) % pool->npc_capacity;
    --pool->npc_count;
    pool->other_reserved[index] = 1;
    *number = (int)selected;
    return 1;
}

int cg_character_pool_release_other(cg_character_pool *pool, int number)
{
    size_t index;

    if (pool == NULL || !pool->partitioned || number < 0 || (size_t)number < pool->npc_base ||
        (size_t)number >= pool->capacity || pool->other_reserved == NULL ||
        pool->npc_count >= pool->npc_capacity || pool->entries[number].active) return 0;
    index = (size_t)number - pool->npc_base;
    if (!pool->other_reserved[index]) return 0;
    pool->other_reserved[index] = 0;
    pool->available[pool->npc_base + (pool->npc_head + pool->npc_count) % pool->npc_capacity] = (size_t)number;
    ++pool->npc_count;
    return 1;
}

int cg_character_pool_bind_item_access(cg_character_pool *pool, const cg_character_item_access *access)
{
    if (pool == NULL || access == NULL || access->items == NULL || access->inventory == NULL ||
        access->pet_equipment == NULL || pool->item_access.items != NULL) return 0;
    pool->item_access = *access;
    return 1;
}

static int *runtime_inventory_numbers(void *context, const cg_character_runtime *owner, int bank)
{
    (void)context;
    return bank ? owner->bank_inventory_numbers : owner->inventory_numbers;
}

static int *runtime_pet_equipment_numbers(void *context, const cg_character_runtime *owner,
                                            int bank, int pet_slot)
{
    cg_character_pool *pool = context;
    cg_character_pet_slot *pet;

    if (owner == NULL || cg_character_pool_get(pool, owner->number) != owner) return NULL;
    pet = cg_character_pool_pet(pool, owner->number, bank, pet_slot);
    return pet != NULL && pet->equipment_numbered ? pet->equipment_numbers : NULL;
}

int cg_character_pool_bind_item_pool(cg_character_pool *pool, cg_item_pool *items)
{
    cg_character_item_access access = {0};
    size_t i;

    if (pool == NULL || items == NULL || pool->pet_capacity == 0) return 0;
    for (i = 0; i < pool->capacity; ++i) {
        const cg_character_runtime *owner = pool->entries + i;

        if (owner->active && (owner->inventory != NULL || owner->bank_inventory != NULL ||
            owner->storage2_inventory != NULL || owner->pets_loaded || owner->bank_pets != NULL)) return 0;
    }
    access.items = items;
    access.inventory = runtime_inventory_numbers;
    access.pet_equipment = runtime_pet_equipment_numbers;
    access.context = pool;
    if (!cg_character_pool_bind_item_access(pool, &access)) return 0;
    pool->item_slots_owned = 1;
    return 1;
}

cg_character_runtime *cg_character_pool_get(cg_character_pool *pool, int number)
{
    if (pool == NULL || number < 0 || (size_t)number >= pool->capacity ||
        !pool->entries[number].active) return NULL;
    return pool->entries + number;
}

int cg_character_pool_get_event(cg_character_pool *pool, int number, int current, int event)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    uint32_t word;

    if (entry == NULL || entry->state.integers[0] != 1 || (current != 0 && current != 1) ||
        event < 0 || event >= 1024) return 0;
    word = (uint32_t)entry->state.integers[(current ? 115 : 83) + event / 32];
    return (word >> ((unsigned)event & 31u)) & 1u;
}

int cg_character_pool_set_event(cg_character_pool *pool, int number, int current, int event, int value)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    uint32_t word;
    uint32_t mask;

    if (entry == NULL || entry->state.integers[0] != 1 || (current != 0 && current != 1) ||
        event < 0 || event >= 1024 || (value != 0 && value != 1)) return 0;
    mask = UINT32_C(1) << ((unsigned)event & 31u);
    word = (uint32_t)entry->state.integers[(current ? 115 : 83) + event / 32];
    word = value ? word | mask : word & ~mask;
    entry->state.integers[(current ? 115 : 83) + event / 32] =
            word <= INT32_MAX ? (int32_t)word : -1 - (int32_t)(UINT32_MAX - word);
    return 1;
}

int cg_character_pool_acquire(cg_character_pool *pool, const cg_character_bundle *bundle)
{
    cg_character_login_state state;
    cg_character_title titles[48];
    cg_character_addressbook_entry addressbook[60] = {0};
    cg_character_runtime *entry;
    size_t number;
    size_t i;

    if (pool == NULL || bundle == NULL || pool->count == 0 ||
        !cg_character_login_state_read(bundle->character, &state) ||
        !cg_character_titles_read(bundle->character, titles) ||
        (bundle->addressbook != NULL && !cg_character_addressbook_read(bundle->addressbook, addressbook))) return -1;
    number = pool->available[pool->head];
    pool->head = (pool->head + 1) % pool->player_capacity;
    --pool->count;
    entry = pool->entries + number;
    entry->active = 1;
    entry->state = state;
    memcpy(entry->titles, titles, sizeof(titles));
    memcpy(entry->addressbook, addressbook, sizeof(addressbook));
    memset(entry->profile_contacts, 0, sizeof(entry->profile_contacts));
    entry->work_69c = -1;
    entry->work_a94 = -1;
    entry->work_a9c = -1;
    entry->work_a98 = -1;
    entry->work_aa0 = -1;
    entry->work_7d8 = -1;
    entry->work_5378 = -1;
    entry->work_5380_number = -1;
    entry->work_5390 = -1;
    entry->work_5388 = -1;
    entry->work_4158 = -1;
    entry->work_77c = -1;
    entry->work_784 = 1;
    entry->display_pet = -1;
    entry->pet_frame = -1;
    for (i = 0; i < 5; ++i) entry->party_members[i] = -1;
    for (i = 0; i < 7; ++i) entry->work_5198[i] = -1;
    for (i = 0; i < 10; ++i) entry->duel_targets[i] = -1;
    for (i = 0; i < 10; ++i) entry->party_targets[i] = -1;
    for (i = 0; i < 10; ++i) entry->addressbook_targets[i] = -1;
    for (i = 0; i < 10; ++i) entry->item_targets[i] = -1;
    for (i = 0; i < sizeof(entry->active_suits) / sizeof(entry->active_suits[0]); ++i) {
        entry->active_suits[i] = -1;
    }
    entry->source = bundle;
    return (int)number;
}

static int spawn_npc_kind(cg_character_pool *pool, const cg_npc_record *definition, int kind)
{
    cg_character_runtime *entry;
    int fields[12] = {0};
    int object;
    size_t name_length = 0;
    size_t number;

    if (pool == NULL || pool->objects == NULL || kind == 0) return -1;
    if (pool->partitioned) {
        if (pool->npc_count == 0) return -1;
        number = pool->available[pool->npc_base + pool->npc_head];
    } else {
        if (pool->count == 0) return -1;
        number = pool->available[pool->head];
    }
    fields[0] = 1;
    fields[1] = (int)number;
    fields[2] = definition->fields[5];
    fields[3] = definition->fields[7];
    fields[4] = definition->fields[8];
    fields[5] = definition->fields[6];
    object = cg_map_objects_add(pool->objects, fields);
    if (object < 0) return -1;

    if (pool->partitioned) {
        pool->npc_head = (pool->npc_head + 1) % pool->npc_capacity;
        --pool->npc_count;
    } else {
        pool->head = (pool->head + 1) % pool->player_capacity;
        --pool->count;
    }
    entry = pool->entries + number;
    entry->active = 1;
    entry->map_object = object;
    entry->npc_definition = definition;
    entry->work_5378 = -1;
    entry->work_5380_number = -1;
    entry->display_pet = -1;
    entry->state.integers[0] = kind;
    entry->state.integers[1] = definition->fields[18];
    entry->state.integers[2] = definition->fields[18];
    entry->state.integers[3] = fields[2];
    entry->state.integers[4] = fields[5];
    entry->state.integers[5] = fields[3];
    entry->state.integers[6] = fields[4];
    entry->state.integers[7] = entry->state.integers[0] == 29 ?
                                definition->fields[17] & 7 : definition->fields[17];
    while (definition->name[name_length] != '\0') {
        size_t width = definition->name[name_length] >= 0x80 ? 2 : 1;

        if (name_length + width >= sizeof(entry->state.name) ||
            (width == 2 && definition->name[name_length + 1] == '\0')) break;
        name_length += width;
    }
    memcpy(entry->state.name, definition->name, name_length);
    entry->state.name[name_length] = '\0';
    return (int)number;
}

int cg_character_pool_spawn_npc(cg_character_pool *pool, const cg_npc_record *definition)
{
    int kind = cg_npc_fixed_runtime_kind(definition);

    if (kind == 40) return cg_character_pool_spawn_stand_enemy(pool, definition);
    if (kind == 41) return cg_character_pool_spawn_boss_box(pool, definition);
    if (kind == 42) return cg_character_pool_spawn_pilot(pool, definition);
    return kind == 7 || kind == 44 ? -1 : spawn_npc_kind(pool, definition, kind);
}

int cg_character_pool_spawn_stand_enemy(cg_character_pool *pool, const cg_npc_record *definition)
{
    cg_npc_stand_enemy_options options;
    cg_character_runtime *entry;
    const char *type;
    long long mode;
    int number;

    if (definition == NULL || definition->argument == NULL ||
        definition->fields[7] != definition->fields[9] ||
        definition->fields[8] != definition->fields[10]) return -1;
    type = cg_npc_type_name(definition->type);
    if (type == NULL || strcmp(type, "StandEnemy") != 0 ||
        !cg_npc_stand_enemy_parse_options((const char *)definition->argument, &options)) return -1;
    mode = strtoll((const char *)definition->argument, NULL, 10);
    number = spawn_npc_kind(pool, definition, 40);
    if (number < 0) return -1;
    entry = cg_character_pool_get(pool, number);
    entry->npc_stand_enemy = options;
    entry->work_830 = mode == 1 || mode == 3 ? 2 : 0;
    return number;
}

int cg_character_pool_spawn_boss_box(cg_character_pool *pool, const cg_npc_record *definition)
{
    cg_npc_boss_box_config config;
    cg_character_runtime *entry;
    const char *type;
    int number;

    if (definition == NULL || definition->argument == NULL ||
        definition->fields[7] != definition->fields[9] ||
        definition->fields[8] != definition->fields[10]) return -1;
    type = cg_npc_type_name(definition->type);
    if (type == NULL || strcmp(type, "BossBox") != 0 ||
        !cg_npc_boss_box_parse((const char *)definition->argument, &config)) return -1;
    number = spawn_npc_kind(pool, definition, 41);
    if (number < 0) return -1;
    entry = cg_character_pool_get(pool, number);
    entry->npc_boss_box = config;
    return number;
}

int cg_character_pool_pilot_plan(cg_character_pool *pool, int owner_number,
                                    const cg_npc_pilot_config *config, int maximum_items,
                                    cg_npc_pilot_party_plan *out)
{
    cg_npc_pilot_party_plan pending = {0};
    int any_exchange = 0;
    int all_reward = 1;
    int no_space = 0;

    if (config == NULL || out == NULL || maximum_items < 1) return 0;
    pending.count = cg_character_pool_party_members(pool, owner_number, pending.members);
    if (pending.count < 1 || pending.count > 5) return 0;
    for (int i = 0; i < pending.count; ++i) {
        cg_character_runtime *member = cg_character_pool_get(pool, pending.members[i]);
        int limit;
        int has_reward = 0;
        int exchange_in_bag = 0;
        int has_space = 0;

        if (member == NULL || member->state.integers[0] != 1) return 0;
        limit = member->state.integers[32] < maximum_items ?
                    member->state.integers[32] : maximum_items;
        if (limit < 0 || (size_t)limit > member->inventory_count) return 0;
        pending.exchange_slots[i] = -1;
        for (int physical = 0; physical < limit; ++physical) {
            const cg_character_inventory_entry *item =
                cg_character_pool_inventory_item(pool, member->number, 0, physical);

            if (item == NULL) {
                if (physical >= 8 &&
                    cg_character_pool_inventory_number(pool, member->number, 0, physical) < 0) has_space = 1;
                continue;
            }
            if (item->item.fields[0] == config->exchange_item) {
                any_exchange = 1;
                exchange_in_bag = physical >= 9;
                if (pending.exchange_slots[i] < 0) pending.exchange_slots[i] = physical;
            }
            if (item->item.fields[0] == config->reward_item) has_reward = 1;
        }
        all_reward = all_reward && has_reward;
        if (!exchange_in_bag && !has_space) no_space = 1;
    }
    pending.action = all_reward ? CG_NPC_PILOT_COMPLETE : !any_exchange ? CG_NPC_PILOT_REQUEST :
                         no_space ? CG_NPC_PILOT_NO_SPACE : CG_NPC_PILOT_EXCHANGE;
    *out = pending;
    return 1;
}

int cg_character_pool_spawn_pilot(cg_character_pool *pool, const cg_npc_record *definition)
{
    cg_npc_pilot_config config;
    cg_character_runtime *entry;
    const char *type;
    int number;

    if (definition == NULL || definition->argument == NULL ||
        definition->fields[7] != definition->fields[9] ||
        definition->fields[8] != definition->fields[10]) return -1;
    type = cg_npc_type_name(definition->type);
    if (type == NULL || strcmp(type, "Pilot") != 0 ||
        !cg_npc_pilot_parse((const char *)definition->argument, &config)) return -1;
    number = spawn_npc_kind(pool, definition, 42);
    if (number < 0) return -1;
    entry = cg_character_pool_get(pool, number);
    entry->npc_pilot = config;
    return number;
}

int cg_character_pool_spawn_mine_master(cg_character_pool *pool, const cg_npc_record *definition,
                                          uint32_t current_time)
{
    cg_npc_mine_master_config config;
    cg_character_runtime *entry;
    const char *type;
    int number;

    if (definition == NULL || definition->argument == NULL ||
        definition->fields[7] != definition->fields[9] ||
        definition->fields[8] != definition->fields[10]) return -1;
    type = cg_npc_type_name(definition->type);
    if (type == NULL || strcmp(type, "MineMaster") != 0 ||
        !cg_npc_mine_master_parse((const char *)definition->argument, &config)) return -1;
    number = spawn_npc_kind(pool, definition, 44);
    if (number < 0) return -1;
    entry = cg_character_pool_get(pool, number);
    entry->npc_mine_master = config;
    entry->npc_timer_origin[0] = current_time;
    entry->npc_timers_initialized = config.polling;
    return number;
}

int cg_character_pool_spawn_warp(cg_character_pool *pool, const cg_npc_record *definition,
                                    cg_map_registry *maps, uint32_t current_time)
{
    cg_npc_warp_config config;
    cg_character_runtime *entry;
    const char *type;
    int number;

    if (definition == NULL || maps == NULL || definition->fields[7] != definition->fields[9] ||
        definition->fields[8] != definition->fields[10]) return -1;
    type = cg_npc_type_name(definition->type);
    if (type == NULL || strcmp(type, "Warp") != 0 ||
        !cg_npc_warp_parse((const char *)definition->argument, &config) ||
        !cg_npc_warp_validate(&config, maps)) return -1;
    number = spawn_npc_kind(pool, definition, 7);
    if (number < 0) return -1;
    entry = cg_character_pool_get(pool, number);
    entry->npc_warp = config;
    entry->npc_timer_origin[0] = current_time;
    entry->npc_timers_initialized = config.fields[4] != 0 || config.fields[9] != 0;
    entry->state.integers[9] = cg_npc_warp_enabled(&config, current_time) ? 3 : 0;
    if ((uint32_t)entry->state.integers[1] - 1000u < 99000u) {
        if (cg_map_registry_set_cell(maps, (unsigned)entry->state.integers[3], entry->state.integers[4],
                entry->state.integers[5], entry->state.integers[6], -1, entry->state.integers[1]) != CG_MAP_OK) {
            cg_character_pool_release(pool, number);
            return -1;
        }
        entry->state.integers[1] = 0;
        entry->state.integers[2] = 0;
    }
    return number;
}

int cg_character_pool_uses_objects(const cg_character_pool *pool, const cg_map_objects *objects)
{
    return pool != NULL && objects != NULL && pool->objects == objects;
}

int cg_character_pool_npc_event(void *context, int number, int *kind, int *event)
{
    const cg_character_runtime *entry = cg_character_pool_get(context, number);

    if (entry == NULL || entry->npc_definition == NULL || kind == NULL || event == NULL) return 0;
    *kind = entry->state.integers[0];
    *event = *kind == 7 ? entry->state.integers[9] :
             *kind == 40 ? entry->work_830 : *kind == 46 ? 11 : 0;
    return 1;
}

int cg_character_pool_set_status(cg_character_pool *pool, int number,
                                    const cg_character_status_values *values,
                                    const cg_character_detail_values *details)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);

    if (entry == NULL || values == NULL || details == NULL) return 0;
    entry->status = *values;
    entry->details = *details;
    if (entry->state.integers[9] > entry->status.values[0]) {
        entry->state.integers[9] = entry->status.values[0];
    }
    if (entry->state.integers[10] > entry->status.values[1]) {
        entry->state.integers[10] = entry->status.values[1];
    }
    entry->status_valid = 1;
    return 1;
}

int cg_character_pool_refresh_image(cg_character_pool *pool, int number, int *changed)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    const cg_character_inventory_entry *weapon;
    int32_t image;
    int type = -1;

    if (entry == NULL || entry->state.integers[0] != 1) return 0;
    image = entry->state.integers[2];
    if (entry->work_698 != 0 && entry->work_5390 >= 0) {
        const cg_character_runtime *copied = cg_character_pool_get(pool, entry->work_5390);
        const cg_character_pet_slot *pet = cg_character_pool_get_pet(pool, entry->work_5390);

        if (copied != NULL) image = copied->state.integers[2];
        else if (pet != NULL) image = pet->pet.fields[2];
    }
    if (entry->work_7f8 != 0) image = entry->work_804;
    weapon = cg_character_pool_inventory_item(pool, number, 0, 2);
    if (weapon == NULL || weapon->item.fields[3] == -1 || weapon->item.fields[3] == 7) {
        weapon = cg_character_pool_inventory_item(pool, number, 0, 3);
    }
    if (weapon != NULL && weapon->runtime_enabled != 0 && weapon->item.fields[3] != 7) {
        type = weapon->item.fields[3];
    }
    image = cg_character_weapon_image(image, type);
    if (changed != NULL) *changed = entry->state.integers[1] != image;
    entry->state.integers[1] = image;
    return 1;
}

static int finish_status(cg_character_pool *pool, int number,
                            const cg_character_status_values *values,
                            const cg_character_detail_values *details,
                            const cg_suit_table *suits,
                            const cg_character_suit_limits *limits,
                            const cg_character_runtime *source)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_status_values pending;
    cg_character_detail_values pending_details;
    int32_t luck;

    if (entry == NULL || entry->state.integers[0] != 1 || values == NULL || details == NULL ||
        entry->active_suit_count > sizeof(entry->active_suits) / sizeof(entry->active_suits[0])) return 0;
    pending = *values;
    pending_details = *details;
    luck = entry->state.integers[16];
    if (!cg_character_status_suits(1, suits, entry->active_suits, entry->active_suit_count,
                                    limits, &pending, &pending_details, &luck)) return 0;
    if (entry->work_894 == 1) pending.values[1] /= 2;
    if (source != NULL) {
        const cg_character_item *equipment[8] = {0};
        int enabled[8] = {0};
        size_t i;

        for (i = 0; i < 8; ++i) {
            const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, source->number, 0, (int)i);

            if (item == NULL) continue;
            equipment[i] = &item->item;
            enabled[i] = item->runtime_enabled;
        }
        if (!cg_character_status_substitute_equipment(equipment, enabled, 8, limits,
                                                        &pending, &pending_details)) return 0;
    }
    if (pending.values[6] < 0) pending.values[6] = 0;
    if (!cg_character_status_injury(entry->state.integers[38], &pending, &pending_details) ||
        !cg_character_pool_set_status(pool, number, &pending, &pending_details)) return 0;
    entry->state.integers[16] = luck;
    return cg_character_pool_refresh_image(pool, number, NULL);
}

int cg_character_pool_finish_status(cg_character_pool *pool, int number,
                                    const cg_character_status_values *values,
                                    const cg_character_detail_values *details,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits)
{
    return finish_status(pool, number, values, details, suits, limits, NULL);
}

int cg_character_pool_recalculate_login(cg_character_pool *pool, int number,
                                        const cg_character_login_calculation_context *context)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_login_state state;
    const cg_character_runtime *source = NULL;
    cg_character_status_values values;
    cg_character_detail_values details;
    const cg_character_item **equipment;
    int *participating;
    int32_t elements[4];
    size_t i;
    size_t slots;
    int result;

    if (entry == NULL || context == NULL || entry->state.integers[0] != 1 ||
        entry->inventory == NULL || entry->skills == NULL) return 0;
    if (entry->work_698 != 0) {
        source = cg_character_pool_get(pool, entry->work_5390);
        if (source != NULL && source->state.integers[0] != 1) source = NULL;
    }
    entry->status_valid = 0;
    if (!cg_character_pool_prepare_equipment(pool, number, context->jobs, context->suits,
                                                context->skills, context->groups,
                                                context->extended_rank, context->context)) return 0;
    state = entry->state;
    details = entry->details;
    if (!cg_character_base_status(&state, source == NULL ? &state : &source->state,
                                    entry->level_limit, source == NULL ? entry->level_limit : source->level_limit,
                                    context->stats, &values, &details)) return 0;
    entry->work_a3c = 0;
    for (i = 8; i < entry->inventory_count; ++i) {
        const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)i);

        if (item != NULL && item->item.fields[45] == 22 && item->item.fields[47] > 0) {
            if (!cg_character_status_item_bonus(&item->item, &values, &details)) return 0;
            entry->work_a3c = 1;
            break;
        }
    }
    slots = entry->inventory_count == 0 ? 1 : entry->inventory_count;
    if (slots > SIZE_MAX / sizeof(*equipment) || slots > SIZE_MAX / sizeof(*participating)) return 0;
    equipment = calloc(slots, sizeof(*equipment));
    participating = calloc(slots, sizeof(*participating));
    if (equipment == NULL || participating == NULL) {
        free(participating);
        free(equipment);
        return 0;
    }
    for (i = 0; i < entry->inventory_count; ++i) {
        const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)i);

        if (item != NULL) {
            equipment[i] = &item->item;
            participating[i] = item->participating;
        }
    }
    result = cg_character_status_equipment(equipment, participating, entry->inventory_count,
                                            context->limits, &values, &details);
    free(participating);
    free(equipment);
    if (!result) return 0;
    memcpy(elements, values.elements, sizeof(elements));
    if (!finish_status(pool, number, &values, &details, context->suits, context->limits, source)) return 0;
    entry->state.integers[254] = state.integers[254];
    for (i = 0; i < 4; ++i) entry->state.integers[18 + i] = elements[i];
    return 1;
}

static int prepare_pet_loyalty(cg_character_pool *pool, const cg_character_pet_slot *pet,
                                const cg_character_pet_loyalty_context *configured,
                                const cg_character_runtime **owner, cg_character_pet_loyalty_context *current)
{
    size_t i;

    *current = *configured;
    current->owner_has_skill = 0;
    current->owner_techs = NULL;
    current->owner_tech_count = 0;
    *owner = cg_character_pool_get(pool, pet->owner_number);
    if (*owner == NULL || (*owner)->state.integers[0] != 1) {
        *owner = NULL;
        return 1;
    }
    if ((*owner)->skills == NULL || (*owner)->skill_techs == NULL ||
        (*owner)->skill_tech_counts == NULL || (*owner)->tech_limit == 0) return 0;
    current->level_limit = (*owner)->level_limit;
    for (i = 0; i < (*owner)->skill_count; ++i) {
        if ((*owner)->skills[i].id != 71) continue;
        current->owner_has_skill = 1;
        current->owner_techs = (*owner)->skill_techs + i * (*owner)->tech_limit;
        current->owner_tech_count = (*owner)->skill_tech_counts[i];
        break;
    }
    return 1;
}

int cg_character_pool_adjust_pet_loyalty(cg_character_pool *pool, int number, int32_t amount,
                                            const cg_character_pet_loyalty_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, number);
    const cg_character_runtime *owner;
    cg_character_pet_loyalty_context current;

    if (pet == NULL || context == NULL || !prepare_pet_loyalty(pool, pet, context, &owner, &current)) return 0;
    return cg_character_pet_adjust_loyalty(&pet->pet, owner == NULL ? NULL : &owner->state, &current, amount);
}

static int recalculate_pets(cg_character_pool *pool, int number, int pet_slot,
                                        const cg_character_stat_tables *stats,
                                        const cg_suit_table *suits,
                                        const cg_character_suit_limits *limits,
                                        const cg_character_pet_loyalty_context *loyalty,
                                        const cg_character_skill_option_context *riding_options)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_slot pending[5];
    cg_character_pet_slot *pets[5];
    cg_character_pet_loyalty_context current;
    size_t i;

    if (entry == NULL || !entry->pets_loaded || stats == NULL ||
        suits == NULL || limits == NULL || loyalty == NULL) return 0;
    for (i = 0; i < 5; ++i) {
        pets[i] = cg_character_pool_pet(pool, number, 0, (int)i);
        if (pets[i] == NULL) {
            if (pet_slot < 0 || (int)i == pet_slot) entry->pets[i].status_valid = 0;
            pending[i] = entry->pets[i];
            pending[i].present = 0;
        } else {
            if (pet_slot < 0 || (int)i == pet_slot) pets[i]->status_valid = 0;
            pending[i] = *pets[i];
        }
    }
    for (i = 0; i < 5; ++i) {
        cg_character_pet_slot *pet = pending + i;
        const cg_character_runtime *owner;

        if (!pet->present || (pet_slot >= 0 && (int)i != pet_slot)) continue;
        if (!prepare_pet_loyalty(pool, pet, loyalty, &owner, &current) ||
            (owner != NULL && !owner->status_valid)) return 0;
        read_pet_equipment_view(pool, number, 0, (int)i, pet);
        if (!cg_character_pet_recalculate(pet, stats, suits, limits, owner == NULL ? NULL : &owner->state,
                                            owner == NULL ? 0 : owner->status.charm, &current)) return 0;
    }
    for (i = 0; i < 5; ++i) {
        if (pets[i] != NULL && (pet_slot < 0 || (int)i == pet_slot)) *pets[i] = pending[i];
    }
    for (i = 0; i < 5; ++i) {
        size_t j;

        if (pets[i] == NULL || (pet_slot >= 0 && (int)i != pet_slot)) continue;
        for (j = 0; j < i; ++j) {
            if (pets[j] == pets[i] && (pet_slot < 0 || (int)j == pet_slot)) break;
        }
        if (j < i) continue;
        if (!cg_character_pool_apply_riding_stats(pool, number, (int)i, loyalty->techs, riding_options)) {
            pets[i]->status_valid = 0;
            return 0;
        }
    }
    return 1;
}

int cg_character_pool_apply_riding_stats(cg_character_pool *pool, int number, int pet_slot,
                                        const cg_tech_table *techs, const cg_character_skill_option_context *options)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;
    cg_character_skill_option_context current = {0};
    int32_t rate = 0;
    int selected = -1;
    int tech;
    int first_slot;

    if (owner == NULL || owner->state.integers[0] != 1 || !owner->pets_loaded || pet_slot < 0 || pet_slot >= 5) return 0;
    pet = cg_character_pool_pet(pool, number, 0, pet_slot);
    if (pet == NULL || pet->pet.fields[0] != 3) return 0;
    owner = cg_character_pool_get(pool, pet->owner_number);
    if (owner == NULL || owner->state.integers[0] != 1 || !owner->pets_loaded ||
        owner->work_698 == 0 || owner->work_698 == 6) return 1;
    for (first_slot = 0; first_slot < 5; ++first_slot) {
        if (cg_character_pool_pet(pool, owner->number, 0, first_slot) == pet) break;
    }
    if (first_slot == 5 || owner->work_7d8 != first_slot) return 1;
    if (!owner->status_valid || !pet->status_valid || owner->active_suit_count > 16) return 0;
    tech = cg_character_pet_riding_tech(&pet->pet);
    if (tech >= 0) {
        int index;

        if (techs == NULL) return 0;
        index = cg_tech_find_index(techs, tech);
        if (index >= 0) {
            const cg_tech_record *record = techs->entries + index;

            if (memchr(record->text[2], '\0', sizeof(record->text[2])) == NULL) return 0;
            if (strstr((const char *)record->text[2], "DD:") != NULL) {
                if (owner->active_suit_count != 0 && options == NULL) return 0;
                if (options != NULL) current = *options;
                current.active = owner->active_suits;
                current.count = owner->active_suit_count;
                if (!cg_character_riding_rate(&owner->state, record, &current, &rate, &selected)) return 0;
            }
        }
    }
    if (selected >= 0) owner->work_a94 = selected;
    return cg_character_pet_riding_stats(pet, &owner->state, &owner->status, owner->details.fields, rate);
}

int cg_character_pool_create_pet(cg_character_pool *pool, int number,
                                    const cg_character_pet_source *source,
                                    const cg_character_pet_creation_context *creation,
                                    const cg_character_stat_tables *stats,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_slot pending = {0};
    size_t slot;
    int added;

    if (entry == NULL || entry->state.integers[0] != 1 || !entry->pets_loaded ||
        stats == NULL || suits == NULL || limits == NULL) return -1;
    for (slot = 0; slot < 5 && !pet_slot_empty(pool, number, 0, (int)slot); ++slot) {}
    if (slot == 5) return -1;
    pending.map_object = -1;
    for (slot = 0; slot < 5; ++slot) pending.equipment_numbers[slot] = -1;
    pending.mail_attachment_number = -1;
    pending.equipment_numbered = pool->item_slots_owned;
    pending.number = pool->pet_capacity == 0 ? -1 : acquire_pet_number(pool);
    if (pool->pet_capacity != 0 && pending.number < 0) return -1;
    if (!cg_character_pet_create(source, creation, &pending.pet)) goto failed;
    pending.present = 1;
    if (!cg_character_pet_recalculate(&pending, stats, suits, limits, NULL, 0, NULL)) goto failed;
    added = attach_carried_pet(pool, number, &pending);
    if (added >= 0) return added;

failed:
    release_pet_number(pool, pending.number);
    return -1;
}

int cg_character_pool_player_event_visible(cg_character_pool *pool, int source_number,
                                            int recipient_number, int event)
{
    cg_character_runtime *source = cg_character_pool_get(pool, source_number);
    cg_character_runtime *recipient = cg_character_pool_get(pool, recipient_number);
    cg_character_runtime *leader;
    size_t i;

    if (source == NULL || recipient == NULL || source->state.integers[0] != 1 ||
        recipient->state.integers[0] != 1) return 0;
    if ((source == recipient && event == 1) || recipient->work_698 != 0) return 0;
    if (source->work_77c != -1 || source->work_82c != 2) return 1;
    if (recipient->work_82c != 0 && event == 1) {
        leader = recipient->work_82c == 1 ? recipient :
                    cg_character_pool_get(pool, recipient->party_members[0]);
        if (leader == NULL) return 1;
        for (i = 1; i < 5; ++i) {
            if (cg_character_pool_get(pool, leader->party_members[i]) == source) return 0;
        }
    } else if (recipient->work_82c == 1 && event == 0) {
        for (i = 1; i < 5; ++i) {
            if (recipient->party_members[i] == source->number) return 0;
        }
    }
    return 1;
}

static void remove_follow(cg_character_pool *pool, cg_character_runtime *follower)
{
    cg_character_runtime *leader = cg_character_pool_get(pool, follower->work_5380_number);

    if (leader != NULL && leader->work_5378 == follower->number) leader->work_5378 = -1;
    follower->work_5380 = 0;
    follower->work_5380_number = -1;
}

int cg_character_pool_follow(cg_character_pool *pool, int number, int target)
{
    cg_character_runtime *follower = cg_character_pool_get(pool, number);
    cg_character_runtime *leader;

    if (follower == NULL || follower->state.integers[0] != 1) return -1;
    if (follower->work_5380 != 0) {
        remove_follow(pool, follower);
        return 2;
    }
    leader = cg_character_pool_get(pool, target);
    if (leader == NULL || leader == follower || leader->state.integers[0] != 1 || leader->work_5378 >= 0) return 0;
    leader->work_5378 = number;
    follower->work_5380_number = target;
    follower->work_5380 = 1;
    return 1;
}

cg_character_runtime *cg_character_pool_party_member(cg_character_pool *pool, int number, int slot)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *leader;

    if (owner == NULL || (unsigned)slot >= 5u) return NULL;
    leader = owner->work_82c == 1 ? owner : cg_character_pool_get(pool, owner->party_members[0]);
    return leader == NULL ? NULL : cg_character_pool_get(pool, leader->party_members[slot]);
}

int cg_character_pool_party_members(cg_character_pool *pool, int number, int members[5])
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *leader = NULL;
    int count = 0;
    size_t i;

    if (owner == NULL || members == NULL) return -1;
    for (i = 0; i < 5; ++i) members[i] = -1;
    if (owner->work_82c == 1) leader = owner;
    else if (owner->work_82c == 2) leader = cg_character_pool_get(pool, owner->party_members[0]);
    if (leader == NULL) {
        members[0] = number;
        return 1;
    }
    for (i = 0; i < 5; ++i) {
        cg_character_runtime *member = cg_character_pool_get(pool, leader->party_members[i]);

        if (member != NULL) members[count++] = member->number;
    }
    return count;
}

int cg_character_pool_join_party(cg_character_pool *pool, int number, int target,
                                    const cg_character_party_join_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *leader = cg_character_pool_get(pool, target);
    int slot;
    int created;
    int i;

    if (owner == NULL || leader == NULL || context == NULL || context->leader_created == NULL ||
        context->member_updated == NULL || context->joined == NULL || context->sound == NULL ||
        context->roster_updated == NULL || context->appearance_updated == NULL) return -1;
    if (owner == leader || owner->state.integers[0] != 1 || leader->state.integers[0] != 1 ||
        owner->work_82c != 0) return 0;
    if (leader->work_82c != 0) {
        leader = cg_character_pool_get(pool, leader->party_members[0]);
        if (leader == NULL) return 0;
    }
    if (leader == owner || leader->state.integers[0] != 1 || leader->work_784 != 1) return 0;
    for (slot = 1; slot < 5 && leader->party_members[slot] >= 0; ++slot) {}
    if (slot == 5) return 0;
    created = leader->work_82c == 0;
    if (created) {
        context->leader_created(context->context, leader);
        leader->work_82c = 1;
        leader->party_members[0] = leader->number;
        if (leader->display_pet != -1) context->appearance_updated(context->context, leader);
    }
    leader->party_members[slot] = number;
    owner->work_78c[0] = '\0';
    owner->work_82c = 2;
    owner->party_members[0] = leader->number;
    if (created) context->member_updated(context->context, leader, 0);
    for (i = 0; i < 5; ++i) {
        if (cg_character_pool_get(pool, leader->party_members[i]) != NULL) {
            context->member_updated(context->context, owner, i);
        }
    }
    for (i = 0; i < 5; ++i) {
        cg_character_runtime *member = cg_character_pool_get(pool, leader->party_members[i]);

        if (member == NULL) continue;
        if (member != owner) context->member_updated(context->context, member, slot);
        context->joined(context->context, member, owner);
        context->sound(context->context, member, 0);
    }
    context->roster_updated(context->context, owner);
    if (owner->display_pet != -1) context->appearance_updated(context->context, owner);
    return 1;
}

int cg_character_pool_same_party(cg_character_pool *pool, int number, int target)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *member = cg_character_pool_get(pool, target);
    cg_character_runtime *leader;
    size_t i;

    if (owner == NULL || member == NULL) return 0;
    leader = owner->work_82c == 1 ? owner : cg_character_pool_get(pool, owner->party_members[0]);
    if (leader == NULL) return 0;
    for (i = 0; i < 5; ++i) {
        if (cg_character_pool_get(pool, leader->party_members[i]) == member) return 1;
    }
    return 0;
}

int cg_character_pool_item_target(cg_character_pool *pool, int number, int index,
                                    const cg_character_item_target_context *context, cg_character_item_target *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *target;
    cg_character_runtime *pet_owner = NULL;
    const cg_character_pet_slot *pet = NULL;
    cg_character_login_state pet_state = {0};
    const cg_character_login_state *state;
    int accepted = 0;

    if (out == NULL) return -1;
    memset(out, 0, sizeof(*out));
    if (owner == NULL || index < 0 || index >= 10) return 0;
    target = cg_character_pool_get(pool, owner->item_targets[index]);
    if (target == owner) {
        out->character = target;
        return 1;
    }
    if (target != NULL) {
        state = &target->state;
        if (state->integers[0] == 1) {
            accepted = cg_character_pool_same_party(pool, number, target->number) ||
                        (cg_character_position_in_front(&owner->state, state, 1) && target->work_698 == 0 &&
                         (target->other_flags & (1u << 6)) == 0);
        } else if (state->integers[0] == 3) {
            if (context == NULL || context->pet_owner == NULL) return -1;
            pet_owner = context->pet_owner(context->context, target);
        } else {
            uint32_t image = (uint32_t)state->integers[2];

            if (image - UINT32_C(0x18a88) > 999u && image - UINT32_C(0x1a1f8) > 999u) {
                if (context == NULL || context->npc_image_enabled == NULL) return -1;
                if (!context->npc_image_enabled(context->context, state->integers[2])) return 0;
            }
            accepted = cg_character_position_in_front(&owner->state, state, 1);
        }
    } else {
        pet = cg_character_pool_get_pet(pool, owner->item_targets[index]);
        if (pet == NULL || pet->pet.fields[0] != 3) return 0;
        memcpy(pet_state.integers, pet->pet.fields, sizeof(pet->pet.fields));
        state = &pet_state;
        pet_owner = cg_character_pool_pet_owner(pool, pet->number);
    }
    if (state->integers[0] == 3) {
        if (pet_owner != NULL && state->integers[70] != 3) {
            accepted = pet_owner == owner || cg_character_pool_same_party(pool, number, pet_owner->number) ||
                        cg_character_position_in_front(&owner->state, &pet_owner->state, 1);
        } else {
            accepted = cg_character_position_in_front(&owner->state, state, 1);
        }
    }
    if (!accepted) return 0;
    out->character = target;
    out->pet = pet;
    return 1;
}

int cg_character_pool_apply_item_effects(cg_character_pool *pool, int number,
                                        const cg_character_item_field_values *effects, int32_t actual[7])
{
    static const size_t fields[7] = {9, 10, 60, 51, 38, 0, 254};
    cg_character_runtime *target = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet = NULL;
    int32_t *integers;
    const int32_t *maximum;
    uint32_t *other_flags;
    int32_t current[7] = {0};
    size_t i;
    int result;

    if (effects == NULL || actual == NULL) return 0;
    if (target != NULL) {
        integers = target->state.integers;
        maximum = target->status.values;
        other_flags = &target->other_flags;
    } else {
        pet = get_pet_slot(pool, number);
        if (pet == NULL || pet->pet.fields[0] != 3 || (effects->mask & ((1u << 2) | (1u << 6))) != 0) return 0;
        integers = pet->pet.fields;
        maximum = pet->status.values;
        other_flags = &pet->other_flags;
    }
    for (i = 0; i < 7; ++i) {
        if (i != 5 && (pet == NULL || i != 6)) current[i] = integers[fields[i]];
    }
    result = cg_character_item_apply_field_effects(current, maximum, effects, other_flags, actual);
    if (result == 0) return 0;
    for (i = 0; i < 7; ++i) {
        if (i != 5 && (pet == NULL || i != 6)) integers[fields[i]] = current[i];
    }
    return result;
}

int cg_character_pool_select_item_target(cg_character_pool *pool, int number, int index,
                                            const cg_character_item_target_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *target;
    cg_character_runtime *pet_owner = NULL;
    const cg_character_pet_slot *pet;
    cg_character_login_state pet_state = {0};
    const cg_character_login_state *state;
    int target_number;
    size_t i;
    size_t count = 1;

    if (owner == NULL || index < 0 || index >= 10) return 0;
    target_number = owner->item_targets[index];
    target = cg_character_pool_get(pool, target_number);
    if (target != NULL) {
        state = &target->state;
        if (target != owner && state->integers[0] == 1 &&
            !cg_character_pool_same_party(pool, number, target_number) &&
            !cg_character_position_in_front(&owner->state, state, 1)) return 0;
        if (state->integers[0] == 3) {
            if (context == NULL || context->pet_owner == NULL) return -1;
            pet_owner = context->pet_owner(context->context, target);
        }
    } else {
        pet = cg_character_pool_get_pet(pool, target_number);
        if (pet == NULL || pet->pet.fields[0] != 3) return 0;
        memcpy(pet_state.integers, pet->pet.fields, sizeof(pet->pet.fields));
        state = &pet_state;
        pet_owner = cg_character_pool_pet_owner(pool, pet->number);
    }
    if (state->integers[0] == 3) {
        if (pet_owner != NULL && state->integers[70] != 3) {
            if (!cg_character_pool_same_party(pool, number, pet_owner->number) &&
                !cg_character_position_in_front(&owner->state, &pet_owner->state, 1)) return 0;
        } else if (!cg_character_position_in_front(&owner->state, state, 1)) return 0;
    }
    for (i = 0; i < 10; ++i) owner->item_targets[i] = -1;
    owner->item_targets[0] = target_number;
    if (target != NULL && state->integers[0] == 1 && target->pets_loaded) {
        for (i = 0; i < 5; ++i) {
            const cg_character_pet_slot *candidate = cg_character_pool_pet(pool, target->number, 0, (int)i);

            if (candidate != NULL && candidate->number >= 0 && candidate->pet.fields[70] != 3) {
                owner->item_targets[count++] = candidate->number;
            }
        }
    }
    return 1;
}

int cg_character_pool_build_item_targets(cg_character_pool *pool, int number, int mode, int tech_type,
                                            const cg_character_item_target_context *context,
                                            size_t *party_count, size_t *count)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *leader;
    const cg_map_object *object;
    int members[5];
    int sorted[10];
    size_t member_count = 0;
    size_t used = 1;
    size_t base;
    size_t examined = 0;
    size_t i;
    unsigned direction;
    uint32_t x_bits;
    uint32_t y_bits;
    int x;
    int y;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL ||
        party_count == NULL || count == NULL) return 0;
    *party_count = 0;
    *count = 0;
    for (i = 0; i < 10; ++i) owner->item_targets[i] = -1;
    owner->item_targets[0] = number;
    leader = owner->work_82c == 1 ? owner : owner->work_82c == 2 ?
                cg_character_pool_get(pool, owner->party_members[0]) : NULL;
    if (leader != NULL) {
        for (i = 0; i < 5; ++i) {
            cg_character_runtime *member = cg_character_pool_get(pool, leader->party_members[i]);

            if (member != NULL) members[member_count++] = member->number;
        }
    } else {
        members[member_count++] = number;
    }
    for (i = 0; i < member_count; ++i) {
        if (members[i] != number) owner->item_targets[used++] = members[i];
    }
    if (mode == 0 && tech_type == 221) {
        used = 0;
        for (i = 0; i < member_count; ++i) {
            if (members[i] != number) owner->item_targets[used++] = members[i];
        }
    }
    base = used;
    direction = (uint32_t)owner->state.integers[7] & 7u;
    x_bits = (uint32_t)owner->state.integers[5] + (uint32_t)offsets[direction][0];
    y_bits = (uint32_t)owner->state.integers[6] + (uint32_t)offsets[direction][1];
    x = x_bits <= INT32_MAX ? (int32_t)x_bits : -1 - (int32_t)(UINT32_MAX - x_bits);
    y = y_bits <= INT32_MAX ? (int32_t)y_bits : -1 - (int32_t)(UINT32_MAX - y_bits);
    object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3], owner->state.integers[4], x, y);
    while (object != NULL && examined < 20 && used < 10) {
        if (object->fields[0] == 1) {
            cg_character_runtime *target = cg_character_pool_get(pool, object->fields[1]);
            const cg_character_pet_slot *pet = target == NULL ? cg_character_pool_get_pet(pool, object->fields[1]) : NULL;
            int kind = target != NULL ? target->state.integers[0] : pet != NULL ? pet->pet.fields[0] : 0;
            int accepted = 0;

            if (mode == 0 && tech_type == 222) {
                if (kind != 0 && kind != 1) {
                    int32_t image = target != NULL ? target->state.integers[2] : pet->pet.fields[2];

                    accepted = (uint32_t)image - UINT32_C(0x18a88) <= 999u ||
                                (uint32_t)image - UINT32_C(0x1a1f8) <= 999u;
                    if (!accepted) {
                        if (context == NULL || context->npc_image_enabled == NULL) return -1;
                        accepted = context->npc_image_enabled(context->context, image);
                    }
                }
            } else if (kind == 1) {
                accepted = !cg_character_pool_same_party(pool, number, target->number) &&
                            (target->state.data_flags & (1u << 3)) != 0 && target->work_698 == 0 &&
                            (target->other_flags & (1u << 6)) == 0;
            } else if (kind == 3 && !(mode == 0 && tech_type == 221)) {
                accepted = (target != NULL ? target->state.integers[70] : pet->pet.fields[70]) != 3;
            }
            if (accepted && (target == owner || mode != 2)) owner->item_targets[used++] = object->fields[1];
        }
        ++examined;
        object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                    cg_map_objects_get(pool->objects, (int)object->next);
    }
    examined = 0;
    for (i = base; i < used; ++i) {
        cg_character_runtime *target = cg_character_pool_get(pool, owner->item_targets[i]);

        if (target != NULL && target->state.integers[0] == 1) sorted[examined++] = target->number;
    }
    for (i = base; i < used; ++i) {
        cg_character_runtime *target = cg_character_pool_get(pool, owner->item_targets[i]);

        if (target == NULL || target->state.integers[0] != 1) sorted[examined++] = owner->item_targets[i];
    }
    memcpy(owner->item_targets + base, sorted, (used - base) * sizeof(*sorted));
    *party_count = base;
    *count = used;
    return 1;
}

int cg_character_pool_pet_walk_step(const cg_character_pet_walk_step_context *context,
                                    cg_character_pet_slot *pet, int direction)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_walk_plan plan;
    cg_character_walk_origin origin;
    int result;

    if (context == NULL || context->pool == NULL || context->walk == NULL ||
        context->broadcast_walk == NULL) return -1;
    if (pet == NULL || pet->pet.fields[0] != 3 ||
        cg_character_pool_pet_by_number(context->pool, pet->number) != pet) return 1;
    direction = (int)((uint32_t)direction & 7u);
    result = cg_character_pool_prepare_pet_step(context->pool, pet->number, direction, context->walk, &plan);
    if (result == 6) {
        int32_t speed;

        if (plan.blocker_number >= 0 && context->special_block != NULL)
            context->special_block(context->context, plan.blocker_number, pet);
        pet->pet.fields[7] = direction;
        speed = context->blocked_speed == NULL ? pet->work_7e4 : context->blocked_speed(context->context, pet);
        context->broadcast_walk(context->context, pet, speed);
        return 6;
    }
    if (result != 0) return result;
    if (pet->work_698 == 0 && (context->entered == NULL || context->departed == NULL)) return -1;
    origin.group = (unsigned)pet->pet.fields[3];
    origin.floor = pet->pet.fields[4];
    origin.x = pet->pet.fields[5];
    origin.y = pet->pet.fields[6];
    origin.x_step = offsets[direction][0];
    origin.y_step = offsets[direction][1];
    if (cg_character_pool_commit_pet_step(context->pool, pet->number, &plan) != 1) return -1;
    pet->work_77c = -1;
    if (pet->work_698 == 0) context->entered(context->context, pet, &origin);
    context->broadcast_walk(context->context, pet, 100);
    if (pet->work_698 == 0 && context->departed != NULL) context->departed(context->context, pet, &origin);
    return 0;
}

int cg_character_pool_prepare_pet_step(cg_character_pool *pool, int number, int direction,
                                    const cg_character_walk_context *context, cg_character_walk_plan *out)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    const cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, number);
    cg_character_walk_plan pending = {0};
    const cg_map_file *map;
    const cg_map_object *object;
    uint32_t bits;
    size_t examined = 0;

    if (out != NULL) out->result = -1;
    if (pet == NULL || pet->pet.fields[0] != 3 || context == NULL || context->maps == NULL ||
        pool->objects == NULL || out == NULL) return -1;
    pending.direction = (uint32_t)direction & 7u;
    pending.blocker_number = -1;
    bits = (uint32_t)pet->pet.fields[5] + (uint32_t)offsets[pending.direction][0];
    pending.x = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    bits = (uint32_t)pet->pet.fields[6] + (uint32_t)offsets[pending.direction][1];
    pending.y = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    pending.result = 2;
    *out = pending;
    if (!cg_map_registry_contains(context->maps, (unsigned)pet->pet.fields[3],
                                    pet->pet.fields[4], pending.x, pending.y)) return 2;
    map = cg_map_registry_find(context->maps, (unsigned)pet->pet.fields[3], pet->pet.fields[4]);
    out->result = 6;
    if (!cg_map_step_walkable(map, context->tiles, pet->pet.fields[5],
                                pet->pet.fields[6], direction)) return 6;
    pending.result = 0;
    *out = pending;
    object = cg_map_objects_first(pool->objects, (unsigned)pet->pet.fields[3],
                                    pet->pet.fields[4], pending.x, pending.y);
    while (object != NULL && examined++ < 512) {
        if (object->fields[0] == 1 && object->fields[1] != number) {
            const cg_character_runtime *character = cg_character_pool_get(pool, object->fields[1]);
            const cg_character_pet_slot *other = cg_character_pool_pet_by_number(pool, object->fields[1]);
            int kind = character == NULL ? (other == NULL ? 0 : other->pet.fields[0]) : character->state.integers[0];
            int event = 0;

            if ((uint32_t)kind - 1u >= 3u && kind != 7) {
                if (context->character_event == NULL) {
                    out->result = -1;
                    return -1;
                }
                if (context->character_event(context->context, object->fields[1], &kind, &event) &&
                    kind == 40 && event == 2) {
                    pending.blocker_number = object->fields[1];
                    pending.blocker_kind = kind;
                    pending.blocker_event = event;
                    pending.result = 6;
                    *out = pending;
                    return 6;
                }
            }
        }
        object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                    cg_map_objects_get(pool->objects, (int)object->next);
    }
    return 0;
}

int cg_character_pool_commit_pet_step(cg_character_pool *pool, int number, const cg_character_walk_plan *plan)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, number);
    const cg_map_object *object;
    uint32_t x;
    uint32_t y;
    uint32_t steps;

    if (pet == NULL || pet->pet.fields[0] != 3 || plan == NULL || plan->result != 0 ||
        plan->direction > 7 || plan->blocker_number != -1 || pool->objects == NULL) return 0;
    x = (uint32_t)pet->pet.fields[5] + (uint32_t)offsets[plan->direction][0];
    y = (uint32_t)pet->pet.fields[6] + (uint32_t)offsets[plan->direction][1];
    if ((uint32_t)plan->x != x || (uint32_t)plan->y != y) return 0;
    object = cg_map_objects_get(pool->objects, pet->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != number ||
        object->fields[2] != pet->pet.fields[3] || object->fields[5] != pet->pet.fields[4] ||
        object->fields[3] != pet->pet.fields[5] || object->fields[4] != pet->pet.fields[6]) return 0;
    if (!cg_map_objects_move(pool->objects, pet->map_object, (unsigned)pet->pet.fields[3],
                                pet->pet.fields[4], plan->x, plan->y)) return -1;
    pet->pet.fields[5] = plan->x;
    pet->pet.fields[6] = plan->y;
    pet->pet.fields[7] = (int32_t)plan->direction;
    steps = (uint32_t)pet->pet.fields[72] + 1u;
    pet->pet.fields[72] = steps <= INT32_MAX ? (int32_t)steps : -1 - (int32_t)(UINT32_MAX - steps);
    return 1;
}

int cg_character_pool_prepare_step(cg_character_pool *pool, int number, int direction,
                                    const cg_character_walk_context *context, cg_character_walk_plan *out)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_walk_plan pending = {0};
    const cg_map_file *map;
    const cg_map_object *object;
    uint32_t x_bits;
    uint32_t y_bits;
    size_t examined = 0;

    if (out != NULL) out->result = -1;
    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        context->maps == NULL || pool->objects == NULL || out == NULL) return -1;
    pending.direction = (uint32_t)direction & 7u;
    pending.blocker_number = -1;
    x_bits = (uint32_t)owner->state.integers[5] + (uint32_t)offsets[pending.direction][0];
    y_bits = (uint32_t)owner->state.integers[6] + (uint32_t)offsets[pending.direction][1];
    pending.x = x_bits <= INT32_MAX ? (int32_t)x_bits : -1 - (int32_t)(UINT32_MAX - x_bits);
    pending.y = y_bits <= INT32_MAX ? (int32_t)y_bits : -1 - (int32_t)(UINT32_MAX - y_bits);
    pending.result = 2;
    *out = pending;
    if (!cg_map_registry_contains(context->maps, (unsigned)owner->state.integers[3],
                                    owner->state.integers[4], pending.x, pending.y)) return 2;
    if (owner->work_82c == 2) {
        out->result = 0;
        return 0;
    }
    map = cg_map_registry_find(context->maps, (unsigned)owner->state.integers[3], owner->state.integers[4]);
    out->result = 6;
    if (!cg_map_step_walkable(map, context->tiles, owner->state.integers[5],
                                owner->state.integers[6], direction)) return 6;
    pending.result = 0;
    *out = pending;
    object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3],
                                    owner->state.integers[4], pending.x, pending.y);
    while (object != NULL && examined++ < 512) {
        if (object->fields[0] == 1 && object->fields[1] != number) {
            const cg_character_runtime *character = cg_character_pool_get(pool, object->fields[1]);
            const cg_character_pet_slot *pet = cg_character_pool_get_pet(pool, object->fields[1]);
            int kind = character == NULL ? (pet == NULL ? 0 : pet->pet.fields[0]) : character->state.integers[0];
            int event = 0;

            if ((uint32_t)kind - 1u >= 3u && kind != 7) {
                if (context->character_event == NULL) {
                    out->result = -1;
                    return -1;
                }
                if (context->character_event(context->context, object->fields[1], &kind, &event) &&
                    (uint32_t)kind - 1u >= 3u && kind != 7 &&
                    (kind == 40 ? event == 2 : event == 1 || event == 2)) {
                    pending.blocker_number = object->fields[1];
                    pending.blocker_kind = kind;
                    pending.blocker_event = event;
                    pending.result = 6;
                    *out = pending;
                    return 6;
                }
            }
        }
        object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
    }
    return 0;
}

int cg_character_pool_commit_step(cg_character_pool *pool, int number, const cg_character_walk_plan *plan)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_map_object *object;
    uint32_t x_bits;
    uint32_t y_bits;
    uint32_t steps;

    if (owner == NULL || owner->state.integers[0] != 1 || plan == NULL ||
        plan->result != 0 || plan->direction > 7 || plan->blocker_number != -1 || pool->objects == NULL) return 0;
    x_bits = (uint32_t)owner->state.integers[5] + (uint32_t)offsets[plan->direction][0];
    y_bits = (uint32_t)owner->state.integers[6] + (uint32_t)offsets[plan->direction][1];
    if ((uint32_t)plan->x != x_bits || (uint32_t)plan->y != y_bits) return 0;
    object = cg_map_objects_get(pool->objects, owner->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != number ||
        object->fields[2] != owner->state.integers[3] || object->fields[5] != owner->state.integers[4] ||
        object->fields[3] != owner->state.integers[5] || object->fields[4] != owner->state.integers[6]) return 0;
    if (!cg_map_objects_move(pool->objects, owner->map_object, (unsigned)owner->state.integers[3],
                                owner->state.integers[4], plan->x, plan->y)) return -1;
    owner->state.integers[5] = plan->x;
    owner->state.integers[6] = plan->y;
    owner->state.integers[7] = (int32_t)plan->direction;
    if (owner->work_82c != 2 && owner->display_pet != -1) {
        if (owner->pet_frame != -1) owner->pet_direction = owner->pet_frame ^ 4;
        owner->pet_frame = (int32_t)plan->direction ^ 4;
    }
    steps = (uint32_t)owner->state.integers[72] + 1u;
    owner->state.integers[72] = steps <= INT32_MAX ? (int32_t)steps : -1 - (int32_t)(UINT32_MAX - steps);
    return 1;
}

int cg_character_pool_set_walk_commands(cg_character_pool *pool, int number, const char *commands)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    char pending[64];
    size_t used = 0;
    size_t length;

    if (owner == NULL || commands == NULL) return 0;
    length = strlen(commands);
    if (length < sizeof(pending)) {
        memmove(owner->work_78c, commands, length + 1);
        return 1;
    }
    while (used < length) {
        size_t width = (unsigned char)commands[used] >= 0x80 ? 2 : 1;

        if (width >= sizeof(pending) - used) break;
        memcpy(pending + used, commands + used, width);
        used += width;
    }
    pending[used] = '\0';
    memcpy(owner->work_78c, pending, used + 1);
    return 1;
}

int cg_character_pool_walk_command(cg_character_pool *pool, int number, int *direction, int *action)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    unsigned char command;

    if (owner == NULL || direction == NULL || action == NULL ||
        memchr(owner->work_78c, '\0', sizeof(owner->work_78c)) == NULL) return -1;
    command = (unsigned char)owner->work_78c[0];
    if (command == '\0') return 0;
    *direction = (int)((uint32_t)(tolower(command) - 'a') & 7u);
    *action = command < 'a' || command > 'h';
    return 1;
}

int cg_character_pool_pop_walk_command(cg_character_pool *pool, int number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const char *end;
    size_t length;

    if (owner == NULL) return 0;
    end = memchr(owner->work_78c, '\0', sizeof(owner->work_78c));
    if (end == NULL) return 0;
    length = (size_t)(end - owner->work_78c);
    if (length != 0) memmove(owner->work_78c, owner->work_78c + 1, length);
    return 1;
}

static int walk_signed_coordinate(uint32_t bits)
{
    return bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
}

static int following_axis(int target, int current)
{
    int difference = walk_signed_coordinate((uint32_t)target - (uint32_t)current);

    return difference < 0 ? 0 : (difference != 0) + 1;
}

static void party_leave_appearance(cg_character_runtime *member, const cg_character_party_leave_context *context)
{
    if (member->display_pet == -1) return;
    member->pet_frame = -1;
    member->pet_direction = member->state.integers[7];
    context->appearance_updated(context->context, member);
}

static int party_member_distance(const cg_character_runtime *first, const cg_character_runtime *second)
{
    int dx;
    int dy;
    int opposite;

    if (first->state.integers[3] != second->state.integers[3] ||
        first->state.integers[4] != second->state.integers[4]) return INT_MAX;
    dx = walk_signed_coordinate((uint32_t)first->state.integers[5] - (uint32_t)second->state.integers[5]);
    dy = walk_signed_coordinate((uint32_t)first->state.integers[6] - (uint32_t)second->state.integers[6]);
    opposite = walk_signed_coordinate(0u - (uint32_t)dx);
    if (opposite >= 0) dx = opposite;
    opposite = walk_signed_coordinate(0u - (uint32_t)dy);
    if (opposite >= 0) dy = opposite;
    return dx < dy ? dy : dx;
}

int cg_character_pool_party_candidates(cg_character_pool *pool, int number, size_t *count, int *found)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_map_object *object;
    unsigned direction;
    int x;
    int y;
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL ||
        count == NULL || found == NULL) return -1;
    *count = 0;
    *found = 0;
    if (owner->work_82c != 0 || owner->work_698 != 0) return 0;
    for (i = 0; i < 10; ++i) owner->party_targets[i] = -1;
    direction = (uint32_t)owner->state.integers[7] & 7u;
    x = walk_signed_coordinate((uint32_t)owner->state.integers[5] + (uint32_t)offsets[direction][0]);
    y = walk_signed_coordinate((uint32_t)owner->state.integers[6] + (uint32_t)offsets[direction][1]);
    object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3], owner->state.integers[4], x, y);
    while (object != NULL) {
        cg_character_runtime *candidate = object->fields[0] == 1 ?
                                                cg_character_pool_get(pool, object->fields[1]) : NULL;

        if (candidate != NULL && candidate->state.integers[0] == 1) {
            cg_character_runtime *leader = candidate;
            int nearby = 1;
            int empty;

            if (candidate->work_82c == 2) leader = cg_character_pool_get(pool, candidate->party_members[0]);
            if (leader != NULL) {
                *found = 1;
                if (candidate == leader) nearby = party_member_distance(owner, candidate) < 2;
                for (empty = 1; empty < 5 && leader->party_members[empty] >= 0; ++empty) {}
                if (nearby && leader->work_698 == 0 && (candidate->other_flags & 0x40u) == 0 &&
                    (leader->state.data_flags & 8u) != 0 && empty < 5) {
                    owner->party_targets[(*count)++] = candidate->number;
                    if (*count == 10) break;
                }
            }
        }
        object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
    }
    return 1;
}

int cg_character_pool_duel_candidates(cg_character_pool *pool, int number, size_t *count, int *found)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_map_object *object;
    cg_character_runtime *candidate;
    unsigned direction;
    int x;
    int y;
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL ||
        count == NULL || found == NULL) return -1;
    *count = 0;
    *found = 0;
    if (owner->work_82c == 2) return 0;
    owner->work_78c[0] = '\0';
    for (i = 0; i < 10; ++i) owner->duel_targets[i] = -1;
    direction = (uint32_t)owner->state.integers[7] & 7u;
    x = walk_signed_coordinate((uint32_t)owner->state.integers[5] + (uint32_t)offsets[direction][0]);
    y = walk_signed_coordinate((uint32_t)owner->state.integers[6] + (uint32_t)offsets[direction][1]);
    object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3], owner->state.integers[4], x, y);
    while (object != NULL) {
        candidate = object->fields[0] == 1 ? cg_character_pool_get(pool, object->fields[1]) : NULL;
        if (candidate != NULL && candidate->state.integers[0] == 1) {
            *found = 1;
            if (candidate->work_698 == 0 && (candidate->other_flags & UINT32_C(0x40)) == 0 &&
                (candidate->state.data_flags & UINT32_C(0x10)) != 0 && candidate->work_82c != 2) {
                owner->duel_targets[(*count)++] = candidate->number;
                if (*count == 10) break;
            }
        }
        object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
    }
    return 1;
}

int cg_character_pool_duel_selection(cg_character_pool *pool, int number, int index, int *target)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *candidate;

    if (owner == NULL || target == NULL) return -1;
    if ((uint32_t)index - 1u >= 10u || owner->work_82c == 2) return 0;
    candidate = cg_character_pool_get(pool, owner->duel_targets[index - 1]);
    if (candidate == NULL || candidate->work_698 != 0 ||
        (candidate->state.data_flags & UINT32_C(0x10)) == 0 || party_member_distance(owner, candidate) > 1) return 0;
    if (candidate->work_82c == 2) candidate = cg_character_pool_get(pool, candidate->party_members[0]);
    if (candidate == NULL || candidate->state.integers[0] != 1) return 0;
    *target = candidate->number;
    return 1;
}

int cg_character_pool_party_selection(cg_character_pool *pool, int number, int index, int *target)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *leader;
    int slot;

    if (owner == NULL || target == NULL) return -1;
    if ((uint32_t)index - 1u >= 10u || owner->work_82c != 0) return 0;
    leader = cg_character_pool_get(pool, owner->party_targets[index - 1]);
    if (leader == NULL) return 0;
    if (leader->work_82c != 0) leader = cg_character_pool_get(pool, leader->party_members[0]);
    if (leader == NULL || party_member_distance(owner, leader) >= 2 || leader->work_698 != 0 ||
        (leader->state.data_flags & 8u) == 0) return 0;
    for (slot = 1; slot < 5 && leader->party_members[slot] >= 0; ++slot) {}
    if (slot == 5) return 0;
    *target = leader->number;
    return 1;
}

int cg_character_pool_can_hear(cg_character_pool *pool, int number, int target, int force)
{
    const cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_runtime *recipient = cg_character_pool_get(pool, target);
    int owner_idle;
    int recipient_idle;

    if (owner == NULL || recipient == NULL) return 0;
    owner_idle = owner->work_698 == 0 && (owner->other_flags & 0x20u) == 0;
    if (recipient->state.integers[0] != 1) return owner_idle;
    if (force) return 1;
    recipient_idle = recipient->work_698 == 0 && (recipient->other_flags & 0x20u) == 0;
    if (owner->work_82c != 0 && (owner->state.data_flags & 0x20u) != 0) {
        if (owner->party_members[0] == recipient->party_members[0]) return 1;
        return recipient->state.integers[1] == 0;
    }
    if (owner_idle) return recipient_idle;
    if ((owner->work_82c != 0 || !recipient_idle) && owner->work_69c == recipient->work_69c) return 1;
    return recipient->state.integers[1] == 0;
}

int cg_character_pool_leave_party(cg_character_pool *pool, int number, int notify,
                                    const cg_character_party_leave_context *context)
{
    static const int directions[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}};
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *leader;
    int slot;
    int i;

    if (owner == NULL || context == NULL || context->left == NULL || context->leader_removed == NULL ||
        context->member_updated == NULL || context->message == NULL || context->sound == NULL ||
        context->appearance_updated == NULL || context->step == NULL) return -1;
    if (owner->state.integers[0] != 1) return 0;
    if (owner->work_82c == 1) {
        for (i = 0; i < 5; ++i) {
            cg_character_runtime *member = cg_character_pool_get(pool, owner->party_members[i]);

            if (member != NULL) {
                member->party_members[0] = -1;
                member->work_82c = 0;
                context->left(context->context, member);
                if (notify) {
                    context->message(context->context, member, 502, NULL);
                    context->sound(context->context, member, 1);
                }
                party_leave_appearance(member, context);
            }
            owner->party_members[i] = -1;
        }
        context->leader_removed(context->context, owner);
    } else if (owner->work_82c == 2) {
        owner->work_82c = 0;
        leader = cg_character_pool_get(pool, owner->party_members[0]);
        if (leader == NULL) return 0;
        owner->party_members[0] = -1;
        for (slot = 0; slot < 5 && leader->party_members[slot] != number; ++slot) {}
        if (slot == 5) return -1;
        leader->party_members[slot] = -1;
        if (notify) {
            context->message(context->context, owner, 504, NULL);
            context->sound(context->context, owner, 1);
        }
        context->member_updated(context->context, owner, slot);
        context->left(context->context, owner);
        for (i = 0; i < 5; ++i) {
            cg_character_runtime *member = cg_character_pool_get(pool, leader->party_members[i]);

            if (member == NULL) continue;
            if (notify) {
                context->message(context->context, member, 503, owner->state.name);
                context->sound(context->context, member, 1);
            }
            context->member_updated(context->context, member, slot);
        }
        for (i = 1; i < 5 && cg_character_pool_get(pool, leader->party_members[i]) == NULL; ++i) {}
        if (i == 5) {
            leader->work_82c = 0;
            context->leader_removed(context->context, leader);
            if (leader->work_82c == 0) party_leave_appearance(leader, context);
        } else {
            cg_character_runtime *previous = leader;
            int x = owner->state.integers[5];
            int y = owner->state.integers[6];

            for (i = 1; i < 5; ++i) {
                cg_character_runtime *member = cg_character_pool_get(pool, leader->party_members[i]);

                if (member == NULL) continue;
                if (party_member_distance(member, previous) > 1) {
                    int old_x = member->state.integers[5];
                    int old_y = member->state.integers[6];
                    int direction = directions[following_axis(y, old_y)][following_axis(x, old_x)];

                    if (direction != -1) context->step(context->context, member, direction);
                    x = old_x;
                    y = old_y;
                }
                previous = member;
            }
        }
    }
    if (owner->work_82c == 0) party_leave_appearance(owner, context);
    return 1;
}

static int perform_walk_step(const cg_character_walk_queue_context *context,
                                cg_character_runtime *owner, int direction, int action)
{
    return context->step != NULL ? context->step(context->context, owner, direction, action) :
                cg_character_pool_walk_step(context->player_step, owner, direction, action);
}

static void follow_walk_party(cg_character_pool *pool, cg_character_runtime *owner,
                                const cg_character_walk_queue_context *context,
                                int *x, int *y, int clear_missing)
{
    static const int directions[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}};
    size_t i;

    if (owner->work_82c != 1) return;
    for (i = 1; i < 5; ++i) {
        cg_character_runtime *member = cg_character_pool_get(pool, owner->party_members[i]);
        int member_x;
        int member_y;
        int direction;

        if (member == NULL) {
            if (clear_missing) owner->party_members[i] = -1;
            continue;
        }
        member_x = member->state.integers[5];
        member_y = member->state.integers[6];
        direction = directions[following_axis(*y, member_y)][following_axis(*x, member_x)];
        if (direction != -1) perform_walk_step(context, member, direction, 0);
        *x = member_x;
        *y = member_y;
    }
}

int cg_character_pool_follow_linked_walk(cg_character_pool *pool, int number, int x, int y,
                                            const cg_character_walk_queue_context *context)
{
    static const int directions[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}};
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *linked;
    int64_t dx;
    int64_t dy;
    int direction;
    int32_t destination[4];

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        (context->step == NULL && context->player_step == NULL) ||
        (context->step == NULL && context->player_step->pool != pool)) return 0;
    linked = cg_character_pool_get(pool, owner->work_5378);
    if (linked == NULL) return 1;
    dx = (int64_t)x - linked->state.integers[5];
    dy = (int64_t)y - linked->state.integers[6];
    if (owner->state.integers[3] == linked->state.integers[3] &&
        owner->state.integers[4] == linked->state.integers[4] && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) {
        direction = directions[following_axis(y, linked->state.integers[6])][following_axis(x, linked->state.integers[5])];
        if (direction != -1) {
            if (context->correct_position == NULL) return 0;
            perform_walk_step(context, linked, direction, 0);
            context->correct_position(context->context, linked);
        }
    } else {
        if (context->linked_warp == NULL) return 0;
        memcpy(destination, owner->state.integers + 3, sizeof(destination));
        context->linked_warp(context->linked_warp_context == NULL ? context->context : context->linked_warp_context,
                                linked, destination);
    }
    return 1;
}

int cg_character_pool_execute_walk(cg_character_pool *pool, int number,
                                    const cg_character_walk_queue_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    unsigned char command;
    int old_x;
    int old_y;
    int direction;
    int action;
    int result;
    int followed = 1;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        (context->step == NULL && context->player_step == NULL) ||
        (context->step == NULL && context->player_step->pool != pool) ||
        memchr(owner->work_78c, '\0', sizeof(owner->work_78c)) == NULL) return 0;
    command = (unsigned char)owner->work_78c[0];
    direction = (int)((uint32_t)(tolower(command) - 'a') & 7u);
    action = command < 'a' || command > 'h';
    old_x = owner->state.integers[5];
    old_y = owner->state.integers[6];
    result = perform_walk_step(context, owner, direction, action);
    if (!action && result == 0 && owner->state.integers[0] == 1) {
        follow_walk_party(pool, owner, context, &old_x, &old_y, 1);
        if (context->linked_follow != NULL) context->linked_follow(context->context, owner, old_x, old_y);
        else followed = cg_character_pool_follow_linked_walk(pool, number, old_x, old_y, context);
    }
    if (!cg_character_pool_pop_walk_command(pool, number)) return 0;
    owner->work_768[0] = context->current_time[0];
    owner->work_768[1] = context->current_time[1];
    return followed;
}

int cg_character_pool_walk_due(cg_character_pool *pool, int number, const int32_t current_time[2])
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    uint32_t elapsed_bits;
    int elapsed;
    float factor;
    float duration;

    if (owner == NULL || owner->state.integers[0] != 1 || current_time == NULL ||
        memchr(owner->work_78c, '\0', sizeof(owner->work_78c)) == NULL) return -1;
    if (owner->work_784 != 1 || owner->work_78c[0] == '\0') return 0;
    elapsed_bits = ((uint32_t)current_time[0] - (uint32_t)owner->work_768[0]) * UINT32_C(1000000) +
                    (uint32_t)current_time[1] - (uint32_t)owner->work_768[1];
    elapsed = walk_signed_coordinate(elapsed_bits);
    if (owner->details.fields[12] == 0) return owner->state.integers[39] < 0;
    factor = 100000.0f / (float)owner->details.fields[12];
    duration = (float)owner->state.integers[39] * factor;
    return duration <= (float)elapsed;
}

static int character_handler_due(int32_t interval, const int32_t previous[2], const int32_t current[2])
{
    uint32_t elapsed = ((uint32_t)current[0] - (uint32_t)previous[0]) * UINT32_C(1000000) +
                        (uint32_t)current[1] - (uint32_t)previous[1];

    return interval > 0 && (int64_t)interval * 1000 <= (int64_t)elapsed;
}

static void tick_character_handlers(cg_character_runtime *owner, const int32_t current_time[2],
                                    const cg_character_tick_context *context)
{
    if (context->ordinary != NULL &&
        character_handler_due(owner->state.integers[40], owner->work_770, current_time)) {
        context->ordinary(context->context, owner);
        if (owner->active == 1) {
            owner->work_770[0] = current_time[0];
            owner->work_770[1] = current_time[1];
        }
    }
}

int cg_character_pool_tick_handlers(cg_character_pool *pool, int number, const int32_t current_time[2],
                                    const cg_character_tick_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL || current_time == NULL || context == NULL) return 0;
    tick_character_handlers(owner, current_time, context);
    return 1;
}

int cg_character_pool_tick_walk(cg_character_pool *pool, const cg_character_walk_queue_context *context)
{
    size_t i;

    if (pool == NULL || context == NULL || (context->step == NULL && context->player_step == NULL) ||
        (context->step == NULL && context->player_step->pool != pool)) return 0;
    for (i = 0; i < pool->capacity; ++i) {
        cg_character_runtime *owner = pool->entries + i;
        int due;

        if (!owner->active || owner->state.integers[0] != 1 || owner->work_784 != 1) continue;
        if (context->item_expiry != NULL &&
            !cg_character_pool_expire_inventory(pool, (int)i, context->maximum_items,
                                                context->current_time[0], context->item_expiry)) return 0;
        due = cg_character_pool_walk_due(pool, (int)i, context->current_time);
        if (due < 0 || (due && !cg_character_pool_execute_walk(pool, (int)i, context))) return 0;
        if (context->handlers != NULL) tick_character_handlers(owner, context->current_time, context->handlers);
        if (context->periodic_item != NULL && owner->active && owner->state.integers[0] == 1 &&
            !cg_character_pool_tick_periodic_item(pool, (int)i, context->maximum_items,
                                                    context->current_time[0], context->periodic_item)) return 0;
    }
    return 1;
}

int cg_character_pool_verify_walk(cg_character_pool *pool, int number, int32_t x, int32_t y,
                                    const cg_character_walk_queue_context *context)
{
    static const int directions[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}};
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_map_registry *maps;
    int old_x;
    int old_y;
    int follow_x;
    int follow_y;
    int direction;
    int64_t dx;
    int64_t dy;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL) return 0;
    old_x = owner->state.integers[5];
    old_y = owner->state.integers[6];
    if ((old_x == x && old_y == y) || owner->work_82c == 2 || (owner->other_flags & 0x10u) != 0) return 1;
    if ((context->step == NULL && context->player_step == NULL) ||
        (context->step == NULL && context->player_step->pool != pool)) return 0;
    maps = context->maps;
    if (maps == NULL && context->player_step != NULL && context->player_step->walk != NULL) {
        maps = context->player_step->walk->maps;
    }
    if (maps == NULL) return 0;
    if (!cg_map_registry_contains(maps, (unsigned)owner->state.integers[3], owner->state.integers[4], x, y)) return 1;
    dx = (int64_t)x - old_x;
    dy = (int64_t)y - old_y;
    if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) {
        direction = directions[following_axis(y, old_y)][following_axis(x, old_x)];
        if (direction != -1) perform_walk_step(context, owner, direction, 0);
        follow_x = old_x;
        follow_y = old_y;
        follow_walk_party(pool, owner, context, &follow_x, &follow_y, 0);
        if (context->linked_position != NULL) context->linked_position(context->context, owner, old_x, old_y);
        return 1;
    }
    if (context->correct_position == NULL) return 0;
    context->correct_position(context->context, owner);
    owner->work_78c[0] = '\0';
    return 1;
}

int cg_character_pool_receive_walk(cg_character_pool *pool, int number, int32_t x, int32_t y,
                                    const char *commands, int projected,
                                    const cg_character_walk_queue_context *context)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    size_t i;
    int old_x;
    int old_y;
    int target_x;
    int target_y;

    if (owner == NULL || owner->state.integers[0] != 1 || commands == NULL || context == NULL ||
        (context->step == NULL && context->player_step == NULL) ||
        (context->step == NULL && context->player_step->pool != pool) ||
        (projected && context->projected == NULL)) return 0;
    if (!cg_character_pool_set_walk_commands(pool, number, commands)) return 0;
    owner->work_768[0] = context->current_time[0];
    owner->work_768[1] = context->current_time[1];
    if (context->verify_position != NULL) context->verify_position(context->context, owner, x, y);
    else if (!cg_character_pool_verify_walk(pool, number, x, y, context)) return 0;
    if (projected) {
        if (memchr(owner->work_78c, '\0', sizeof(owner->work_78c)) == NULL) return 0;
        old_x = owner->state.integers[5];
        old_y = owner->state.integers[6];
        target_x = old_x;
        target_y = old_y;
        for (i = 0; owner->work_78c[i] != '\0'; ++i) {
            unsigned char command = (unsigned char)owner->work_78c[i];

            if (command >= 'a' && command <= 'h') {
                unsigned direction = command - 'a';

                target_x = walk_signed_coordinate((uint32_t)target_x + (uint32_t)offsets[direction][0]);
                target_y = walk_signed_coordinate((uint32_t)target_y + (uint32_t)offsets[direction][1]);
            }
        }
        context->projected(context->context, owner, (unsigned)owner->state.integers[3],
                            owner->state.integers[4], old_x, old_y, target_x, target_y);
    }
    return commands[0] == '\0' || cg_character_pool_execute_walk(pool, number, context);
}

int cg_character_pool_interact(cg_character_pool *pool, int number, int direction,
                                const cg_character_walk_context *context)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int distance;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL || context == NULL ||
        context->broadcast_action == NULL || (context->talk_ready == NULL) != (context->talk == NULL)) return -1;
    owner->state.integers[7] = (int32_t)((uint32_t)direction & 7u);
    context->broadcast_action(context->context, owner, 50, 0);
    owner->work_77c = 50;
    for (distance = 1; distance <= 2; ++distance) {
        const cg_map_object *object;
        int objects[50];
        size_t count = 0;
        size_t i;
        unsigned facing = (uint32_t)owner->state.integers[7] & 7u;
        int x = walk_signed_coordinate((uint32_t)owner->state.integers[5] +
                                        (uint32_t)(offsets[facing][0] * distance));
        int y = walk_signed_coordinate((uint32_t)owner->state.integers[6] +
                                        (uint32_t)(offsets[facing][1] * distance));

        object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3],
                                        owner->state.integers[4], x, y);
        while (object != NULL && count < 50) {
            objects[count++] = object->number;
            object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                        cg_map_objects_get(pool->objects, (int)object->next);
        }
        for (i = 0; i < count; ++i) {
            const cg_character_runtime *character;
            const cg_character_pet_slot *pet;
            int kind;
            int event;
            int target;

            object = cg_map_objects_get(pool->objects, objects[i]);
            if (object == NULL || object->fields[0] != 1) continue;
            target = object->fields[1];
            character = cg_character_pool_get(pool, target);
            pet = cg_character_pool_get_pet(pool, target);
            if (character != NULL) kind = character->state.integers[0];
            else if (pet != NULL) kind = pet->pet.fields[0];
            else {
                if (context->character_event == NULL) return -1;
                if (!context->character_event(context->context, target, &kind, &event)) continue;
            }
            if (kind == 1) continue;
            if (context->talk != NULL && context->talk_ready(context->context, target)) {
                if (owner->state.integers[0] == 1) owner->work_920 = target;
                context->talk(context->context, target, owner);
            }
            return 0;
        }
    }
    return 0;
}

int cg_character_pool_step_touch(cg_character_pool *pool, int number, int result,
                                    const cg_character_walk_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL || context == NULL ||
        (result != 0 && result != 6)) return -1;
    if (result == 0) owner->work_77c = -1;
    return result;
}

int cg_character_pool_blocked_step(cg_character_pool *pool, int number,
                                    const cg_character_walk_plan *plan, const cg_character_walk_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL || plan == NULL ||
        plan->result != 6 || plan->direction > 7 || context == NULL ||
        context->broadcast_walk == NULL || context->broadcast_action == NULL) return -1;
    if (plan->blocker_kind == 40 && plan->blocker_event == 2) {
        if (plan->blocker_number < 0 || context->special_block == NULL) return -1;
        context->special_block(context->context, plan->blocker_number, owner);
    }
    owner->state.integers[7] = (int32_t)plan->direction;
    if (owner->state.integers[0] == 1 && cg_character_pool_step_touch(pool, number, 6, context) != 6) return -1;
    context->broadcast_walk(context->context, owner, owner->details.fields[12]);
    owner->work_78c[0] = '\0';
    if (owner->state.integers[0] == 1) context->broadcast_action(context->context, owner, 51, 1);
    return 6;
}

int cg_character_pool_walk_timers(cg_character_pool *pool, int number,
                                    const cg_character_walk_effect_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        context->area_override_expired == NULL || context->recalculate == NULL ||
        context->appearance_updated == NULL) return 0;
    if (owner->area.override_8a4 > 0) {
        --owner->area.override_8a4;
        if (owner->area.override_8a4 == 0) {
            owner->area.override_89c = 0;
            owner->area.override_8a0 = 0;
            context->area_override_expired(context->context, owner);
        }
    }
    if (owner->work_8a8 > 0) {
        --owner->work_8a8;
        if (owner->work_8a8 == 0) {
            owner->state.integers[77] = walk_signed_coordinate((uint32_t)owner->state.integers[77] & ~UINT32_C(2));
            owner->state.integers[2] = owner->state.integers[262];
            context->recalculate(context->context, owner);
            context->appearance_updated(context->context, owner);
        }
    }
    return 1;
}

static int walk_connection(const cg_character_walk_area_context *context,
                            const cg_character_runtime *owner, int *type, int *phase)
{
    return owner->work_4148 == 0 && context->connection(context->context, owner, type, phase);
}

int cg_character_pool_walk_area(cg_character_pool *pool, int number, unsigned group, int floor,
                                int x, int y, int eligible, const cg_character_walk_area_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_login_state position;
    cg_character_area_state pending;
    int type;
    int phase;
    int roll;
    int threshold;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL || context->maps == NULL ||
        context->encounters == NULL || context->random == NULL || context->connection == NULL ||
        context->area_updated == NULL || context->encounter == NULL) return 0;
    position = owner->state;
    position.integers[3] = walk_signed_coordinate(group);
    position.integers[4] = floor;
    position.integers[5] = x;
    position.integers[6] = y;
    pending = owner->area;
    if (!cg_character_area_update(&position, context->maps, context->encounters, &pending)) {
        pending.values[0] = 0;
        pending.values[1] = 0;
    }
    if (pending.values[0] != owner->area.values[0]) {
        owner->area.values[0] = pending.values[0];
        owner->area.values[1] = pending.values[1];
        if (walk_connection(context, owner, &type, &phase)) {
            context->area_updated(context->context, owner);
            owner->area.transition = 0;
            owner->area.previous = owner->area.values[0];
        }
    } else {
        owner->area.values[1] = pending.values[1];
    }
    if (owner->work_82c != 2) owner->other_flags &= ~UINT32_C(0x10);
    roll = context->random(context->context, 0, 9999);
    if (roll < 0 || roll > 9999) return 0;
    threshold = walk_signed_coordinate((uint32_t)owner->area.previous * 100u);
    if (owner->area.values[1] > 0 && eligible && owner->work_82c != 2 &&
        owner->work_698 == 0 && (owner->other_flags & UINT32_C(8)) == 0 && threshold > roll) {
        owner->area.transition = 0;
        owner->area.previous = owner->area.values[0];
        if (!walk_connection(context, owner, &type, &phase)) {
            owner->area.transition = 1;
            return 1;
        }
        if (type == 2 && phase == 1)
            context->encounter(context->encounter_context != NULL ? context->encounter_context : context->context, owner);
    }
    if (owner->area.transition < 6) {
        owner->area.transition = walk_signed_coordinate((uint32_t)owner->area.transition + 1u);
    } else if (owner->area.previous < owner->area.values[1]) {
        owner->area.previous = walk_signed_coordinate((uint32_t)owner->area.previous + 1u);
    }
    return 1;
}

int cg_character_pool_walk_ride(cg_character_pool *pool, int number,
                                const cg_character_walk_effect_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL) return 0;
    if (owner->work_7d8 == -1) return 1;
    if (context->riding_extra_cost == NULL || context->dismount == NULL) return 0;
    owner->work_7dc = walk_signed_coordinate((uint32_t)owner->work_7dc - 1u);
    owner->work_7e0 = walk_signed_coordinate((uint32_t)owner->work_7e0 + 1u);
    if (context->riding_extra_cost(context->context, owner)) {
        owner->work_7e0 = walk_signed_coordinate((uint32_t)owner->work_7e0 + 1u);
    }
    if (owner->work_7dc < 0) context->dismount(context->context, owner);
    return 1;
}

static int refresh_walk_cell(const cg_character_walk_step_context *context, cg_character_runtime *owner)
{
    const cg_map_object *object;

    if (owner->work_82c == 2) return 1;
    object = cg_map_objects_first(context->pool->objects, (unsigned)owner->state.integers[3],
                                    owner->state.integers[4], owner->state.integers[5], owner->state.integers[6]);
    while (object != NULL) {
        int refresh = object->fields[0] == 4;

        if (object->fields[0] == 1) {
            const cg_character_runtime *character = cg_character_pool_get(context->pool, object->fields[1]);
            const cg_character_pet_slot *pet = cg_character_pool_get_pet(context->pool, object->fields[1]);
            int kind;
            int event;

            if (character != NULL) refresh = character->state.integers[0] == 7;
            else if (pet != NULL) refresh = pet->pet.fields[0] == 7;
            else {
                if (context->walk->character_event == NULL) return -1;
                if (context->walk->character_event(context->walk->context, object->fields[1], &kind, &event)) {
                    refresh = kind == 7;
                }
            }
        }
        if (refresh) {
            context->map_cell(context->context, owner);
            return 0;
        }
        object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                    cg_map_objects_get(context->pool->objects, (int)object->next);
    }
    return 1;
}

static int walk_visibility_allowed(const cg_character_runtime *owner, const cg_character_walk_origin *origin)
{
    int64_t dx = (int64_t)owner->state.integers[5] - origin->x;
    int64_t dy = (int64_t)owner->state.integers[6] - origin->y;

    return owner->state.integers[4] == origin->floor && dx >= -5 && dx <= 5 && dy >= -5 && dy <= 5;
}

int cg_character_pool_walk_step(const cg_character_walk_step_context *context,
                                cg_character_runtime *owner, int direction, int action)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_walk_plan plan;
    cg_character_walk_origin origin;
    int result;
    int eligible;
    int32_t speed;

    if (context == NULL || context->pool == NULL || context->walk == NULL) return -1;
    if (owner == NULL || cg_character_pool_get(context->pool, owner->number) != owner ||
        owner->state.integers[0] != 1) return 1;
    direction = (int)((uint32_t)direction & 7u);
    if (action != 0) return cg_character_pool_interact(context->pool, owner->number, direction, context->walk);
    result = cg_character_pool_prepare_step(context->pool, owner->number, direction, context->walk, &plan);
    if (result == 6) return cg_character_pool_blocked_step(context->pool, owner->number, &plan, context->walk);
    if (result != 0) return result;
    if (context->effects == NULL || context->area == NULL || context->map_cell == NULL ||
        context->entered == NULL || context->projected == NULL || context->departed == NULL ||
        context->walk->broadcast_walk == NULL ||
        context->effects->area_override_expired == NULL || context->effects->recalculate == NULL ||
        context->effects->appearance_updated == NULL || context->effects->riding_extra_cost == NULL ||
        context->effects->dismount == NULL || context->area->maps == NULL || context->area->encounters == NULL ||
        context->area->random == NULL || context->area->connection == NULL ||
        context->area->area_updated == NULL || context->area->encounter == NULL) return -1;
    origin.group = (unsigned)owner->state.integers[3];
    origin.floor = owner->state.integers[4];
    origin.x = owner->state.integers[5];
    origin.y = owner->state.integers[6];
    origin.x_step = offsets[direction][0];
    origin.y_step = offsets[direction][1];
    if (cg_character_pool_commit_step(context->pool, owner->number, &plan) != 1) return -1;
    eligible = refresh_walk_cell(context, owner);
    if (eligible < 0 || cg_character_pool_step_touch(context->pool, owner->number, 0, context->walk) != 0) return -1;
    if (owner->work_698 == 0 && walk_visibility_allowed(owner, &origin)) {
        context->entered(context->context, owner, &origin);
    }
    speed = owner->details.fields[12];
    if (owner->work_82c == 2) {
        const cg_character_runtime *leader = cg_character_pool_get(context->pool, owner->party_members[0]);

        if (leader != NULL) speed = leader->details.fields[12];
    }
    context->walk->broadcast_walk(context->walk->context, owner, speed);
    if (owner->work_82c == 2) context->projected(context->context, owner, &origin);
    if (owner->work_5380 != 0) context->projected(context->context, owner, &origin);
    if (!cg_character_pool_walk_timers(context->pool, owner->number, context->effects) ||
        !cg_character_pool_walk_area(context->pool, owner->number, origin.group, origin.floor,
                                        plan.x, plan.y, eligible, context->area) ||
        !cg_character_pool_walk_ride(context->pool, owner->number, context->effects)) return -1;
    if (owner->work_698 == 0 && walk_visibility_allowed(owner, &origin)) {
        context->departed(context->context, owner, &origin);
    }
    return 0;
}

int cg_character_pool_pet_drop_allowed(const cg_character_pool *pool, int owner_number, int slot,
                                    const cg_map_registry *maps, const cg_house_rooms *rooms)
{
    const cg_character_runtime *owner;
    const cg_character_pet_slot *pet;
    const cg_map_file *map;
    int group;
    int floor;
    int room;
    int limit = -1;
    size_t count = 0;
    int x;
    int y;

    if (pool == NULL || owner_number < 0 || (size_t)owner_number >= pool->capacity ||
        slot < 0 || slot >= 5) return -1;
    owner = pool->entries + owner_number;
    if (!owner->active || owner->state.integers[0] != 1 || !owner->pets_loaded ||
        owner->work_698 != 0) return 0;
    pet = cg_character_pool_pet(pool, owner_number, 0, slot);
    if (pet == NULL) return 0;
    group = pet->pet.fields[70] == 3 ? pet->pet.fields[3] : owner->state.integers[3];
    floor = pet->pet.fields[70] == 3 ? pet->pet.fields[4] : owner->state.integers[4];
    if (group != 3) return 1;
    if (maps == NULL || rooms == NULL || pool->objects == NULL ||
        (rooms->count != 0 && rooms->entries == NULL)) return -1;
    map = cg_map_registry_find(maps, 3, floor);
    room = map == NULL ? -1 : cg_house_rooms_find_index(rooms, map->house_room_id);
    if (room >= 0) limit = rooms->entries[room].fields[10];
    if (pet->pet.fields[70] != 3 && pet->pet.fields[56] != 0) return 1;
    if (limit <= 0 || map == NULL) return 0;
    if (rooms->entries[room].fields[1] != 0 || map->house_room_id == 1) {
        if (limit > 5) limit = 5;
        for (size_t i = 0; i < pool->capacity; ++i) {
            const cg_character_runtime *resident = pool->entries + i;
            cg_character_pet_slot saved[5];
            const cg_character_pet_slot *pending;
            int64_t instance = rooms->entries[room].fields[15];

            if (!resident->active || resident->state.integers[0] != 1 ||
                resident->state.integers[258] != map->house_room_id) continue;
            if (rooms->entries[room].fields[1] == 0) instance += (int64_t)resident->number + 1;
            if (instance != floor) continue;
            pending = resident->house_pets;
            if (pending == NULL && resident->source != NULL) {
                if (!cg_character_house_pets_load(resident->source->pets, saved)) return -1;
                pending = saved;
            }
            if (pending == NULL) continue;
            for (size_t j = 0; j < 5; ++j) {
                if (pending[j].present && ++count >= (size_t)limit) return 0;
            }
        }
    }
    for (y = 0; y < map->height; ++y) {
        for (x = 0; x < map->width; ++x) {
            const cg_map_object *object = cg_map_objects_first(pool->objects, 3, floor, x, y);

            while (object != NULL) {
                if (object->fields[0] == 1) {
                    const cg_character_pet_slot *occupant = cg_character_pool_get_pet(pool, object->fields[1]);

                    if (occupant != NULL && occupant->map_object == object->number &&
                        occupant->pet.fields[0] == 3 && occupant->pet.fields[70] != 3) {
                        if (++count >= (size_t)limit) return 0;
                    }
                }
                object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
            }
        }
    }
    return 1;
}

static int riding_handler(const cg_tech_record *tech)
{
    return memchr(tech->text[1], '\0', sizeof(tech->text[1])) != NULL &&
            strcmp((const char *)tech->text[1], "TECH_Rider") == 0;
}

int cg_character_pool_execute_skill(cg_character_pool *pool, int number, int skill_slot, int tech_slot,
                                    int target, const char *argument, const cg_character_skill_execution_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_tech_record *tech;
    int id;
    int index;
    int result;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        context->skills == NULL || context->jobs == NULL || context->techs == NULL || argument == NULL) return -1;
    owner->work_7f0 = 0;
    owner->work_539c = 0;
    if (skill_slot >= 200) {
        owner->work_539c = 1;
        skill_slot %= 200;
    } else if (skill_slot > 99) {
        skill_slot %= 100;
        if (owner->work_7fc != 0) owner->work_7f0 = 1;
    }
    if (skill_slot < 0 || (size_t)skill_slot >= owner->skill_count || tech_slot < 0 ||
        owner->skills == NULL || owner->skill_techs == NULL || owner->skill_tech_counts == NULL ||
        (size_t)tech_slot >= owner->skill_tech_counts[skill_slot] || (size_t)tech_slot >= owner->tech_limit) return 0;
    id = owner->skill_techs[(size_t)skill_slot * owner->tech_limit + (size_t)tech_slot];
    index = cg_tech_find_index(context->techs, id);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (cg_skill_job_limit(context->skills, context->jobs, tech->fields[2], owner->state.integers[50]) < tech->fields[3]) return 0;
    if (context->suits != NULL) {
        result = cg_character_pool_try_suit_skill(pool, number, id, target, context->suits);
        if (result != 0) return result;
    } else if (owner->active_suit_count != 0) return -1;
    if (context->recipe != NULL && memchr(tech->text[1], '\0', sizeof(tech->text[1])) != NULL &&
        strcmp((const char *)tech->text[1], "TECH_MergeItem") == 0) {
        return cg_character_pool_use_recipe(pool, number, skill_slot, argument, context->recipe);
    }
    if (context->judge != NULL && memchr(tech->text[1], '\0', sizeof(tech->text[1])) != NULL &&
        strcmp((const char *)tech->text[1], "TECH_JudgeItem") == 0) {
        return cg_character_pool_use_judge(pool, number, skill_slot, target, context->judge);
    }
    if (context->repair != NULL && memchr(tech->text[1], '\0', sizeof(tech->text[1])) != NULL &&
        strcmp((const char *)tech->text[1], "TECH_RepairItem") == 0) {
        return cg_character_pool_use_repair(pool, number, skill_slot, tech_slot, target, context->repair);
    }
    if (context->mark != NULL && memchr(tech->text[1], '\0', sizeof(tech->text[1])) != NULL &&
        strcmp((const char *)tech->text[1], "TECH_MarkItem") == 0) {
        return cg_character_pool_use_mark(pool, number, skill_slot, target, argument, context->mark);
    }
    if (context->gather != NULL && memchr(tech->text[1], '\0', sizeof(tech->text[1])) != NULL) {
        const char *handler = (const char *)tech->text[1];
        int kind = -1;

        if (strcmp(handler, "TECH_Lumb") == 0) kind = 0;
        else if (strcmp(handler, "TECH_Hunting") == 0) kind = 1;
        else if (strcmp(handler, "TECH_Mining") == 0) kind = 2;
        else if (strcmp(handler, "TECH_Cutting") == 0) kind = 4;
        if (kind != -1) return cg_character_pool_use_gather(pool, number, skill_slot, kind, context->gather);
    }
    if (riding_handler(tech) && context->riding != NULL && owner->work_698 == 0) {
        return cg_character_pool_use_riding_skill(pool, number, tech->fields[0], context->riding);
    }
    if (context->invoke == NULL) return 0;
    return context->invoke(context->context, owner, skill_slot, tech_slot, target, tech, argument);
}

int cg_character_pool_try_suit_skill(cg_character_pool *pool, int number, int tech_id, int argument,
                                    const cg_character_suit_skill_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_tech_record *original = NULL;
    size_t i;
    int index;
    int32_t cost = 0;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        owner->active_suit_count > 16) return -1;
    if ((owner->work_6a4 < 0 ? owner->work_a94 : owner->work_a98) >= 0 || owner->active_suit_count == 0) return 0;
    if (context->skills == NULL || context->techs == NULL || context->suits == NULL ||
        context->random == NULL ||
        (context->suits->count != 0 && context->suits->entries == NULL) || context->suits->count > INT32_MAX) return -1;
    if (!cg_character_pool_skill_fp_cost(pool, number, tech_id, context->skills, context->techs, &cost)) return -1;
    index = cg_tech_find_index(context->techs, tech_id);
    if (index >= 0) original = context->techs->entries + index;
    owner->work_a90 = cost;
    for (i = 0; i < owner->active_suit_count && i < 16; ++i) {
        const cg_suit_record *suit = cg_suit_find(context->suits, owner->active_suits[i]);
        const cg_tech_record *replacement;
        const char *text;
        char *end;
        long parsed;
        int replacement_id;
        int level;
        int roll;
        int result;
        int riding;

        if (suit == NULL || suit->fields[1] != 1) continue;
        text = suit->text[1];
        if (memchr(text, '\0', sizeof(suit->text[1])) == NULL) return -1;
        if (suit->fields[2] == 1) {
            if (tech_id != suit->fields[3]) continue;
        } else {
            if (suit->fields[3] != (original == NULL ? -1 : original->fields[2])) continue;
            level = original == NULL ? -1 : original->fields[3];
            if (level < 1 || level > context->tech_limit) continue;
            while (level > 1 && text != NULL) {
                text = strchr(text, ',');
                if (text != NULL) ++text;
                --level;
            }
            if (text == NULL) continue;
        }
        parsed = strtol(text, &end, 10);
        if (suit->fields[2] != 1 && end == text) continue;
        replacement_id = parsed > INT32_MAX ? INT32_MAX : parsed < INT32_MIN ? INT32_MIN : (int)parsed;
        if (suit->fields[2] != 1 && replacement_id == -1) continue;
        index = cg_tech_find_index(context->techs, replacement_id);
        if (index < 0) continue;
        replacement = context->techs->entries + index;
        riding = riding_handler(replacement) && context->riding != NULL && owner->work_698 == 0;
        if (!riding) {
            if (context->available == NULL || !context->available(context->context, replacement)) continue;
            if (context->invoke == NULL) return -1;
        }
        roll = context->random(context->context, 0, 100);
        if (roll < 0 || roll > 100) return -1;
        if (roll > suit->fields[4]) continue;
        owner->work_aa4 |= 3u;
        result = riding ? cg_character_pool_use_riding_skill(pool, number, replacement->fields[0], context->riding) :
                            context->invoke(context->context, owner, replacement, argument);
        owner->work_aa4 &= ~UINT32_C(3);
        if (result < 0) return -1;
        if (result == 0) continue;
        if (owner->work_6b0 < 0) {
            owner->work_a94 = (int)(suit - context->suits->entries);
            owner->work_a9c = tech_id;
        } else {
            owner->work_a98 = (int)(suit - context->suits->entries);
            owner->work_aa0 = tech_id;
        }
        return 1;
    }
    return 0;
}

int cg_character_pool_skill_fp_cost(cg_character_pool *pool, int number, int tech_id,
                                    const cg_skill_table *skills, const cg_tech_table *techs, int32_t *cost)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int index;

    if (owner == NULL || owner->state.integers[0] != 1 || skills == NULL || techs == NULL || cost == NULL) return 0;
    if (owner->work_a94 != -1) {
        if (owner->work_a90 > 0) {
            *cost = owner->work_a90;
            return 1;
        }
        if (owner->work_a9c >= 0) tech_id = owner->work_a9c;
    }
    index = cg_tech_find_index(techs, tech_id);
    if (index < 0) {
        *cost = 0;
        return 1;
    }
    return cg_character_skill_fp_cost(&owner->state, owner->skills, owner->skill_count,
                                        skills, techs->entries + index, cost);
}

int cg_character_pool_use_riding_skill(cg_character_pool *pool, int owner_number, int tech_id,
                                        const cg_character_riding_skill_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_riding_rejection reason = CG_CHARACTER_RIDING_NO_EQUIPMENT;
    const cg_ride_pet *ride;
    cg_character_pet_slot *pet;
    int32_t amount;
    int slot;
    int level;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL) return -1;
    if (owner->work_698 != 0) {
        if (context->rejected != NULL) context->rejected(context->context, owner, CG_CHARACTER_RIDING_BUSY);
        return 1;
    }
    if (owner->work_7d8 != -1) {
        if (context->dismount == NULL) return -1;
        return cg_character_pool_dismount(pool, owner_number, context->dismount);
    }
    if (context->calculation == NULL || context->mount == NULL) return -1;
    owner->work_6ac = tech_id;
    slot = owner->state.integers[64];
    if (context->cost != NULL) {
        if (!context->cost(context->context, owner, tech_id, &amount)) return -1;
    } else if (!cg_character_pool_skill_fp_cost(pool, owner_number, tech_id,
                    context->calculation->skills, context->mount->techs, &amount)) return -1;
    if (owner->state.integers[10] < amount) return 0;
    if (!cg_character_pool_riding_level(pool, owner_number, context->calculation, &level)) return -1;
    if (level <= 0) goto rejected;
    reason = CG_CHARACTER_RIDING_NO_PET;
    pet = cg_character_pool_pet(pool, owner_number, 0, slot);
    if (pet == NULL) goto rejected;
    reason = CG_CHARACTER_RIDING_NO_PET_SKILL;
    if (cg_character_pet_riding_tech(&pet->pet) == -1) goto rejected;
    reason = CG_CHARACTER_RIDING_NO_IMAGE;
    ride = cg_ride_pet_find(context->mount->rides, pet->pet.fields[2]);
    if (ride == NULL || ride->speed_start == -1) goto rejected;
    if (!cg_character_pool_mount(pool, owner_number, owner->state.integers[64], tech_id, context->mount)) return -1;
    owner->state.integers[10] = walk_signed_coordinate((uint32_t)owner->state.integers[10] - (uint32_t)amount);
    if (context->owner_updated != NULL) context->owner_updated(context->context, owner, 0x400008u);
    if (context->party_updated != NULL) context->party_updated(context->context, owner);
    return 1;

rejected:
    if (context->rejected != NULL) context->rejected(context->context, owner, reason);
    return 0;
}

int cg_character_pool_riding_level(cg_character_pool *pool, int owner_number,
                                    const cg_character_login_calculation_context *context, int *level)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    const cg_character_inventory_entry *entry;
    const cg_character_item *item;
    int allowed;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL || level == NULL ||
        owner->inventory == NULL || context->jobs == NULL) return 0;
    *level = -1;
    entry = cg_character_pool_inventory_item(pool, owner_number, 0, 7);
    if (entry == NULL) return 1;
    item = &entry->item;
    if (item->fields[3] != 22) return 1;
    if (!cg_character_item_use_check(&owner->state, item, context->jobs, 7, owner->level_limit,
                                    context->extended_rank, context->context, &allowed)) return 0;
    *level = cg_character_item_riding_level(item, allowed);
    return 1;
}

int cg_character_pool_mount(cg_character_pool *pool, int owner_number, int slot, int tech_id,
                                const cg_character_pet_mount_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_pet_slot *pet;
    const cg_tech_record *tech = NULL;
    cg_character_skill_option_context options = {0};
    int32_t effect[3];
    int32_t steps;
    int selected = -1;
    int level = 1;
    int appearance;
    int index;

    if (owner == NULL || owner->state.integers[0] != 1 || !owner->pets_loaded || slot < 0 || slot >= 5 ||
        context == NULL || context->recalculate == NULL || owner->active_suit_count > 16) return 0;
    pet = cg_character_pool_pet(pool, owner_number, 0, slot);
    if (pet == NULL || pet->pet.fields[0] != 3 || !pet->status_valid) return 0;
    if (context->techs != NULL) {
        index = cg_tech_find_index(context->techs, tech_id);
        if (index >= 0) {
            tech = context->techs->entries + index;
            level = tech->fields[3];
            if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
            if (strstr((const char *)tech->text[2], "CH:") != NULL &&
                owner->active_suit_count != 0 && context->options == NULL) return 0;
        }
    }
    if (context->options != NULL) options = *context->options;
    options.active = owner->active_suits;
    options.count = owner->active_suit_count;
    owner->work_7d8 = slot;
    owner->details.fields[12] = cg_ride_pet_speed(context->rides, pet->pet.fields[2], level);
    if (!cg_character_riding_steps(&owner->state, tech, pet->status.loyalty, &options, &steps, &selected)) return 0;
    if (selected >= 0) owner->work_a94 = selected;
    owner->work_7e0 = 0;
    owner->work_7dc = steps;
    appearance = owner->work_8a8 > 0 || owner->display_pet != -1;
    if (owner->work_8a8 > 0) {
        owner->state.integers[77] = walk_signed_coordinate((uint32_t)owner->state.integers[77] & ~UINT32_C(2));
        owner->state.integers[2] = owner->state.integers[262];
        context->recalculate(context->context, owner, -1);
        owner->work_8a8 = 0;
    }
    if (owner->display_pet != -1) {
        int display = owner->display_pet;
        cg_character_pet_slot *displayed = cg_character_pool_pet(pool, owner_number, 0, display);

        if (displayed != NULL) {
            displayed->pet.fields[70] =
                walk_signed_coordinate((uint32_t)displayed->pet.fields[70] & ~UINT32_C(16));
            if (context->pet_updated != NULL) context->pet_updated(context->context, display, 0x1000000u);
        }
        owner->display_pet = -1;
    }
    if (appearance && context->appearance_updated != NULL) context->appearance_updated(context->context, owner);
    effect[0] = pet->pet.fields[1];
    effect[1] = appearance ? owner->work_7dc : 0;
    effect[2] = -1;
    if (context->effect != NULL) context->effect(context->context, owner, 0x46, effect, 3);
    if (context->injury_updated != NULL) context->injury_updated(context->context, owner);
    if (context->owner_updated != NULL) context->owner_updated(context->context, 0x40000u);
    pet->work_858 = 1;
    pet->work_85c = owner_number;
    if (!cg_character_pet_backup_riding_resources(pet)) return 0;
    context->recalculate(context->context, owner, slot);
    if (context->pet_updated != NULL) context->pet_updated(context->context, slot, 0x7c78u);
    return 1;
}

int cg_character_pool_dismount(cg_character_pool *pool, int owner_number,
                                    const cg_character_pet_dismount_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_pet_slot *pet = NULL;
    int32_t ride_effect[3] = {-1, -1, -1};
    int32_t injury;
    int slot;
    size_t skill;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL) return -1;
    slot = owner->work_7d8;
    pet = cg_character_pool_pet(pool, owner_number, 0, slot);
    if (pet != NULL && context->recalculate == NULL) return -1;
    owner->work_7d8 = -1;
    owner->details.fields[12] = 100;
    if (pet == NULL) {
        if (context->owner_updated != NULL) context->owner_updated(context->context, 0x40000u);
        return 1;
    }
    if (context->effect != NULL) {
        context->effect(context->context, owner, 0x46, ride_effect, 3);
        injury = owner->state.integers[38] != 0;
        context->effect(context->context, owner, 0x2d, &injury, 1);
    }
    if (context->owner_updated != NULL) context->owner_updated(context->context, 0x40000u);
    pet->work_858 = 0;
    pet->work_85c = 0;
    if (owner->work_698 != 0 && owner->work_698 != 6) {
        pet->pet.fields[9] = pet->work_860;
        pet->pet.fields[10] = pet->work_868;
    }
    context->recalculate(context->context, owner, slot);
    if (context->pet_updated != NULL) context->pet_updated(context->context, slot, 0x7c78u);
    if (owner->skills != NULL) {
        for (skill = 0; skill < owner->skill_count; ++skill) {
            if (owner->skills[skill].id != 1009) continue;
            if (context->skill_updated != NULL) {
                context->skill_updated(context->context, owner, (int)skill, owner->work_7e0 / 5);
            }
            break;
        }
    }
    owner->work_78c[0] = '\0';
    return 1;
}

static int drop_pet(cg_character_pool *pool, int owner_number, int slot,
                        const cg_character_pet_drop_context *context, int mail)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_pet_slot *pet;
    cg_character_pet_slot *stored;
    const cg_map_object *object;
    size_t index;
    int fields[12] = {0};
    int object_number;
    int field;
    int allowed;
    uint32_t facing_bits;
    int32_t facing;
    int32_t current_time;

    if (context == NULL || context->maps == NULL || pool == NULL || pool->objects == NULL) return -1;
    allowed = cg_character_pool_pet_drop_allowed(pool, owner_number, slot, context->maps, context->rooms);
    if (allowed != 1) return allowed;
    pet = cg_character_pool_pet(pool, owner_number, 0, slot);
    if (pet == NULL || pet->number < 0 || (size_t)pet->number < pool->pet_base) return -1;
    index = (size_t)pet->number - pool->pet_base;
    if (index >= pool->pet_capacity || !pool->pet_used[index] || pool->pet_detached[index] != NULL) return -1;
    field = pet->pet.fields[70] == 3;
    if (field) {
        object = cg_map_objects_get(pool->objects, pet->map_object);
        if (object == NULL || object->fields[0] != 1 || object->fields[1] != pet->number) return -1;
        object_number = pet->map_object;
    } else {
        if (pet->map_object >= 0) return -1;
        if (owner->work_7d8 == slot && context->dismount == NULL) return -1;
        if (owner->work_7d8 == slot &&
            (context->dismount(context->context, owner) != 1 || owner->work_7d8 != -1)) return -1;
        if (mail) {
            const cg_map_file *map = cg_map_registry_find(context->maps, 0, 888);

            if (map == NULL || !cg_map_cell_walkable(map, context->tiles, 3, 3, -1)) return 0;
            fields[2] = 0;
            fields[3] = 3;
            fields[4] = 3;
            fields[5] = 888;
        } else {
            if (cg_character_pool_pet_drop_position(pool, owner_number, context->maps, context->tiles,
                            context->item, context->context, fields + 3, fields + 4) != 1) return -1;
            fields[2] = owner->state.integers[3];
            fields[5] = owner->state.integers[4];
        }
        fields[0] = 1;
        fields[1] = pet->number;
        object_number = -1;
    }
    stored = malloc(sizeof(*stored));
    if (stored == NULL) return -1;
    if (!field) {
        object_number = cg_map_objects_add(pool->objects, fields);
        if (object_number < 0) {
            free(stored);
            return -1;
        }
    }
    if (cg_character_pool_detach_pet(pool, owner_number, slot, stored) != 1) {
        if (!field) cg_map_objects_remove(pool->objects, object_number);
        free(stored);
        return -1;
    }
    pool->pet_detached[index] = stored;
    publish_pet(pool, stored);
    stored = managed_pet(pool, stored->number);
    if (!field) {
        stored->map_object = object_number;
        stored->work_77c = -1;
        stored->pet.fields[3] = fields[2];
        stored->pet.fields[4] = fields[5];
        stored->pet.fields[5] = fields[3];
        stored->pet.fields[6] = fields[4];
        facing_bits = (uint32_t)owner->state.integers[7] + 4u;
        facing = facing_bits <= INT32_MAX ? (int32_t)facing_bits : -1 - (int32_t)(UINT32_MAX - facing_bits);
        stored->pet.fields[7] = facing % 8;
    }
    stored->pet.fields[70] = 0;
    stored->work_850 = 0;
    if (owner->state.integers[64] == slot) {
        owner->state.integers[64] = -1;
        if (context->pet_updated != NULL) context->pet_updated(context->context, slot, 0x1000000u);
    }
    object = cg_map_objects_get(pool->objects, object_number);
    if (context->object_updated != NULL) context->object_updated(context->context, object);
    if (context->pet_updated != NULL) context->pet_updated(context->context, slot, UINT32_MAX);
    if (context->skills_updated != NULL) context->skills_updated(context->context, slot);
    current_time = context->current_time <= INT32_MAX ? (int32_t)context->current_time :
                                        -1 - (int32_t)(UINT32_MAX - context->current_time);
    cg_map_objects_set_time(pool->objects, object_number, current_time);
    if (context->dropped != NULL) context->dropped(context->context, stored);
    if (owner->display_pet == slot) {
        owner->display_pet = -1;
        if (context->owner_updated != NULL) context->owner_updated(context->context);
    }
    return 1;
}

int cg_character_pool_drop_pet(cg_character_pool *pool, int owner_number, int slot,
                                    const cg_character_pet_drop_context *context)
{
    return drop_pet(pool, owner_number, slot, context, 0);
}

int cg_character_pool_place_mail_pet(cg_character_pool *pool, int owner_number, int slot,
                                        const cg_character_pet_drop_context *context)
{
    const cg_character_pet_slot *pet = cg_character_pool_pet(pool, owner_number, 0, slot);

    if (pet == NULL || pet->pet.fields[56] != 2 || pet->pet.fields[70] == 3) return 0;
    return drop_pet(pool, owner_number, slot, context, 1);
}

int cg_character_pool_pet_drop_cell(const cg_character_pool *pool,
                                    const cg_map_registry *maps, const cg_map_tiles *tiles,
                                    unsigned group, int floor, int x, int y,
                                    const cg_character_item *(*item)(void *context, int number),
                                    void *context)
{
    const cg_map_file *map;
    const cg_map_object *object;

    if (pool == NULL || pool->objects == NULL || maps == NULL) return -1;
    map = cg_map_registry_find(maps, group, floor);
    if (!cg_map_cell_walkable(map, tiles, x, y, -1)) return 0;
    object = cg_map_objects_first(pool->objects, group, floor, x, y);
    while (object != NULL) {
        if (object->fields[0] == 1 || object->fields[0] == 3) return 0;
        if (object->fields[0] == 2 && object->fields[1] > 0) {
            const cg_character_item *occupant;

            if (item == NULL && pool->item_access.items == NULL) return -1;
            occupant = item_by_number(pool, object->fields[1], item, context);
            if (occupant != NULL && ((uint32_t)occupant->fields[4] & 4u) == 0) return 0;
        }
        object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
    }
    return 1;
}

int cg_character_pool_pet_drop_position(const cg_character_pool *pool, int owner_number,
                                    const cg_map_registry *maps, const cg_map_tiles *tiles,
                                    const cg_character_item *(*item)(void *context, int number),
                                    void *context, int *x, int *y)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    const cg_character_runtime *owner;
    int i;

    if (pool == NULL || maps == NULL || pool->objects == NULL || x == NULL || y == NULL ||
        owner_number < 0 || (size_t)owner_number >= pool->capacity) return -1;
    owner = pool->entries + owner_number;
    if (!owner->active || owner->state.integers[0] != 1) return -1;
    for (i = 0; i < 9; ++i) {
        unsigned direction = ((uint32_t)owner->state.integers[7] + (unsigned)(i > 1 ? i - 1 : 0)) & 7u;
        uint32_t x_bits = (uint32_t)owner->state.integers[5] + (i == 1 ? 0u : (uint32_t)offsets[direction][0]);
        uint32_t y_bits = (uint32_t)owner->state.integers[6] + (i == 1 ? 0u : (uint32_t)offsets[direction][1]);
        int candidate_x = x_bits <= INT32_MAX ? (int32_t)x_bits : -1 - (int32_t)(UINT32_MAX - x_bits);
        int candidate_y = y_bits <= INT32_MAX ? (int32_t)y_bits : -1 - (int32_t)(UINT32_MAX - y_bits);
        int result = cg_character_pool_pet_drop_cell(pool, maps, tiles,
                            (unsigned)owner->state.integers[3], owner->state.integers[4],
                            candidate_x, candidate_y, item, context);

        if (result < 0) return -1;
        if (result == 1) {
            *x = candidate_x;
            *y = candidate_y;
            return 1;
        }
    }
    *x = owner->state.integers[5];
    *y = owner->state.integers[6];
    return 1;
}

int cg_character_pool_field_pet(cg_character_pool *pool, int number, int slot, int pet_number,
                                    const cg_map_registry *maps, const cg_map_tiles *tiles,
                                    int (*character_kind)(void *context, int number), void *context,
                                    uint32_t current_time)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;
    const cg_map_file *map;
    const cg_map_object *object;
    unsigned direction;
    uint32_t x_bits;
    uint32_t y_bits;
    uint32_t facing_bits;
    int32_t facing;
    int fields[12] = {0};
    int object_number;

    if (entry == NULL || entry->state.integers[0] != 1 || !entry->pets_loaded ||
        entry->work_698 != 0 || pet_number < 0 || maps == NULL || pool->objects == NULL) return -1;
    pet = cg_character_pool_pet(pool, number, 0, slot);
    if (pet == NULL) return -1;
    if (pet->number >= 0 && pet->number != pet_number) return -1;
    if (pet->pet.fields[70] == 3 || pet->map_object >= 0) return -1;
    direction = (uint32_t)entry->state.integers[7] & 7u;
    x_bits = (uint32_t)entry->state.integers[5] + (uint32_t)offsets[direction][0];
    y_bits = (uint32_t)entry->state.integers[6] + (uint32_t)offsets[direction][1];
    fields[0] = 1;
    fields[1] = pet_number;
    fields[2] = entry->state.integers[3];
    fields[3] = x_bits <= INT32_MAX ? (int32_t)x_bits : -1 - (int32_t)(UINT32_MAX - x_bits);
    fields[4] = y_bits <= INT32_MAX ? (int32_t)y_bits : -1 - (int32_t)(UINT32_MAX - y_bits);
    fields[5] = entry->state.integers[4];
    if (fields[2] == 3) return -1;
    map = cg_map_registry_find(maps, (unsigned)fields[2], fields[5]);
    if (!cg_map_cell_walkable(map, tiles, fields[3], fields[4], -1)) return -1;
    object = cg_map_objects_first(pool->objects, (unsigned)fields[2], fields[5], fields[3], fields[4]);
    while (object != NULL) {
        if (object->fields[0] == 1) {
            cg_character_runtime *occupant = cg_character_pool_get(pool, object->fields[1]);
            int kind = occupant == NULL ? (character_kind == NULL ? 0 :
                            character_kind(context, object->fields[1])) : occupant->state.integers[0];

            if (kind != 1) return -1;
        }
        object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
    }
    fields[10] = current_time <= INT32_MAX ? (int32_t)current_time :
                                                -1 - (int32_t)(UINT32_MAX - current_time);
    object_number = cg_map_objects_add(pool->objects, fields);
    if (object_number < 0) return -1;
    pet->map_object = object_number;
    pet->number = pet_number;
    pet->work_77c = -1;
    pet->work_850 = 1;
    pet->pet.fields[3] = fields[2];
    pet->pet.fields[4] = fields[5];
    pet->pet.fields[5] = fields[3];
    pet->pet.fields[6] = fields[4];
    facing_bits = (uint32_t)entry->state.integers[7] + 4u;
    facing = facing_bits <= INT32_MAX ? (int32_t)facing_bits :
                                        -1 - (int32_t)(UINT32_MAX - facing_bits);
    pet->pet.fields[7] = facing % 8;
    pet->pet.fields[70] = 3;
    return object_number;
}

int cg_character_pool_recall_pet(cg_character_pool *pool, int number, int slot,
                                    void (*removed)(void *context, const cg_map_object *object),
                                    void (*updated)(void *context, int slot), void *context)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;

    if (entry == NULL || entry->state.integers[0] != 1 || !entry->pets_loaded) return 0;
    pet = cg_character_pool_pet(pool, number, 0, slot);
    if (pet == NULL) return 0;
    if (pet->map_object >= 0) {
        const cg_map_object *object = cg_map_objects_get(pool->objects, pet->map_object);

        if (object != NULL) {
            if (removed != NULL) removed(context, object);
            cg_map_objects_remove(pool->objects, pet->map_object);
        }
        pet->map_object = -1;
    }
    pet->pet.fields[70] = 0;
    if (updated != NULL) updated(context, slot);
    return 1;
}

int cg_character_pool_reconcile_pet_owners(cg_character_pool *pool, int number,
                                            void (*removed)(void *context, int slot), void *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int count = 0;
    int slot;

    if (owner == NULL || owner->state.integers[0] != 1 || !owner->pets_loaded) return -1;
    if (owner->work_698 != 0) return 0;
    for (slot = 0; slot < 5; ++slot) {
        cg_character_pet_slot *pet = pet_referenced_object(pool, number, 0, slot);
        cg_character_pet_slot *reference = pet_storage_slot(pool, number, 0, slot);

        if (pet == NULL || pet->owner_number == number) continue;
        reference->present = 0;
        reference->number = -1;
        ++count;
        if (removed != NULL) removed(context, slot);
    }
    return count;
}

int cg_character_pool_prepare_pet_states(cg_character_pool *pool, int number, const int32_t states[5],
                                        cg_character_pet_state_plan *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_pet_slot *pets[5];
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || !owner->pets_loaded) return -1;
    for (i = 0; i < 5; ++i) pets[i] = cg_character_pool_pet(pool, number, 0, (int)i);
    return cg_character_pet_prepare_state_refs(pets, states, owner->work_7d8, out);
}

int cg_character_pool_set_pet_states(cg_character_pool *pool, int number, const int32_t states[5],
                                        const cg_character_pet_state_context *context)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_state_plan plan;
    int result = 1;
    size_t i;

    if (entry == NULL || entry->state.integers[0] != 1 || !entry->pets_loaded ||
        entry->work_698 != 0 || context == NULL) return 0;
    if (cg_character_pool_reconcile_pet_owners(pool, number, context->pet_updated,
                                                context->notification_context) != 0 ||
        cg_character_pool_prepare_pet_states(pool, number, states, &plan) != 1) return 0;
    for (i = 0; i < 5; ++i) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)i);

        if (pet != NULL && plan.states[i] == 3 && pet->pet.fields[70] != 3 &&
            (context->maps == NULL || pool->objects == NULL ||
             (context->pet_number == NULL && pet->number < 0))) return 0;
    }
    for (i = 0; i < 5; ++i) {
        cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)i);

        if (pet == NULL) {
            if (plan.states[i] != 0) return 0;
            continue;
        }
        if (pet->work_784 == 4 && plan.states[i] != 0) return 0;
        if (plan.states[i] != 3) {
            if (pet->pet.fields[70] == 3) {
                cg_character_pool_recall_pet(pool, number, (int)i, context->object_removed,
                                                context->pet_updated, context->notification_context);
            }
        } else if (pet->pet.fields[70] != 3) {
            int pet_number = context->pet_number == NULL ? pet->number :
                                    context->pet_number(context->context, entry, (int)i);
            int object = cg_character_pool_field_pet(pool, number, (int)i, pet_number,
                                context->maps, context->tiles, context->character_kind,
                                context->context, context->current_time);

            if (object < 0) {
                plan.states[i] = 0;
                result = -1;
            } else {
                if (entry->state.integers[64] == (int)i) entry->state.integers[64] = -1;
                if (entry->display_pet == (int)i) {
                    entry->display_pet = -1;
                    if (context->owner_updated != NULL) context->owner_updated(context->notification_context);
                }
                if (context->pet_updated != NULL) context->pet_updated(context->notification_context, (int)i);
                if (context->object_added != NULL) {
                    context->object_added(context->notification_context, cg_map_objects_get(pool->objects, object));
                }
            }
        }
        if ((pet->pet.data_flags & 1u) != 0) return 0;
        pet->pet.fields[70] = plan.states[i];
        if (context->pet_updated != NULL) context->pet_updated(context->notification_context, (int)i);
    }
    entry->state.integers[64] = plan.battle_slot;
    if (entry->display_pet != plan.display_slot) {
        if (entry->display_pet == -1) {
            entry->pet_frame = -1;
            entry->pet_direction = entry->state.integers[7];
        }
        entry->display_pet = plan.display_slot;
        if (context->owner_updated != NULL) context->owner_updated(context->notification_context);
        if (context->display_updated != NULL && plan.display_slot >= 0 &&
            entry->work_82c == 0 && entry->work_4148 == 0) {
            context->display_updated(context->notification_context, plan.display_slot);
        }
    }
    return result;
}

int cg_character_pool_detach_pet(cg_character_pool *pool, int number, int slot,
                                    cg_character_pet_slot *out)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;
    cg_character_pet_slot snapshot;
    int result;

    if (entry == NULL || entry->state.integers[0] != 1 || !entry->pets_loaded) return -1;
    pet = cg_character_pool_pet(pool, number, 0, slot);
    if (pet != NULL && pet == out) return -1;
    if (pet != NULL) snapshot = *pet;
    result = cg_character_pets_detach(entry->pets, slot, out);
    if (result == 1 && pet != NULL) {
        int32_t sequence = out->sequence;

        *out = snapshot;
        out->sequence = sequence;
        out->owner_number = -1;
        pet->owner_number = -1;
    }
    return result;
}

int cg_character_pool_swap_pets(cg_character_pool *pool, int number, int source, int destination,
                                void (*updated)(void *context, int slot), void *context)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_slot pending;
    cg_character_pet_slot *from;
    cg_character_pet_slot *to;
    int32_t sequence;

    if (entry == NULL || !entry->pets_loaded || entry->state.integers[0] != 1) return -1;
    if (entry->work_698 != 0) return 0;
    from = pet_storage_slot(pool, number, 0, source);
    to = pet_storage_slot(pool, number, 0, destination);
    if (from == NULL || to == NULL || !from->present) return 0;
    sequence = to->sequence;
    pending = *from;
    *from = *to;
    *to = pending;
    from->sequence = pending.sequence;
    to->sequence = sequence;
    if (updated != NULL) {
        updated(context, source);
        updated(context, destination);
    }
    if (entry->state.integers[64] == source) entry->state.integers[64] = destination;
    else if (entry->state.integers[64] == destination) entry->state.integers[64] = source;
    if (entry->display_pet == source) entry->display_pet = destination;
    else if (entry->display_pet == destination) entry->display_pet = source;
    if (entry->work_7d8 == source) entry->work_7d8 = destination;
    else if (entry->work_7d8 == destination) entry->work_7d8 = source;
    return 1;
}

int cg_character_pool_generate_pet(cg_character_pool *pool, int number, int enemy_index,
                                    int32_t level, int32_t level_range,
                                    const cg_character_pet_source_context *generation,
                                    const cg_character_pet_creation_context *creation,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_login_state state;
    cg_character_pet_source source;

    if (entry == NULL || entry->state.integers[0] != 1 || !entry->pets_loaded ||
        generation == NULL || creation == NULL || suits == NULL || limits == NULL) return -1;
    if (!cg_character_pet_generate_source(enemy_index, level, level_range,
                                            generation, &state, &source)) return -1;
    return cg_character_pool_create_pet(pool, number, &source, creation,
                                        generation->stats, suits, limits);
}

int cg_character_pool_recalculate_pets(cg_character_pool *pool, int number,
                                        const cg_character_stat_tables *stats,
                                        const cg_suit_table *suits,
                                        const cg_character_suit_limits *limits,
                                        const cg_character_pet_loyalty_context *loyalty,
                                        const cg_character_skill_option_context *riding_options)
{
    return recalculate_pets(pool, number, -1, stats, suits, limits, loyalty, riding_options);
}

int cg_character_pool_recalculate_pet(cg_character_pool *pool, int number, int pet_slot,
                                        const cg_character_stat_tables *stats,
                                        const cg_suit_table *suits,
                                        const cg_character_suit_limits *limits,
                                        const cg_character_pet_loyalty_context *loyalty,
                                        const cg_character_skill_option_context *riding_options)
{
    if (pet_slot < 0 || pet_slot >= 5) return 0;
    return recalculate_pets(pool, number, pet_slot, stats, suits, limits, loyalty, riding_options);
}

int cg_character_pool_advance_levels(cg_character_pool *pool, int number, int pet_slot,
                                        const cg_character_growth_context *growth,
                                        const cg_character_login_calculation_context *calculation,
                                        const cg_character_pet_loyalty_context *loyalty, int *levels)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_loyalty_context current;
    int gained;

    if (entry == NULL || entry->state.integers[0] != 1 || growth == NULL || calculation == NULL ||
        levels == NULL || pet_slot < -1 || pet_slot >= 5) return 0;
    if (pet_slot == -1) {
        if (!cg_character_advance_levels(&entry->state, growth, &gained)) return 0;
        if (gained > 0 && !cg_character_pool_recalculate_login(pool, number, calculation)) return 0;
    } else {
        cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, pet_slot);
        const cg_character_runtime *owner;

        if (pet == NULL || loyalty == NULL ||
            !prepare_pet_loyalty(pool, pet, loyalty, &owner, &current)) return 0;
        if (!cg_character_pet_advance_levels(&pet->pet, owner == NULL ? NULL : &owner->state,
                                                growth, &current, &gained)) return 0;
        if (gained > 0 && !cg_character_pool_recalculate_pet(pool, number, pet_slot,
                calculation->stats, calculation->suits, calculation->limits, loyalty, calculation->riding_options)) return 0;
    }
    *levels = gained;
    return 1;
}

int cg_character_pool_move_inventory(cg_character_pool *pool, int number,
                                        int source, int destination, int32_t quantity,
                                        const cg_character_inventory_move_context *movement,
                                        const cg_character_login_calculation_context *calculation,
                                        const cg_character_pet_loyalty_context *loyalty,
                                        cg_character_inventory_move_result *result)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_inventory_move_context current;
    int changed;
    int riding_level;
    int previous_riding_level = -1;

    if (entry == NULL || movement == NULL || calculation == NULL || result == NULL ||
        (pool->item_access.items == NULL && entry->inventory == NULL) || entry->state.integers[0] != 1 ||
        (entry->work_7d8 != -1 && movement->dismount == NULL)) return -1;
    current = *movement;
    current.character = &entry->state;
    current.jobs = calculation->jobs;
    current.level_limit = entry->level_limit;
    current.crystal_locked = entry->work_7f4 != 0 || entry->work_7f8 != 0;
    if ((source == 7 || destination == 7) &&
        !cg_character_pool_riding_level(pool, number, calculation, &previous_riding_level)) return -1;
    if (pool->item_access.items != NULL) {
        int *slots = pool->item_access.inventory(pool->item_access.context, entry, 0);

        changed = cg_item_pool_move_inventory(pool->item_access.items, slots, entry->inventory_count,
                                                source, destination, quantity, &current, result);
    } else {
        changed = cg_character_inventory_move(entry->inventory, entry->inventory_count,
                                                source, destination, quantity, &current, result);
    }
    if (changed < 0 || (changed == 0 && !result->recalculate)) return changed;
    if (!cg_character_pool_recalculate_login(pool, number, calculation)) return -1;
    if (current.appearance_updated != NULL && !current.appearance_updated(current.notification_context)) return -1;
    if (source == 7 || destination == 7) {
        if (!cg_character_pool_riding_level(pool, number, calculation, &riding_level)) return -1;
        if (riding_level != previous_riding_level && current.riding_level_changed != NULL) {
            current.riding_level_changed(current.notification_context, riding_level);
        }
    }
    if (entry->work_7d8 != -1) {
        if (!cg_character_pool_riding_level(pool, number, calculation, &riding_level)) return -1;
        if (riding_level < 1 && (current.dismount(current.notification_context) != 1 ||
                                entry->work_7d8 != -1)) return -1;
    }
    if ((result->operations & 3u) != 0 && entry->work_698 == 0 &&
        !cg_character_pool_recalculate_pets(pool, number, calculation->stats, calculation->suits,
                                            calculation->limits, loyalty, calculation->riding_options)) return -1;
    if (changed == 0 && current.moved != NULL) current.moved(current.notification_context, -1, -1);
    return changed;
}

typedef struct {
    cg_character_runtime *owner;
    int (*extended)(void *context, cg_character_runtime *owner, int id);
    void *context;
} skill_recipe_context;

int cg_character_pool_learn_extended_recipe(void *context, cg_character_runtime *owner, int id)
{
    cg_character_recipe_extension_context *access = context;
    uint32_t value = 0;
    char key[32];
    int length;
    int status;

    if (access == NULL || access->read == NULL || access->write == NULL || owner == NULL ||
        owner->state.integers[0] != 1 || id < 2048) return 0;
    length = snprintf(key, sizeof(key), "recipe%u", (unsigned)((uint32_t)id >> 5));
    if (length < 0 || (size_t)length >= sizeof(key)) return 0;
    status = access->read(access->context, owner, key, &value);
    if (status != 0 && status != 1) return 0;
    if (status == 0) value = 0;
    value |= UINT32_C(1) << ((uint32_t)id & 31u);
    return access->write(access->context, owner, key, value) == 1;
}

static int skill_learn_recipe(void *context, int id)
{
    skill_recipe_context *access = context;

    if ((uint32_t)id < 2048u) return cg_character_login_learn_recipe(&access->owner->state, id);
    return access->extended != NULL && access->extended(access->context, access->owner, id) == 1;
}

static int skill_techs_changed(const int32_t *left, const int32_t *right, size_t count)
{
    size_t i;
    size_t j;

    for (i = 0; i < count; ++i) {
        if (left[i] < 0) continue;
        for (j = 0; j < count; ++j) if (left[i] == right[j]) break;
        if (j == count) return 1;
    }
    for (i = 0; i < count; ++i) {
        if (right[i] < 0) continue;
        for (j = 0; j < count; ++j) if (right[i] == left[j]) break;
        if (j == count) return 1;
    }
    return 0;
}

int cg_character_pool_refresh_skill_techs(cg_character_pool *pool, int number,
                                            const cg_skill_table *definitions, const cg_job_table *jobs,
                                            const cg_tech_table *techs,
                                            int (*extended_recipe)(void *context, cg_character_runtime *owner, int id),
                                            int (*updated)(void *context, cg_character_runtime *owner, int slot),
                                            void *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    skill_recipe_context recipes = {owner, extended_recipe, context};
    int32_t *ids;
    size_t count;
    size_t i;
    size_t j;
    size_t slots;
    int changed;

    if (owner == NULL || owner->state.integers[0] != 1 || definitions == NULL || jobs == NULL || techs == NULL ||
        (definitions->count != 0 && definitions->entries == NULL) ||
        (jobs->count != 0 && jobs->entries == NULL) || (techs->count != 0 && techs->entries == NULL) ||
        owner->tech_limit < 1 || owner->tech_limit > INT_MAX || owner->skill_count > INT_MAX ||
        owner->tech_limit > SIZE_MAX / sizeof(*ids) ||
        owner->skill_count > SIZE_MAX / sizeof(*ids) / owner->tech_limit ||
        (owner->skill_count != 0 && (owner->skills == NULL || owner->skill_techs == NULL ||
            owner->skill_tech_counts == NULL))) return 0;
    if (owner->skill_count == 0 || owner->state.integers[33] < 1) return 1;
    slots = owner->skill_count;
    if ((size_t)owner->state.integers[33] < slots) slots = (size_t)owner->state.integers[33];
    ids = malloc(owner->tech_limit * sizeof(*ids));
    if (ids == NULL) return 0;
    for (i = 0; i < slots; ++i) {
        int32_t *destination = owner->skill_techs + i * owner->tech_limit;

        for (j = 0; j < owner->tech_limit; ++j) ids[j] = -1;
        if (!cg_character_skill_refresh_techs(&owner->skills[i], definitions, jobs, techs,
                owner->state.integers[50], (int)owner->tech_limit, ids,
                owner->tech_limit, &count, skill_learn_recipe, &recipes)) {
            free(ids);
            return 0;
        }
        changed = skill_techs_changed(destination, ids, owner->tech_limit);
        memcpy(destination, ids, owner->tech_limit * sizeof(*ids));
        owner->skill_tech_counts[i] = count;
        if (changed && updated != NULL && updated(context, owner, (int)i) != 1) {
            free(ids);
            return 0;
        }
    }
    free(ids);
    return 1;
}

int cg_character_pool_load_skills(cg_character_pool *pool, int number, int slot_limit,
                                    const cg_skill_table *definitions, const cg_job_table *jobs,
                                    const cg_skill_exp_table *experience,
                                    const cg_tech_table *techs, int tech_limit)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_skill *skills;
    int32_t *ids;
    size_t *counts;
    size_t i;

    if (entry == NULL || entry->source == NULL || entry->skills != NULL ||
        slot_limit < 1 || tech_limit < 1 || definitions == NULL || jobs == NULL || techs == NULL ||
        (size_t)slot_limit > SIZE_MAX / sizeof(*counts) ||
        (size_t)slot_limit > SIZE_MAX / sizeof(*ids) / (size_t)tech_limit ||
        (definitions->count != 0 && definitions->entries == NULL) ||
        (jobs->count != 0 && jobs->entries == NULL) ||
        (techs->count != 0 && techs->entries == NULL)) return 0;
    if (!cg_character_skills_load(entry->source->skills, slot_limit, &skills)) return 0;
    ids = malloc((size_t)slot_limit * (size_t)tech_limit * sizeof(*ids));
    counts = calloc((size_t)slot_limit, sizeof(*counts));
    if (ids == NULL || counts == NULL) goto failed;
    for (i = 0; i < (size_t)slot_limit * (size_t)tech_limit; ++i) ids[i] = -1;
    if (entry->state.integers[253] != 0) {
        for (i = 0; i < (size_t)slot_limit; ++i) {
            if (!cg_character_skill_prepare(skills + i, definitions, jobs, experience,
                                            entry->state.integers[50])) goto failed;
        }
    }
    for (i = 0; i < (size_t)slot_limit && (int)i < entry->state.integers[33]; ++i) {
        if (skills[i].id == -1) continue;
        if (!cg_character_skill_techs(skills + i, definitions, jobs, techs,
                entry->state.integers[50], tech_limit, ids + i * (size_t)tech_limit,
                (size_t)tech_limit, counts + i)) goto failed;
    }
    entry->skills = skills;
    entry->skill_count = (size_t)slot_limit;
    entry->skill_techs = ids;
    entry->skill_tech_counts = counts;
    entry->tech_limit = (size_t)tech_limit;
    return 1;

failed:
    free(counts);
    free(ids);
    free(skills);
    return 0;
}

static int load_numbered_inventory(cg_character_pool *pool, cg_character_runtime *owner,
                                    int bank, int maximum_items)
{
    cg_character_inventory_entry *view;
    int *numbers;
    size_t count;
    size_t i;

    if (!cg_item_pool_load_inventory(pool->item_access.items, owner->source->items, bank,
            owner->state.integers[bank ? 244 : 32], maximum_items, &numbers, &count)) return 0;
    view = count <= SIZE_MAX / sizeof(*view) ? calloc(count, sizeof(*view)) : NULL;
    if (view == NULL) goto failed;
    for (i = 0; i < count; ++i) {
        cg_character_inventory_entry *item = cg_item_pool_get(pool->item_access.items, numbers[i]);

        if (item == NULL) continue;
        cg_character_item_prepare_login(&item->item);
        cg_item_pool_set_owner(pool->item_access.items, numbers[i], owner->number);
    }
    if (!cg_item_pool_inventory_view(pool->item_access.items, numbers, count, bank, view)) {
        free(view);
        goto failed;
    }
    if (bank) {
        owner->bank_inventory_numbers = numbers;
        owner->bank_inventory = view;
        owner->bank_inventory_count = count;
    } else {
        owner->inventory_numbers = numbers;
        owner->inventory = view;
        owner->inventory_count = count;
    }
    return 1;

failed:
    cg_item_pool_clear_inventory(pool->item_access.items, numbers, count);
    free(numbers);
    return 0;
}

int cg_character_pool_load_inventory(cg_character_pool *pool, int number, int maximum_items)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *inventory;
    size_t count;
    size_t i;

    if (entry == NULL || entry->source == NULL || entry->inventory != NULL) return 0;
    if (pool->item_slots_owned) return load_numbered_inventory(pool, entry, 0, maximum_items);
    if (!cg_character_inventory_load(entry->source->items, entry->state.integers[32],
                                        maximum_items, &inventory, &count)) return 0;
    for (i = 0; i < count; ++i) {
        if (inventory[i].present) cg_character_item_prepare_login(&inventory[i].item);
    }
    entry->inventory = inventory;
    entry->inventory_count = count;
    return 1;
}

int cg_character_pool_load_bank_inventory(cg_character_pool *pool, int number, int maximum_items)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *inventory;
    size_t count;
    size_t i;

    if (entry == NULL || entry->source == NULL || entry->bank_inventory != NULL) return 0;
    if (pool->item_slots_owned) return load_numbered_inventory(pool, entry, 1, maximum_items);
    if (!cg_character_bank_inventory_load(entry->source->items, entry->state.integers[244],
                                            maximum_items, &inventory, &count)) return 0;
    for (i = 0; i < count; ++i) {
        if (inventory[i].present) cg_character_item_prepare_login(&inventory[i].item);
    }
    entry->bank_inventory = inventory;
    entry->bank_inventory_count = count;
    return 1;
}

int cg_character_pool_initialize_inventory(cg_character_pool *pool, int number, int bank,
                                            const cg_character_item_factory *factory)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *view;
    int *numbers = NULL;
    size_t count;
    size_t i;

    if (owner == NULL || (bank != 0 && bank != 1) || factory == NULL ||
        factory->random == NULL || factory->lottery == NULL) return 0;
    view = bank ? owner->bank_inventory : owner->inventory;
    count = bank ? owner->bank_inventory_count : owner->inventory_count;
    if (view == NULL) return 0;
    if (pool->item_access.items != NULL) {
        numbers = pool->item_access.inventory(pool->item_access.context, owner, bank);
        if (numbers == NULL) return 0;
    }
    for (i = 0; i < count; ++i) {
        cg_character_inventory_entry *entry = cg_character_pool_inventory_item(pool, number, bank, (int)i);
        int initialized;

        if (entry == NULL) continue;
        if (memchr(entry->item.strings[5], '\0', sizeof(entry->item.strings[5])) == NULL) return 0;
        if (entry->item.strings[5][0] == '\0') initialized = 1;
        else if (factory->initialize != NULL) {
            initialized = factory->initialize(factory->initialize_context, entry->item.strings[5], &entry->item);
        } else {
            initialized = cg_character_item_initialize(&entry->item, factory->lottery,
                                                        factory->random, factory->random_context);
        }
        if (!initialized) {
            if (numbers != NULL) {
                int item = numbers[i];

                numbers[i] = -1;
                cg_item_pool_set_owner(pool->item_access.items, item, -1);
                cg_item_pool_release(pool->item_access.items, item);
            }
            memset(view + i, 0, sizeof(*view));
        } else if (entry != view + i) {
            view[i] = *entry;
        }
    }
    return 1;
}

int cg_character_pool_load_storage2_inventory(cg_character_pool *pool, int number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *inventory;
    int *numbers = NULL;
    size_t count;
    size_t i;

    if (owner == NULL || owner->source == NULL || owner->storage2_inventory != NULL) return 0;
    if (pool->item_access.items == NULL) {
        if (!cg_character_storage2_inventory_load(owner->source->items, &inventory, &count)) return 0;
    } else {
        if (!cg_item_pool_load_inventory(pool->item_access.items, owner->source->items, 2, 20, 20,
                                            &numbers, &count)) return 0;
        inventory = calloc(count, sizeof(*inventory));
        if (inventory == NULL) goto failed;
        if (!cg_item_pool_inventory_view(pool->item_access.items, numbers, count, 2, inventory)) {
            free(inventory);
            goto failed;
        }
        for (i = 0; i < count; ++i) {
            if (inventory[i].present) cg_item_pool_set_owner(pool->item_access.items, numbers[i], number);
        }
    }
    owner->storage2_inventory = inventory;
    owner->storage2_inventory_numbers = numbers;
    owner->storage2_inventory_count = count;
    return 1;

failed:
    cg_item_pool_clear_inventory(pool->item_access.items, numbers, count);
    free(numbers);
    return 0;
}

int cg_character_pool_restore_house_items(cg_character_pool *pool, int number, int floor,
                                          uint32_t now, const cg_character_item_ground_context *ground)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_item_ground_context placement = {0};
    int placed[20];
    size_t count;

    if (owner == NULL || ground == NULL || floor <= 0) return 0;
    count = owner->storage2_inventory_count;
    if (count > sizeof(placed) / sizeof(*placed)) return 0;
    if (owner->storage2_inventory_numbers == NULL) return count == 0;
    for (size_t i = 0; i < count; ++i) placed[i] = -1;
    for (size_t i = 0; i < count; ++i) {
        int item_number = owner->storage2_inventory_numbers[i];
        const cg_character_inventory_entry *entry;

        if (item_number < 0) continue;
        entry = cg_item_pool_get(pool->item_access.items, item_number);
        if (entry == NULL || cg_item_pool_object(pool->item_access.items, item_number) != -1) goto rollback;
        placed[i] = cg_character_pool_place_item(pool, item_number, 3, floor,
                                               entry->item.fields[75], entry->item.fields[76], now, &placement);
        if (placed[i] < 0) goto rollback;
    }
    for (size_t i = 0; i < count; ++i) {
        if (placed[i] < 0) continue;
        cg_item_pool_set_owner(pool->item_access.items, owner->storage2_inventory_numbers[i], -1);
        owner->storage2_inventory_numbers[i] = -1;
        memset(owner->storage2_inventory + i, 0, sizeof(*owner->storage2_inventory));
        if (ground->object_updated != NULL) {
            ground->object_updated(ground->notification_context, cg_map_objects_get(pool->objects, placed[i]));
        }
    }
    return 1;

rollback:
    for (size_t i = 0; i < count; ++i) {
        if (placed[i] < 0) continue;
        cg_map_objects_remove(pool->objects, placed[i]);
        cg_item_pool_set_object(pool->item_access.items, owner->storage2_inventory_numbers[i], -1);
    }
    return 0;
}

cg_character_inventory_entry *cg_character_pool_storage2_item(cg_character_pool *pool, int number, int slot)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL || slot < 0 || slot >= 20 || (size_t)slot >= owner->storage2_inventory_count ||
        owner->storage2_inventory == NULL) return NULL;
    if (owner->storage2_inventory_numbers != NULL) {
        return cg_item_pool_get(pool->item_access.items, owner->storage2_inventory_numbers[slot]);
    }
    return owner->storage2_inventory[slot].present ? owner->storage2_inventory + slot : NULL;
}

int cg_character_pool_build_trade_targets(cg_character_pool *pool, int number, size_t *count)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *leader;
    size_t used = 0;
    size_t i;
    unsigned direction;
    int distance;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL || count == NULL) return 0;
    *count = 0;
    for (i = 0; i < 10; ++i) owner->item_targets[i] = -1;
    leader = owner->work_82c == 1 ? owner : owner->work_82c == 2 ?
                cg_character_pool_get(pool, owner->party_members[0]) : NULL;
    if (leader != NULL) {
        for (i = 0; i < 5; ++i) {
            cg_character_runtime *member = cg_character_pool_get(pool, leader->party_members[i]);

            if (member != NULL && member != owner && (member->state.data_flags & 0x80u) != 0 &&
                member->work_698 == 0) owner->item_targets[used++] = member->number;
        }
    }
    direction = (uint32_t)owner->state.integers[7] & 7u;
    for (distance = 1; distance <= 2 && used < 10; ++distance) {
        int x = walk_signed_coordinate((uint32_t)owner->state.integers[5] +
                                        (uint32_t)(offsets[direction][0] * distance));
        int y = walk_signed_coordinate((uint32_t)owner->state.integers[6] +
                                        (uint32_t)(offsets[direction][1] * distance));
        const cg_map_object *object = cg_map_objects_first(pool->objects,
                    (unsigned)owner->state.integers[3], owner->state.integers[4], x, y);
        size_t examined = 0;

        while (object != NULL && examined < 20 && used < 10) {
            if (object->fields[0] == 1) {
                cg_character_runtime *target = cg_character_pool_get(pool, object->fields[1]);

                if (target != NULL && target->state.integers[0] == 1 &&
                    !cg_character_pool_same_party(pool, number, target->number) &&
                    (target->state.data_flags & 0x80u) != 0 && target->work_698 == 0 &&
                    (target->other_flags & 0x40u) == 0 && (distance == 1 ||
                    (cg_character_position_in_front(&owner->state, &target->state, 2) &&
                     ((uint32_t)target->state.integers[7] & 7u) == ((direction + 4u) & 7u)))) {
                    owner->item_targets[used++] = target->number;
                }
            }
            ++examined;
            object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                        cg_map_objects_get(pool->objects, (int)object->next);
        }
    }
    *count = used;
    return 1;
}

void cg_character_trade_reset(cg_character_trade_state *trade)
{
    size_t i;

    if (trade == NULL) return;
    trade->partner_fd = -1;
    trade->gold = 0;
    trade->phase = 0;
    for (i = 0; i < 20; ++i) trade->items[i] = -1;
    for (i = 0; i < 5; ++i) trade->pets[i] = -1;
}

int cg_character_pool_trade_reachable(cg_character_pool *pool, int number, int target)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *other = cg_character_pool_get(pool, target);
    unsigned direction;
    int distance;

    if (owner == NULL || other == NULL || other->state.integers[0] != 1) return 0;
    if (cg_character_pool_same_party(pool, number, target)) return 1;
    if (owner->state.integers[3] == other->state.integers[3] &&
        owner->state.integers[4] == other->state.integers[4]) {
        int32_t x = walk_signed_coordinate((uint32_t)owner->state.integers[5] - (uint32_t)other->state.integers[5]);
        int32_t y = walk_signed_coordinate((uint32_t)owner->state.integers[6] - (uint32_t)other->state.integers[6]);

        if (x < 0) x = walk_signed_coordinate(0u - (uint32_t)x);
        if (y < 0) y = walk_signed_coordinate(0u - (uint32_t)y);
        if ((x > y ? x : y) < 2) return 1;
        direction = (uint32_t)owner->state.integers[7] & 7u;
        for (distance = 1; distance <= 2; ++distance) {
            uint32_t facing_x = (uint32_t)owner->state.integers[5] + (uint32_t)(offsets[direction][0] * distance);
            uint32_t facing_y = (uint32_t)owner->state.integers[6] + (uint32_t)(offsets[direction][1] * distance);

            if (facing_x == (uint32_t)other->state.integers[5] && facing_y == (uint32_t)other->state.integers[6] &&
                (((uint32_t)other->state.integers[7] & 7u) == ((direction + 4u) & 7u))) return 1;
        }
    }
    cg_character_trade_reset(&owner->trade);
    cg_character_trade_reset(&other->trade);
    return 0;
}

int cg_character_pool_begin_trade(cg_character_pool *pool, int number, int target,
                                    int32_t requester_fd, int32_t target_fd)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *other = cg_character_pool_get(pool, target);

    if (owner == NULL || other == NULL || requester_fd < 0 || target_fd < 0 ||
        owner->state.integers[0] != 1 || other->state.integers[0] != 1) return -1;
    if ((other->state.data_flags & 0x80u) == 0 || owner->work_698 != 0 || other->work_698 != 0) return 0;
    if (other->trade.partner_fd > 0) return 2;
    if (!cg_character_pool_trade_reachable(pool, number, target)) return 0;
    cg_character_trade_reset(&owner->trade);
    cg_character_trade_reset(&other->trade);
    owner->trade.partner_fd = target_fd;
    other->trade.partner_fd = requester_fd;
    return 1;
}

int cg_character_pool_prepare_trade_offer(cg_character_pool *pool, int number, int target,
                                            int32_t requester_fd, int32_t target_fd)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *other = cg_character_pool_get(pool, target);
    size_t i;

    if (owner == NULL || other == NULL || owner->state.integers[0] != 1 ||
        other->state.integers[0] != 1 || requester_fd < 0 || target_fd < 0) return -1;
    if (!cg_character_pool_trade_reachable(pool, number, target)) return 0;
    if (owner->work_698 != 0 || other->work_698 != 0 ||
        owner->trade.partner_fd != target_fd || other->trade.partner_fd != requester_fd) return 0;
    for (i = 0; i < 20; ++i) owner->trade.items[i] = -1;
    for (i = 0; i < 5; ++i) owner->trade.pets[i] = -1;
    owner->trade.gold = 0;
    return 1;
}

int cg_character_pool_trade_offer_item(cg_character_pool *pool, int number, int slot, size_t *count)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_inventory_entry *entry;
    int physical;

    if (owner == NULL || count == NULL || *count >= 20) return -1;
    if (slot < 8 || slot > 27) return -1;
    physical = walk_signed_coordinate((uint32_t)slot + (uint32_t)owner->inventory_page * 20u);
    entry = cg_character_pool_inventory_item(pool, number, 0, physical);
    if (entry == NULL || entry->item.fields[52] != 0 || entry->item.fields[53] != 0 ||
        entry->item.fields[54] == 0) return 0;
    owner->trade.items[(*count)++] = physical;
    return 1;
}

int cg_character_pool_trade_offer_pet(cg_character_pool *pool, int number, int target, int slot, size_t *count)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *other = cg_character_pool_get(pool, target);
    const cg_character_pet_slot *pet;
    int32_t difference;

    if (owner == NULL || other == NULL || count == NULL || *count >= 5 ||
        owner->state.integers[0] != 1 || other->state.integers[0] != 1) return -1;
    pet = cg_character_pool_pet(pool, number, 0, slot);
    if (pet == NULL) return 0;
    difference = walk_signed_coordinate((uint32_t)pet->pet.fields[8] -
                                        (uint32_t)other->state.integers[8]);
    if (difference >= 6) return 2;
    owner->trade.pets[(*count)++] = slot;
    return 1;
}

int cg_character_pool_finish_trade_offer(cg_character_pool *pool, int number, int32_t gold)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int32_t offered = gold < 0 ? 0 : gold;

    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (owner->state.integers[54] < offered) offered = owner->state.integers[54];
    if (offered > 0) owner->trade.gold = offered;
    owner->trade.phase = 1;
    return 1;
}

int cg_character_pool_confirm_trade(cg_character_pool *pool, int number, int target,
                                    int32_t requester_fd, int32_t target_fd, int *changed, int *ready)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *other = cg_character_pool_get(pool, target);

    if (changed == NULL || ready == NULL) return -1;
    *changed = 0;
    *ready = 0;
    if (owner == NULL || other == NULL || owner->state.integers[0] != 1 ||
        other->state.integers[0] != 1 || requester_fd < 0 || target_fd < 0) return -1;
    if (!cg_character_pool_trade_reachable(pool, number, target)) return 0;
    if (owner->trade.partner_fd != target_fd || other->trade.partner_fd != requester_fd ||
        owner->work_698 != 0 || other->work_698 != 0) return 0;
    if (owner->trade.phase != 1) return 1;
    owner->trade.phase = 2;
    *changed = 1;
    *ready = other->trade.phase == 2;
    return 1;
}

int cg_character_pool_trade_gold_precheck(cg_character_pool *pool, int number, int target, int32_t limit)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *other = cg_character_pool_get(pool, target);
    int32_t maximum = walk_signed_coordinate((uint32_t)limit * 10000u);
    int32_t owner_gold;
    int32_t other_gold;

    if (owner == NULL || other == NULL || owner->state.integers[0] != 1 || other->state.integers[0] != 1) return -1;
    if (owner->state.integers[54] < owner->trade.gold || other->state.integers[54] < other->trade.gold) return 0;
    owner_gold = walk_signed_coordinate((uint32_t)owner->state.integers[54] -
                                        (uint32_t)owner->trade.gold + (uint32_t)other->trade.gold);
    other_gold = walk_signed_coordinate((uint32_t)other->state.integers[54] -
                                        (uint32_t)other->trade.gold + (uint32_t)owner->trade.gold);
    return owner_gold <= maximum && other_gold <= maximum;
}

int cg_character_pool_exchange_trade_gold(cg_character_pool *pool, int number, int target,
                                            int32_t limit, cg_character_trade_gold_result *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *other = cg_character_pool_get(pool, target);
    cg_character_trade_gold_result pending;
    int32_t maximum = walk_signed_coordinate((uint32_t)limit * 10000u);
    int32_t combined;

    if (owner == NULL || other == NULL || out == NULL ||
        owner->state.integers[0] != 1 || other->state.integers[0] != 1) return -1;
    pending.before[0] = owner->state.integers[54];
    pending.before[1] = other->state.integers[54];
    pending.offered[0] = pending.before[0] <= owner->trade.gold ? pending.before[0] : owner->trade.gold;
    pending.offered[1] = pending.before[1] <= other->trade.gold ? pending.before[1] : other->trade.gold;
    owner->state.integers[54] = walk_signed_coordinate((uint32_t)pending.before[0] - (uint32_t)pending.offered[0]);
    other->state.integers[54] = walk_signed_coordinate((uint32_t)other->state.integers[54] -
                                                    (uint32_t)pending.offered[1]);
    combined = walk_signed_coordinate((uint32_t)owner->state.integers[54] + (uint32_t)pending.offered[1]);
    owner->state.integers[54] = combined;
    if (combined > maximum) {
        other->state.integers[54] = walk_signed_coordinate((uint32_t)other->state.integers[54] +
                                                            (uint32_t)combined - (uint32_t)maximum);
        owner->state.integers[54] = maximum;
    }
    combined = walk_signed_coordinate((uint32_t)other->state.integers[54] + (uint32_t)pending.offered[0]);
    other->state.integers[54] = combined;
    if (combined > maximum) {
        owner->state.integers[54] = walk_signed_coordinate((uint32_t)owner->state.integers[54] +
                                                            (uint32_t)combined - (uint32_t)maximum);
        other->state.integers[54] = maximum;
    }
    pending.after[0] = owner->state.integers[54];
    pending.after[1] = other->state.integers[54];
    *out = pending;
    return 1;
}

static int inventory_slot_empty(cg_character_pool *pool, cg_character_runtime *owner, int slot)
{
    if (slot < 0 || (size_t)slot >= owner->inventory_count) return 0;
    if (pool->item_access.items != NULL) {
        int *slots = pool->item_access.inventory(pool->item_access.context, owner, 0);

        return slots != NULL && slots[slot] < 0;
    }
    return cg_character_pool_inventory_item(pool, owner->number, 0, slot) == NULL;
}

int cg_character_pool_trade_item_precheck(cg_character_pool *pool, int number, int target,
                                            int maximum_items, cg_character_trade_item_plan *out)
{
    cg_character_runtime *characters[2];
    cg_character_trade_item_plan pending = {0};
    size_t side;
    size_t i;

    characters[0] = cg_character_pool_get(pool, number);
    characters[1] = cg_character_pool_get(pool, target);
    if (out == NULL || maximum_items < 1 || characters[0] == NULL || characters[1] == NULL ||
        characters[0]->state.integers[0] != 1 || characters[1]->state.integers[0] != 1) return -1;
    for (side = 0; side < 2; ++side) {
        cg_character_runtime *owner = characters[side];

        for (i = 0; i < 20; ++i) pending.slots[side][i] = -1;
        for (i = 0; i < 20; ++i) {
            int slot = owner->trade.items[i];
            const cg_character_inventory_entry *entry;

            if (slot == -1) break;
            if (slot < 0 || slot >= maximum_items) continue;
            entry = cg_character_pool_inventory_item(pool, owner->number, 0, slot);
            if (entry == NULL || entry->item.fields[52] != 0 || entry->item.fields[53] != 0 ||
                entry->item.fields[54] == 0) continue;
            pending.slots[side][pending.count[side]++] = slot;
        }
    }
    for (side = 0; side < 2; ++side) {
        cg_character_runtime *owner = characters[side];
        int limit = owner->state.integers[32] < maximum_items ? owner->state.integers[32] : maximum_items;
        size_t empty = 0;

        if (pending.count[1 - side] == 0) continue;
        if (limit > 8 && (owner->inventory == NULL || (size_t)limit > owner->inventory_count)) return -1;
        for (i = 8; i < (size_t)(limit < 0 ? 0 : limit); ++i) {
            if (inventory_slot_empty(pool, owner, (int)i)) ++empty;
        }
        if (empty + pending.count[side] < pending.count[1 - side]) return 0;
    }
    *out = pending;
    return 1;
}

int cg_character_pool_exchange_trade_items(cg_character_pool *pool, int number, int target,
                                            const cg_character_trade_item_context *context)
{
    cg_character_runtime *characters[2];
    cg_character_trade_item_plan plan;
    int numbers[2][20];
    int changed[2][20];
    size_t changed_count[2] = {0, 0};
    int recalculate[2] = {0, 0};
    size_t side;
    size_t i;
    int result;

    if (context == NULL || context->number == NULL || context->item == NULL ||
        context->detach == NULL || context->attach == NULL || context->audit == NULL || context->updated == NULL) return -1;
    result = cg_character_pool_trade_item_precheck(pool, number, target, context->maximum_items, &plan);
    if (result != 1) return result;
    characters[0] = cg_character_pool_get(pool, number);
    characters[1] = cg_character_pool_get(pool, target);
    for (side = 0; side < 2; ++side) {
        for (i = 0; i < plan.count[side]; ++i) {
            numbers[side][i] = context->number(context->context, characters[side], plan.slots[side][i]);
            if (numbers[side][i] < 1 || context->item(context->context, numbers[side][i]) == NULL) return -1;
        }
    }
    for (side = 0; side < 2; ++side) {
        for (i = 0; i < plan.count[side]; ++i) {
            if (cg_character_pool_inventory_item(pool, characters[side]->number, 0, plan.slots[side][i]) != NULL &&
                !context->detach(context->context, characters[side], plan.slots[side][i], numbers[side][i])) return -1;
            changed[side][changed_count[side]++] = plan.slots[side][i];
            context->audit(context->context, characters[side], numbers[side][i], 0);
        }
    }
    for (side = 0; side < 2; ++side) {
        size_t recipient = 1 - side;
        cg_character_runtime *owner = characters[recipient];
        int limit = owner->state.integers[32] < context->maximum_items ?
                        owner->state.integers[32] : context->maximum_items;

        for (i = 0; i < plan.count[side]; ++i) {
            int64_t start = (int64_t)owner->inventory_page * 20 + 8;
            int destination = -1;
            int slot;
            const cg_character_item *item;
            size_t j;

            if (start >= 0 && start < limit) {
                for (slot = (int)start; slot < limit; ++slot) {
                    if (inventory_slot_empty(pool, owner, slot)) { destination = slot; break; }
                }
            }
            if (destination < 0) {
                for (slot = 8; slot < limit; ++slot) {
                    if (inventory_slot_empty(pool, owner, slot)) { destination = slot; break; }
                }
            }
            if (destination < 0) break;
            if (!context->attach(context->context, owner, destination, numbers[side][i])) return -1;
            context->audit(context->context, owner, numbers[side][i], 1);
            item = context->item(context->context, numbers[side][i]);
            if (item == NULL || item->fields[63] == 0 || item->fields[16] == 0) recalculate[recipient] = 1;
            for (j = 0; j < changed_count[recipient] && changed[recipient][j] != destination; ++j) {}
            if (j == changed_count[recipient] && changed_count[recipient] < 20) {
                changed[recipient][changed_count[recipient]++] = destination;
            }
        }
    }
    for (side = 0; side < 2; ++side) {
        if (changed_count[side] != 0 || recalculate[side]) {
            context->updated(context->context, characters[side], changed[side], changed_count[side], recalculate[side]);
        }
    }
    return 1;
}

int cg_character_pool_trade_pet_precheck(cg_character_pool *pool, int number, int target,
                                            cg_character_trade_pet_plan *out)
{
    cg_character_runtime *characters[2];
    cg_character_trade_pet_plan pending = {0};
    size_t side;
    size_t i;

    characters[0] = cg_character_pool_get(pool, number);
    characters[1] = cg_character_pool_get(pool, target);
    if (out == NULL || characters[0] == NULL || characters[1] == NULL ||
        characters[0]->state.integers[0] != 1 || characters[1]->state.integers[0] != 1 ||
        !characters[0]->pets_loaded || !characters[1]->pets_loaded) return -1;
    pending.rejected_side = -1;
    pending.rejected_slot = -1;
    for (side = 0; side < 2; ++side) {
        for (i = 0; i < 5; ++i) pending.slots[side][i] = -1;
    }
    for (side = 0; side < 2; ++side) {
        cg_character_runtime *owner = characters[side];
        cg_character_runtime *recipient = characters[1 - side];

        for (i = 0; i < 5; ++i) {
            int slot = owner->trade.pets[i];
            const cg_character_pet_slot *pet;
            int32_t difference;

            if (slot < 0) break;
            pet = cg_character_pool_pet(pool, owner->number, 0, slot);
            if (pet == NULL) continue;
            difference = walk_signed_coordinate((uint32_t)pet->pet.fields[8] -
                                                (uint32_t)recipient->state.integers[8]);
            if (difference > 5) {
                pending.rejected_side = (int)side;
                pending.rejected_slot = slot;
                *out = pending;
                return 0;
            }
            pending.slots[side][pending.count[side]++] = slot;
        }
    }
    for (side = 0; side < 2; ++side) {
        size_t empty = 0;

        for (i = 0; i < 5; ++i) {
            if (pet_slot_empty(pool, characters[side]->number, 0, (int)i)) ++empty;
        }
        if (empty + pending.count[side] < pending.count[1 - side]) {
            *out = pending;
            return 0;
        }
    }
    *out = pending;
    return 1;
}

int cg_character_pool_exchange_trade_pets(cg_character_pool *pool, int number, int target,
                                            const cg_character_trade_pet_context *context)
{
    cg_character_runtime *characters[2];
    cg_character_trade_pet_plan plan;
    int numbers[2][5];
    int changed[2][5];
    size_t changed_count[2] = {0, 0};
    size_t side;
    size_t i;
    int result;

    if (context == NULL || context->pet == NULL || context->detach == NULL || context->attach == NULL ||
        context->recall == NULL || context->dismount == NULL || context->recalculate == NULL ||
        context->battle_updated == NULL || context->appearance_updated == NULL ||
        context->audit == NULL || context->updated == NULL) return -1;
    result = cg_character_pool_trade_pet_precheck(pool, number, target, &plan);
    if (result != 1) return result;
    characters[0] = cg_character_pool_get(pool, number);
    characters[1] = cg_character_pool_get(pool, target);
    for (side = 0; side < 2; ++side) {
        for (i = 0; i < plan.count[side]; ++i) {
            const cg_character_pet_slot *pet = cg_character_pool_pet(pool, characters[side]->number,
                                                                        0, plan.slots[side][i]);

            if (pet == NULL) return -1;
            numbers[side][i] = pet->number;
            if (numbers[side][i] < 0 || context->pet(context->context, numbers[side][i]) == NULL) return -1;
        }
    }
    for (side = 0; side < 2; ++side) {
        cg_character_runtime *owner = characters[side];

        for (i = 0; i < plan.count[side]; ++i) {
            int slot = plan.slots[side][i];
            cg_character_pet_slot *pet = context->pet(context->context, numbers[side][i]);

            if (pet == NULL) return -1;
            changed[side][changed_count[side]++] = slot;
            context->audit(context->context, owner, pet, 0);
            if (pet->pet.fields[70] == 3 && !context->recall(context->context, owner, slot)) return -1;
            if (owner->work_7d8 == slot && (!context->dismount(context->context, owner) || owner->work_7d8 == slot)) return -1;
            if (!pet_slot_empty(pool, owner->number, 0, slot) &&
                !context->detach(context->context, owner, slot, numbers[side][i])) return -1;
            if (owner->state.integers[64] == slot) {
                owner->state.integers[64] = -1;
                context->battle_updated(context->notification_context == NULL ? context->context : context->notification_context,
                                            owner, slot);
            }
            if (owner->display_pet == slot) {
                owner->display_pet = -1;
                context->appearance_updated(context->notification_context == NULL ? context->context : context->notification_context,
                                                owner);
            }
        }
    }
    for (side = 0; side < 2; ++side) {
        size_t recipient = 1 - side;
        cg_character_runtime *owner = characters[recipient];

        for (i = 0; i < plan.count[side]; ++i) {
            int destination = context->attach(context->context, owner, numbers[side][i]);
            cg_character_pet_slot *pet;
            size_t j;

            if (destination < 0) break;
            if (destination >= 5) return -1;
            pet = context->pet(context->context, numbers[side][i]);
            if (pet == NULL || !context->recalculate(context->context, pet)) return -1;
            pet->pet.fields[70] = 0;
            context->audit(context->context, owner, pet, 1);
            if (pet->pet.strings[2][0] != '\0') {
                memcpy(pet->pet.strings[2], owner->state.cdkey, sizeof(pet->pet.strings[2]));
                pet->pet.strings[2][sizeof(pet->pet.strings[2]) - 1] = '\0';
            }
            for (j = 0; j < changed_count[recipient] && changed[recipient][j] != destination; ++j) {}
            if (j == changed_count[recipient] && changed_count[recipient] < 5) {
                changed[recipient][changed_count[recipient]++] = destination;
            }
        }
    }
    for (side = 0; side < 2; ++side) {
        if (changed_count[side] != 0) {
            context->updated(context->notification_context == NULL ? context->context : context->notification_context,
                                characters[side], changed[side], changed_count[side]);
        }
    }
    return 1;
}

int cg_character_trade_commit_context_valid(const cg_character_trade_commit_context *context)
{
    const cg_character_trade_item_context *items;
    const cg_character_trade_pet_context *pets;

    if (context == NULL || context->items == NULL || context->pets == NULL ||
        context->rejected == NULL || context->gold_audit == NULL || context->gold_updated == NULL ||
        context->completed == NULL) return 0;
    items = context->items;
    pets = context->pets;
    return items->maximum_items > 0 && items->number != NULL && items->item != NULL &&
            items->detach != NULL && items->attach != NULL && items->audit != NULL && items->updated != NULL &&
            pets->pet != NULL && pets->detach != NULL && pets->attach != NULL && pets->recall != NULL &&
            pets->dismount != NULL && pets->recalculate != NULL && pets->battle_updated != NULL &&
            pets->appearance_updated != NULL && pets->audit != NULL && pets->updated != NULL;
}

int cg_character_pool_commit_trade(cg_character_pool *pool, int number, int target,
                                    const cg_character_trade_commit_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *other = cg_character_pool_get(pool, target);
    cg_character_trade_item_plan items;
    cg_character_trade_pet_plan pets;
    cg_character_trade_gold_result gold;
    int result;
    int success = 0;

    if (owner == NULL || other == NULL || !cg_character_trade_commit_context_valid(context) ||
        owner->state.integers[0] != 1 || other->state.integers[0] != 1 ||
        owner->trade.phase != 2 || other->trade.phase != 2) return -1;
    result = cg_character_pool_trade_item_precheck(pool, number, target, context->items->maximum_items, &items);
    if (result < 0) return -1;
    if (result == 0) {
        context->rejected(context->context, owner, other, NULL);
        goto completed;
    }
    result = cg_character_pool_trade_pet_precheck(pool, number, target, &pets);
    if (result < 0) return -1;
    if (result == 0) {
        context->rejected(context->context, owner, other, &pets);
        goto completed;
    }
    result = cg_character_pool_trade_gold_precheck(pool, number, target, context->gold_limit);
    if (result < 0) return -1;
    if (result == 0) {
        context->rejected(context->context, owner, other, NULL);
        goto completed;
    }
    result = cg_character_pool_exchange_trade_items(pool, number, target, context->items);
    if (result < 0) return -1;
    if (result == 0) goto completed;
    result = cg_character_pool_exchange_trade_pets(pool, number, target, context->pets);
    if (result < 0) return -1;
    if (result == 0) goto completed;
    if (cg_character_pool_exchange_trade_gold(pool, number, target, context->gold_limit, &gold) != 1) return -1;
    if (gold.before[0] != gold.after[0]) context->gold_audit(context->context, owner, gold.before[0], gold.after[0]);
    if (gold.before[1] != gold.after[1]) context->gold_audit(context->context, other, gold.before[1], gold.after[1]);
    if (gold.offered[0] != 0 || gold.offered[1] != 0) {
        context->gold_updated(context->context, owner);
        context->gold_updated(context->context, other);
    }
    success = 1;

completed:
    cg_character_trade_reset(&owner->trade);
    cg_character_trade_reset(&other->trade);
    context->completed(context->context, owner, other, success);
    return success;
}

static int trade_offer_integer(const char **cursor, size_t capacity, int32_t *out)
{
    const char *text = *cursor;
    const char *end;
    const char *limit;
    uint32_t value = 0;
    int negative = 0;

    if (text == NULL) return 0;
    end = strchr(text, '|');
    limit = end == NULL ? text + strlen(text) : end;
    *cursor = end == NULL ? NULL : end + 1;
    if ((size_t)(limit - text) >= capacity) limit = text + capacity - 1;
    while (text < limit && isspace((unsigned char)*text)) ++text;
    if (text < limit && (*text == '-' || *text == '+')) negative = *text++ == '-';
    while (text < limit && *text >= '0' && *text <= '9') value = value * 10u + (unsigned)(*text++ - '0');
    *out = walk_signed_coordinate(negative ? 0u - value : value);
    return 1;
}

int cg_character_pool_trade_offer(cg_character_pool *pool, int number, int target,
                                    int32_t requester_fd, int32_t target_fd,
                                    const char *items, const char *pets, int32_t gold,
                                    const cg_character_trade_offer_context *context)
{
    cg_character_runtime *owner;
    cg_character_runtime *recipient;
    const char *cursor;
    size_t count = 0;
    int32_t slot;
    int32_t display;
    int result;

    if (items == NULL || pets == NULL || context == NULL || context->item == NULL || context->items_completed == NULL ||
        context->pet == NULL || context->completed == NULL) return -1;
    result = cg_character_pool_prepare_trade_offer(pool, number, target, requester_fd, target_fd);
    if (result != 1) return result;
    owner = cg_character_pool_get(pool, number);
    recipient = cg_character_pool_get(pool, target);
    cursor = *items == '\0' ? NULL : items;
    while (trade_offer_integer(&cursor, 128, &slot)) {
        if (slot < 8 || slot > 27) return 0;
        if (!trade_offer_integer(&cursor, 1024, &display)) break;
        result = cg_character_pool_trade_offer_item(pool, number, slot, &count);
        if (result < 0) return -1;
        if (result == 1 && !context->item(context->context, owner, owner->trade.items[count - 1], display)) return -1;
    }
    if (!context->items_completed(context->context)) return -1;
    count = 0;
    cursor = *pets == '\0' ? NULL : pets;
    while (trade_offer_integer(&cursor, 128, &slot)) {
        if (!trade_offer_integer(&cursor, 1024, &display)) break;
        result = cg_character_pool_trade_offer_pet(pool, number, target, slot, &count);
        if (result < 0) return -1;
        if (result != 0 && !context->pet(context->context, owner, recipient, slot, display, result == 1)) return -1;
    }
    if (!cg_character_pool_finish_trade_offer(pool, number, gold)) return -1;
    return context->completed(context->context, owner) ? 1 : -1;
}

static int bank_batch_selected(int32_t mask, size_t index)
{
    return index >= 31 ? mask < 0 : (((uint32_t)mask >> index) & 1u) != 0;
}

int cg_character_pool_bank_batch_precheck(cg_character_pool *pool, int number,
                                            const cg_character_bank_batch_request *request,
                                            int32_t carried_limit, int32_t bank_limit)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int32_t carried_maximum = walk_signed_coordinate((uint32_t)carried_limit * 10000u);
    int32_t bank_maximum = walk_signed_coordinate((uint32_t)bank_limit * 10000u);
    int32_t deposited;
    size_t total = 0;
    size_t i;

    if (owner == NULL || request == NULL || owner->state.integers[0] != 1 ||
        owner->inventory == NULL || owner->bank_inventory == NULL || !owner->pets_loaded) return -1;
    if (request->withdraw_gold < 0 || request->deposit_gold < 0 ||
        owner->state.integers[56] < request->withdraw_gold ||
        (int64_t)owner->state.integers[54] + request->withdraw_gold > carried_maximum ||
        owner->state.integers[54] < request->deposit_gold) return 0;
    deposited = walk_signed_coordinate((uint32_t)owner->state.integers[56] + (uint32_t)request->deposit_gold);
    if (deposited > bank_maximum) return 0;
    for (i = 0; i < 100; ++i) {
        if (cg_character_pool_inventory_number(pool, number, 1, (int)i) >= 0) ++total;
        if (bank_batch_selected(request->deposit_items, i)) ++total;
    }
    if (total > 100) return 0;
    for (i = 0; i < 100; ++i) {
        const cg_character_inventory_entry *item;

        if (!bank_batch_selected(request->deposit_items, i)) continue;
        item = cg_character_pool_inventory_item(pool, number, 0, (int)i + 8);
        if (item == NULL || item->item.fields[52] != 0 || item->item.fields[53] != 0) return 0;
    }
    for (i = 0; i < 5; ++i) {
        if (bank_batch_selected(request->deposit_pets, i) &&
            pet_slot_empty(pool, number, 0, (int)i)) return 0;
    }
    return 1;
}

int cg_character_pool_bank_batch_items(cg_character_pool *pool, int number,
                                        const cg_character_bank_batch_request *request,
                                        const cg_character_bank_batch_item_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || request == NULL || context == NULL ||
        context->updated == NULL || context->maximum_items < 1 ||
        (pool->item_access.items == NULL && (owner->inventory == NULL || owner->bank_inventory == NULL)) ||
        owner->inventory_page < 0 ||
        owner->inventory_page > (INT_MAX - 8) / 20 || (size_t)context->maximum_items > owner->inventory_count) return -1;
    for (i = 0; i < 100; ++i) {
        cg_character_inventory_entry *source;
        int destination;

        if (!bank_batch_selected(request->withdraw_items, i)) continue;
        source = cg_character_pool_inventory_item(pool, number, 1, (int)i);
        if (source == NULL) return 0;
        if (pool->item_access.items != NULL) {
            int *carried = pool->item_access.inventory(pool->item_access.context, owner, 0);
            int *bank = pool->item_access.inventory(pool->item_access.context, owner, 1);
            int limit = owner->state.integers[32] < context->maximum_items ?
                            owner->state.integers[32] : context->maximum_items;
            int result;

            if (carried == NULL || bank == NULL) return -1;
            for (destination = owner->inventory_page * 20 + 8;
                    destination < limit && carried[destination] >= 0; ++destination) {}
            if (destination >= limit) {
                for (destination = 8; destination < limit && carried[destination] >= 0; ++destination) {}
            }
            if (destination >= limit) return 0;
            result = cg_item_pool_move_bank(pool->item_access.items, bank + i, 1, (int)i,
                                            carried + destination, 0, destination, -1, owner->state.integers[54]);
            if (result != 1) return result;
        } else {
            destination = cg_character_inventory_add(owner->inventory, owner->inventory_count,
                            owner->state.integers[32], context->maximum_items, owner->inventory_page,
                            source);
        }
        if (destination < 0 || destination >= context->maximum_items) return 0;
        context->updated(context->context, owner, destination);
    }
    for (i = 0; i < 100; ++i) {
        cg_character_inventory_entry *source;
        cg_character_inventory_entry detached;
        int *bank = NULL;
        size_t destination;

        if (!bank_batch_selected(request->deposit_items, i)) continue;
        source = cg_character_pool_inventory_item(pool, number, 0, (int)i + 8);
        if (source == NULL) return 0;
        if (pool->item_access.items != NULL) {
            bank = pool->item_access.inventory(pool->item_access.context, owner, 1);
            if (bank == NULL && owner->bank_inventory_count != 0) return -1;
        }
        for (destination = 0; destination < owner->bank_inventory_count && destination < 100; ++destination) {
            if (pool->item_access.items != NULL ? bank[destination] < 0 :
                    cg_character_pool_inventory_item(pool, number, 1, (int)destination) == NULL) break;
        }
        if (destination == 100) return 0;
        if (destination == owner->bank_inventory_count && context->unplaced == NULL) return -1;
        if (pool->item_access.items != NULL && destination < owner->bank_inventory_count) {
            int *carried = pool->item_access.inventory(pool->item_access.context, owner, 0);
            int result;

            if (carried == NULL) return -1;
            result = cg_item_pool_move_bank(pool->item_access.items, carried + i + 8, 0, (int)i + 8,
                                            bank + destination, 1, (int)destination, -1, owner->state.integers[54]);
            if (result != 1) return result;
        } else {
            if (cg_character_pool_detach_inventory(pool, number, (int)i + 8, &detached) != 1) return 0;
            if (destination == owner->bank_inventory_count) {
                context->unplaced(context->context, &detached);
            } else {
                owner->bank_inventory[destination] = detached;
                owner->bank_inventory[destination].item.pool = 1;
                owner->bank_inventory[destination].item.place = (int)destination;
            }
        }
        context->updated(context->context, owner, (int)i + 8);
    }
    return 1;
}

static void bank_batch_take_pet(cg_character_pool *pool, int number, int bank, int index,
                                cg_character_pet_slot *out)
{
    cg_character_pet_slot *slot = pet_storage_slot(pool, number, bank, index);
    const cg_character_pet_slot *pet = pet_referenced_object(pool, number, bank, index);
    int32_t sequence = slot->sequence;

    *out = pet == NULL ? *slot : *pet;
    out->present = slot->present;
    out->number = slot->number;
    out->sequence = sequence;
    memset(slot, 0, sizeof(*slot));
    slot->sequence = sequence;
    slot->number = -1;
    slot->map_object = -1;
}

static void bank_batch_put_pet(cg_character_pet_slot *slot, cg_character_pet_slot *pet, int pool, int place)
{
    int32_t sequence = slot->sequence;

    *slot = *pet;
    slot->sequence = sequence;
    slot->pet.pool = pool;
    slot->pet.place = place;
    pet->present = 0;
}

int cg_character_pool_bank_batch_pets(cg_character_pool *pool, int number,
                                        const cg_character_bank_batch_request *request,
                                        const cg_character_bank_batch_pet_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *bank;
    cg_character_pet_slot *carried;
    size_t bank_remaining = 0;
    size_t bank_selected = 0;
    size_t carried_remaining = 0;
    size_t carried_selected = 0;
    size_t count;
    size_t i;
    int result = 0;

    if (owner == NULL || request == NULL || context == NULL || context->updated == NULL ||
        owner->state.integers[0] != 1 || !owner->pets_loaded || owner->bank_pets == NULL ||
        owner->bank_pet_count == 0 || owner->bank_pet_count > INT_MAX ||
        owner->bank_pet_count > SIZE_MAX / sizeof(*bank) - 5) return -1;
    if (request->withdraw_pets == 0 && request->deposit_pets == 0) return 1;
    count = owner->bank_pet_count;
    bank = calloc(count + 5, sizeof(*bank));
    if (bank == NULL) return -1;
    carried = bank + count;
    for (i = 0; i < count; ++i) {
        if (pet_slot_empty(pool, number, 1, (int)i)) continue;
        if (bank_batch_selected(request->withdraw_pets, i)) {
            bank_batch_take_pet(pool, number, 1, (int)i, bank + i);
            ++bank_selected;
        } else ++bank_remaining;
    }
    for (i = 0; i < 5; ++i) {
        if (pet_slot_empty(pool, number, 0, (int)i)) continue;
        if (bank_batch_selected(request->deposit_pets, i)) {
            bank_batch_take_pet(pool, number, 0, (int)i, carried + i);
            ++carried_selected;
        } else ++carried_remaining;
    }
    if (bank_remaining + carried_selected > count || carried_remaining + bank_selected > 5) goto restore;
    for (i = 0; i < count; ++i) {
        size_t destination;

        if (!bank[i].present) continue;
        for (destination = 0; destination < 5 && !pet_slot_empty(pool, number, 0, (int)destination); ++destination) {}
        if (destination == 5) goto restore;
        bank_batch_put_pet(pet_storage_slot(pool, number, 0, (int)destination), bank + i, 0, (int)destination);
        context->updated(context->context, owner, (int)destination, 1);
    }
    for (i = 0; i < 5; ++i) {
        size_t destination;
        int32_t state;
        const cg_character_pet_slot *pet;

        if (!carried[i].present) continue;
        for (destination = 0; destination < count && !pet_slot_empty(pool, number, 1, (int)destination); ++destination) {}
        if (destination == count) goto restore;
        pet = pet_reference_body(pool, carried + i);
        state = pet->pet.fields[70];
        bank_batch_put_pet(pet_storage_slot(pool, number, 1, (int)destination), carried + i, 1, (int)destination);
        pet_referenced_object(pool, number, 1, (int)destination)->pet.fields[70] = 0;
        if (state == 2) owner->state.integers[64] = -1;
        context->updated(context->context, owner, (int)i, 0);
    }
    result = 1;

restore:
    for (i = 0; i < count; ++i) {
        if (bank[i].present) *pet_storage_slot(pool, number, 1, (int)i) = bank[i];
    }
    for (i = 0; i < 5; ++i) {
        if (carried[i].present) *pet_storage_slot(pool, number, 0, (int)i) = carried[i];
    }
    free(bank);
    return result;
}

int cg_character_pool_bank_batch(cg_character_pool *pool, int number,
                                    const cg_character_bank_batch_request *request,
                                    const cg_character_bank_batch_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int result;

    if (owner == NULL || owner->bank_pets == NULL || context == NULL || context->items == NULL || context->pets == NULL ||
        context->items->updated == NULL || context->pets->updated == NULL || context->recalculate == NULL ||
        context->owner_updated == NULL || context->completed == NULL) return -1;
    result = cg_character_pool_bank_batch_precheck(pool, number, request, context->carried_limit, context->bank_limit);
    if (result != 1) return result;
    result = cg_character_pool_bank_batch_items(pool, number, request, context->items);
    if (result != 1) return result;
    result = cg_character_pool_bank_batch_pets(pool, number, request, context->pets);
    if (result != 1) return result;
    if (request->withdraw_gold > 0) {
        owner->state.integers[56] = walk_signed_coordinate((uint32_t)owner->state.integers[56] - (uint32_t)request->withdraw_gold);
        owner->state.integers[54] = walk_signed_coordinate((uint32_t)owner->state.integers[54] + (uint32_t)request->withdraw_gold);
        context->recalculate(context->context, owner);
        context->owner_updated(context->context, owner, 0x8000000u);
    }
    if (request->deposit_gold > 0) {
        owner->state.integers[54] = walk_signed_coordinate((uint32_t)owner->state.integers[54] - (uint32_t)request->deposit_gold);
        owner->state.integers[56] = walk_signed_coordinate((uint32_t)owner->state.integers[56] + (uint32_t)request->deposit_gold);
        context->recalculate(context->context, owner);
        context->owner_updated(context->context, owner, 0x8000000u);
    }
    context->recalculate(context->context, owner);
    context->owner_updated(context->context, owner, 0x8000000u);
    context->completed(context->context, owner);
    return 1;
}

static int load_numbered_pet_equipment(cg_character_pool *pool, const cg_character_rows *rows,
                                        cg_character_pet_slot *pets, size_t count, int bank)
{
    cg_item_equipment_owner *owners;
    size_t i;
    int slot;
    int result = 0;

    if (count > SIZE_MAX / sizeof(*owners)) return 0;
    owners = calloc(count == 0 ? 1 : count, sizeof(*owners));
    if (owners == NULL) return 0;
    for (i = 0; i < count; ++i) {
        owners[i].number = -1;
        for (slot = 0; slot < 5; ++slot) pets[i].equipment_numbers[slot] = -1;
        pets[i].mail_attachment_number = -1;
        if (!pets[i].present) continue;
        if (pets[i].number < 0) goto done;
        pets[i].equipment_weight = 0;
        pets[i].equipment_numbered = 1;
        owners[i].number = pets[i].number;
        owners[i].kind = 3;
        owners[i].slots = pets[i].equipment_numbers;
        owners[i].count = 5;
        owners[i].weight = &pets[i].equipment_weight;
    }
    if (!cg_item_pool_load_pet_equipment(pool->item_access.items, rows, bank, owners, count)) goto done;
    for (i = 0; i < count; ++i) {
        if (!pets[i].present) continue;
        if (!cg_item_pool_pet_equipment_view(pool->item_access.items, pets[i].equipment_numbers,
                bank, (int)i, pets[i].equipment)) goto done;
        if (!bank && !cg_character_pet_prepare_weight(pets + i)) goto done;
        for (slot = 0; slot < 5; ++slot) {
            cg_character_inventory_entry *item = cg_item_pool_get(pool->item_access.items,
                                                                    pets[i].equipment_numbers[slot]);

            if (item != NULL) item->runtime_enabled = pets[i].equipment[slot].runtime_enabled;
        }
    }
    result = 1;

done:
    if (!result) {
        for (i = 0; i < count; ++i) clear_numbered_pet_equipment(pool, pets + i);
    }
    free(owners);
    return result;
}

int cg_character_pool_load_bank_pets(cg_character_pool *pool, int number, int maximum_pets)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pets;
    size_t i;
    int count;

    if (entry == NULL || entry->source == NULL || entry->bank_pets != NULL || maximum_pets < 1) return 0;
    count = entry->state.integers[243];
    if (count > maximum_pets) count = maximum_pets;
    if (count < 1 || !cg_character_bank_pets_load(entry->source->pets, (size_t)count, &pets)) return 0;
    if (!pool->item_slots_owned && !cg_character_bank_pets_load_equipment(entry->source->items, pets, (size_t)count)) {
        free(pets);
        return 0;
    }
    for (i = 0; i < (size_t)count; ++i) {
        if (!pets[i].present) continue;
        pets[i].pet.data_flags &= ~UINT32_C(1);
        pets[i].pet.fields[56] = 0;
    }
    if (pool->pet_capacity != 0) {
        for (i = 0; i < (size_t)count; ++i) {
            if (!pets[i].present) continue;
            pets[i].number = acquire_pet_number(pool);
            if (pets[i].number < 0) {
                size_t released;

                for (released = 0; released < i; ++released) {
                    if (pets[released].present) release_pet_number(pool, pets[released].number);
                }
                free(pets);
                return 0;
            }
        }
    }
    if (pool->item_slots_owned &&
        !load_numbered_pet_equipment(pool, entry->source->items, pets, (size_t)count, 1)) {
        for (i = 0; i < (size_t)count; ++i) {
            if (pets[i].present) release_pet_number(pool, pets[i].number);
        }
        free(pets);
        return 0;
    }
    for (i = 0; i < (size_t)count; ++i) {
        if (pets[i].present) pets[i].owner_number = number;
        publish_pet(pool, pets + i);
    }
    entry->bank_pets = pets;
    entry->bank_pet_count = (size_t)count;
    return 1;
}

int cg_character_pool_recalculate_bank_pets(cg_character_pool *pool, int number,
                                            const cg_character_stat_tables *stats,
                                            const cg_suit_table *suits, const cg_character_suit_limits *limits,
                                            const cg_character_pet_loyalty_context *loyalty)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pending;
    cg_character_pet_loyalty_context current;
    size_t i;
    int result = 0;

    if (owner == NULL || owner->bank_pets == NULL || owner->bank_pet_count == 0 ||
        stats == NULL || suits == NULL || limits == NULL || loyalty == NULL ||
        owner->bank_pet_count > INT_MAX || owner->bank_pet_count > SIZE_MAX / sizeof(*pending)) return 0;
    for (i = 0; i < owner->bank_pet_count; ++i) {
        cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 1, (int)i);

        if (pet == NULL) pet = owner->bank_pets + i;
        pet->status_valid = 0;
    }
    pending = malloc(owner->bank_pet_count * sizeof(*pending));
    if (pending == NULL) return 0;
    for (i = 0; i < owner->bank_pet_count; ++i) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 1, (int)i);

        pending[i] = pet == NULL ? owner->bank_pets[i] : *pet;
        if (pet == NULL) pending[i].present = 0;
    }
    for (i = 0; i < owner->bank_pet_count; ++i) {
        const cg_character_runtime *pet_owner;

        if (!pending[i].present) continue;
        if (!prepare_pet_loyalty(pool, pending + i, loyalty, &pet_owner, &current) ||
            (pet_owner != NULL && !pet_owner->status_valid)) goto done;
        read_pet_equipment_view(pool, number, 1, (int)i, pending + i);
        if (!cg_character_pet_recalculate(pending + i, stats, suits, limits,
                pet_owner == NULL ? NULL : &pet_owner->state,
                pet_owner == NULL ? 0 : pet_owner->status.charm, &current)) goto done;
    }
    for (i = 0; i < owner->bank_pet_count; ++i) {
        cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 1, (int)i);

        if (pet != NULL) *pet = pending[i];
    }
    result = 1;

done:
    free(pending);
    return result;
}

static int bank_pet_clear_state(cg_character_pool *pool, cg_character_runtime *owner, int slot,
                                const cg_character_bank_pet_context *context)
{
    cg_character_pet_slot *pet = pet_referenced_object(pool, owner->number, 0, slot);
    uint32_t flags;

    if (pet == NULL) return 1;
    flags = (uint32_t)pet->pet.fields[70];
    if ((flags & 15u) == 2u) owner->state.integers[64] = -1;
    if ((flags & 16u) != 0) {
        owner->display_pet = -1;
        if (context->appearance_updated != NULL) context->appearance_updated(context->context, owner);
        flags = (uint32_t)pet->pet.fields[70];
    }
    if (flags == 3u && !cg_character_pool_recall_pet(pool, owner->number, slot,
            context->object_removed, context->field_updated, context->context)) return 0;
    if (owner->work_7d8 == slot) {
        if (context->dismount == NULL || !context->dismount(context->context, owner) || owner->work_7d8 == slot) return 0;
    }
    pet->pet.fields[70] = 0;
    return 1;
}

int cg_character_pool_exchange_bank_pets(cg_character_pool *pool, int number, int carried, int bank)
{
    cg_character_pet_slot *held = pet_storage_slot(pool, number, 0, carried);
    cg_character_pet_slot *stored = pet_storage_slot(pool, number, 1, bank);
    if (held == NULL || stored == NULL) return 0;
    cg_character_pet_slot *held_body = cg_character_pool_pet(pool, number, 0, carried);
    cg_character_pet_slot *stored_body = cg_character_pool_pet(pool, number, 1, bank);
    if ((held->present && held_body == NULL) || (stored->present && stored_body == NULL) ||
        (held_body != NULL && held_body == stored_body)) return 0;
    int32_t bank_sequence = stored->sequence;
    int32_t carried_sequence = held->sequence;
    if (stored_body != NULL) {
        int32_t highest = 0;
        for (int i = 0; i < 5; ++i) {
            const cg_character_pet_slot *other = pet_storage_slot(pool, number, 0, i);
            if (i != carried && other->present && other->sequence > highest) highest = other->sequence;
        }
        carried_sequence = highest == INT32_MAX ? INT32_MIN : highest + 1;
    }
    cg_character_pet_slot outgoing = held_body != NULL ? *held_body : *held;
    *held = stored_body != NULL ? *stored_body : *stored;
    *stored = outgoing;
    held->sequence = carried_sequence;
    stored->sequence = bank_sequence;
    if (held->present) {
        held->pet.pool = 0;
        held->pet.place = carried;
        publish_pet(pool, held);
    }
    if (stored->present) {
        stored->pet.pool = 1;
        stored->pet.place = bank;
        publish_pet(pool, stored);
    }
    return 1;
}

int cg_character_pool_move_bank_pet(cg_character_pool *pool, int number, int source_bank, int source,
                                    int destination_bank, int destination, const cg_character_bank_pet_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *from;
    cg_character_pet_slot *to;
    cg_character_pet_slot moved;
    cg_character_pet_slot displaced;
    int32_t source_sequence;
    int32_t destination_sequence;
    int bank_slots[2];
    size_t bank_count = 0;

    if (owner == NULL || owner->state.integers[0] != 1 || !owner->pets_loaded || owner->bank_pets == NULL ||
        context == NULL || context->recalculate == NULL || context->owner_updated == NULL || context->bank_updated == NULL ||
        (source_bank != 0 && source_bank != 1) || (destination_bank != 0 && destination_bank != 1) ||
        (!source_bank && !destination_bank) || ((!source_bank || !destination_bank) && context->pet_updated == NULL)) return -1;
    from = pet_storage_slot(pool, number, source_bank, source);
    to = pet_storage_slot(pool, number, destination_bank, destination);
    if (from == NULL || to == NULL || !from->present || owner->state.integers[54] < 0) return 0;
    if (!source_bank && owner->work_7d8 == source && context->dismount == NULL) return -1;
    if (!destination_bank && to->present && owner->work_7d8 == destination && context->dismount == NULL) return -1;
    if (!source_bank && !bank_pet_clear_state(pool, owner, source, context)) return -1;
    source_sequence = from->sequence;
    moved = *from;
    memset(from, 0, sizeof(*from));
    from->sequence = source_sequence;
    from->number = -1;
    from->map_object = -1;
    if (!destination_bank && !bank_pet_clear_state(pool, owner, destination, context)) {
        *from = moved;
        return -1;
    }
    destination_sequence = to->sequence;
    displaced = *to;
    *to = moved;
    to->sequence = destination_sequence;
    if (displaced.present) {
        *from = displaced;
        from->sequence = source_sequence;
    }
    if (from->present) {
        from->pet.pool = source_bank;
        from->pet.place = source;
    }
    to->pet.pool = destination_bank;
    to->pet.place = destination;
    context->recalculate(context->context, owner);
    context->owner_updated(context->context, owner, 0x8000000u);
    if (!source_bank) context->pet_updated(context->context, owner, source);
    else bank_slots[bank_count++] = source;
    if (!destination_bank) context->pet_updated(context->context, owner, destination);
    else bank_slots[bank_count++] = destination;
    context->bank_updated(context->context, owner, bank_slots, bank_count);
    return 1;
}

int cg_character_pool_exchange_bank_slots(cg_character_pool *pool, int number, int carried, int bank)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *from, *to;

    if (owner == NULL || owner->state.integers[0] != 1 || carried < 0 || bank < 0 ||
        carried >= owner->state.integers[32] || bank >= owner->state.integers[244] ||
        (size_t)carried >= owner->inventory_count || (size_t)bank >= owner->bank_inventory_count) return 0;
    if (pool->item_access.items != NULL) {
        int *inventory = pool->item_access.inventory(pool->item_access.context, owner, 0);
        int *storage = pool->item_access.inventory(pool->item_access.context, owner, 1);
        if (inventory == NULL || storage == NULL) return 0;
        from = cg_item_pool_get(pool->item_access.items, inventory[carried]);
        to = cg_item_pool_get(pool->item_access.items, storage[bank]);
        if ((inventory[carried] != -1 && from == NULL) || (storage[bank] != -1 && to == NULL) ||
            (from != NULL && from == to)) return 0;
        int saved = inventory[carried];
        inventory[carried] = storage[bank];
        storage[bank] = saved;
    } else {
        if (owner->inventory == NULL || owner->bank_inventory == NULL) return 0;
        cg_character_inventory_entry saved = owner->inventory[carried];
        owner->inventory[carried] = owner->bank_inventory[bank];
        owner->bank_inventory[bank] = saved;
        from = owner->bank_inventory[bank].present ? owner->bank_inventory + bank : NULL;
        to = owner->inventory[carried].present ? owner->inventory + carried : NULL;
    }
    if (from != NULL) {
        from->item.pool = 1;
        from->item.place = bank;
    }
    if (to != NULL) {
        to->item.pool = 0;
        to->item.place = carried;
    }
    return 1;
}

int cg_character_pool_move_bank_item(cg_character_pool *pool, int number, int source_bank, int source,
                                        int destination_bank, int destination, int32_t quantity,
                                        const cg_character_bank_item_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *from;
    cg_character_inventory_entry *to;
    cg_character_inventory_entry temporary;
    cg_character_bank_item_plan plan;
    int bank_slots[2];
    size_t bank_count = 0;
    int result;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        (source_bank != 0 && source_bank != 1) || (destination_bank != 0 && destination_bank != 1) ||
        (!source_bank && !destination_bank) ||
        (pool->item_access.items == NULL && (owner->inventory == NULL || owner->bank_inventory == NULL)) ||
        context->recalculate == NULL || context->owner_updated == NULL || context->bank_updated == NULL ||
        ((!source_bank || !destination_bank) && context->inventory_updated == NULL)) return -1;
    if (source < (source_bank ? 0 : 8) || destination < (destination_bank ? 0 : 8) ||
        (size_t)source >= (source_bank ? owner->bank_inventory_count : owner->inventory_count) ||
        (size_t)destination >= (destination_bank ? owner->bank_inventory_count : owner->inventory_count)) return 0;
    if (pool->item_access.items != NULL) {
        int *source_slots = pool->item_access.inventory(pool->item_access.context, owner, source_bank);
        int *destination_slots = pool->item_access.inventory(pool->item_access.context, owner, destination_bank);

        if (source_slots == NULL || destination_slots == NULL) return -1;
        result = cg_item_pool_move_bank(pool->item_access.items, source_slots + source, source_bank, source,
                                        destination_slots + destination, destination_bank, destination,
                                        quantity, owner->state.integers[54]);
        if (result != 1) return result;
    } else {
        from = (source_bank ? owner->bank_inventory : owner->inventory) + source;
        to = (destination_bank ? owner->bank_inventory : owner->inventory) + destination;
        result = cg_character_bank_plan_item(from, source_bank, to, destination_bank, quantity, owner->state.integers[54], &plan);
        if (result != 1) return result;
        if (plan.operation == CG_CHARACTER_BANK_ITEM_SPLIT) {
            if (context->clone == NULL) return -1;
            memset(&temporary, 0, sizeof(temporary));
            if (!context->clone(context->context, from, &temporary)) return 0;
            temporary.present = 1;
            temporary.item.fields[9] = plan.destination_quantity;
            from->item.fields[9] = plan.source_quantity;
            *to = temporary;
        } else if (plan.operation == CG_CHARACTER_BANK_ITEM_EXCHANGE) {
            temporary = *from;
            *from = *to;
            *to = temporary;
        } else {
            if (plan.operation == CG_CHARACTER_BANK_ITEM_STACK_RELEASE) {
                if (context->released == NULL) return -1;
                temporary = *from;
                memset(from, 0, sizeof(*from));
                context->released(context->context, &temporary.item);
            } else from->item.fields[9] = plan.source_quantity;
            to->item.fields[9] = plan.destination_quantity;
        }
        if (from->present) {
            from->item.pool = source_bank;
            from->item.place = source;
        }
        if (to->present) {
            to->item.pool = destination_bank;
            to->item.place = destination;
        }
    }
    context->recalculate(context->context, owner);
    context->owner_updated(context->context, owner, 0x8000000u);
    if (!source_bank) context->inventory_updated(context->context, owner, source);
    else bank_slots[bank_count++] = source;
    if (!destination_bank) context->inventory_updated(context->context, owner, destination);
    else bank_slots[bank_count++] = destination;
    context->bank_updated(context->context, owner, bank_slots, bank_count);
    return 1;
}

static int backpack_sort_group(const cg_character_item *item)
{
    const int32_t *f = item->fields;
    if (f[63] == 0) return 13;
    if (f[3] == 43) return 0;
    if (f[3] == 40) return 1;
    if (f[3] == 23) return 2;
    if (f[0] >= 16000 && f[0] <= 16002) return 3 + f[0] - 16000;
    if (f[53] == 1) return 6;
    if (f[0] >= 18310 && f[0] <= 18313) return 8 + f[0] - 18310;
    if (strncmp(item->strings[1], "\xc4\xa7\xca\xaf", 4) == 0) return 12;
    return 7;
}

int cg_character_pool_pack_backpack(cg_character_pool *pool, int number, int limit)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    if (owner == NULL || limit < 0 || (size_t)limit > owner->inventory_count) return 0;
    int *slots = NULL;
    if (pool->item_access.items != NULL) {
        slots = pool->item_access.inventory(pool->item_access.context, owner, 0);
        if (slots == NULL) return 0;
    } else if (owner->inventory == NULL) return 0;
    int next = 8;
    for (int i = 8; i < limit; ++i) {
        cg_character_inventory_entry *entry = cg_character_pool_inventory_item(pool, number, 0, i);
        if (entry == NULL) continue;
        int32_t *f = entry->item.fields;
        for (int j = i + 1; f[10] > 1 && f[9] > 0 && f[9] < f[10] && j < limit; ++j) {
            cg_character_inventory_entry *other = cg_character_pool_inventory_item(pool, number, 0, j);
            if (other == NULL || other->item.fields[0] != f[0] || other->item.fields[65] != f[65]) continue;
            int quantity = other->item.fields[9];
            if (quantity <= 0) continue;
            int space = f[10] - f[9];
            if (quantity > space) {
                other->item.fields[9] -= space;
                f[9] += space;
            } else {
                if (slots != NULL) {
                    cg_item_pool_set_owner(pool->item_access.items, slots[j], -1);
                    if (!cg_item_pool_release(pool->item_access.items, slots[j])) return 0;
                    slots[j] = -1;
                } else memset(other, 0, sizeof(*other));
                f[9] += quantity;
            }
        }
        if (i != next) {
            entry->item.place = next;
            if (slots != NULL) {
                slots[next] = slots[i];
                slots[i] = -1;
            } else {
                owner->inventory[next] = *entry;
                memset(entry, 0, sizeof(*entry));
            }
        }
        ++next;
    }
    for (int i = 9; i < next; ++i) {
        cg_character_inventory_entry *entry = cg_character_pool_inventory_item(pool, number, 0, i);
        int group = backpack_sort_group(&entry->item);
        int position = i;
        while (position > 8) {
            cg_character_inventory_entry *previous = cg_character_pool_inventory_item(pool, number, 0, position - 1);
            int previous_group = backpack_sort_group(&previous->item);
            if (previous_group < group || (previous_group == group &&
                (group == 13 || previous->item.fields[0] <= entry->item.fields[0]))) break;
            --position;
        }
        if (position == i) continue;
        if (slots != NULL) {
            int handle = slots[i];
            memmove(slots + position + 1, slots + position, (size_t)(i - position) * sizeof(*slots));
            slots[position] = handle;
        } else {
            cg_character_inventory_entry saved = *entry;
            memmove(owner->inventory + position + 1, owner->inventory + position,
                    (size_t)(i - position) * sizeof(saved));
            owner->inventory[position] = saved;
        }
        for (int j = position; j <= i; ++j)
            cg_character_pool_inventory_item(pool, number, 0, j)->item.place = j;
    }
    return 1;
}

int cg_character_pool_inventory_number(cg_character_pool *pool, int number, int bank, int slot)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *inventory;
    size_t count;

    if (owner == NULL || (bank != 0 && bank != 1) || slot < 0) return -1;
    count = bank ? owner->bank_inventory_count : owner->inventory_count;
    if ((size_t)slot >= count) return -1;
    if (pool->item_access.items != NULL) {
        int *slots = pool->item_access.inventory(pool->item_access.context, owner, bank);

        return slots == NULL ? -1 : slots[slot];
    }
    inventory = bank ? owner->bank_inventory : owner->inventory;
    if (inventory == NULL || !inventory[slot].present) return -1;
    return inventory[slot].number > 0 ? inventory[slot].number : 0;
}

cg_character_inventory_entry *cg_character_pool_inventory_item(cg_character_pool *pool, int number,
                                                                int bank, int slot)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *inventory;
    size_t count;

    if (owner == NULL || (bank != 0 && bank != 1) || slot < 0) return NULL;
    inventory = bank ? owner->bank_inventory : owner->inventory;
    count = bank ? owner->bank_inventory_count : owner->inventory_count;
    if ((size_t)slot >= count) return NULL;
    if (pool->item_access.items != NULL) {
        int *slots = pool->item_access.inventory(pool->item_access.context, owner, bank);

        return slots == NULL ? NULL : cg_item_pool_get(pool->item_access.items, slots[slot]);
    }
    if (inventory == NULL || !inventory[slot].present) return NULL;
    return inventory + slot;
}

cg_character_inventory_entry *cg_character_pool_pet_equipment_item(cg_character_pool *pool, int number,
                                                                    int bank, int pet_slot, int slot)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;

    if (owner == NULL || slot < 0 || slot >= 5) return NULL;
    pet = cg_character_pool_pet(pool, number, bank, pet_slot);
    if (pet == NULL) return NULL;
    if (pool->item_access.items != NULL && !(pool->item_slots_owned && !pet->equipment_numbered)) {
        int *slots = pool->item_access.pet_equipment(pool->item_access.context, owner, bank, pet_slot);

        return slots == NULL ? NULL : cg_item_pool_get(pool->item_access.items, slots[slot]);
    }
    if (!pet->equipment[slot].present) return NULL;
    return pet->equipment + slot;
}

cg_character_inventory_entry *cg_character_pool_pet_mail_attachment(cg_character_pool *pool, int pet_number)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);

    if (pet == NULL || !pool->item_slots_owned || !pet->equipment_numbered) return NULL;
    return cg_item_pool_get(pool->item_access.items, pet->mail_attachment_number);
}

int cg_character_pool_set_pet_mail_attachment(cg_character_pool *pool, int pet_number, int item_number)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    cg_item_references equipment;

    if (pet == NULL || !pool->item_slots_owned || !pet->equipment_numbered) return -1;
    equipment.numbers = pet->equipment_numbers;
    equipment.count = 5;
    return cg_item_pool_attach(pool->item_access.items, pet_number, &pet->mail_attachment_number,
                                1, 0, item_number, &equipment, 1);
}

int cg_character_pool_pet_equipment_storage(cg_character_pool *pool, int number,
                                            cg_item_pool **items, cg_item_equipment_owner owners[6])
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_item_equipment_owner pending[6] = {{0}};
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || !owner->pets_loaded ||
        pool->item_access.items == NULL || items == NULL || owners == NULL) return 0;
    for (i = 0; i < 6; ++i) pending[i].number = -1;
    pending[0].number = number;
    pending[0].kind = 1;
    pending[0].slots = pool->item_access.inventory(pool->item_access.context, owner, 0);
    pending[0].count = owner->inventory_count;
    pending[0].item_limit = owner->state.integers[32];
    pending[0].page = owner->inventory_page;
    pending[0].level = owner->state.integers[8];
    pending[0].weight = &owner->work_890;
    pending[0].capacity = &owner->work_894;
    if (pending[0].slots == NULL) return 0;
    for (i = 0; i < 5; ++i) {
        cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)i);
        cg_item_equipment_owner *current = pending + i + 1;

        if (pet == NULL) continue;
        if (pet->pet.fields[0] != 3 || pet->number < 0) return 0;
        current->number = pet->number;
        current->kind = 3;
        current->slots = pool->item_access.pet_equipment(pool->item_access.context, owner, 0, (int)i);
        current->count = 5;
        current->item_limit = pet->pet.fields[32];
        current->level = pet->pet.fields[8];
        current->weight = &pet->equipment_weight;
        current->capacity = &pet->pet.work_894;
        if (current->slots == NULL) return 0;
    }
    memcpy(owners, pending, sizeof(pending));
    *items = pool->item_access.items;
    return 1;
}

int cg_character_pool_add_inventory(cg_character_pool *pool, int number, int maximum_items,
                                    cg_character_inventory_entry *item)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);

    if (entry == NULL || entry->state.integers[0] != 1) return -1;
    if (pool->item_access.items != NULL) {
        int *slots = pool->item_access.inventory(pool->item_access.context, entry, 0);

        return cg_item_pool_add_inventory_entry(pool->item_access.items, number, slots, entry->inventory_count,
                                                entry->state.integers[32], maximum_items, entry->inventory_page, item);
    }
    if (entry->inventory == NULL) return -1;
    return cg_character_inventory_add(entry->inventory, entry->inventory_count, entry->state.integers[32],
                                        maximum_items, entry->inventory_page, item);
}

cg_item_pool *cg_character_pool_items(cg_character_pool *pool)
{
    return pool == NULL ? NULL : pool->item_access.items;
}

int cg_character_pool_attach_inventory(cg_character_pool *pool, int number, int slot, int item_number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *item;
    int *slots;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        slot < 0 || (size_t)slot >= owner->inventory_count) return 0;
    item = cg_item_pool_get(pool->item_access.items, item_number);
    slots = pool->item_access.inventory(pool->item_access.context, owner, 0);
    if (item == NULL || slots == NULL) return 0;
    cg_item_pool_attach(pool->item_access.items, number, slots, owner->inventory_count, slot, item_number, NULL, 0);
    item->item.pool = 0;
    item->item.place = slot;
    return 1;
}

int cg_character_pool_box_loot(cg_character_pool *pool, const int *members, size_t count,
                                int box_id, int32_t rank, const cg_character_box_loot_context *context)
{
    int candidates[64];
    size_t candidate_count;
    size_t i;

    if (pool == NULL || pool->item_access.items == NULL || members == NULL || count < 1 || count > 5 ||
        context == NULL || context->catalog == NULL || context->factory == NULL || context->random == NULL ||
        context->maximum_items < 0 || context->inventory_updated == NULL || context->item_awarded == NULL ||
        context->gold_awarded == NULL || context->owner_updated == NULL) return -1;
    for (i = 0; i < count; ++i) {
        cg_character_runtime *owner = cg_character_pool_get(pool, members[i]);

        if (owner == NULL || owner->state.integers[0] != 1 || owner->inventory_page < 0 ||
            (size_t)context->maximum_items > owner->inventory_count ||
            pool->item_access.inventory(pool->item_access.context, owner, 0) == NULL) return -1;
    }
    if (cg_item_catalog_box_loot(context->catalog, box_id, (int)count, rank,
            context->random, context->random_context, candidates, &candidate_count) != CG_MAP_OK) return -1;
    for (i = 0; i < count; ++i) {
        cg_character_runtime *owner = cg_character_pool_get(pool, members[i]);
        cg_character_inventory_entry *item;
        int limit = owner->state.integers[32] < context->maximum_items ?
                        owner->state.integers[32] : context->maximum_items;
        int destination = -1;
        int item_id;
        int item_number;
        int slot;
        int64_t start = (int64_t)owner->inventory_page * 20 + 8;
        int32_t gold;
        int32_t previous;
        int32_t total;

        if (cg_item_catalog_box_select(candidates, candidate_count, rank, context->random,
                context->random_context, &item_id, &gold) != CG_MAP_OK) return -1;
        if (start < limit) {
            for (slot = (int)start; slot < limit; ++slot) {
                if (inventory_slot_empty(pool, owner, slot)) {
                    destination = slot;
                    break;
                }
            }
        }
        if (destination == -1) {
            for (slot = 8; slot < limit; ++slot) {
                if (inventory_slot_empty(pool, owner, slot)) {
                    destination = slot;
                    break;
                }
            }
        }
        if (destination == -1) gold = 1;
        else {
            item_number = cg_item_pool_generate(pool->item_access.items, context->factory,
                                                    item_id, context->current_time);
            item = cg_item_pool_get(pool->item_access.items, item_number);
            if (item == NULL) gold = 1;
            else if (gold <= 0) {
                if (!cg_character_item_box_durability(&item->item, context->random, context->random_context) ||
                    !cg_character_pool_attach_inventory(pool, owner->number, destination, item_number)) return -1;
                context->inventory_updated(context->context, owner, destination);
                context->item_awarded(context->context, owner, &item->item);
                continue;
            }
            /* Native positive-gold awards leave the generated item unattached. */
        }
        previous = owner->state.integers[54];
        total = walk_signed_coordinate((uint32_t)previous + (uint32_t)gold);
        if (total > context->maximum_gold) total = context->maximum_gold;
        owner->state.integers[54] = total;
        context->gold_awarded(context->context, owner,
                                walk_signed_coordinate((uint32_t)total - (uint32_t)previous));
        context->owner_updated(context->context, owner, 0x8000000u);
    }
    return 1;
}

int cg_character_pool_open_box(cg_character_pool *pool, int number, int item_number,
                                const cg_character_box_open_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *item;
    const cg_map_object *object;
    cg_map_object removed;
    int members[5];
    int count;
    int box_id;
    int32_t rank;
    int threshold;
    int roll;
    int encounter;
    int object_number;
    int group;
    int floor;
    size_t slot;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        pool->objects == NULL || context == NULL || context->loot == NULL || context->loot->random == NULL ||
        context->opened == NULL || context->encounter == NULL ||
        (context->released == NULL && (context->runtime == NULL || context->maps == NULL || context->configs == NULL ||
            (context->configs->count != 0 && context->configs->entries == NULL))) ||
        context->object_removed == NULL) return -1;
    item = cg_item_pool_get(pool->item_access.items, item_number);
    if (item == NULL) return -1;
    box_id = item->item.fields[0];
    rank = item->item.fields[72];
    count = cg_character_pool_party_members(pool, number, members);
    if (count < 1) return -1;
    threshold = box_id == 18002 ? 10 : box_id == 18004 ? 50 : 0;
    roll = context->loot->random(context->loot->random_context, 1, 100);
    if (roll < 1 || roll > 100) return -1;
    encounter = roll <= threshold && box_id != 18003;
    context->opened(context->context, owner, encounter);
    if (encounter) {
        context->encounter(context->context, cg_character_pool_get(pool, members[0]), box_id == 18004 ? 3 : 2);
    } else if (cg_character_pool_box_loot(pool, members, (size_t)count, box_id, rank, context->loot) != 1) return -1;
    group = owner->state.integers[3];
    floor = owner->state.integers[4];
    if ((group == 1) || (group != -1 && floor != -1)) {
        if (context->released != NULL) context->released(context->context, group, floor);
        else cg_item_box_runtime_remove_floor(context->runtime, context->maps, context->configs, group, floor);
    }
    object_number = cg_item_pool_object(pool->item_access.items, item_number);
    object = cg_map_objects_get(pool->objects, object_number);
    if (object != NULL) removed = *object;
    for (slot = 0; slot < owner->inventory_count; ++slot) {
        if (cg_character_pool_inventory_number(pool, number, 0, (int)slot) == item_number) {
            cg_character_inventory_entry detached;

            if (cg_character_pool_detach_inventory(pool, number, (int)slot, &detached) != 1) return -1;
        }
    }
    if (!cg_item_pool_release(pool->item_access.items, item_number)) return -1;
    if (object != NULL) {
        context->object_removed(context->context, &removed);
        if (!cg_map_objects_remove(pool->objects, object_number)) return -1;
    }
    return 1;
}

static int consume_box_key(cg_character_pool *pool, cg_character_runtime *owner, int slot,
                            const cg_character_key_use_context *context)
{
    cg_character_inventory_entry *key = cg_character_pool_inventory_item(pool, owner->number, 0, slot);
    cg_character_inventory_entry detached;
    int32_t remaining;

    if (key == NULL) return 0;
    remaining = walk_signed_coordinate((uint32_t)key->item.fields[9] - 1u);
    if (remaining > 0) {
        key->item.fields[9] = remaining;
        context->inventory_updated(context->context, owner, slot);
        return 1;
    }
    if (cg_character_pool_detach_inventory(pool, owner->number, slot, &detached) != 1) return 0;
    context->inventory_updated(context->context, owner, slot);
    return cg_item_pool_release(pool->item_access.items, detached.number);
}

int cg_character_pool_use_key(cg_character_pool *pool, int number, int slot,
                                const cg_character_key_use_context *context)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_inventory_entry *key;
    const cg_map_object *object;
    int32_t targets[16];
    int key_id;
    int last_box = -1;
    int found = 0;
    int matched = 0;
    unsigned direction;
    int x;
    int y;
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL ||
        pool->item_access.items == NULL || context == NULL || context->inventory_updated == NULL ||
        context->rejected == NULL) return -1;
    key = cg_character_pool_inventory_item(pool, number, 0, slot);
    if (key == NULL || key->item.fields[3] != 28) return 0;
    if (cg_character_item_key_targets(&key->item, targets) != 1) return -1;
    key_id = key->item.fields[0];
    direction = (uint32_t)owner->state.integers[7] & 7u;
    x = walk_signed_coordinate((uint32_t)owner->state.integers[5] + (uint32_t)offsets[direction][0]);
    y = walk_signed_coordinate((uint32_t)owner->state.integers[6] + (uint32_t)offsets[direction][1]);
    object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3], owner->state.integers[4], x, y);
    while (object != NULL) {
        if (object->fields[0] == 2) {
            const cg_character_inventory_entry *box = cg_item_pool_get(pool->item_access.items, object->fields[1]);

            if (box != NULL && box->item.fields[3] == 27) {
                found = 1;
                last_box = object->fields[1];
                for (i = 0; i < 16; ++i) {
                    if (targets[i] == box->item.fields[0]) matched = 1;
                }
            }
        } else if (object->fields[0] == 1) {
            cg_character_runtime *npc = cg_character_pool_get(pool, object->fields[1]);

            if (npc != NULL && npc->state.integers[0] == 73) {
                int32_t values[3];
                int accepted = 0;

                if (context->npc_box == NULL) return -1;
                if (!context->npc_box(context->context, npc, values)) return -1;
                if (values[2] == 0) {
                    for (i = 0; i < 16; ++i) {
                        if (targets[i] == values[0]) accepted = 1;
                    }
                    if (values[1] == key_id) accepted = 1;
                    if (!accepted) {
                        context->rejected(context->context, owner, 841);
                        return 0;
                    }
                    if (context->npc_open == NULL || !consume_box_key(pool, owner, slot, context)) return -1;
                    owner = cg_character_pool_get(pool, number);
                    if (owner != NULL) context->npc_open(context->context, npc, owner);
                    return 1;
                }
            }
        }
        object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
    }
    if (!matched) {
        context->rejected(context->context, owner, found ? 841 : 843);
        return 0;
    }
    if (context->boxes == NULL || !consume_box_key(pool, owner, slot, context)) return -1;
    if (cg_character_pool_get(pool, number) == NULL) return 1;
    return cg_character_pool_open_box(pool, number, last_box, context->boxes);
}

int cg_character_pool_use_bomb_attack(cg_character_pool *pool, int number, int slot,
                                        void (*encounter)(void *context, cg_character_runtime *target, int kind),
                                        void *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_inventory_entry *item;
    int radius;
    int32_t first_x;
    int32_t last_x;
    int64_t x;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->objects == NULL || encounter == NULL) return -1;
    item = cg_character_pool_inventory_item(pool, number, 0, slot);
    if (item == NULL) return 0;
    if (cg_map_objects_first(pool->objects, 0, 777, item->item.fields[46], item->item.fields[47]) == NULL) return 1;
    radius = owner->state.integers[65] < 6 ? owner->state.integers[65] : 3;
    first_x = walk_signed_coordinate((uint32_t)owner->state.integers[5] - (uint32_t)radius);
    last_x = walk_signed_coordinate((uint32_t)owner->state.integers[5] + (uint32_t)radius);
    for (x = first_x; x <= last_x; ++x) {
        int32_t first_y = walk_signed_coordinate((uint32_t)owner->state.integers[6] - (uint32_t)radius);
        int32_t last_y = walk_signed_coordinate((uint32_t)owner->state.integers[6] + (uint32_t)radius);
        int64_t y;

        for (y = first_y; y <= last_y; ++y) {
            const cg_map_object *object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3],
                                                                owner->state.integers[4], (int)x, (int)y);

            while (object != NULL) {
                size_t next = object->next;
                cg_character_runtime *target = object->fields[0] == 1 ?
                                                    cg_character_pool_get(pool, object->fields[1]) : NULL;

                if (target != NULL && target != owner && target->state.integers[0] == 1 && target->work_698 == 0) {
                    encounter(context, target, 1);
                }
                object = next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)next);
            }
        }
    }
    return 1;
}

int cg_character_pool_move_house_object(cg_character_pool *pool, int object_number, int floor, int x, int y)
{
    const cg_map_object *object;

    if (pool == NULL) return 0;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[2] != 3) return 0;
    if (object->fields[0] == 2) {
        return cg_item_pool_object(pool->item_access.items, object->fields[1]) == object_number &&
            cg_map_objects_move(pool->objects, object_number, 3, floor, x, y);
    }
    if (object->fields[0] == 1) {
        cg_character_pet_slot *pet = managed_pet(pool, object->fields[1]);

        if (pet == NULL || pet->map_object != object_number || pet->pet.fields[0] != 3 ||
            !cg_map_objects_move(pool->objects, object_number, 3, floor, x, y)) return 0;
        pet->pet.fields[3] = 3;
        pet->pet.fields[4] = floor;
        pet->pet.fields[5] = x;
        pet->pet.fields[6] = y;
        return 1;
    }
    return 0;
}

const cg_character_pet_slot *cg_character_pool_house_pet_for_save(const cg_character_pool *pool,
                                      const cg_map_object *object, const char *cdkey)
{
    const cg_character_pet_slot *pet;
    size_t index;

    if (pool == NULL || object == NULL || cdkey == NULL || object->fields[0] != 1 ||
        object->fields[2] != 3) return NULL;
    pet = cg_character_pool_get_pet(pool, object->fields[1]);
    if (pet == NULL || pet->map_object != object->number || pet->pet.fields[0] != 3 ||
        pet->pet.fields[56] != 0 || pet->mail_attachment_number > 0 ||
        (pet->pet.strings[3][0] != '\0' && strncmp(pet->pet.strings[3], cdkey, 32) != 0) ||
        pet->number < 0 || (size_t)pet->number < pool->pet_base) return NULL;
    index = (size_t)pet->number - pool->pet_base;
    if (index >= pool->pet_capacity || pool->pet_detached[index] == NULL) return NULL;
    return pet;
}

int cg_character_pool_release_saved_house_object(cg_character_pool *pool, const cg_map_object *saved,
                                                  const char *cdkey)
{
    const cg_map_object *object;

    if (pool == NULL || saved == NULL || saved->fields[2] != 3) return 0;
    object = cg_map_objects_get(pool->objects, saved->number);
    if (object == NULL || memcmp(object->fields, saved->fields, sizeof(saved->fields)) != 0) return 0;
    if (saved->fields[0] == 1) {
        const cg_character_pet_slot *pet = cg_character_pool_house_pet_for_save(pool, object, cdkey);

        return pet != NULL && cg_character_pool_release_stored_pet(pool, pet->number);
    }
    if (saved->fields[0] != 2 || pool->item_access.items == NULL ||
        cg_item_pool_object(pool->item_access.items, saved->fields[1]) != saved->number ||
        cg_item_pool_get(pool->item_access.items, saved->fields[1]) == NULL ||
        !cg_map_objects_remove(pool->objects, saved->number)) return 0;
    return cg_item_pool_release(pool->item_access.items, saved->fields[1]);
}

int cg_character_pool_release_item(cg_character_pool *pool, int item_number)
{
    if (pool == NULL || pool->item_access.items == NULL) return 0;
    return cg_item_pool_release(pool->item_access.items, item_number);
}

int cg_character_pool_release_ground_item(cg_character_pool *pool, int object_number)
{
    const cg_map_object *object;
    int number;

    if (pool == NULL || pool->objects == NULL || pool->item_access.items == NULL) return 0;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[0] != 2) return 0;
    number = object->fields[1];
    if (cg_item_pool_get(pool->item_access.items, number) == NULL ||
        cg_item_pool_object(pool->item_access.items, number) != object_number) return 0;
    return cg_map_objects_remove(pool->objects, object_number) &&
               cg_character_pool_release_item(pool, number);
}

int cg_character_pool_release_ground_gold(cg_character_pool *pool, int object_number)
{
    const cg_map_object *object;

    if (pool == NULL || pool->objects == NULL) return 0;
    object = cg_map_objects_get(pool->objects, object_number);
    return object != NULL && object->fields[0] == 3 && cg_map_objects_remove(pool->objects, object_number);
}

int cg_character_pool_detach_inventory(cg_character_pool *pool, int number, int slot,
                                        cg_character_inventory_entry *out)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);

    if (entry == NULL || entry->state.integers[0] != 1) return -1;
    if (pool->item_access.items != NULL) {
        cg_item_references other[12] = {{0}};
        size_t count = 1;
        size_t i;
        int *slots = pool->item_access.inventory(pool->item_access.context, entry, 0);

        other[0].numbers = pool->item_access.inventory(pool->item_access.context, entry, 1);
        other[0].count = entry->bank_inventory_count;
        if (entry->storage2_inventory_numbers != NULL) {
            other[count].numbers = entry->storage2_inventory_numbers;
            other[count].count = entry->storage2_inventory_count;
            ++count;
        }
        if (entry->pets_loaded) {
            for (i = 0; i < 5; ++i) {
                const cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)i);

                if (pet == NULL || (pool->item_slots_owned && !pet->equipment_numbered)) continue;
                other[count].numbers = pool->item_access.pet_equipment(pool->item_access.context, entry, 0, (int)i);
                other[count].count = 5;
                ++count;
                other[count].numbers = &pet->mail_attachment_number;
                other[count].count = 1;
                ++count;
            }
        }
        return cg_item_pool_detach_inventory_entry(pool->item_access.items, slots, entry->inventory_count,
                                                    slot, other, count, out);
    }
    if (entry->inventory == NULL) return -1;
    return cg_character_inventory_detach(entry->inventory, entry->inventory_count, slot, out);
}

int cg_character_pool_expire_inventory(cg_character_pool *pool, int number, int maximum_items,
                                        int32_t current_time, const cg_character_item_expiry_context *context)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    int slot;

    if (entry == NULL || entry->state.integers[0] != 1 || maximum_items < 0 ||
        (size_t)maximum_items > entry->inventory_count ||
        (maximum_items != 0 && entry->inventory == NULL) || context == NULL ||
        context->expired == NULL || context->updated == NULL ||
        (context->released == NULL && pool->item_access.items == NULL)) return 0;
    for (slot = 0; slot < maximum_items; ++slot) {
        cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, slot);
        cg_character_inventory_entry detached;

        if (item == NULL || item->item.fields[68] != 1 || item->item.fields[69] >= current_time) continue;
        context->expired(context->context, entry, slot, &item->item);
        if (cg_character_pool_detach_inventory(pool, number, slot, &detached) != 1) return 0;
        context->updated(context->context, entry, slot, current_time);
        if (context->released != NULL) context->released(context->context, &detached.item);
        else if (!cg_character_pool_release_item(pool, detached.number)) return 0;
    }
    return 1;
}

int cg_character_pool_prepare_food(cg_character_pool *pool, int number, const cg_character_item *item,
                                    int32_t current_time)
{
    cg_character_runtime *target = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet = NULL;
    int32_t *remaining;
    int32_t *deadline;

    if (item == NULL) return 0;
    if (target != NULL) {
        remaining = target->state.integers + 46;
        deadline = &target->eat_deadline;
    } else {
        pet = get_pet_slot(pool, number);
        if (pet == NULL || pet->pet.fields[0] != 3) return 0;
        remaining = pet->pet.fields + 46;
        deadline = &pet->eat_deadline;
    }
    if (item->fields[45] != 5) return 1;
    if (*deadline > 0 && current_time <= *deadline) return 2;
    *remaining = 0;
    *deadline = walk_signed_coordinate((uint32_t)current_time + (uint32_t)item->fields[46]);
    return 1;
}

int cg_character_pool_consume_field_item(cg_character_pool *pool, int number, int slot, int32_t current_time,
                                            const cg_character_item_consumption_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    int32_t remaining;

    if (owner == NULL || owner->state.integers[0] != 1 || owner->inventory == NULL ||
        slot < 0 || (size_t)slot >= owner->inventory_count || context == NULL ||
        context->used == NULL || context->updated == NULL ||
        (context->released == NULL && pool->item_access.items == NULL)) return 0;
    item = cg_character_pool_inventory_item(pool, number, 0, slot);
    if (item == NULL) return 0;
    context->used(context->context, owner, &item->item);
    remaining = walk_signed_coordinate((uint32_t)item->item.fields[9] - 1u);
    if (remaining > 0) {
        item->item.fields[9] = remaining;
    } else {
        if (cg_character_pool_detach_inventory(pool, number, slot, &detached) != 1) return 0;
        if (context->released != NULL) context->released(context->context, &detached.item);
        else if (!cg_character_pool_release_item(pool, detached.number)) return 0;
    }
    context->updated(context->context, owner, slot, current_time);
    return 1;
}

int cg_character_pool_consume_battle_item(cg_character_pool *pool, int number, int slot, int32_t current_time,
                                            const cg_character_item_consumption_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    cg_character_item used;
    int32_t remaining;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        context->updated == NULL ||
        (context->released == NULL && cg_character_pool_items(pool) == NULL)) return 0;
    item = cg_character_pool_inventory_item(pool, number, 0, slot);
    if (item == NULL) return 0;
    used = item->item;
    remaining = walk_signed_coordinate((uint32_t)used.fields[9] - 1u);
    if (remaining > 0) {
        item->item.fields[9] = remaining;
        context->updated(context->context, owner, slot, current_time);
    } else {
        if (cg_character_pool_detach_inventory(pool, number, slot, &detached) != 1) return 0;
        context->updated(context->context, owner, slot, current_time);
        if (context->released != NULL) context->released(context->context, &detached.item);
        else if (!cg_character_pool_release_item(pool, detached.number)) return 0;
    }
    if (context->used != NULL) context->used(context->context, owner, &used);
    return 1;
}

int cg_character_pool_activate_item(cg_character_pool *pool, int number, int target, int slot, int mode,
                                    const cg_character_item_activation_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_inventory_entry *entry;
    const cg_character_item *item;
    int limit;
    int destination;
    int result;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL || context->maximum_items < 0 ||
        (size_t)context->maximum_items > owner->inventory_count) return -1;
    limit = owner->state.integers[32] < context->maximum_items ? owner->state.integers[32] : context->maximum_items;
    if (slot < 0 || slot >= limit || (owner->state.data_flags & 1u) != 0) return 0;
    entry = cg_character_pool_inventory_item(pool, number, 0, slot);
    if (entry == NULL) return 0;
    item = &entry->item;
    if (((uint32_t)item->fields[6] & 1u) == 0 &&
        (owner->work_698 == 0 || item->fields[7] == 0 || item->fields[7] == 2)) return 0;
    destination = cg_character_item_category(item->fields[3], -1);
    if (destination < 0) {
        cg_character_item_activation_rejection reason;

        if (context->rejected == NULL) return -1;
        if (item->fields[63] == 0) reason = CG_CHARACTER_ITEM_ACTIVATION_UNIDENTIFIED;
        else {
            if (memchr(item->strings[7], '\0', sizeof(item->strings[7])) == NULL) return -1;
            if (item->strings[7][0] != '\0') {
                if (context->invoke == NULL || context->check_titles == NULL) return -1;
                result = context->invoke(context->context, owner, target, slot, item->strings[7], mode);
                if (result < 0) return -1;
                if (result > 0) {
                    context->check_titles(context->context, owner);
                    return 1;
                }
            }
            reason = CG_CHARACTER_ITEM_ACTIVATION_NO_HANDLER;
        }
        context->rejected(context->context, owner, reason);
        return 0;
    }
    if (context->equip == NULL) return -1;
    if (destination == 2) {
        destination = cg_character_pool_inventory_item(pool, number, 0, 2) == NULL ? 2 : 3;
    } else if (destination == 5) {
        const cg_character_inventory_entry *first = cg_character_pool_inventory_item(pool, number, 0, 5);
        const cg_character_inventory_entry *second = cg_character_pool_inventory_item(pool, number, 0, 6);

        if (first != NULL && first->item.fields[3] != item->fields[3] &&
            (second == NULL || second->item.fields[3] == item->fields[3])) destination = 6;
    }
    return context->equip(context->context, owner, slot, destination);
}

int cg_character_pool_use_field_item_direct(cg_character_pool *pool, int number, int slot, int target_number,
                                        int32_t current_time, const cg_character_item_use_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_item_target target;
    cg_character_inventory_entry *entry;
    cg_character_item *item;
    cg_character_item_field_values effects;
    int32_t actual[7];
    int kind;
    int loyalty_allowed = 0;
    int result;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        context->consumption == NULL || context->consumption->used == NULL ||
        context->consumption->updated == NULL ||
        (context->consumption->released == NULL && pool->item_access.items == NULL) ||
        context->rejected == NULL || context->applied == NULL) return 0;
    target.character = cg_character_pool_get(pool, target_number);
    target.pet = target.character == NULL ? cg_character_pool_get_pet(pool, target_number) : NULL;
    if (target.character == NULL && target.pet == NULL) return 1;
    entry = cg_character_pool_inventory_item(pool, number, 0, slot);
    if (entry == NULL) return 1;
    item = &entry->item;
    if (memchr(item->strings[3], '\0', sizeof(item->strings[3])) == NULL) return 0;
    result = cg_character_pool_prepare_food(pool, target_number, item, current_time);
    if (result == 0) return 0;
    if (result == 2) {
        context->rejected(context->context, owner, &target, CG_ITEM_USE_FOOD_ACTIVE);
        return 1;
    }
    kind = target.character != NULL ? target.character->state.integers[0] : target.pet->pet.fields[0];
    if (kind == 3 && strstr(item->strings[3], "LO") != NULL) {
        if (target.pet != NULL) {
            loyalty_allowed = strncmp(owner->state.cdkey, target.pet->pet.strings[2], 32) == 0 ||
                                strncmp(owner->state.cdkey, target.pet->pet.strings[3], 32) == 0;
        } else {
            if (context->loyalty_allowed == NULL) return 0;
            loyalty_allowed = context->loyalty_allowed(context->context, owner, target.character);
        }
    }
    result = cg_character_item_field_effects(item, kind, loyalty_allowed, context->random, context->random_context, &effects);
    if (result == 0) return 0;
    if (result == 2) {
        context->rejected(context->context, owner, &target, CG_ITEM_USE_PET_SKILL_SLOTS);
        return 1;
    }
    if (effects.mask == 0) return 1;
    result = cg_character_pool_apply_item_effects(pool, target_number, &effects, actual);
    if (result == 0) return 0;
    if (result != 1) {
        cg_character_item_use_rejection reason = result == 2 ? CG_ITEM_USE_INJURY_WORSEN :
                                                    result == 3 ? CG_ITEM_USE_INJURY_HEAL : CG_ITEM_USE_NO_SKILL_SLOTS;

        context->rejected(context->context, owner, &target, reason);
        return 1;
    }
    context->applied(context->context, owner, &target, &effects, actual);
    return cg_character_pool_consume_field_item(pool, number, slot, current_time, context->consumption);
}

int cg_character_pool_use_field_item(cg_character_pool *pool, int number, int slot, int target_index,
                                        int32_t current_time, const cg_character_item_use_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_item_target target;
    int result;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        context->consumption == NULL || context->consumption->used == NULL ||
        context->consumption->updated == NULL ||
        (context->consumption->released == NULL && pool->item_access.items == NULL) ||
        context->rejected == NULL || context->applied == NULL) return 0;
    result = cg_character_pool_item_target(pool, number, target_index, context->targets, &target);
    if (result < 0) return 0;
    if (result == 0) return 1;
    return cg_character_pool_use_field_item_direct(pool, number, slot, owner->item_targets[target_index], current_time, context);
}

int cg_character_pool_enable_periodic_item(cg_character_pool *pool, int number, int slot,
                                            const cg_character_periodic_item_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *entry;
    cg_character_item *item;
    const char *message;

    if (owner == NULL || owner->state.integers[0] != 1 || owner->inventory == NULL ||
        slot < 0 || (size_t)slot >= owner->inventory_count || context == NULL ||
        context->message == NULL) return -1;
    entry = cg_character_pool_inventory_item(pool, number, 0, slot);
    if (entry == NULL) return 0;
    item = &entry->item;
    if (item->fields[45] != 22) return 0;
    if (item->fields[47] != 0) {
        message = context->already_enabled;
    } else if (owner->work_a3c != 0) {
        message = context->another_enabled;
    } else {
        if (context->recalculate == NULL || context->owner_updated == NULL ||
            context->details_updated == NULL || context->party_updated == NULL) return -1;
        item->fields[47] = 1;
        owner->work_a3c = 1;
        context->message(context->context, owner, context->enabled == NULL ? "" : context->enabled);
        context->recalculate(context->context, owner);
        context->owner_updated(context->context, owner);
        context->details_updated(context->context, owner);
        context->party_updated(context->context, owner);
        return 1;
    }
    context->message(context->context, owner, message == NULL ? "" : message);
    return 0;
}

int cg_character_pool_tick_periodic_item(cg_character_pool *pool, int number, int maximum_items,
                                            int32_t current_time, const cg_character_periodic_item_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *entry;
    cg_character_item *item;
    cg_character_inventory_entry detached;
    int32_t remaining;
    int slot;

    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (owner->work_a3c == 0 ||
        walk_signed_coordinate((uint32_t)current_time - (uint32_t)owner->work_a40) <= 60) return 1;
    if (maximum_items < 28 || (size_t)maximum_items > owner->inventory_count ||
        owner->inventory == NULL || context == NULL || context->prepared == NULL ||
        context->updated == NULL || context->exhausted == NULL ||
        (context->released == NULL && pool->item_access.items == NULL) ||
        context->recalculate == NULL || context->owner_updated == NULL ||
        context->details_updated == NULL || context->party_updated == NULL) return 0;
    owner->work_a40 = current_time;
    for (slot = 8; slot < 28; ++slot) {
        entry = cg_character_pool_inventory_item(pool, number, 0, slot);
        if (entry != NULL && entry->item.fields[45] == 22 && entry->item.fields[47] > 0) break;
    }
    if (slot == 28) {
        owner->work_a3c = 0;
        return 1;
    }
    item = &entry->item;
    remaining = walk_signed_coordinate((uint32_t)item->fields[46] - 1u);
    if (remaining < 0) {
        item->fields[47] = -1;
        owner->work_a3c = 0;
        context->exhausted(context->context, owner, item);
        if (cg_character_pool_detach_inventory(pool, number, slot, &detached) != 1) return 0;
        context->updated(context->context, owner, slot, current_time);
        if (context->released != NULL) context->released(context->context, &detached.item);
        else if (!cg_character_pool_release_item(pool, detached.number)) return 0;
        context->recalculate(context->context, owner);
        context->owner_updated(context->context, owner);
        context->details_updated(context->context, owner);
        context->party_updated(context->context, owner);
    } else {
        item->fields[58] = remaining / 5 + 0x1ab404;
        item->fields[46] = remaining;
        context->prepared(context->context, owner, slot, item);
        context->updated(context->context, owner, slot, current_time);
    }
    return 1;
}

int cg_character_pool_prepare_equipment(cg_character_pool *pool, int number,
                                        const cg_job_table *jobs, const cg_suit_table *suits,
                                        const cg_skill_table *skills,
                                        const cg_skill_group_table *groups,
                                        int (*extended_rank)(void *context, int job_index, int type),
                                        void *context)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    const cg_character_item **equipment;
    int *enabled;
    int *participating;
    cg_character_stat_adjustment adjustment;
    int32_t active[16];
    size_t count;
    size_t slots;
    size_t i;
    int limit;
    int result = 0;

    if (entry == NULL || entry->inventory == NULL || jobs == NULL ||
        (jobs->count != 0 && jobs->entries == NULL)) return 0;
    slots = entry->inventory_count < 8 ? 8 : entry->inventory_count;
    if (slots > SIZE_MAX / sizeof(*equipment) || slots > SIZE_MAX / sizeof(*enabled)) return 0;
    equipment = calloc(slots, sizeof(*equipment));
    enabled = calloc(slots, sizeof(*enabled));
    participating = calloc(slots, sizeof(*participating));
    if (equipment == NULL || enabled == NULL || participating == NULL) goto done;
    for (i = 0; i < entry->inventory_count; ++i) {
        const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)i);

        if (item != NULL) {
            equipment[i] = &item->item;
            enabled[i] = item->runtime_enabled;
        }
    }
    if (!cg_character_equipment_level_limit(equipment, entry->state.integers[8], jobs,
                                            entry->state.integers[50], extended_rank, context, &limit) ||
        !cg_character_equipment_enabled(equipment, slots, jobs, entry->state.integers[50], limit,
                                            extended_rank, context, enabled, participating) ||
        !cg_character_equipment_base_adjustment(equipment, participating, slots, &adjustment) ||
        !cg_character_equipment_suits(equipment, entry->inventory_count,
                                        enabled, suits, active, &count) ||
        !cg_character_skills_equipment_adjustments(entry->skills, entry->skill_count,
                                                    equipment, participating, slots, skills,
                                                    groups, entry->work_720, entry->work_718)) goto done;
    entry->level_limit = limit;
    memcpy(entry->equipment_enabled, enabled, sizeof(entry->equipment_enabled));
    memcpy(entry->equipment_participating, participating, sizeof(entry->equipment_participating));
    for (i = 0; i < entry->inventory_count; ++i) {
        cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)i);

        if (item == NULL) continue;
        item->runtime_enabled = enabled[i];
        item->participating = participating[i];
    }
    entry->equipment_adjustment = adjustment;
    memcpy(entry->active_suits, active, sizeof(active));
    entry->active_suit_count = count;
    entry->work_a94 = -1;
    entry->work_a90 = 0;
    entry->work_a9c = -1;
    entry->work_a98 = -1;
    entry->work_aa0 = -1;
    result = 1;

done:
    free(participating);
    free(enabled);
    free(equipment);
    return result;
}

int cg_character_pool_prepare_head_covers(cg_character_pool *pool, int number,
                                            const cg_head_cover_table *covers,
                                            const cg_head_gear_table *gear, int mode)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    int32_t ids[8] = {0};
    int enabled[8] = {0};
    size_t count;
    size_t i;

    if (entry == NULL || entry->inventory == NULL || entry->state.integers[0] != 1) return 0;
    count = entry->inventory_count < 8 ? entry->inventory_count : 8;
    for (i = 0; i < count; ++i) {
        const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)i);

        if (item == NULL) continue;
        ids[i] = item->item.fields[0];
        enabled[i] = entry->equipment_enabled[i];
    }
    if (!cg_head_cover_select(covers, gear, mode, ids, enabled, count, entry->head_effects)) return 0;
    if (entry->pets_loaded) {
        for (i = 0; i < 5; ++i) {
            cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)i);

            if (pet == NULL) continue;
            read_pet_equipment_view(pool, number, 0, (int)i, pet);
            if (!cg_character_pet_prepare_head_covers(pet, covers, gear, mode)) return 0;
        }
    }
    return 1;
}

static int character_object_record(const cg_character_runtime *character,
                                        const cg_map_object *object,
                                        const cg_character_object_context *context,
                                        char *output, size_t capacity, size_t *length,
                                        const cg_character_pet_slot *displayed)
{
    cg_world_character_object display = {0};
    char effects[96] = {0};
    char pet_extra[160] = {0};
    char extra[256];
    const char *title = "";
    int32_t flags = 0;
    size_t effects_length;
    int index;
    int written;

    if (character == NULL || !character->active || object == NULL || context == NULL ||
        output == NULL || length == NULL || character->state.integers[0] != 1 ||
        object->fields[0] != 1 || object->fields[1] != character->number ||
        object->number != character->map_object || context->guild_name == NULL ||
        context->guild_title == NULL || context->extra == NULL ||
        (context->extra[0] != '\0' && context->extra[0] != '|') ||
        memchr(character->state.name, '\0', sizeof(character->state.name)) == NULL ||
        memchr(character->state.own_title, '\0', sizeof(character->state.own_title)) == NULL ||
        (context->titles != NULL && context->titles->count != 0 && context->titles->entries == NULL)) return -1;
    if ((character->other_flags & (1u << 6)) != 0) return 0;
    index = character->state.integers[62];
    if (index >= 0 && index < 48 && character->titles[index].id >= 0) {
        index = cg_title_names_find_index(context->titles, character->titles[index].id);
        if (index >= 0) {
            title = (const char *)context->titles->entries[index].name;
            if (memchr(title, '\0', sizeof(context->titles->entries[index].name)) == NULL) return -1;
        }
    }
    if (character->work_7f8 == 0 && character->work_8a8 <= 0 &&
        (character->work_698 == 0 || character->work_5398 <= 0) &&
        !cg_world_protocol_character_effects(context->head_mode, character->head_effects,
                context->head_gear, effects, sizeof(effects), &effects_length, &flags)) return -1;
    if (character->display_pet >= 0 && character->work_82c == 0) {
        const cg_character_pet *pet;
        const char *name;
        uint32_t bits;
        int32_t frame;

        if (character->display_pet >= 5 || !character->pets_loaded ||
            displayed == NULL || !displayed->present) return -1;
        pet = &displayed->pet;
        if (memchr(pet->strings[0], '\0', sizeof(pet->strings[0])) == NULL ||
            memchr(pet->strings[1], '\0', sizeof(pet->strings[1])) == NULL) return -1;
        name = pet->strings[1][0] == '\0' ? pet->strings[0] : pet->strings[1];
        bits = ((uint32_t)character->pet_direction * 5u + 5u) * 2u +
                    (uint32_t)character->pet_frame + 1u;
        frame = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
        written = snprintf(pet_extra, sizeof(pet_extra), "|%d|%d|%d|%d|%s",
                            (int)pet->fields[1], (int)frame,
                            (int)pet->fields[8], (int)pet->fields[38], name);
        if (written < 0 || (size_t)written >= sizeof(pet_extra)) return -1;
        flags |= 4;
    }
    written = snprintf(extra, sizeof(extra), "%s%s%s", effects, pet_extra, context->extra);
    if (written < 0 || (size_t)written >= sizeof(extra)) return -1;
    display.kind = 1;
    display.number = object->number;
    display.x = object->fields[3];
    display.y = object->fields[4];
    display.direction = character->state.integers[7];
    display.image = character->state.integers[1];
    display.level = character->state.integers[8];
    display.name_color = character->work_8a8 > 0 ? 4 :
                            character->work_4254 == 1 ? 8 : character->state.integers[44];
    display.popup_color = character->state.integers[246];
    display.name = character->state.name;
    display.own_title = character->state.own_title;
    display.guild_name = context->guild_name;
    display.guild_title = context->guild_title;
    display.title = title;
    {
        uint32_t bits = (uint32_t)flags | (uint32_t)context->extra_flags;

        display.extra_flags = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    }
    display.extra = extra;
    return cg_world_protocol_character_record(&display, output, capacity, length) ? 1 : -1;
}

int cg_character_runtime_object_record(const cg_character_runtime *character,
                                        const cg_map_object *object,
                                        const cg_character_object_context *context,
                                        char *output, size_t capacity, size_t *length)
{
    const cg_character_pet_slot *displayed = NULL;

    if (character != NULL && character->pets_loaded &&
        character->display_pet >= 0 && character->display_pet < 5) {
        displayed = character->pets + character->display_pet;
    }
    return character_object_record(character, object, context, output, capacity, length, displayed);
}

int cg_character_npc_object_record(const cg_character_runtime *character, const cg_map_object *object,
                                   char *output, size_t capacity)
{
    cg_world_character_object npc = {0};
    size_t length;

    if (character->state.integers[1] == 0) return 0;
    npc.kind = 1;
    npc.number = object->number;
    npc.x = object->fields[3];
    npc.y = object->fields[4];
    npc.direction = character->state.integers[7];
    npc.image = character->state.integers[1];
    npc.name = character->state.name;
    npc.own_title = "";
    npc.guild_name = "";
    npc.guild_title = "";
    npc.title = "";
    npc.extra = "";
    return cg_world_protocol_character_record(&npc, output, capacity, &length) ? 1 : -1;
}

int cg_character_pool_object_display(void *context, const cg_character_login_state *viewer,
                                    const cg_map_object *object, char *output, size_t capacity)
{
    cg_character_world_display *display = context;
    cg_character_runtime *character;
    cg_character_object_context appearance;
    size_t length;

    if (display == NULL || object == NULL || output == NULL || capacity == 0) return -1;
    if (object->fields[0] == 3) {
        return cg_world_protocol_ground_gold_record(object->number, object->fields[3],
                    object->fields[4], object->fields[1], output, capacity, &length) ? 1 : -1;
    }
    if (object->fields[0] != 1 && object->fields[0] != 2) return 0;
    if (object->fields[0] == 2 && display->item != NULL) {
        const cg_character_item *item = display->item(display->context, object->fields[1]);

        if (item == NULL) return 0;
        return cg_character_item_ground_record(item, object->number, object->fields[3],
                                                object->fields[4], display->extended_image,
                                                display->context, output, capacity, &length);
    }
    if (object->fields[0] == 1) {
        const cg_character_pet_slot *pet;

        character = cg_character_pool_get(display->pool, object->fields[1]);
        if (character != NULL && character->state.integers[0] == 1) {
            appearance = display->appearance;
            if (display->configure != NULL &&
                !display->configure(display->context, character, &appearance)) return -1;
            return character_object_record(character, object, &appearance, output, capacity, &length,
                cg_character_pool_pet(display->pool, character->number, 0, character->display_pet));
        }
        if (character != NULL && character->npc_definition != NULL &&
            character->map_object == object->number) {
            return cg_character_npc_object_record(character, object, output, capacity);
        }
        pet = cg_character_pool_get_pet(display->pool, object->fields[1]);
        if (pet != NULL && pet->map_object == object->number) {
            return cg_character_pet_object_record(pet, object, display->appearance.head_mode,
                            display->appearance.head_gear, output, capacity, &length);
        }
    }
    return display->other == NULL ? -1 :
            display->other(display->context, viewer, object, output, capacity);
}

int cg_character_pool_rebuild_suits(cg_character_pool *pool, int number,
                                    const int enabled[8], const cg_suit_table *suits)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    const cg_character_item *equipment[8] = {0};
    size_t count;
    size_t i;

    if (entry == NULL || entry->inventory == NULL) return 0;
    count = entry->inventory_count < 8 ? entry->inventory_count : 8;
    for (i = 0; i < count; ++i) {
        const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)i);

        if (item != NULL) equipment[i] = &item->item;
    }
    if (!cg_character_equipment_suits(equipment, count, enabled, suits, entry->active_suits,
                                        &entry->active_suit_count)) return 0;
    entry->work_a94 = -1;
    entry->work_a90 = 0;
    entry->work_a9c = -1;
    entry->work_a98 = -1;
    entry->work_aa0 = -1;
    return 1;
}

int cg_character_pool_load_pets(cg_character_pool *pool, int number, uint32_t current_time)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_slot pets[5];
    const cg_character_snapshot *snapshot;
    size_t i;
    int display_pet = -1;

    if (entry == NULL || entry->source == NULL || entry->source->character == NULL || entry->pets_loaded) return 0;
    snapshot = entry->source->character;
    if (snapshot->count != 431 || snapshot->values == NULL || snapshot->lengths == NULL ||
        !cg_character_pets_load(entry->source->pets, pets) ||
        (!pool->item_slots_owned && !cg_character_pets_load_equipment(entry->source->items, pets))) return 0;
    for (i = 0; i < 5; ++i) {
        pets[i].sequence = snapshot->values[267 + i] == NULL ? 0 :
                                atoi((const char *)snapshot->values[267 + i]);
        if (pets[i].present && !cg_character_pet_prepare_weight(pets + i)) return 0;
        if (pets[i].present) {
            pets[i].pet.data_flags &= ~UINT32_C(1);
            if (pets[i].pet.fields[46] > 0) {
                uint32_t deadline = (uint32_t)pets[i].pet.fields[46] + current_time;

                pets[i].eat_deadline = deadline <= INT32_MAX ? (int32_t)deadline :
                                        -1 - (int32_t)(UINT32_MAX - deadline);
            } else {
                pets[i].pet.fields[46] = 0;
                pets[i].eat_deadline = 0;
            }
        }
        if (pets[i].present && ((uint32_t)pets[i].pet.fields[70] & 0x10u) != 0) {
            size_t j;

            for (j = 0; j < 10 && pets[i].pet.skills[j] != 25600; ++j) {}
            if (j < 10) display_pet = (int)i;
            else {
                uint32_t flags = (uint32_t)pets[i].pet.fields[70] & ~UINT32_C(0x10);

                pets[i].pet.fields[70] = flags <= INT32_MAX ? (int32_t)flags :
                                            -1 - (int32_t)(UINT32_MAX - flags);
            }
        }
    }
    if (pool->pet_capacity != 0) {
        for (i = 0; i < 5; ++i) {
            if (!pets[i].present) continue;
            pets[i].number = acquire_pet_number(pool);
            if (pets[i].number < 0) {
                size_t released;

                for (released = 0; released < i; ++released) {
                    if (pets[released].present) release_pet_number(pool, pets[released].number);
                }
                return 0;
            }
        }
    }
    if (pool->item_slots_owned && !load_numbered_pet_equipment(pool, entry->source->items, pets, 5, 0)) {
        for (i = 0; i < 5; ++i) {
            if (pets[i].present) release_pet_number(pool, pets[i].number);
        }
        return 0;
    }
    for (i = 0; i < 5; ++i) {
        if (pets[i].present) pets[i].owner_number = number;
        publish_pet(pool, pets + i);
    }
    memcpy(entry->pets, pets, sizeof(pets));
    entry->pets_loaded = 1;
    entry->display_pet = display_pet;
    entry->pet_frame = -1;
    entry->pet_direction = entry->state.integers[7];
    return 1;
}

int cg_character_runtime_write(const cg_character_runtime *character, uint32_t current_time,
                                cg_character_bundle **out)
{
    cg_character_bundle *pending;
    cg_character_snapshot *titles;
    cg_character_rows *items = NULL;
    const cg_character_bundle *source;
    size_t i;

    if (character == NULL || !character->active || out == NULL || character->source == NULL ||
        character->skills == NULL || character->inventory == NULL || !character->pets_loaded ||
        memchr(character->state.cdkey, '\0', sizeof(character->state.cdkey)) == NULL) return 0;
    source = character->source;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    if (!cg_character_titles_write(character->titles, source->character, &titles)) goto failed;
    if (!cg_character_login_state_write(&character->state, titles, current_time, &pending->character)) {
        cg_character_snapshot_free(titles);
        goto failed;
    }
    cg_character_snapshot_free(titles);
    for (i = 0; i < 5; ++i) {
        unsigned char *value;
        char number[16];
        int length = snprintf(number, sizeof(number), "%d", (int)character->pets[i].sequence);

        if (length < 0 || (size_t)length >= sizeof(number)) goto failed;
        value = malloc((size_t)length + 1);
        if (value == NULL) goto failed;
        memcpy(value, number, (size_t)length + 1);
        free(pending->character->values[267 + i]);
        pending->character->values[267 + i] = value;
        pending->character->lengths[267 + i] = (size_t)length;
    }
    if (!cg_character_skills_write(character->skills, character->skill_count, source->skills, &pending->skills) ||
        !cg_character_addressbook_write(character->addressbook, character->state.cdkey,
                                        character->state.integers[49], &pending->addressbook) ||
        !cg_character_inventory_write(character->inventory, character->inventory_count, source->items,
                                        character->state.cdkey, character->state.integers[49], &items)) goto failed;
    if (character->bank_inventory != NULL) {
        cg_character_rows *bank_items;

        if (!cg_character_bank_inventory_write(character->bank_inventory, character->bank_inventory_count,
                items, character->state.cdkey, character->state.integers[49], &bank_items)) goto failed;
        cg_character_rows_free(items);
        items = bank_items;
    }
    if (character->storage2_inventory != NULL) {
        cg_character_rows *storage2_items;

        if (!cg_character_storage2_inventory_write(character->storage2_inventory, character->storage2_inventory_count,
                items, character->state.cdkey, character->state.integers[49], &storage2_items)) goto failed;
        cg_character_rows_free(items);
        items = storage2_items;
    }
    if (!cg_character_pet_equipment_write(character->pets, items, character->state.cdkey,
                                            character->state.integers[49], &pending->items) ||
        !cg_character_pets_write(character->pets, source->pets, character->state.cdkey,
                                    character->state.integers[49], &pending->pets)) goto failed;
    if (character->bank_pets != NULL) {
        cg_character_rows *bank_items;
        cg_character_rows *bank_pets;

        if (!cg_character_bank_pet_equipment_write(character->bank_pets, character->bank_pet_count,
                pending->items, character->state.cdkey, character->state.integers[49], &bank_items)) goto failed;
        cg_character_rows_free(pending->items);
        pending->items = bank_items;
        if (!cg_character_bank_pets_write(character->bank_pets, character->bank_pet_count,
                pending->pets, character->state.cdkey, character->state.integers[49], &bank_pets)) goto failed;
        cg_character_rows_free(pending->pets);
        pending->pets = bank_pets;
    }
    cg_character_rows_free(items);
    *out = pending;
    return 1;

failed:
    cg_character_rows_free(items);
    cg_character_bundle_free(pending);
    return 0;
}

int cg_character_pool_login_gate(cg_character_pool *pool, int number,
                                    const cg_character_login_gate_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_login_state destination;
    cg_character_item_drop_context drop;
    uint32_t flags;
    int changed;
    int days;
    size_t slot;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        context->daily == NULL || context->points == NULL ||
        context->seconds_since_midnight < 0 || context->seconds_since_midnight >= 86400 ||
        context->fever_updated == NULL || context->daily_updated == NULL ||
        context->dismount == NULL || context->leave_party == NULL || context->recalculate == NULL ||
        context->appearance_updated == NULL || context->pet_updated == NULL ||
        context->flags_updated == NULL || context->gold_rank_updated == NULL ||
        context->save == NULL || context->move == NULL ||
        (owner->work_698 != 0 && owner->work_69c >= 0 && context->battle_exit == NULL)) return 0;
    for (slot = 0; slot < owner->inventory_count; ++slot) {
        const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)slot);

        if (item != NULL && item->item.fields[52] == 1 && context->drop == NULL) return 0;
    }
    if (owner->work_698 != 0 && owner->work_69c >= 0) {
        context->battle_exit(context->context, owner);
        owner->work_894 = 0;
    }
    cg_character_login_update_fame(&owner->state, context->current_time);
    if (!cg_character_login_stop_fever(&owner->state, context->current_time,
            context->daily->maximum_fever_hours, &owner->fever_deadline, &changed)) return 0;
    if (changed) context->fever_updated(context->context, owner);
    if (!cg_character_login_daily(&owner->state, context->current_time, context->seconds_since_midnight,
                                    context->daily, &days)) return 0;
    context->fever_updated(context->context, owner);
    if (days > 0) context->daily_updated(context->context, owner, days);
    owner->work_7f8 = 0;
    owner->work_5390 = -1;
    if (owner->work_7d8 != -1) context->dismount(context->context, owner);
    if (context->drop != NULL) {
        drop = *context->drop;
        drop.current_time = context->current_time;
        for (slot = 0; slot < owner->inventory_count; ++slot) {
            const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)slot);

            if (item != NULL && item->item.fields[52] == 1) {
                cg_character_pool_drop_item(pool, number, (int)slot, &drop);
            }
        }
    }
    context->leave_party(context->context, owner);
    if (owner->work_8a8 > 0) {
        flags = (uint32_t)owner->state.integers[77] & ~UINT32_C(2);
        owner->state.integers[77] = flags <= INT32_MAX ? (int32_t)flags :
                                                    -1 - (int32_t)(UINT32_MAX - flags);
        owner->work_8a8 = 0;
        owner->state.integers[2] = owner->state.integers[262];
    }
    owner->other_flags &= ~UINT32_C(0x60);
    context->recalculate(context->context, owner);
    context->appearance_updated(context->context, owner);
    for (slot = 0; slot < 5; ++slot) {
        cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)slot);

        if (pet == NULL) continue;
        pet->pet.data_flags &= ~UINT32_C(1);
        context->pet_updated(context->context, owner, (int)slot, UINT32_C(0x1000000));
    }
    owner->state.data_flags &= ~UINT32_C(0x10);
    flags = owner->state.data_flags;
    flags = ((flags >> 3) & 1u) | ((flags >> 2) & 4u) | ((flags >> 2) & 8u) |
            ((flags >> 2) & 16u) | ((flags >> 2) & 32u) | ((flags >> 4) & 64u);
    context->flags_updated(context->context, owner, flags);
    if ((owner->state.data_flags & 4u) != 0) context->gold_rank_updated(context->context, owner);
    owner->state.integers[252] = context->current_time <= INT32_MAX ? (int32_t)context->current_time :
                                                    -1 - (int32_t)(UINT32_MAX - context->current_time);
    context->save(context->context, owner);
    destination = owner->state;
    if (!cg_character_login_choose_point(&destination, context->points, context->random,
                                            context->random_context)) return 0;
    context->move(context->context, owner, destination.integers + 3);
    return 1;
}

int cg_character_runtime_logout_write(const cg_character_runtime *character,
                                        const cg_character_logout_context *context,
                                        uint32_t current_time, cg_character_bundle **out)
{
    cg_character_runtime pending;
    cg_character_login_position_context position;
    int32_t fever_deadline;
    size_t i;

    if (character == NULL || context == NULL || context->position == NULL || out == NULL) return 0;
    pending = *character;
    position = *context->position;
    position.current_time = current_time;
    fever_deadline = character->fever_deadline;
    if (!cg_character_logout_timers(&pending.state, current_time, character->eat_deadline,
                                        &fever_deadline, context->fever_hours) ||
        !cg_character_logout_position(&pending.state, &position,
                                        character->login_time, context->retry_window)) return 0;
    if (pending.work_8a8 > 0) {
        uint32_t flags = (uint32_t)pending.state.integers[77] & ~UINT32_C(2);

        pending.state.integers[77] = flags <= INT32_MAX ? (int32_t)flags :
                                        -1 - (int32_t)(UINT32_MAX - flags);
        pending.state.integers[2] = pending.state.integers[262];
        pending.work_8a8 = 0;
    }
    for (i = 0; i < 5; ++i) {
        int32_t remaining = 0;

        if (!pending.pets[i].present) continue;
        if (pending.pets[i].eat_deadline > 0) {
            uint32_t difference = (uint32_t)pending.pets[i].eat_deadline - current_time;

            remaining = difference <= INT32_MAX ? (int32_t)difference :
                            -1 - (int32_t)(UINT32_MAX - difference);
            if (remaining < 0) remaining = 0;
        }
        pending.pets[i].pet.fields[46] = remaining;
    }
    return cg_character_runtime_write(&pending, current_time, out);
}

static void read_pet_equipment_view(cg_character_pool *pool, int number, int bank, int pet_slot,
                                    cg_character_pet_slot *view)
{
    int slot;

    if (!view->present) return;
    for (slot = 0; slot < 5; ++slot) {
        const cg_character_inventory_entry *item = cg_character_pool_pet_equipment_item(pool, number, bank, pet_slot, slot);

        if (item == NULL) memset(view->equipment + slot, 0, sizeof(*view->equipment));
        else view->equipment[slot] = *item;
    }
}

static int write_inventory_views(cg_character_pool *pool, int number,
                                const cg_character_logout_context *logout, int house_item_floor,
                                uint32_t current_time, cg_character_bundle **out)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_runtime pending;
    cg_character_inventory_entry *views[2] = {NULL, NULL};
    cg_character_inventory_entry storage2[20] = {{0}};
    cg_character_pet_slot house_pets[5];
    size_t house_pet_count = 0;
    size_t captured = 0;
    cg_character_pet_slot *bank_pets = NULL;
    size_t i;
    int bank;
    int result = 0;

    if (entry == NULL || entry->inventory == NULL || out == NULL) return 0;
    if (entry->house_pets != NULL) memcpy(house_pets, entry->house_pets, sizeof(house_pets));
    pending = *entry;
    for (bank = 0; bank < 2; ++bank) {
        size_t count = bank ? entry->bank_inventory_count : entry->inventory_count;

        if (bank && entry->bank_inventory == NULL) continue;
        if (count > INT_MAX || count > SIZE_MAX / sizeof(*views[bank])) goto done;
        views[bank] = calloc(count == 0 ? 1 : count, sizeof(*views[bank]));
        if (views[bank] == NULL) goto done;
        for (i = 0; i < count; ++i) {
            const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, bank, (int)i);

            if (item != NULL) views[bank][i] = *item;
        }
    }
    for (i = 0; i < 5; ++i) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)i);

        if (pet != NULL) pending.pets[i] = *pet;
        else pending.pets[i].present = 0;
        pending.pets[i].sequence = entry->pets[i].sequence;
        read_pet_equipment_view(pool, number, 0, (int)i, pending.pets + i);
    }
    if (entry->bank_pets != NULL) {
        if (entry->bank_pet_count > INT_MAX || entry->bank_pet_count > SIZE_MAX / sizeof(*bank_pets)) goto done;
        bank_pets = calloc(entry->bank_pet_count == 0 ? 1 : entry->bank_pet_count, sizeof(*bank_pets));
        if (bank_pets == NULL) goto done;
        for (i = 0; i < entry->bank_pet_count; ++i) {
            const cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 1, (int)i);

            bank_pets[i] = pet == NULL ? entry->bank_pets[i] : *pet;
            if (pet == NULL) bank_pets[i].present = 0;
            bank_pets[i].sequence = entry->bank_pets[i].sequence;
            read_pet_equipment_view(pool, number, 1, (int)i, bank_pets + i);
        }
        pending.bank_pets = bank_pets;
    }
    if (entry->storage2_inventory != NULL) {
        if (entry->storage2_inventory_count > 20) goto done;
        for (i = 0; i < entry->storage2_inventory_count; ++i) {
            const cg_character_inventory_entry *item = cg_character_pool_storage2_item(pool, number, (int)i);

            if (item != NULL) storage2[i] = *item;
        }
        pending.storage2_inventory = storage2;
    }
    if (house_item_floor > 0 && pool->objects != NULL &&
        pool->item_access.items != NULL) {
        size_t slot = 0;
        size_t pet_slot = 0;
        size_t capacity = cg_map_objects_capacity(pool->objects);

        if (entry->house_pets == NULL &&
            (!cg_character_house_pets_load(entry->source->pets, house_pets) ||
             !cg_character_house_pets_load_equipment(entry->source->items, house_pets))) goto done;

        for (i = 0; i < capacity && i <= INT_MAX; ++i) {
            const cg_map_object *object = cg_map_objects_get(pool->objects, (int)i);
            const cg_character_inventory_entry *item;

            if (object == NULL || object->fields[2] != 3 || object->fields[5] != house_item_floor) continue;
            if (object->fields[0] == 1) {
                const cg_character_pet_slot *pet =
                    cg_character_pool_house_pet_for_save(pool, object, entry->state.cdkey);

                if (pet == NULL) continue;
                while (pet_slot < 5 && house_pets[pet_slot].present) ++pet_slot;
                if (pet_slot == 5) goto done;
                house_pets[pet_slot] = *pet;
                if (pet->equipment_numbered) {
                    for (size_t equipment = 0; equipment < 5; ++equipment) {
                        const cg_character_inventory_entry *worn =
                            cg_item_pool_get(pool->item_access.items, pet->equipment_numbers[equipment]);

                        memset(house_pets[pet_slot].equipment + equipment, 0,
                               sizeof(house_pets[pet_slot].equipment[equipment]));
                        if (worn != NULL) house_pets[pet_slot].equipment[equipment] = *worn;
                    }
                }
                house_pets[pet_slot].pet.fields[71] = object->fields[3];
                house_pets[pet_slot].pet.fields[72] = object->fields[4];
                ++pet_slot;
                ++house_pet_count;
                if (logout != NULL && logout->house_saved_objects != NULL) logout->house_saved_objects[captured++] = *object;
                continue;
            }
            if (object->fields[0] != 2) continue;
            item = cg_item_pool_get(pool->item_access.items, object->fields[1]);
            if (item == NULL || cg_item_pool_object(pool->item_access.items, object->fields[1]) != (int)i) goto done;
            while (slot < 20 && storage2[slot].present) ++slot;
            if (slot == 20) goto done;
            storage2[slot] = *item;
            storage2[slot].item.fields[75] = object->fields[3];
            storage2[slot].item.fields[76] = object->fields[4];
            if (logout != NULL && logout->house_saved_objects != NULL) logout->house_saved_objects[captured++] = *object;
            ++slot;
        }
        pending.storage2_inventory = storage2;
        pending.storage2_inventory_count = 20;
    }
    pending.inventory = views[0];
    pending.bank_inventory = views[1];
    result = logout == NULL ? cg_character_runtime_write(&pending, current_time, out) :
                                cg_character_runtime_logout_write(&pending, logout, current_time, out);
    if (result && (house_pet_count != 0 || entry->house_pets != NULL)) {
        cg_character_bundle *bundle = *out;
        cg_character_rows *rows = NULL;
        cg_character_rows *equipment = NULL;

        if (cg_character_house_pets_write(house_pets, bundle->pets, entry->state.cdkey,
                                          entry->state.integers[49], &rows) &&
            cg_character_house_pet_equipment_write(house_pets, bundle->items, entry->state.cdkey,
                                                   entry->state.integers[49], &equipment)) {
            cg_character_rows_free(bundle->pets);
            cg_character_rows_free(bundle->items);
            bundle->pets = rows;
            bundle->items = equipment;
        } else {
            cg_character_rows_free(rows);
            cg_character_bundle_free(bundle);
            *out = NULL;
            result = 0;
        }
    }

done:
    if (logout != NULL && logout->house_saved_count != NULL) *logout->house_saved_count = result ? captured : 0;
    free(bank_pets);
    free(views[1]);
    free(views[0]);
    return result;
}

int cg_character_pool_write(cg_character_pool *pool, int number, uint32_t current_time,
                            cg_character_bundle **out)
{
    return write_inventory_views(pool, number, NULL, 0, current_time, out);
}

int cg_character_pool_checkpoint_write(cg_character_pool *pool, int number, int house_item_floor,
                                        uint32_t current_time, cg_character_bundle **out)
{
    return write_inventory_views(pool, number, NULL, house_item_floor, current_time, out);
}

int cg_character_pool_logout_write(cg_character_pool *pool, int number,
                                    const cg_character_logout_context *context,
                                    uint32_t current_time, cg_character_bundle **out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    size_t slot;

    if (context == NULL || context->position == NULL || out == NULL || owner == NULL ||
        owner->inventory == NULL || owner->inventory_count > INT_MAX) return 0;
    if (owner->work_82c != 0 && context->party == NULL) return 0;
    for (slot = 0; slot < 5; ++slot) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)slot);

        if (pet != NULL && pet->pet.fields[70] == 3 && context->pets == NULL) return 0;
    }
    if ((owner->state.data_flags & (UINT32_C(1) << 9)) == 0) {
        cg_character_item_drop_context drop;

        for (slot = 0; slot < owner->inventory_count; ++slot) {
            const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)slot);

            if (item != NULL && item->item.fields[52] == 1 && context->drop == NULL) return 0;
        }
        if (context->drop != NULL) {
            drop = *context->drop;
            drop.current_time = current_time;
            for (slot = 0; slot < owner->inventory_count; ++slot) {
                const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, (int)slot);

                if (item != NULL && item->item.fields[52] == 1) {
                    cg_character_pool_drop_item(pool, number, (int)slot, &drop);
                }
            }
        }
    }
    if (owner->work_82c != 0) cg_character_pool_leave_party(pool, number, 1, context->party);
    if (owner->work_5378 >= 0) {
        cg_character_runtime *follower = cg_character_pool_get(pool, owner->work_5378);

        if (follower != NULL && follower->work_5380_number == number) remove_follow(pool, follower);
        owner->work_5378 = -1;
    }
    if (owner->work_5380 != 0) remove_follow(pool, owner);
    for (slot = 0; slot < 5; ++slot) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)slot);

        if (pet != NULL && pet->pet.fields[70] == 3) {
            cg_character_pool_recall_pet(pool, number, (int)slot, context->pets->object_removed,
                                            context->pets->pet_updated, context->pets->notification_context);
        }
    }
    return write_inventory_views(pool, number, context, context->house_item_floor, current_time, out);
}

int cg_character_pool_set_pet_status(cg_character_pool *pool, int number, int pet_slot,
                                        const cg_character_pet_status_values *values)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;

    if (entry == NULL || values == NULL || !entry->pets_loaded) return 0;
    pet = cg_character_pool_pet(pool, number, 0, pet_slot);
    if (pet == NULL) return 0;
    pet->status = *values;
    pet->status_before_injury_valid = 0;
    if (pet->pet.fields[9] > pet->status.values[0]) pet->pet.fields[9] = pet->status.values[0];
    if (pet->pet.fields[10] > pet->status.values[1]) pet->pet.fields[10] = pet->status.values[1];
    pet->status_valid = 1;
    return 1;
}

int cg_character_pool_status_view(cg_character_pool *pool, int number,
                                    const cg_experience_table *experience, int use_custom,
                                    int maximum_level, cg_world_character_status *out)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);

    if (entry == NULL || !entry->status_valid) return 0;
    return cg_character_status_view(&entry->state, &entry->status, experience,
                                    use_custom, maximum_level, out);
}

int cg_character_pool_relocate(cg_character_pool *pool, int number, const int32_t destination[4])
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    const cg_map_object *object;
    int32_t pending[4];

    if (entry == NULL || destination == NULL || pool->objects == NULL || entry->map_object < 0) return 0;
    object = cg_map_objects_get(pool->objects, entry->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != number ||
        object->fields[2] != entry->state.integers[3] || object->fields[5] != entry->state.integers[4] ||
        object->fields[3] != entry->state.integers[5] || object->fields[4] != entry->state.integers[6]) return 0;
    memcpy(pending, destination, sizeof(pending));
    if (!cg_map_objects_move(pool->objects, entry->map_object, (unsigned)pending[0], pending[1], pending[2], pending[3])) return 0;
    memcpy(entry->state.integers + 3, pending, sizeof(pending));
    if (entry->state.integers[0] == 1 && entry->display_pet != -1) {
        entry->pet_frame = -1;
        entry->pet_direction = entry->state.integers[7];
    }
    return 1;
}

int cg_character_pool_unplace(cg_character_pool *pool, int number)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    int result;

    if (entry == NULL || entry->map_object < 0) return 0;
    result = cg_map_objects_remove(pool->objects, entry->map_object);
    entry->map_object = -1;
    return result;
}

int cg_character_pool_release(cg_character_pool *pool, int number)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    size_t i;

    if (entry == NULL) return 0;
    cg_character_pool_unregister_profile(pool, number);
    cg_character_pool_release_stall_position(pool, number);
    if (entry->work_5378 >= 0) {
        cg_character_runtime *follower = cg_character_pool_get(pool, entry->work_5378);

        if (follower != NULL && follower->work_5380_number == number) remove_follow(pool, follower);
        entry->work_5378 = -1;
    }
    if (entry->work_5380 != 0) remove_follow(pool, entry);
    if (entry->storage2_inventory_numbers != NULL) {
        cg_item_pool_clear_inventory(pool->item_access.items, entry->storage2_inventory_numbers, entry->storage2_inventory_count);
    }
    if (pool->item_slots_owned) {
        cg_item_pool_clear_inventory(pool->item_access.items, entry->inventory_numbers, entry->inventory_count);
        cg_item_pool_clear_inventory(pool->item_access.items, entry->bank_inventory_numbers, entry->bank_inventory_count);
    }
    if (entry->pets_loaded) {
        for (i = 0; i < 5; ++i) {
            cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, (int)i);

            if (pet == NULL) continue;
            if (pet->map_object >= 0) cg_character_pool_recall_pet(pool, number, (int)i, NULL, NULL, NULL);
            clear_numbered_pet_equipment(pool, pet);
            release_pet_number(pool, pet->number);
        }
    }
    for (i = 0; i < entry->bank_pet_count; ++i) {
        cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 1, (int)i);

        if (pet == NULL) continue;
        clear_numbered_pet_equipment(pool, pet);
        release_pet_number(pool, pet->number);
    }
    free(entry->bank_pets);
    free(entry->house_pets);
    if (entry->map_object >= 0) cg_character_pool_unplace(pool, number);
    free(entry->skills);
    free(entry->skill_techs);
    free(entry->skill_tech_counts);
    if (pool->item_slots_owned) {
        free(entry->inventory_numbers);
        free(entry->bank_inventory_numbers);
    }
    free(entry->inventory);
    free(entry->bank_inventory);
    free(entry->storage2_inventory_numbers);
    free(entry->storage2_inventory);
    for (int slot = 0; slot < entry->shop_stock_count; ++slot) {
        cg_character_pool_release_item(pool, entry->shop_stock[slot]);
    }
    free(entry->shop_stock);
    memset(entry, 0, sizeof(*entry));
    entry->number = number;
    entry->map_object = -1;
    if (pool->partitioned && (size_t)number >= pool->npc_base) {
        pool->available[pool->npc_base + (pool->npc_head + pool->npc_count) % pool->npc_capacity] = (size_t)number;
        ++pool->npc_count;
    } else {
        pool->available[(pool->head + pool->count) % pool->player_capacity] = (size_t)number;
        ++pool->count;
    }
    return 1;
}

void cg_character_pool_free(cg_character_pool *pool)
{
    size_t i;

    if (pool == NULL) return;
    for (i = 0; i < pool->capacity; ++i) {
        if (pool->entries[i].active) cg_character_pool_release(pool, (int)i);
    }
    for (i = 0; i < pool->pet_capacity; ++i) {
        if (pool->pet_detached[i] != NULL) {
            cg_character_pool_release_stored_pet(pool, (int)(pool->pet_base + i));
        }
    }
    free(pool->entries);
    free(pool->available);
    free(pool->profile_numbers);
    free(pool->pet_available);
    free(pool->other_reserved);
    free(pool->pet_used);
    free(pool->pet_detached);
    for (i = 0; i < pool->pet_capacity; ++i) {
        if (pool->pet_objects[i] != NULL) clear_numbered_pet_equipment(pool, pool->pet_objects[i]);
        free(pool->pet_objects[i]);
    }
    free(pool->pet_objects);
    free(pool->stall_positions);
    free(pool->pet_mail);
    free(pool);
}

const cg_character_runtime *cg_character_pool_find_cdkey(const cg_character_pool *pool,
                                                        const char *cdkey, int except)
{
    size_t i;

    if (pool == NULL || cdkey == NULL) return NULL;
    for (i = 0; i < pool->capacity; ++i) {
        const cg_character_runtime *entry = pool->entries + i;

        if (entry->active && (int)i != except && strcmp(entry->state.cdkey, cdkey) == 0) return entry;
    }
    return NULL;
}

int cg_character_pool_place(cg_character_pool *pool, int number,
                            const cg_character_login_position_context *context, int blocked)
{
    cg_character_runtime *entry = cg_character_pool_get(pool, number);
    cg_character_login_state pending;
    int fields[12] = {0};
    int object;
    int position_result;

    if (entry == NULL || entry->map_object >= 0 || pool->objects == NULL) return 0;
    pending = entry->state;
    cg_character_login_restore_appearance(&pending);
    if (!cg_character_login_resolve_position_result(&pending, context, blocked, &position_result)) return 0;
    cg_character_login_initialize_fame(&pending, context->current_time);
    fields[0] = 1;
    fields[1] = number;
    fields[2] = pending.integers[3];
    fields[3] = pending.integers[5];
    fields[4] = pending.integers[6];
    fields[5] = pending.integers[4];
    object = cg_map_objects_add(pool->objects, fields);
    if (object < 0) return 0;
    entry->state = pending;
    entry->map_object = object;
    entry->login_position_result = position_result;
    return 1;
}

int cg_character_pool_consume_recipe(cg_character_pool *pool, int number, const cg_item_recipe *recipe,
                                    const int materials[], const int slots[], size_t count,
                                    const cg_character_recipe_consumption_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        recipe == NULL || count > 5 || (count != 0 && (materials == NULL || slots == NULL)) ||
        context == NULL || context->recorded == NULL || context->destroyed == NULL || context->updated == NULL) return 0;
    for (i = 0; i < count; ++i) {
        if (slots[i] < 8 || (size_t)slots[i] >= owner->inventory_count) return 0;
    }
    for (i = 0; i < 5; ++i) {
        size_t j;

        for (j = 0; j < count; ++j) {
            cg_character_inventory_entry *item = cg_item_pool_get(pool->item_access.items, materials[j]);
            cg_character_inventory_entry detached;
            int32_t quantity = recipe->fields[9 + i] < 1 ? 1 : recipe->fields[9 + i];
            uint32_t bits;
            int32_t remaining;

            if (item == NULL || item->item.fields[0] != recipe->fields[4 + i]) continue;
            bits = (uint32_t)item->item.fields[9] - (uint32_t)quantity;
            remaining = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
            context->recorded(context->context, owner, &item->item, quantity);
            if (remaining < 1) {
                context->destroyed(context->context, owner, &item->item);
                if (cg_character_pool_detach_inventory(pool, number, slots[j], &detached) != 1 ||
                    !cg_character_pool_release_item(pool, materials[j])) return 0;
            } else item->item.fields[9] = remaining;
            context->updated(context->context, owner, slots[j]);
            break;
        }
    }
    return 1;
}

int cg_character_pool_finish_recipe(cg_character_pool *pool, int number, const cg_item_recipe *recipe,
                                    int product_number, int destination, int extra_number, int extra_slot,
                                    const int materials[], const int slots[], size_t count,
                                    const cg_character_recipe_finish_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_recipe_consumption_context *consumption;
    cg_character_inventory_entry *product;
    cg_character_inventory_entry *extra;
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        recipe == NULL || context == NULL || context->consumption == NULL ||
        count > 5 || (count != 0 && (materials == NULL || slots == NULL))) return 0;
    consumption = context->consumption;
    if (consumption->recorded == NULL || consumption->destroyed == NULL || consumption->updated == NULL) return 0;
    for (i = 0; i < count; ++i) {
        if (slots[i] < 8 || (size_t)slots[i] >= owner->inventory_count) return 0;
    }
    product = cg_item_pool_get(pool->item_access.items, product_number);
    extra = cg_item_pool_get(pool->item_access.items, extra_number);
    if ((product != NULL && (destination < 8 || (size_t)destination >= owner->inventory_count || context->created == NULL)) ||
        (extra != NULL && (extra_slot < 8 || (size_t)extra_slot >= owner->inventory_count || context->extra_audited == NULL))) return 0;
    if (product != NULL) {
        product->item.fields[63] = 1;
        if (extra == NULL) {
            uint32_t bits = (uint32_t)product->item.fields[4] | 8u;

            product->item.fields[4] = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
        }
    }
    if (extra != NULL) {
        int exhausted = extra->item.fields[9] < 2;
        cg_character_inventory_entry detached;

        if (exhausted) {
            if (cg_character_pool_detach_inventory(pool, number, extra_slot, &detached) != 1) return 0;
        } else --extra->item.fields[9];
        consumption->updated(consumption->context, owner, extra_slot);
        consumption->recorded(consumption->context, owner, &extra->item, 1);
        context->extra_audited(context->context, owner, &extra->item);
        if (exhausted && !cg_character_pool_release_item(pool, extra_number)) return 0;
    }
    if (!cg_character_pool_consume_recipe(pool, number, recipe, materials, slots, count, consumption)) return 0;
    product = cg_item_pool_get(pool->item_access.items, product_number);
    if (product != NULL) {
        product->item.fields[64] = 1;
        if (!cg_character_pool_attach_inventory(pool, number, destination, product_number)) return 0;
        consumption->updated(consumption->context, owner, destination);
        context->created(context->context, owner, &product->item);
    }
    return 1;
}

int cg_character_pool_select_recipe_materials(cg_character_pool *pool, int number, int maximum_items,
                                                const int32_t slots[], size_t count,
                                                cg_character_recipe_selection *out)
{
    const cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_recipe_selection pending = {0};
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        maximum_items < 0 || (size_t)maximum_items > owner->inventory_count ||
        count > 6 || (count != 0 && slots == NULL) || out == NULL) return 0;
    pending.extra_number = -1;
    pending.extra_slot = -1;
    for (i = 0; i < count; ++i) {
        uint32_t bits = (uint32_t)owner->inventory_page * 20u + (uint32_t)slots[i];
        int32_t slot = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
        const cg_character_inventory_entry *item;
        int item_number;

        if (slot < 8 || slot >= maximum_items) continue;
        item_number = cg_character_pool_inventory_number(pool, number, 0, slot);
        item = cg_item_pool_get(pool->item_access.items, item_number);
        if (item == NULL) continue;
        if (item->item.fields[63] != 0 && item->item.fields[3] != 38 && item->item.fields[3] != 39) {
            if (pending.count < 5) {
                pending.materials[pending.count] = item_number;
                pending.slots[pending.count++] = slot;
            }
        } else {
            pending.extra_number = item_number;
            pending.extra_slot = slot;
        }
    }
    *out = pending;
    return 1;
}

int cg_character_pool_check_recipe_materials(cg_character_pool *pool, int number, int maximum_items,
                                                const cg_item_recipe *recipe, const cg_item_template_table *templates,
                                                const int32_t slots[], size_t count,
                                                cg_character_recipe_selection *out, int *destination)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_recipe_selection selection;
    const cg_character_item *materials[5];
    int limit;
    int available = -1;
    int result;
    int slot;
    int64_t start;
    size_t i;

    if (owner == NULL || recipe == NULL || templates == NULL || out == NULL || destination == NULL ||
        owner->inventory_page < 0 ||
        !cg_character_pool_select_recipe_materials(pool, number, maximum_items, slots, count, &selection)) return -1;
    limit = owner->state.integers[32] < maximum_items ? owner->state.integers[32] : maximum_items;
    start = (int64_t)owner->inventory_page * 20 + 8;
    if (start < limit) {
        for (slot = (int)start; slot < limit; ++slot) {
            if (inventory_slot_empty(pool, owner, slot)) {
                available = slot;
                break;
            }
        }
    }
    if (available == -1) {
        for (slot = 8; slot < limit; ++slot) {
            if (inventory_slot_empty(pool, owner, slot)) {
                available = slot;
                break;
            }
        }
    }
    for (i = 0; i < selection.count; ++i) {
        const cg_character_inventory_entry *item = cg_item_pool_get(pool->item_access.items, selection.materials[i]);

        materials[i] = item == NULL ? NULL : &item->item;
    }
    result = cg_character_recipe_materials(recipe, templates, materials, selection.slots, selection.count, &available);
    if (result != 1) return result;
    *out = selection;
    *destination = available;
    return 1;
}

int cg_character_pool_use_cooking_equipment(cg_character_pool *pool, int number, int maximum_items,
                                                const cg_character_cooking_equipment_context *context, int *reduced)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int slot;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        maximum_items < 0 || (size_t)maximum_items > owner->inventory_count || context == NULL || reduced == NULL) return 0;
    *reduced = 0;
    for (slot = 0; slot < 8 && slot < maximum_items; ++slot) {
        cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, slot);
        cg_character_inventory_entry detached;
        int item_number;
        uint32_t bits;
        int32_t remaining;

        if (item == NULL || item->item.fields[0] != 0x48c5) continue;
        if (context->audited == NULL || context->exhausted == NULL || context->updated == NULL) return 0;
        item_number = cg_character_pool_inventory_number(pool, number, 0, slot);
        bits = (uint32_t)item->item.fields[65] - 1u;
        remaining = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
        item->item.fields[65] = remaining;
        if (remaining < 1) {
            context->audited(context->context, owner, &item->item);
            context->exhausted(context->context, owner, &item->item);
            if (cg_character_pool_detach_inventory(pool, number, slot, &detached) != 1 ||
                !cg_character_pool_release_item(pool, item_number)) return 0;
        }
        context->updated(context->context, owner, slot);
        *reduced = 1;
        break;
    }
    return 1;
}

int cg_character_pool_prepare_recipe(cg_character_pool *pool, int number, int skill_slot, int recipe_id,
                                        const int32_t slots[], size_t count,
                                        const cg_character_recipe_prepare_context *context,
                                        cg_character_recipe_preparation *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_recipe_preparation pending = {0};
    const cg_item_template *product;
    const cg_character_skill *skill;
    int index;
    int reduced = 0;
    int result;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL || out == NULL ||
        context->recipes == NULL || context->templates == NULL || context->skills == NULL ||
        context->jobs == NULL || context->techs == NULL ||
        (context->recipes->count != 0 && context->recipes->entries == NULL) ||
        (context->templates->count != 0 && context->templates->entries == NULL) ||
        skill_slot < 0 || (size_t)skill_slot >= owner->skill_count || owner->skills == NULL) return -1;
    pending.skill_id = -1;
    pending.level = -1;
    pending.recipe_index = -1;
    pending.destination = -1;
    if (owner->work_698 != 0) goto refused;
    skill = owner->skills + skill_slot;
    pending.skill_id = skill->id;
    if (cg_skill_find_index(context->skills, skill->id) < 0) goto failed;
    pending.level = cg_character_recipe_level(skill->level,
                        cg_skill_job_limit(context->skills, context->jobs, skill->id, owner->state.integers[50]),
                        owner->work_7f0 != 0, context->maximum_level);
    if (!cg_character_recipe_allowed(&owner->state, recipe_id, skill->id, pending.level,
                                        owner->work_7f0 != 0, context->techs)) goto failed;
    index = cg_item_recipes_find_index(context->recipes, recipe_id);
    if (index < 0) goto failed;
    pending.recipe = context->recipes->entries + index;
    pending.recipe_index = index;
    product = cg_item_template_find(context->templates, pending.recipe->fields[1]);
    if (product == NULL) goto failed;
    pending.rank = product->fields[11];
    if (pending.rank > pending.level) goto failed;
    if (skill->id == 215) {
        if (context->cooking == NULL ||
            !cg_character_pool_use_cooking_equipment(pool, number, context->maximum_items, context->cooking, &reduced)) return -1;
    }
    pending.cost = cg_character_recipe_fp_cost(pending.rank, pending.level, skill->cost_adjustment, reduced);
    if (owner->work_7f0 != 0) {
        int32_t rate = 100;
        int32_t previous_deadline = owner->fever_deadline;
        int active;
        uint32_t bits;

        if (context->rebirth == NULL || context->rebirth->level_count > 30) return -1;
        if (owner->work_7fc > 0 && (size_t)owner->work_7fc <= context->rebirth->level_count &&
            !cg_rebirth_value(context->rebirth, (uint32_t)skill->id - 215u < 2u ? 1 : 0,
                                owner->work_7fc, 4, context->random, context->random_context, &rate)) return -1;
        if (previous_deadline != 0 && walk_signed_coordinate(context->current_time) >= previous_deadline &&
            context->fever_updated == NULL) return -1;
        if (!cg_character_login_fever(&owner->state, context->current_time, context->fever_hours,
                                        0, &owner->fever_deadline, &active)) return -1;
        if (previous_deadline != 0 && owner->fever_deadline == 0) context->fever_updated(context->context, owner);
        if (owner->state.integers[257] < 1) goto refused;
        bits = (uint32_t)rate * (uint32_t)pending.cost + 50u;
        pending.cost = (bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits)) / 100;
    }
    if (owner->state.integers[10] < pending.cost) goto refused;
    if (pending.recipe->fields[2] != skill->id) goto failed;
    result = cg_character_pool_check_recipe_materials(pool, number, context->maximum_items,
                    pending.recipe, context->templates, slots, count, &pending.selection, &pending.destination);
    if (result < 0) return result;
    if (result == 0) goto failed;
    if (pending.destination < 0) {
        if (context->no_space == NULL) return -1;
        context->no_space(context->context, owner);
        goto refused;
    }
    if (context->speed_check_enabled) {
        if (context->too_fast == NULL) return -1;
        result = context->too_fast(context->speed_context, owner);
        if (result < 0) return -1;
        if (result == 1) goto refused;
    }
    *out = pending;
    return 1;

refused:
    pending.immediate_rejection = 1;
failed:
    *out = pending;
    return 0;
}

static int select_work_pet(cg_character_pool *pool, int number, int32_t rank, int mode, int gathering,
                            const cg_character_login_calculation_context *context,
                            int level_limit_enabled, int *selected)
{
    static const int32_t levels[15][2] = {
        {0, 0}, {1, 15}, {9, 22}, {16, 29}, {23, 36},
        {30, 43}, {37, 50}, {44, 57}, {51, 64}, {58, 70},
        {65, 78}, {72, 85}, {79, 92}, {86, 99}, {93, 106}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_inventory_entry *crystal;
    int crystal_rank;
    int element;
    int slot;
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL || selected == NULL ||
        context->skills == NULL ||
        (context->skills->count != 0 && context->skills->entries == NULL) ||
        (owner->skill_count != 0 && owner->skills == NULL)) return 0;
    *selected = -1;
    for (i = 0; i < owner->skill_count; ++i) {
        if (owner->skills[i].id == 1009 && cg_skill_find_index(context->skills, owner->skills[i].id) >= 0) break;
    }
    if (i == owner->skill_count) return 1;
    if (!cg_character_pool_riding_level(pool, number, context, &crystal_rank)) return 0;
    if (crystal_rank == -1 || (!gathering && crystal_rank != rank)) return 1;
    crystal = cg_character_pool_inventory_item(pool, number, 0, 7);
    if (crystal == NULL || (uint32_t)crystal->item.fields[0] - 9401u >= 80u) return 1;
    element = (int)(((uint32_t)crystal->item.fields[0] - 9401u) % 40u / 10u);
    for (slot = 0; slot < 5; ++slot) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, slot);
        int32_t level;

        if (pet == NULL || cg_character_pet_riding_tech(&pet->pet) == -1 ||
            pet->pet.fields[70] != 2 || pet->pet.fields[18 + element] < 50) continue;
        level = pet->pet.fields[8];
        if (level_limit_enabled) {
            if (crystal_rank < 1) {
                if (level < 1 || level > 15) continue;
            } else if (crystal_rank < 15) {
                if (level < levels[crystal_rank][0] || level > levels[crystal_rank][1]) continue;
            } else if (level < 100) continue;
        }
        if (!gathering) {
            int32_t cost = mode == 5 ? crystal_rank * 5 : crystal_rank * 2;

            if (mode < 3) cost = mode == 0 ? crystal_rank * 8 : (crystal_rank + 1) / 2;
            if (pet->pet.fields[10] < cost) continue;
        }
        *selected = slot;
        break;
    }
    return 1;
}

int cg_character_pool_work_pet(cg_character_pool *pool, int number, int32_t rank, int mode,
                                    const cg_character_login_calculation_context *context,
                                    int level_limit_enabled, int *selected)
{
    return select_work_pet(pool, number, rank, mode, 0, context, level_limit_enabled, selected);
}

int cg_character_pool_gather_pet(cg_character_pool *pool, int number,
                                    const cg_character_login_calculation_context *context,
                                    int level_limit_enabled, int *selected)
{
    return select_work_pet(pool, number, 0, 0, 1, context, level_limit_enabled, selected);
}

int cg_character_pool_recipe_pet(cg_character_pool *pool, int number, int32_t rank,
                                    const cg_character_login_calculation_context *context,
                                    int level_limit_enabled, int *selected)
{
    return cg_character_pool_work_pet(pool, number, rank, 0, context, level_limit_enabled, selected);
}
static int recipe_rebirth_rate(const cg_character_runtime *owner, int category,
                                const cg_rebirth_table *rebirth, cg_item_template_random random,
                                void *random_context, int32_t *rate)
{
    *rate = 100;
    if (owner->work_7f0 == 0) return 1;
    if (rebirth == NULL || rebirth->level_count > 30) return 0;
    if (owner->work_7fc < 1 || (size_t)owner->work_7fc > rebirth->level_count) return 1;
    return cg_rebirth_value(rebirth, category, owner->work_7fc, 6, random, random_context, rate);
}

int cg_character_pool_recipe_attributes(cg_character_pool *pool, int number, int skill_id,
                                        const cg_rebirth_table *rebirth, cg_item_template_random random,
                                        void *random_context, int32_t attributes[3])
{
    const cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int32_t rate;
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || attributes == NULL ||
        !recipe_rebirth_rate(owner, (uint32_t)skill_id - 215u < 2u ? 1 : 0,
                                rebirth, random, random_context, &rate)) return 0;
    for (i = 0; i < 3; ++i) {
        int32_t value = owner->state.integers[57 + i];

        attributes[i] = owner->work_7f0 == 0 ? value :
                            walk_signed_coordinate((uint32_t)value * (uint32_t)rate + 50u) / 100;
    }
    return 1;
}

int cg_character_pool_recipe_rebirth_product(cg_character_pool *pool, int number, int product_number,
                                                int skill_id, const cg_rebirth_table *rebirth,
                                                cg_item_template_random random, void *random_context)
{
    static const int fields[] = {18, 19, 20, 21, 22, 24, 25, 26, 27, 28, 29};
    const cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *product;
    int32_t rate;
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL) return 0;
    if (owner->work_7f0 == 0) return 1;
    if (!recipe_rebirth_rate(owner, 0, rebirth, random, random_context, &rate)) return 0;
    product = cg_item_pool_get(pool->item_access.items, product_number);
    if (product == NULL) return 1;
    for (i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        int field = fields[i];

        product->item.fields[field] = walk_signed_coordinate((uint32_t)product->item.fields[field] *
                                                                (uint32_t)rate + 50u) / 100;
    }
    product->item.fields[65] = product->item.fields[13];
    if ((uint32_t)skill_id - 215u > 1u) product->item.fields[4] |= 0x40;
    return 1;
}

int cg_character_pool_apply_cooking_equipment(cg_character_pool *pool, int number, int product_number,
                                                int maximum_items,
                                                const cg_character_cooking_equipment_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int slot;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        maximum_items < 0 || (size_t)maximum_items > owner->inventory_count || context == NULL) return 0;
    for (slot = 0; slot < 8 && slot < maximum_items; ++slot) {
        cg_character_inventory_entry *equipment = cg_character_pool_inventory_item(pool, number, 0, slot);
        cg_character_inventory_entry *product;
        cg_character_inventory_entry detached;
        char token[32];
        int value;
        int item_number;

        if (equipment == NULL || equipment->item.fields[0] != 0x48c4) continue;
        if (context->audited == NULL || context->exhausted == NULL || context->updated == NULL) return 0;
        item_number = cg_character_pool_inventory_number(pool, number, 0, slot);
        context->audited(context->context, owner, &equipment->item);
        context->exhausted(context->context, owner, &equipment->item);
        if (cg_character_pool_detach_inventory(pool, number, slot, &detached) != 1 ||
            !cg_character_pool_release_item(pool, item_number)) return 0;
        context->updated(context->context, owner, slot);
        product = cg_item_pool_get(pool->item_access.items, product_number);
        if (product == NULL) break;
        if (memchr(product->item.strings[3], '\0', sizeof(product->item.strings[3])) == NULL) return 0;
        if (sscanf(product->item.strings[3], "%31s", token) == 1 && token[0] == 'F' && token[1] == 'P' &&
            sscanf(token + 2, "%d", &value) == 1) {
            value = walk_signed_coordinate((uint32_t)value + 10u);
            snprintf(product->item.strings[3], sizeof(product->item.strings[3]), "FP%d", value);
        }
        break;
    }
    return 1;
}

static int consume_work_crystal(cg_character_pool *pool, cg_character_runtime *owner,
                                void (*exhausted)(void *, cg_character_runtime *, const cg_character_item *),
                                void (*updated)(void *, cg_character_runtime *, int), void *context)
{
    cg_character_inventory_entry *crystal = cg_character_pool_inventory_item(pool, owner->number, 0, 7);
    cg_character_inventory_entry detached;
    int item_number;

    if (crystal == NULL) return 1;
    if (crystal->item.fields[65] > 1) --crystal->item.fields[65];
    else {
        item_number = cg_character_pool_inventory_number(pool, owner->number, 0, 7);
        exhausted(context, owner, &crystal->item);
        if (cg_character_pool_detach_inventory(pool, owner->number, 7, &detached) != 1 ||
            !cg_character_pool_release_item(pool, item_number)) return 0;
    }
    updated(context, owner, 7);
    return 1;
}

int cg_character_pool_recipe_pet_bonus(cg_character_pool *pool, int number, int product_number, int32_t rank,
                                        int skill_id,
                                        const cg_character_recipe_pet_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *product;
    cg_character_pet_slot *pet;
    cg_character_item missing = {0};
    int selected;
    int assisted;
    int slot;
    int32_t cost;
    int32_t attributes[3];

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        context == NULL || context->calculation == NULL ||
        context->exhausted == NULL || context->inventory_updated == NULL || context->pet_updated == NULL ||
        ((skill_id == 215 || skill_id == 216) && context->random == NULL) ||
        (skill_id == 215 && (context->cooking == NULL || context->maximum_items < 0 ||
                            (size_t)context->maximum_items > owner->inventory_count))) return 0;
    product = cg_item_pool_get(pool->item_access.items, product_number);
    if (!cg_character_pool_recipe_pet(pool, number, rank, context->calculation,
                                        context->level_limit_enabled, &selected)) return 0;
    missing.fields[9] = missing.fields[10] = missing.fields[18] = missing.fields[19] = -1;
    assisted = selected != -1 && owner->work_539c != 0;
    if (!cg_character_pool_recipe_attributes(pool, number, skill_id, context->rebirth,
                                                context->random, context->random_context, attributes)) return 0;
    if (!cg_character_recipe_bonus(product == NULL ? &missing : &product->item, skill_id, attributes, assisted,
                                    context->random, context->random_context)) return 0;
    if (!assisted) goto rebirth;
    pet = cg_character_pool_pet(pool, number, 0, selected);
    if (pet == NULL) return 0;
    if (skill_id == 215 || skill_id == 216) {
        if (context->random(context->random_context, 0, 4) == 0 &&
            !consume_work_crystal(pool, owner, context->exhausted, context->inventory_updated, context->context)) return 0;
    } else {
        if (product != NULL) product->item.fields[77] = pet->pet.fields[69];
        if (!consume_work_crystal(pool, owner, context->exhausted, context->inventory_updated, context->context)) return 0;
    }
    if (product != NULL && product->item.fields[11] >= 0) {
        cost = walk_signed_coordinate((uint32_t)product->item.fields[11] * 8u);
        pet->pet.fields[10] = cost <= pet->pet.fields[10] ?
                                walk_signed_coordinate((uint32_t)pet->pet.fields[10] - (uint32_t)cost) : 0;
        for (slot = 0; slot < 5; ++slot) {
            if (cg_character_pool_pet(pool, pet->owner_number, 0, slot) == pet) {
                context->pet_updated(context->context, owner, slot, 0x20);
                break;
            }
        }
    }
rebirth:
    if (!cg_character_pool_recipe_rebirth_product(pool, number, product_number, skill_id,
                                                    context->rebirth, context->random, context->random_context)) return 0;
    if (skill_id == 215) return cg_character_pool_apply_cooking_equipment(pool, number, product_number,
                                                                            context->maximum_items, context->cooking);
    return 1;
}

static int award_recipe_experience(cg_character_runtime *owner, int skill_slot,
                                    const cg_character_recipe_preparation *preparation,
                                    const cg_character_recipe_production_context *context,
                                    cg_character_recipe_production *out)
{
    cg_character_skill *skill = owner->skills + skill_slot;
    const cg_skill_record *definition;
    int index = cg_skill_find_index(context->skills, skill->id);
    cg_character_recipe_experience_context gain = *context->gain;
    int32_t previous_deadline = owner->fever_deadline;
    int32_t limit;
    size_t first;

    if (index < 0) return 0;
    definition = context->skills->entries + index;
    limit = cg_skill_job_limit(context->skills, context->jobs, skill->id, owner->state.integers[50]);
    for (first = 0; first < owner->skill_count; ++first) {
        if (owner->skills[first].id == skill->id) break;
    }
    if (previous_deadline != 0 && walk_signed_coordinate(context->current_time) >= previous_deadline &&
        context->fever_updated == NULL) return 0;
    if (!cg_character_login_fever(&owner->state, context->current_time, context->fever_hours,
                                    0, &owner->fever_deadline, &gain.fever_active)) return 0;
    if (previous_deadline != 0 && owner->fever_deadline == 0) context->fever_updated(context->fever_context, owner);
    if (first == owner->skill_count ||
        !cg_character_recipe_experience(&owner->state, skill, definition, owner->skills[first].level,
                                            preparation->recipe, preparation->recipe_index, preparation->rank,
                                            limit, &gain, &out->experience_amount)) return 0;
    out->experience_before = skill->experience;
    if (!cg_character_skill_add_experience(&owner->state, skill, context->skills, context->jobs,
                                            context->experience, out->experience_amount, &out->experience_result)) return 0;
    out->experience_after = skill->experience;
    if (out->experience_result.level_changed) {
        context->recalculate(context->context, owner);
        context->owner_updated(context->context, owner, 0x200000);
        context->parameters_updated(context->context, owner);
        context->skill_levels_updated(context->context, owner, skill_slot);
    }
    if (out->experience_result.changed) context->skill_updated(context->context, owner, skill_slot);
    return 1;
}

int cg_character_pool_produce_recipe(cg_character_pool *pool, int number, int skill_slot,
                                        const cg_character_recipe_preparation *preparation,
                                        const cg_character_recipe_production_context *context,
                                        cg_character_recipe_production *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_recipe_production pending = {0};
    int definition_index;
    cg_character_inventory_entry *product;
    const cg_character_inventory_entry *extra;
    int32_t attributes[3];

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        preparation == NULL || preparation->recipe == NULL || context == NULL || out == NULL ||
        context->factory == NULL || context->pet == NULL || context->finish == NULL ||
        context->skills == NULL || context->jobs == NULL || context->experience == NULL || context->gain == NULL ||
        (context->skills->count != 0 && context->skills->entries == NULL) ||
        context->recalculate == NULL || context->owner_updated == NULL || context->parameters_updated == NULL ||
        context->skill_levels_updated == NULL || context->skill_updated == NULL ||
        owner->skills == NULL || skill_slot < 0 || (size_t)skill_slot >= owner->skill_count ||
        owner->skills[skill_slot].id != preparation->skill_id) return -1;
    definition_index = cg_skill_find_index(context->skills, preparation->skill_id);
    if (definition_index < 0) return -1;
    pending.product_number = -1;
    if (!cg_character_pool_recipe_attributes(pool, number, preparation->skill_id, context->pet->rebirth,
                                                context->pet->random, context->pet->random_context, attributes) ||
        !cg_character_recipe_failure(preparation->skill_id, attributes, owner->skills[skill_slot].experience_adjustment,
                                        context->pet->random, context->pet->random_context, &pending.failed)) return -1;
    if (pending.failed) goto complete;
    pending.product_number = cg_item_pool_generate(pool->item_access.items, context->factory,
                                                    preparation->recipe->fields[1], context->current_time);
    product = cg_item_pool_get(pool->item_access.items, pending.product_number);
    extra = cg_item_pool_get(pool->item_access.items, preparation->selection.extra_number);
    if (product != NULL && extra != NULL &&
        cg_character_recipe_apply_material(&product->item, &extra->item, context->material) != CG_MAP_OK) return -1;
    if (!cg_character_pool_recipe_pet_bonus(pool, number, pending.product_number, preparation->rank,
                                                preparation->skill_id, context->pet) ||
        !cg_character_pool_finish_recipe(pool, number, preparation->recipe, pending.product_number,
                                            preparation->destination, preparation->selection.extra_number,
                                            preparation->selection.extra_slot, preparation->selection.materials,
                                            preparation->selection.slots, preparation->selection.count,
                                            context->finish) ||
        !award_recipe_experience(owner, skill_slot, preparation, context, &pending)) return -1;
complete:
    if (!cg_character_recipe_fame(&owner->state, context->skills->entries + definition_index,
                                    preparation->rank, preparation->level, !pending.failed, context->maximum_fame,
                                    &pending.activity, &pending.check_titles)) return -1;
    *out = pending;
    return 1;
}

int cg_character_pool_prepare_recipe_request(cg_character_pool *pool, int number, int skill_slot,
                                                const char *argument,
                                                const cg_character_recipe_prepare_context *context,
                                                cg_character_recipe_preparation *out)
{
    cg_character_recipe_request request;

    if (!cg_character_recipe_parse(argument, &request)) return -1;
    return cg_character_pool_prepare_recipe(pool, number, skill_slot, request.recipe_id,
                                                request.slots, request.count, context, out);
}

int cg_character_pool_complete_recipe(cg_character_pool *pool, int number,
                                        const cg_character_recipe_preparation *preparation,
                                        const cg_character_recipe_production *production,
                                        const cg_character_recipe_completion_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_inventory_entry *product;
    const int32_t *bonuses;
    uint32_t mask;
    int definition_index;
    int injured = 0;
    int32_t image;
    int32_t type;
    char details[2048];
    int written;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        preparation == NULL || production == NULL || (!production->failed && preparation->recipe == NULL) || context == NULL ||
        context->skills == NULL || (context->skills->count != 0 && context->skills->entries == NULL) ||
        context->check_titles == NULL || context->recalculate == NULL || context->parameters_updated == NULL ||
        context->injured == NULL || context->injury_updated == NULL || context->owner_updated == NULL ||
        context->party_updated == NULL || context->bonuses_notified == NULL || context->result == NULL ||
        (preparation->level > 1 && context->random == NULL) ||
        (owner->work_7f0 != 0 && (context->rebirth == NULL || context->rebirth->level_count > 30 ||
                                context->fever_updated == NULL))) return 0;
    definition_index = cg_skill_find_index(context->skills, preparation->skill_id);
    if (production->check_titles) context->check_titles(context->context, owner);
    context->recalculate(context->context, owner);
    owner->state.integers[10] = walk_signed_coordinate((uint32_t)owner->state.integers[10] -
                                                        (uint32_t)preparation->cost);
    if (owner->work_7f0 != 0) {
        int32_t cost = 100;
        int32_t previous_deadline = owner->fever_deadline;
        int active;

        if (owner->work_7fc > 0 && (size_t)owner->work_7fc <= context->rebirth->level_count &&
            !cg_rebirth_value(context->rebirth, (uint32_t)preparation->skill_id - 215u < 2u ? 1 : 0,
                                owner->work_7fc, 2, context->random, context->random_context, &cost)) return 0;
        if (cost >= 0) {
            if (!cg_character_login_fever(&owner->state, context->current_time, context->fever_hours,
                                            0, &owner->fever_deadline, &active)) return 0;
            if (previous_deadline != 0 && owner->fever_deadline == 0) context->fever_updated(context->context, owner);
            if (!cg_character_login_consume_fever(&owner->state, context->current_time, context->fever_hours,
                                                    cost, &owner->fever_deadline, &active)) return 0;
            context->fever_updated(context->context, owner);
        }
    }
    if (preparation->level > 1 && context->random(context->random_context, 1, 100000) <= context->injury_threshold) {
        int32_t maximum = walk_signed_coordinate((uint32_t)preparation->level * 10u);
        int32_t amount;

        if (maximum > 50) maximum = 50;
        amount = context->random(context->random_context, 1, maximum);
        owner->state.integers[38] = walk_signed_coordinate((uint32_t)owner->state.integers[38] + (uint32_t)amount);
        if (owner->state.integers[38] > 100) owner->state.integers[38] = 100;
        context->parameters_updated(context->context, owner);
        context->injured(context->context, owner);
        context->injury_updated(context->context, owner);
        injured = 1;
    }
    bonuses = production->experience_result.bonuses;
    mask = 0x400008u | (bonuses[0] != 0 ? 0x400u : 0) | (bonuses[1] != 0 ? 0x800u : 0) |
                        (bonuses[2] != 0 ? 0x1000u : 0);
    context->owner_updated(context->context, owner, mask);
    if (owner->work_82c != 0) context->party_updated(context->context, owner);
    context->bonuses_notified(context->context, owner, bonuses);
    product = cg_item_pool_get(pool->item_access.items, production->product_number);
    image = product == NULL ? -1 : product->item.fields[1];
    type = definition_index < 0 ? 0 :
                walk_signed_coordinate((uint32_t)context->skills->entries[definition_index].fields[10] + 1u);
    written = snprintf(details, sizeof(details), "%d|%d|%d|0|0|0|%d|%d|%s",
                        (int)production->experience_amount, (int)production->activity,
                        production->failed ? 0 : (int)preparation->recipe->fields[1], injured, (int)image,
                        production->failed || context->materials == NULL ? "" : context->materials);
    if (written < 0 || (size_t)written >= sizeof(details)) return 0;
    return context->result(context->result_context == NULL ? context->context : context->result_context,
                            owner, !production->failed, type, details);
}

typedef struct {
    const cg_character_recipe_consumption_context *base;
    char text[1024];
    size_t length;
    int success;
} recipe_material_binding;

static void recipe_material_recorded(void *context, cg_character_runtime *owner,
                                        const cg_character_item *item, int32_t quantity)
{
    recipe_material_binding *binding = context;
    size_t length;

    if (memchr(item->strings[1], '\0', sizeof(item->strings[1])) == NULL ||
        !cg_world_protocol_recipe_material(item->strings[1], quantity, binding->text + binding->length,
                                            sizeof(binding->text) - binding->length, &length)) binding->success = 0;
    else binding->length += length;
    if (binding->base->recorded != NULL) binding->base->recorded(binding->base->context, owner, item, quantity);
}

static void recipe_material_destroyed(void *context, cg_character_runtime *owner, const cg_character_item *item)
{
    recipe_material_binding *binding = context;

    binding->base->destroyed(binding->base->context, owner, item);
}

static void recipe_material_updated(void *context, cg_character_runtime *owner, int slot)
{
    recipe_material_binding *binding = context;

    binding->base->updated(binding->base->context, owner, slot);
}

int cg_character_pool_use_recipe(cg_character_pool *pool, int number, int skill_slot, const char *argument,
                                    const cg_character_recipe_execution_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_recipe_preparation preparation;
    cg_character_recipe_production production = {0};
    cg_character_recipe_production_context production_context;
    cg_character_recipe_completion_context completion_context;
    cg_character_recipe_finish_context finish_context;
    cg_character_recipe_consumption_context consumption_context;
    recipe_material_binding materials = {0};
    int result;

    if (owner == NULL || context == NULL || context->prepare == NULL || context->production == NULL ||
        context->completion == NULL || context->completion->result == NULL ||
        context->prepare->skills == NULL ||
        (context->prepare->skills->count != 0 && context->prepare->skills->entries == NULL)) return -1;
    production_context = *context->production;
    completion_context = *context->completion;
    completion_context.materials = materials.text;
    production_context.fever_hours = context->prepare->fever_hours;
    production_context.fever_updated = context->prepare->fever_updated;
    production_context.fever_context = context->prepare->context;
    if (production_context.fever_updated == NULL) {
        production_context.fever_updated = context->completion->fever_updated;
        production_context.fever_context = context->completion->context;
    }
    result = cg_character_pool_prepare_recipe_request(pool, number, skill_slot, argument, context->prepare, &preparation);
    if (result < 0) return result;
    if (result == 0 && preparation.immediate_rejection) {
        int index = cg_skill_find_index(context->prepare->skills, preparation.skill_id);
        int32_t type = index < 0 ? 0 :
                        walk_signed_coordinate((uint32_t)context->prepare->skills->entries[index].fields[10] + 1u);

        context->completion->result(context->completion->result_context == NULL ?
                                        context->completion->context : context->completion->result_context,
                                        owner, 0, type, "0|0|0|0|0|0|0|-1|");
        return 0;
    }
    if (result == 0) {
        int index = cg_skill_find_index(context->prepare->skills, preparation.skill_id);
        cg_skill_record missing = {0};
        const cg_skill_record *definition;

        missing.fields[0] = preparation.skill_id;
        missing.fields[16] = -1;
        definition = index < 0 ? &missing : context->prepare->skills->entries + index;
        production.product_number = -1;
        production.failed = 1;
        if (!cg_character_recipe_fame(&owner->state, definition, preparation.rank, preparation.level,
                                        0, context->production->maximum_fame, &production.activity,
                                        &production.check_titles)) return -1;
    } else {
        if (production_context.finish == NULL || production_context.finish->consumption == NULL) return -1;
        materials.base = production_context.finish->consumption;
        materials.success = 1;
        if (materials.base->destroyed == NULL || materials.base->updated == NULL) return -1;
        finish_context = *production_context.finish;
        consumption_context = *materials.base;
        consumption_context.recorded = recipe_material_recorded;
        consumption_context.destroyed = recipe_material_destroyed;
        consumption_context.updated = recipe_material_updated;
        consumption_context.context = &materials;
        finish_context.consumption = &consumption_context;
        production_context.finish = &finish_context;
        if (cg_character_pool_produce_recipe(pool, number, skill_slot, &preparation,
                                                &production_context, &production) != 1 || !materials.success) return -1;
    }
    return cg_character_pool_complete_recipe(pool, number, &preparation, &production, &completion_context) ? 1 : -1;
}

static int apply_item_work_pet(cg_character_pool *pool, cg_character_runtime *owner, int item_number,
                                cg_character_pet_slot *pet, const cg_character_work_pet_context *context)
{
    const cg_character_inventory_entry *item;
    int slot;

    if (context == NULL || context->random == NULL || context->exhausted == NULL ||
        context->inventory_updated == NULL || context->pet_updated == NULL) return 0;
    if (context->random(context->random_context, 0, 9) == 0 &&
        !consume_work_crystal(pool, owner, context->exhausted, context->inventory_updated, context->context)) return 0;
    item = cg_item_pool_get(pool->item_access.items, item_number);
    if (item == NULL) return 1;
    if (item->item.fields[11] >= 0) {
        int32_t cost = walk_signed_coordinate((uint32_t)item->item.fields[11] + 1u) / 2;

        pet->pet.fields[10] = cost <= pet->pet.fields[10] ?
                                walk_signed_coordinate((uint32_t)pet->pet.fields[10] - (uint32_t)cost) : 0;
        for (slot = 0; slot < 5; ++slot) {
            if (cg_character_pool_pet(pool, pet->owner_number, 0, slot) == pet) {
                context->pet_updated(context->context, owner, slot, 0x20);
                break;
            }
        }
    }
    return 1;
}

int cg_character_pool_judge_pet(cg_character_pool *pool, int number, int item_number,
                                const cg_character_work_pet_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_inventory_entry *item;
    cg_character_pet_slot *pet;
    int selected;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        context == NULL || context->random == NULL || context->exhausted == NULL ||
        context->inventory_updated == NULL || context->pet_updated == NULL) return 0;
    item = cg_item_pool_get(pool->item_access.items, item_number);
    if (item == NULL || !cg_character_pool_work_pet(pool, number, item->item.fields[11], 2,
                            context->calculation, context->level_limit_enabled, &selected)) return 0;
    if (selected == -1 || owner->work_539c == 0) return 1;
    pet = cg_character_pool_pet(pool, number, 0, selected);
    if (pet == NULL) return 0;
    return apply_item_work_pet(pool, owner, item_number, pet, context);
}

int cg_character_pool_gather_injury(cg_character_pool *pool, int number, int32_t level,
                                    const cg_character_gather_settlement_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int slot;
    int32_t maximum;
    int32_t amount;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL || context == NULL ||
        context->random == NULL || context->protection_used == NULL || context->protection_broken == NULL ||
        context->inventory_updated == NULL || context->recalculate == NULL || context->owner_updated == NULL ||
        context->parameters_updated == NULL || context->injured == NULL || context->injury_updated == NULL) return 0;
    if (level <= 1 || context->random(context->random_context, 1, 100000) > context->injury_threshold) return 1;
    for (slot = 0; slot < 8; ++slot) {
        cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, slot);
        int broken;

        if (item == NULL || memchr(item->item.strings[5], '\0', sizeof(item->item.strings[5])) == NULL ||
            (strcmp(item->item.strings[5], "ITEM_initSacrifice") != 0 &&
             strcmp(item->item.strings[5], "IiSc") != 0)) continue;
        broken = walk_signed_coordinate((uint32_t)item->item.fields[70] - 1u) < 1;
        context->protection_used(context->context, owner, &item->item, broken);
        if (broken) {
            cg_character_inventory_entry detached;
            int item_number = cg_character_pool_inventory_number(pool, number, 0, slot);

            if (cg_character_pool_detach_inventory(pool, number, slot, &detached) != 1) return 0;
            context->protection_broken(context->context, owner, &detached.item);
            if (!cg_character_pool_release_item(pool, item_number)) return 0;
            context->inventory_updated(context->context, owner, slot);
            context->recalculate(context->context, owner);
            context->owner_updated(context->context, owner, UINT32_MAX);
        } else {
            item->item.fields[70] = walk_signed_coordinate((uint32_t)item->item.fields[70] - 1u);
            context->inventory_updated(context->context, owner, slot);
        }
        return 1;
    }
    maximum = walk_signed_coordinate((uint32_t)level * 5u);
    if (maximum >= 51) maximum = 50;
    amount = context->random(context->random_context, 1, maximum);
    owner->state.integers[38] = walk_signed_coordinate((uint32_t)owner->state.integers[38] + (uint32_t)amount);
    if (owner->state.integers[38] > 100) owner->state.integers[38] = 100;
    context->parameters_updated(context->context, owner);
    context->injured(context->context, owner);
    context->injury_updated(context->context, owner);
    return 1;
}

int cg_character_pool_gather_consume_mp(cg_character_pool *pool, int number, int32_t cost,
                                        const cg_character_gather_settlement_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int slot;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL || context == NULL ||
        context->maximum_items < 0 || (size_t)context->maximum_items > owner->inventory_count ||
        context->restored == NULL || context->inventory_updated == NULL) return 0;
    if (owner->state.integers[10] == cost) {
        for (slot = 8; slot < context->maximum_items; ++slot) {
            cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, slot);
            int32_t previous = owner->state.integers[10];
            int32_t quantity;

            if (item == NULL || item->item.fields[63] == 0 || item->item.fields[45] != 18 ||
                item->item.fields[46] == 0) continue;
            owner->state.integers[10] = walk_signed_coordinate((uint32_t)previous + (uint32_t)item->item.fields[46]);
            if (owner->state.integers[10] > owner->status.values[1]) owner->state.integers[10] = owner->status.values[1];
            context->restored(context->context, owner, &item->item,
                                walk_signed_coordinate((uint32_t)owner->state.integers[10] - (uint32_t)previous));
            quantity = walk_signed_coordinate((uint32_t)item->item.fields[9] - 1u);
            if (quantity < 1) {
                cg_character_inventory_entry detached;
                int item_number = cg_character_pool_inventory_number(pool, number, 0, slot);

                if (cg_character_pool_detach_inventory(pool, number, slot, &detached) != 1 ||
                    !cg_character_pool_release_item(pool, item_number)) return 0;
            } else item->item.fields[9] = quantity;
            context->inventory_updated(context->context, owner, slot);
            break;
        }
    }
    owner->state.integers[10] = walk_signed_coordinate((uint32_t)owner->state.integers[10] - (uint32_t)cost);
    return 1;
}

int cg_character_pool_store_gather_item(cg_character_pool *pool, int number, int item_number, int maximum_items,
                                        void (*updated)(void *, cg_character_runtime *, int), void *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *product;
    cg_character_inventory_entry carried;
    int32_t remaining;
    int slot;
    int destination;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL || updated == NULL ||
        maximum_items < 0 || (size_t)maximum_items > owner->inventory_count) return -1;
    product = cg_item_pool_get(pool->item_access.items, item_number);
    if (product == NULL) return -1;
    carried = *product;
    destination = cg_character_pool_add_inventory(pool, number, maximum_items, &carried);
    if (destination < 0 || destination >= maximum_items) return -1;
    remaining = product->item.fields[9];
    if (product->item.fields[63] != 0) {
        for (slot = 8; slot < maximum_items; ++slot) {
            cg_character_inventory_entry *other;
            int32_t space;

            if (slot == destination) continue;
            other = cg_character_pool_inventory_item(pool, number, 0, slot);
            if (other == NULL || other->item.fields[0] != product->item.fields[0] || other->item.fields[63] == 0) continue;
            space = walk_signed_coordinate((uint32_t)other->item.fields[10] - (uint32_t)other->item.fields[9]);
            if (space <= 0) continue;
            if (remaining <= space) {
                cg_character_inventory_entry detached;

                other->item.fields[9] = walk_signed_coordinate((uint32_t)other->item.fields[9] + (uint32_t)remaining);
                updated(context, owner, slot);
                if (cg_character_pool_detach_inventory(pool, number, destination, &detached) != 1 ||
                    !cg_character_pool_release_item(pool, item_number)) return -1;
                return destination;
            }
            other->item.fields[9] = other->item.fields[10];
            remaining = walk_signed_coordinate((uint32_t)remaining - (uint32_t)space);
            updated(context, owner, slot);
        }
    }
    product->item.fields[9] = remaining;
    updated(context, owner, destination);
    return destination;
}

int cg_character_pool_apply_gather_pet(cg_character_pool *pool, int number, int item_number, int selected,
                                        const cg_character_work_pet_context *context, int *assisted)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_inventory_entry *item;
    cg_character_pet_slot *pet;
    int crystal_rank;
    int32_t rank;
    int32_t cost;
    int slot;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL || assisted == NULL ||
        context->random == NULL || context->exhausted == NULL || context->inventory_updated == NULL ||
        context->pet_updated == NULL || selected < -1 || selected >= 5) return 0;
    *assisted = 0;
    item = cg_item_pool_get(pool->item_access.items, item_number);
    if (item == NULL) return 0;
    if (selected == -1 || item->item.fields[11] <= 0) return 1;
    pet = cg_character_pool_pet(pool, number, 0, selected);
    if (pet == NULL || !cg_character_pool_riding_level(pool, number, context->calculation, &crystal_rank)) return 0;
    rank = item->item.fields[11];
    if (crystal_rank == -1) return 1;
    if (rank != crystal_rank) {
        if (rank != crystal_rank - 1 && rank != crystal_rank + 1) return 1;
        if (context->random(context->random_context, 1, 2) >= 2) return 1;
    }
    cost = walk_signed_coordinate((uint32_t)rank * 2u);
    if (pet->pet.fields[10] < cost) return 1;
    pet->pet.fields[10] = walk_signed_coordinate((uint32_t)pet->pet.fields[10] - (uint32_t)cost);
    for (slot = 0; slot < 5; ++slot) {
        if (cg_character_pool_pet(pool, pet->owner_number, 0, slot) == pet) {
            context->pet_updated(context->context, owner, slot, 0x20);
            if (context->random(context->random_context, 1, 20) < 2 &&
                !consume_work_crystal(pool, owner, context->exhausted, context->inventory_updated, context->context)) return 0;
            *assisted = 1;
            break;
        }
    }
    return 1;
}

int cg_character_pool_select_gather_item(cg_character_pool *pool, int number, int skill_id,
                                            int level, int kind, int32_t reduction, int pet_assisted,
                                            const cg_character_gather_selection_context *context, int *item_id)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_tech_area_matches matches;
    int ids[160];
    int32_t boundaries[160];
    size_t count = 0;
    size_t i;
    int32_t total = 0;
    int32_t base;
    int32_t threshold;
    int32_t roll;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL || item_id == NULL ||
        context->areas == NULL || context->templates == NULL || context->random == NULL ||
        context->maximum_items < 0 || (size_t)context->maximum_items > owner->inventory_count ||
        (context->areas->count != 0 && context->areas->entries == NULL) ||
        (context->templates->count != 0 && context->templates->entries == NULL)) return -1;
    *item_id = -1;
    cg_tech_area_query(context->areas, skill_id, owner->state.integers[3], owner->state.integers[4],
                        owner->state.integers[5], owner->state.integers[6], &matches);
    if (matches.count == 0 || matches.preferred_index < 0) return 0;
    base = context->areas->entries[matches.preferred_index].fields[11];
    for (i = 0; i < matches.count; ++i) {
        const cg_tech_area *area = &context->areas->entries[matches.indices[i]];
        int j;

        if (area->fields[32] > 0) {
            int slot;

            for (slot = 0; slot < context->maximum_items; ++slot) {
                const cg_character_inventory_entry *entry = cg_character_pool_inventory_item(pool, number, 0, slot);

                if (entry != NULL && entry->item.fields[0] == area->fields[32]) break;
            }
            if (slot == context->maximum_items) continue;
        }
        for (j = 0; j < 10; ++j) {
            const cg_item_template *item = cg_item_template_find(context->templates, area->fields[12 + j]);

            if (item == NULL || item->fields[11] <= 0 || item->fields[11] > level) continue;
            total = walk_signed_coordinate((uint32_t)total + (uint32_t)area->fields[22 + j]);
            ids[count] = area->fields[12 + j];
            boundaries[count++] = total;
            /* The native limit ends this area's list, then continues with the next area. */
            if (count >= 32) break;
        }
    }
    if (count == 0) return 0;
    if (base < 0) base = 0;
    total = walk_signed_coordinate((uint32_t)total + (uint32_t)base);
    if (!cg_character_gather_failure(&owner->state, kind, total, base, reduction, pet_assisted, &threshold)) return -1;
    roll = context->random(context->random_context, 1, walk_signed_coordinate((uint32_t)total - 1u));
    if (roll <= threshold) return 2;
    roll = walk_signed_coordinate((uint32_t)roll - (uint32_t)threshold);
    for (i = 0; i < count; ++i) {
        if (boundaries[i] > roll) {
            *item_id = ids[i];
            return 1;
        }
    }
    return 2;
}

static int prepare_item_work(cg_character_pool *pool, int number, int skill_slot, int tech_slot,
                                int32_t target, int repairing, const cg_character_item_work_prepare_context *context,
                                cg_character_item_work_preparation *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_skill *skill;
    const cg_character_inventory_entry *item;
    cg_character_judge_preparation pending = {0};
    int result;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL ||
        context == NULL || out == NULL || context->skills == NULL || context->jobs == NULL ||
        (context->skills->count != 0 && context->skills->entries == NULL) ||
        (context->jobs->count != 0 && context->jobs->entries == NULL) || owner->skills == NULL ||
        skill_slot < 0 || (size_t)skill_slot >= owner->skill_count) return -1;
    pending.item_number = -1;
    pending.slot = -1;
    pending.level = -1;
    skill = owner->skills + skill_slot;
    pending.skill_id = skill->id;
    pending.definition_index = cg_skill_find_index(context->skills, skill->id);
    if (pending.definition_index < 0) {
        pending.reason = CG_CHARACTER_JUDGE_INVALID_SKILL;
        goto rejected;
    }
    if (owner->work_698 != 0 || skill->level == -1) {
        pending.reason = CG_CHARACTER_JUDGE_UNAVAILABLE;
        goto rejected;
    }
    pending.level = cg_character_recipe_level(skill->level,
                        cg_skill_job_limit(context->skills, context->jobs, skill->id, owner->state.integers[50]),
                        owner->work_7f0 != 0, context->maximum_level);
    pending.slot = walk_signed_coordinate((uint32_t)target + (uint32_t)owner->inventory_page * 20u);
    pending.item_number = cg_character_pool_inventory_number(pool, number, 0, pending.slot);
    item = cg_item_pool_get(pool->item_access.items, pending.item_number);
    if (item == NULL) {
        pending.reason = CG_CHARACTER_JUDGE_NO_ITEM;
        goto rejected;
    }
    if (repairing) {
        const cg_tech_record *tech;
        int index;
        int kind;
        int category;
        int type = item->item.fields[3];

        if (context->techs == NULL || (context->techs->count != 0 && context->techs->entries == NULL) ||
            owner->skill_techs == NULL || owner->skill_tech_counts == NULL) return -1;
        if (tech_slot < 0 || (size_t)tech_slot >= owner->tech_limit ||
            (size_t)tech_slot >= owner->skill_tech_counts[skill_slot]) {
            pending.reason = CG_CHARACTER_JUDGE_UNAVAILABLE;
            goto rejected;
        }
        index = cg_tech_find_index(context->techs,
                                    owner->skill_techs[(size_t)skill_slot * owner->tech_limit + (size_t)tech_slot]);
        if (index < 0) {
            pending.reason = CG_CHARACTER_JUDGE_UNAVAILABLE;
            goto rejected;
        }
        tech = context->techs->entries + index;
        if (item->item.fields[63] == 0) {
            pending.reason = CG_CHARACTER_ITEM_WORK_UNIDENTIFIED;
            goto message;
        }
        category = cg_character_item_category(type, -1);
        if (category == 5 || category == -1) {
            pending.reason = CG_CHARACTER_ITEM_WORK_UNREPAIRABLE;
            goto message;
        }
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
        kind = atoi((const char *)tech->text[2]);
        if (kind == 0 && (uint32_t)type >= 7u) {
            pending.reason = CG_CHARACTER_ITEM_WORK_WRONG_TYPE;
            goto message;
        }
        if (kind == 1 && (uint32_t)type - 7u >= 8u) {
            const cg_character_inventory_entry *other = cg_item_pool_get(pool->item_access.items, type);

            /* Native armor validation treats the type as an item runtime number. */
            category = other == NULL ? -1 : cg_character_item_category(other->item.fields[3], -1);
            if ((uint32_t)category >= 5u) {
                pending.reason = CG_CHARACTER_ITEM_WORK_WRONG_TYPE;
                goto message;
            }
        }
        pending.maximum_durability = item->item.fields[13];
        pending.current_durability = item->item.fields[65];
        if (pending.maximum_durability == pending.current_durability) {
            pending.reason = CG_CHARACTER_ITEM_WORK_FULL_DURABILITY;
            goto message;
        }
    } else if (item->item.fields[63] != 0) {
        pending.reason = CG_CHARACTER_JUDGE_IDENTIFIED;
        goto message;
    }
    pending.rank = item->item.fields[11];
    pending.cost = cg_character_item_judge_cost(pending.rank, skill->cost_adjustment);
    if (owner->work_7f0 != 0) {
        int32_t rate = 100;
        int32_t previous_deadline = owner->fever_deadline;
        int active;

        if (context->rebirth == NULL || context->rebirth->level_count > 30) return -1;
        if (owner->work_7fc > 0 && (size_t)owner->work_7fc <= context->rebirth->level_count &&
            !cg_rebirth_value(context->rebirth, 2, owner->work_7fc, 4,
                                context->random, context->random_context, &rate)) return -1;
        pending.cost = walk_signed_coordinate((uint32_t)rate * (uint32_t)pending.cost + 50u) / 100;
        if (previous_deadline != 0 && walk_signed_coordinate(context->current_time) >= previous_deadline &&
            context->fever_updated == NULL) return -1;
        if (!cg_character_login_fever(&owner->state, context->current_time, context->fever_hours,
                                        0, &owner->fever_deadline, &active)) return -1;
        if (previous_deadline != 0 && owner->fever_deadline == 0) context->fever_updated(context->context, owner);
        if (owner->state.integers[257] < 1) {
            pending.reason = CG_CHARACTER_JUDGE_NO_FEVER;
            goto message;
        }
    }
    if (owner->state.integers[10] < pending.cost) {
        pending.reason = CG_CHARACTER_JUDGE_NO_MP;
        goto message;
    }
    if (context->speed_check_enabled) {
        if (context->too_fast == NULL) return -1;
        result = context->too_fast(context->speed_context, owner);
        if (result < 0) return -1;
        if (result == 1) {
            pending.reason = CG_CHARACTER_JUDGE_TOO_FAST;
            goto rejected;
        }
    }
    *out = pending;
    return 1;

message:
    if (context->rejected == NULL) return -1;
    context->rejected(context->context, owner, pending.reason);
rejected:
    *out = pending;
    return 0;
}

int cg_character_pool_prepare_judge(cg_character_pool *pool, int number, int skill_slot, int32_t target,
                                    const cg_character_judge_prepare_context *context,
                                    cg_character_judge_preparation *out)
{
    return prepare_item_work(pool, number, skill_slot, -1, target, 0, context, out);
}

int cg_character_pool_prepare_repair(cg_character_pool *pool, int number, int skill_slot, int tech_slot,
                                        int32_t target, const cg_character_item_work_prepare_context *context,
                                        cg_character_item_work_preparation *out)
{
    return prepare_item_work(pool, number, skill_slot, tech_slot, target, 1, context, out);
}

static int award_judge_experience(cg_character_runtime *owner, int skill_slot,
                                    const cg_character_judge_preparation *preparation,
                                    const cg_character_judge_execution_context *context,
                                    int32_t *amount, cg_character_skill_experience_result *out)
{
    const cg_character_judge_prepare_context *prepare = context->prepare;
    const cg_skill_record *definition = prepare->skills->entries + preparation->definition_index;
    cg_character_recipe_experience_context gain = *context->gain;
    cg_character_skill *skill = owner->skills + skill_slot;
    const cg_item_recipe *recipe = NULL;
    int32_t rank = preparation->rank;
    int32_t before;
    int32_t previous_deadline = owner->fever_deadline;
    int32_t limit;
    size_t first;

    if (definition->fields[10] == 0) {
        const cg_item_template *product;

        if (context->recipes == NULL || context->templates == NULL || preparation->rank < 0 ||
            (size_t)preparation->rank >= context->recipes->count || context->recipes->entries == NULL ||
            (context->templates->count != 0 && context->templates->entries == NULL)) return 0;
        recipe = context->recipes->entries + preparation->rank;
        product = cg_item_template_find(context->templates, recipe->fields[1]);
        rank = product == NULL ? -1 : product->fields[11];
    }
    for (first = 0; first < owner->skill_count; ++first) {
        if (owner->skills[first].id == skill->id) break;
    }
    if (first == owner->skill_count) return 0;
    if (previous_deadline != 0 && walk_signed_coordinate(prepare->current_time) >= previous_deadline &&
        prepare->fever_updated == NULL) return 0;
    if (!cg_character_login_fever(&owner->state, prepare->current_time, prepare->fever_hours,
                                    0, &owner->fever_deadline, &gain.fever_active)) return 0;
    if (previous_deadline != 0 && owner->fever_deadline == 0) prepare->fever_updated(prepare->context, owner);
    limit = cg_skill_job_limit(prepare->skills, prepare->jobs, skill->id, owner->state.integers[50]);
    if (!cg_character_recipe_experience(&owner->state, skill, definition, owner->skills[first].level,
                                            recipe, preparation->rank, rank, limit, &gain, amount)) return 0;
    before = skill->experience;
    if (!cg_character_skill_add_experience(&owner->state, skill, prepare->skills, prepare->jobs,
                                            context->experience, *amount, out)) return 0;
    if (out->level_changed) {
        context->recalculate(context->context, owner);
        context->owner_updated(context->context, owner, 0x200000);
        context->parameters_updated(context->context, owner);
        context->skill_levels_updated(context->context, owner, skill_slot);
    }
    if (out->changed) context->skill_updated(context->context, owner, skill_slot);
    context->skill_audited(context->context, owner, skill->id, before, skill->experience, *amount);
    return 1;
}

int cg_character_pool_use_gather(cg_character_pool *pool, int number, int skill_slot, int kind,
                                const cg_character_gather_execution_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_item_work_execution_context *work;
    const cg_character_item_work_prepare_context *prepare;
    const cg_character_gather_selection_context *selection;
    const cg_character_work_pet_context *pet_context;
    const cg_skill_record *definition;
    cg_character_item_work_preparation preparation = {0};
    cg_character_skill_experience_result experience = {0};
    cg_character_inventory_entry *product;
    cg_character_gather_selection_context selection_context;
    int item_id = -1;
    int item_number;
    int selected = -1;
    int assisted = 0;
    int success = 0;
    int slot;
    int limit;
    int result;
    int check_titles;
    int32_t type = 0;
    int32_t amount = 0;
    int32_t activity = 0;
    int32_t image = -1;
    uint32_t mask;
    char name[128] = {0};
    char details[256];
    int written;
    void *result_context;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL || context == NULL ||
        context->work == NULL || context->selection == NULL || context->factory == NULL ||
        context->settlement == NULL || context->created == NULL) return -1;
    work = context->work;
    prepare = work->prepare;
    selection = context->selection;
    pet_context = work->pet;
    if (prepare == NULL || prepare->skills == NULL || prepare->jobs == NULL || prepare->random == NULL ||
        work->experience == NULL || work->gain == NULL || pet_context == NULL || work->result == NULL ||
        work->check_titles == NULL || work->recalculate == NULL || work->inventory_updated == NULL ||
        work->owner_updated == NULL || work->parameters_updated == NULL || work->skill_levels_updated == NULL ||
        work->skill_updated == NULL || work->skill_audited == NULL || work->party_updated == NULL ||
        work->bonuses_notified == NULL || owner->skills == NULL || skill_slot < 0 ||
        (size_t)skill_slot >= owner->skill_count || owner->inventory_page < 0 ||
        selection->maximum_items < 0 || (size_t)selection->maximum_items > owner->inventory_count ||
        (prepare->skills->count != 0 && prepare->skills->entries == NULL) ||
        (prepare->jobs->count != 0 && prepare->jobs->entries == NULL) ||
        (context->speed_check_enabled && context->too_fast == NULL)) return -1;
    result_context = work->result_context == NULL ? work->context : work->result_context;
    preparation.skill_id = owner->skills[skill_slot].id;
    preparation.definition_index = cg_skill_find_index(prepare->skills, preparation.skill_id);
    if (preparation.definition_index < 0) goto rejected;
    definition = prepare->skills->entries + preparation.definition_index;
    type = walk_signed_coordinate((uint32_t)definition->fields[10] + 1u);
    if (owner->work_698 != 0 || owner->skills[skill_slot].level == -1) goto rejected;
    preparation.level = cg_character_recipe_level(owner->skills[skill_slot].level,
                            cg_skill_job_limit(prepare->skills, prepare->jobs, preparation.skill_id, owner->state.integers[50]),
                            owner->work_7f0 != 0, prepare->maximum_level);
    limit = owner->state.integers[32] < selection->maximum_items ? owner->state.integers[32] : selection->maximum_items;
    for (slot = 8; slot < limit && !inventory_slot_empty(pool, owner, slot); ++slot) {}
    if (slot >= limit) {
        if (prepare->rejected != NULL) prepare->rejected(prepare->context, owner, CG_CHARACTER_GATHER_NO_SPACE);
        goto rejected;
    }
    preparation.cost = cg_character_gather_cost(owner->skills[skill_slot].cost_adjustment);
    if (owner->work_7f0 != 0) {
        int32_t rate = 100;
        int32_t previous_deadline = owner->fever_deadline;
        int active;

        if (prepare->rebirth == NULL || prepare->rebirth->level_count > 30) return -1;
        if (owner->work_7fc > 0 && (size_t)owner->work_7fc <= prepare->rebirth->level_count &&
            !cg_rebirth_value(prepare->rebirth, 3, owner->work_7fc, 4,
                                prepare->random, prepare->random_context, &rate)) return -1;
        preparation.cost = walk_signed_coordinate((uint32_t)preparation.cost * (uint32_t)rate + 50u) / 100;
        if (previous_deadline != 0 && walk_signed_coordinate(prepare->current_time) >= previous_deadline &&
            prepare->fever_updated == NULL) return -1;
        if (!cg_character_login_fever(&owner->state, prepare->current_time, prepare->fever_hours,
                                        0, &owner->fever_deadline, &active)) return -1;
        if (previous_deadline != 0 && owner->fever_deadline == 0) prepare->fever_updated(prepare->context, owner);
        if (owner->state.integers[257] < 1) {
            if (prepare->rejected != NULL) prepare->rejected(prepare->context, owner, CG_CHARACTER_JUDGE_NO_FEVER);
            goto rejected;
        }
    }
    if (owner->state.integers[10] < preparation.cost) {
        if (prepare->rejected != NULL) prepare->rejected(prepare->context, owner, CG_CHARACTER_JUDGE_NO_MP);
        goto rejected;
    }
    if (!cg_character_pool_gather_pet(pool, number, pet_context->calculation,
                                        pet_context->level_limit_enabled, &selected)) return -1;
    selection_context = *selection;
    selection_context.random = prepare->random;
    selection_context.random_context = prepare->random_context;
    result = cg_character_pool_select_gather_item(pool, number, preparation.skill_id, preparation.level,
                kind, owner->skills[skill_slot].experience_adjustment, selected != -1, &selection_context, &item_id);
    if (result < 0) return -1;
    if (result == 0) goto rejected;
    if (result == 1) {
        const cg_item_template *item = cg_item_template_find(selection->templates, item_id);
        cg_character_item missing = {0};
        size_t length;
        const char *display_name;

        if (item == NULL) return -1;
        preparation.rank = item->fields[11];
        item_number = cg_item_pool_generate(pool->item_access.items, context->factory, item_id, prepare->current_time);
        product = cg_item_pool_get(pool->item_access.items, item_number);
        if (product != NULL &&
            !cg_character_pool_apply_gather_pet(pool, number, item_number, selected, pet_context, &assisted)) return -1;
        missing.fields[9] = -1;
        missing.fields[10] = -1;
        if (!cg_character_gather_quantity(product == NULL ? &missing : &product->item, &owner->state,
                                            prepare->random, prepare->random_context)) return -1;
        if (product == NULL) goto rejected;
        context->created(context->context, owner, item_id);
        if (context->speed_check_enabled && context->too_fast(context->speed_context, owner)) goto rejected;
        if (!award_judge_experience(owner, skill_slot, &preparation, work, &amount, &experience)) return -1;
        display_name = product->item.strings[product->item.fields[63] != 0 ? 1 : 0];
        if (memchr(display_name, '\0', 32) == NULL ||
            !cg_world_protocol_recipe_material(display_name, 0, name, sizeof(name), &length) || length == 0) return -1;
        name[length - 1] = '\0';
        image = product->item.fields[1];
        if (cg_character_pool_store_gather_item(pool, number, item_number, selection->maximum_items,
                                                work->inventory_updated, work->context) < 0) return -1;
        success = 1;
    }
    if (!cg_character_pool_gather_injury(pool, number, preparation.level, context->settlement) ||
        !cg_character_gather_fame(&owner->state, definition, success, work->maximum_fame, &activity, &check_titles)) return -1;
    if (check_titles) work->check_titles(work->context, owner);
    if (!cg_character_pool_gather_consume_mp(pool, number, preparation.cost, context->settlement)) return -1;
    if (owner->work_7f0 != 0) {
        int32_t cost = 100;
        int32_t previous_deadline = owner->fever_deadline;
        int active;

        if (prepare->rebirth == NULL || prepare->rebirth->level_count > 30 || prepare->fever_updated == NULL) return -1;
        if (owner->work_7fc > 0 && (size_t)owner->work_7fc <= prepare->rebirth->level_count &&
            !cg_rebirth_value(prepare->rebirth, 3, owner->work_7fc, 2,
                                prepare->random, prepare->random_context, &cost)) return -1;
        if (cost >= 0) {
            if (!cg_character_login_fever(&owner->state, prepare->current_time, prepare->fever_hours,
                                            0, &owner->fever_deadline, &active)) return -1;
            if (previous_deadline != 0 && owner->fever_deadline == 0) prepare->fever_updated(prepare->context, owner);
            if (!cg_character_login_consume_fever(&owner->state, prepare->current_time, prepare->fever_hours,
                                                    cost, &owner->fever_deadline, &active)) return -1;
            prepare->fever_updated(prepare->context, owner);
        }
    }
    mask = 8u | (experience.bonuses[0] != 0 ? 0x400u : 0) | (experience.bonuses[1] != 0 ? 0x800u : 0) |
                (experience.bonuses[2] != 0 ? 0x1000u : 0);
    work->owner_updated(work->context, owner, mask);
    if (owner->work_82c != 0) work->party_updated(work->context, owner);
    work->bonuses_notified(work->context, owner, experience.bonuses);
    written = snprintf(details, sizeof(details), "%d|%d|%d|0|0|0|%d|%s|%d", (int)amount, (int)activity,
                        experience.level_changed, (int)image, name, assisted);
    if (written < 0 || (size_t)written >= sizeof(details)) return -1;
    return work->result(result_context, owner, success, type, details) ? 1 : -1;

rejected:
    return work->result(result_context, owner, 0, type, "0|0|0|0|0|0|-1|0") ? 0 : -1;
}

static int consume_item_work_fever(cg_character_runtime *owner, const cg_character_item_work_prepare_context *prepare)
{
    if (owner->work_7f0 != 0) {
        int32_t cost = 100;
        int32_t previous_deadline = owner->fever_deadline;
        int active;

        if (prepare->rebirth == NULL || prepare->rebirth->level_count > 30 || prepare->fever_updated == NULL) return 0;
        if (owner->work_7fc > 0 && (size_t)owner->work_7fc <= prepare->rebirth->level_count &&
            !cg_rebirth_value(prepare->rebirth, 2, owner->work_7fc, 2,
                                prepare->random, prepare->random_context, &cost)) return 0;
        if (cost >= 0) {
            if (!cg_character_login_fever(&owner->state, prepare->current_time, prepare->fever_hours,
                                            0, &owner->fever_deadline, &active)) return 0;
            if (previous_deadline != 0 && owner->fever_deadline == 0) prepare->fever_updated(prepare->context, owner);
            if (!cg_character_login_consume_fever(&owner->state, prepare->current_time, prepare->fever_hours,
                                                    cost, &owner->fever_deadline, &active)) return 0;
            prepare->fever_updated(prepare->context, owner);
        }
    }
    return 1;
}

static int use_item_work(cg_character_pool *pool, int number, int skill_slot, int tech_slot,
                            int32_t target, int repairing, const cg_character_item_work_execution_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_judge_preparation preparation;
    cg_character_skill_experience_result experience = {0};
    const cg_character_judge_prepare_context *prepare;
    const cg_skill_record *definition;
    cg_character_inventory_entry *item;
    cg_character_pet_slot *repair_pet = NULL;
    int assisted = 0;
    void *result_context;
    int32_t amount = 0;
    int32_t activity;
    int32_t threshold;
    int32_t type;
    uint32_t mask;
    int check_titles;
    int success;
    int injured = 0;
    int result;
    char details[128];
    int written;

    if (owner == NULL || context == NULL || context->prepare == NULL || context->experience == NULL ||
        context->gain == NULL || context->pet == NULL || context->result == NULL ||
        context->check_titles == NULL || context->recalculate == NULL || context->inventory_updated == NULL ||
        context->owner_updated == NULL || context->parameters_updated == NULL || context->skill_levels_updated == NULL ||
        context->skill_updated == NULL || context->skill_audited == NULL || context->injured == NULL ||
        context->injury_updated == NULL || context->party_updated == NULL || context->bonuses_notified == NULL ||
        context->prepare->random == NULL) return -1;
    prepare = context->prepare;
    result_context = context->result_context == NULL ? context->context : context->result_context;
    result = prepare_item_work(pool, number, skill_slot, tech_slot, target, repairing, prepare, &preparation);
    if (result < 0) return -1;
    if (preparation.definition_index < 0) return 0;
    definition = prepare->skills->entries + preparation.definition_index;
    type = walk_signed_coordinate((uint32_t)definition->fields[10] + 1u);
    if (result == 0) {
        context->result(result_context, owner, 0, type, "0|0|0|0|0|0|0");
        return 0;
    }
    item = cg_item_pool_get(pool->item_access.items, preparation.item_number);
    if (item == NULL) return -1;
    if (repairing) {
        int32_t chance = -1;
        int selected = -1;

        if (!prepare->enforce_level || preparation.rank <= preparation.level) {
            if (!cg_character_item_repair_chance(&owner->state, &item->item, preparation.level,
                                                    owner->skills[skill_slot].experience_adjustment, &chance) ||
                !cg_character_pool_work_pet(pool, number, preparation.rank, 2, context->pet->calculation,
                                                context->pet->level_limit_enabled, &selected)) return -1;
            if (selected != -1) repair_pet = cg_character_pool_pet(pool, number, 0, selected);
            assisted = repair_pet != NULL && owner->work_539c != 0;
            if (assisted) chance = walk_signed_coordinate((uint32_t)chance + 1000u);
            if (chance < 0) chance = 0;
        }
        success = prepare->random(prepare->random_context, 1, 10000) < chance;
    } else if (!cg_character_item_judge_roll(&owner->state, &item->item, preparation.level,
                                                owner->skills[skill_slot].experience_adjustment, prepare->enforce_level,
                                                prepare->random, prepare->random_context, &success)) return -1;
    if (!cg_character_item_work_fame(&owner->state, definition, success, context->maximum_fame,
                                        &activity, &check_titles)) return -1;
    if (check_titles) context->check_titles(context->context, owner);
    context->recalculate(context->context, owner);
    if (success) {
        if (repairing) {
            cg_character_item repaired = {0};

            assisted = repair_pet != NULL && owner->work_539c != 0;
            if (assisted && !apply_item_work_pet(pool, owner, preparation.item_number, repair_pet, context->pet)) return -1;
            repaired.fields[13] = preparation.maximum_durability;
            repaired.fields[65] = preparation.current_durability;
            if (!cg_character_item_repair(&repaired, assisted)) return -1;
            item = cg_item_pool_get(pool->item_access.items, preparation.item_number);
            if (item != NULL) {
                item->item.fields[13] = repaired.fields[13];
                item->item.fields[65] = repaired.fields[65];
            }
        } else {
            item = cg_item_pool_get(pool->item_access.items, preparation.item_number);
            if (item != NULL) item->item.fields[63] = 1;
        }
        context->inventory_updated(context->context, owner, preparation.slot);
        item = cg_item_pool_get(pool->item_access.items, preparation.item_number);
        if (!repairing && (item == NULL || item->item.fields[16] != 0)) {
            context->owner_updated(context->context, owner, 0x7ff1c1e);
            context->parameters_updated(context->context, owner);
        }
        if (!award_judge_experience(owner, skill_slot, &preparation, context, &amount, &experience)) return -1;
    }
    owner->state.integers[10] = walk_signed_coordinate((uint32_t)owner->state.integers[10] - (uint32_t)preparation.cost);
    if (!consume_item_work_fever(owner, prepare)) return -1;
    threshold = repairing ? preparation.level / 2 : walk_signed_coordinate((uint32_t)preparation.level * 3u + 2u);
    if (!repairing && (uint32_t)preparation.level * 3u + 3u > 2u) threshold = 0;
    if (prepare->random(prepare->random_context, 1, 100) < threshold) {
        owner->state.integers[38] = walk_signed_coordinate((uint32_t)owner->state.integers[38] + (success ? 1u : 5u));
        if (owner->state.integers[38] > 100) owner->state.integers[38] = 100;
        context->parameters_updated(context->context, owner);
        context->injured(context->context, owner);
        context->injury_updated(context->context, owner);
        injured = 1;
    }
    if (!repairing && !cg_character_pool_judge_pet(pool, number, preparation.item_number, context->pet)) return -1;
    mask = (repairing ? 0x400008u : 8u) | (experience.bonuses[0] != 0 ? 0x400u : 0) | (experience.bonuses[1] != 0 ? 0x800u : 0) |
                (experience.bonuses[2] != 0 ? 0x1000u : 0);
    context->owner_updated(context->context, owner, mask);
    if (owner->work_82c != 0) context->party_updated(context->context, owner);
    context->bonuses_notified(context->context, owner, experience.bonuses);
    written = snprintf(details, sizeof(details), "%d|%d|%d|0|0|0|%d", (int)amount, (int)activity,
                        experience.level_changed, injured);
    if (written < 0 || (size_t)written >= sizeof(details)) return -1;
    return context->result(result_context, owner, success, type, details) ? 1 : -1;
}

int cg_character_pool_use_judge(cg_character_pool *pool, int number, int skill_slot, int32_t target,
                                const cg_character_judge_execution_context *context)
{
    return use_item_work(pool, number, skill_slot, -1, target, 0, context);
}

int cg_character_pool_use_repair(cg_character_pool *pool, int number, int skill_slot, int tech_slot,
                                int32_t target, const cg_character_item_work_execution_context *context)
{
    return use_item_work(pool, number, skill_slot, tech_slot, target, 1, context);
}

int cg_character_pool_use_mark(cg_character_pool *pool, int number, int skill_slot, int32_t target,
                                const char *text, const cg_character_item_work_execution_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_item_work_prepare_context *prepare;
    cg_character_inventory_entry *item;
    cg_character_item_mark_rejection rejection;
    cg_character_judge_rejection reason;
    void *result_context;
    int index;
    int slot;
    int item_number;
    int32_t type;
    int32_t cost = 10;

    if (owner == NULL || owner->state.integers[0] != 1 || pool->item_access.items == NULL || text == NULL ||
        context == NULL || context->prepare == NULL || context->prepare->skills == NULL ||
        (context->prepare->skills->count != 0 && context->prepare->skills->entries == NULL) ||
        context->recalculate == NULL || context->inventory_updated == NULL || context->owner_updated == NULL ||
        context->party_updated == NULL || context->result == NULL || owner->skills == NULL ||
        skill_slot < 0 || (size_t)skill_slot >= owner->skill_count) return -1;
    prepare = context->prepare;
    result_context = context->result_context == NULL ? context->context : context->result_context;
    index = cg_skill_find_index(prepare->skills, owner->skills[skill_slot].id);
    if (index < 0) return 0;
    type = walk_signed_coordinate((uint32_t)prepare->skills->entries[index].fields[10] + 1u);
    if (owner->work_698 != 0 || owner->skills[skill_slot].level == -1) goto rejected;
    slot = walk_signed_coordinate((uint32_t)target + (uint32_t)owner->inventory_page * 20u);
    item_number = cg_character_pool_inventory_number(pool, number, 0, slot);
    item = cg_item_pool_get(pool->item_access.items, item_number);
    if (item == NULL) goto rejected;
    rejection = cg_character_item_mark_check(&item->item, owner->state.cdkey);
    if (rejection == CG_CHARACTER_MARK_INVALID) return -1;
    if (rejection != CG_CHARACTER_MARK_ALLOWED) {
        reason = rejection == CG_CHARACTER_MARK_OTHER_OWNER ? CG_CHARACTER_ITEM_WORK_OTHER_OWNER :
                    rejection == CG_CHARACTER_MARK_UNIDENTIFIED ? CG_CHARACTER_ITEM_WORK_UNIDENTIFIED :
                                                                    CG_CHARACTER_ITEM_WORK_STACKABLE;
        goto message;
    }
    if (owner->work_7f0 != 0) {
        int32_t rate = 100;
        int32_t previous_deadline = owner->fever_deadline;
        int active;

        if (prepare->rebirth == NULL || prepare->rebirth->level_count > 30) return -1;
        if (owner->work_7fc > 0 && (size_t)owner->work_7fc <= prepare->rebirth->level_count &&
            !cg_rebirth_value(prepare->rebirth, 2, owner->work_7fc, 4,
                                prepare->random, prepare->random_context, &rate)) return -1;
        cost = walk_signed_coordinate((uint32_t)rate * 10u + 50u) / 100;
        if (previous_deadline != 0 && walk_signed_coordinate(prepare->current_time) >= previous_deadline &&
            prepare->fever_updated == NULL) return -1;
        if (!cg_character_login_fever(&owner->state, prepare->current_time, prepare->fever_hours,
                                        0, &owner->fever_deadline, &active)) return -1;
        if (previous_deadline != 0 && owner->fever_deadline == 0) prepare->fever_updated(prepare->context, owner);
        if (owner->state.integers[257] < 1) {
            reason = CG_CHARACTER_JUDGE_NO_FEVER;
            goto message;
        }
    }
    if (owner->state.integers[10] < cost) {
        reason = CG_CHARACTER_JUDGE_NO_MP;
        goto message;
    }
    context->recalculate(context->context, owner);
    item = cg_item_pool_get(pool->item_access.items, item_number);
    if (item != NULL && !cg_character_item_mark(&item->item, text, owner->state.cdkey)) return -1;
    context->inventory_updated(context->context, owner, slot);
    owner->state.integers[10] = walk_signed_coordinate((uint32_t)owner->state.integers[10] - (uint32_t)cost);
    if (!consume_item_work_fever(owner, prepare)) return -1;
    context->owner_updated(context->context, owner, 0x400008);
    if (owner->work_82c != 0) context->party_updated(context->context, owner);
    return context->result(result_context, owner, 1, type, "0|0|0|0|0|0|0") ? 1 : -1;

message:
    if (prepare->rejected == NULL) return -1;
    prepare->rejected(prepare->context, owner, reason);
rejected:
    context->result(result_context, owner, 0, type, "0|0|0|0|0|0|0");
    return 0;
}

static uint64_t stall_position_key(int32_t floor, int32_t x, int32_t y)
{
    int32_t position = walk_signed_coordinate(((uint32_t)x << 16) | (uint32_t)y);

    return ((uint64_t)(uint32_t)floor << 32) | (uint64_t)(int64_t)position;
}

int cg_character_pool_add_stall_position(cg_character_pool *pool, int32_t floor, int32_t x, int32_t y,
                                        size_t maximum)
{
    uint64_t key = stall_position_key(floor, x, y);
    uint64_t *positions;
    size_t i;

    if (pool == NULL) return -1;
    if (pool->stall_count >= maximum) return 2;
    for (i = 0; i < pool->stall_count; ++i) {
        if (pool->stall_positions[i] == key) return 0;
    }
    if (pool->stall_count >= SIZE_MAX / sizeof(*positions)) return -1;
    positions = realloc(pool->stall_positions, (pool->stall_count + 1) * sizeof(*positions));
    if (positions == NULL) return -1;
    pool->stall_positions = positions;
    pool->stall_positions[pool->stall_count++] = key;
    return 1;
}

int cg_character_pool_remove_stall_position(cg_character_pool *pool, int32_t floor, int32_t x, int32_t y)
{
    uint64_t key = stall_position_key(floor, x, y);
    size_t i;

    if (pool == NULL) return 0;
    for (i = 0; i < pool->stall_count; ++i) {
        if (pool->stall_positions[i] == key) {
            pool->stall_positions[i] = pool->stall_positions[--pool->stall_count];
            return 1;
        }
    }
    return 0;
}

int cg_character_pool_end_stall(cg_character_pool *pool, int number,
                                    const cg_character_stall_end_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL || context == NULL || context->appearance_updated == NULL ||
        context->flag_updated == NULL || context->result == NULL) return -1;
    context->appearance_updated(context->context, owner);
    context->flag_updated(context->context, owner, 0);
    memset(owner->stall_pet_prices, 0, sizeof(owner->stall_pet_prices));
    owner->work_4160 = -1;
    owner->work_4164 = 0;
    owner->work_4154 = 0;
    memset(owner->stall_item_prices, 0, sizeof(owner->stall_item_prices));
    memset(owner->stall_name, 0, sizeof(owner->stall_name));
    memset(owner->stall_description, 0, sizeof(owner->stall_description));
    cg_character_pool_remove_stall_position(pool, owner->state.integers[4],
                                owner->state.integers[5], owner->state.integers[6]);
    owner->work_4158 = -1;
    context->result(context->context, owner, 0);
    return 1;
}

int cg_character_pool_start_stall(cg_character_pool *pool, int number, const char *name,
                                    const char *description, const char *prices,
                                    const cg_character_stall_start_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const char *start;
    uint32_t flags;
    uint32_t id;
    int result = 100;
    int message = -1;
    size_t i;

    if (owner == NULL || name == NULL || description == NULL || prices == NULL || context == NULL ||
        context->battle_capacity < 0 || context->next_id == NULL || context->map_allowed == NULL ||
        context->dismount == NULL || context->permissions_updated == NULL ||
        context->appearance_updated == NULL || context->flag_updated == NULL ||
        context->message == NULL || context->result == NULL) return -1;
    if (!context->enabled) {
        message = 1882;
        goto rejected;
    }
    if (owner->inventory_page != 0) {
        message = 1890;
        goto rejected;
    }
    if (strlen(name) > 16 || strlen(description) > 64) goto rejected;
    if (!context->map_allowed(context->context, owner->state.integers[4])) {
        message = 1883;
        goto rejected;
    }
    if ((owner->work_69c >= 0 && owner->work_69c < context->battle_capacity) ||
        owner->work_82c != 0 || owner->work_848 == 1 || owner->trade.phase > 0) goto rejected;
    if (owner->work_7d8 != -1) context->dismount(context->context, owner);
    if (owner->work_4154 != 0 || strlen(prices) > 300) goto rejected;
    start = prices;
    for (i = 0; i < 25; ++i) {
        const char *end;
        char value[256];
        size_t length;
        int price;

        if (start == NULL) goto rejected;
        end = strchr(start, '|');
        length = end == NULL ? strlen(start) : (size_t)(end - start);
        if (length >= sizeof(value)) length = sizeof(value) - 1;
        memcpy(value, start, length);
        value[length] = '\0';
        price = atoi(value);
        if (price > context->maximum_gold) goto rejected;
        if (i < 20) owner->stall_item_prices[i] = price;
        else owner->stall_pet_prices[i - 20] = price;
        start = end == NULL ? NULL : end + 1;
    }
    if ((uint32_t)context->current_time - (uint32_t)owner->work_415c < 6u) {
        result = 3;
        goto rejected;
    }
    if (owner->state.integers[0] != 1) {
        result = 1;
        goto rejected;
    }
    result = cg_character_pool_add_stall_position(pool, owner->state.integers[4],
                owner->state.integers[5], owner->state.integers[6], context->maximum_stalls);
    if (result < 0) return -1;
    if (result != 1) {
        result = result == 2 ? 4 : 1;
        goto rejected;
    }
    strcpy(owner->stall_name, name);
    strcpy(owner->stall_description, description);
    flags = (owner->state.data_flags & 0x20u) != 0 ? 8u : 0u;
    if ((owner->state.data_flags & 0x40u) != 0) flags |= 0x10u;
    if ((owner->state.data_flags & 0x400u) != 0) flags |= 0x40u;
    if (owner->work_4148 == 0) {
        cg_character_login_set_client_flags(&owner->state, flags);
        context->permissions_updated(context->context, owner, flags);
    }
    id = *context->next_id;
    *context->next_id = id + 1u > 200000000u ? 1u : id + 1u;
    owner->work_4154 = walk_signed_coordinate(id);
    owner->work_415c = context->current_time;
    context->appearance_updated(context->context, owner);
    context->flag_updated(context->context, owner, 1);
    owner->work_4158 = 1;
    context->result(context->context, owner, 0);
    return 1;

rejected:
    context->result(context->context, owner, result);
    if (message >= 0) context->message(context->context, owner, message);
    return 0;
}

int cg_character_pool_browse_stall(cg_character_pool *pool, int number, int object_number,
                                    const cg_character_stall_browse_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *seller;
    const cg_map_object *object;
    int32_t dx;
    int32_t dy;
    int32_t opposite;
    int result;

    if (owner == NULL || pool->objects == NULL || context == NULL ||
        context->prepare == NULL || context->result == NULL) return -1;
    object = cg_map_objects_get(pool->objects, object_number);
    if (object == NULL || object->fields[0] != 1) return 0;
    seller = cg_character_pool_get(pool, object->fields[1]);
    if (seller == NULL) return 0;
    dx = walk_signed_coordinate((uint32_t)owner->state.integers[5] - (uint32_t)seller->state.integers[5]);
    dy = walk_signed_coordinate((uint32_t)owner->state.integers[6] - (uint32_t)seller->state.integers[6]);
    opposite = walk_signed_coordinate(0u - (uint32_t)dx);
    if (opposite >= 0) dx = opposite;
    opposite = walk_signed_coordinate(0u - (uint32_t)dy);
    if (opposite >= 0) dy = opposite;
    if (owner->state.integers[4] != seller->state.integers[4] || dx > 1 || dy > 1) {
        result = 1;
        goto clear_target;
    }
    if (seller->work_4154 == 0) {
        result = 2;
        goto clear_target;
    }
    if ((uint32_t)context->current_time - (uint32_t)owner->work_4168 < 2u) {
        context->result(context->context, owner, seller, object_number, 3);
        return 0;
    }
    if (context->prepare(context->context, owner, seller) <= 0) return -1;
    owner->work_4168 = context->current_time;
    owner->work_4160 = object_number;
    owner->work_4164 = seller->work_4154;
    context->result(context->context, owner, seller, object_number, 0);
    return 1;

clear_target:
    owner->work_4160 = -1;
    owner->work_4164 = 0;
    context->result(context->context, owner, seller, object_number, result);
    return 0;
}

int cg_character_pool_prepare_stall_purchase(cg_character_pool *pool, int number, int slot,
                                            const cg_character_stall_purchase_context *context,
                                            cg_character_stall_purchase *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *seller;
    const cg_map_object *object;
    cg_character_stall_purchase pending;
    int result = 100;
    int limit;
    int destination = -1;
    int i;
    int64_t start;

    if (owner == NULL || out == NULL || context == NULL || context->result == NULL ||
        context->message == NULL || context->maximum_items < 0 || context->battle_capacity < 0 ||
        pool->objects == NULL) return -1;
    if ((uint32_t)slot > 27u || (slot >= 5 && slot < 8) || owner->work_4160 == -1) goto rejected;
    object = cg_map_objects_get(pool->objects, owner->work_4160);
    seller = object != NULL && object->fields[0] == 1 ? cg_character_pool_get(pool, object->fields[1]) : NULL;
    if (seller == NULL) {
        result = 1;
        goto rejected;
    }
    if (owner->work_4164 != seller->work_4154) {
        result = 2;
        goto clear_target;
    }
    if (owner->state.integers[4] != seller->state.integers[4] ||
        (uint32_t)owner->state.integers[5] - (uint32_t)seller->state.integers[5] + 1u >= 3u ||
        (uint32_t)owner->state.integers[6] - (uint32_t)seller->state.integers[6] + 1u >= 3u) {
        owner->work_4160 = -1;
        owner->work_4164 = 0;
        context->result(context->context, owner, 100);
    }
    if ((owner->work_69c >= 0 && owner->work_69c < context->battle_capacity) ||
        owner->work_82c != 0 || owner->work_848 == 1 || owner->trade.phase > 0) goto rejected;
    if (slot < 5) {
        for (i = 0; i < 5 && !pet_slot_empty(pool, number, 0, i); ++i) {}
        if (i == 5) {
            result = 4;
            goto rejected;
        }
        destination = i;
        pending.price = seller->stall_pet_prices[slot];
    } else {
        limit = owner->state.integers[32] < context->maximum_items ?
                                    owner->state.integers[32] : context->maximum_items;
        start = (int64_t)owner->inventory_page * 20 + 8;
        if (start >= 0 && start < limit && start != -20) {
            for (i = (int)start; i < limit; ++i) {
                if (inventory_slot_empty(pool, owner, i)) { destination = i; break; }
            }
        }
        if (destination == -1) {
            for (i = 8; i < limit; ++i) {
                if (inventory_slot_empty(pool, owner, i)) { destination = i; break; }
            }
        }
        if (destination < 1) {
            result = 3;
            goto rejected;
        }
        pending.price = seller->stall_item_prices[slot - 8];
    }
    if (pending.price < 1) {
        result = 6;
        goto rejected;
    }
    if (owner->state.integers[54] < pending.price) {
        result = 5;
        goto rejected;
    }
    if (walk_signed_coordinate((uint32_t)context->maximum_gold - (uint32_t)seller->state.integers[54]) < pending.price) {
        context->result(context->context, owner, 7);
        context->message(context->context, owner, 1884, pending.price);
        context->message(context->context, seller, 1885, pending.price);
        return 0;
    }
    pending.seller = seller->number;
    pending.slot = slot;
    pending.destination = destination;
    *out = pending;
    return 1;

clear_target:
    owner->work_4160 = -1;
    owner->work_4164 = 0;
rejected:
    context->result(context->context, owner, result);
    return 0;
}

int cg_character_pool_buy_stall_item(cg_character_pool *pool, int number, int slot,
                                        const cg_character_stall_item_purchase_context *context)
{
    cg_character_runtime *owner;
    cg_character_runtime *seller;
    cg_character_stall_purchase purchase;
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    int item_number;
    int32_t item_id;
    int result;
    void *notification_context;

    if (pool == NULL || pool->item_access.items == NULL || (uint32_t)slot - 8u >= 20u ||
        context == NULL || context->prepare == NULL || context->item_audit == NULL ||
        context->inventory_updated == NULL || context->seller_recalculated == NULL ||
        context->gold_audit == NULL || context->owner_updated == NULL || context->message == NULL) return -1;
    notification_context = context->notification_context == NULL ? context->context : context->notification_context;
    result = cg_character_pool_prepare_stall_purchase(pool, number, slot, context->prepare, &purchase);
    if (result != 1) return result;
    owner = cg_character_pool_get(pool, number);
    seller = cg_character_pool_get(pool, purchase.seller);
    item_number = cg_character_pool_inventory_number(pool, seller->number, 0, slot);
    item = cg_item_pool_get(pool->item_access.items, item_number);
    if (item == NULL) {
        result = 8;
        goto rejected;
    }
    item_id = item->item.fields[0];
    if (cg_character_pool_detach_inventory(pool, seller->number, slot, &detached) != 1) {
        result = 9;
        goto rejected;
    }
    context->item_audit(context->context, owner, item_id, 1);
    context->item_audit(context->context, seller, item_id, 0);
    context->inventory_updated(notification_context, seller, slot);
    cg_character_pool_attach_inventory(pool, number, purchase.destination, item_number);
    if (item->item.fields[63] != 0 && item->item.fields[16] != 0) {
        context->seller_recalculated(notification_context, seller);
    }
    context->inventory_updated(notification_context, owner, purchase.destination);
    owner->state.integers[54] = walk_signed_coordinate((uint32_t)owner->state.integers[54] - (uint32_t)purchase.price);
    seller->state.integers[54] = walk_signed_coordinate((uint32_t)seller->state.integers[54] + (uint32_t)purchase.price);
    context->gold_audit(context->context, owner, purchase.price, 1);
    context->gold_audit(context->context, seller, purchase.price, 0);
    context->owner_updated(notification_context, owner, 0x8000000u);
    context->owner_updated(notification_context, seller, 0x8000000u);
    context->message(notification_context, owner, 1888, item_id, purchase.price);
    context->message(notification_context, seller, 1889, item_id, purchase.price);
    context->prepare->result(context->prepare->context, owner, 0);
    return 1;

rejected:
    owner->work_4160 = -1;
    owner->work_4164 = 0;
    context->prepare->result(context->prepare->context, owner, result);
    return 0;
}

int cg_character_pool_buy_stall_pet(cg_character_pool *pool, int number, int slot,
                                    const cg_character_stall_pet_purchase_context *context)
{
    cg_character_runtime *owner;
    cg_character_runtime *seller;
    cg_character_stall_purchase purchase;
    cg_character_pet_slot *pet;
    int pet_number;
    int destination;
    int result;
    int i;
    void *notification_context;

    if (pool == NULL || (uint32_t)slot >= 5u || context == NULL || context->prepare == NULL ||
        context->stop_field == NULL || context->dismount == NULL || context->battle_updated == NULL ||
        context->appearance_updated == NULL || context->pet_updated == NULL || context->pet_recalculated == NULL ||
        context->pet_inventory_updated == NULL || context->pet_audit == NULL || context->gold_audit == NULL ||
        context->owner_updated == NULL || context->message == NULL) return -1;
    notification_context = context->notification_context == NULL ? context->context : context->notification_context;
    result = cg_character_pool_prepare_stall_purchase(pool, number, slot, context->prepare, &purchase);
    if (result != 1) return result;
    owner = cg_character_pool_get(pool, number);
    seller = cg_character_pool_get(pool, purchase.seller);
    pet = cg_character_pool_pet(pool, seller->number, 0, slot);
    if (pet == NULL) {
        result = 10;
        goto rejected;
    }
    if (walk_signed_coordinate((uint32_t)pet->pet.fields[8] - (uint32_t)owner->state.integers[8]) >= 6) {
        context->prepare->result(context->prepare->context, owner, 100);
        context->message(notification_context, owner, 1886, pet, purchase.price);
        return 0;
    }
    context->stop_field(notification_context, seller, slot);
    context->dismount(notification_context, seller);
    pet_number = cg_character_pool_store_carried_pet(pool, seller->number, slot);
    if (pet_number < 0) {
        result = 11;
        goto rejected;
    }
    if (seller->state.integers[64] == slot) {
        seller->state.integers[64] = -1;
        context->battle_updated(notification_context, seller, slot);
    }
    if (seller->display_pet == slot) {
        seller->display_pet = -1;
        context->appearance_updated(notification_context, seller);
    }
    if (seller->work_4148 == 0) context->pet_updated(notification_context, seller, slot);
    context->pet_audit(context->context, owner, pet, 1);
    context->pet_audit(context->context, seller, pet, 0);
    destination = cg_character_pool_attach_pet(pool, number, pet_number);
    if (destination < 0) {
        owner->work_4160 = -1;
        owner->work_4164 = 0;
        context->prepare->result(context->prepare->context, owner, 12);
        context->message(notification_context, owner, 1887, pet, purchase.price);
        return 0;
    }
    pet = cg_character_pool_pet_by_number(pool, pet_number);
    if (pet == NULL) return -1;
    context->pet_recalculated(notification_context, pet);
    if (pet->pet.strings[2][0] != '\0') {
        memcpy(pet->pet.strings[2], owner->state.cdkey, sizeof(pet->pet.strings[2]));
        pet->pet.strings[2][sizeof(pet->pet.strings[2]) - 1] = '\0';
    }
    context->pet_updated(notification_context, owner, destination);
    for (i = 0; i < 5; ++i) context->pet_inventory_updated(notification_context, pet, i);
    owner->state.integers[54] = walk_signed_coordinate((uint32_t)owner->state.integers[54] - (uint32_t)purchase.price);
    seller->state.integers[54] = walk_signed_coordinate((uint32_t)seller->state.integers[54] + (uint32_t)purchase.price);
    context->gold_audit(context->context, owner, purchase.price, 1);
    context->gold_audit(context->context, seller, purchase.price, 0);
    context->owner_updated(notification_context, owner, 0x8000000u);
    context->owner_updated(notification_context, seller, 0x8000000u);
    context->message(notification_context, owner, 1888, pet, purchase.price);
    context->message(notification_context, seller, 1889, pet, purchase.price);
    context->prepare->result(context->prepare->context, owner, 0);
    return 1;

rejected:
    owner->work_4160 = -1;
    owner->work_4164 = 0;
    context->prepare->result(context->prepare->context, owner, result);
    return 0;
}

int cg_character_pool_release_stall_position(cg_character_pool *pool, int number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL || owner->work_4158 == -1) return 0;
    cg_character_pool_remove_stall_position(pool, owner->state.integers[4],
                                            owner->state.integers[5], owner->state.integers[6]);
    owner->work_4158 = -1;
    return 1;
}

int cg_character_pool_prepare_pet_mail(cg_character_pool *pool, int number, uint32_t recipient,
                                        int pet_slot, int attachment_slot, uint32_t flags,
                                        const cg_character_pet_mail_target_context *context,
                                        cg_character_pet_mail_request *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_pet_slot *pet;
    const cg_character_inventory_entry *item = NULL;
    cg_character_pet_mail_request pending = {0};
    int result;
    size_t i;

    if (owner == NULL || out == NULL || owner->state.integers[0] != 1) return -1;
    if ((flags & 0x100u) == 0) {
        if (recipient >= 60u || !owner->addressbook[recipient].present) return 0;
        pending.recipient = owner->addressbook[recipient];
    } else {
        if (context == NULL || context->guild_recipient == NULL) return -1;
        result = context->guild_recipient(context->context, owner, recipient, &pending.recipient);
        if (result <= 0) return result;
    }
    if (attachment_slot >= 0) {
        attachment_slot = walk_signed_coordinate((uint32_t)attachment_slot + (uint32_t)owner->inventory_page * 20u);
    }
    pending.attachment_number = -1;
    if (attachment_slot != -1 && attachment_slot >= 0 && attachment_slot < owner->state.integers[32]) {
        item = cg_character_pool_inventory_item(pool, number, 0, attachment_slot);
        pending.attachment_number = cg_character_pool_inventory_number(pool, number, 0, attachment_slot);
        if (item != NULL && item->item.fields[54] == 0) return 0;
    }
    pet = cg_character_pool_pet(pool, number, 0, pet_slot);
    if (pet == NULL || pet->pet.fields[70] == 3) return 0;
    for (i = 0; i < 10; ++i) {
        if ((uint32_t)pet->pet.skills[i] - UINT32_C(0x22c4) < 4u) break;
    }
    if (i == 10) return 0;
    pending.pet_slot = pet_slot;
    pending.pet_number = pet->number;
    pending.attachment_slot = attachment_slot;
    pending.flags = flags;
    *out = pending;
    return 1;
}

int cg_character_pool_configure_pet_mail(cg_character_pool *pool, size_t capacity)
{
    cg_character_pet_mail_message *messages;

    if (pool == NULL || pool->pet_mail != NULL || capacity > INT_MAX ||
        capacity > SIZE_MAX / sizeof(*messages)) return 0;
    if (capacity == 0) return 1;
    messages = calloc(capacity, sizeof(*messages));
    if (messages == NULL) return 0;
    pool->pet_mail = messages;
    pool->pet_mail_capacity = capacity;
    pool->pet_mail_cursor = 0;
    return 1;
}

int cg_character_pool_queue_pet_mail(cg_character_pool *pool, int number,
                                        const cg_character_pet_mail_request *request,
                                        const char *text, int64_t current_time, int *index)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_mail_message *message;
    size_t cursor;
    size_t i;
    size_t length;

    if (owner == NULL || request == NULL || index == NULL ||
        memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) == NULL ||
        memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL ||
        memchr(request->recipient.cdkey, '\0', sizeof(request->recipient.cdkey)) == NULL ||
        memchr(request->recipient.name, '\0', sizeof(request->recipient.name)) == NULL) return -1;
    if (pool->pet_mail_capacity == 0) return 0;
    cursor = pool->pet_mail_cursor;
    for (i = 0; i < pool->pet_mail_capacity; ++i) {
        if (++cursor == pool->pet_mail_capacity) cursor = 0;
        if (!pool->pet_mail[cursor].active) break;
    }
    if (i == pool->pet_mail_capacity) return 0;
    message = pool->pet_mail + cursor;
    message->active = 1;
    message->pet_number = request->pet_number;
    message->created = current_time;
    message->flags = request->flags;
    if (text == NULL) text = "";
    length = strlen(text);
    if (length >= sizeof(message->text)) {
        size_t position = 0;

        while (position < sizeof(message->text) - 1) {
            size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

            if (width > sizeof(message->text) - 1 - position) break;
            position += width;
        }
        length = position;
    }
    memcpy(message->text, text, length);
    message->text[length] = '\0';
    memcpy(message->recipient_cdkey, request->recipient.cdkey, sizeof(message->recipient_cdkey));
    memcpy(message->recipient_name, request->recipient.name, sizeof(message->recipient_name));
    message->recipient_registration = request->recipient.registration;
    memcpy(message->sender_cdkey, owner->state.cdkey, sizeof(message->sender_cdkey));
    memcpy(message->sender_name, owner->state.name, sizeof(message->sender_name));
    message->sender_registration = owner->state.integers[49];
    pool->pet_mail_cursor = cursor;
    *index = (int)cursor;
    return 1;
}

const cg_character_pet_mail_message *cg_character_pool_get_pet_mail(const cg_character_pool *pool, int index)
{
    if (pool == NULL || index < 0 || (size_t)index >= pool->pet_mail_capacity ||
        !pool->pet_mail[index].active) return NULL;
    return pool->pet_mail + index;
}

int cg_character_pool_release_pet_mail(cg_character_pool *pool, int index)
{
    if (cg_character_pool_get_pet_mail(pool, index) == NULL) return 0;
    pool->pet_mail[index].active = 0;
    return 1;
}

static const cg_character_pet_mail_message *owned_pet_mail(const cg_character_pool *pool,
                                                           const cg_character_pet_slot *pet)
{
    const cg_character_pet_mail_message *message = cg_character_pool_get_pet_mail(pool, pet->pet.fields[57]);

    return message != NULL && message->pet_number == pet->number ? message : NULL;
}

static void release_owned_pet_mail(cg_character_pool *pool, const cg_character_pet_slot *pet)
{
    if (owned_pet_mail(pool, pet) != NULL)
        cg_character_pool_release_pet_mail(pool, pet->pet.fields[57]);
}

int cg_character_pool_send_pet_mail(cg_character_pool *pool, int number, uint32_t recipient,
                                        int pet_slot, int attachment_slot, const char *text, uint32_t flags,
                                        const cg_character_pet_mail_send_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_mail_request request;
    cg_character_pet_slot *pet;
    cg_character_inventory_entry detached;
    cg_character_pet_drop_context drop;
    cg_character_inventory_entry *attachment;
    int index;
    int result;
    int route;
    int destination;

    if (owner == NULL || context == NULL || context->drop == NULL ||
        context->drop->maps == NULL || context->random == NULL ||
        context->inventory_updated == NULL || context->item_audit == NULL ||
        context->pet_audit == NULL || context->depart == NULL || context->message == NULL ||
        context->maximum_items < 1 || !pool->item_slots_owned) return -1;
    result = cg_character_pool_prepare_pet_mail(pool, number, recipient, pet_slot, attachment_slot,
                                                flags, context->target, &request);
    if (result <= 0) return result;
    pet = cg_character_pool_pet_by_number(pool, request.pet_number);
    if (pet == NULL || !pet->equipment_numbered) return -1;
    if (owner->work_7d8 == pet_slot && context->dismount == NULL) return -1;
    if (owner->display_pet == pet_slot && context->appearance_updated == NULL) return -1;
    if (owner->work_7d8 == pet_slot) {
        if (context->dismount(context->context, owner) != 1 || owner->work_7d8 != -1) return -1;
    }
    if (owner->display_pet == pet_slot) {
        owner->display_pet = -1;
        context->appearance_updated(context->context, owner);
    }
    result = cg_character_pool_queue_pet_mail(pool, number, &request, text, context->current_time, &index);
    if (result <= 0) return result;
    pet->mail_watch = 1;
    pet->work_770[0] = walk_signed_coordinate((uint32_t)context->current_time);
    pet->work_770[1] = context->current_microseconds;
    if (context->watch_start != NULL) context->watch_start(context->context, pet);
    if (request.attachment_slot != -1) {
        cg_character_pool_detach_inventory(pool, number, request.attachment_slot, &detached);
        cg_character_pool_set_pet_mail_attachment(pool, request.pet_number, request.attachment_number);
        context->inventory_updated(context->context, owner, request.attachment_slot);
        context->item_audit(context->context, owner, request.attachment_number, "pm_have");
    }
    pet->pet.fields[57] = index;
    pet->pet.fields[58] = 0;
    pet->pet.fields[59] = owner->state.integers[3];
    pet->pet.fields[60] = 0;
    pet->pet.fields[61] = owner->state.integers[5];
    pet->pet.fields[62] = owner->state.integers[6];
    pet->pet.fields[65] = 0;
    pet->work_84c = 0;
    if (context->recipient_ready != NULL) context->recipient_ready(context->context, &request);
    route = cg_character_pet_mail_roll(&pet->pet, context->maximum_bp, context->random, context->context);
    if (route < 0) return -1;
    pet->pet.fields[63] = route;
    context->pet_audit(context->context, pet, (flags & 0x100u) != 0 ? "GuildPetMailDrop" : "PetMailDrop");
    pet->pet.fields[56] = 2;
    drop = *context->drop;
    drop.current_time = (uint32_t)context->current_time;
    result = cg_character_pool_place_mail_pet(pool, number, pet_slot, &drop);
    pet = cg_character_pool_pet_by_number(pool, request.pet_number);
    if (pet == NULL) return -1;
    if (result != 1) {
        pet->pet.fields[56] = 0;
        attachment = cg_item_pool_get(pool->item_access.items, request.attachment_number);
        if (attachment != NULL) {
            if (attachment->item.fields[63] != 0 && attachment->item.fields[16] != 0 &&
                context->item_recovered == NULL) return -1;
            detached = *attachment;
            cg_character_pool_set_pet_mail_attachment(pool, request.pet_number, -1);
            destination = cg_character_pool_add_inventory(pool, number, context->maximum_items, &detached);
            if (attachment->item.fields[63] != 0 && attachment->item.fields[16] != 0) {
                context->item_recovered(context->context, owner, request.attachment_number);
            }
            cg_character_pool_set_pet_mail_attachment(pool, request.pet_number, -1);
            context->inventory_updated(context->context, owner, destination);
            context->item_audit(context->context, owner, request.attachment_number, "PetMailErr");
            release_owned_pet_mail(pool, pet);
            pet->pet.fields[57] = -1;
        }
        return 0;
    }
    context->depart(context->departure_context == NULL ? context->context : context->departure_context, owner, pet);
    pet->pet.fields[56] = 2;
    pet->pet.fields[40] = 5000;
    context->message(context->context, owner, 1304, request.recipient.name);
    return 1;
}

static int center_mail_pet(cg_character_pool *pool, cg_character_pet_slot *pet, uint32_t current_time,
                            void (*center)(void *, cg_character_pet_slot *), void *context,
                            const cg_character_pet_mail_center_context *configuration)
{
    cg_character_pet_mail_center_context current;

    if (center != NULL) {
        center(context, pet);
        return 1;
    }
    current = *configuration;
    current.current_time = current_time;
    return cg_character_pool_center_mail_pet(pool, pet->number, 0, &current);
}

int cg_character_pool_wait_pet_mail(cg_character_pool *pool, int pet_number,
                                        cg_character_runtime *recipient,
                                        const cg_character_pet_mail_wait_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    const cg_character_pet_mail_message *message;
    uint32_t deadline;
    uint32_t now;
    int group;
    int floor;

    if (pet == NULL || context == NULL) return -1;
    if (pet->pet.fields[56] < 1 || pet->pet.fields[56] > 3) return 0;
    now = context->current_time;
    if (pet->pet.fields[56] == 3) {
        if ((uint32_t)pet->pet.fields[58] + 10u < now) {
            pet->pet.fields[56] = 4;
            pet->pet.fields[58] = walk_signed_coordinate(now);
            pet->pet.fields[40] = 500;
            pet->work_84c = 0;
        }
        return 1;
    }
    if (context->map_blocked == NULL ||
        (context->move_to_wait == NULL && context->move_config == NULL) ||
        (context->deliver == NULL && context->arrival == NULL) ||
        (context->center == NULL && context->center_config == NULL)) return -1;
    message = owned_pet_mail(pool, pet);
    if (recipient != NULL && (message == NULL ||
        cg_character_pool_get(pool, recipient->number) != recipient ||
        recipient->state.integers[0] != 1 ||
        recipient->state.integers[49] != message->recipient_registration ||
        strncmp(recipient->state.cdkey, message->recipient_cdkey, 32) != 0 ||
        strncmp(recipient->state.name, message->recipient_name, 32) != 0)) recipient = NULL;
    if (pet->pet.fields[56] == 1) {
        if (recipient != NULL &&
            (recipient->work_698 != 0 || (recipient->other_flags & 0x40u) != 0)) return 1;
        if (pet->pet.fields[3] != 0 || pet->pet.fields[4] != 888) {
            if (context->move_to_wait != NULL) context->move_to_wait(context->context, pet);
            else {
                const int32_t destination[4] = {0, 888, 3, 3};

                if (cg_character_pool_move_mail_pet(pool, pet_number, destination, context->move_config) < 0) return -1;
            }
            pet->pet.fields[56] = 2;
            pet->pet.fields[40] = 5000;
            pet->pet.fields[58] = walk_signed_coordinate(now);
        }
        return 1;
    }
    deadline = (uint32_t)pet->pet.fields[58] + (uint32_t)cg_character_pet_mail_delay(&pet->pet);
    if (now <= deadline) return 1;
    if (recipient == NULL) {
        if (now <= deadline + 30u) return 1;
    } else if (recipient->work_698 != 0 || (recipient->other_flags & 0x40u) != 0) {
        if (now <= deadline - 60u) return 1;
    } else {
        group = recipient->state.integers[3];
        floor = recipient->state.integers[4];
        if ((uint32_t)group - 1u >= 3u &&
            !context->map_blocked(context->context, group, floor)) {
            if (group == 0 && (floor == 11032 || (uint32_t)floor - 59600u < 60u)) {
                if (center_mail_pet(pool, pet, now, context->center, context->context,
                                        context->center_config) < 0) return -1;
            } else {
                pet->pet.fields[56] = 3;
                pet->pet.fields[58] = walk_signed_coordinate(now);
                if (context->deliver != NULL) context->deliver(context->context, pet, recipient);
                else if (cg_character_pool_arrive_pet_mail(pool, pet_number, recipient->number,
                                                            context->arrival) < 0) return -1;
                return 1;
            }
        }
        if (now <= deadline + 30u) return 1;
    }
    release_owned_pet_mail(pool, pet);
    pet->pet.fields[56] = 4;
    pet->pet.fields[58] = walk_signed_coordinate(now);
    pet->pet.fields[40] = 500;
    return 1;
}

static int pet_mail_center_floor(int32_t group, int32_t floor)
{
    return group == 0 && (floor == 11032 || (uint32_t)floor - 59600u < 60u);
}

static int pet_mail_owner_distance(const cg_character_pet_slot *pet, const cg_character_runtime *owner)
{
    int32_t dx;
    int32_t dy;
    int32_t opposite;

    if (pet->pet.fields[3] != owner->state.integers[3] ||
        pet->pet.fields[4] != owner->state.integers[4]) return INT_MAX;
    dx = walk_signed_coordinate((uint32_t)pet->pet.fields[5] - (uint32_t)owner->state.integers[5]);
    dy = walk_signed_coordinate((uint32_t)pet->pet.fields[6] - (uint32_t)owner->state.integers[6]);
    opposite = walk_signed_coordinate(0u - (uint32_t)dx);
    if (opposite >= 0) dx = opposite;
    opposite = walk_signed_coordinate(0u - (uint32_t)dy);
    if (opposite >= 0) dy = opposite;
    return dx < dy ? dy : dx;
}

static int return_pet_mail_attachment(cg_character_pool *pool, cg_character_pet_slot *pet,
                                        cg_character_runtime *owner,
                                        const cg_character_pet_mail_return_context *context)
{
    cg_character_pet_mail_attachment_return_context attachment;
    cg_character_pet_mail_drop_context ground;

    if (context->return_attachment != NULL) {
        context->return_attachment(context->context, pet, owner);
        return 1;
    }
    attachment = *context->attachment;
    if (attachment.ground != NULL) {
        ground = *attachment.ground;
        ground.current_time = context->current_time;
        attachment.ground = &ground;
    }
    return cg_character_pool_return_mail_attachment(pool, pet->number, owner->number, &attachment);
}

static int timeout_pet_mail_attachment(cg_character_pool *pool, cg_character_pet_slot *pet,
                                        const cg_character_pet_mail_return_context *context)
{
    cg_character_pet_mail_timeout_context timeout;
    cg_character_pet_mail_drop_context ground;

    if (context->timeout_attachment != NULL) {
        context->timeout_attachment(context->context, pet);
        return 1;
    }
    timeout = *context->timeout;
    if (timeout.ground != NULL) {
        ground = *timeout.ground;
        ground.current_time = context->current_time;
        timeout.ground = &ground;
    }
    return cg_character_pool_expire_mail_attachment(pool, pet->number, &timeout);
}

static int approach_mail_owner(cg_character_pet_slot *pet, cg_character_runtime *owner, int *walk_result,
                                const cg_character_pet_mail_return_context *context)
{
    if (context->approach != NULL) return context->approach(context->context, pet, owner, walk_result);
    return cg_character_pool_approach_mail_owner((void *)context->approach_config, pet, owner, walk_result);
}

static int choose_mail_near_position(cg_character_pool *pool, cg_character_runtime *owner,
                                        int32_t position[2], const cg_character_pet_mail_return_context *context)
{
    if (context->choose_near != NULL) {
        context->choose_near(context->context, owner, position);
        return 1;
    }
    return cg_character_pool_mail_near_position(pool, owner->number, context->near_config, position);
}

static int move_returning_mail_pet(cg_character_pool *pool, cg_character_pet_slot *pet,
                                    int32_t group, int32_t floor, int32_t x, int32_t y,
                                    const cg_character_pet_mail_return_context *context)
{
    int32_t destination[4] = {group, floor, x, y};

    if (context->move != NULL) {
        context->move(context->context, pet, group, floor, x, y);
        return 1;
    }
    return cg_character_pool_move_mail_pet(pool, pet->number, destination, context->move_config);
}

int cg_character_pool_return_pet_mail(cg_character_pool *pool, int pet_number,
                                        cg_character_runtime *owner,
                                        const cg_character_pet_mail_return_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    uint32_t now;
    int32_t position[2];
    int distance;
    int result;

    if (pet == NULL || context == NULL ||
        (context->approach == NULL && context->approach_config == NULL) ||
        (context->choose_near == NULL && context->near_config == NULL) ||
        (context->move == NULL && context->move_config == NULL) ||
        (context->return_attachment == NULL && context->attachment == NULL) ||
        (context->timeout_attachment == NULL && context->timeout == NULL) ||
        (context->center == NULL && context->center_config == NULL) ||
        (context->expired == NULL && context->expiry == NULL)) return -1;
    if (pet->pet.fields[56] < 4 || pet->pet.fields[56] > 7) return 0;
    if (owner != NULL && (cg_character_pool_get(pool, owner->number) != owner ||
        owner->state.integers[0] != 1 || owner->state.integers[49] != pet->pet.fields[48] ||
        strncmp(owner->state.cdkey, pet->pet.strings[3], 32) != 0 ||
        strncmp(owner->state.name, pet->pet.strings[4], 32) != 0)) owner = NULL;
    now = context->current_time;
    switch (pet->pet.fields[56]) {
    case 4:
        if (owner != NULL) {
            if (owner->work_698 != 0 || (owner->other_flags & 0x40u) != 0) return 1;
            distance = pet_mail_owner_distance(pet, owner);
            if (distance < 12) {
                if (distance < 2) {
                    if (return_pet_mail_attachment(pool, pet, owner, context) < 0) return -1;
                    pet->pet.fields[56] = 6;
                    pet->pet.fields[40] = 5000;
                    pet->pet.fields[58] = walk_signed_coordinate(now);
                    return 1;
                }
                if (approach_mail_owner(pet, owner, &result, context) == 1) {
                    pet->work_84c = walk_signed_coordinate((uint32_t)pet->work_84c + 1u);
                    if (result == 0 && pet->work_84c < 51) return 1;
                }
            }
        }
        if (move_returning_mail_pet(pool, pet, 0, 888, 3, 3, context) < 0) return -1;
        pet->pet.fields[56] = 5;
        pet->pet.fields[40] = 5000;
        pet->pet.fields[58] = walk_signed_coordinate(now);
        break;
    case 5:
        if (owner != NULL) {
            if (owner->work_698 != 0 || (owner->other_flags & 0x40u) != 0) return 1;
            if (pet_mail_center_floor(owner->state.integers[3], owner->state.integers[4])) {
                if (center_mail_pet(pool, pet, now, context->center, context->context,
                                        context->center_config) < 0) return -1;
                if (center_mail_pet(pool, pet, now, context->center, context->context,
                                        context->center_config) < 0) return -1;
                return 1;
            }
            if (choose_mail_near_position(pool, owner, position, context) < 0) return -1;
            pet->pet.fields[56] = 6;
            pet->pet.fields[58] = walk_signed_coordinate(now);
            if (move_returning_mail_pet(pool, pet, owner->state.integers[3], owner->state.integers[4],
                                        position[0], position[1], context) < 0) return -1;
            if (return_pet_mail_attachment(pool, pet, owner, context) < 0) return -1;
            return 1;
        }
        if (now <= (uint32_t)pet->pet.fields[58] + 18000u) return 1;
        if (pet_mail_center_floor(pet->pet.fields[59], pet->pet.fields[60])) {
            if (center_mail_pet(pool, pet, now, context->center, context->context,
                                    context->center_config) < 0) return -1;
            if (center_mail_pet(pool, pet, now, context->center, context->context,
                                    context->center_config) < 0) return -1;
            return 1;
        }
        if (move_returning_mail_pet(pool, pet, pet->pet.fields[59], pet->pet.fields[60],
                                    pet->pet.fields[61], pet->pet.fields[62], context) < 0) return -1;
        pet->pet.fields[56] = 6;
        pet->pet.fields[40] = 5000;
        pet->pet.fields[58] = walk_signed_coordinate(now);
        if (now != UINT32_MAX) release_owned_pet_mail(pool, pet);
        if (timeout_pet_mail_attachment(pool, pet, context) < 0) return -1;
        break;
    case 6:
        if ((uint32_t)pet->pet.fields[58] + 1800u < now) {
            if (center_mail_pet(pool, pet, now, context->center, context->context,
                                    context->center_config) < 0) return -1;
            return 1;
        }
        if (owner == NULL || pet_mail_owner_distance(pet, owner) < 12) return 1;
        if (choose_mail_near_position(pool, owner, position, context) < 0) return -1;
        if (pet_mail_center_floor(owner->state.integers[3], owner->state.integers[4])) {
            if (center_mail_pet(pool, pet, now, context->center, context->context,
                                    context->center_config) < 0) return -1;
            return 1;
        }
        if (move_returning_mail_pet(pool, pet, owner->state.integers[3], owner->state.integers[4],
                                    position[0], position[1], context) < 0) return -1;
        break;
    case 7:
        if ((uint32_t)pet->pet.fields[58] + 604800u < now) {
            if (context->expired != NULL) {
                context->expired(context->context, pet, owner);
                return 1;
            } else {
                cg_character_pet_mail_center_expiry_context expiry = *context->expiry;

                expiry.current_time = now;
                return cg_character_pool_expire_center_pet(pool, pet_number,
                                                            owner == NULL ? -1 : owner->number, &expiry);
            }
        }
        if (owner != NULL && pet_mail_owner_distance(pet, owner) > 1 &&
            owner->state.integers[3] == 0 && owner->state.integers[4] == 1539 &&
            (uint32_t)owner->state.integers[5] - 5u < 39u &&
            (uint32_t)owner->state.integers[6] - 2u < 19u) {
            approach_mail_owner(pet, owner, &result, context);
        }
        break;
    }
    return 1;
}

int cg_character_pool_return_mail_attachment(cg_character_pool *pool, int pet_number, int owner_number,
                                                const cg_character_pet_mail_attachment_return_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    cg_character_inventory_entry *attachment;
    cg_character_inventory_entry detached;
    const char *name;
    int item_number;
    int item_id;
    int destination;
    int message_id;
    int dropped;

    if (pet == NULL || owner == NULL || owner->state.integers[0] != 1 ||
        !pool->item_slots_owned || !pet->equipment_numbered || context == NULL ||
        context->maximum_items < 1 || (context->drop == NULL && context->ground == NULL) ||
        context->inventory_updated == NULL ||
        context->audit == NULL || context->message == NULL) return -1;
    name = pet->pet.fields[0] == 3 && pet->pet.strings[1][0] != '\0' ?
                pet->pet.strings[1] : pet->pet.strings[0];
    if (memchr(name, '\0', 32) == NULL) return -1;
    attachment = cg_character_pool_pet_mail_attachment(pool, pet_number);
    if (attachment != NULL) {
        item_number = pet->mail_attachment_number;
        item_id = attachment->item.fields[0];
        detached = *attachment;
        cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
        destination = cg_character_pool_add_inventory(pool, owner_number, context->maximum_items, &detached);
        if (destination < 0 || destination >= context->maximum_items) {
            cg_character_pool_set_pet_mail_attachment(pool, pet_number, item_number);
            dropped = context->drop != NULL ? context->drop(context->context, pet) :
                            cg_character_pool_drop_mail_attachment(pool, pet_number, context->ground);
            if (context->drop == NULL && dropped < 0) return -1;
            if (dropped == 0) {
                cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
                cg_item_pool_release(pool->item_access.items, item_number);
                pet->pet.fields[65] = 1;
                context->audit(context->context, owner, pet, item_id, "pm_returnandlapse");
            } else {
                pet->pet.fields[65] = 2;
                context->audit(context->context, owner, pet, item_id, "pm_returnputground");
            }
        } else {
            pet->pet.fields[65] = 3;
            cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
            context->inventory_updated(context->context, owner, destination);
            context->audit(context->context, owner, pet, item_id, "pm_return");
        }
    }
    if (pet->pet.fields[57] != -1) {
        context->message(context->context, owner, 1302, name);
        release_owned_pet_mail(pool, pet);
        if (pet->pet.fields[65] == 1) context->message(context->context, owner, 1311, NULL);
        if (pet->pet.fields[65] != 2) {
            pet->pet.fields[65] = 1;
            return 1;
        }
        pet->pet.fields[65] = 4;
        context->message(context->context, owner, 1312, NULL);
        return 1;
    }
    context->message(context->context, owner, 1303, name);
    if (pet->pet.fields[65] == 1) context->message(context->context, owner, 1300, NULL);
    switch (pet->pet.fields[65]) {
    case 2:
        message_id = 1310;
        break;
    case 3:
        message_id = 1309;
        break;
    case 4:
        message_id = 1312;
        break;
    default:
        return 1;
    }
    context->message(context->context, owner, message_id, NULL);
    return 1;
}

int cg_character_pool_drop_mail_attachment(cg_character_pool *pool, int pet_number,
                                            const cg_character_pet_mail_drop_context *context)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    cg_character_inventory_entry *entry;
    cg_character_item_ground_context ground;
    const cg_character_item_drop_position_context *position;
    const cg_map_file *map;
    const cg_map_object *object;
    int item_number;
    int item_id;
    int object_number = -1;
    int x = 0;
    int y = 0;
    int deleted;
    int blocked;
    int i;
    unsigned direction;

    if (pet == NULL || pet->pet.fields[0] != 3 || pet->pet.fields[56] == 0 ||
        context == NULL || context->position == NULL || context->position->maps == NULL ||
        context->ground == NULL || context->recalculate == NULL || context->audit == NULL ||
        context->effect == NULL || !pool->item_slots_owned || pool->objects == NULL) return -1;
    entry = cg_character_pool_pet_mail_attachment(pool, pet_number);
    if (entry == NULL) return 0;
    item_number = pet->mail_attachment_number;
    if (context->on_drop != NULL) {
        context->on_drop(context->context, pet, item_number);
    } else {
        const char *handler = entry->item.strings[10];

        if (memchr(handler, '\0', sizeof(entry->item.strings[10])) == NULL) return -1;
        if ((strcmp(handler, "ITEM_dropDice") == 0 || strcmp(handler, "IdDc") == 0) &&
            !cg_character_item_drop_dice(&entry->item, context->messages, context->random,
                                            context->random_context)) return -1;
    }
    entry = cg_item_pool_get(pool->item_access.items, item_number);
    if (entry == NULL) return 0;
    deleted = entry->item.fields[53] == 1;
    if (deleted) {
        if (context->deleting != NULL) context->deleting(context->context, pet, &entry->item);
        cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
        cg_item_pool_release(pool->item_access.items, item_number);
    } else {
        position = context->position;
        if (item_drop_house_allowed(pool, pet->pet.fields[3], pet->pet.fields[4], position) != 1) return 0;
        map = cg_map_registry_find(position->maps, (unsigned)pet->pet.fields[3], pet->pet.fields[4]);
        for (i = 0; i < 9; ++i) {
            entry = cg_character_pool_pet_mail_attachment(pool, pet_number);
            if (entry == NULL) return 0;
            item_number = pet->mail_attachment_number;
            direction = ((uint32_t)pet->pet.fields[7] + (unsigned)i) & 7u;
            x = walk_signed_coordinate((uint32_t)pet->pet.fields[5] +
                                        (i == 8 ? 0u : (uint32_t)offsets[direction][0]));
            y = walk_signed_coordinate((uint32_t)pet->pet.fields[6] +
                                        (i == 8 ? 0u : (uint32_t)offsets[direction][1]));
            if (!cg_map_cell_walkable(map, position->tiles, x, y, -1)) continue;
            blocked = 0;
            object = cg_map_objects_first(pool->objects, (unsigned)pet->pet.fields[3], pet->pet.fields[4], x, y);
            while (object != NULL) {
                size_t next = object->next;

                if (object->fields[0] == 3) blocked = 1;
                else if (object->fields[0] == 2) {
                    const cg_character_item *item = item_by_number(pool, object->fields[1],
                                                                    position->item, position->context);

                    if (item != NULL && ((uint32_t)item->fields[4] & 4u) == 0) blocked = 1;
                } else if (object->fields[0] == 1 && position->character_drop != NULL &&
                    position->character_drop(position->context, object->fields[1], item_number) == 1) return 0;
                if (blocked) break;
                object = next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)next);
            }
            if (!blocked) break;
        }
        if (i == 9) return 0;
        item_id = entry->item.fields[0];
        ground = *context->ground;
        ground.object_updated = NULL;
        object_number = cg_character_pool_place_item(pool, item_number, (unsigned)pet->pet.fields[3],
                            pet->pet.fields[4], x, y, context->current_time, &ground);
        if (object_number < 0) return 0;
        cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
        context->audit(context->context, pet, item_id, x, y);
        if (context->ground->object_updated != NULL) {
            context->ground->object_updated(context->ground->notification_context,
                                            cg_map_objects_get(pool->objects, object_number));
        }
    }
    context->effect(context->context, pet, object_number);
    if (pet->mail_attachment_number > 0) cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
    context->recalculate(context->context, pet);
    return 1;
}

int cg_character_pool_expire_mail_attachment(cg_character_pool *pool, int pet_number,
                                                const cg_character_pet_mail_timeout_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    cg_character_inventory_entry *attachment;
    int item_number;
    int item_id;
    int dropped;

    if (pet == NULL || context == NULL || context->ground == NULL || context->audit == NULL) return -1;
    attachment = cg_character_pool_pet_mail_attachment(pool, pet_number);
    if (attachment == NULL) return 1;
    item_number = pet->mail_attachment_number;
    item_id = attachment->item.fields[0];
    dropped = cg_character_pool_drop_mail_attachment(pool, pet_number, context->ground);
    if (dropped < 0) return -1;
    if (dropped == 0) {
        cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
        cg_item_pool_release(pool->item_access.items, item_number);
    }
    context->audit(context->context, pet, item_id, "pm_returntimeout");
    return 1;
}

int cg_character_pool_center_mail_pet(cg_character_pool *pool, int pet_number, int reason,
                                        const cg_character_pet_mail_center_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    cg_character_inventory_entry *attachment;
    const cg_map_file *map;
    const cg_map_object *object;
    uint32_t value;
    uint64_t product;
    int item_number;
    int item_id;
    int x = 0;
    int y = 0;
    int base;
    int blocked;
    int attempt;

    if (pet == NULL || context == NULL || context->maps == NULL || context->tiles == NULL ||
        context->random == NULL || context->item_audit == NULL || context->pet_audit == NULL ||
        context->message == NULL || context->move == NULL || pool->objects == NULL ||
        !pool->item_slots_owned || !pet->equipment_numbered) return -1;
    map = cg_map_registry_find(context->maps, 0, 1539);
    for (attempt = 0; attempt < 100; ++attempt) {
        if (!context->random(context->context, &value)) return -1;
        base = (value & 0x80000000u) == 0 ? 5 : 26;
        do {
            if (!context->random(context->context, &value)) return -1;
            product = (uint64_t)value * 18u;
        } while ((uint32_t)product < 4u);
        x = base + (int)(product >> 32);
        do {
            if (!context->random(context->context, &value)) return -1;
            product = (uint64_t)value * 19u;
        } while ((uint32_t)product < 6u);
        y = 2 + (int)(product >> 32);
        if (!cg_map_cell_walkable(map, context->tiles, x, y, -1)) continue;
        blocked = 0;
        object = cg_map_objects_first(pool->objects, 0, 1539, x, y);
        while (object != NULL) {
            if (object->fields[0] == 1 || object->fields[0] == 3) blocked = 1;
            else if (object->fields[0] == 2) {
                const cg_character_inventory_entry *item =
                    cg_item_pool_get(pool->item_access.items, object->fields[1]);

                if (item != NULL && ((uint32_t)item->item.fields[4] & 4u) == 0) blocked = 1;
            }
            if (blocked) break;
            object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
        }
        if (!blocked) break;
    }
    pet->pet.fields[56] = 7;
    pet->pet.fields[40] = 3000;
    pet->pet.fields[58] = walk_signed_coordinate(context->current_time);
    if (context->current_time != UINT32_MAX) release_owned_pet_mail(pool, pet);
    attachment = cg_character_pool_pet_mail_attachment(pool, pet_number);
    if (attachment != NULL) {
        item_number = pet->mail_attachment_number;
        item_id = attachment->item.fields[0];
        cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
        cg_item_pool_release(pool->item_access.items, item_number);
        context->item_audit(context->context, pet, item_id, "pm_gotocenter");
    }
    context->pet_audit(context->context, pet, "GotoCenetr");
    context->message(context->context, pet, reason == 1 ? 1315 : 1313);
    context->move(context->context, pet, 0, 1539, x, y);
    return 1;
}

int cg_character_pool_expire_center_pet(cg_character_pool *pool, int pet_number, int owner_number,
                                            const cg_character_pet_mail_center_expiry_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    cg_character_runtime *owner = cg_character_pool_get(pool, owner_number);
    const cg_map_object *object;
    size_t index;

    if (pet == NULL || context == NULL || context->audit == NULL ||
        context->message == NULL || context->object_removed == NULL ||
        pet_number < 0 || (size_t)pet_number < pool->pet_base) return -1;
    if (pet->pet.fields[56] != 7 ||
        context->current_time <= (uint32_t)pet->pet.fields[58] + 604800u) return 0;
    index = (size_t)pet_number - pool->pet_base;
    if (index >= pool->pet_capacity || pool->pet_detached[index] == NULL || pet->owner_number != -1) return -1;
    if (owner != NULL && (owner->state.integers[0] != 1 ||
        owner->state.integers[49] != pet->pet.fields[48] ||
        strncmp(owner->state.cdkey, pet->pet.strings[3], 32) != 0 ||
        strncmp(owner->state.name, pet->pet.strings[4], 32) != 0)) owner = NULL;
    context->audit(context->context, pet, "CenterDel");
    if (owner != NULL) context->message(context->context, owner, 1314);
    object = cg_map_objects_get(pool->objects, pet->map_object);
    if (object != NULL) context->object_removed(context->context, object);
    return cg_character_pool_release_stored_pet(pool, pet_number);
}

int cg_character_pool_deliver_pet_mail(cg_character_pool *pool, int pet_number, int recipient_number,
                                        const cg_character_pet_mail_delivery_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    cg_character_runtime *recipient = cg_character_pool_get(pool, recipient_number);
    const cg_character_pet_mail_message *message;
    cg_character_inventory_entry *attachment;
    cg_character_inventory_entry detached;
    void *notifications;
    int sender_index = -1;
    int item_number;
    int item_image = -1;
    int result_message = -1;
    int destination;
    int guild;
    int skill;
    int found = 0;
    int i;

    if (pet == NULL || recipient == NULL || recipient->state.integers[0] != 1 ||
        context == NULL || context->techs == NULL || context->maximum_items < 1 ||
        context->map_blocked == NULL ||
        context->inventory_updated == NULL || context->item_audit == NULL ||
        context->history == NULL || context->message == NULL || context->completed == NULL ||
        !pool->item_slots_owned || !pet->equipment_numbered) return -1;
    notifications = context->notification_context == NULL ? context->context : context->notification_context;
    message = owned_pet_mail(pool, pet);
    if (message == NULL) return -1;
    if (recipient->state.integers[49] != message->recipient_registration ||
        strncmp(recipient->state.cdkey, message->recipient_cdkey, 32) != 0 ||
        strncmp(recipient->state.name, message->recipient_name, 32) != 0) return 0;
    guild = (message->flags & 0x100u) != 0;
    if (guild) {
        if (context->guild_sender == NULL) return -1;
        found = context->guild_sender(context->guild_context == NULL ? context->context : context->guild_context,
                                        recipient, pet, &sender_index);
        if (found < 0) return -1;
        if (found != 0 && sender_index < 0) return 0;
    } else {
        for (i = 0; i < 60; ++i) {
            const cg_character_addressbook_entry *entry = recipient->addressbook + i;

            if (entry->present && entry->registration == pet->pet.fields[48] &&
                strncmp(entry->cdkey, pet->pet.strings[3], 32) == 0) {
                sender_index = i;
                found = 1;
                break;
            }
        }
    }
    if (!found) {
        context->message(notifications, recipient, 1301, pet, -1);
        return 0;
    }
    item_number = pet->mail_attachment_number;
    attachment = cg_character_pool_pet_mail_attachment(pool, pet_number);
    if (attachment != NULL) {
        for (i = 0; i < 10; ++i) {
            if ((uint32_t)pet->pet.skills[i] - 0x22c4u < 4u) break;
        }
        skill = i == 10 ? -1 : cg_tech_find_index(context->techs, pet->pet.skills[i]);
        if (skill < 0) {
            result_message = 1305;
        } else if ((uint32_t)recipient->state.integers[3] - 1u < 3u ||
            context->map_blocked(context->context, recipient->state.integers[3],
                                    recipient->state.integers[4])) {
            result_message = 1308;
        } else {
            if (attachment->item.fields[63] != 0 && attachment->item.fields[16] != 0 &&
                context->item_recovered == NULL) return -1;
            detached = *attachment;
            cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
            destination = cg_character_pool_add_inventory(pool, recipient_number, context->maximum_items, &detached);
            if (destination < 0 || destination >= context->maximum_items) {
                cg_character_pool_set_pet_mail_attachment(pool, pet_number, item_number);
                result_message = 1307;
            } else {
                if (attachment->item.fields[63] != 0 && attachment->item.fields[16] != 0) {
                    context->item_recovered(context->recovery_context == NULL ? context->context :
                                                context->recovery_context, recipient, item_number);
                }
                cg_character_pool_set_pet_mail_attachment(pool, pet_number, -1);
                context->inventory_updated(notifications, recipient, destination);
                attachment = cg_item_pool_get(pool->item_access.items, item_number);
                context->item_audit(context->context, recipient, pet,
                                    attachment == NULL ? -1 : attachment->item.fields[0],
                                    guild ? "gpm_getitem" : "pm_getitem");
                result_message = 1305;
            }
        }
    }
    if (item_number != -1) {
        attachment = cg_item_pool_get(pool->item_access.items, item_number);
        item_image = attachment == NULL ? -1 : attachment->item.fields[1];
    }
    context->history(notifications, recipient, sender_index, message, pet, item_image);
    if (result_message != -1) context->message(notifications, recipient, result_message, pet, item_number);
    release_owned_pet_mail(pool, pet);
    pet->pet.fields[64] = walk_signed_coordinate((uint32_t)pet->pet.fields[64] + 1u);
    pet->pet.fields[57] = -1;
    context->completed(context->context, pet, message);
    return 1;
}

int cg_character_pool_move_mail_pet(cg_character_pool *pool, int pet_number,
                                        const int32_t destination[4],
                                        const cg_character_pet_mail_move_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    const cg_map_file *map;
    const cg_map_object *object;
    int moved;

    if (pet == NULL || context == NULL || context->maps == NULL || context->removed == NULL ||
        context->arrived == NULL || destination == NULL || pool->objects == NULL ||
        pet->pet.fields[0] != 3 || pet->pet.fields[56] == 0) return -1;
    object = cg_map_objects_get(pool->objects, pet->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != pet_number) return 0;
    map = cg_map_registry_find(context->maps, (unsigned)destination[0], destination[1]);
    if (map == NULL || destination[2] < 0 || destination[3] < 0 ||
        destination[2] >= map->width || destination[3] >= map->height) return 0;
    context->removed(context->context, object);
    pet->pet.fields[3] = destination[0];
    pet->pet.fields[4] = destination[1];
    pet->pet.fields[5] = destination[2];
    pet->pet.fields[6] = destination[3];
    moved = cg_map_objects_move(pool->objects, pet->map_object, (unsigned)destination[0],
                                destination[1], destination[2], destination[3]);
    context->arrived(context->context, pet);
    return moved;
}

int cg_character_pool_mail_near_position(cg_character_pool *pool, int recipient_number,
                                            const cg_character_pet_mail_near_context *context,
                                            int32_t position[2])
{
    cg_character_runtime *recipient = cg_character_pool_get(pool, recipient_number);
    const cg_map_file *map;
    uint32_t value;
    uint64_t product;
    int32_t pending[2];
    int i;
    int axis;

    if (recipient == NULL || recipient->state.integers[0] != 1 || context == NULL ||
        context->maps == NULL || context->tiles == NULL || context->random == NULL || position == NULL) return -1;
    map = cg_map_registry_find(context->maps, (unsigned)recipient->state.integers[3], recipient->state.integers[4]);
    for (i = 0; i < 10; ++i) {
        for (axis = 0; axis < 2; ++axis) {
            do {
                if (!context->random(context->context, &value)) return -1;
                product = (uint64_t)value * 3u;
            } while ((uint32_t)product == 0);
            pending[axis] = walk_signed_coordinate((uint32_t)recipient->state.integers[5 + axis] - 1u +
                                                    (uint32_t)(product >> 32));
        }
        if (cg_map_cell_walkable(map, context->tiles, pending[0], pending[1], -1)) break;
        pending[0] = recipient->state.integers[5];
        pending[1] = recipient->state.integers[6];
    }
    memcpy(position, pending, sizeof(pending));
    return 1;
}

int cg_character_pool_arrive_pet_mail(cg_character_pool *pool, int pet_number, int recipient_number,
                                        const cg_character_pet_mail_arrival_context *context)
{
    cg_character_runtime *recipient = cg_character_pool_get(pool, recipient_number);
    int32_t destination[4];

    if (recipient == NULL || context == NULL || context->near == NULL ||
        context->move == NULL || context->delivery == NULL) return -1;
    destination[0] = recipient->state.integers[3];
    destination[1] = recipient->state.integers[4];
    if (cg_character_pool_mail_near_position(pool, recipient_number, context->near, destination + 2) != 1) return -1;
    if (cg_character_pool_move_mail_pet(pool, pet_number, destination, context->move) < 0) return -1;
    return cg_character_pool_deliver_pet_mail(pool, pet_number, recipient_number, context->delivery);
}

int cg_character_pool_step_pet_mail(cg_character_pool *pool, int number, uint32_t now,
                                    const cg_character_pet_mail_tick_context *context)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, number);
    cg_character_runtime *player;
    const cg_character_pet_mail_message *message;
    if (pet != NULL && pet->pet.fields[56] == 3) {
        cg_character_pet_mail_wait_context waiting = {0};
        waiting.current_time = now;
        return cg_character_pool_wait_pet_mail(pool, number, NULL, &waiting);
    }
    if (pet == NULL || context == NULL || context->player == NULL) return -1;
    player = NULL;
    if (pet->pet.fields[56] >= 1 && pet->pet.fields[56] <= 2) {
        if (context->waiting == NULL) return -1;
        cg_character_pet_mail_wait_context waiting = *context->waiting;
        waiting.current_time = now;
        message = owned_pet_mail(pool, pet);
        if (message != NULL) {
            player = context->player(context->context, pool, message->recipient_cdkey,
                                        message->recipient_registration);
        }
        return cg_character_pool_wait_pet_mail(pool, number, player, &waiting);
    } else if (pet->pet.fields[56] >= 4 && pet->pet.fields[56] <= 7) {
        if (context->returning == NULL) return -1;
        cg_character_pet_mail_return_context returning = *context->returning;
        returning.current_time = now;
        player = context->player(context->context, pool, pet->pet.strings[3], pet->pet.fields[48]);
        return cg_character_pool_return_pet_mail(pool, number, player, &returning);
    }
    return 0;
}

int cg_character_pool_tick_pet_mail(cg_character_pool *pool, const int32_t current_time[2],
                                        const cg_character_pet_mail_tick_context *context)
{
    cg_character_pet_slot *pet;
    size_t i;
    int number;
    int result;

    if (pool == NULL || current_time == NULL) return -1;
    for (i = 0; i < pool->pet_capacity; ++i) {
        if (!pool->pet_used[i]) continue;
        number = (int)(pool->pet_base + i);
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet == NULL || !pet->mail_watch) continue;
        int mode = pet->pet.fields[56];
        if (mode != 3 && (context == NULL || context->player == NULL ||
            (mode >= 1 && mode <= 2 && context->waiting == NULL) ||
            (mode >= 4 && mode <= 7 && context->returning == NULL))) continue;
        if (!character_handler_due(pet->pet.fields[40], pet->work_770, current_time)) continue;
        result = cg_character_pool_step_pet_mail(pool, number, (uint32_t)current_time[0], context);
        if (result < 0) return -1;
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet != NULL && pet->mail_watch) {
            pet->work_770[0] = current_time[0];
            pet->work_770[1] = current_time[1];
        }
    }
    return 1;
}

int cg_character_pool_restore_ground_pet(cg_character_pool *pool, const cg_character_pet_ground_record *record,
                                            const cg_character_ground_pet_restore_context *context)
{
    cg_character_pet_slot pending = {0};
    cg_character_pet_slot *pet;
    const cg_map_file *map;
    int fields[12] = {0};
    int number;
    int object;
    size_t i;
    uint64_t timestamp;

    if (pool == NULL || pool->objects == NULL || record == NULL || record->pet.fields[0] != 3 ||
        context == NULL || context->maps == NULL || context->tiles == NULL || context->stats == NULL ||
        context->suits == NULL || context->limits == NULL) return -1;
    map = cg_map_registry_find(context->maps, (unsigned)record->group, record->floor);
    if (!cg_map_cell_walkable(map, context->tiles, record->x, record->y, -1)) return -1;
    number = acquire_pet_number(pool);
    if (number < 0) return -1;
    pending.present = 1;
    pending.pet = record->pet;
    pending.number = number;
    pending.owner_number = -1;
    pending.map_object = -1;
    pending.work_784 = 1;
    pending.work_850 = 1;
    pending.mail_attachment_number = -1;
    pending.equipment_numbered = pool->item_slots_owned;
    pending.mail_watch = pending.pet.fields[56] != 0;
    for (i = 0; i < 5; ++i) pending.equipment_numbers[i] = -1;
    fields[0] = 1;
    fields[1] = number;
    fields[2] = record->group;
    fields[3] = record->x;
    fields[4] = record->y;
    fields[5] = record->floor;
    timestamp = (uint64_t)record->created;
    fields[10] = walk_signed_coordinate((uint32_t)timestamp);
    fields[11] = walk_signed_coordinate((uint32_t)(timestamp >> 32));
    object = cg_map_objects_add(pool->objects, fields);
    if (object < 0) {
        release_pet_number(pool, number);
        return -1;
    }
    pending.map_object = object;
    if (!cg_character_pool_store_pet(pool, &pending)) {
        cg_map_objects_remove(pool->objects, object);
        release_pet_number(pool, number);
        return -1;
    }
    pet = cg_character_pool_pet_by_number(pool, number);
    if (!cg_character_pet_recalculate(pet, context->stats, context->suits, context->limits, NULL, 0, NULL)) {
        cg_character_pool_release_stored_pet(pool, number);
        return -1;
    }
    return number;
}

static int restore_house_pet_equipment(cg_character_pool *pool, cg_character_pet_slot *pet,
                                       const cg_character_pet_slot *saved)
{
    memcpy(pet->equipment, saved->equipment, sizeof(pet->equipment));
    pet->equipment_weight = saved->equipment_weight;
    if (!pet->equipment_numbered) return 1;
    for (size_t i = 0; i < 5; ++i) {
        cg_character_inventory_entry *entry;
        int number;

        if (!saved->equipment[i].present) continue;
        number = cg_item_pool_reserve(pool->item_access.items);
        if (number < 0) return 0;
        entry = cg_item_pool_entry(pool->item_access.items, number);
        if (entry == NULL) {
            cg_item_pool_cancel(pool->item_access.items, number);
            return 0;
        }
        *entry = saved->equipment[i];
        entry->number = number;
        entry->item.pool = 20;
        entry->item.place = 2000 + (int)i;
        pet->equipment_numbers[i] = number;
        pet->equipment[i] = *entry;
        cg_item_pool_set_owner(pool->item_access.items, number, pet->number);
    }
    return 1;
}

int cg_character_pool_load_house_pets(cg_character_pool *pool, int number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pending;

    if (owner == NULL || owner->source == NULL) return 0;
    if (owner->house_pets != NULL) return 1;
    pending = calloc(5, sizeof(*pending));
    if (pending == NULL) return 0;
    if (!cg_character_house_pets_load(owner->source->pets, pending) ||
        !cg_character_house_pets_load_equipment(owner->source->items, pending)) {
        free(pending);
        return 0;
    }
    owner->house_pets = pending;
    return 1;
}

int cg_character_pool_restore_house_pets(cg_character_pool *pool, int number, int floor, uint32_t now,
                                    const cg_character_ground_pet_restore_context *context,
                                    void (*restored)(void *, const cg_map_object *), void *notification_context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int placed[5] = {-1, -1, -1, -1, -1};

    if (owner == NULL || floor <= 0 || context == NULL ||
        !cg_character_pool_load_house_pets(pool, number)) return 0;
    for (size_t i = 0; i < 5; ++i) {
        const cg_character_pet_slot *pet = owner->house_pets + i;
        cg_character_pet_ground_record record;
        cg_character_pet_slot *ground_pet;

        if (!pet->present || pet->pet.fields[56] != 0) continue;
        record.pet = pet->pet;
        record.group = 3;
        record.floor = floor;
        record.x = pet->pet.fields[71];
        record.y = pet->pet.fields[72];
        record.created = now;
        record.pet.fields[0] = 3;
        record.pet.fields[3] = 3;
        record.pet.fields[4] = floor;
        record.pet.fields[5] = record.x;
        record.pet.fields[6] = record.y;
        placed[i] = cg_character_pool_restore_ground_pet(pool, &record, context);
        ground_pet = cg_character_pool_pet_by_number(pool, placed[i]);
        if (ground_pet == NULL || !restore_house_pet_equipment(pool, ground_pet, pet) ||
            !cg_character_pet_recalculate(ground_pet, context->stats, context->suits, context->limits, NULL, 0, NULL)) {
            for (size_t rollback = 0; rollback <= i; ++rollback) {
                if (placed[rollback] >= 0) cg_character_pool_release_stored_pet(pool, placed[rollback]);
            }
            return 0;
        }
    }
    for (size_t i = 0; i < 5; ++i) {
        const cg_character_pet_slot *pet;

        if (placed[i] < 0) continue;
        owner->house_pets[i].present = 0;
        pet = cg_character_pool_get_pet(pool, placed[i]);
        if (restored != NULL && pet != NULL) {
            restored(notification_context, cg_map_objects_get(pool->objects, pet->map_object));
        }
    }
    return 1;
}

int cg_character_pool_ground_pet_record(cg_character_pool *pool, int pet_number,
                                            cg_character_pet_ground_record *out)
{
    const cg_character_pet_slot *pet = cg_character_pool_get_pet(pool, pet_number);
    const cg_map_object *object;
    cg_character_pet_ground_record pending;
    uint64_t timestamp;

    if (pet == NULL || out == NULL || pet->pet.fields[0] != 3 ||
        pet->pet.fields[70] == 3 || pet->owner_number != -1) return 0;
    object = cg_map_objects_get(pool->objects, pet->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != pet_number) return 0;
    pending.pet = pet->pet;
    pending.group = object->fields[2];
    pending.floor = object->fields[5];
    pending.x = object->fields[3];
    pending.y = object->fields[4];
    timestamp = (uint64_t)(uint32_t)object->fields[10] | (uint64_t)(uint32_t)object->fields[11] << 32;
    pending.created = timestamp <= INT64_MAX ? (int64_t)timestamp : -1 - (int64_t)(UINT64_MAX - timestamp);
    *out = pending;
    return 1;
}

int cg_character_pool_restore_ground_pet_text(cg_character_pool *pool, const char *text,
                                                const cg_character_pet *defaults,
                                                const cg_character_ground_pet_restore_context *context)
{
    cg_character_pet_ground_record record;

    if (!cg_character_pet_ground_decode(text, defaults, &record)) return -1;
    return cg_character_pool_restore_ground_pet(pool, &record, context);
}

int cg_character_pool_export_ground_pets(cg_character_pool *pool, int guild,
                                            int (*emit)(void *context, const char *text, size_t length),
                                            void *context)
{
    cg_character_pet_ground_record record;
    const cg_map_object *object;
    const cg_character_pet_slot *pet;
    char text[4352];
    size_t capacity;
    size_t length;
    size_t i;

    if (pool == NULL || pool->objects == NULL || (guild != 0 && guild != 1) || emit == NULL) return 0;
    capacity = cg_map_objects_capacity(pool->objects);
    for (i = 0; i < capacity; ++i) {
        object = cg_map_objects_get(pool->objects, (int)i);
        if (object == NULL || object->fields[0] != 1 || object->fields[2] == 3 ||
            (object->fields[2] == 2) != guild) continue;
        pet = cg_character_pool_get_pet(pool, object->fields[1]);
        if (pet == NULL || pet->pet.fields[0] != 3 || pet->pet.fields[70] == 3) continue;
        if (!cg_character_pool_ground_pet_record(pool, pet->number, &record) ||
            !cg_character_pet_ground_encode(&record, text, sizeof(text), &length) ||
            !emit(context, text, length)) return 0;
    }
    return 1;
}

static int pet_mail_record_name(const char name[32], char output[64])
{
    size_t i;
    size_t used = 0;

    if (memchr(name, '\0', 32) == NULL) return 0;
    for (i = 0; name[i] != '\0'; ++i) {
        unsigned char value = (unsigned char)name[i];
        char escaped = value == '\n' ? 'n' : value == ',' ? 'c' :
                        value == '|' ? 'z' : value == '\\' ? 'y' : '\0';

        if (value >= 0x80) {
            if (name[i + 1] == '\0') return 0;
            output[used++] = name[i++];
            output[used++] = name[i];
        } else if (escaped != '\0') {
            output[used++] = '\\';
            output[used++] = escaped;
        } else output[used++] = (char)value;
    }
    output[used] = '\0';
    return 1;
}

static void pet_mail_record_unescape(char *text)
{
    size_t read = 0;
    size_t used = 0;

    while (text[read] != '\0') {
        unsigned char value = (unsigned char)text[read++];

        if (value >= 0x80) {
            text[used++] = (char)value;
            if (text[read] == '\0') break;
            text[used++] = text[read++];
        } else if (value == '\\') {
            char escaped = text[read];

            if (escaped == '\0') break;
            ++read;
            if (escaped == 'n') text[used++] = '\n';
            else if (escaped == 'c') text[used++] = ',';
            else if (escaped == 'z') text[used++] = '|';
            else if (escaped == 'y') text[used++] = '\\';
        } else text[used++] = (char)value;
    }
    text[used] = '\0';
}

int cg_character_pet_mail_record_encode(int index, const cg_character_pet_mail_message *message,
                                        char *output, size_t capacity, size_t *length)
{
    char recipient[64];
    char sender[64];
    char pending[2048];
    int32_t flags;
    int written;

    if (index < 0 || message == NULL || output == NULL || length == NULL ||
        memchr(message->text, '\0', sizeof(message->text)) == NULL ||
        memchr(message->recipient_cdkey, '\0', sizeof(message->recipient_cdkey)) == NULL ||
        memchr(message->sender_cdkey, '\0', sizeof(message->sender_cdkey)) == NULL ||
        !pet_mail_record_name(message->recipient_name, recipient) ||
        !pet_mail_record_name(message->sender_name, sender)) return 0;
    flags = walk_signed_coordinate(message->flags);
    written = snprintf(pending, sizeof(pending), "%d|%u|%d|%s|%s|%s|%s|%s|\n",
                        index, (unsigned)(uint32_t)message->created, (int)flags, message->text,
                        message->recipient_cdkey, recipient, message->sender_cdkey, sender);
    if (written < 0 || (size_t)written >= sizeof(pending) || (size_t)written >= capacity) return 0;
    memcpy(output, pending, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_character_pet_mail_record_decode(const char *text, int *index, cg_character_pet_mail_message *out)
{
    cg_character_pet_mail_message pending = {0};
    char buffer[2048];
    char *fields[8];
    char *field;
    char *next;
    size_t length;
    size_t i;
    int position;

    if (text == NULL || index == NULL || out == NULL) return 0;
    length = strlen(text);
    if (length >= sizeof(buffer)) return 0;
    memcpy(buffer, text, length + 1);
    field = buffer;
    for (i = 0; i < 8; ++i) {
        fields[i] = field;
        next = strchr(field, '|');
        if (next == NULL) return 0;
        *next++ = '\0';
        field = next;
    }
    position = atoi(fields[0]);
    if (position < 0) return 0;
    pending.created = atoi(fields[1]);
    pending.flags = (uint32_t)atoi(fields[2]);
    length = strlen(fields[3]);
    if (length >= sizeof(pending.text)) length = sizeof(pending.text) - 1;
    memcpy(pending.text, fields[3], length);
    length = strlen(fields[4]);
    if (length >= sizeof(pending.recipient_cdkey)) length = sizeof(pending.recipient_cdkey) - 1;
    memcpy(pending.recipient_cdkey, fields[4], length);
    pet_mail_record_unescape(fields[5]);
    length = strlen(fields[5]);
    if (length >= sizeof(pending.recipient_name)) length = sizeof(pending.recipient_name) - 1;
    memcpy(pending.recipient_name, fields[5], length);
    length = strlen(fields[6]);
    if (length >= sizeof(pending.sender_cdkey)) length = sizeof(pending.sender_cdkey) - 1;
    memcpy(pending.sender_cdkey, fields[6], length);
    pet_mail_record_unescape(fields[7]);
    length = strlen(fields[7]);
    if (length >= sizeof(pending.sender_name)) length = sizeof(pending.sender_name) - 1;
    memcpy(pending.sender_name, fields[7], length);
    *index = position;
    *out = pending;
    return 1;
}

int cg_character_pool_export_pet_mail(const cg_character_pool *pool,
                                        int (*emit)(void *context, const char *text, size_t length),
                                        void *context)
{
    char text[2048];
    size_t length;
    size_t i;

    if (pool == NULL || emit == NULL) return 0;
    for (i = 0; i < pool->pet_mail_capacity; ++i) {
        if (!pool->pet_mail[i].active) continue;
        if (!cg_character_pet_mail_record_encode((int)i, pool->pet_mail + i, text, sizeof(text), &length) ||
            !emit(context, text, length)) return 0;
    }
    return 1;
}

int cg_character_pool_approach_mail_owner(void *context, cg_character_pet_slot *pet,
                                            cg_character_runtime *owner, int *walk_result)
{
    static const int directions[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}};
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    const cg_character_pet_mail_approach_context *binding = context;
    const cg_map_file *map;
    int32_t dx;
    int32_t dy;
    int32_t x;
    int32_t y;
    int direction;
    int candidates[3];
    int column;
    int row;
    int i;

    if (binding == NULL || binding->maps == NULL || binding->tiles == NULL || binding->step == NULL ||
        pet == NULL || owner == NULL || walk_result == NULL ||
        cg_character_pool_get_pet(binding->step->pool, pet->number) != pet ||
        cg_character_pool_get(binding->step->pool, owner->number) != owner) return 0;
    if (pet->pet.fields[4] != owner->state.integers[4]) return 0;
    dx = walk_signed_coordinate((uint32_t)owner->state.integers[5] - (uint32_t)pet->pet.fields[5]);
    dy = walk_signed_coordinate((uint32_t)owner->state.integers[6] - (uint32_t)pet->pet.fields[6]);
    column = dx < 0 ? 0 : dx == 0 ? 1 : 2;
    row = dy < 0 ? 0 : dy == 0 ? 1 : 2;
    direction = directions[row][column];
    if (direction == -1) return 0;
    map = cg_map_registry_find(binding->maps, (unsigned)pet->pet.fields[3], pet->pet.fields[4]);
    if ((direction & 1) != 0) {
        candidates[0] = (direction + 7) & 7;
        candidates[1] = (direction + 1) & 7;
        candidates[2] = direction;
        for (i = 0; i < 3; ++i) {
            x = walk_signed_coordinate((uint32_t)pet->pet.fields[5] + (uint32_t)offsets[candidates[i]][0]);
            y = walk_signed_coordinate((uint32_t)pet->pet.fields[6] + (uint32_t)offsets[candidates[i]][1]);
            if (!cg_map_cell_walkable(map, binding->tiles, x, y, -1)) candidates[i] = -1;
        }
        if (candidates[0] >= 0) {
            if ((candidates[1] | candidates[2]) < 0) direction = candidates[0];
        } else direction = candidates[1] < 0 ? -2 : candidates[1];
    } else {
        x = walk_signed_coordinate((uint32_t)pet->pet.fields[5] + (uint32_t)offsets[direction][0]);
        y = walk_signed_coordinate((uint32_t)pet->pet.fields[6] + (uint32_t)offsets[direction][1]);
        if (!cg_map_cell_walkable(map, binding->tiles, x, y, -1)) return 0;
    }
    *walk_result = cg_character_pool_pet_walk_step(binding->step, pet, direction);
    return 1;
}

static int addressbook_find(const cg_character_runtime *owner, const cg_character_runtime *target)
{
    size_t i;

    for (i = 0; i < 60; ++i) {
        const cg_character_addressbook_entry *entry = owner->addressbook + i;

        if (entry->present && entry->registration == target->state.integers[49] &&
            memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) != NULL &&
            strcmp(entry->cdkey, target->state.cdkey) == 0) return (int)i;
    }
    return -1;
}

static int addressbook_has_space(const cg_character_runtime *character)
{
    for (size_t i = 0; i < 60; ++i) {
        if (!character->addressbook[i].present) return 1;
    }
    return 0;
}

int cg_character_pool_addressbook_candidate(cg_character_pool *pool, int number)
{
    const cg_character_runtime *owner = cg_character_pool_get(pool, number);
    if (owner == NULL || owner->work_784 != 1 || !addressbook_has_space(owner)) return -1;
    for (size_t i = 0; i < pool->player_capacity; ++i) {
        const cg_character_runtime *target = cg_character_pool_get(pool, (int)i);
        if (target != NULL && target != owner && target->state.integers[0] == 1 && target->work_784 == 1 &&
            addressbook_has_space(target) && addressbook_find(owner, target) < 0 && addressbook_find(target, owner) < 0)
            return (int)i;
    }
    return -1;
}

static int addressbook_create(const cg_character_runtime *owner, const cg_character_runtime *target,
                                int32_t server, cg_character_addressbook_entry *out)
{
    cg_character_addressbook_entry pending = {0};
    const cg_character_snapshot *source;
    int32_t sequence = 0;
    uint32_t next;
    size_t i;

    if (target->source == NULL || target->source->character == NULL ||
        memchr(target->state.cdkey, '\0', sizeof(target->state.cdkey)) == NULL ||
        memchr(target->state.name, '\0', sizeof(target->state.name)) == NULL ||
        memchr(target->state.own_title, '\0', sizeof(target->state.own_title)) == NULL) return 0;
    source = target->source->character;
    if (source->count != 431 || source->values == NULL) return 0;
    for (i = 0; i < 60; ++i) {
        if (owner->addressbook[i].present && owner->addressbook[i].sequence > sequence) {
            sequence = owner->addressbook[i].sequence;
        }
    }
    next = (uint32_t)sequence + 1u;
    pending.sequence = next <= INT32_MAX ? (int32_t)next : -1 - (int32_t)(UINT32_MAX - next);
    pending.present = 1;
    pending.level = target->state.integers[8];
    pending.image = target->state.integers[53];
    pending.registration = target->state.integers[49];
    pending.online_server = server;
    memcpy(pending.cdkey, target->state.cdkey, sizeof(pending.cdkey));
    memcpy(pending.name, target->state.name, sizeof(pending.name));
    memcpy(pending.own_title, target->state.own_title, sizeof(pending.own_title));
    pending.guild_id = target->state.guild_id;
    pending.guild_title_id = target->state.guild_title_id;
    *out = pending;
    return 1;
}

int cg_character_pool_fill_addressbook(cg_character_pool *pool, int number, int32_t server, uint64_t *registration_order)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int written = 0;

    if (owner == NULL || owner->state.integers[0] != 1 || registration_order == NULL) return -1;
    for (size_t i = 0; i < pool->player_capacity && written < 60; ++i) {
        const cg_character_runtime *target = pool->entries + i;
        cg_character_addressbook_entry card;
        if (!target->active || target == owner || target->work_784 != 1 || target->state.integers[0] != 1) continue;
        if (!addressbook_create(owner, target, server, &card)) continue;
        if (*registration_order == UINT64_MAX) return -1;
        card.registration_order = ++*registration_order;
        owner->addressbook[written++] = card;
    }
    return written;
}

int cg_character_pool_exchange_addressbook(cg_character_pool *pool, int number, int target_number,
                                            const cg_character_addressbook_exchange_context *context)
{
    static const int directions[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}};
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *target = cg_character_pool_get(pool, target_number);
    cg_character_addressbook_entry pending;
    int owner_slot;
    int target_slot;
    int owner_has;
    int target_has;

    if (owner == NULL || context == NULL || context->registered == NULL || context->updated == NULL ||
        context->message == NULL || context->action == NULL || context->sound == NULL) return -1;
    if (target == NULL) {
        context->message(context->context, owner, 1284, NULL);
        return 0;
    }
    for (target_slot = 0; target_slot < 60 && target->addressbook[target_slot].present; ++target_slot) {}
    if (target_slot == 60) {
        context->message(context->context, owner, 1284, NULL);
        return 0;
    }
    for (owner_slot = 0; owner_slot < 60 && owner->addressbook[owner_slot].present; ++owner_slot) {}
    if (owner_slot == 60) {
        context->message(context->context, owner, 1283, NULL);
        return 0;
    }
    if (memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) == NULL ||
        memchr(target->state.cdkey, '\0', sizeof(target->state.cdkey)) == NULL) return -1;
    owner_has = addressbook_find(owner, target);
    target_has = addressbook_find(target, owner);
    if (owner_has == -1) {
        if (!addressbook_create(owner, target, context->server_number, &pending)) return -1;
        owner->addressbook[owner_slot] = pending;
        context->registered(context->context, owner, owner_slot);
        context->message(context->context, owner, target_has == -1 ? 1281 : 1291, pending.name);
        context->updated(context->context, owner, owner_slot);
        if (target_has != -1) context->message(context->context, target, 1293, owner->state.name);
    } else context->message(context->context, owner, 1292, target->state.name);
    if (target_has == -1) {
        if (!addressbook_create(target, owner, context->server_number, &pending)) return -1;
        target->addressbook[target_slot] = pending;
        context->registered(context->context, target, target_slot);
        context->message(context->context, target, owner_has == -1 ? 1281 : 1291, owner->state.name);
        context->updated(context->context, target, target_slot);
    }
    if (owner->state.integers[4] == target->state.integers[4]) {
        int dx = owner->state.integers[5] < target->state.integers[5] ? 0 :
                    owner->state.integers[5] != target->state.integers[5] ? 2 : 1;
        int dy = owner->state.integers[6] < target->state.integers[6] ? 0 :
                    owner->state.integers[6] != target->state.integers[6] ? 2 : 1;
        int direction = directions[dy][dx];

        if (direction != -1) {
            cg_character_runtime *actors[2] = {target, owner};
            size_t i;

            target->state.integers[7] = direction;
            for (i = 0; i < 2; ++i) {
                uint32_t image = (uint32_t)actors[i]->state.integers[2];
                int action = image - 100000u < 1000u || image - 105000u < 1801u ? 16 : 31;

                context->action(context->context, actors[i], action);
                actors[i]->work_77c = action;
            }
        }
    }
    context->sound(context->context, owner, 8);
    context->sound(context->context, target, 8);
    return 1;
}

int cg_character_pool_addressbook_candidates(cg_character_pool *pool, int number, size_t *count, int *found)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_map_object *object;
    unsigned direction;
    int x;
    int y;
    size_t i;
    size_t scanned = 0;

    if (owner == NULL || pool->objects == NULL || count == NULL || found == NULL) return -1;
    *count = 0;
    *found = 0;
    for (i = 0; i < 60 && owner->addressbook[i].present; ++i) {}
    if (i == 60) return 0;
    if (memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) == NULL) return -1;
    for (i = 0; i < 10; ++i) owner->addressbook_targets[i] = -1;
    direction = (uint32_t)owner->state.integers[7] & 7u;
    x = walk_signed_coordinate((uint32_t)owner->state.integers[5] + (uint32_t)offsets[direction][0]);
    y = walk_signed_coordinate((uint32_t)owner->state.integers[6] + (uint32_t)offsets[direction][1]);
    object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3],
                                    owner->state.integers[4], x, y);
    while (object != NULL && scanned++ < 20) {
        cg_character_runtime *candidate = object->fields[0] == 1 ?
                                                cg_character_pool_get(pool, object->fields[1]) : NULL;

        if (candidate != NULL && candidate != owner && candidate->state.integers[0] == 1) {
            *found = 1;
            if (candidate->work_698 == 0 && (candidate->other_flags & 0x40u) == 0 &&
                (candidate->state.data_flags & 0x40u) != 0) {
                for (i = 0; i < 60 && candidate->addressbook[i].present; ++i) {}
                if (i != 60) {
                    if (memchr(candidate->state.cdkey, '\0', sizeof(candidate->state.cdkey)) == NULL) return -1;
                    if (addressbook_find(owner, candidate) == -1 || addressbook_find(candidate, owner) == -1) {
                        owner->addressbook_targets[(*count)++] = candidate->number;
                        if (*count == 7) break;
                    }
                }
            }
        }
        object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                        cg_map_objects_get(pool->objects, (int)object->next);
    }
    return 1;
}

int cg_character_pool_addressbook_selection(cg_character_pool *pool, int number, int index, int *target)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *candidate;

    if (owner == NULL || target == NULL) return -1;
    if ((uint32_t)index - 1u >= 10u) return 0;
    candidate = cg_character_pool_get(pool, owner->addressbook_targets[index - 1]);
    if (candidate == NULL || candidate->work_698 != 0 ||
        (candidate->state.data_flags & 0x40u) == 0 || party_member_distance(owner, candidate) >= 2 ||
        candidate->work_784 != 1 || owner->work_784 != 1) return 0;
    *target = candidate->number;
    return 1;
}

int cg_character_pool_find_profile_contact(cg_character_pool *pool, int number, int target_number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *target = cg_character_pool_get(pool, target_number);
    size_t i;

    if (owner == NULL || target == NULL ||
        memchr(target->state.cdkey, '\0', sizeof(target->state.cdkey)) == NULL) return -1;
    for (i = 0; i < 20; ++i) {
        const cg_character_addressbook_entry *entry = owner->profile_contacts + i;

        if (entry->registration == target->state.integers[49] &&
            memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) != NULL &&
            strcmp(entry->cdkey, target->state.cdkey) == 0) return (int)i;
    }
    return -1;
}

int cg_character_pool_set_profile_contact(cg_character_pool *pool, int number, int target_number,
                                            int slot, int32_t server_number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *target = cg_character_pool_get(pool, target_number);
    cg_character_addressbook_entry pending;

    if (owner == NULL || target == NULL || (unsigned)slot >= 20u ||
        !addressbook_create(owner, target, server_number, &pending)) return 0;
    pending.sequence = 0;
    owner->profile_contacts[slot] = pending;
    return 1;
}

int cg_character_pool_register_profile(cg_character_pool *pool, int number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    size_t attempt;

    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if ((unsigned)owner->work_4250 < pool->capacity &&
        pool->profile_numbers[owner->work_4250] == number + 1) return owner->work_4250;
    for (attempt = 0; attempt < pool->capacity; ++attempt) {
        size_t slot = pool->profile_cursor;

        if (slot >= pool->capacity) slot = 0;
        pool->profile_cursor = slot + 1;
        if (pool->profile_numbers[slot] != 0) continue;
        pool->profile_numbers[slot] = number + 1;
        owner->work_4250 = (int)slot;
        owner->work_4254 = 0;
        memset(owner->profile_fields, 0, sizeof(owner->profile_fields));
        owner->profile_text[0][0] = '\0';
        owner->profile_text[1][0] = '\0';
        owner->profile_text[2][0] = '\0';
        owner->profile_description[0] = '\0';
        memset(owner->profile_contacts, 0, sizeof(owner->profile_contacts));
        return (int)slot;
    }
    return -1;
}

int cg_character_pool_unregister_profile(cg_character_pool *pool, int number)
{
    return cg_character_pool_close_profile(pool, number, NULL, NULL);
}

int cg_character_pool_close_profile(cg_character_pool *pool, int number,
                                    void (*removed)(void *context, cg_character_runtime *recipient,
                                                        const cg_character_runtime *departing),
                                    void *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    size_t index;

    if (owner == NULL || (unsigned)owner->work_4250 >= pool->capacity ||
        pool->profile_numbers[owner->work_4250] != number + 1 ||
        memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) == NULL) return 0;
    for (index = 0; index < pool->capacity; ++index) {
        cg_character_runtime *recipient;
        size_t slot;

        if (pool->profile_numbers[index] == 0) continue;
        recipient = cg_character_pool_get(pool, pool->profile_numbers[index] - 1);
        if (recipient == NULL) continue;
        for (slot = 0; slot < 20; ++slot) {
            cg_character_addressbook_entry *entry = recipient->profile_contacts + slot;

            if (entry->registration == owner->state.integers[49] &&
                memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) != NULL &&
                strcmp(entry->cdkey, owner->state.cdkey) == 0) {
                memset(entry, 0, sizeof(*entry));
                if (removed != NULL) removed(context, recipient, owner);
            }
        }
    }
    if (owner->work_4254 != 0 && pool->profile_categories != NULL && pool->about_categories != NULL) {
        profile_adjust_counts(pool, owner, 0);
        owner->work_4254 = 0;
    }
    pool->profile_numbers[owner->work_4250] = 0;
    return 1;
}

cg_character_runtime *cg_character_pool_profile_player(cg_character_pool *pool, int index, const char *name)
{
    cg_character_runtime *owner;
    int number;

    if (pool == NULL || name == NULL || (unsigned)index >= pool->capacity) return NULL;
    number = pool->profile_numbers[index];
    if (number == 0) return NULL;
    owner = cg_character_pool_get(pool, number - 1);
    if (owner == NULL || memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL ||
        strcmp(owner->state.name, name) != 0) return NULL;
    return owner;
}

int cg_character_pool_remove_profile_contact(cg_character_pool *pool, int number, int target_number,
                                                int *reciprocal_removed)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *target = cg_character_pool_get(pool, target_number);
    int slot;

    if (owner == NULL || target == NULL || reciprocal_removed == NULL) return 0;
    *reciprocal_removed = 0;
    slot = cg_character_pool_find_profile_contact(pool, number, target_number);
    if (slot >= 0) memset(owner->profile_contacts + slot, 0, sizeof(*owner->profile_contacts));
    slot = cg_character_pool_find_profile_contact(pool, target_number, number);
    if (slot >= 0) {
        memset(target->profile_contacts + slot, 0, sizeof(*target->profile_contacts));
        *reciprocal_removed = 1;
    }
    return 1;
}

int cg_character_pool_bind_profile_tables(cg_character_pool *pool, cg_profile_table *profile, cg_profile_table *about)
{
    if (pool == NULL || profile == NULL || about == NULL || profile->count == 0 || about->count == 0 ||
        profile->entries == NULL || about->entries == NULL ||
        (pool->profile_categories != NULL && pool->profile_categories != profile) ||
        (pool->about_categories != NULL && pool->about_categories != about)) return 0;
    pool->profile_categories = profile;
    pool->about_categories = about;
    return 1;
}

static void profile_adjust_counts(cg_character_pool *pool, const cg_character_runtime *owner, int add)
{
    cg_profile_adjust_count(pool->profile_categories, owner->profile_fields[0], 0, add);
    cg_profile_adjust_count(pool->profile_categories, owner->profile_fields[1], 1, add);
    cg_profile_adjust_count(pool->about_categories, owner->profile_fields[2], 2, add);
}

int cg_character_pool_set_profile_visibility(cg_character_pool *pool, int number, int32_t value)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL) return -1;
    if (owner->trial < 8 || value == owner->work_4254) return 0;
    if (pool->profile_categories == NULL || pool->about_categories == NULL) return -1;
    profile_adjust_counts(pool, owner, value != 0);
    owner->work_4254 = value;
    return 1;
}

static void profile_copy_text(char *output, size_t capacity, const char *text)
{
    size_t size = strlen(text);
    size_t used = 0;

    if (size < capacity) {
        memcpy(output, text, size + 1);
        return;
    }
    while (used < size) {
        size_t width = (unsigned char)text[used] >= 0x80 ? 2 : 1;

        if (width > capacity - used - 1) break;
        memcpy(output + used, text + used, width);
        used += width;
    }
    output[used] = '\0';
}

int cg_character_pool_update_profile(cg_character_pool *pool, int number, const int32_t fields[3],
                                        const char *const texts[4])
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    char pending[3][30];
    char description[120];
    int counted;
    size_t i;

    if (owner == NULL || fields == NULL || texts == NULL) return -1;
    if (owner->work_4154 > 0) return 0;
    counted = owner->work_4254 != 0 && owner->trial >= 8;
    if (counted && (pool->profile_categories == NULL || pool->about_categories == NULL)) return -1;
    for (i = 0; i < 4; ++i) {
        if (texts[i] == NULL) return -1;
    }
    for (i = 0; i < 3; ++i) profile_copy_text(pending[i], sizeof(pending[i]), texts[i]);
    profile_copy_text(description, sizeof(description), texts[3]);
    if (counted) profile_adjust_counts(pool, owner, 0);
    memcpy(owner->profile_fields, fields, sizeof(owner->profile_fields));
    if (counted) profile_adjust_counts(pool, owner, 1);
    for (i = 0; i < 3; ++i) {
        memcpy(owner->profile_text[i], pending[i], strlen(pending[i]) + 1);
    }
    memcpy(owner->profile_description, description, strlen(description) + 1);
    return 1;
}

cg_character_runtime *cg_character_pool_profile_by_index(cg_character_pool *pool, int index)
{
    int number;

    if (pool == NULL || (unsigned)index >= pool->capacity) return NULL;
    number = pool->profile_numbers[index];
    return number == 0 ? NULL : cg_character_pool_get(pool, number - 1);
}

int cg_character_pool_prepare_chat(cg_character_pool *pool, int number, const char *text,
                                    int color, int volume, int mode, cg_character_chat_request *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_chat_request pending = {0};
    size_t length;

    if (owner == NULL || text == NULL || out == NULL || color < 0 || color > 9 ||
        volume < 1 || volume > 5 || mode < 0 || mode > 2) return 0;
    length = strlen(text);
    if (length == 0 || length > 256) return 0;
    owner->state.integers[65] = volume;
    if (length < 2 || (text[0] != 'D' && text[0] != 'P' && text[0] != 'S')) return 0;
    memcpy(pending.text, text + 2, length - 1);
    pet_mail_record_unescape(pending.text);
    if (pending.text[0] == '\0') return 0;
    pending.color = color;
    pending.volume = volume;
    pending.mode = mode;
    *out = pending;
    return 1;
}

int cg_character_chat_range(const char *text, int volume)
{
    size_t length;
    int emphasis = 0;

    if (text == NULL || volume < 1 || volume > 5) return 0;
    length = strlen(text);
    if (length == 0) return 0;
    if (length >= 3 && text[length - 1] == '.' && text[length - 2] == '.' && text[length - 3] == '.') return -1;
    if (length == 1) emphasis = text[0] == '!';
    else if (length == 2 && text[1] == '!') emphasis = text[0] == '!' ? 2 : 1;
    return 3 + (volume + emphasis - 1) * 2;
}

int cg_character_pool_distribute_chat(cg_character_pool *pool, int number,
                                        const cg_character_chat_request *request,
                                        const cg_character_chat_context *context)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *npc = NULL;
    const cg_map_object *object;
    int party[5] = {-1, -1, -1, -1, -1};
    int range;
    int force;
    int heard = 0;
    int direction;
    int group;
    int floor;
    int origin_x;
    int origin_y;
    int x;
    int y;
    int i;
    int j;

    if (owner == NULL || request == NULL || context == NULL || context->has_handler == NULL ||
        context->deliver == NULL || pool->objects == NULL ||
        memchr(request->text, '\0', sizeof(request->text)) == NULL ||
        request->color < 0 || request->color > 9 || request->mode < 0 || request->mode > 2) return -1;
    range = cg_character_chat_range(request->text, request->volume);
    if (range == 0) return 0;
    force = (owner->other_flags & 2u) != 0;
    if ((force || range != -1) && owner->work_698 != 0 && owner->work_698 != 6 &&
        owner->work_69c >= 0 && context->battle == NULL) return -1;
    group = owner->state.integers[3];
    floor = owner->state.integers[4];
    origin_x = owner->state.integers[5];
    origin_y = owner->state.integers[6];
    if (context->has_handler(context->context, owner)) {
        context->deliver(context->context, owner, owner, request);
    }
    direction = (uint32_t)owner->state.integers[7] & 7u;
    if (!force && range == -1) {
        for (i = 0; i < 2; ++i) {
            x = walk_signed_coordinate((uint32_t)origin_x + (uint32_t)(offsets[direction][0] * i));
            y = walk_signed_coordinate((uint32_t)origin_y + (uint32_t)(offsets[direction][1] * i));
            object = cg_map_objects_first(pool->objects, (unsigned)group, floor, x, y);
            while (object != NULL) {
                int next = object->next == SIZE_MAX || object->next > INT_MAX ? -1 : (int)object->next;
                cg_character_runtime *recipient = object->fields[0] == 1 ?
                                                    cg_character_pool_get(pool, object->fields[1]) : NULL;

                if (recipient != NULL && recipient != owner &&
                    cg_character_pool_can_hear(pool, number, recipient->number, 0)) {
                    if (context->has_handler(context->context, recipient)) {
                        if (owner->state.integers[0] == 1) owner->work_920 = recipient->number;
                        context->deliver(context->context, recipient, owner, request);
                    }
                    if (recipient->state.integers[0] == 1) heard = 1;
                }
                object = next < 0 ? NULL : cg_map_objects_get(pool->objects, next);
            }
        }
        if (heard) owner->state.integers[68] = walk_signed_coordinate((uint32_t)owner->state.integers[68] + 1u);
        return 1;
    }
    if (force) range = 31;
    if (owner->work_82c != 0) {
        for (i = 0; i < 5; ++i) {
            cg_character_runtime *recipient = cg_character_pool_party_member(pool, number, i);

            if (recipient == NULL || recipient == owner) continue;
            if (context->has_handler(context->context, recipient)) {
                if (owner->state.integers[0] == 1) owner->work_920 = recipient->number;
                context->deliver(context->context, recipient, owner, request);
            }
            party[i] = recipient->number;
            heard = 1;
        }
    }
    if (owner->work_698 != 0 && owner->work_698 != 6 && owner->work_69c >= 0) {
        int handled = context->battle(context->context, owner, request, party);

        if (handled < 0) return -1;
        if (handled > 0) goto completed;
    }
    for (i = 0; i < range && npc == NULL; ++i) {
        x = walk_signed_coordinate((uint32_t)origin_x + (uint32_t)(offsets[direction][0] * i));
        y = walk_signed_coordinate((uint32_t)origin_y + (uint32_t)(offsets[direction][1] * i));
        object = cg_map_objects_first(pool->objects, (unsigned)group, floor, x, y);
        while (object != NULL) {
            cg_character_runtime *recipient = object->fields[0] == 1 ?
                                                cg_character_pool_get(pool, object->fields[1]) : NULL;

            if (recipient != NULL && recipient->state.integers[0] != 1 &&
                cg_character_pool_can_hear(pool, number, recipient->number, 0) &&
                context->has_handler(context->context, recipient)) {
                npc = recipient;
                if (owner->state.integers[0] == 1) owner->work_920 = recipient->number;
                context->deliver(context->context, recipient, owner, request);
                break;
            }
            object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                        cg_map_objects_get(pool->objects, (int)object->next);
        }
    }
    for (i = -range / 2; i <= range / 2; ++i) {
        for (j = -range / 2; j <= range / 2; ++j) {
            x = walk_signed_coordinate((uint32_t)origin_x + (uint32_t)i);
            y = walk_signed_coordinate((uint32_t)origin_y + (uint32_t)j);
            object = cg_map_objects_first(pool->objects, (unsigned)group, floor, x, y);
            while (object != NULL) {
                int next = object->next == SIZE_MAX || object->next > INT_MAX ? -1 : (int)object->next;
                cg_character_runtime *recipient = object->fields[0] == 1 ?
                                                    cg_character_pool_get(pool, object->fields[1]) : NULL;
                int duplicate = 0;
                int member;

                for (member = 0; member < 5; ++member) {
                    if (recipient != NULL && party[member] == recipient->number) duplicate = 1;
                }
                if (recipient != NULL && recipient != owner && !duplicate &&
                    cg_character_pool_can_hear(pool, number, recipient->number, force) &&
                    context->has_handler(context->context, recipient)) {
                    if (recipient->state.integers[0] == 1) heard = 1;
                    else if (npc != NULL) {
                        object = next < 0 ? NULL : cg_map_objects_get(pool->objects, next);
                        continue;
                    } else npc = recipient;
                    if (owner->state.integers[0] == 1 && npc != NULL) owner->work_920 = npc->number;
                    context->deliver(context->context, recipient, owner, request);
                }
                object = next < 0 ? NULL : cg_map_objects_get(pool->objects, next);
            }
        }
    }
completed:
    if (heard) owner->state.integers[68] = walk_signed_coordinate((uint32_t)owner->state.integers[68] + 1u);
    owner->state.integers[246] = request->color;
    return 1;
}

cg_character_runtime *cg_character_pool_chat_target(cg_character_pool *pool, const char *name)
{
    size_t i;

    if (pool == NULL || name == NULL) return NULL;
    for (i = 0; i < pool->capacity; ++i) {
        cg_character_runtime *candidate = cg_character_pool_get(pool, (int)i);

        if (candidate != NULL && candidate->state.integers[0] == 1 && candidate->map_object != -1 &&
            candidate->work_784 == 1 && memchr(candidate->state.name, '\0', sizeof(candidate->state.name)) != NULL &&
            strcmp(candidate->state.name, name) == 0) return candidate;
    }
    return NULL;
}

const cg_character_runtime *cg_character_pool_find_identity(cg_character_pool *pool,
                                                            const char *cdkey, int32_t registration)
{
    size_t i;

    if (pool == NULL || cdkey == NULL) return NULL;
    for (i = 0; i < pool->capacity; ++i) {
        const cg_character_runtime *candidate = cg_character_pool_get(pool, (int)i);

        if (candidate != NULL && candidate->state.integers[0] == 1 &&
            candidate->state.integers[49] == registration &&
            memchr(candidate->state.cdkey, '\0', sizeof(candidate->state.cdkey)) != NULL &&
            strcmp(candidate->state.cdkey, cdkey) == 0) return candidate;
    }
    return NULL;
}
