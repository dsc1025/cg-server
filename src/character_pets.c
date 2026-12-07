#include "character_pets.h"

#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static int32_t integer(const cg_character_snapshot *row, size_t column)
{
    return row->values[column] == NULL ? 0 : atoi((const char *)row->values[column]);
}

static void copy_text(char *output, size_t capacity, const unsigned char *value, size_t length)
{
    size_t used = 0;

    if (value == NULL) length = 0;
    while (used < length && value[used] != '\0' && used < capacity - 1) {
        size_t width = value[used] >= 0x80 ? 2 : 1;

        if (width > length - used || width > capacity - used - 1) break;
        used += width;
    }
    if (used != 0) memcpy(output, value, used);
    output[used] = '\0';
}

int cg_character_pet_prepare_state_refs(const cg_character_pet_slot *const pets[5], const int32_t states[5],
                                    int riding_slot, cg_character_pet_state_plan *out)
{
    cg_character_pet_state_plan pending = {{0}, -1, -1};
    int battle_count = 0;
    int standby_count = 0;
    size_t i;

    if (pets == NULL || states == NULL || out == NULL) return -1;
    for (i = 0; i < 5; ++i) {
        uint8_t value = (uint8_t)states[i];
        uint8_t state = value & 0xefu;

        if (state > 3) return 0;
        if (state == 3) {
            pending.states[i] = 3;
            continue;
        }
        if (state == 2) {
            ++battle_count;
            pending.battle_slot = (int)i;
        } else if (state == 1) {
            ++standby_count;
        }
        if ((value & 0x10u) != 0) {
            size_t skill;

            if (pending.display_slot != -1 || pets[i] == NULL || !pets[i]->present) return 0;
            for (skill = 0; skill < 10 && pets[i]->pet.skills[skill] != 25600; ++skill) {}
            if (skill == 10) return 0;
            if (riding_slot != -1) value = state;
            else pending.display_slot = (int)i;
        }
        pending.states[i] = value;
    }
    if (battle_count > 1 || standby_count > 3 || (standby_count == 3 && battle_count != 0) ||
        (riding_slot != -1 && riding_slot != pending.battle_slot)) return 0;
    *out = pending;
    return 1;
}

int cg_character_pet_prepare_states(const cg_character_pet_slot pets[5], const int32_t states[5],
                                    int riding_slot, cg_character_pet_state_plan *out)
{
    const cg_character_pet_slot *references[5];
    size_t i;

    if (pets == NULL) return -1;
    for (i = 0; i < 5; ++i) references[i] = pets + i;
    return cg_character_pet_prepare_state_refs(references, states, riding_slot, out);
}

int cg_character_pet_read(const cg_character_snapshot *row, cg_character_pet *out)
{
    cg_character_pet pending = {0};
    size_t i;

    if (row == NULL || out == NULL || row->count != 110 ||
        row->values == NULL || row->lengths == NULL) return 0;
    for (i = 0; i < 73; ++i) pending.fields[i] = integer(row, i);
    for (i = 0; i < 10; ++i) {
        pending.skills[i] = integer(row, 73 + i);
        pending.skill_sequences[i] = integer(row, 83 + i);
    }
    for (i = 0; i < 5; ++i) {
        copy_text(pending.strings[i], sizeof(pending.strings[i]),
                    row->values[93 + i], row->lengths[93 + i]);
        pending.bonus[i] = integer(row, 105 + i);
    }
    pending.pool = integer(row, 98);
    pending.place = integer(row, 101);
    pending.data_flags = (uint32_t)integer(row, 102);
    pending.work_894 = integer(row, 103);
    copy_text(pending.extra, sizeof(pending.extra), row->values[104], row->lengths[104]);
    *out = pending;
    return 1;
}

int cg_character_pet_recalculate(cg_character_pet_slot *pet,
                                    const cg_character_stat_tables *stats,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits,
                                    const cg_character_login_state *owner, int32_t charm,
                                    const cg_character_pet_loyalty_context *loyalty)
{
    static const size_t columns[10] = {28, 29, 30, 31, 22, 23, 24, 25, 26, 27};
    cg_character_pet_status_values result = {0};
    cg_character_status_values values = {0};
    cg_character_detail_values details = {0};
    int32_t attributes[5];
    int32_t active[16];
    int enabled[8] = {0};
    int32_t luck;
    size_t count;
    size_t j;

    if (pet == NULL || !pet->present || stats == NULL || suits == NULL || limits == NULL) return 0;
    pet->status_valid = 0;
    pet->status_before_injury_valid = 0;
    if (!cg_character_pet_calculate_base(&pet->pet, stats, attributes, result.values) ||
        !cg_character_pet_loyalty(&pet->pet, owner, charm,
                                    loyalty, &result.loyalty)) return 0;
    result.base_recovery = result.values[6];
    memcpy(result.attributes, attributes, sizeof(result.attributes));
    for (j = 0; j < 10; ++j) result.combat[j] = pet->pet.fields[columns[j]];
    for (j = 0; j < 4; ++j) result.elements[j] = pet->pet.fields[18 + j];
    result.luck = pet->pet.fields[16];
    luck = pet->pet.fields[16];
    if (!cg_character_pet_equipment_stats(pet->equipment, limits->details, limits->luck,
                                            &result, &luck)) return 0;
    for (j = 0; j < 5; ++j) enabled[j] = pet->equipment[j].runtime_enabled;
    memcpy(values.values, result.values, sizeof(values.values));
    memcpy(values.elements, result.elements, sizeof(values.elements));
    memcpy(details.fields, result.combat, sizeof(result.combat));
    values.luck = result.luck;
    if (!cg_character_inventory_suits(pet->equipment, 5, enabled, suits, active, &count) ||
        !cg_character_status_suits(3, suits, active, count, limits, &values, &details, &luck)) return 0;
    if (pet->work_844 == 1) values.values[1] /= 2;
    memcpy(result.values, values.values, sizeof(result.values));
    memcpy(result.elements, values.elements, sizeof(result.elements));
    memcpy(result.combat, details.fields, sizeof(result.combat));
    result.luck = values.luck;
    pet->status_before_injury = result;
    if (values.values[6] < 0) values.values[6] = 0;
    if (!cg_character_status_injury(pet->pet.fields[38], &values, &details)) return 0;
    memcpy(result.values, values.values, sizeof(result.values));
    memcpy(result.elements, values.elements, sizeof(result.elements));
    memcpy(result.combat, details.fields, sizeof(result.combat));
    result.luck = values.luck;
    pet->pet.fields[16] = luck;
    if (pet->pet.fields[9] > result.values[0]) pet->pet.fields[9] = result.values[0];
    if (pet->pet.fields[10] > result.values[1]) pet->pet.fields[10] = result.values[1];
    pet->status = result;
    pet->status_before_injury_valid = 1;
    pet->status_valid = 1;
    return 1;
}

int cg_character_pet_set_owner(cg_character_pet *pet, const cg_character_login_state *owner)
{
    if (pet == NULL || pet->fields[0] != 3 || owner == NULL || owner->integers[0] != 1) return 0;
    copy_text(pet->strings[3], sizeof(pet->strings[3]),
                (const unsigned char *)owner->cdkey, sizeof(owner->cdkey));
    copy_text(pet->strings[4], sizeof(pet->strings[4]),
                (const unsigned char *)owner->name, sizeof(owner->name));
    pet->fields[48] = owner->integers[49];
    return 1;
}

int cg_character_pet_rename(cg_character_pet *pet, const char *cdkey, const char *name)
{
    const char *separator;
    size_t length;

    if (pet == NULL || pet->fields[0] != 3 || cdkey == NULL || name == NULL ||
        strlen(cdkey) >= 32 ||
        memchr(pet->strings[0], '\0', sizeof(pet->strings[0])) == NULL ||
        memchr(pet->strings[2], '\0', sizeof(pet->strings[2])) == NULL) return -1;
    if (pet->strings[2][0] != '\0' && strcmp(pet->strings[2], cdkey) != 0) return 0;
    separator = strchr(name, '|');
    length = separator == NULL ? strlen(name) : (size_t)(separator - name);
    copy_text(pet->strings[1], sizeof(pet->strings[1]), (const unsigned char *)name, length);
    if (name[0] == '\0' || strcmp(pet->strings[0], name) == 0) {
        pet->strings[1][0] = '\0';
        pet->strings[2][0] = '\0';
    } else {
        copy_text(pet->strings[2], sizeof(pet->strings[2]), (const unsigned char *)cdkey, strlen(cdkey));
    }
    return 1;
}

int cg_character_pets_add(cg_character_pet_slot pets[5], const cg_character_login_state *owner,
                            const cg_character_pet_slot *pet)
{
    cg_character_pet_slot pending;
    int32_t maximum = 0;
    size_t slot;
    size_t i;

    if (pets == NULL || pet == NULL || !pet->present || owner == NULL || owner->integers[0] != 1) return -1;
    for (slot = 0; slot < 5 && pets[slot].present; ++slot) {}
    if (slot == 5) return -1;
    pending = *pet;
    if (!cg_character_pet_set_owner(&pending.pet, owner)) return -1;
    for (i = 0; i < 5; ++i) {
        if (pets[i].present && pets[i].sequence > maximum) maximum = pets[i].sequence;
    }
    pending.sequence = maximum == INT32_MAX ? INT32_MIN : maximum + 1;
    pending.pet.place = (int)slot;
    pending.pet.pool = 0;
    pets[slot] = pending;
    return (int)slot;
}

int cg_character_pets_detach(cg_character_pet_slot pets[5], int slot, cg_character_pet_slot *out)
{
    cg_character_pet_slot empty = {0};
    size_t i;

    if (pets == NULL || out == NULL || slot < 0 || slot >= 5) return -1;
    for (i = 0; i < 5; ++i) {
        if (out == pets + i) return -1;
    }
    if (!pets[slot].present) return 0;
    empty.sequence = pets[slot].sequence;
    empty.map_object = -1;
    empty.number = -1;
    empty.owner_number = -1;
    *out = pets[slot];
    pets[slot] = empty;
    return 1;
}

int cg_character_pet_write(const cg_character_pet *pet, const char *cdkey, int registration,
                            cg_character_snapshot **out)
{
    cg_character_snapshot *pending;
    size_t lengths[5];
    size_t extra_length;
    size_t key_length;
    size_t i;
    const char *end;

    if (pet == NULL || cdkey == NULL || out == NULL) return 0;
    key_length = strlen(cdkey);
    if (key_length >= 32) return 0;
    for (i = 0; i < 5; ++i) {
        end = memchr(pet->strings[i], '\0', sizeof(pet->strings[i]));
        if (end == NULL) return 0;
        lengths[i] = (size_t)(end - pet->strings[i]);
    }
    end = memchr(pet->extra, '\0', sizeof(pet->extra));
    if (end == NULL) return 0;
    extra_length = (size_t)(end - pet->extra);
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    pending->values = calloc(110, sizeof(*pending->values));
    pending->lengths = calloc(110, sizeof(*pending->lengths));
    if (pending->values == NULL || pending->lengths == NULL) goto failed;
    pending->count = 110;
    for (i = 0; i < 110; ++i) {
        const char *value;
        size_t length;
        char number[16];

        if (i >= 93 && i < 98) {
            value = pet->strings[i - 93];
            length = lengths[i - 93];
        } else if (i == 99) {
            value = cdkey;
            length = key_length;
        } else if (i == 104) {
            value = pet->extra;
            length = extra_length;
        } else {
            int32_t flags = pet->data_flags <= INT32_MAX ? (int32_t)pet->data_flags :
                                -1 - (int32_t)(UINT32_MAX - pet->data_flags);
            int32_t integer = i < 73 ? pet->fields[i] :
                                i < 83 ? pet->skills[i - 73] :
                                i < 93 ? pet->skill_sequences[i - 83] :
                                i == 98 ? pet->pool : i == 100 ? registration :
                                i == 101 ? pet->place : i == 102 ? flags :
                                i == 103 ? pet->work_894 : pet->bonus[i - 105];
            int size = snprintf(number, sizeof(number), "%d", (int)integer);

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

static int load_pets(const cg_character_rows *rows, int pool, cg_character_pet_slot *pending, size_t count)
{
    size_t i;

    if (rows == NULL || pending == NULL || (rows->count != 0 && rows->rows == NULL)) return 0;
    for (i = 0; i < count; ++i) {
        pending[i].map_object = -1;
        pending[i].number = -1;
        pending[i].owner_number = -1;
    }
    for (i = 0; i < rows->count; ++i) {
        const cg_character_snapshot *row = rows->rows[i];
        int place;

        if (row == NULL || row->count != 110 || row->values == NULL || row->lengths == NULL) return 0;
        place = integer(row, 101);
        if (integer(row, 98) != pool || place < 0 || (size_t)place >= count || pending[place].present) continue;
        if (!cg_character_pet_read(row, &pending[place].pet)) return 0;
        pending[place].present = 1;
    }
    return 1;
}

int cg_character_pets_load(const cg_character_rows *rows, cg_character_pet_slot out[5])
{
    cg_character_pet_slot pending[5] = {0};

    if (out == NULL || !load_pets(rows, 0, pending, 5)) return 0;
    memcpy(out, pending, sizeof(pending));
    return 1;
}

int cg_character_house_pets_load(const cg_character_rows *rows, cg_character_pet_slot out[5])
{
    cg_character_pet_slot pending[5] = {0};

    if (out == NULL || !load_pets(rows, 2, pending, 5)) return 0;
    memcpy(out, pending, sizeof(pending));
    return 1;
}

int cg_character_bank_pets_load(const cg_character_rows *rows, size_t count, cg_character_pet_slot **out)
{
    cg_character_pet_slot *pending;

    if (out == NULL || count == 0 || count > INT_MAX || count > SIZE_MAX / sizeof(*pending)) return 0;
    pending = calloc(count, sizeof(*pending));
    if (pending == NULL) return 0;
    if (!load_pets(rows, 1, pending, count)) {
        free(pending);
        return 0;
    }
    *out = pending;
    return 1;
}

static int load_pet_equipment(const cg_character_rows *rows, cg_character_pet_slot *pets, size_t count,
                                int pool, int base, cg_character_inventory_entry (*pending)[5], uint32_t *weights)
{
    size_t i;

    if (rows == NULL || pets == NULL || (rows->count != 0 && rows->rows == NULL)) return 0;
    for (i = 0; i < rows->count; ++i) {
        const cg_character_snapshot *row = rows->rows[i];
        int place;
        int pet;
        int slot;

        if (row == NULL || row->count != 96 || row->values == NULL || row->lengths == NULL) continue;
        if (integer(row, 90) != pool) continue;
        place = integer(row, 93);
        if (place < base || (size_t)((place - base) / 10) >= count) continue;
        pet = (place - base) / 10;
        slot = (place - base) % 10;
        if (slot >= 5 || !pets[pet].present) continue;
        if (!cg_character_item_read(row, &pending[pet][slot].item)) return 0;
        pending[pet][slot].present = 1;
        pending[pet][slot].runtime_enabled = -1;
        weights[pet] += (uint32_t)pending[pet][slot].item.fields[78];
    }
    for (i = 0; i < count; ++i) {
        memcpy(pets[i].equipment, pending[i], sizeof(pending[i]));
        pets[i].equipment_weight = weights[i] <= INT32_MAX ? (int32_t)weights[i] :
                                        -1 - (int32_t)(UINT32_MAX - weights[i]);
    }
    return 1;
}

int cg_character_house_pets_load_equipment(const cg_character_rows *rows, cg_character_pet_slot pets[5])
{
    cg_character_inventory_entry pending[5][5] = {0};
    uint32_t weights[5] = {0};

    return load_pet_equipment(rows, pets, 5, 40, 4000, pending, weights);
}

int cg_character_pets_load_equipment(const cg_character_rows *rows, cg_character_pet_slot pets[5])
{
    cg_character_inventory_entry pending[5][5] = {0};
    uint32_t weights[5] = {0};

    return load_pet_equipment(rows, pets, 5, 20, 2000, pending, weights);
}

int cg_character_bank_pets_load_equipment(const cg_character_rows *rows, cg_character_pet_slot *pets, size_t count)
{
    cg_character_inventory_entry (*pending)[5];
    uint32_t *weights;
    int result = 0;

    if (count == 0 || count > (size_t)(INT_MAX - 2500) / 10 ||
        count > SIZE_MAX / sizeof(*pending) || count > SIZE_MAX / sizeof(*weights)) return 0;
    pending = calloc(count, sizeof(*pending));
    weights = calloc(count, sizeof(*weights));
    if (pending != NULL && weights != NULL) result = load_pet_equipment(rows, pets, count, 25, 2500, pending, weights);
    free(weights);
    free(pending);
    return result;
}

int cg_character_pet_prepare_weight(cg_character_pet_slot *pet)
{
    uint32_t weight = 0;
    uint32_t attributes = 0;
    int32_t capacity;
    size_t i;

    if (pet == NULL || !pet->present || pet->pet.fields[0] != 3) return 0;
    for (i = 0; i < 5; ++i) {
        if (pet->equipment[i].present) weight += (uint32_t)pet->equipment[i].item.fields[78];
        attributes += (uint32_t)pet->pet.fields[11 + i];
    }
    pet->equipment_weight = weight <= INT32_MAX ? (int32_t)weight :
                                -1 - (int32_t)(UINT32_MAX - weight);
    capacity = pet->pet.work_894;
    if (capacity < 1) {
        capacity = 2000;
        if (pet->pet.fields[8] > 1) {
            int32_t total = attributes <= INT32_MAX ? (int32_t)attributes :
                                -1 - (int32_t)(UINT32_MAX - attributes);
            uint32_t value = (uint32_t)(total / 100) + 2000u + (uint32_t)pet->pet.fields[8] * 8u;

            capacity = value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
        }
        pet->pet.work_894 = capacity;
    }
    if (capacity < pet->equipment_weight) {
        for (i = 0; i < 5; ++i) {
            if (pet->equipment[i].present) pet->equipment[i].runtime_enabled = 0;
        }
    }
    return 1;
}

static int write_pet_equipment(const cg_character_pet_slot *pets, size_t count, int pool, int base,
                                const cg_character_rows *retained, const char *cdkey,
                                int registration, cg_character_rows **out)
{
    cg_character_rows *pending;
    size_t capacity;
    size_t i;
    size_t j;

    if (pets == NULL || retained == NULL || cdkey == NULL || out == NULL || strlen(cdkey) >= 32 ||
        count == 0 || count > (size_t)(INT_MAX - base) / 10 || count > SIZE_MAX / 5 ||
        (retained->count != 0 && retained->rows == NULL) || retained->count > SIZE_MAX - count * 5) return 0;
    capacity = retained->count + count * 5;
    if (capacity > SIZE_MAX / sizeof(*pending->rows)) return 0;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    pending->rows = calloc(capacity, sizeof(*pending->rows));
    if (pending->rows == NULL) goto failed;
    for (i = 0; i < retained->count; ++i) {
        const cg_character_snapshot *row = retained->rows[i];
        int place;

        if (row == NULL || row->count != 96 || row->values == NULL || row->lengths == NULL) goto failed;
        place = integer(row, 93);
        if (integer(row, 90) == pool && place >= base &&
            (size_t)((place - base) / 10) < count && (place - base) % 10 < 5) continue;
        if (!cg_character_snapshot_clone(row, pending->rows + pending->count)) goto failed;
        ++pending->count;
    }
    for (i = 0; i < count; ++i) {
        if (!pets[i].present) continue;
        for (j = 0; j < 5; ++j) {
            cg_character_item item;

            if (!pets[i].equipment[j].present) continue;
            item = pets[i].equipment[j].item;
            item.pool = pool;
            item.place = base + (int)i * 10 + (int)j;
            if (!cg_character_item_write(&item, cdkey, registration, pending->rows + pending->count)) goto failed;
            ++pending->count;
        }
    }
    *out = pending;
    return 1;

failed:
    cg_character_rows_free(pending);
    return 0;
}

int cg_character_pet_equipment_write(const cg_character_pet_slot pets[5],
                                        const cg_character_rows *retained, const char *cdkey,
                                        int registration, cg_character_rows **out)
{
    return write_pet_equipment(pets, 5, 20, 2000, retained, cdkey, registration, out);
}

int cg_character_house_pet_equipment_write(const cg_character_pet_slot pets[5], const cg_character_rows *retained,
                                            const char *cdkey, int registration, cg_character_rows **out)
{
    return write_pet_equipment(pets, 5, 40, 4000, retained, cdkey, registration, out);
}

int cg_character_bank_pet_equipment_write(const cg_character_pet_slot *pets, size_t count,
                                            const cg_character_rows *retained, const char *cdkey,
                                            int registration, cg_character_rows **out)
{
    return write_pet_equipment(pets, count, 25, 2500, retained, cdkey, registration, out);
}

static int write_pets(const cg_character_pet_slot *pets, size_t count, int pool,
                        const cg_character_rows *retained, const char *cdkey,
                        int registration, cg_character_rows **out)
{
    cg_character_rows *pending;
    size_t capacity;
    size_t i;

    if (pets == NULL || retained == NULL || cdkey == NULL || out == NULL || strlen(cdkey) >= 32 ||
        count > INT_MAX || (retained->count != 0 && retained->rows == NULL) ||
        retained->count > SIZE_MAX - count) return 0;
    capacity = retained->count + count;
    if (capacity > SIZE_MAX / sizeof(*pending->rows)) return 0;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    pending->rows = calloc(capacity, sizeof(*pending->rows));
    if (pending->rows == NULL) goto failed;
    for (i = 0; i < retained->count; ++i) {
        const cg_character_snapshot *row = retained->rows[i];
        int place;

        if (row == NULL || row->count != 110 || row->values == NULL || row->lengths == NULL) goto failed;
        place = integer(row, 101);
        if (integer(row, 98) == pool && place >= 0 && (size_t)place < count) continue;
        if (!cg_character_snapshot_clone(row, pending->rows + pending->count)) goto failed;
        ++pending->count;
    }
    for (i = 0; i < count; ++i) {
        cg_character_pet pet;

        if (!pets[i].present) continue;
        pet = pets[i].pet;
        pet.pool = pool;
        pet.place = (int)i;
        if (!cg_character_pet_write(&pet, cdkey, registration, pending->rows + pending->count)) goto failed;
        ++pending->count;
    }
    *out = pending;
    return 1;

failed:
    cg_character_rows_free(pending);
    return 0;
}

int cg_character_pets_write(const cg_character_pet_slot pets[5], const cg_character_rows *retained,
                            const char *cdkey, int registration, cg_character_rows **out)
{
    return write_pets(pets, 5, 0, retained, cdkey, registration, out);
}

int cg_character_house_pets_write(const cg_character_pet_slot pets[5], const cg_character_rows *retained,
                                   const char *cdkey, int registration, cg_character_rows **out)
{
    return write_pets(pets, 5, 2, retained, cdkey, registration, out);
}

int cg_character_bank_pets_write(const cg_character_pet_slot *pets, size_t count,
                                const cg_character_rows *retained, const char *cdkey,
                                int registration, cg_character_rows **out)
{
    if (count == 0) return 0;
    return write_pets(pets, count, 1, retained, cdkey, registration, out);
}

int cg_character_trade_pet_view(const cg_character_pet_slot *pet, cg_world_trade_pet *out)
{
    cg_world_trade_pet pending = {0};
    size_t i;

    if (pet == NULL || !pet->present || pet->pet.fields[0] != 3 || out == NULL ||
        memchr(pet->pet.strings[0], '\0', sizeof(pet->pet.strings[0])) == NULL ||
        memchr(pet->pet.strings[1], '\0', sizeof(pet->pet.strings[1])) == NULL) return 0;
    pending.base_name = pet->pet.strings[0];
    pending.name = pet->pet.strings[1][0] == '\0' ? pending.base_name : pet->pet.strings[1];
    pending.numbers[0] = pet->pet.fields[8];
    pending.numbers[1] = pet->pet.fields[17];
    pending.numbers[2] = pet->status.values[0];
    pending.numbers[3] = pet->status.values[1];
    for (i = 0; i < 5; ++i) pending.numbers[4 + i] = pet->pet.fields[11 + i] / 100;
    pending.numbers[9] = pet->status.loyalty;
    pending.numbers[10] = pet->pet.fields[52];
    pending.numbers[11] = pet->pet.fields[2];
    for (i = 0; i < 5; ++i) pending.numbers[12 + i] = pet->status.values[2 + i];
    for (i = 0; i < 4; ++i) pending.numbers[17 + i] = pet->status.elements[i];
    *out = pending;
    return 1;
}

int cg_character_bank_pet_view(const cg_character_pet_slot *pet, const cg_tech_table *techs, cg_world_bank_pet *out)
{
    cg_world_bank_pet pending = {0};
    size_t i;

    if (pet == NULL || !pet->present || pet->pet.fields[0] != 3 || techs == NULL || out == NULL ||
        (techs->count != 0 && techs->entries == NULL) ||
        memchr(pet->pet.strings[0], '\0', sizeof(pet->pet.strings[0])) == NULL ||
        memchr(pet->pet.strings[1], '\0', sizeof(pet->pet.strings[1])) == NULL) return 0;
    pending.base_name = pet->pet.strings[0];
    pending.name = pet->pet.strings[1][0] == '\0' ? pending.base_name : pet->pet.strings[1];
    pending.numbers[0] = pet->pet.fields[8];
    pending.numbers[1] = pet->pet.fields[17];
    pending.numbers[2] = pet->status.values[0];
    pending.numbers[3] = pet->status.values[1];
    for (i = 0; i < 5; ++i) pending.numbers[4 + i] = pet->pet.fields[11 + i] / 100;
    pending.numbers[9] = pet->status.loyalty;
    pending.numbers[10] = pet->pet.fields[52];
    pending.numbers[11] = pet->pet.fields[2];
    for (i = 0; i < 5; ++i) pending.numbers[12 + i] = pet->status.values[2 + i];
    for (i = 0; i < 4; ++i) pending.numbers[17 + i] = pet->status.elements[i];
    pending.numbers[21] = pet->equipment_weight;
    pending.numbers[22] = pet->pet.work_894;
    for (i = 0; i < 10; ++i) {
        int index = cg_tech_find_index(techs, pet->pet.skills[i]);

        pending.skills[i] = "";
        if (index < 0) continue;
        if (memchr(techs->entries[index].text[0], '\0', sizeof(techs->entries[index].text[0])) == NULL) return 0;
        pending.skills[i] = (const char *)techs->entries[index].text[0];
    }
    *out = pending;
    return 1;
}

int cg_character_bank_batch_pet_view(const cg_character_pet_slot *pet, const cg_tech_table *techs,
                                    cg_world_bank_batch_pet *out)
{
    cg_world_bank_pet view;
    cg_world_bank_batch_pet pending;
    size_t i;

    if (out == NULL || !cg_character_bank_pet_view(pet, techs, &view)) return 0;
    pending.numbers[0] = pet->pet.fields[2];
    pending.numbers[1] = pet->pet.fields[8];
    pending.numbers[2] = pet->pet.fields[17];
    pending.numbers[3] = pet->pet.fields[9];
    pending.numbers[4] = pet->status.values[0];
    pending.numbers[5] = pet->pet.fields[10];
    pending.numbers[6] = pet->status.values[1];
    for (i = 0; i < 5; ++i) pending.numbers[7 + i] = pet->status.values[2 + i];
    for (i = 0; i < 4; ++i) pending.numbers[12 + i] = pet->pet.fields[18 + i];
    pending.numbers[16] = pet->pet.fields[52];
    pending.name = view.name;
    for (i = 0; i < 10; ++i) pending.skills[i] = view.skills[i];
    *out = pending;
    return 1;
}

int cg_character_pet_skills_view(const cg_character_pet *pet, const cg_tech_table *techs,
                                    const cg_message_file *messages, int32_t cost_rate,
                                    cg_world_pet_skill out[10], size_t *count)
{
    cg_world_pet_skill pending[10] = {0};
    size_t used = 0;
    size_t i;

    if (pet == NULL || techs == NULL || out == NULL || count == NULL || pet->fields[0] != 3 ||
        (techs->count != 0 && techs->entries == NULL)) return 0;
    for (i = 0; i < 10; ++i) {
        const cg_tech_record *tech;
        volatile float product;
        double cost;
        int index = cg_tech_find_index(techs, pet->skills[i]);

        if (index < 0) continue;
        tech = techs->entries + index;
        if (memchr(tech->text[0], '\0', sizeof(tech->text[0])) == NULL) return 0;
        pending[used].slot = (int32_t)i;
        pending[used].id = pet->skills[i];
        pending[used].name = (const char *)tech->text[0];
        pending[used].description = cg_message_file_get(messages, tech->fields[1]);
        product = (float)tech->fields[8] * (float)cost_rate;
        cost = (double)product * 0.001;
        pending[used].numbers[0] = cost >= -2147483648.0 && cost < 2147483648.0 ? (int32_t)cost : INT32_MIN;
        pending[used].numbers[1] = tech->fields[4];
        pending[used].numbers[2] = tech->fields[5];
        pending[used].numbers[3] = pet->skill_sequences[i];
        ++used;
    }
    memcpy(out, pending, sizeof(pending));
    *count = used;
    return 1;
}

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_character_pet_pickup_allowed(const cg_character_pet *pet,
                                    const cg_character_login_state *owner,
                                    int32_t maximum_level_difference, int alternate_pass,
                                    int allow_other_named)
{
    int32_t difference;

    if (pet == NULL || owner == NULL || pet->fields[0] != 3 || owner->integers[0] != 1 ||
        (uint32_t)pet->fields[70] - 1u < 3u) return -1;
    difference = signed_value((uint32_t)pet->fields[8] - (uint32_t)owner->integers[8]);
    if (difference > (alternate_pass ? 5 : maximum_level_difference)) return 0;
    if (pet->fields[56] != 0) {
        if (alternate_pass) {
            if (pet->fields[56] < 6 || strcmp(pet->strings[3], owner->cdkey) != 0) return 0;
        } else {
            if ((uint32_t)pet->fields[56] - 1u <= 4u ||
                strcmp(pet->strings[3], owner->cdkey) != 0 ||
                strcmp(pet->strings[4], owner->name) != 0) return 0;
        }
    }
    if (!allow_other_named && pet->strings[1][0] != '\0' && pet->strings[2][0] != '\0' &&
        strncmp(pet->strings[2], owner->cdkey, 32) != 0) return 0;
    return 1;
}

static int32_t truncate_value(double value)
{
    return value >= -2147483648.0 && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

int cg_character_pet_riding_tech(const cg_character_pet *pet)
{
    int selected = -1;
    size_t i;

    if (pet == NULL || pet->fields[0] != 3) return -1;
    for (i = 0; i < 10; ++i) {
        if (pet->skills[i] >= 40330 && pet->skills[i] <= 40332 && pet->skills[i] > selected) selected = pet->skills[i];
    }
    return selected;
}

static int32_t riding_stat(int32_t value, int32_t owner, float rate)
{
    volatile float product = (float)owner * rate;
    volatile float total = (float)value + product;

    return truncate_value((double)total);
}

int cg_character_pet_riding_stats(cg_character_pet_slot *pet, const cg_character_login_state *owner,
                                    const cg_character_status_values *status, const int32_t combat[4], int32_t rate)
{
    volatile float fraction = (float)rate / 100.0f;
    cg_character_status_values values = {0};
    cg_character_detail_values details = {0};
    size_t i;

    if (pet == NULL || !pet->present || pet->pet.fields[0] != 3 || !pet->status_valid || !pet->status_before_injury_valid ||
        owner == NULL || owner->integers[0] != 1 || status == NULL || combat == NULL) return 0;
    pet->status = pet->status_before_injury;
    pet->pet.fields[9] = signed_value((uint32_t)owner->integers[9] + (uint32_t)pet->work_860);
    pet->pet.fields[10] = signed_value((uint32_t)owner->integers[10] + (uint32_t)pet->work_868);
    for (i = 0; i < 2; ++i) {
        pet->status.values[i] = signed_value((uint32_t)pet->status.values[i] + (uint32_t)status->values[i]);
    }
    pet->status.values[2] = riding_stat(pet->status.values[2], status->values[2], fraction);
    pet->status.values[3] = riding_stat(pet->status.values[3], status->values[3], fraction);
    if (status->values[4] > 0) pet->status.values[4] = riding_stat(pet->status.values[4], status->values[4], fraction);
    for (i = 5; i < 7; ++i) {
        if (status->values[i] > 100) pet->status.values[i] = riding_stat(pet->status.values[i], status->values[i] - 100, fraction);
    }
    for (i = 0; i < 4; ++i) pet->status.combat[i] = riding_stat(pet->status.combat[i], combat[i], 0.5f);
    if (pet->status.values[6] < 0) pet->status.values[6] = 0;
    if (pet->pet.fields[9] > pet->status.values[0]) pet->pet.fields[9] = pet->status.values[0];
    if (pet->pet.fields[10] > pet->status.values[1]) pet->pet.fields[10] = pet->status.values[1];
    memcpy(values.values, pet->status.values, sizeof(values.values));
    memcpy(details.fields, pet->status.combat, sizeof(pet->status.combat));
    if (!cg_character_status_injury(pet->pet.fields[38], &values, &details)) return 0;
    memcpy(pet->status.values, values.values, sizeof(pet->status.values));
    memcpy(pet->status.combat, details.fields, sizeof(pet->status.combat));
    return 1;
}

int cg_character_pet_backup_riding_resources(cg_character_pet_slot *pet)
{
    if (pet == NULL || !pet->present || pet->pet.fields[0] != 3 || !pet->status_valid) return 0;
    pet->work_860 = pet->pet.fields[9];
    pet->work_864 = pet->status.values[0];
    pet->work_868 = pet->pet.fields[10];
    pet->work_86c = pet->status.values[1];
    return 1;
}

int cg_character_pet_split_riding_resource(cg_character_pet_slot *pet, cg_character_login_state *owner,
                                            const cg_character_status_values *status, int resource)
{
    int32_t *backup;
    int32_t limit;
    int32_t total;
    int32_t previous;
    int32_t difference;
    int32_t half;
    int32_t remainder;
    int32_t owner_part;
    int32_t pet_part;
    int32_t minimum;

    if (pet == NULL || !pet->present || pet->pet.fields[0] != 3 || !pet->status_valid ||
        owner == NULL || owner->integers[0] != 1 || status == NULL || resource < 0 || resource > 1) return 0;
    backup = resource == 0 ? &pet->work_860 : &pet->work_868;
    limit = resource == 0 ? pet->work_864 : pet->work_86c;
    total = pet->pet.fields[9 + resource];
    if (total < 1) {
        owner->integers[9 + resource] = 0;
        *backup = 0;
        return 1;
    }
    if (total >= pet->status.values[resource]) {
        owner->integers[9 + resource] = status->values[resource];
        *backup = limit;
        return 1;
    }
    previous = signed_value((uint32_t)*backup + (uint32_t)owner->integers[9 + resource]);
    if (previous == total) return 1;
    difference = previous > total ? signed_value((uint32_t)previous - (uint32_t)total) :
                                    signed_value((uint32_t)total - (uint32_t)previous);
    half = difference / 2 - (difference < 0 && difference % 2 != 0);
    remainder = signed_value((uint32_t)difference - (uint32_t)half);
    owner_part = half;
    pet_part = remainder;
    if (half != remainder && (previous > total ? *backup < owner->integers[9 + resource] :
                                                owner->integers[9 + resource] < *backup)) {
        owner_part = remainder;
        pet_part = half;
    }
    minimum = resource == 0 ? 1 : 0;
    if (previous > total) {
        *backup = signed_value((uint32_t)*backup - (uint32_t)pet_part);
        owner->integers[9 + resource] = signed_value((uint32_t)owner->integers[9 + resource] - (uint32_t)owner_part);
        if (owner->integers[9 + resource] < minimum) {
            *backup = signed_value((uint32_t)total - (uint32_t)minimum);
            owner->integers[9 + resource] = minimum;
        }
        if (*backup < 0) {
            owner->integers[9 + resource] = total;
            *backup = 0;
        }
    } else {
        *backup = signed_value((uint32_t)*backup + (uint32_t)pet_part);
        owner->integers[9 + resource] = signed_value((uint32_t)owner->integers[9 + resource] + (uint32_t)owner_part);
        if (owner->integers[9 + resource] > status->values[resource]) {
            owner->integers[9 + resource] = status->values[resource];
            *backup = signed_value((uint32_t)total - (uint32_t)status->values[resource]);
        }
        if (*backup > limit) {
            *backup = limit;
            owner->integers[9 + resource] = signed_value((uint32_t)total - (uint32_t)limit);
        }
    }
    return 1;
}

int cg_character_pet_loyalty(const cg_character_pet *pet,
                                const cg_character_login_state *owner, int32_t charm,
                                const cg_character_pet_loyalty_context *context, int32_t *out)
{
    int32_t divisor;
    int32_t bonus;
    int32_t base;
    int32_t limit;
    volatile float numerator;
    volatile float denominator;
    volatile float quotient;
    volatile float scaled;
    size_t i;

    if (pet == NULL || pet->fields[0] != 3 || out == NULL) return 0;
    if (owner == NULL) {
        *out = 0;
        return 1;
    }
    if (owner->integers[0] != 1 || context == NULL ||
        (context->owner_tech_count != 0 && context->owner_techs == NULL)) return 0;
    divisor = pet->fields[50] < 1 ? 100 : pet->fields[50];
    numerator = (float)signed_value((uint32_t)owner->integers[8] * (uint32_t)charm);
    denominator = (float)signed_value((uint32_t)divisor * (uint32_t)pet->fields[8]);
    quotient = numerator / denominator;
    scaled = quotient * 100.0f;
    base = truncate_value(scaled);
    if (base > 100) base = 100;
    bonus = truncate_value((double)pet->fields[51] * 0.01);
    if (bonus < -100) bonus = -100;
    if (bonus > 100) bonus = 100;
    base = signed_value((uint32_t)base + (uint32_t)bonus);
    if (base > 100) base = 100;
    if (base < 0) base = 0;
    limit = context->default_limit;
    if (context->owner_has_skill) {
        int skill;
        int job_limit;
        int32_t level = owner->integers[8];

        if (context->skills == NULL || context->jobs == NULL || context->techs == NULL ||
            (context->skills->count != 0 && context->skills->entries == NULL) ||
            (context->jobs->count != 0 && context->jobs->entries == NULL) ||
            (context->techs->count != 0 && context->techs->entries == NULL)) return 0;
        skill = cg_skill_find_index(context->skills, 71);
        job_limit = cg_skill_job_limit(context->skills, context->jobs, 71, owner->integers[50]);
        if (context->level_limit < level) level = context->level_limit;
        for (i = context->owner_tech_count; i != 0; --i) {
            int index = cg_tech_find_index(context->techs, context->owner_techs[i - 1]);
            const cg_tech_record *tech;
            int job;

            if (index < 0) continue;
            tech = context->techs->entries + index;
            if (tech->fields[2] != 71 || tech->fields[3] > job_limit ||
                signed_value(((uint32_t)tech->fields[3] - 1u) * 10u) > level) continue;
            if (context->override_level != 0 && context->override_level <= tech->fields[3]) {
                *out = context->override_value;
                return 1;
            }
            job = skill < 0 ? -1 : context->skills->entries[skill].fields[16];
            if (job == owner->integers[52] || job == owner->integers[50]) {
                volatile float first = (float)tech->fields[3] * context->job_rate;
                volatile float second = first * (float)context->skill_rate;
                volatile float value = second * 100.0f;

                if (pet->fields[8] > 0) value = value / (float)pet->fields[8];
                limit = truncate_value(value);
            } else {
                int32_t product = signed_value((uint32_t)tech->fields[3] *
                                                (uint32_t)context->skill_rate * 100u);

                limit = product / (pet->fields[8] > 0 ? pet->fields[8] : 1);
            }
            if (limit < context->default_limit) limit = context->default_limit;
            if (base < limit) {
                *out = base;
                return 1;
            }
            break;
        }
        if (i == 0) {
            *out = base < context->default_limit ? base : context->default_limit;
            return 1;
        }
    }
    if (limit == -2) *out = base < context->default_limit ? base : context->default_limit;
    else if (limit == -1) *out = 0;
    else if (limit == -3) *out = context->override_value;
    else *out = base < limit ? base : limit;
    return 1;
}

int cg_character_pet_adjust_loyalty(cg_character_pet *pet,
                                    const cg_character_login_state *owner,
                                    const cg_character_pet_loyalty_context *context, int32_t amount)
{
    int32_t value;

    if (pet == NULL || pet->fields[0] != 3) return 0;
    value = pet->fields[51];
    if (owner != NULL && owner->integers[0] == 1 && context != NULL && context->owner_has_skill) {
        int skill;
        int job_limit;
        int32_t level = owner->integers[8];
        size_t i;

        if (context->skills == NULL || context->jobs == NULL || context->techs == NULL ||
            (context->owner_tech_count != 0 && context->owner_techs == NULL) ||
            (context->skills->count != 0 && context->skills->entries == NULL) ||
            (context->jobs->count != 0 && context->jobs->entries == NULL) ||
            (context->techs->count != 0 && context->techs->entries == NULL)) return 0;
        skill = cg_skill_find_index(context->skills, 71);
        job_limit = cg_skill_job_limit(context->skills, context->jobs, 71, owner->integers[50]);
        if (context->level_limit < level) level = context->level_limit;
        for (i = context->owner_tech_count; i != 0; --i) {
            int index = cg_tech_find_index(context->techs, context->owner_techs[i - 1]);
            const cg_tech_record *tech;
            int32_t training;
            int job;

            if (index < 0) continue;
            tech = context->techs->entries + index;
            if (tech->fields[2] != 71 || tech->fields[3] > job_limit ||
                signed_value(((uint32_t)tech->fields[3] - 1u) * 10u) > level) continue;
            training = tech->fields[3];
            job = skill < 0 ? -1 : context->skills->entries[skill].fields[16];
            if ((job == owner->integers[52] || job == owner->integers[50]) && context->job_rate != 1.0f) {
                volatile float scaled = (float)training * context->job_rate;

                training = truncate_value(scaled);
            }
            if (training != -1) {
                value = signed_value((uint32_t)value + (uint32_t)training + 1u);
                if (value > 10000) value = 10000;
                if (value < -10000) value = -10000;
            }
            break;
        }
    }
    value = signed_value((uint32_t)value + (uint32_t)amount);
    if (value > 10000) value = 10000;
    if (value < -10000) value = -10000;
    pet->fields[51] = value;
    return 1;
}

int cg_character_pet_calculate_base(const cg_character_pet *pet,
                                    const cg_character_stat_tables *tables,
                                    int32_t attributes[5], int32_t values[7])
{
    cg_character_login_state state = {0};
    int32_t pending_attributes[5];
    int32_t pending_values[7];

    if (pet == NULL || tables == NULL || attributes == NULL || values == NULL || pet->fields[0] != 3) return 0;
    memcpy(state.integers, pet->fields, sizeof(pet->fields));
    if (!cg_character_login_calculate_base(&state, &state, 0, 0, tables,
                                            pending_attributes, pending_values)) return 0;
    memcpy(attributes, pending_attributes, sizeof(pending_attributes));
    memcpy(values, pending_values, sizeof(pending_values));
    return 1;
}

static int32_t equipment_value(int32_t value, int32_t amount, int percent)
{
    uint32_t result;

    if (percent) {
        volatile float first = (float)value;
        volatile float second = (float)amount;
        volatile float product = first * second;
        volatile float increment = product / 100.0f;

        amount = increment >= -2147483648.0 && increment < 2147483648.0 ?
                    (int32_t)increment : INT32_MIN;
    }
    result = (uint32_t)value + (uint32_t)amount;
    return result <= INT32_MAX ? (int32_t)result : -1 - (int32_t)(UINT32_MAX - result);
}

int cg_character_pet_equipment_stats(const cg_character_inventory_entry equipment[5],
                                        const int32_t combat_limits[10], int32_t luck_limit,
                                        cg_character_pet_status_values *values, int32_t *luck)
{
    static const size_t base_fields[7] = {27, 28, 18, 19, 20, 21, 22};
    static const size_t combat_fields[10] = {23, 24, 25, 26, 39, 40, 41, 42, 43, 44};
    cg_character_pet_status_values pending;
    int32_t pending_luck;
    int applied = 0;
    size_t i;
    size_t j;

    if (equipment == NULL || combat_limits == NULL || values == NULL || luck == NULL) return 0;
    pending = *values;
    pending_luck = *luck;
    for (i = 0; i < 5; ++i) {
        const cg_character_item *item = &equipment[i].item;
        int percent;

        if (!equipment[i].present || !equipment[i].runtime_enabled) continue;
        applied = 1;
        percent = item->fields[17] != 0;
        for (j = 0; j < 7; ++j) pending.values[j] = equipment_value(pending.values[j], item->fields[base_fields[j]], percent);
        for (j = 0; j < 10; ++j) pending.combat[j] = equipment_value(pending.combat[j], item->fields[combat_fields[j]], percent);
        pending.luck = equipment_value(pending.luck, item->fields[29], percent);
        for (j = 0; j < 2; ++j) {
            int32_t element = item->fields[32 + j];

            if (element >= 1 && element <= 4) {
                pending.elements[element - 1] = equipment_value(pending.elements[element - 1],
                                                                item->fields[34 + j], percent);
            }
        }
    }
    if (applied) {
        if (pending_luck > luck_limit) pending_luck = luck_limit;
        if (pending_luck < 1) pending_luck = 1;
        for (j = 0; j < 10; ++j) {
            if (pending.combat[j] > combat_limits[j]) pending.combat[j] = combat_limits[j];
            if (pending.combat[j] < -100) pending.combat[j] = -100;
        }
        for (j = 0; j < 4; ++j) {
            if (pending.elements[j] < 0) pending.elements[j] = 0;
            if (pending.elements[j] > 100) pending.elements[j] = 100;
        }
    }
    *values = pending;
    *luck = pending_luck;
    return 1;
}

int cg_character_pet_details_view(const cg_character_pet *pet, const int32_t combat[10],
                                    int32_t sequence, int32_t equipment_weight,
                                    cg_world_pet_details *out)
{
    cg_world_pet_details pending;
    size_t i;

    if (pet == NULL || combat == NULL || out == NULL || pet->fields[0] != 3) return 0;
    for (i = 0; i < 5; ++i) pending.numbers[i] = pet->fields[11 + i];
    for (i = 0; i < 10; ++i) pending.numbers[5 + i] = combat[i];
    pending.numbers[15] = sequence;
    pending.numbers[16] = equipment_weight;
    pending.numbers[17] = pet->work_894;
    pending.numbers[18] = 5;
    *out = pending;
    return 1;
}

int cg_character_pet_status_view(const cg_character_pet *pet,
                                    const cg_character_pet_status_values *values, const char *cdkey,
                                    const cg_experience_table *experience, int use_custom,
                                    int maximum_level, cg_world_pet_status *out)
{
    cg_world_pet_status pending = {0};
    int next;
    size_t i;

    if (pet == NULL || values == NULL || cdkey == NULL || out == NULL || pet->fields[0] != 3 ||
        pet->fields[8] < 0 || pet->fields[8] == INT32_MAX ||
        memchr(pet->strings[0], '\0', sizeof(pet->strings[0])) == NULL ||
        memchr(pet->strings[1], '\0', sizeof(pet->strings[1])) == NULL ||
        memchr(pet->strings[2], '\0', sizeof(pet->strings[2])) == NULL ||
        !cg_level_experience_get(experience, use_custom, maximum_level, pet->fields[8] + 1, &next)) return 0;
    pending.numbers[0] = pet->fields[1];
    pending.numbers[1] = pet->fields[17];
    pending.numbers[2] = pet->fields[9];
    pending.numbers[3] = values->values[0];
    pending.numbers[4] = pet->fields[10];
    pending.numbers[5] = values->values[1];
    pending.numbers[6] = pet->fields[41];
    pending.numbers[7] = next;
    pending.numbers[8] = pet->fields[8];
    for (i = 0; i < 5; ++i) pending.numbers[9 + i] = values->values[2 + i];
    pending.numbers[14] = values->loyalty;
    for (i = 0; i < 4; ++i) pending.numbers[15 + i] = values->elements[i];
    pending.numbers[19] = pet->fields[52];
    pending.numbers[20] = pet->strings[2][0] == '\0' || strcmp(pet->strings[2], cdkey) == 0;
    pending.numbers[21] = pet->fields[70];
    pending.numbers[22] = pet->fields[38];
    memcpy(pending.name, pet->strings[0], sizeof(pending.name));
    memcpy(pending.own_title, pet->strings[1], sizeof(pending.own_title));
    *out = pending;
    return 1;
}

int cg_character_pet_mail_effect_delay(int effect)
{
    static const int delays[4] = {5, 30, 120, 240};

    return (uint32_t)effect < 4u ? delays[effect] : 600;
}

int cg_character_pet_mail_delay(const cg_character_pet *pet)
{
    return pet == NULL ? -1 : cg_character_pet_mail_effect_delay(pet->fields[63]);
}

int cg_character_pet_mail_route(const cg_character_pet *pet, int maximum_bp, uint32_t roll)
{
    uint32_t total = 0;
    int32_t sum;
    uint32_t first;
    uint32_t second;
    uint32_t third;
    size_t i;

    if (pet == NULL || roll >= 100u) return -1;
    if (maximum_bp < 64) {
        uint32_t packed = (uint32_t)pet->fields[45];

        for (i = 0; i < 5; ++i) total += (packed >> (i * 6)) & 0x3fu;
    } else {
        for (i = 0; i < 5; ++i) total += (uint32_t)pet->bonus[i];
    }
    sum = signed_value(total);
    if (sum < 91) {
        first = 40;
        second = 70;
        third = 90;
    } else if (sum < 95) {
        first = 35;
        second = 65;
        third = 85;
    } else if (sum < 100) {
        first = 25;
        second = 50;
        third = 75;
    } else if ((uint32_t)sum - 100u < 5u) {
        first = 15;
        second = 35;
        third = 65;
    } else {
        first = 10;
        second = 30;
        third = 60;
    }
    if (roll < first) return 0;
    if (roll < second) return 1;
    return roll < third ? 2 : 3;
}

int cg_character_pet_mail_roll(const cg_character_pet *pet, int maximum_bp,
                                int (*random)(void *context, uint32_t *value), void *context)
{
    uint32_t value;
    uint64_t product;

    if (pet == NULL || random == NULL) return -1;
    do {
        if (!random(context, &value)) return -1;
        product = (uint64_t)value * 100u;
    } while ((uint32_t)product < 96u);
    return cg_character_pet_mail_route(pet, maximum_bp, (uint32_t)(product >> 32));
}

static const char *const pet_backup_fields[73] = {
    "wht", "bi", "bbi", "md", "fl", "x", "y", "dir", "lv", "hp", "fp", "vi", "str", "tou", "qui",
    "mg", "luc", "tr", "aea", "awa", "afi", "awi", "poi", "sil", "sto", "dar", "con", "amn", "cr",
    "cou", "hit", "avo", "il", "hmsl", "dc", "dmc", "kpc", "llt", "inj", "wint", "lint", "exp",
    "lvup", "ity", "nc", "al", "et", "tf", "orn", "sz", "mly", "val", "slt", "glv", "rar", "ppt",
    "mmd", "pmbi", "pmit", "pmfm", "pmff", "pmfx", "pmfy", "pme", "pmsmc", "pmdp", "rc", "rk",
    "lvp", "pid", "dbs", "hox", "hoy"
};

static const char *const pet_backup_names[5] = {"name", "upn", "ncdk", "ocd", "ocn"};

static int pet_backup_append(char output[4096], size_t *used, const char *key, const char *value)
{
    int written = snprintf(output + *used, 4096 - *used, "%s:%s|", key, value);

    if (written < 0 || (size_t)written >= 4096 - *used) return 0;
    *used += (size_t)written;
    return 1;
}

static int pet_backup_number(char output[4096], size_t *used, const char *key, int32_t value)
{
    char number[16];

    if (snprintf(number, sizeof(number), "%d", (int)value) < 0) return 0;
    return pet_backup_append(output, used, key, number);
}

static int pet_backup_escape(const char text[32], char output[64])
{
    size_t i;
    size_t used = 0;

    if (memchr(text, '\0', 32) == NULL) return 0;
    for (i = 0; text[i] != '\0'; ++i) {
        unsigned char value = (unsigned char)text[i];
        char escaped = value == '\n' ? 'n' : value == ',' ? 'c' :
                        value == '|' ? 'z' : value == '\\' ? 'y' : '\0';

        if (value >= 0x80) {
            if (text[i + 1] == '\0') return 0;
            output[used++] = text[i++];
            output[used++] = text[i];
        } else if (escaped != '\0') {
            output[used++] = '\\';
            output[used++] = escaped;
        } else output[used++] = (char)value;
    }
    output[used] = '\0';
    return 1;
}

static void pet_backup_unescape(char *text)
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

int cg_character_pet_backup_encode(const cg_character_pet *pet, char *output, size_t capacity, size_t *length)
{
    char pending[4096];
    char value[64];
    char key[16];
    size_t used = 0;
    size_t i;

    if (pet == NULL || pet->fields[0] != 3 || output == NULL || length == NULL ||
        memchr(pet->extra, '\0', sizeof(pet->extra)) == NULL) return 0;
    for (i = 0; i < 73; ++i) {
        if (!pet_backup_number(pending, &used, pet_backup_fields[i], pet->fields[i])) return 0;
    }
    for (i = 0; i < 5; ++i) {
        if (!pet_backup_escape(pet->strings[i], value) ||
            !pet_backup_append(pending, &used, pet_backup_names[i], value)) return 0;
    }
    for (i = 0; i < 10; ++i) {
        if (pet->skills[i] < 0) continue;
        snprintf(key, sizeof(key), "psk%d", (int)i);
        snprintf(value, sizeof(value), "%d:%d", (int)pet->skills[i], (int)pet->skill_sequences[i]);
        if (!pet_backup_append(pending, &used, key, value)) return 0;
    }
    if (!pet_backup_number(pending, &used, "mwg", pet->work_894)) return 0;
    for (i = 0; i < 5; ++i) {
        snprintf(key, sizeof(key), "alp%d", (int)i);
        if (!pet_backup_number(pending, &used, key, pet->bonus[i])) return 0;
    }
    if (!pet_backup_append(pending, &used, "uuid", pet->extra) || used >= capacity) return 0;
    memcpy(output, pending, used + 1);
    *length = used;
    return 1;
}

int cg_character_pet_backup_decode(const char *text, const cg_character_pet *defaults, cg_character_pet *out)
{
    cg_character_pet pending;
    char *buffer;
    char *field;
    char *next;
    char *value;
    size_t i;
    size_t length;
    int index;
    int integer_value;
    int bonus_count = 0;

    if (text == NULL || defaults == NULL || out == NULL) return 0;
    length = strlen(text);
    if (length >= 131072) return 0;
    buffer = malloc(length + 1);
    if (buffer == NULL) return 0;
    memcpy(buffer, text, length + 1);
    pending = *defaults;
    for (field = buffer; field != NULL; field = next) {
        next = strchr(field, '|');
        if (next != NULL) *next++ = '\0';
        value = strchr(field, ':');
        if (value == NULL) continue;
        *value++ = '\0';
        for (i = 0; i < 73; ++i) {
            if (strcmp(field, pet_backup_fields[i]) == 0) break;
        }
        if (i != 73) {
            pending.fields[i] = atoi(value);
            continue;
        }
        for (i = 0; i < 5; ++i) {
            if (strcmp(field, pet_backup_names[i]) == 0) break;
        }
        if (i != 5) {
            pet_backup_unescape(value);
            copy_text(pending.strings[i], sizeof(pending.strings[i]), (const unsigned char *)value, strlen(value));
        } else if (strncmp(field, "psk", 3) == 0 && sscanf(field + 3, "%d", &index) == 1 &&
                    (unsigned)index < 10u) {
            char key[16];

            snprintf(key, sizeof(key), "psk%d", index);
            if (strcmp(field, key) == 0) {
                sscanf(value, "%d:%d", pending.skills + index, pending.skill_sequences + index);
            }
        } else if (strstr(field, "alp") != NULL && strlen(field) >= 3 &&
                    sscanf(field + 3, "%d", &index) == 1 && (unsigned)index < 5u &&
                    sscanf(value, "%d", &integer_value) == 1 && integer_value >= 0) {
            pending.bonus[index] = integer_value;
            ++bonus_count;
        } else if (strcmp(field, "uuid") == 0) {
            copy_text(pending.extra, sizeof(pending.extra), (const unsigned char *)value, strlen(value));
        } else if (strcmp(field, "mwg") == 0) {
            if (sscanf(value, "%d", &integer_value) == 1 && integer_value > 0) pending.work_894 = integer_value;
            else {
                uint32_t total = (uint32_t)pending.fields[12] + (uint32_t)pending.fields[11] +
                                    (uint32_t)pending.fields[13] + (uint32_t)pending.fields[14] +
                                    (uint32_t)pending.fields[15];

                pending.work_894 = pending.fields[8] > 1 ?
                    signed_value((uint32_t)(signed_value(total) / 100) + 2000u + (uint32_t)pending.fields[8] * 8u) : 2000;
            }
        } else if (strncmp(field, "flg", 3) == 0 && atoi(field + 3) == 0) {
            pending.data_flags = (uint32_t)atoi(value);
        }
    }
    if (bonus_count != 5) {
        for (i = 0; i < 5; ++i) pending.bonus[i] = (int32_t)((uint32_t)pending.fields[45] >> (24 - i * 6) & 63u);
    }
    free(buffer);
    *out = pending;
    return 1;
}

int cg_character_pet_ground_encode(const cg_character_pet_ground_record *record,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[4096];
    char pending[4352];
    size_t payload_length;
    int written;

    if (record == NULL || output == NULL || length == NULL ||
        !cg_character_pet_backup_encode(&record->pet, payload, sizeof(payload), &payload_length)) return 0;
    written = snprintf(pending, sizeof(pending), "%s|x=%d|y=%d|mapid=%d|floor=%d|time=%lld|%s\n",
                        record->pet.fields[56] == 0 ? "CHAR" : "PETM", (int)record->x, (int)record->y,
                        (int)record->group, (int)record->floor, (long long)record->created, payload);
    if (written < 0 || (size_t)written >= sizeof(pending) || (size_t)written >= capacity) return 0;
    memcpy(output, pending, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_character_pet_ground_decode(const char *text, const cg_character_pet *defaults,
                                    cg_character_pet_ground_record *out)
{
    cg_character_pet_ground_record pending = {0};
    char *buffer;
    char *field;
    char *value;
    char *next;
    size_t length;
    unsigned seen = 0;
    int i;

    if (text == NULL || defaults == NULL || out == NULL) return 0;
    length = strlen(text);
    if (length >= 32768) return 0;
    buffer = malloc(length + 1);
    if (buffer == NULL) return 0;
    memcpy(buffer, text, length + 1);
    field = strchr(buffer, '|');
    if (field == NULL) goto failed;
    *field++ = '\0';
    if (strcmp(buffer, "PETM") != 0 && strcmp(buffer, "CHAR") != 0) goto failed;
    for (i = 0; i < 5; ++i) {
        next = strchr(field, '|');
        if (next == NULL) goto failed;
        *next++ = '\0';
        value = strchr(field, '=');
        if (value == NULL) goto failed;
        *value++ = '\0';
        if (strcmp(field, "x") == 0) {
            pending.x = atoi(value);
            seen |= 1u;
        } else if (strcmp(field, "y") == 0) {
            pending.y = atoi(value);
            seen |= 2u;
        } else if (strcmp(field, "mapid") == 0) {
            pending.group = atoi(value);
            seen |= 4u;
        } else if (strcmp(field, "floor") == 0) {
            pending.floor = atoi(value);
            seen |= 8u;
        } else if (strcmp(field, "time") == 0) {
            pending.created = signed_value((uint32_t)strtoll(value, NULL, 10));
            seen |= 16u;
        }
        field = next;
    }
    length = strlen(field);
    while (length != 0 && (field[length - 1] == '\r' || field[length - 1] == '\n')) field[--length] = '\0';
    if (seen != 31u || !cg_character_pet_backup_decode(field, defaults, &pending.pet)) goto failed;
    free(buffer);
    *out = pending;
    return 1;

failed:
    free(buffer);
    return 0;
}
