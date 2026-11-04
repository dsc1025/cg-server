#include "battle_cover.h"
#include "battle_enemy.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

int cg_battle_cover_equipment_flags(void *context, int character, uint32_t *flags)
{
    cg_character_pool *pool = context;
    cg_character_runtime *owner;
    const cg_character_inventory_entry *item;
    const cg_character_pet_slot *pet;
    int slot;

    if (pool == NULL || flags == NULL) return 0;
    *flags = 0;
    owner = cg_character_pool_get(pool, character);
    if (owner == NULL) {
        pet = cg_character_pool_get_pet(pool, character);
        return pet != NULL && pet->pet.fields[0] == 3;
    }
    if (owner->state.integers[0] == 3) return 1;
    for (slot = 0; slot < 8; ++slot) {
        item = cg_character_pool_inventory_item(pool, character, 0, slot);
        if (item == NULL || item->item.fields[63] == 0 || item->runtime_enabled == 0 ||
            item->item.fields[45] != 13) continue;
        *flags |= UINT32_C(1) << ((uint32_t)item->item.fields[46] & 31u);
    }
    return 1;
}

static const cg_battle_entry *entry(const cg_battle_cover_context *context, int number,
                                      const cg_battle_actor_state *state)
{
    const cg_battle_character_access *characters = context->targets->characters;
    const cg_character_runtime *player = cg_character_pool_get(characters->characters, number);
    const cg_character_pet_slot *pet = cg_character_pool_get_pet(characters->characters, number);
    const cg_battle_entry *cached = NULL;
    int slot;

    if (state->battle != context->battle->number || state->side < 0 || state->side > 1) return NULL;
    if (player != NULL) cached = player->work_820;
    else if (pet != NULL) cached = pet->work_820;
    else if (characters->other == cg_battle_enemy_character_read) {
        const cg_battle_enemy *enemy = cg_battle_enemy_get(characters->context, number);

        if (enemy != NULL) cached = enemy->work_820;
    }
    for (slot = 0; slot < 11; ++slot) {
        if (cached == &context->battle->roster.entries[state->side][slot]) return cached;
    }
    return NULL;
}

static int capable(const cg_battle_entry *current)
{
    return current == NULL ||
                (current->fields[66] < 1 && current->fields[67] < 1 && current->fields[69] < 1);
}

static int rate(const cg_battle_cover_context *context, int number, int tech_id, int32_t *result)
{
    cg_character_runtime *owner;
    cg_character_skill_option_context options = {0};
    const cg_tech_record *tech;
    const char *marker;
    int selected;
    int index;
    int32_t value = 0;

    *result = 0;
    index = cg_tech_find_index(context->targets->techs, tech_id);
    if (index < 0) return 1;
    tech = context->targets->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    marker = strstr((const char *)tech->text[2], "SR:");
    if (marker == NULL) return 1;
    sscanf(marker + 3, "%d", &value);
    owner = cg_character_pool_get(context->targets->characters->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (context->skills == NULL || owner->active_suit_count > 16) return 0;
        options.suits = context->skills->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->targets->random;
        options.context = context->targets->random_context;
        if (!cg_character_skill_option_value(&owner->state, tech, "SR:", value, &options, &value, &selected)) return 0;
        if (selected >= 0) owner->work_a94 = selected;
    }
    *result = value;
    return 1;
}

int cg_battle_cover_select(const cg_battle_cover_context *context, int attacker, int defender,
                            int excluded, int *character)
{
    cg_battle_character_view target;
    cg_battle_character_view view;
    cg_battle_character_view mount;
    cg_battle_actor_state state;
    const cg_battle_entry *current;
    int numbers[10];
    int positions[10];
    int count = 0;
    int target_slot = 0;
    int target_position;
    int side;
    int slot;
    int number;
    int position;
    int ranged;
    int selected = 0;
    int draw;
    int32_t probability;
    uint32_t flags;

    if (context == NULL || context->battle == NULL || context->targets == NULL || character == NULL ||
        context->targets->characters == NULL || context->targets->actors == NULL ||
        context->targets->roster != &context->battle->roster ||
        context->targets->techs == NULL || context->targets->random == NULL ||
        (context->targets->ranged == NULL && context->targets->weapons == NULL) || (context->targets->techs->count != 0 &&
        context->targets->techs->entries == NULL)) return -2;
    *character = -1;
    if (cg_battle_character_read(context->targets->characters, defender, &target) != 1 ||
        cg_battle_actor_read(context->targets->actors, attacker, &state) != 1) return -2;
    target_position = cg_battle_roster_position(&context->battle->roster, defender, context->targets->characters);
    side = target_position > 9 ? 1 : 0;
    if (side != 0) {
        if (excluded < INT_MIN + 10) return -2;
        excluded -= 10;
    }
    ranged = cg_battle_target_ranged(context->targets, attacker);
    if (ranged < 0) return -2;
    if (ranged == 1) {
        if (state.action[0] != 64 && !(state.action[0] == 2506 && attacker == defender)) return -1;
    }
    else if (state.action[0] == 18 || state.action[0] == 4000 ||
                state.action[0] == 28 || state.action[0] == 38) return -1;
    for (slot = 0; slot < 10; ++slot) {
        number = context->battle->roster.entries[side][slot].character;
        if (cg_battle_character_read(context->targets->characters, number, &view) != 1 || (view.flags & 1u)) continue;
        if (view.kind == 1 && view.mounted &&
            cg_battle_character_read(context->targets->characters, view.mount, &mount) == 1) number = view.mount;
        if (number == defender) {
            target_slot = slot;
            continue;
        }
        if (cg_battle_actor_read(context->targets->actors, number, &state) != 1) return -2;
        if (state.target[0] != target_position || slot == excluded || state.action[0] != 40) continue;
        current = entry(context, number, &state);
        if (current == NULL || !capable(current)) continue;
        positions[count] = cg_battle_roster_position(&context->battle->roster, number, context->targets->characters);
        numbers[count++] = number;
    }
    if (count == 0) {
        for (slot = 0; slot < 10; ++slot) {
            current = &context->battle->roster.entries[side][slot];
            number = current->character;
            if (cg_battle_character_read(context->targets->characters, number, &view) != 1 || (view.flags & 1u)) continue;
            if (number == defender) {
                target_slot = slot;
                continue;
            }
            if (slot == excluded) continue;
            if (cg_battle_actor_read(context->targets->actors, number, &state) != 1) return -2;
            if (state.action[0] != 2502 || !capable(entry(context, number, &state)) || view.hp <= target.hp) continue;
            probability = 100;
            if (current->fields[8] != -1 && !rate(context, number, state.tech[0], &probability)) return -2;
            draw = context->targets->random(context->targets->random_context, 0, 100);
            if (draw < 0 || draw > 100) return -2;
            if (draw >= probability) continue;
            positions[count] = cg_battle_roster_position(&context->battle->roster, number, context->targets->characters);
            numbers[count++] = number;
        }
        if (count == 0) return -1;
    }
    if (count > 1) {
        selected = context->targets->random(context->targets->random_context, 0, count - 1);
        if (selected < 0 || selected >= count) return -2;
    }
    position = positions[selected];
    if ((uint32_t)position < 11u) {
        /* Native uses the absolute position here, even for side 1 position 10. */
        context->battle->roster.entries[side][position].fields[8] = target_slot;
        if (cg_battle_actor_read(context->targets->actors, numbers[selected], &state) != 1) return -2;
        if (state.action[0] == 2502) context->battle->work_70 = position;
        else {
            if (context->equipment_flags != NULL) {
                if (!context->equipment_flags(context->context, numbers[selected], &flags)) return -2;
            }
            else if (!cg_battle_cover_equipment_flags(context->targets->characters->characters,
                            numbers[selected], &flags)) {
                const cg_battle_character_access *characters = context->targets->characters;
                cg_battle_enemy_store *store = characters->context;
                const cg_battle_enemy *enemy;
                cg_item_pool *items;

                if (characters->other != cg_battle_enemy_character_read) return -2;
                enemy = cg_battle_enemy_get(store, numbers[selected]);
                if (enemy == NULL) return -2;
                items = store->items != NULL ? store->items : cg_character_pool_items(characters->characters);
                flags = cg_battle_enemy_equipment_flags(enemy, items);
            }
            if (flags & 2u) context->battle->work_70 = position;
        }
    }
    *character = numbers[selected];
    return position;
}
