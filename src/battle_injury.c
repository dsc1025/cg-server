#include "battle_injury.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int32_t integer(float value)
{
    return value >= -2147483648.0 && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

int cg_battle_injury_soul_protected(int character, const cg_battle_injury_context *context)
{
    static const int ordinary[5] = {0, 30, 55, 80, 100};
    static const int crystal[5] = {0, 0, 30, 40, 50};
    cg_character_runtime *owner;
    const cg_character_inventory_entry *item;
    int32_t injury;
    int band;
    int draw;
    int equipped;

    if (context == NULL || context->characters == NULL || context->random == NULL) return -1;
    owner = cg_character_pool_get(context->characters->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (owner->work_6bc & UINT32_C(0x2000)) {
        owner->work_6bc &= ~UINT32_C(0x2000);
        return 1;
    }
    item = cg_character_pool_inventory_item(context->characters->characters, character, 0, 1);
    equipped = item != NULL && item->item.fields[3] == 12 && item->runtime_enabled == 1;
    injury = owner->state.integers[38];
    band = injury == 0 ? 0 : injury < 26 ? 1 : injury < 51 ? 2 : injury < 76 ? 3 : 4;
    draw = context->random(context->random_context, 0, 99);
    if (draw < 0 || draw > 99) return -1;
    return draw >= (equipped ? crystal[band] : ordinary[band]);
}

static int read_actor(const cg_battle_injury_context *context, int number, cg_battle_injury_actor *out)
{
    cg_battle_injury_actor pending = {0};
    cg_character_pool *pool = context->characters->characters;
    const cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_pet_slot *pet;
    const char *name;

    pending.number = number;
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (!owner->status_valid) return 0;
        pending.kind = 1;
        pending.level = owner->state.integers[8];
        pending.injury = owner->state.integers[38];
        pending.flags = owner->work_6bc;
        pending.dirty = owner->work_814;
        memcpy(pending.attributes, owner->status.attributes, sizeof(pending.attributes));
        name = owner->state.name;
    }
    else {
        pet = cg_character_pool_get_pet(pool, number);
        if (pet == NULL || pet->pet.fields[0] != 3) return context->other_read == NULL ? 0 :
                            context->other_read(context->context, number, out);
        if (!pet->status_valid) return 0;
        pending.kind = 3;
        pending.level = pet->pet.fields[8];
        pending.injury = pet->pet.fields[38];
        pending.flags = pet->work_6bc;
        pending.dirty = pet->work_814;
        memcpy(pending.attributes, pet->status.attributes, sizeof(pending.attributes));
        name = pet->pet.strings[1][0] != '\0' ? pet->pet.strings[1] : pet->pet.strings[0];
    }
    memcpy(pending.name, name, 32);
    *out = pending;
    return 1;
}

int cg_battle_injury_read(int character, const cg_battle_injury_context *context, cg_battle_injury_actor *actor)
{
    if (context == NULL || context->characters == NULL || actor == NULL) return 0;
    return read_actor(context, character, actor);
}

static int write_actor(const cg_battle_injury_context *context, const cg_battle_injury_actor *actor)
{
    cg_character_pool *pool = context->characters->characters;
    cg_character_runtime *owner = cg_character_pool_get(pool, actor->number);
    cg_character_pet_slot *pet;

    if (owner != NULL && owner->state.integers[0] == 1 && actor->kind == 1) {
        owner->state.integers[38] = actor->injury;
        owner->work_6bc = actor->flags;
        owner->work_814 = actor->dirty;
        return 1;
    }
    pet = cg_character_pool_pet_by_number(pool, actor->number);
    if (pet == NULL || pet->pet.fields[0] != 3 || actor->kind != 3) return context->other_write == NULL ? 0 :
                        context->other_write(context->context, actor);
    pet->pet.fields[38] = actor->injury;
    pet->work_6bc = actor->flags;
    pet->work_814 = actor->dirty;
    return 1;
}

int cg_battle_injury_surgery(int character, int band, int succeeded, int32_t amount,
                                const cg_battle_injury_context *context, cg_battle_surgery_result *result)
{
    cg_battle_injury_actor actor;
    cg_character_runtime *owner;

    if (context == NULL || context->characters == NULL || result == NULL || band < 1 || band > 4 ||
        (succeeded != 0 && succeeded != 1) || (!succeeded && context->random == NULL) ||
        !read_actor(context, character, &actor)) return -1;
    memset(result, 0, sizeof(*result));
    result->before = actor.injury;
    result->worsening_draw = result->soul_draw = -1;
    if (succeeded) {
        actor.injury = signed_value((uint32_t)actor.injury - (uint32_t)amount);
        if (actor.injury < 0) actor.injury = 0;
        actor.dirty |= 1u;
        result->flags = UINT32_C(0x80000);
    } else {
        result->worsening_draw = context->random(context->random_context, 1, 100);
        if (result->worsening_draw < 1 || result->worsening_draw > 100) return -1;
        if (result->worsening_draw < 2) {
            actor.injury = signed_value((uint32_t)actor.injury + 25u);
            actor.dirty |= 1u;
            result->flags = UINT32_C(0x200000);
        }
        if (actor.injury < 0) actor.injury = 0;
        if (actor.injury > 100) actor.injury = 100;
    }
    result->after = actor.injury;
    if (!write_actor(context, &actor)) return -1;
    if (!succeeded && result->worsening_draw < 2 && actor.kind == 1 && band == 4 && actor.level > 9) {
        owner = cg_character_pool_get(context->characters->characters, character);
        if (owner == NULL) return -1;
        if (owner->state.integers[254] < 5) {
            result->soul_draw = context->random(context->random_context, 1, 100);
            if (result->soul_draw < 1 || result->soul_draw > 100) return -1;
            if (result->soul_draw < 50) {
                owner->state.integers[254] = signed_value((uint32_t)owner->state.integers[254] + 1u);
                result->flags = UINT32_C(0x200002);
            }
        }
    }
    return 1;
}

int cg_battle_injury_apply(int victim, int attacker, int mode, int32_t level_override,
                            const cg_battle_injury_context *context)
{
    cg_battle_output *output;
    cg_battle_character_view view;
    cg_battle_character_view source;
    cg_battle_character_view rider;
    cg_battle_injury_actor actor;
    char text[256];
    int numbers[2];
    int applied = 0;
    int count = 1;
    int i;
    int j;
    int draw;
    int32_t amount;
    int32_t level;
    uint32_t sum;
    volatile float ratio;
    volatile float value;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->random == NULL || context->output == NULL ||
        cg_battle_character_read(context->characters, victim, &view) != 1 ||
        cg_battle_character_read(context->characters, attacker, &source) != 1) return -2;
    if (view.kind == 2 || context->battle->type == 2) return -1;
    output = context->output->deferred != NULL ? context->output->deferred : context->output;
    numbers[0] = victim;
    if (view.kind == 3 && cg_battle_character_read(context->characters, view.rider, &rider) == 1)
        numbers[count++] = view.rider;
    level = level_override == 0 ? source.level : level_override;
    for (i = 0; i < count; ++i) {
        if (mode == 1) {
            draw = context->random(context->random_context, 1, 100);
            if (draw < 1 || draw > 100) return -2;
            if (draw < 50) continue;
        }
        if (read_actor(context, numbers[i], &actor) != 1) return -2;
        draw = context->random(context->random_context, 10, 80);
        if (draw < 10 || draw > 80) return -2;
        sum = 0;
        for (j = 0; j < 5; ++j) sum += (uint32_t)actor.attributes[j];
        ratio = (float)actor.attributes[0] / (float)signed_value(sum);
        value = 1.0f - ratio;
        value = value * (float)draw;
        value = value + (float)signed_value((uint32_t)level - (uint32_t)actor.level);
        amount = integer(value);
        if (amount < 1) amount = 1;
        if (actor.injury == 0) actor.flags |= UINT32_C(0x2000);
        actor.injury = signed_value((uint32_t)actor.injury + (uint32_t)amount);
        if (actor.injury > 100) actor.injury = 100;
        actor.dirty |= UINT32_C(1);
        if (write_actor(context, &actor) != 1) return -2;
        if (!applied && cg_battle_output_append(output, "CHT|14|%X|3|60|", 4u) < 0) return -2;
        actor.name[32] = '\0';
        if (snprintf(text, sizeof(text), context->message_format == NULL ? "" :
                        context->message_format, actor.name) < 0 ||
            cg_battle_output_append_text(output, text) < 0) return -2;
        applied = 1;
    }
    return applied ? 0 : -1;
}
