#ifndef CG_BATTLE_STRIKE_H
#define CG_BATTLE_STRIKE_H

#include "battle_damage.h"
#include "battle_roster.h"
#include "battle_skill.h"
#include "battle_cover.h"

#include <stddef.h>

typedef struct {
    int number;
    cg_battle_damage_actor damage;
    cg_battle_entry *entry;
    uint32_t flags;
    uint32_t weapon_flags;
    uint32_t weapon_type_flags;
    uint32_t weapon_class_flags;
    int weapon_class;
    int default_pet;
    int tech_valid;
    int treatment;
    int32_t level;
    /* Native 0x6c0; damage.tribe retains the stored tribe at 0x50. */
    int32_t effective_tribe;
    int32_t agility;
    int32_t luck;
    int32_t critical;
    int32_t accuracy;
    int32_t evasion;
    int32_t critical_bonus;
    int32_t accuracy_bonus;
    int32_t evasion_bonus;
    int last_target;
} cg_battle_strike_actor;

typedef struct {
    const cg_battle_cover_context *selection;
    cg_battle_strike_actor *actor;
    int (*read)(void *context, int number, cg_battle_strike_actor *actor);
    void *context;
} cg_battle_strike_cover_context;

typedef struct {
    cg_battle_damage_context damage;
    float damage_factor;
    float secondary_factor;
    const float *combo_factors;
    size_t combo_factor_count;
    const int32_t (*treatments)[20];
    size_t treatment_count;
    int (*tribe_rate)(void *context, const cg_battle_strike_actor *attacker,
                        const cg_battle_strike_actor *defender, int32_t *rate);
    /* Returns 1 on success; -1 position means no substitute. */
    int (*cover)(void *context, cg_battle_strike_actor *attacker,
                    cg_battle_strike_actor *defender, int *position,
                    cg_battle_strike_actor **substitute);
    const cg_battle_skill_context *skills;
    void *context;
    void *tribe_context;
    void *cover_context;
} cg_battle_strike_context;

typedef struct {
    int32_t damage;
    int cover_position;
    int outcome;
    int32_t dodge_rate;
    int32_t critical_rate;
    cg_battle_strike_actor *defender;
} cg_battle_strike_result;

int32_t cg_battle_strike_critical_rate(const cg_battle_strike_actor *attacker);
/* e5020 checks before counter-rate parsing/RNG. Flag 0x80 is checked only
   after the roll, so it is deliberately excluded from this gate. */
int cg_battle_strike_counter_allowed(const cg_battle_strike_actor *actor,
                                        const cg_battle_strike_actor *target,
                                        int32_t hp, int32_t target_hp);
/* Ordinary e5020 probability, before the 1..100 comparison. Countering action
   64 instead uses that target's separately resolved AR: value and a 0..99 roll.
   base/bonus are native 754/730; watcher is native battle work_70. */
int32_t cg_battle_strike_counter_rate(const cg_battle_strike_actor *actor,
                                        int32_t base, int32_t bonus, int watcher, int32_t tech_level);
/* Populate concrete player/pet stats for d3cd0. out must already contain the
   resolved weapon type/type flags/class/class flags; those fields are retained.
   effects storage and entry must outlive the strike. Returns 1 read, 0 invalid. */
int cg_battle_strike_character_read(cg_character_pool *pool, int number, cg_battle_entry *entry,
                                    const cg_battle_effects *effects, const cg_tech_table *techs,
                                    cg_battle_strike_actor *out);
/* Cover callback; actor storage and its effects must outlive the strike result. */
int cg_battle_strike_cover(void *context, cg_battle_strike_actor *attacker,
                            cg_battle_strike_actor *defender, int *position,
                            cg_battle_strike_actor **substitute);
/* Dodge through damage calculation in native 0x1400d3cd0; HP application is separate.
   Initialize damage and cover_position (-2 disables cover) before calling.
   Returns 1 on success, 0 for invalid/missing inputs; Lua overrides excluded. */
int cg_battle_strike_calculate(cg_battle_strike_actor *attacker,
                                cg_battle_strike_actor *defender, int mode,
                                cg_battle_strike_context *context, cg_battle_strike_result *result);
/* 2e1d50/2e3b20 base/critical and primary-factor/AR calculation only. No dodge,
   cover, guard, treatment or secondary factor; dodge_rate retains its supplied
   snapshot. Returns 1 calculated, 0 invalid/interrupted. */
int cg_battle_strike_collateral(cg_battle_strike_actor *attacker, cg_battle_strike_actor *defender,
                                const cg_battle_strike_context *context, cg_battle_strike_result *result);

#endif
