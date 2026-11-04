#include "character_items.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

int cg_character_equipment_suits(const cg_character_item *const *equipment, size_t count,
                                    const int enabled[8], const cg_suit_table *suits,
                                    int32_t active[16], size_t *active_count)
{
    int32_t pending[16];
    size_t used = 0;
    size_t i;

    if ((count != 0 && equipment == NULL) || enabled == NULL || suits == NULL ||
        active == NULL || active_count == NULL ||
        (suits->count != 0 && suits->entries == NULL)) return 0;
    for (i = 0; i < 16; ++i) pending[i] = -1;
    for (i = 0; i < suits->count && used < 16; ++i) {
        const cg_suit_record *suit = suits->entries + i;
        int matches = 0;
        size_t slot;
        int j;

        if (suit->item_count < 0 || suit->item_count > 128) return 0;
        for (slot = 0; slot < count && slot < 8; ++slot) {
            if (equipment[slot] == NULL || enabled[slot] == 0) continue;
            for (j = 0; j < suit->item_count; ++j) {
                if (equipment[slot]->fields[0] == suit->item_ids[j]) ++matches;
            }
        }
        if (matches >= suit->fields[5]) pending[used++] = suit->fields[0];
    }
    for (i = 0; i < 16; ++i) active[i] = pending[i];
    *active_count = used;
    return 1;
}

int cg_character_inventory_suits(const cg_character_inventory_entry *inventory, size_t count,
                                    const int enabled[8], const cg_suit_table *suits,
                                    int32_t active[16], size_t *active_count)
{
    const cg_character_item *equipment[8] = {0};
    size_t i;

    if (count != 0 && inventory == NULL) return 0;
    if (count > 8) count = 8;
    for (i = 0; i < count; ++i) {
        if (inventory[i].present) equipment[i] = &inventory[i].item;
    }
    return cg_character_equipment_suits(equipment, count, enabled, suits, active, active_count);
}

static int32_t integer(const cg_character_snapshot *row, size_t column)
{
    return row->values[column] == NULL ? 0 : atoi((const char *)row->values[column]);
}

static int write_inventory(const cg_character_inventory_entry *inventory, size_t count, int pool,
                                    const cg_character_rows *retained, const char *cdkey,
                                    int registration, cg_character_rows **out)
{
    cg_character_rows *pending;
    size_t capacity;
    size_t i;

    if ((count != 0 && inventory == NULL) || count > INT32_MAX || retained == NULL ||
        cdkey == NULL || out == NULL || strlen(cdkey) >= 32 ||
        (retained->count != 0 && retained->rows == NULL) || retained->count > SIZE_MAX - count) return 0;
    capacity = retained->count + count;
    if (capacity > SIZE_MAX / sizeof(*pending->rows)) return 0;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    if (capacity != 0) {
        pending->rows = calloc(capacity, sizeof(*pending->rows));
        if (pending->rows == NULL) goto failed;
    }
    for (i = 0; i < retained->count; ++i) {
        const cg_character_snapshot *row = retained->rows[i];
        int place;

        if (row == NULL || row->count != 96 || row->values == NULL || row->lengths == NULL) goto failed;
        place = integer(row, 93);
        if ((pool == 0 ? integer(row, 90) <= 0 : integer(row, 90) == pool) &&
            place >= 0 && (size_t)place < count) continue;
        if (!cg_character_snapshot_clone(row, pending->rows + pending->count)) goto failed;
        ++pending->count;
    }
    for (i = 0; i < count; ++i) {
        cg_character_item item;

        if (!inventory[i].present) continue;
        item = inventory[i].item;
        item.pool = pool;
        item.place = (int)i;
        if (!cg_character_item_write(&item, cdkey, registration, pending->rows + pending->count)) goto failed;
        ++pending->count;
    }
    *out = pending;
    return 1;

failed:
    cg_character_rows_free(pending);
    return 0;
}

int cg_character_inventory_write(const cg_character_inventory_entry *inventory, size_t count,
                                    const cg_character_rows *retained, const char *cdkey,
                                    int registration, cg_character_rows **out)
{
    return write_inventory(inventory, count, 0, retained, cdkey, registration, out);
}

int cg_character_bank_inventory_write(const cg_character_inventory_entry *inventory, size_t count,
                                        const cg_character_rows *retained, const char *cdkey,
                                        int registration, cg_character_rows **out)
{
    return write_inventory(inventory, count, 1, retained, cdkey, registration, out);
}

int cg_character_storage2_inventory_write(const cg_character_inventory_entry *inventory, size_t count,
                                            const cg_character_rows *retained, const char *cdkey,
                                            int registration, cg_character_rows **out)
{
    if (count > 20) return 0;
    return write_inventory(inventory, count, 2, retained, cdkey, registration, out);
}

int cg_character_item_start_timer(cg_character_item *item, const cg_item_limit_table *limits,
                                    uint32_t current_time)
{
    uint32_t deadline;

    if (item == NULL) return 0;
    if (item->fields[68] != 2) return 1;
    deadline = current_time + (uint32_t)cg_item_limit_minutes(limits, item->fields[0]) * 60u;
    item->fields[68] = 1;
    item->fields[69] = deadline <= INT32_MAX ? (int32_t)deadline :
                            -1 - (int32_t)(UINT32_MAX - deadline);
    return 1;
}

static int recovery_bound(double value)
{
    return value >= (double)INT32_MIN && value < (double)INT32_MAX + 1.0 ? (int32_t)value : INT32_MIN;
}

int cg_character_item_recovery_values(const cg_character_item *item, cg_item_template_random random,
                                        void *context, int32_t values[2], unsigned *mask)
{
    static const char *tags[2] = {"LP", "FP"};
    const char *text;
    const char *tag;
    int minimum = -1;
    int32_t pending[2] = {0};
    unsigned present = 0;
    size_t i;

    if (item == NULL || values == NULL || mask == NULL ||
        memchr(item->strings[3], '\0', sizeof(item->strings[3])) == NULL) return 0;
    text = item->strings[3];
    tag = strstr(text, "RR");
    if (tag != NULL) {
        if (sscanf(tag + 2, "%d", &minimum) != 1) minimum = -1;
        else if (minimum < 0) minimum = 0;
    }
    for (i = 0; i < 2; ++i) {
        int base;

        tag = strstr(text, tags[i]);
        if (tag == NULL) continue;
        present |= 1u << i;
        if (sscanf(tag + 2, "%d", &base) == 1) {
            int lower = recovery_bound((double)(i == 0 && minimum != -1 ? minimum : base) * 0.9);
            int upper = recovery_bound((double)base * 1.1);

            if (random == NULL) return 0;
            pending[i] = random(context, lower, upper);
        } else {
            pending[i] = 1;
        }
    }
    memcpy(values, pending, sizeof(pending));
    *mask = present;
    return 1;
}

int cg_character_inventory_slot(int slot, int item_limit, int maximum_items, int page,
                                int *physical_slot)
{
    int64_t start = (int64_t)page * 20 + 8;
    int limit = item_limit < maximum_items ? item_limit : maximum_items;
    int64_t pending = slot;

    if (physical_slot == NULL || slot < 0 || slot >= limit || page < 0 ||
        start + 19 > INT32_MAX) return 0;
    if (slot > 7 && (slot < start || slot > start + 19)) {
        pending = start + (slot - 8) % 20;
    }
    *physical_slot = (int)pending;
    return 1;
}

static int32_t item_signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_character_bank_resolve_item_slots(int source, int destination, int inventory_page,
                                        int bank_page, cg_character_bank_item_slots *out)
{
    cg_character_bank_item_slots pending;
    uint32_t inventory_offset;
    uint32_t bank_offset;

    if (out == NULL || inventory_page < 0 || bank_page < 0) return -1;
    if (source < 0 || destination < 0) return 0;
    inventory_offset = (uint32_t)inventory_page * 20u;
    bank_offset = (uint32_t)bank_page * 20u;
    if (source < 100) source = item_signed_value((uint32_t)source + inventory_offset);
    if (destination < 100) destination = item_signed_value((uint32_t)destination + inventory_offset);
    pending.source_bank = source >= 100;
    pending.destination_bank = destination >= 100;
    if ((pending.source_bank || pending.destination_bank) && (source < 8 || destination < 8)) return 0;
    pending.source = pending.source_bank ? item_signed_value((uint32_t)source - 100u + bank_offset) : source;
    pending.destination = pending.destination_bank ?
                            item_signed_value((uint32_t)destination - 100u + bank_offset) : destination;
    if (pending.source < 0 || pending.destination < 0) return 0;
    *out = pending;
    return 1;
}

int cg_character_item_apply_recovery(int32_t current[2], const int32_t maximum[2],
                                        const int32_t values[2], unsigned mask, int32_t actual[2])
{
    int32_t pending[2];
    int32_t changes[2] = {0};
    size_t i;

    if (current == NULL || maximum == NULL || values == NULL || actual == NULL || (mask & ~3u) != 0) return 0;
    memcpy(pending, current, sizeof(pending));
    for (i = 0; i < 2; ++i) {
        if ((mask & (1u << i)) == 0) continue;
        pending[i] = item_signed_value((uint32_t)current[i] + (uint32_t)values[i]);
        if (pending[i] > maximum[i]) pending[i] = maximum[i];
        if (pending[i] <= 0) pending[i] = 1;
        changes[i] = item_signed_value((uint32_t)pending[i] - (uint32_t)current[i]);
    }
    memcpy(current, pending, sizeof(pending));
    memcpy(actual, changes, sizeof(changes));
    return 1;
}

int cg_character_item_field_effects(const cg_character_item *item, int target_kind, int loyalty_allowed,
                                    cg_item_template_random random, void *context, cg_character_item_field_values *out)
{
    cg_character_item_field_values pending = {0};
    const char *text;
    const char *tag;
    int base;

    if (out == NULL || !cg_character_item_recovery_values(item, random, context, pending.values, &pending.mask)) return 0;
    text = item->strings[3];
    tag = strstr(text, "LO");
    if (tag != NULL && target_kind == 3 && loyalty_allowed) {
        int amount = 1;

        if (sscanf(tag + 2, "%d", &base) == 1) {
            if (random == NULL) return 0;
            amount = random(context, recovery_bound((double)base * 0.9), recovery_bound((double)base * 1.1));
        }
        pending.mask |= 1u << 3;
        pending.values[3] = item_signed_value((uint32_t)amount * 100u);
    }
    tag = strstr(text, "CM");
    if (tag != NULL && target_kind == 1) {
        pending.values[2] = 1;
        if (sscanf(tag + 2, "%d", &base) == 1) {
            if (random == NULL) return 0;
            pending.values[2] = random(context, recovery_bound((double)base * 0.9), recovery_bound((double)base * 1.1));
        }
        pending.mask |= 1u << 2;
    }
    tag = strstr(text, "IJ");
    if (tag != NULL) {
        pending.mask |= 1u << 4;
        if (sscanf(tag + 2, "%d", &base) == 1) pending.values[4] = item_signed_value((uint32_t)base * 25u);
    }
    tag = strstr(text, "SS");
    if (tag != NULL) {
        if (target_kind == 3) return 2;
        if (target_kind == 1) {
            pending.mask |= 1u << 6;
            if (sscanf(tag + 2, "%d", &base) == 1) pending.values[6] = base;
        }
    }
    *out = pending;
    return 1;
}

int cg_character_item_apply_field_effects(int32_t current[7], const int32_t maximum[2],
                                            const cg_character_item_field_values *effects,
                                            uint32_t *other_flags, int32_t actual[7])
{
    int32_t value;
    int32_t previous;

    if (current == NULL || maximum == NULL || effects == NULL || other_flags == NULL || actual == NULL ||
        (effects->mask & ~0x5fu) != 0) return 0;
    memset(actual, 0, 7 * sizeof(*actual));
    if (!cg_character_item_apply_recovery(current, maximum, effects->values, effects->mask & 3u, actual)) return 0;
    if ((effects->mask & (1u << 2)) != 0) {
        previous = current[2];
        value = item_signed_value((uint32_t)previous + (uint32_t)effects->values[2]);
        if (value > 100) value = 100;
        if (value < 0) value = 0;
        current[2] = value;
        actual[2] = item_signed_value((uint32_t)value - (uint32_t)previous);
    }
    if ((effects->mask & (1u << 3)) != 0) {
        previous = current[3];
        value = item_signed_value((uint32_t)previous + (uint32_t)effects->values[3]);
        if (value > 10000) value = 10000;
        if (value < -10000) value = -10000;
        current[3] = value;
        actual[3] = recovery_bound((double)item_signed_value((uint32_t)value - (uint32_t)previous) * 0.01);
    }
    if ((effects->mask & (1u << 4)) != 0) {
        previous = current[4];
        if (previous >= 100 && effects->values[4] < 0) return 2;
        if (previous <= 0 && effects->values[4] > 0) return 3;
        value = item_signed_value((uint32_t)previous - (uint32_t)effects->values[4]);
        if (value > 100) value = 100;
        if (value < 0) value = 0;
        *other_flags |= 1u;
        current[4] = value;
        actual[4] = -(item_signed_value((uint32_t)value - (uint32_t)previous) / 25);
    }
    if ((effects->mask & (1u << 6)) != 0) {
        previous = current[6];
        if (previous == 0 && effects->values[6] > 0) return 4;
        value = item_signed_value((uint32_t)previous - (uint32_t)effects->values[6]);
        if (value > 5) value = 5;
        if (value < 0) value = 0;
        current[6] = value;
        actual[6] = item_signed_value((uint32_t)previous - (uint32_t)value);
    }
    return 1;
}

void cg_character_item_prepare_login(cg_character_item *item)
{
    if (item == NULL || item->fields[3] == 47) return;
    if (item->strings[4][0] != '\0' && item->strings[2][0] != '\0' &&
        ((uint32_t)item->fields[4] & 3u) != 0) return;
    item->fields[4] = item_signed_value((uint32_t)item->fields[4] & ~UINT32_C(3));
    item->strings[2][0] = '\0';
    item->strings[4][0] = '\0';
}

int cg_character_inventory_add(cg_character_inventory_entry *inventory, size_t count,
                                int item_limit, int maximum_items, int page,
                                cg_character_inventory_entry *item)
{
    int limit = item_limit < maximum_items ? item_limit : maximum_items;
    int64_t start = (int64_t)page * 20 + 8;
    cg_character_inventory_entry pending;
    size_t i;
    int slot;

    if (inventory == NULL || item == NULL || !item->present || count > INT32_MAX || maximum_items < 1 ||
        (limit > 0 && (size_t)limit > count) || page < 0 || start > INT32_MAX) return -1;
    for (i = 0; i < count; ++i) {
        if (item == inventory + i) return -1;
    }
    for (slot = (int)start; slot < limit && inventory[slot].present; ++slot) {}
    if (slot >= limit) {
        for (slot = 8; slot < limit && inventory[slot].present; ++slot) {}
    }
    if (slot >= limit) return maximum_items;
    pending = *item;
    pending.item.pool = 0;
    pending.item.place = slot;
    inventory[slot] = pending;
    memset(item, 0, sizeof(*item));
    return slot;
}

int cg_character_inventory_detach(cg_character_inventory_entry *inventory, size_t count,
                                    int slot, cg_character_inventory_entry *out)
{
    size_t i;

    if (inventory == NULL || out == NULL || count > INT32_MAX || slot < 0 || (size_t)slot >= count) return -1;
    for (i = 0; i < count; ++i) {
        if (out == inventory + i) return -1;
    }
    if (!inventory[slot].present) return 0;
    *out = inventory[slot];
    memset(inventory + slot, 0, sizeof(*inventory));
    return 1;
}

int cg_character_bank_plan_item(const cg_character_inventory_entry *source, int source_bank,
                                const cg_character_inventory_entry *destination, int destination_bank,
                                int32_t quantity, int32_t gold, cg_character_bank_item_plan *out)
{
    cg_character_bank_item_plan pending = {CG_CHARACTER_BANK_ITEM_EXCHANGE, 0, 0};
    int32_t combined;

    if (source == NULL || destination == NULL || out == NULL ||
        (source_bank != 0 && source_bank != 1) || (destination_bank != 0 && destination_bank != 1) ||
        (!source_bank && !destination_bank)) return -1;
    if (!source->present || gold < 0) return 0;
    if (!source_bank && (source->item.fields[52] != 0 || source->item.fields[53] != 0)) return 0;
    if (!destination_bank && destination->present &&
        (destination->item.fields[52] != 0 || destination->item.fields[53] != 0)) return 0;
    if (quantity < 1 || quantity >= source->item.fields[9]) quantity = -1;
    if (destination->present && source->item.fields[0] == destination->item.fields[0] &&
        source->item.fields[63] != 0 && source->item.fields[63] == destination->item.fields[63] &&
        source->item.fields[9] < source->item.fields[10] &&
        destination->item.fields[9] < destination->item.fields[10]) {
        if (quantity < 1) quantity = source->item.fields[9];
        combined = item_signed_value((uint32_t)destination->item.fields[9] + (uint32_t)quantity);
        if (combined > destination->item.fields[10]) {
            quantity = item_signed_value((uint32_t)destination->item.fields[10] - (uint32_t)destination->item.fields[9]);
            combined = destination->item.fields[10];
        }
        pending.source_quantity = item_signed_value((uint32_t)source->item.fields[9] - (uint32_t)quantity);
        pending.destination_quantity = combined;
        pending.operation = pending.source_quantity < 1 ? CG_CHARACTER_BANK_ITEM_STACK_RELEASE : CG_CHARACTER_BANK_ITEM_STACK;
    } else if (!destination->present && quantity > 0) {
        pending.operation = CG_CHARACTER_BANK_ITEM_SPLIT;
        pending.source_quantity = item_signed_value((uint32_t)source->item.fields[9] - (uint32_t)quantity);
        pending.destination_quantity = quantity;
    } else {
        pending.source_quantity = destination->present ? destination->item.fields[9] : 0;
        pending.destination_quantity = source->item.fields[9];
    }
    *out = pending;
    return 1;
}

int cg_character_inventory_move_backpack(cg_character_inventory_entry *inventory, size_t count,
                                            int source, int destination, int32_t quantity)
{
    cg_character_inventory_entry *from;
    cg_character_inventory_entry *to;
    cg_character_inventory_entry temporary;
    int32_t combined;

    if (inventory == NULL || count > INT32_MAX) return -1;
    if (source < 8 || destination < 8 || (size_t)source >= count ||
        (size_t)destination >= count || source == destination) return 0;
    from = inventory + source;
    to = inventory + destination;
    if (!from->present) return 0;
    if (quantity < 1 || quantity >= from->item.fields[9]) quantity = -1;
    if (to->present && from->item.fields[0] == to->item.fields[0] &&
        from->item.fields[63] != 0 && from->item.fields[63] == to->item.fields[63] &&
        to->item.fields[9] < to->item.fields[10] && from->item.fields[9] < from->item.fields[10]) {
        if (quantity < 1) quantity = from->item.fields[9];
        combined = item_signed_value((uint32_t)to->item.fields[9] + (uint32_t)quantity);
        if (combined > to->item.fields[10]) {
            int32_t moved = item_signed_value((uint32_t)quantity -
                                ((uint32_t)combined - (uint32_t)to->item.fields[10]));

            from->item.fields[9] = item_signed_value((uint32_t)from->item.fields[9] - (uint32_t)moved);
            to->item.fields[9] = to->item.fields[10];
        } else {
            int32_t remaining = item_signed_value((uint32_t)from->item.fields[9] - (uint32_t)quantity);

            if (remaining < 1) memset(from, 0, sizeof(*from));
            else from->item.fields[9] = remaining;
            to->item.fields[9] = combined;
        }
    } else if (quantity != -1 && !to->present) {
        *to = *from;
        to->item.fields[9] = quantity;
        from->item.fields[9] -= quantity;
    } else {
        temporary = *from;
        *from = *to;
        *to = temporary;
        if (from->present) from->item.place = source;
        if (to->present) to->item.place = destination;
        return 2;
    }
    if (from->present) from->item.place = source;
    if (to->present) to->item.place = destination;
    return 1;
}

static int load_inventory(const cg_character_rows *rows, int item_limit, int maximum_items, int pool,
                                cg_character_inventory_entry **out, size_t *count)
{
    cg_character_inventory_entry *inventory;
    int limit = item_limit < maximum_items ? item_limit : maximum_items;
    size_t i;

    if (rows == NULL || out == NULL || count == NULL || limit < 1 ||
        (size_t)limit > SIZE_MAX / sizeof(*inventory) ||
        (rows->count != 0 && rows->rows == NULL)) return 0;
    inventory = calloc((size_t)limit, sizeof(*inventory));
    if (inventory == NULL) return 0;
    for (i = 0; i < rows->count; ++i) {
        const cg_character_snapshot *row = rows->rows[i];
        int place;

        if (row == NULL || row->count != 96 || row->values == NULL || row->lengths == NULL) goto failure;
        place = integer(row, 93);
        if ((pool == 0 ? integer(row, 90) > 0 : integer(row, 90) != pool) ||
            place < 0 || place >= limit || inventory[place].present) continue;
        if (!cg_character_item_read(row, &inventory[place].item)) goto failure;
        inventory[place].present = 1;
        inventory[place].runtime_enabled = -1;
    }
    *out = inventory;
    *count = (size_t)limit;
    return 1;

failure:
    free(inventory);
    return 0;
}

int cg_character_inventory_load(const cg_character_rows *rows, int item_limit, int maximum_items,
                                cg_character_inventory_entry **out, size_t *count)
{
    return load_inventory(rows, item_limit, maximum_items, 0, out, count);
}

int cg_character_bank_inventory_load(const cg_character_rows *rows, int item_limit, int maximum_items,
                                        cg_character_inventory_entry **out, size_t *count)
{
    return load_inventory(rows, item_limit, maximum_items, 1, out, count);
}

int cg_character_storage2_inventory_load(const cg_character_rows *rows,
                                            cg_character_inventory_entry **out, size_t *count)
{
    return load_inventory(rows, 20, 20, 2, out, count);
}

static void copy_text(char output[32], const unsigned char *value, size_t length)
{
    const unsigned char *end;
    size_t position = 0;

    if (value == NULL) length = 0;
    else {
        end = memchr(value, '\0', length);
        if (end != NULL) length = (size_t)(end - value);
    }
    if (length < 32) position = length;
    else {
        while (position < 31) {
            size_t width = value[position] >= 0x80 ? 2 : 1;

            if (width > 31 - position) break;
            position += width;
        }
    }
    if (position != 0) memcpy(output, value, position);
    output[position] = '\0';
}

const char *cg_character_item_display_name(const cg_character_item *item)
{
    size_t index;

    if (item == NULL) return NULL;
    index = item->fields[63] == 0 ? 0 : 1;
    if (memchr(item->strings[index], '\0', sizeof(item->strings[index])) == NULL) return NULL;
    return item->strings[index];
}

int cg_character_item_display_image(const cg_character_item *item,
                                    int (*extended_image)(void *context, int type, int *image),
                                    void *context, int32_t *out)
{
    static const int images[19] = {
        0x4e4b, 0x4ee8, 0x4fd8, 0x5079, 0x5149, 0x520b, 0x52d0, 0x61a8,
        0x5399, 0x53c2, 0x546a, 0x549b, 0x54c4, 0x5528, 0x5553, 0x64c9,
        -1, 0x6401, 0x6281
    };
    int image = -1;
    int type;

    if (item == NULL || out == NULL) return 0;
    type = item->fields[3];
    if (item->fields[63] == 0) {
        if (type >= 0 && type < 19) image = images[type];
        else if (type >= 62 && extended_image != NULL) {
            if (!extended_image(context, type, &image)) image = -1;
        }
    }
    *out = image == -1 ? item->fields[1] : image;
    return 1;
}

int cg_character_item_ground_record(const cg_character_item *item, int32_t number,
                                    int32_t x, int32_t y,
                                    int (*extended_image)(void *context, int type, int *image),
                                    void *context, char *output, size_t capacity, size_t *length)
{
    const char *name;
    int32_t image;
    int flags;
    int32_t quantity;

    if (item == NULL || number < 0 || output == NULL || length == NULL) return -1;
    if (((uint32_t)item->fields[4] & 4u) != 0) return 0;
    name = cg_character_item_display_name(item);
    if (name == NULL || memchr(item->strings[2], '\0', sizeof(item->strings[2])) == NULL ||
        !cg_character_item_display_image(item, extended_image, context, &image)) return -1;
    if (item->strings[2][0] != '\0') {
        flags = ((uint32_t)item->fields[4] & 1u) != 0 ? 5 : 1;
        if (flags == 5 && item->fields[63] != 0) name = item->strings[2];
    } else flags = item->fields[64] != 0 ? 4 : 0;
    quantity = item->fields[10] == 1 ? 0 : item->fields[9];
    return cg_world_protocol_ground_item_record(number, x, y, image, flags, name, quantity,
                                                output, capacity, length) ? 1 : -1;
}

int cg_character_item_display_flags(const cg_character_item *item, const char *cdkey,
                                    int use_result, int runtime_2ec, uint32_t *out)
{
    uint32_t flags;

    if (item == NULL || out == NULL || (cdkey != NULL &&
        memchr(item->strings[4], '\0', sizeof(item->strings[4])) == NULL)) return 0;
    flags = item->fields[54] != 0;
    if (item->fields[3] == 23) flags |= 4u;
    if (item->fields[63] != 0) flags |= 8u;
    if (runtime_2ec != 0) flags |= 0x10u;
    if (item->fields[53] != 0) flags |= 0x20u;
    if (item->fields[52] != 0) flags |= 0x40u;
    if (use_result != 0) flags |= 0x80u;
    if (((uint32_t)item->fields[4] & 1u) != 0) flags |= 0x100u;
    if (((uint32_t)item->fields[4] & 2u) != 0) flags |= 0x200u;
    if (cdkey != NULL && strcmp(item->strings[4], cdkey) == 0) flags |= 0x400u;
    if (((uint32_t)item->fields[4] & 8u) != 0) flags |= 0x800u;
    if (item->fields[64] != 0) flags |= 0x1000u;
    *out = flags;
    return 1;
}

int cg_character_item_description_kind(const cg_character_item *item, int *out)
{
    int kind;

    if (item == NULL || out == NULL) return 0;
    if (item->strings[2][0] != '\0' && ((uint32_t)item->fields[4] & 1u) != 0) kind = 5;
    else if (item->strings[2][0] != '\0' && ((uint32_t)item->fields[4] & 2u) != 0) kind = 1;
    else kind = item->fields[64] != 0 ? 4 : 0;
    *out = kind;
    return 1;
}

int cg_character_item_bank_view(const cg_character_item *item,
                                int (*extended_image)(void *context, int type, int *image),
                                void *context, cg_world_bank_item *out)
{
    cg_character_item image_item;
    cg_world_bank_item view;
    int kind;

    if (item == NULL || out == NULL ||
        memchr(item->strings[2], '\0', sizeof(item->strings[2])) == NULL) return 0;
    view.name = cg_character_item_display_name(item);
    if (view.name == NULL || !cg_character_item_description_kind(item, &kind)) return 0;
    image_item = *item;
    image_item.fields[63] = item->fields[63] == 1 ? 1 : 0;
    if (!cg_character_item_display_image(&image_item, extended_image, context, &view.image)) return 0;
    view.quantity = item->fields[10] < 2 ? 0 : item->fields[9];
    view.flags = ((uint32_t)item->fields[4] & 1u) != 0 ? 256 :
                    (((uint32_t)item->fields[4] & 2u) != 0 ? 512 : 0);
    view.description = item->strings[2];
    view.description_kind = kind;
    *out = view;
    return 1;
}

int cg_character_item_category(int type, int extended_category)
{
    if (type >= 0 && type <= 7) return 2;
    if (type == 8 || type == 9) return 0;
    if (type >= 10 && type <= 12) return 1;
    if (type == 13 || type == 14) return 4;
    if ((type >= 15 && type <= 21) || type == 55) return 5;
    if (type == 22) return 7;
    return extended_category;
}

int cg_character_item_riding_level(const cg_character_item *item, int use_result)
{
    int level;

    if (item == NULL || item->fields[3] != 22 || use_result == 0) return -1;
    if ((uint32_t)item->fields[0] - UINT32_C(0x24b9) < 40u) {
        level = item->fields[0] % 10;
        return level == 0 ? 10 : level;
    }
    if ((uint32_t)item->fields[0] - UINT32_C(0x24e1) < 40u) {
        level = item->fields[0] % 10;
        return level == 0 ? 20 : level + 10;
    }
    return -1;
}

int cg_character_item_use_check(const cg_character_login_state *character,
                                const cg_character_item *item, const cg_job_table *jobs,
                                int category, int32_t level_limit,
                                int (*extended_rank)(void *context, int job_index, int type),
                                void *context, int *out)
{
    int index;
    int32_t required;
    uint32_t value;

    if (character == NULL || item == NULL || jobs == NULL || out == NULL ||
        character->integers[0] != 1) return 0;
    if (item->fields[63] == 0 || category == -1) goto unavailable;
    if (item->fields[45] == 10 &&
        !((item->fields[46] != 0 && character->integers[52] == item->fields[46]) ||
          (item->fields[47] != 0 && character->integers[52] == item->fields[47]))) goto unavailable;
    index = cg_job_find_index(jobs, character->integers[50]);
    if (index >= 0) {
        unsigned type = (unsigned)item->fields[3];
        int rank;

        if (type == 55) type = 17;
        if (type < 62) rank = jobs->entries[index].fields[9 + type];
        else {
            if (extended_rank == NULL) return 0;
            rank = extended_rank(context, index, item->fields[3]);
        }
        if (rank < item->fields[11]) goto unavailable;
    }
    if (item->fields[11] > 0) {
        value = item->fields[11] == 1 ? 1u : ((uint32_t)item->fields[11] * 5u - 5u) * 2u;
        required = value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
        if (required > level_limit) goto unavailable;
    }
    *out = 1;
    return 1;

unavailable:
    *out = 0;
    return 1;
}

int cg_character_pet_item_type_flags(int type)
{
    switch (type) {
    case 56: return 1;
    case 58:
    case 59: return 2;
    case 60: return 4;
    case 57:
    case 61: return 24;
    default: return 0;
    }
}

int cg_character_pet_item_use_check(const cg_character_login_state *pet,
                                    const cg_character_item *item, int type_flags, int *out)
{
    uint32_t value;
    int32_t required;

    if (pet == NULL || item == NULL || out == NULL || pet->integers[0] != 3) return 0;
    *out = 0;
    if (item->fields[63] == 0 || type_flags == 0) return 1;
    if (item->fields[11] > 0) {
        value = item->fields[11] == 1 ? 1u : ((uint32_t)item->fields[11] * 5u - 5u) * 2u;
        required = value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
        if (pet->integers[8] < required) return 1;
    }
    *out = 1;
    return 1;
}

int cg_character_item_stat_text(const cg_character_item *item, const cg_localized_messages *messages,
                                char *output, size_t capacity, size_t *length, int *stat_count)
{
    static const int fields[21] = {
        18, 19, 20, 21, 22, 39, 40, 41, 42, 43, 44,
        23, 24, 25, 26, 27, 28, 31, 74, 55, 78
    };
    static const int labels[21] = {
        474, 475, 476, 477, 478, 479, 480, 481, 482, 483, 484,
        485, 486, 487, 488, 489, 490, 491, 492, 493, 497
    };
    static const int groups[21] = {
        1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2,
        8, 8, 8, 8, 8, 8, 0, 8, 8, 5
    };
    char pending[512] = {0};
    size_t used = 0;
    size_t i;
    int group = 0;
    int count = 0;

    if (item == NULL || output == NULL || length == NULL || stat_count == NULL) return 0;
    for (i = 0; i < 21; ++i) {
        int32_t value = item->fields[fields[i]];
        const char *label;
        char fragment[128];
        size_t size;
        int written;

        if (value == 0) continue;
        if (groups[i] != group) {
            written = snprintf(fragment, sizeof(fragment), "$%d", groups[i]);
            if (written < 0) return 0;
            size = strlen(fragment);
            if (size > 510 - used) break;
            memcpy(pending + used, fragment, size + 1);
            used += size;
            group = groups[i];
        }
        label = cg_localized_message_get(messages, labels[i]);
        if (label == NULL) return 0;
        if (item->fields[17] != 0) {
            double multiplier = (double)value * 0.01 + 1.0;

            if (count % 3 == 2) {
                written = snprintf(fragment, sizeof(fragment), "%sx%1.1f\n$%d", label, multiplier, group);
            } else written = snprintf(fragment, sizeof(fragment), "%sx%1.1f ", label, multiplier);
        } else if (count % 3 == 2) {
            written = snprintf(fragment, sizeof(fragment), "%s%+4d\n$%d", label, (int)value, group);
        } else written = snprintf(fragment, sizeof(fragment), "%s%+4d ", label, (int)value);
        if (written < 0) return 0;
        size = strlen(fragment);
        if (size > 510 - used) break;
        memcpy(pending + used, fragment, size + 1);
        used += size;
        ++count;
    }
    if (used >= capacity) return 0;
    memcpy(output, pending, used + 1);
    *length = used;
    *stat_count = count;
    return 1;
}

static int append_effects(char output[512], size_t *used, const char *text)
{
    size_t position = 0;
    size_t available = 511 - *used;

    while (position < available && text[position] != '\0') {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > available - position ||
            (width == 2 && text[position + 1] == '\0')) break;
        position += width;
    }
    memcpy(output + *used, text, position);
    *used += position;
    output[*used] = '\0';
    return 1;
}

int cg_character_item_basic_text(const cg_character_item *item, const cg_localized_messages *messages,
                                    const char *extended_type_name, char *output, size_t capacity,
                                    size_t *length, int *stat_count)
{
    static const int type_labels[62] = {
        890, 892, 894, 895, 896, 897, 898, 899, 900, 901, 902, 903,
        904, 905, 906, 907, 908, 909, 910, 911, 912, 913, 914, 915,
        916, 917, 918, 919, 920, 921, 922, 923, 924, 925, 926, 927,
        928, 929, 930, 931, 932, 933, 934, 935, 936, 937, 938, 939,
        940, 941, 942, 943, 945, 946, 947, 950, 948, 949, 951, 952,
        944, 957
    };
    char pending[512];
    char fragment[128];
    const char *type_name;
    const char *format;
    size_t used;
    int count;
    int type;
    int written;

    if (item == NULL || output == NULL || length == NULL || stat_count == NULL ||
        !cg_character_item_stat_text(item, messages, pending, sizeof(pending), &used, &count)) return 0;
    written = snprintf(fragment, sizeof(fragment), "$4%s %d\n",
                        cg_localized_message_get(messages, 494), (int)item->fields[11]);
    if (written < 0) return 0;
    append_effects(pending, &used, fragment);
    if (item->fields[13] != 0) {
        written = snprintf(fragment, sizeof(fragment), "$4%s %04d/%04d ",
                            cg_localized_message_get(messages, 495),
                            (int)item->fields[65], (int)item->fields[13]);
        if (written < 0) return 0;
        append_effects(pending, &used, fragment);
    }
    type = item->fields[3];
    if (type >= 0 && type < 62) {
        int label = type_labels[type];

        if (type == 0 && item->fields[5] != 0) label = 891;
        else if (type == 1 && item->fields[5] != 0) label = 893;
        type_name = cg_localized_message_get(messages, label);
    } else type_name = extended_type_name == NULL ?
                        cg_localized_message_get(messages, 918) : extended_type_name;
    format = cg_localized_message_find(messages, 889);
    if (format != NULL) {
        written = snprintf(fragment, sizeof(fragment), format, type_name);
        if (written < 0) return 0;
    }
    append_effects(pending, &used, fragment);
    if (used >= capacity) return 0;
    memcpy(output, pending, used + 1);
    *length = used;
    *stat_count = count;
    return 1;
}

int cg_character_item_timer_text(const cg_character_item *item, const cg_item_limit_table *limits,
                                    const cg_localized_messages *messages, char *output,
                                    size_t capacity, size_t *length)
{
    char pending[128] = {0};
    int written = 0;
    size_t size;

    if (item == NULL || output == NULL || length == NULL) return 0;
    if (item->fields[68] == 2) {
        written = snprintf(pending, sizeof(pending), cg_localized_message_get(messages, 961),
                            cg_item_limit_minutes(limits, item->fields[0]));
    } else if (item->fields[68] == 1) {
        time_t deadline = (time_t)item->fields[69];
        struct tm *converted = localtime(&deadline);
        struct tm local_time;

        if (converted == NULL) return 0;
        local_time = *converted;
        written = snprintf(pending, sizeof(pending), cg_localized_message_get(messages, 962),
                            local_time.tm_mon + 1, local_time.tm_mday,
                            local_time.tm_hour, local_time.tm_min);
    }
    if (written < 0) return 0;
    size = strlen(pending);
    if (size >= capacity) return 0;
    memcpy(output, pending, size + 1);
    *length = size;
    return 1;
}

static int append_item_footer(const cg_character_item *item, const cg_localized_messages *messages,
                                const char *description, int line_budget, uint32_t extended_category,
                                char pending[512], size_t *used)
{
    static const int fields[3] = {53, 54, 52};
    static const uint32_t masks[3] = {8u, 32u, 16u};
    char fragment[212];
    const char *notes[6];
    size_t description_size = 0;
    size_t limit;
    size_t i;
    int any = 0;
    int type;
    int ordinary;
    int64_t lines = line_budget;
    uint32_t flags;

    if (item == NULL || description == NULL || line_budget < 0 || line_budget > 7) return 0;
    flags = (uint32_t)item->fields[4];
    for (i = 0; i < 3; ++i) {
        if (item->fields[fields[i]] != 0) {
            --lines;
            any = 1;
        }
        if ((flags & masks[i]) != 0) {
            --lines;
            any = 1;
        }
    }
    lines -= any;
    if (lines < 1) lines = 1;
    limit = (size_t)lines * 30 + 1;
    while (description_size < limit && description[description_size] != '\0') {
        size_t width = (unsigned char)description[description_size] >= 0x80 ? 2 : 1;

        if (width > limit - description_size ||
            (width == 2 && description[description_size + 1] == '\0')) break;
        description_size += width;
    }
    type = item->fields[3];
    ordinary = type < 23 || type == 55 || extended_category < 8;
    notes[0] = item->fields[52] != 0 ? cg_localized_message_get(messages, 953) : "";
    notes[1] = item->fields[53] != 0 ? cg_localized_message_get(messages, 954) : "";
    notes[2] = item->fields[54] == 0 ? cg_localized_message_get(messages, 955) : "";
    notes[3] = (flags & 8u) != 0 && (ordinary || (uint32_t)type - 56u < 6u) ?
                            cg_localized_message_get(messages, 958) : "";
    notes[4] = (flags & 32u) != 0 && ordinary ? cg_localized_message_get(messages, 959) : "";
    notes[5] = (flags & 16u) != 0 && ordinary ? cg_localized_message_get(messages, 960) : "";
    memcpy(fragment, description, description_size);
    fragment[description_size] = '\0';
    append_effects(pending, used, fragment);
    append_effects(pending, used, "\n");
    if (description_size < 63) append_effects(pending, used, "\n");
    for (i = 0; i < 6; ++i) {
        append_effects(pending, used, notes[i]);
    }
    return 1;
}

int cg_character_item_footer_text(const cg_character_item *item, const cg_localized_messages *messages,
                                    const char *description, int line_budget, uint32_t extended_category,
                                    char *output, size_t capacity, size_t *length)
{
    char pending[512] = {0};
    size_t used = 0;

    if (output == NULL || length == NULL ||
        !append_item_footer(item, messages, description, line_budget, extended_category,
                            pending, &used)) return 0;
    if (used >= capacity) return 0;
    memcpy(output, pending, used + 1);
    *length = used;
    return 1;
}

int cg_character_item_suit_text(const cg_character_item *item, int owner_kind,
                                const cg_character_inventory_entry *inventory, size_t count,
                                const cg_suit_table *suits, const cg_localized_messages *messages,
                                char *output, size_t capacity, size_t *length)
{
    char pending[128] = "\n\n";
    size_t size;
    size_t i;

    if (item == NULL || output == NULL || length == NULL ||
        (count != 0 && inventory == NULL) ||
        (suits != NULL && suits->count != 0 && suits->entries == NULL)) return 0;
    if (owner_kind == 1 && suits != NULL) {
        for (i = 0; i < suits->count; ++i) {
            const cg_suit_record *suit = suits->entries + i;
            char tail[32];
            int required;
            int matches = 0;
            int member = 0;
            int j;
            size_t slot;
            size_t tail_size = 0;
            int written;

            if (suit->item_count < 0 || suit->item_count > 128) return 0;
            if (suit->fields[5] <= 0 || suit->item_count == 0) continue;
            for (j = 0; j < suit->item_count; ++j) {
                if (suit->item_ids[j] == item->fields[0]) member = 1;
            }
            if (!member) continue;
            if (memchr(suit->text[0], '\0', sizeof(suit->text[0])) == NULL ||
                memchr(suit->text[2], '\0', sizeof(suit->text[2])) == NULL) return 0;
            required = suit->fields[5] < 8 ? suit->fields[5] : 7;
            for (slot = 0; slot < count && slot < 8; ++slot) {
                if (!inventory[slot].present || inventory[slot].runtime_enabled == 0) continue;
                for (j = 0; j < suit->item_count; ++j) {
                    if (inventory[slot].item.fields[0] == suit->item_ids[j]) ++matches;
                }
            }
            while (tail_size < 31 && suit->text[2][tail_size] != '\0') {
                size_t width = (unsigned char)suit->text[2][tail_size] >= 0x80 ? 2 : 1;

                if (width > 31 - tail_size ||
                    (width == 2 && suit->text[2][tail_size + 1] == '\0')) break;
                tail_size += width;
            }
            memcpy(tail, suit->text[2], tail_size);
            tail[tail_size] = '\0';
            written = snprintf(pending, sizeof(pending),
                                cg_localized_message_get(messages, matches < required ? 546 : 545),
                                suit->text[0], matches < required ? matches : required, required, tail);
            if (written < 0) return 0;
            break;
        }
    }
    size = strlen(pending);
    if (size >= capacity) return 0;
    memcpy(output, pending, size + 1);
    *length = size;
    return 1;
}

int cg_character_item_effects_text(const cg_character_item *item,
                                    const cg_character_item_effects_context *context,
                                    char *output, size_t capacity, size_t *length)
{
    char pending[512];
    char fragment[512];
    const char *description;
    size_t used;
    size_t size;
    size_t position;
    int count;
    int stat_lines;
    int description_lines = 0;
    int budget = 7;
    int padding;
    int written;
    int index;
    int i;

    if (item == NULL || context == NULL || output == NULL || length == NULL) return 0;
    if (item->fields[63] == 0) {
        if (capacity == 0) return 0;
        output[0] = '\0';
        *length = 0;
        return 1;
    }
    if (!cg_character_item_basic_text(item, context->messages, context->extended_type_name,
                                        pending, sizeof(pending), &used, &count)) return 0;
    if (item->fields[3] == 47) {
        if (memchr(item->strings[0], '\0', sizeof(item->strings[0])) == NULL ||
            memchr(item->strings[2], '\0', sizeof(item->strings[2])) == NULL) return 0;
        written = snprintf(fragment, 128, "\n\n\n\n$4%s", item->strings[0]);
        if (written < 0 || !append_effects(pending, &used, fragment)) return 0;
        written = snprintf(fragment, 128, "\n$1%s\n", item->strings[2]);
        if (written < 0 || !append_effects(pending, &used, fragment)) return 0;
    }
    index = -1;
    if (item->fields[77] != -1 && context->enemies != NULL) {
        size_t entry;

        if (context->enemies->count != 0 && context->enemies->entries == NULL) return 0;
        for (entry = context->enemies->count; entry != 0; --entry) {
            if (context->enemies->entries[entry - 1].fields[0] != item->fields[77]) continue;
            if (entry - 1 > INT32_MAX) return 0;
            index = (int)(entry - 1);
            break;
        }
    }
    if (index >= 0) {
        const char *name = context->enemies->entries[index].name;

        if (memchr(name, '\0', sizeof(context->enemies->entries[index].name)) == NULL) return 0;
        if (name[0] != '\0') {
            written = snprintf(fragment, 128, "$5%s%s", name,
                                cg_localized_message_get(context->messages, 496));
            if (written < 0 || !append_effects(pending, &used, fragment)) return 0;
            if (strlen(fragment) >= 33) ++count;
        }
    }
    stat_lines = (count + 1) / 3 + 1 + ((count + 1) % 3 != 0);
    description = cg_message_file_get(context->descriptions, item->fields[57]);
    if (description[0] != '\0') {
        const char *field = description;

        for (i = 0; i < 3; ++i) {
            const char *end = strstr(field, "\\n");
            size_t field_size = end == NULL ? strlen(field) : (size_t)(end - field);

            description_lines += field_size < 33 ? 1 : 2 + (field_size > 64);
            if (end == NULL) break;
            field = end + 2;
        }
        position = 0;
        while (position < 256 && description[position] != '\0') {
            size_t width = (unsigned char)description[position] >= 0x80 ? 2 : 1;

            if (width > 256 - position ||
                (width == 2 && description[position + 1] == '\0')) break;
            position += width;
        }
        memcpy(fragment, description, position);
        fragment[position] = '\0';
        if (!append_effects(pending, &used, fragment) ||
            !append_effects(pending, &used, "\n")) return 0;
        budget = 11 - (description_lines > 4 ? description_lines : 4);
    }
    padding = stat_lines < 6 && description_lines < 3 ?
                6 - (stat_lines > 3 ? stat_lines : 3) - description_lines : 0;
    if (stat_lines < 3) padding += 3 - stat_lines;
    if (context->show_special_value ||
        (memchr(item->strings[5], '\0', sizeof(item->strings[5])) != NULL &&
         (strcmp(item->strings[5], "ITEM_initSacrifice") == 0 || strcmp(item->strings[5], "IiSc") == 0))) {
        written = snprintf(fragment, 32, cg_localized_message_get(context->messages, 549),
                            (int)item->fields[70]);
        if (written < 0 || !append_effects(pending, &used, fragment)) return 0;
    }
    if (!cg_character_item_timer_text(item, context->limits, context->messages,
                                        fragment, sizeof(fragment), &size) ||
        !append_effects(pending, &used, fragment)) return 0;
    for (i = 0; i < padding; ++i) {
        if (!append_effects(pending, &used, "\n")) return 0;
    }
    if (!cg_character_item_suit_text(item, context->owner_kind, context->inventory,
                                        context->inventory_count, context->suits, context->messages,
                                        fragment, sizeof(fragment), &size) ||
        !append_effects(pending, &used, fragment) ||
        !append_effects(pending, &used, "$4")) return 0;
    description = cg_message_file_get(context->descriptions, item->fields[58]);
    if (!append_item_footer(item, context->messages, description, budget,
                            context->extended_category, pending, &used)) return 0;
    if (used != 0 && pending[used - 1] == ' ') pending[--used] = '\0';
    if (used >= capacity) return 0;
    memcpy(output, pending, used + 1);
    *length = used;
    return 1;
}

int cg_character_item_display_view(const cg_character_item *item,
                                    const cg_character_item_view_context *context,
                                    cg_world_inventory_display *out)
{
    cg_world_inventory_display pending = {0};
    uint32_t flags;
    uint32_t category_bits;
    int kind;
    int type;
    unsigned i;

    if (item == NULL || context == NULL || out == NULL ||
        (item->fields[63] != 0 && context->effects == NULL) ||
        memchr(item->strings[2], '\0', sizeof(item->strings[2])) == NULL) return 0;
    pending.texts[0] = cg_character_item_display_name(item);
    if (pending.texts[0] == NULL ||
        !cg_character_item_description_kind(item, &kind) ||
        !cg_character_item_display_image(item, context->extended_image,
                                        context->image_context, &pending.numbers[1]) ||
        !cg_character_item_display_flags(item, context->cdkey, context->use_result,
                                        context->runtime_2ec, &flags)) return 0;
    category_bits = (uint32_t)item->fields[7];
    if (context->category == 2) category_bits |= item->fields[5] == 1 ? 8u : 4u;
    type = item->fields[3];
    for (i = 0; i < 8; ++i) {
        if ((context->type_mask_38 & (1u << i)) != 0) {
            type = i == 7 ? 0 : (int)i;
            break;
        }
    }
    pending.numbers[0] = kind;
    pending.numbers[2] = category_bits <= INT32_MAX ? (int32_t)category_bits :
                                -1 - (int32_t)(UINT32_MAX - category_bits);
    pending.numbers[3] = item->fields[6];
    pending.numbers[4] = item->fields[8];
    pending.numbers[5] = item->fields[11];
    pending.numbers[6] = (int32_t)flags;
    pending.numbers[7] = item->fields[0];
    pending.numbers[8] = type;
    pending.numbers[9] = item->fields[10] == 1 ? 0 : item->fields[9];
    pending.texts[1] = item->fields[63] == 0 ? "" : context->effects;
    pending.texts[2] = item->fields[3] == 47 ? "" : item->strings[2];
    *out = pending;
    return 1;
}

static int initialize_lottery(cg_character_item *item, const int32_t *weights, int symbols,
                                cg_item_template_random random, void *context)
{
    int counts[6] = {0};
    unsigned char values[6];
    int prize = 6;
    int32_t threshold = 0;
    int roll;
    int position;
    int i;

    if (random == NULL) return 0;
    roll = random(context, 0, 99999);
    if (roll < 0 || roll > 99999) return 0;
    if (item->fields[72] == 1) return 1;
    if (weights == NULL) return 0;
    for (i = 0; i < symbols; ++i) {
        threshold = item_signed_value((uint32_t)threshold + (uint32_t)weights[i]);
        if (roll < threshold) {
            prize = symbols - 1 - i;
            break;
        }
    }
    position = prize == 6 ? 0 : 3;
    if (position != 0) {
        values[0] = values[1] = values[2] = (unsigned char)(prize + 1);
        counts[prize] = 3;
    }
    while (position < 6) {
        int symbol = random(context, 0, symbols - 1);
        int paired = 0;

        if (symbol < 0 || symbol >= symbols) return 0;
        if (counts[symbol] >= 2) continue;
        if ((prize == 6 && position == 0) || (prize != 6 && position == 3)) {
            roll = random(context, 0, 2);
            if (roll < 0 || roll > 2) return 0;
            paired = roll != 0;
        }
        values[position++] = (unsigned char)(symbol + 1);
        ++counts[symbol];
        if (paired) {
            values[position++] = (unsigned char)(symbol + 1);
            ++counts[symbol];
        }
    }
    if (prize != 6) {
        unsigned char value = values[0];

        values[0] = values[5];
        values[5] = value;
    }
    for (i = 0; i < 10; ++i) {
        int maximum = prize == 6 ? 5 : 4;
        int first = random(context, 0, maximum);
        int second = random(context, 0, maximum);
        unsigned char value;

        if (first < 0 || first > maximum || second < 0 || second > maximum) return 0;
        value = values[first];
        values[first] = values[second];
        values[second] = value;
    }
    item->strings[0][0] = '\0';
    item->fields[70] = prize;
    item->fields[71] = 0;
    item->fields[72] = 1;
    memcpy(item->strings[3], values, sizeof(values));
    item->strings[3][6] = '\0';
    return 1;
}

int cg_character_item_initialize(cg_character_item *item, const cg_character_lottery_weights *lottery,
                                    cg_item_template_random random, void *context)
{
    const char *name;

    if (item == NULL || memchr(item->strings[5], '\0', sizeof(item->strings[5])) == NULL) return 0;
    name = item->strings[5];
    if (strcmp(name, "ITEM_initMasterKey") == 0 || strcmp(name, "IiMK") == 0) item->fields[70] = 16;
    else if (strcmp(name, "ITEM_initStampItem") == 0 || strcmp(name, "IiSI") == 0) {
        if (item->fields[72] != 1) {
            item->fields[70] = 0;
            item->fields[71] = 0;
            item->fields[72] = 1;
        }
    } else if (strcmp(name, "ITEM_initSacrifice") == 0 || strcmp(name, "IiSc") == 0) {
        int minimum = 1;
        int maximum = 1;

        if (item->fields[70] > 0) return 1;
        if (memchr(item->strings[3], '\0', sizeof(item->strings[3])) == NULL) return 0;
        if (sscanf(item->strings[3], "%d,%d", &minimum, &maximum) != 2) item->fields[70] = minimum;
        else {
            if (random == NULL) return 0;
            if (maximum < minimum) minimum = maximum;
            item->fields[70] = random(context, minimum, maximum);
        }
    } else if (strcmp(name, "ITEM_initLotteryGold") == 0 || strcmp(name, "IiLG") == 0) {
        return initialize_lottery(item, lottery == NULL ? NULL : lottery->gold, 6, random, context);
    } else if (strcmp(name, "ITEM_initLotteryPet") == 0 || strcmp(name, "IiLP") == 0) {
        return initialize_lottery(item, lottery == NULL ? NULL : lottery->pet, 4, random, context);
    } else if (strcmp(name, "ITEM_initLotteryItem") == 0 || strcmp(name, "IiLI") == 0) {
        return initialize_lottery(item, lottery == NULL ? NULL : lottery->item, 6, random, context);
    }
    return 1;
}

int cg_character_item_create(const cg_character_item_factory *factory, int id,
                            uint32_t current_time, cg_character_item *out)
{
    const cg_item_template *item;
    const cg_item_limit *limit;
    cg_character_item pending = {0};
    int fields[79];
    int roll;
    size_t i;

    if (factory == NULL || factory->templates == NULL || factory->random == NULL || out == NULL) return 0;
    item = cg_item_template_find(factory->templates, id);
    if (item == NULL) return 0;
    for (i = 0; i < 13; ++i) {
        if (memchr(item->strings[i], '\0', sizeof(item->strings[i])) == NULL) return 0;
    }
    memcpy(pending.strings, item->strings, sizeof(pending.strings));
    if (cg_item_template_randomize_fields(item, fields, factory->random,
                                            factory->random_context) != CG_MAP_OK) return 0;
    for (i = 0; i < 79; ++i) pending.fields[i] = fields[i];
    roll = factory->random(factory->random_context, 1, 100);
    if (roll < 1 || roll > 100) return 0;
    pending.fields[63] = roll <= pending.fields[59];
    pending.fields[67] = current_time <= INT32_MAX ? (int32_t)current_time :
                            -1 - (int32_t)(UINT32_MAX - current_time);
    limit = cg_item_limit_find(factory->limits, pending.fields[0]);
    if (limit != NULL && limit->minutes > 0) pending.fields[68] = 2;
    else {
        pending.fields[68] = 0;
        pending.fields[69] = 0;
    }
    if (pending.fields[10] < 1) {
        pending.fields[9] = 1;
        pending.fields[10] = 1;
    } else if (pending.fields[9] > pending.fields[10]) {
        pending.fields[9] = pending.fields[10];
    }
    pending.fields[65] = pending.fields[13];
    if (pending.strings[5][0] != '\0') {
        if (factory->initialize != NULL) {
            if (!factory->initialize(factory->initialize_context, pending.strings[5], &pending)) return 0;
        } else if (!cg_character_item_initialize(&pending, factory->lottery, factory->random,
                                                    factory->random_context)) return 0;
    }
    *out = pending;
    return 1;
}

int cg_character_item_read(const cg_character_snapshot *row, cg_character_item *item)
{
    cg_character_item pending = {0};
    size_t i;

    if (row == NULL || row->count != 96 || row->values == NULL || row->lengths == NULL ||
        item == NULL) return 0;
    for (i = 0; i < 77; ++i) pending.fields[i] = integer(row, i);
    for (i = 0; i < 13; ++i) copy_text(pending.strings[i], row->values[77 + i], row->lengths[77 + i]);
    pending.fields[77] = integer(row, 94);
    pending.fields[78] = integer(row, 95);
    pending.pool = integer(row, 90);
    pending.place = integer(row, 93);
    *item = pending;
    return 1;
}

int cg_character_item_write(const cg_character_item *item, const char *cdkey, int registration,
                            cg_character_snapshot **out)
{
    cg_character_snapshot *pending;
    size_t text_lengths[13];
    size_t key_length;
    size_t i;

    if (item == NULL || cdkey == NULL || out == NULL) return 0;
    key_length = strlen(cdkey);
    if (key_length >= 32) return 0;
    for (i = 0; i < 13; ++i) {
        const char *end = memchr(item->strings[i], '\0', sizeof(item->strings[i]));

        if (end == NULL) return 0;
        text_lengths[i] = (size_t)(end - item->strings[i]);
    }
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    pending->values = calloc(96, sizeof(*pending->values));
    pending->lengths = calloc(96, sizeof(*pending->lengths));
    if (pending->values == NULL || pending->lengths == NULL) goto failed;
    pending->count = 96;
    for (i = 0; i < 96; ++i) {
        const char *value;
        size_t length;
        char number[16];

        if (i >= 77 && i < 90) {
            value = item->strings[i - 77];
            length = text_lengths[i - 77];
        } else if (i == 91) {
            value = cdkey;
            length = key_length;
        } else {
            int integer = i < 77 ? (int)item->fields[i] :
                            i == 90 ? item->pool : i == 92 ? registration :
                            i == 93 ? item->place : (int)item->fields[i - 17];
            int size = snprintf(number, sizeof(number), "%d", integer);

            if (size < 0 || (size_t)size >= sizeof(number)) goto failed;
            value = number;
            length = (size_t)size;
        }
        pending->values[i] = malloc(length + 1);
        if (pending->values[i] == NULL) goto failed;
        memcpy(pending->values[i], value, length + 1);
        pending->lengths[i] = length;
    }
    *out = pending;
    return 1;

failed:
    cg_character_snapshot_free(pending);
    return 0;
}

static int32_t truncate_value(double value)
{
    if (!(value >= -2147483648.0 && value < 2147483648.0)) return INT32_MIN;
    return (int32_t)value;
}

int32_t cg_character_item_scale(const cg_character_item *item, int32_t value)
{
    int32_t current;
    int32_t half;
    volatile float numerator;
    volatile float denominator;
    volatile float ratio;
    volatile float base;

    if (item == NULL) return value;
    current = item->fields[65];
    half = (int32_t)((double)item->fields[13] * 0.5);
    if (half <= (current < 0 ? 0 : current)) return value;
    numerator = (float)current;
    denominator = (float)half;
    ratio = numerator / denominator;
    base = (float)value;
    if (value < 0) {
        volatile float complement = 1.0f - ratio;
        volatile float scaled = complement * base;
        volatile float result = scaled + base;

        return truncate_value(result);
    } else {
        volatile float result = base * ratio;

        return truncate_value(result);
    }
}

int cg_character_item_stat(const cg_character_item *item, size_t field,
                            int32_t *flat, int32_t *percent)
{
    int32_t value;

    if (item == NULL || field >= 79 || flat == NULL || percent == NULL) return 0;
    value = item->fields[field] == 0 ? 0 : cg_character_item_scale(item, item->fields[field]);
    *flat = item->fields[17] == 0 ? value : 0;
    *percent = item->fields[17] == 0 ? 0 : value;
    return 1;
}

int cg_character_item_base_adjustment(const cg_character_item *item,
                                        cg_character_stat_adjustment *adjustment)
{
    static const size_t fields[7] = {27, 28, 18, 19, 20, 21, 22};
    cg_character_stat_adjustment pending;
    size_t i;

    if (item == NULL || adjustment == NULL) return 0;
    for (i = 0; i < 7; ++i) {
        if (!cg_character_item_stat(item, fields[i], pending.flat + i, pending.percent + i)) return 0;
    }
    *adjustment = pending;
    return 1;
}

int cg_character_equipment_base_adjustment(const cg_character_item *const *equipment,
                                            const int *participating, size_t count,
                                            cg_character_stat_adjustment *adjustment)
{
    cg_character_stat_adjustment pending = {0};
    size_t i;
    size_t j;

    if (equipment == NULL || participating == NULL || adjustment == NULL) return 0;
    for (i = 0; i < count; ++i) {
        cg_character_stat_adjustment item;

        if (equipment[i] == NULL || !participating[i]) continue;
        if (!cg_character_item_base_adjustment(equipment[i], &item)) return 0;
        for (j = 0; j < 7; ++j) {
            uint32_t flat = (uint32_t)pending.flat[j] + (uint32_t)item.flat[j];
            uint32_t percent = (uint32_t)pending.percent[j] + (uint32_t)item.percent[j];

            pending.flat[j] = flat <= INT32_MAX ? (int32_t)flat : -1 - (int32_t)(UINT32_MAX - flat);
            pending.percent[j] = percent <= INT32_MAX ? (int32_t)percent : -1 - (int32_t)(UINT32_MAX - percent);
        }
    }
    *adjustment = pending;
    return 1;
}

int cg_character_items_equipment(const cg_character_rows *rows, int item_limit,
                                    int maximum_items, cg_character_item equipment[8],
                                    unsigned *present)
{
    cg_character_item pending[8] = {0};
    unsigned occupied = 0;
    size_t i;
    int limit = item_limit < maximum_items ? item_limit : maximum_items;

    if (rows == NULL || equipment == NULL || present == NULL ||
        (rows->count != 0 && rows->rows == NULL)) return 0;
    for (i = 0; i < rows->count; ++i) {
        const cg_character_snapshot *row = rows->rows[i];
        int pool;
        int place;

        if (row == NULL || row->count != 96 || row->values == NULL || row->lengths == NULL) return 0;
        pool = integer(row, 90);
        place = integer(row, 93);
        if (pool > 0 || place < 0 || place >= 8 || place >= limit ||
            (occupied & (1u << place)) != 0) continue;
        if (!cg_character_item_read(row, pending + place)) return 0;
        occupied |= 1u << place;
    }
    memcpy(equipment, pending, sizeof(pending));
    *present = occupied;
    return 1;
}

int cg_character_equipment_enabled(const cg_character_item *const *equipment, size_t count,
                                    const cg_job_table *jobs, int job, int level_limit,
                                    int (*extended_rank)(void *context, int job_index, int type),
                                    void *context, int *enabled, int *participating)
{
    int *pending;
    int *included;
    int job_index;
    size_t i;

    if (equipment == NULL || jobs == NULL || enabled == NULL || participating == NULL ||
        count == 0 || count > SIZE_MAX / sizeof(*pending) ||
        (jobs->count != 0 && jobs->entries == NULL)) return 0;
    pending = malloc(count * sizeof(*pending));
    included = calloc(count, sizeof(*included));
    if (pending == NULL || included == NULL) goto failed;
    memcpy(pending, enabled, count * sizeof(*pending));
    job_index = cg_job_find_index(jobs, job);
    for (i = 0; i < count; ++i) {
        const cg_character_item *item = equipment[i];

        if (item == NULL || (i >= 8 && (item->fields[63] == 0 || item->fields[16] == 0)) ||
            (item->fields[65] < 1 && ((uint32_t)item->fields[4] & 0x20u) != 0)) continue;
        if (job_index >= 0) {
            unsigned type = (unsigned)item->fields[3];
            int rank;
            int limit = level_limit / 10 + 1;

            if (type == 55) type = 17;
            if (type < 62) rank = jobs->entries[job_index].fields[9 + type];
            else {
                if (extended_rank == NULL) goto failed;
                rank = extended_rank(context, job_index, item->fields[3]);
            }
            if (rank < limit) limit = rank;
            if (item->fields[11] > limit) {
                pending[i] = 0;
                continue;
            }
        }
        included[i] = 1;
        pending[i] = ((uint32_t)item->fields[4] & 0x40000000u) == 0;
    }
    memcpy(enabled, pending, count * sizeof(*pending));
    memcpy(participating, included, count * sizeof(*included));
    free(included);
    free(pending);
    return 1;

failed:
    free(included);
    free(pending);
    return 0;
}

int cg_character_equipment_level_limit(const cg_character_item *const equipment[8],
                                        int level, const cg_job_table *jobs, int job,
                                        int (*extended_rank)(void *context, int job_index, int type),
                                        void *context, int *limit)
{
    int job_index;
    int pending = level;
    size_t i;

    if (equipment == NULL || limit == NULL) return 0;
    job_index = cg_job_find_index(jobs, job);
    for (i = 0; i < 8; ++i) {
        const cg_character_item *item = equipment[i];

        if (item == NULL) continue;
        if (job_index >= 0) {
            unsigned type = (unsigned)item->fields[3];
            int rank;

            if (type == 55) type = 17;
            if (type < 62) rank = jobs->entries[job_index].fields[9 + type];
            else {
                if (extended_rank == NULL) return 0;
                rank = extended_rank(context, job_index, item->fields[3]);
            }
            if (rank < item->fields[11]) continue;
        }
        if (item->fields[45] == 12 && item->fields[46] < pending) pending = item->fields[46];
    }
    *limit = pending;
    return 1;
}

int cg_character_recipe_materials(const cg_item_recipe *recipe, const cg_item_template_table *templates,
                                    const cg_character_item *const materials[], const int slots[],
                                    size_t count, int *available_slot)
{
    int candidate;
    size_t i;

    if (recipe == NULL || templates == NULL || available_slot == NULL || count > 5 ||
        (count != 0 && (materials == NULL || slots == NULL)) ||
        (templates->count != 0 && templates->entries == NULL)) return -1;
    candidate = *available_slot;
    for (i = 0; i < 5; ++i) {
        int id = recipe->fields[4 + i];
        int required = recipe->fields[9 + i];
        size_t j;

        if (cg_item_template_find(templates, id) == NULL) continue;
        for (j = 0; j < count; ++j) {
            const cg_character_item *item = materials[j];

            if (item == NULL || item->fields[0] != id || item->fields[9] < required) continue;
            if (candidate == -1 && item->fields[9] == required) candidate = slots[j];
            break;
        }
        if (j == count) return 0;
    }
    *available_slot = candidate;
    return 1;
}

int cg_character_recipe_failure(int skill_id, const int32_t attributes[3], int32_t reduction,
                                    cg_item_template_random random, void *context, int *failed)
{
    int32_t penalty = 0;
    int32_t threshold;
    volatile double first;
    volatile double second;
    volatile double combined;

    if (attributes == NULL || failed == NULL) return 0;
    if ((uint32_t)skill_id - 200u < 15u) {
        if (attributes[0] < 51 && attributes[1] < 51) {
            first = (double)item_signed_value(50u - (uint32_t)attributes[0]) * 0.34;
            second = (double)item_signed_value(50u - (uint32_t)attributes[1]) * 0.66;
            combined = first + second;
            penalty = truncate_value(combined);
        }
    } else if (skill_id == 215 || skill_id == 216) {
        if (attributes[1] <= 50 && attributes[2] <= 50) {
            first = (double)item_signed_value(50u - (uint32_t)attributes[1]) * (skill_id == 215 ? 0.5 : 0.34);
            second = (double)item_signed_value(50u - (uint32_t)attributes[2]) * (skill_id == 215 ? 0.5 : 0.66);
            combined = first + second;
            penalty = truncate_value(combined);
        }
    }
    first = (double)item_signed_value(100u - (uint32_t)reduction) * 0.01;
    combined = first * (double)penalty;
    threshold = truncate_value(combined);
    if (threshold != 0 && random == NULL) return 0;
    *failed = threshold != 0 && random(context, 1, 1000) <= threshold;
    return 1;
}

int cg_character_recipe_bonus(cg_character_item *item, int skill_id, const int32_t attributes[3],
                                    int pet_assisted, cg_item_template_random random, void *context)
{
    volatile double first;
    volatile double second;
    volatile double combined;
    int32_t threshold = 0;

    if (item == NULL || attributes == NULL) return 0;
    if ((uint32_t)skill_id - 200u < 15u) {
        volatile float rate = 1.0f;
        volatile float base;
        volatile float result;
        int field = skill_id <= 206 ? 18 : 19;

        if (attributes[0] >= 50 && attributes[1] >= 50) {
            first = (double)item_signed_value((uint32_t)attributes[0] - 50u) * 0.34;
            second = (double)item_signed_value((uint32_t)attributes[1] - 50u) * 0.66;
            combined = first + second;
            combined = combined * 0.001;
            combined = combined + 1.0;
            rate = (float)combined;
        }
        base = (float)item->fields[field];
        result = base * rate;
        item->fields[field] = truncate_value((double)result);
        return 1;
    }
    if (skill_id != 215 && skill_id != 216) return 1;
    if (random == NULL) return 0;
    if (attributes[1] >= 50 && attributes[2] >= 50) {
        first = (double)item_signed_value((uint32_t)attributes[1] - 50u) * (skill_id == 215 ? 0.5 : 0.34);
        second = (double)item_signed_value((uint32_t)attributes[2] - 50u) * (skill_id == 215 ? 0.5 : 0.66);
        combined = first + second;
        threshold = item_signed_value((uint32_t)truncate_value(combined) +
                                        ((0u - (uint32_t)pet_assisted) & 100u));
    }
    if (random(context, 1, 1000) <= threshold) {
        int32_t quantity = item_signed_value((uint32_t)item->fields[9] + 1u);

        if (quantity <= item->fields[10]) item->fields[9] = quantity;
    }
    return 1;
}

cg_map_result cg_character_recipe_apply_material(cg_character_item *item, const cg_character_item *material,
                                                    const cg_character_recipe_material_context *context)
{
    const cg_item_material *selected;
    cg_map_result result;
    int mapped;
    int id;

    if (item == NULL || material == NULL || context == NULL || context->materials == NULL ||
        (context->materials->count != 0 && context->materials->entries == NULL) ||
        (context->mappings != NULL && (context->mappings->count > context->mappings->capacity ||
            (context->mappings->count != 0 && context->mappings->entries == NULL)))) return CG_MAP_INVALID_ARGUMENT;
    mapped = cg_item_material_mappings_find(context->mappings, material->fields[0], item->fields[3]);
    result = cg_item_material_select(item->fields[3], mapped, 0, material->fields,
                                        context->category, context->category_context, &id);
    if (result != CG_MAP_OK || id < 0) return result;
    selected = cg_item_material_find(context->materials, id);
    if (selected == NULL) return CG_MAP_OK;
    return cg_item_material_apply_fields(selected, item->fields, context->scale_enabled,
                                            context->scale_percent, context->random, context->random_context);
}

int32_t cg_character_recipe_fp_cost(int32_t rank, int32_t level, int32_t reduction, int cooking_reduction)
{
    int32_t rate = item_signed_value(100u - (uint32_t)reduction);
    int32_t cost;
    volatile double first;
    volatile double adjusted;

    if (rate < 1) rate = 1;
    first = (double)item_signed_value((uint32_t)level - 1u) * 0.05;
    adjusted = 1.0 - first;
    adjusted = adjusted * (double)item_signed_value((uint32_t)rank * 20u);
    cost = truncate_value(adjusted);
    first = (double)cost * (double)rate;
    adjusted = first * 0.01;
    cost = truncate_value(adjusted);
    if (cooking_reduction) {
        adjusted = (double)cost * 0.9;
        cost = truncate_value(adjusted);
    }
    return cost < 1 ? 1 : cost;
}

int32_t cg_character_item_judge_cost(int32_t rank, int32_t reduction)
{
    int32_t rate = item_signed_value(100u - (uint32_t)reduction);
    int32_t cost;
    volatile double adjusted;

    if (rate < 1) rate = 1;
    adjusted = (double)rate * 0.01;
    adjusted = adjusted * (double)item_signed_value((uint32_t)rank * 10u);
    cost = truncate_value(adjusted);
    return cost < 1 ? 1 : cost;
}

int cg_character_item_judge_roll(const cg_character_login_state *owner, const cg_character_item *item,
                                    int32_t level, int32_t adjustment, int enforce_level,
                                    cg_item_template_random random, void *context, int *success)
{
    int32_t chance = -1;

    if (owner == NULL || owner->integers[0] != 1 || item == NULL || random == NULL || success == NULL) return 0;
    if (!enforce_level || item->fields[11] <= level) {
        uint32_t bits = (uint32_t)level * 10u + 50u - (uint32_t)item->fields[11] * 10u + (uint32_t)adjustment;
        volatile double first;
        volatile double second;
        volatile double combined;

        bits *= 100u;
        first = (double)item_signed_value((uint32_t)owner->integers[58] - 50u) * 0.16;
        second = (double)item_signed_value((uint32_t)owner->integers[59] - 50u) * 0.84;
        combined = first + second;
        combined = combined * 0.1;
        combined = combined + (double)item_signed_value(bits);
        chance = truncate_value(combined);
        if (chance < 0) chance = 0;
    }
    *success = random(context, 1, 10000) < chance;
    return 1;
}

int cg_character_item_repair_chance(const cg_character_login_state *owner, const cg_character_item *item,
                                    int32_t level, int32_t adjustment, int32_t *out)
{
    uint32_t bits;
    volatile double first;
    volatile double second;
    volatile double combined;

    if (owner == NULL || owner->integers[0] != 1 || item == NULL || out == NULL) return 0;
    bits = ((uint32_t)level * 10u + 50u - (uint32_t)item->fields[11] * 10u + (uint32_t)adjustment) * 100u;
    first = (double)item_signed_value((uint32_t)owner->integers[57] - 50u) * 0.5;
    second = (double)item_signed_value((uint32_t)owner->integers[58] - 50u) * 0.5;
    combined = first + second;
    combined = combined * 0.1;
    combined = combined + (double)item_signed_value(bits);
    *out = truncate_value(combined);
    return 1;
}

int cg_character_item_repair_roll(const cg_character_login_state *owner, const cg_character_item *item,
                                    int32_t level, int32_t adjustment, int enforce_level, int pet_assisted,
                                    cg_item_template_random random, void *context, int *success)
{
    int32_t chance = -1;

    if (owner == NULL || owner->integers[0] != 1 || item == NULL || random == NULL || success == NULL) return 0;
    if (!enforce_level || item->fields[11] <= level) {
        if (!cg_character_item_repair_chance(owner, item, level, adjustment, &chance)) return 0;
        if (pet_assisted) chance = item_signed_value((uint32_t)chance + 1000u);
        if (chance < 0) chance = 0;
    }
    *success = random(context, 1, 10000) < chance;
    return 1;
}

int cg_character_item_repair(cg_character_item *item, int pet_assisted)
{
    volatile double repaired;
    int32_t durability;

    if (item == NULL) return 0;
    if (pet_assisted) {
        uint32_t bits = (uint32_t)item->fields[13] * 3u + (uint32_t)item->fields[65] * 2u;

        repaired = (double)item_signed_value(bits) * 0.2;
    } else {
        repaired = (double)item_signed_value((uint32_t)item->fields[13] - (uint32_t)item->fields[65]) * 0.5;
        repaired = repaired + (double)item->fields[65];
    }
    durability = truncate_value(repaired);
    if (durability < 1) durability = 1;
    item->fields[13] = durability;
    item->fields[65] = durability;
    return 1;
}

cg_character_item_mark_rejection cg_character_item_mark_check(const cg_character_item *item, const char *cdkey)
{
    if (item == NULL || cdkey == NULL || memchr(item->strings[2], '\0', sizeof(item->strings[2])) == NULL ||
        memchr(item->strings[4], '\0', sizeof(item->strings[4])) == NULL) return CG_CHARACTER_MARK_INVALID;
    if (((uint32_t)item->fields[4] & 1u) != 0 && item->strings[2][0] != '\0' &&
        strcmp(item->strings[4], cdkey) != 0) return CG_CHARACTER_MARK_OTHER_OWNER;
    if (item->fields[63] == 0) return CG_CHARACTER_MARK_UNIDENTIFIED;
    if (item->fields[10] >= 2) return CG_CHARACTER_MARK_STACKABLE;
    return CG_CHARACTER_MARK_ALLOWED;
}

int cg_character_item_mark(cg_character_item *item, const char *text, const char *cdkey)
{
    if (item == NULL || text == NULL || cdkey == NULL) return 0;
    if (text[0] == '\0') {
        item->strings[2][0] = '\0';
        item->fields[4] = item_signed_value((uint32_t)item->fields[4] & ~3u);
        item->strings[4][0] = '\0';
    } else {
        copy_text(item->strings[2], (const unsigned char *)text, strlen(text));
        item->fields[4] = item_signed_value(((uint32_t)item->fields[4] & ~2u) | 1u);
        copy_text(item->strings[4], (const unsigned char *)cdkey, strlen(cdkey));
    }
    return 1;
}

int32_t cg_character_gather_cost(int32_t reduction)
{
    int32_t rate = item_signed_value(100u - (uint32_t)reduction);
    int32_t cost;
    volatile double adjusted;

    if (rate < 1) rate = 1;
    adjusted = (double)rate * 0.01;
    cost = truncate_value(adjusted);
    return cost < 1 ? 1 : cost;
}

int cg_character_gather_failure(const cg_character_login_state *owner, int kind, int32_t total,
                                    int32_t base, int32_t reduction, int pet_assisted, int32_t *out)
{
    int32_t threshold;
    uint32_t bits;
    volatile double adjusted;
    volatile double rate;

    if (owner == NULL || owner->integers[0] != 1 || out == NULL) return 0;
    if (base < 0) base = 0;
    bits = (uint32_t)total * (uint32_t)owner->integers[38];
    adjusted = (double)item_signed_value(bits) * 0.01;
    adjusted = adjusted + (double)base;
    threshold = truncate_value(adjusted);
    bits = 500u - (uint32_t)owner->integers[59] - (uint32_t)owner->integers[kind == 0 ? 57 : 58];
    rate = (double)item_signed_value(bits) * 0.002;
    adjusted = rate * (double)threshold;
    threshold = truncate_value(adjusted);
    rate = (double)item_signed_value(100u - (uint32_t)reduction) * 0.01;
    adjusted = rate * (double)threshold;
    threshold = truncate_value(adjusted);
    if (pet_assisted) {
        rate = (double)threshold * 0.1;
        adjusted = (double)threshold - rate;
        threshold = truncate_value(adjusted);
    }
    *out = threshold;
    return 1;
}

int cg_character_gather_quantity(cg_character_item *item, const cg_character_login_state *owner,
                                    cg_item_template_random random, void *context)
{
    int32_t first;
    int32_t second;
    int32_t threshold;
    volatile double adjusted;
    volatile double other;

    if (item == NULL || owner == NULL || owner->integers[0] != 1) return 0;
    first = owner->integers[57];
    second = owner->integers[58];
    if (first < 50 && second < 50) {
        if (random == NULL) return 0;
        adjusted = (double)item_signed_value(50u - (uint32_t)first) * 0.84;
        other = (double)item_signed_value(50u - (uint32_t)second) * 0.16;
        adjusted = adjusted + other;
        threshold = truncate_value(adjusted);
        if (threshold <= random(context, 1, 10000)) {
            int32_t quantity = item_signed_value((uint32_t)item->fields[9] - 1u);

            if (quantity > 0) item->fields[9] = quantity;
        }
    } else if (first > 50 && second > 50) {
        if (random == NULL) return 0;
        adjusted = (double)item_signed_value((uint32_t)first - 50u) * 0.84;
        other = (double)item_signed_value((uint32_t)second - 50u) * 0.16;
        adjusted = adjusted + other;
        threshold = truncate_value(adjusted);
        if (random(context, 1, 10000) <= threshold) {
            int32_t quantity = item_signed_value((uint32_t)item->fields[9] + 1u);

            if (quantity <= item->fields[10]) item->fields[9] = quantity;
        }
    }
    return 1;
}

int cg_character_item_box_durability(cg_character_item *item, cg_item_template_random random, void *context)
{
    int roll;
    int percent = 100;
    int32_t durability;
    double ratio = 1.0;

    if (item == NULL) return 0;
    if ((uint32_t)item->fields[3] >= 24u) return 1;
    if (random == NULL) return 0;
    roll = random(context, 1, 100);
    if (roll < 1 || roll > 100) return 0;
    if (roll <= 10) percent = random(context, 1, 24);
    else if (roll <= 35) percent = random(context, 25, 49);
    else if (roll <= 75) percent = random(context, 50, 74);
    else if (roll <= 90) percent = random(context, 75, 99);
    if ((roll <= 10 && (percent < 1 || percent > 24)) ||
        (roll > 10 && roll <= 35 && (percent < 25 || percent > 49)) ||
        (roll > 35 && roll <= 75 && (percent < 50 || percent > 74)) ||
        (roll > 75 && roll <= 90 && (percent < 75 || percent > 99))) return 0;
    if (roll <= 90) ratio = (double)percent * 0.01;
    durability = truncate_value((double)item->fields[13] * ratio);
    item->fields[65] = durability > 0 ? durability : 1;
    return 1;
}

int cg_character_item_add_fame(const cg_character_item *item, cg_character_login_state *owner,
                                int32_t maximum_fame, cg_item_template_random random, void *context, int32_t *amount)
{
    int32_t gain;
    int32_t total;

    if (item == NULL || owner == NULL || owner->integers[0] != 1 || random == NULL || amount == NULL) return 0;
    gain = random(context, item->fields[46], item->fields[47]);
    if (gain > maximum_fame) gain = 0;
    total = item_signed_value((uint32_t)owner->integers[61] + (uint32_t)gain);
    if (total > maximum_fame) total = maximum_fame;
    owner->integers[61] = total;
    *amount = gain;
    return 1;
}

int cg_character_item_reveal_lottery(cg_character_item *item, int kind,
                                        const cg_localized_messages *messages, cg_character_lottery_reveal *out)
{
    static const int symbols[3] = {974, 987, 994};
    cg_character_lottery_reveal pending = {0};
    char prefix[128] = {0};
    int previous;
    int symbol;
    int i;
    int j;
    int written;

    if (item == NULL || out == NULL || (unsigned)kind >= 3u ||
        (uint32_t)item->fields[70] > 6u || (uint32_t)item->fields[71] > 6u) return 0;
    pending.prize = item->fields[70];
    previous = item->fields[71];
    pending.revealed = previous;
    pending.already_complete = previous == 6;
    if (pending.already_complete) {
        *out = pending;
        return 1;
    }
    symbol = (unsigned char)item->strings[3][previous];
    if (symbol < 1 || symbol > 6) return 0;
    pending.revealed = previous + 1;
    for (i = 0; i < pending.revealed; ++i) {
        for (j = i + 1; j < pending.revealed; ++j) {
            if (item->strings[3][i] == item->strings[3][j]) ++pending.pairs;
        }
    }
    memcpy(prefix, item->strings[2], (size_t)previous * 2);
    written = snprintf(pending.text, sizeof(pending.text), "%s%s", prefix,
                        cg_localized_message_get(messages, symbols[kind] + symbol - 1));
    if (written < 0) return 0;
    item->fields[71] = pending.revealed;
    if (pending.revealed != 6 || pending.prize == 6) {
        copy_text(item->strings[2], (const unsigned char *)pending.text, strlen(pending.text));
        if (pending.revealed == 6) {
            const char *name = cg_localized_message_get(messages, 983);

            copy_text(item->strings[0], (const unsigned char *)name, strlen(name));
        } else if (pending.pairs != 0) {
            const char *name = cg_localized_message_get(messages, pending.pairs == 1 ? 984 : 985);

            copy_text(item->strings[0], (const unsigned char *)name, strlen(name));
        }
    }
    *out = pending;
    return 1;
}

int cg_character_item_lottery_prize(cg_character_item *item, const cg_character_lottery_reveal *reveal,
                                    const cg_localized_messages *messages)
{
    char name[1024];
    int written;

    if (item == NULL || reveal == NULL || reveal->revealed != 6 || (unsigned)reveal->prize >= 6u ||
        memchr(reveal->text, '\0', sizeof(reveal->text)) == NULL) return 0;
    written = snprintf(name, sizeof(name), cg_localized_message_get(messages, 981), reveal->prize + 1);
    if (written < 0) return 0;
    copy_text(item->strings[2], (const unsigned char *)reveal->text, strlen(reveal->text));
    copy_text(item->strings[0], (const unsigned char *)name, strlen(name));
    return 1;
}

int cg_character_item_key_targets(const cg_character_item *key, int32_t targets[16])
{
    int32_t pending[16];
    char arguments[32];
    char *field;
    size_t i;

    if (key == NULL || targets == NULL) return -1;
    if (key->fields[3] != 28) return 0;
    if (memchr(key->strings[3], '\0', sizeof(key->strings[3])) == NULL) return -1;
    memcpy(arguments, key->strings[3], sizeof(arguments));
    field = arguments;
    for (i = 0; i < 16; ++i) {
        char *next;

        if (field == NULL) {
            pending[i] = -1;
            continue;
        }
        next = strchr(field, ',');
        if (next != NULL) *next++ = '\0';
        pending[i] = atoi(field);
        field = next;
    }
    memcpy(targets, pending, sizeof(pending));
    return 1;
}

int cg_character_item_key_matches(const cg_character_item *key, int32_t target)
{
    int32_t targets[16];
    int result = cg_character_item_key_targets(key, targets);
    size_t i;

    if (result != 1) return result;
    for (i = 0; i < 16; ++i) {
        if (targets[i] == target) return 1;
    }
    return 0;
}

int cg_character_item_map_hint(const cg_character_login_state *owner, const cg_dungeon_runtime_entry *target)
{
    static const double angles[65] = {
        0.0, 0.895174, 1.789911, 2.683775, 3.576334,
        4.467159, 5.355825, 6.241914, 7.125016, 8.004729,
        8.880659, 9.752425, 10.619655, 11.481991, 12.339087,
        13.190611, 14.036243, 14.875682, 15.708638, 16.534838,
        17.354025, 18.165957, 18.970408, 19.767169, 20.556045,
        21.336859, 22.109448, 22.873665, 23.629378, 24.376469,
        25.114835, 25.844388, 26.565051, 27.276763, 27.979474,
        28.673147, 29.357754, 30.03328, 30.699723, 31.357085,
        32.005383, 32.64464, 33.274888, 33.896167, 34.508523,
        35.112011, 35.706691, 36.29263, 36.869898, 37.438572,
        37.998732, 38.550465, 39.093859, 39.629005, 40.156,
        40.67494, 41.185925, 41.689059, 42.184443, 42.672185,
        43.15239, 43.625165, 44.09062, 44.548862, 45.0
    };
    int32_t dx;
    int32_t dy;
    int32_t distance;
    float x;
    float y;
    float fraction;
    float angle;
    int quadrant;
    int lower;
    int upper;

    if (owner == NULL || target == NULL || owner->integers[0] != 1) return 0;
    if (owner->integers[3] == 1 || (owner->integers[3] == 0 &&
        (owner->integers[4] == 100 || owner->integers[4] == 300 || owner->integers[4] == 400))) return 1020;
    if (owner->integers[3] == 0 && owner->integers[4] == 777) return 1018;
    if (owner->integers[3] != target->fields[1]) return 1015;
    if (owner->integers[4] != target->fields[2]) return 1005;
    dx = item_signed_value((uint32_t)target->fields[3] - (uint32_t)owner->integers[5]);
    dy = item_signed_value((uint32_t)target->fields[4] - (uint32_t)owner->integers[6]);
    distance = item_signed_value((uint32_t)dx * (uint32_t)dx + (uint32_t)dy * (uint32_t)dy);
    if (distance < 10000) return 1014;
    x = (float)dx;
    y = (float)dy;
    quadrant = x < 0.0f ? 1 : 0;
    if (y < 0.0f) quadrant = x < 0.0f ? 3 : 2;
    if (x < 0.0f) x = -x;
    if (y < 0.0f) y = -y;
    if (y <= x) fraction = y / x * 64.0f;
    else {
        quadrant += 4;
        fraction = x / y * 64.0f;
    }
    lower = (int)fraction;
    fraction -= (float)lower;
    upper = lower + 1 > 64 ? 64 : lower + 1;
    angle = (float)angles[lower] * (1.0f - fraction) + (float)angles[upper] * fraction;
    switch (quadrant) {
    case 1: angle = 180.0f - angle; break;
    case 2: angle = 360.0f - angle; break;
    case 3: angle += 180.0f; break;
    case 4: angle = 90.0f - angle; break;
    case 5: angle += 90.0f; break;
    case 6: angle += 270.0f; break;
    case 7: angle = 270.0f - angle; break;
    default: break;
    }
    angle += 180.0f;
    if (angle >= 360.0f) angle -= 360.0f;
    if (angle < 22.5f || angle >= 337.5f) return 1013;
    if (angle < 67.5f) return 1006;
    if (angle < 112.5f) return 1007;
    if (angle < 157.5f) return 1008;
    if (angle < 202.5f) return 1009;
    if (angle < 247.5f) return 1010;
    if (angle < 292.5f) return 1011;
    return 1012;
}

int cg_character_item_map_target(cg_character_item *item, const cg_dungeon_runtime_table *runtime,
                                    int32_t server, cg_item_template_random random, void *context, size_t *index)
{
    size_t i;
    int count = 0;
    int selected;
    uint32_t cached;

    if (item == NULL || runtime == NULL || index == NULL || runtime->count > INT32_MAX ||
        (runtime->count != 0 && runtime->entries == NULL)) return -1;
    if (item->fields[70] != 0 || item->fields[71] != 0) {
        if (item->fields[73] != server) return 2;
        cached = (uint32_t)item->fields[72];
        if ((size_t)cached < runtime->count && runtime->entries[cached].second == item->fields[70] &&
            runtime->entries[cached].first == item->fields[71]) {
            *index = cached;
            return 1;
        }
        for (i = 0; i < runtime->count; ++i) {
            if (runtime->entries[i].active != 0 && runtime->entries[i].second == item->fields[70] &&
                runtime->entries[i].first == item->fields[71]) {
                *index = i;
                return 1;
            }
        }
        return 3;
    }
    for (i = 0; i < runtime->count; ++i) {
        int floor = runtime->entries[i].fields[2];

        if (runtime->entries[i].active != 0 && (floor == 100 || floor == 200 || floor == 400)) ++count;
    }
    if (count == 0) return 0;
    if (random == NULL) return -1;
    selected = random(context, 0, count - 1);
    if (selected < 0 || selected >= count) return -1;
    for (i = 0; i < runtime->count; ++i) {
        const cg_dungeon_runtime_entry *entry = runtime->entries + i;
        int floor = entry->fields[2];

        if (entry->active != 0 && (floor == 100 || floor == 200 || floor == 400) && selected-- == 0) {
            item->fields[70] = entry->second;
            item->fields[71] = entry->first;
            item->fields[72] = (int32_t)i;
            item->fields[73] = server;
            *index = i;
            return 1;
        }
    }
    return -1;
}

int cg_character_item_drop_dice(cg_character_item *item, const cg_localized_messages *messages,
                                    cg_item_template_random random, void *context)
{
    int roll;
    const char *name;

    if (item == NULL || random == NULL) return 0;
    roll = random(context, 0, 5);
    if (roll < 0 || roll > 5) return 0;
    name = cg_localized_message_get(messages, 966 + roll);
    item->fields[70] = item->fields[1];
    item->fields[1] = 0x6795 + roll;
    copy_text(item->strings[1], (const unsigned char *)name, strlen(name));
    return 1;
}

int cg_character_item_pickup_dice(cg_character_item *item)
{
    if (item == NULL || memchr(item->strings[0], '\0', sizeof(item->strings[0])) == NULL) return 0;
    item->fields[1] = item->fields[70];
    memcpy(item->strings[1], item->strings[0], sizeof(item->strings[1]));
    return 1;
}

int cg_character_item_show_window(cg_character_item *item, const cg_character_login_state *owner)
{
    if (item == NULL || owner == NULL || owner->integers[0] != 1 ||
        memchr(owner->cdkey, '\0', sizeof(owner->cdkey)) == NULL) return 0;
    memcpy(item->strings[3], owner->cdkey, sizeof(item->strings[3]));
    item->fields[70] = owner->integers[49];
    item->fields[71] = 7;
    item->fields[72] = item->fields[1];
    return 1;
}

int cg_character_item_warp_destination(const cg_character_item *item, int32_t destination[4])
{
    char arguments[32];
    char *field;
    int32_t pending[4];
    size_t i;

    if (item == NULL || destination == NULL ||
        memchr(item->strings[3], '\0', sizeof(item->strings[3])) == NULL) return -1;
    memcpy(arguments, item->strings[3], sizeof(arguments));
    field = arguments;
    for (i = 0; i < 4; ++i) {
        char *next = strchr(field, '|');

        if (next != NULL) *next++ = '\0';
        pending[i] = atoi(field);
        if (i < 3) {
            if (next == NULL) return 0;
            field = next;
        }
    }
    memcpy(destination, pending, sizeof(pending));
    return 1;
}

int cg_character_item_exchange_target(const cg_character_item *item, cg_item_template_random random,
                                        void *context, int *item_id)
{
    char text[32];
    char *start;
    int32_t weights[64];
    int ids[64];
    size_t count = 0;
    size_t i;
    int32_t total = 0;
    int32_t roll;

    if (item == NULL || item_id == NULL || memchr(item->strings[3], '\0', sizeof(item->strings[3])) == NULL) return -1;
    *item_id = -1;
    memcpy(text, item->strings[3], sizeof(text));
    start = text;
    for (;;) {
        char *next = strchr(start, ',');
        char *value;
        int32_t weight;

        if (next != NULL) *next++ = '\0';
        weight = atoi(start);
        total = item_signed_value((uint32_t)total + (uint32_t)weight);
        if (weight <= 0 || count == 64) return 0;
        value = strchr(start, ':');
        if (value == NULL) break;
        weights[count] = weight;
        ids[count++] = atoi(value + 1);
        if (next == NULL) break;
        start = next;
    }
    if (count == 0) return 0;
    if (random == NULL) return -1;
    roll = random(context, 1, total);
    for (i = 0; i < count; ++i) {
        if (roll <= weights[i]) {
            *item_id = ids[i];
            return 1;
        }
        roll = item_signed_value((uint32_t)roll - (uint32_t)weights[i]);
    }
    return 0;
}

int cg_character_item_stamp(cg_character_item *item, const cg_character_login_state *owner, int *stamped)
{
    uint32_t flags;

    if (item == NULL || owner == NULL || stamped == NULL || owner->integers[0] != 1 ||
        memchr(owner->name, '\0', sizeof(owner->name)) == NULL ||
        memchr(owner->cdkey, '\0', sizeof(owner->cdkey)) == NULL ||
        memchr(item->strings[4], '\0', sizeof(item->strings[4])) == NULL) return -1;
    flags = (uint32_t)item->fields[4];
    if (((flags & 1u) != 0 && item->strings[4][0] != '\0') ||
        item->fields[3] == 47 || item->fields[10] >= 2) return 0;
    if ((flags & 2u) != 0 && strcmp(item->strings[4], owner->cdkey) == 0) {
        flags &= ~2u;
        item->strings[2][0] = '\0';
        item->strings[4][0] = '\0';
        *stamped = 0;
    } else {
        flags |= 2u;
        copy_text(item->strings[2], (const unsigned char *)owner->name, strlen(owner->name));
        copy_text(item->strings[4], (const unsigned char *)owner->cdkey, strlen(owner->cdkey));
        *stamped = 1;
    }
    item->fields[4] = item_signed_value(flags & ~1u);
    return 1;
}
