#include "battle_roster.h"

#include <string.h>

int cg_battle_character_read(const cg_battle_character_access *access, int number,
                                cg_battle_character_view *out)
{
    cg_battle_character_view pending = {0};
    cg_character_runtime *character;
    const cg_character_pet_slot *pet;
    const cg_character_pet_slot *mount;
    cg_character_runtime *owner;

    if (access == NULL || out == NULL || number < 0) return 0;
    pending.rider = -1;
    pending.mount = -1;
    pending.owner = -1;
    character = cg_character_pool_get(access->characters, number);
    if (character != NULL) {
        pending.kind = character->state.integers[0];
        pending.state = character->work_698;
        pending.flags = character->state.data_flags;
        pending.hp = character->state.integers[9];
        pending.level = character->state.integers[8];
        pending.luck = character->status.luck;
        pending.type_state = character->work_7f4;
        pending.row = character->state.integers[247];
        if (pending.kind == 1) {
            pending.mounted = character->work_7d8 != -1;
            mount = cg_character_pool_pet(access->characters, number, 0, character->work_7d8);
            if (mount != NULL) pending.mount = mount->number;
        }
    }
    else {
        pet = cg_character_pool_get_pet(access->characters, number);
        if (pet == NULL) return access->other == NULL ? 0 : access->other(access->context, number, out);
        pending.kind = pet->pet.fields[0];
        pending.state = pet->work_698;
        pending.flags = pet->pet.data_flags;
        pending.hp = pet->pet.fields[9];
        pending.level = pet->pet.fields[8];
        pending.luck = pet->status.luck;
        pending.type_state = pet->work_7f4;
        pending.owner = pet->owner_number;
        owner = pet->work_858 == 0 ? NULL : cg_character_pool_get(access->characters, pet->work_85c);
        if (owner != NULL) pending.rider = owner->number;
    }
    *out = pending;
    return 1;
}

int cg_battle_roster_combination_mark(cg_battle_roster *roster, int position, int severity, int *side)
{
    cg_battle_entry *entry;
    int field;

    if (roster == NULL || position < 0 || position >= 20 || severity < 0 || severity > 2 ||
        side == NULL || *side < 0 || *side > 1) return 0;
    *side |= position >= 10;
    if (severity == 0) return 1;
    if (*side == 1 && position < 10) {
        /* The native sticky side crosses the 0x90-byte gap between the rosters. */
        entry = &roster->entries[0][position + 1];
        field = 39;
    } else {
        entry = &roster->entries[*side][position - *side * 10];
        field = 3;
    }
    entry->fields[field] = (int32_t)((uint32_t)entry->fields[field] | 1u);
    return 1;
}

void cg_battle_entry_reset(cg_battle_entry *entry)
{
    size_t i;

    if (entry == NULL) return;
    entry->character = -1;
    entry->fields[0] = -1;
    entry->fields[1] = -1;
    entry->fields[2] = 0;
    entry->fields[3] = 0;
    entry->fields[7] = 0;
    entry->fields[10] = -1;
    for (i = 12; i < 46; ++i) entry->fields[i] = 0;
    entry->fields[46] = -1;
    entry->fields[47] = -1;
    for (i = 48; i < 73; ++i) entry->fields[i] = 0;
    for (i = 73; i < 76; ++i) entry->fields[i] = -1;
}

void cg_battle_roster_initialize(cg_battle_roster *roster)
{
    int side;
    int slot;

    if (roster == NULL) return;
    memset(roster, 0, sizeof(*roster));
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 11; ++slot) cg_battle_entry_reset(&roster->entries[side][slot]);
    }
}

void cg_battle_entry_effects(const cg_battle_entry *entry, cg_battle_effects *out)
{
    if (entry == NULL || out == NULL) return;
    memcpy(out->work_e0, entry->fields + 54, sizeof(out->work_e0));
    out->work_f0 = entry->fields[58];
    out->physics_absorb = entry->fields[59];
    out->physics_reflect = entry->fields[60];
    out->physics_nullify = entry->fields[61];
    out->magic_absorb = entry->fields[62];
    out->magic_reflect = entry->fields[63];
    out->magic_nullify = entry->fields[64];
    out->work_10c = entry->fields[65];
    out->work_110 = entry->fields[66];
    out->work_114 = entry->fields[67];
    out->work_118 = entry->fields[68];
    out->work_11c = entry->fields[69];
    out->work_120 = entry->fields[70];
    out->recovery_count = entry->fields[71];
    out->reverse_count = entry->fields[72];
    out->effect_parameter = entry->fields[7];
    out->recovery_parameter = entry->fields[5];
}

int cg_battle_entry_modifier(cg_battle_entry *entry, int action, int32_t amount, int32_t turns,
                                int self, uint32_t *actor_flags)
{
    uint32_t value = (uint32_t)amount;
    uint32_t count;
    int field;

    if (actor_flags == NULL || (self != 0 && self != 1)) return -1;
    switch (action) {
    case 36: field = 57; break;
    case 67: field = 54; break;
    case 68: field = 54; value = 0u - value; break;
    case 69: field = 55; break;
    case 70: field = 55; value = 0u - value; break;
    case 71: field = 56; break;
    case 72: field = 56; value = 0u - value; break;
    case 83: field = 57; value = 0u - value; break;
    default: return -1;
    }
    if ((*actor_flags & UINT32_C(0x40000)) != 0) return 1;
    if (entry == NULL) return 0;
    count = (uint32_t)turns + (uint32_t)self;
    *actor_flags |= UINT32_C(0x40000);
    entry->fields[46] = action;
    entry->fields[47] = count <= INT32_MAX ? (int32_t)count : -1 - (int32_t)(UINT32_MAX - count);
    entry->fields[field] = value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
    return 1;
}

int cg_battle_entry_leave(cg_battle_entry *entry, cg_item_pool *items)
{
    uint32_t position;
    int field;

    if (entry == NULL || items == NULL) return -1;
    position = (uint32_t)entry->fields[0] + 100u;
    entry->fields[0] = position <= INT32_MAX ? (int32_t)position : -1 - (int32_t)(UINT32_MAX - position);
    entry->character = -1;
    entry->fields[2] = 0;
    for (field = 73; field < 76; ++field) {
        if (entry->fields[field] != -1) cg_item_pool_release(items, entry->fields[field]);
        entry->fields[field] = -1;
    }
    for (field = 65; field < 72; ++field) entry->fields[field] = 0;
    return 1;
}

void cg_battle_entry_set_effects(cg_battle_entry *entry, const cg_battle_effects *effects)
{
    if (entry == NULL || effects == NULL) return;
    memcpy(entry->fields + 54, effects->work_e0, sizeof(effects->work_e0));
    entry->fields[58] = effects->work_f0;
    entry->fields[59] = effects->physics_absorb;
    entry->fields[60] = effects->physics_reflect;
    entry->fields[61] = effects->physics_nullify;
    entry->fields[62] = effects->magic_absorb;
    entry->fields[63] = effects->magic_reflect;
    entry->fields[64] = effects->magic_nullify;
    entry->fields[65] = effects->work_10c;
    entry->fields[66] = effects->work_110;
    entry->fields[67] = effects->work_114;
    entry->fields[68] = effects->work_118;
    entry->fields[69] = effects->work_11c;
    entry->fields[70] = effects->work_120;
    entry->fields[71] = effects->recovery_count;
    entry->fields[72] = effects->reverse_count;
    entry->fields[7] = effects->effect_parameter;
    entry->fields[5] = effects->recovery_parameter;
}

static int normalized(int character, const cg_battle_character_access *access)
{
    cg_battle_character_view view;
    cg_battle_character_view rider;

    if (cg_battle_character_read(access, character, &view) != 1) return -1;
    if (view.kind == 3 && cg_battle_character_read(access, view.rider, &rider) == 1) return view.rider;
    return character;
}

static const cg_battle_entry *find(const cg_battle_roster *roster, int character,
                                    const cg_battle_character_access *access, int *side, int *slot)
{
    int s;
    int i;

    if (roster == NULL) return NULL;
    character = normalized(character, access);
    if (character < 0) return NULL;
    for (s = 0; s < 2; ++s) {
        for (i = 0; i < 11; ++i) {
            if (roster->entries[s][i].character == character) {
                *side = s;
                *slot = i;
                return &roster->entries[s][i];
            }
        }
    }
    return NULL;
}

int cg_battle_roster_slot(const cg_battle_roster *roster, int character,
                            const cg_battle_character_access *access)
{
    int side;
    int slot;

    if (find(roster, character, access, &side, &slot) == NULL) return -1;
    return slot == 10 ? 50 + side : slot;
}

int cg_battle_roster_position(const cg_battle_roster *roster, int character,
                                const cg_battle_character_access *access)
{
    const cg_battle_entry *entry;
    int side;
    int slot;

    entry = find(roster, character, access, &side, &slot);
    if (entry == NULL) return -1;
    return slot == 10 ? 50 + side : side * 10 + entry->fields[0];
}

int cg_battle_roster_character(const cg_battle_roster *roster, int position,
                                const cg_battle_character_access *access)
{
    const cg_battle_entry *entry;
    cg_battle_character_view view;
    cg_battle_character_view mount;
    int side;
    int slot;

    if (roster == NULL || position < 0) return -1;
    if (position == 50 || position == 51) return roster->entries[position - 50][10].character;
    if (position >= 20) return -1;
    side = position >= 10;
    for (slot = 0; slot < 10; ++slot) {
        entry = &roster->entries[side][slot];
        if ((int64_t)entry->fields[0] + (int64_t)entry->fields[1] * 10 != position) continue;
        if (cg_battle_character_read(access, entry->character, &view) != 1) return -1;
        if (view.kind == 1 && cg_battle_character_read(access, view.mount, &mount) == 1) return view.mount;
        return entry->character;
    }
    return -1;
}

int cg_battle_roster_alive(const cg_battle_roster *roster, int position,
                            const cg_battle_character_access *access)
{
    cg_battle_character_view view;
    int number = cg_battle_roster_character(roster, position, access);

    return cg_battle_character_read(access, number, &view) == 1 && view.state != 0 &&
                view.state != 5 && (view.flags & 1u) == 0 && view.hp > 0;
}

int cg_battle_roster_count(const cg_battle_roster *roster, int side,
                            const cg_battle_character_access *access)
{
    cg_battle_character_view view;
    int count = 0;
    int slot;

    if (side < 0 || side > 1) return -3;
    if (roster == NULL) return -7;
    for (slot = 0; slot < 10; ++slot) {
        if (cg_battle_character_read(access, roster->entries[side][slot].character, &view) == 1 &&
            view.kind != 3 && (view.flags & 1u) == 0) ++count;
    }
    return count;
}

void cg_battle_roster_clear_action_counts(cg_battle_roster *roster, int side, int character,
                                            const cg_battle_character_access *access)
{
    int slot;

    if (roster == NULL || side < 0 || side > 1) return;
    character = normalized(character, access);
    if (character < 0) return;
    for (slot = 0; slot < 10; ++slot) {
        cg_battle_entry *entry = &roster->entries[side][slot];

        if (entry->character != character) continue;
        entry->fields[44] = 0;
        entry->fields[45] = 0;
    }
}

int cg_battle_roster_separate_riding(cg_battle_roster *roster, int rider, int pet,
                                       uint32_t *rider_flags, uint32_t pet_flags,
                                       const cg_battle_character_access *access)
{
    cg_battle_character_view view;
    cg_battle_character_view owner;
    cg_battle_entry *rider_entry;
    cg_battle_entry *pet_entry;
    cg_battle_entry *source;
    cg_battle_entry *destination;
    int rider_side;
    int rider_slot;
    int pet_side;
    int pet_slot;
    int position;

    if (roster == NULL || rider_flags == NULL ||
        cg_battle_character_read(access, rider, &owner) != 1 || owner.kind != 1 ||
        cg_battle_character_read(access, pet, &view) != 1 || view.kind != 3 ||
        cg_battle_character_read(access, view.rider, &owner) == 1 ||
        find(roster, rider, access, &rider_side, &rider_slot) == NULL || rider_slot >= 10 ||
        find(roster, pet, access, &pet_side, &pet_slot) == NULL || pet_slot >= 10 || pet_side != rider_side) return -1;
    rider_entry = &roster->entries[rider_side][rider_slot];
    pet_entry = &roster->entries[pet_side][pet_slot];
    position = rider_entry->fields[0];
    if (position < 0 || position >= 10) return -1;
    source = &roster->entries[rider_side][position];
    destination = &roster->entries[rider_side][(position + 5) % 10];
    memcpy(rider_entry->fields + 65, pet_entry->fields + 65, sizeof(rider_entry->fields[0]) * 6);
    if (rider_entry->fields[70] > 0) destination->fields[6] = source->fields[6];
    if ((pet_flags & UINT32_C(0x40000)) == 0) {
        *rider_flags &= ~UINT32_C(0x40000);
        source->fields[46] = source->fields[47] = 0;
        memset(rider_entry->fields + 54, 0, sizeof(rider_entry->fields[0]) * 4);
        destination->fields[46] = destination->fields[47] = 0;
    } else {
        *rider_flags |= UINT32_C(0x40000);
        memcpy(destination->fields + 46, source->fields + 46, sizeof(destination->fields[0]) * 2);
        memcpy(rider_entry->fields + 54, pet_entry->fields + 54, sizeof(rider_entry->fields[0]) * 4);
    }
    destination->fields[44] = source->fields[44];
    memcpy(rider_entry->fields + 71, pet_entry->fields + 71, sizeof(rider_entry->fields[0]) * 2);
    destination->fields[5] = source->fields[5];
    memcpy(rider_entry->fields + 59, pet_entry->fields + 59, sizeof(rider_entry->fields[0]) * 6);
    destination->fields[7] = source->fields[7];
    return 1;
}

int cg_battle_roster_mount_effects(cg_battle_entry *rider, cg_battle_entry *pet,
                                      cg_battle_entry *front, cg_battle_entry *rear,
                                      uint32_t rider_flags, uint32_t *pet_flags)
{
    static const int primary[4] = {65, 68, 69, 70};
    int active = 0;
    int overlap = 0;
    int source;
    int previous;
    int category;
    int i;
    int j;

    if (rider == NULL || pet == NULL || front == NULL || rear == NULL || pet_flags == NULL) return -1;
    for (i = 0; i < 4; ++i) if (pet->fields[primary[i]] > 0) active = 1;
    if (!active) {
        for (i = 0; i < 4; ++i) {
            if (rider->fields[primary[i]] < 1) continue;
            source = rider->fields[primary[i]];
            for (j = 0; j < 4; ++j) pet->fields[primary[j]] = j == i ? source : 0;
            break;
        }
    } else {
        for (i = 0; i < 3; ++i) {
            j = primary[i];
            if (pet->fields[j] > 0 && pet->fields[j] < rider->fields[j]) {
                pet->fields[j] = rider->fields[j];
                break;
            }
        }
        if (i == 3 && pet->fields[70] > 0 && front->fields[6] < rear->fields[6])
            front->fields[6] = rear->fields[6];
    }
    if ((*pet_flags & UINT32_C(0x40000)) == 0) {
        if ((rider_flags & UINT32_C(0x40000)) != 0) {
            *pet_flags |= UINT32_C(0x40000);
            memcpy(pet->fields + 54, rider->fields + 54, sizeof(pet->fields[0]) * 4);
        }
    } else {
        for (i = 54; i < 58; ++i)
            if (pet->fields[i] > 0 && rider->fields[i] > 0) overlap = 1;
        if (overlap && rear->fields[47] < pet->fields[47])
            memcpy(pet->fields + 54, rider->fields + 54, sizeof(pet->fields[0]) * 4);
        front->fields[46] = rear->fields[46];
        front->fields[47] = rear->fields[47];
    }
    if (front->fields[44] < rear->fields[44]) front->fields[44] = rear->fields[44];
    if (pet->fields[72] < rider->fields[72]) pet->fields[72] = rider->fields[72];
    if (pet->fields[71] > 0 || rider->fields[71] > 0) {
        category = pet->fields[71] > 0 ? rear->fields[5] / 10000 : 0;
        if (category < front->fields[5] / 10000) pet->fields[71] = rider->fields[71];
        else if (front->fields[5] / 10000 < category) front->fields[5] = rear->fields[5];
        else if (pet->fields[71] < rider->fields[71]) pet->fields[71] = rider->fields[71];
    }
    active = 0;
    for (i = 59; i < 65; ++i) if (pet->fields[i] > 0) active = 1;
    if (!active) memcpy(pet->fields + 59, rider->fields + 59, sizeof(pet->fields[0]) * 6);
    else {
        static const int order[6] = {60, 59, 63, 62, 61, 64};
        int skip_physics_nullify = pet->fields[60] < 1 && pet->fields[59] < 1 &&
            pet->fields[63] < 1 && pet->fields[62] > 0 && pet->fields[62] < rider->fields[62];

        for (i = 0; i < 6; ++i) {
            j = order[i];
            if (j == 61 && skip_physics_nullify) continue;
            previous = pet->fields[j];
            if (previous < 1) continue;
            source = rider->fields[j];
            if (j == 61 || j == 64) {
                if (source < 1 || front->fields[7] < rear->fields[7]) front->fields[7] = rear->fields[7];
            }
            if (previous < source) pet->fields[j] = source;
        }
    }
    return 1;
}

int cg_battle_roster_summon_slots(const cg_battle_roster *roster, const cg_battle_character_access *access,
                                    int slots[10], int positions[10])
{
    cg_battle_character_view view;
    int count = 0;
    int i;
    int j;

    if (roster == NULL || access == NULL || slots == NULL || positions == NULL) return -1;
    for (i = 0; i < 10; ++i) {
        if (cg_battle_character_read(access, roster->entries[1][i].character, &view) == 1) continue;
        slots[count] = i;
        positions[count] = i;
        for (j = 0; j < 10; ++j) {
            if (roster->entries[1][j].fields[0] != i) continue;
            positions[count] = i < 5 ? i + 5 : i - 5;
            break;
        }
        ++count;
    }
    return count;
}

int cg_battle_roster_insert(cg_battle_roster *roster, int side, int side_kind, int character,
                            int preferred_slot, const cg_battle_character_access *access, int *slot)
{
    cg_battle_character_view view;
    cg_battle_character_view occupant;
    cg_battle_entry *entry;
    int begin;
    int end;
    int position;
    int offset = 0;
    int i;

    if (roster == NULL || slot == NULL || side < 0 || side > 1 ||
        cg_battle_character_read(access, character, &view) != 1) return 6;
    if (view.kind == 2) {
        if (side_kind != 1) return 5;
        if (preferred_slot < 0 || preferred_slot >= 10) return 6;
        begin = preferred_slot;
        end = 10;
        position = 0;
    }
    else {
        if (side_kind != 0) return 5;
        if (view.kind == 1) {
            begin = 0;
            end = 5;
            position = 0;
            offset = view.row == 1 ? 5 : 0;
        }
        else if (view.kind == 3) {
            begin = cg_battle_roster_slot(roster, view.owner, access);
            position = cg_battle_roster_position(roster, view.owner, access);
            if (begin < 0 || begin >= 5 || position < side * 10 || position >= side * 10 + 10) return 6;
            begin += 5;
            end = begin + 1;
            position -= side * 10;
            position = position < 5 ? position + 5 : position - 5;
        }
        else return 5;
    }
    for (i = begin; i < end; ++i) {
        if (cg_battle_character_read(access, roster->entries[side][i].character, &occupant) != 1) break;
    }
    if (i == end) return 4;
    entry = &roster->entries[side][i];
    cg_battle_entry_reset(entry);
    entry->character = character;
    if (view.kind != 3) position = i + offset;
    entry->fields[0] = position;
    entry->fields[1] = side;
    entry->fields[4] = position < 5;
    *slot = i;
    return 0;
}
