#include "character_area.h"

int cg_character_area_update(const cg_character_login_state *character,
                                const cg_map_registry *maps, const cg_encounter_file *encounters,
                                cg_character_area_state *area)
{
    const cg_encounter_record *record;
    cg_character_area_state pending;
    int first = 0;
    int second = 0;

    if (character == NULL || maps == NULL || encounters == NULL || area == NULL ||
        character->integers[0] != 1 || !cg_map_registry_contains(maps,
            (unsigned)character->integers[3], character->integers[4],
            character->integers[5], character->integers[6])) return 0;
    pending = *area;
    record = cg_encounter_file_find_at(encounters, maps, (unsigned)character->integers[3],
                                        character->integers[4], character->integers[5],
                                        character->integers[6]);
    if (record != NULL) {
        first = pending.override_8a0 > 0 ? pending.override_8a0 : record->fields[8];
        if (first < 0) first = 0;
        if (first > 100) first = 100;
        second = record->fields[9];
        if (pending.override_8a4 > 0 && pending.override_89c < 1 && pending.override_8a0 > 0) {
            second = pending.override_8a0;
        }
        if (second > 100) second = 100;
        if (second < 0) second = 0;
    }
    pending.values[0] = first;
    pending.values[1] = second;
    pending.previous = first;
    pending.transition = 0;
    *area = pending;
    return 1;
}
