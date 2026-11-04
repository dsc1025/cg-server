#include "battle_tribe.h"

#include <limits.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int eligible(const cg_battle_tribe_context *context, const cg_character_runtime *owner,
                        const cg_character_inventory_entry *entry, int need_shield, int *category, int *shield)
{
    int type;
    int extended = -1;
    int allowed;

    *category = -1;
    *shield = 0;
    if (entry == NULL || !entry->present) return 0;
    type = entry->item.fields[3];
    if (context->category != NULL) extended = context->category(context->context, type);
    *category = cg_character_item_category(type, extended);
    if (!cg_character_item_use_check(&owner->state, &entry->item, context->jobs, *category,
                                        owner->level_limit, context->rank, context->context, &allowed)) return -1;
    if (!allowed) return 0;
    *shield = type == 7;
    if (need_shield && type > 61 && *category == 2) {
        if (context->shield == NULL) return -1;
        *shield = context->shield(context->context, type) != 0;
    }
    return 1;
}

static int item_tribe(const cg_battle_tribe_context *context, const cg_character_item *item, int32_t *tribe)
{
    size_t i;

    if (item->fields[77] < 0) return 0;
    for (i = context->bases->count; i != 0; --i) {
        if (context->bases->entries[i - 1].fields[0] == item->fields[77]) {
            *tribe = context->bases->entries[i - 1].fields[3];
            return 1;
        }
    }
    return 0;
}

int cg_battle_equipment_tribe_rate(const cg_battle_tribe_context *access,
                                    const cg_battle_strike_actor *attacker,
                                    const cg_battle_strike_actor *defender, int32_t *rate)
{
    cg_character_runtime *owner;
    const cg_character_inventory_entry *item;
    int32_t bonus = 0;
    int32_t tribe;
    int category;
    int shield;
    int allowed;
    int slot;

    if (access == NULL || attacker == NULL || defender == NULL || rate == NULL ||
        (access->count != 0 && access->extended == NULL)) return 0;
    if (attacker->damage.kind != 1) {
        *rate = 0;
        return 1;
    }
    if (access->bases == NULL || (access->bases->count != 0 && access->bases->entries == NULL) ||
        access->jobs == NULL) return 0;
    owner = cg_character_pool_get(access->characters, attacker->number);
    if (owner == NULL || owner->state.integers[0] != 1 || !owner->status_valid) return 0;
    for (slot = 2; slot <= 3; ++slot) {
        item = cg_character_pool_inventory_item(access->characters, attacker->number, 0, slot);
        allowed = eligible(access, owner, item, 1, &category, &shield);
        if (allowed < 0) return 0;
        if (!allowed || category != 2 || shield) continue;
        if (item_tribe(access, &item->item, &tribe))
            bonus = cg_battle_tribe_rate(tribe, defender->effective_tribe, access->extended, access->count);
        break;
    }
    if (defender->damage.kind == 1) {
        int32_t armor = 0;

        /* The native defender branch reads the attacker's equipment. */
        for (slot = 0; slot < 7; ++slot) {
            item = cg_character_pool_inventory_item(access->characters, attacker->number, 0, slot);
            allowed = eligible(access, owner, item, slot == 2 || slot == 3, &category, &shield);
            if (allowed < 0) return 0;
            if (!allowed || ((slot == 2 || slot == 3) && !shield)) continue;
            if (item_tribe(access, &item->item, &tribe)) {
                armor = signed_value((uint32_t)armor + (uint32_t)cg_battle_tribe_rate(owner->details.fields[10],
                                        tribe, access->extended, access->count));
            }
        }
        bonus = signed_value((uint32_t)bonus + (uint32_t)(armor / 4));
    }
    *rate = bonus;
    return 1;
}

int cg_battle_strike_tribe_rate(void *context, const cg_battle_strike_actor *attacker,
                                const cg_battle_strike_actor *defender, int32_t *rate)
{
    const cg_battle_tribe_context *access = context;
    int32_t bonus;

    if (rate == NULL || !cg_battle_equipment_tribe_rate(access, attacker, defender, &bonus)) return 0;
    *rate = signed_value((uint32_t)cg_battle_tribe_rate(attacker->damage.tribe, defender->effective_tribe,
                                                    access->extended, access->count) + (uint32_t)bonus);
    return 1;
}
