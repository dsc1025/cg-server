#ifndef CG_BATTLE_DAMAGE_H
#define CG_BATTLE_DAMAGE_H

#include "battle_effects.h"
#include "enemy_ai.h"
#include "rebirth_data.h"

#include <stddef.h>

typedef struct {
    uint16_t pair;
    int32_t rate;
} cg_battle_tribe_relation;

int32_t cg_battle_tribe_rate(int32_t attacker, int32_t defender,
                            const cg_battle_tribe_relation *extended, size_t count);

typedef struct {
    int32_t values[4];
    int reverse;
    int type_state;
    int treated_element;
    int32_t treatment_rate;
    int treatment;
} cg_battle_elements;

typedef struct {
    const int32_t (*entries)[20];
    size_t count;
} cg_battle_element_treatments;

int cg_battle_element_treatments_from_rebirth(const cg_battle_rebirth_table *table,
    int32_t (*rows)[20], size_t capacity, cg_battle_element_treatments *out);

typedef struct {
    int kind;
    int tribe;
    int job;
    int action;
    int weapon_type;
    int weapon_mask_80;
    int32_t attack;
    int32_t defense;
    int32_t attack_bonus;
    int32_t defense_bonus;
    const cg_battle_effects *effects;
    cg_battle_elements elements;
} cg_battle_damage_actor;

typedef struct {
    int32_t stat_threshold;
    float excess_stat_rate;
    int critical_mode;
    float critical_defense_rate;
    int32_t element_rate;
    int32_t element_limit;
    int field_element;
    int32_t field_rate;
    int32_t unarmed_bonus;
    cg_enemy_ai_random random;
    void *random_context;
    const cg_battle_element_treatments *treatments;
    const _Atomic int32_t *live_unarmed_bonus;
} cg_battle_damage_context;

/* Resolve anew at each native element/field calculation; NULL table retains supplied rates. */
int cg_battle_damage_treatment(const cg_battle_elements *source, int field,
                                const cg_battle_damage_context *context, int32_t *out);
int cg_battle_damage_elements(const cg_battle_elements *source, const cg_battle_damage_context *context,
                                cg_battle_elements *out);
int cg_battle_element_rate(const cg_battle_elements *attacker,
                            const cg_battle_elements *defender, int32_t rate, int32_t limit,
                            int32_t *out);
int cg_battle_field_damage(const cg_battle_elements *defender, int field_element,
                            int32_t field_rate, int32_t damage, int32_t *out);
int cg_battle_guard_damage(int kind, int default_pet, int32_t damage,
                            cg_enemy_ai_random random, void *context, int32_t *out);
/* Base physical calculation only; tribe_rate includes native equipment adjustments. */
int cg_battle_physical_base(const cg_battle_damage_actor *attacker,
                            const cg_battle_damage_actor *defender, int critical,
                            int32_t tribe_rate, const cg_battle_damage_context *context,
                            int32_t *out);

#endif
