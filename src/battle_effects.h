#ifndef CG_BATTLE_EFFECTS_H
#define CG_BATTLE_EFFECTS_H

#include <stdint.h>

typedef struct {
    /* Native entry 0xe0..0x128; 0xf0 is retained by the native effect reset. */
    int32_t work_e0[4];
    int32_t work_f0;
    int32_t physics_absorb;
    int32_t physics_reflect;
    int32_t physics_nullify;
    int32_t magic_absorb;
    int32_t magic_reflect;
    int32_t magic_nullify;
    int32_t work_10c;
    int32_t work_110;
    int32_t work_114;
    int32_t work_118;
    int32_t work_11c;
    int32_t work_120;
    int32_t recovery_count;
    int32_t reverse_count;
    int32_t effect_parameter;
    int32_t recovery_parameter;
} cg_battle_effects;

typedef struct {
    int32_t chance;
    int32_t duration;
} cg_battle_status_resistance_result;

/* dee20/deff0 resistance phase, without the Lua override. chance is in percent;
   result.chance uses the native 0..9999 roll scale. flags bits 1/2 disable the
   stat/skill phases; bit 4 selects proportional skill resistance.
   Skill values are resolved by 2789e0 before this phase when enabled.
   Returns 1 ready, 0 invalid duration/native rejection, -1 missing result. */
int cg_battle_status_resistance(int32_t chance, int32_t duration, int32_t stat_resistance,
                                int32_t skill_resistance, int32_t duration_percent,
                                uint32_t flags, cg_battle_status_resistance_result *result);
/* d50d0 action 25 / d76e9 use a distinct basis-point calculation. Duration
   adjustment occurs only after a successful roll, and can produce zero. */
int32_t cg_battle_status_panic_chance(int32_t chance, int32_t stat_resistance,
                                    int32_t skill_resistance, uint32_t flags);
int32_t cg_battle_status_panic_duration(int32_t duration, int32_t duration_percent);

void cg_battle_effects_clear(cg_battle_effects *effects, uint32_t *flags);
int cg_battle_effects_cure(cg_battle_effects *effects, int type_state, int succeeded, uint32_t *flags);
int cg_battle_effects_random_status(cg_battle_effects *effects, int effect, int32_t duration,
                                      int (*random)(void *context, int minimum, int maximum),
                                      void *context, uint32_t *flags);
int cg_battle_effects_reverse(cg_battle_effects *effects, int32_t duration, uint32_t *flags);
/* Native 0x1400c2650; the caller separately checks HP, life state and presence. */
int cg_battle_effects_can_act(const cg_battle_effects *effects);
uint32_t cg_battle_effects_physics(const cg_battle_effects *effects, int type_state);
uint32_t cg_battle_effects_magic(const cg_battle_effects *effects, int type_state);
/* Actions 51..56 share one exclusive group; action 57 has its own counter. */
int cg_battle_effects_apply(cg_battle_effects *effects, int type_state, int action,
                            int32_t duration, int32_t parameter, int tech_id,
                            uint32_t *result_flags);
void cg_battle_effects_consume(cg_battle_effects *effects);
uint32_t cg_battle_effects_status_flags(const cg_battle_effects *effects, int kind,
                                        int rider_present, uint32_t flags, int entry_marker,
                                        const int32_t elements[4], int work_8a8);

typedef struct {
    int kind;
    int state;
    int selected_pet;
    int treatment_present;
    int entry_marker;
    int work_8a8;
    uint32_t data_flags;
    uint32_t side_flags;
    int32_t elements[4];
} cg_battle_scene_flags_state;

int cg_battle_effects_scene_flags(cg_battle_effects *effects, const cg_battle_scene_flags_state *state,
                                     uint32_t *actor_flags, uint32_t *flags);

#endif
