#include "character_pets.h"

#include <string.h>

int cg_character_pet_prepare_head_covers(cg_character_pet_slot *pet,
                                            const cg_head_cover_table *covers,
                                            const cg_head_gear_table *gear, int mode)
{
    int32_t ids[5] = {0};
    int enabled[5] = {0};
    size_t i;

    if (pet == NULL || !pet->present || pet->pet.fields[0] != 3) return 0;
    for (i = 0; i < 5; ++i) {
        if (!pet->equipment[i].present) continue;
        ids[i] = pet->equipment[i].item.fields[0];
        enabled[i] = pet->equipment[i].runtime_enabled;
    }
    return cg_head_cover_select(covers, gear, mode, ids, enabled, 5, pet->head_effects);
}

int cg_character_pet_object_record(const cg_character_pet_slot *pet, const cg_map_object *object,
                                    int head_mode, const cg_head_gear_table *gear,
                                    char *output, size_t capacity, size_t *length)
{
    cg_world_character_object display = {0};
    char effects[256];
    int32_t flags;
    size_t effects_length;

    if (pet == NULL || !pet->present || pet->pet.fields[0] != 3 || object == NULL ||
        object->fields[0] != 1 || object->number != pet->map_object || output == NULL || length == NULL ||
        memchr(pet->pet.strings[0], '\0', sizeof(pet->pet.strings[0])) == NULL ||
        memchr(pet->pet.strings[1], '\0', sizeof(pet->pet.strings[1])) == NULL) return -1;
    if ((pet->other_flags & (1u << 6)) != 0) return 0;
    if (!cg_world_protocol_character_effects(head_mode, pet->head_effects, gear,
                                            effects, sizeof(effects), &effects_length, &flags)) return -1;
    display.kind = 3;
    display.number = object->number;
    display.x = object->fields[3];
    display.y = object->fields[4];
    display.direction = pet->pet.fields[7];
    display.image = pet->pet.fields[1];
    display.level = pet->pet.fields[8];
    display.name_color = pet->pet.fields[44];
    display.name = pet->pet.strings[0];
    display.own_title = pet->pet.strings[1];
    display.guild_name = "";
    display.guild_title = "";
    display.title = "";
    display.extra_flags = flags;
    display.extra = effects;
    return cg_world_protocol_character_record(&display, output, capacity, length) ? 1 : -1;
}
