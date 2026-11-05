#ifndef CG_BATTLE_MAGIC_EXECUTION_H
#define CG_BATTLE_MAGIC_EXECUTION_H

#include "battle_magic.h"
#include "battle_enemy.h"
#include "battle_tribe.h"
#include "battle_equipment.h"
#include "battle_settlement.h"

typedef struct {
    const cg_battle_magic_start_context *start;
    cg_battle_enemy_store *enemies;
    const cg_battle_tribe_context *tribes;
    const cg_battle_ai_context *ai;
    const cg_battle_magic_weapon *weapon;
    cg_battle_magic_context *calculation;
    int32_t maximum_level;
    int32_t *position_values;
} cg_battle_magic_calculation_context;

typedef struct {
    int caster;
    int target;
    int position;
    cg_battle_magic_result damage;
} cg_battle_magic_target_result;

typedef struct {
    const cg_battle_equipment_wear_context *wear;
    const cg_battle_equipment_floor_context *floors;
    const cg_battle_equipment_wear_output_context *hints;
    const cg_battle_equipment_protection_context *protection;
    const cg_battle_equipment_flag_context *flags;
    const cg_battle_equipment_aftermath_context *aftermath;
} cg_battle_magic_equipment_context;

typedef struct {
    cg_battle_equipment_wear_scan scans[2];
    size_t count;
    cg_battle_equipment_restore_result restored;
    cg_battle_equipment_flag_result durability;
    cg_battle_equipment_aftermath_result aftermath;
} cg_battle_magic_equipment_result;

typedef struct {
    cg_battle_magic_hit_result hit;
    cg_battle_magic_death_result death;
    cg_battle_magic_equipment_result equipment;
} cg_battle_magic_execution_result;

typedef struct {
    cg_battle_magic_hit_result hit;
    cg_battle_physical_death_result death;
    cg_battle_magic_equipment_result equipment;
} cg_battle_magic_attack_execution_result;

typedef struct {
    const cg_battle_magic_calculation_context *calculation;
    const cg_battle_hit_context *gates;
    const cg_battle_death_resolution_context *death;
    const cg_battle_magic_death_notifications *notifications;
    const cg_battle_magic_equipment_context *equipment;
    const cg_battle_skill_experience_context *experience;
    int (*work_830)(void *context, int character, int32_t *value);
    void *context;
} cg_battle_magic_execution_context;

typedef struct {
    cg_battle_magic_start_result started;
    cg_battle_magic_reflections reflections;
    int processed;
    int skipped;
    cg_battle_magic_target_result last_target;
    cg_battle_magic_execution_result last;
    cg_battle_magic_execution_result reflected;
    int finished;
} cg_battle_magic_command_result;

typedef struct {
    cg_battle_magic_start_result started;
    cg_battle_magic_reflections reflections;
    int reflection_count;
    int32_t maximum_level;
    int processed;
    int skipped;
    cg_battle_magic_target_result last_target;
    cg_battle_magic_attack_execution_result last;
    cg_battle_magic_attack_execution_result reflected;
    int finished;
} cg_battle_magic_attack_command_result;

/* 0x140272850 command body; caller owns option parsing, FP payment and action-factor reset. */
int cg_battle_magic_attack_execute(int position, int target, int32_t base,
                                      const cg_battle_magic_execution_context *context,
                                      const cg_battle_magic_attack_calculation_context *formula,
                                      cg_battle_magic_attack_command_result *result);
int cg_battle_magic_attack_skill_dispatch(int character, const cg_battle_magic_execution_context *context,
                                            const cg_battle_magic_attack_calculation_context *formula,
                                            cg_battle_magic_attack_command_result *result);

/* Per-target ec650 phase through calculated damage, before ec040 HP application.
   position_values is the shared twenty-position action hit-count array; treatment rates in
   calculation retain their values across targets. Returns 1 calculated, 0 absent,
   -1 invalid; earlier counters/random draws are retained on error. */
int cg_battle_magic_calculate_target(int position, const cg_battle_magic_start_result *started,
                                        const cg_battle_magic_calculation_context *context,
                                        cg_battle_magic_target_result *result);
/* 0x140272850 target pre-scan, saturated at 2; duplicate positions remain significant. */
int cg_battle_magic_attack_reflection_count(const int positions[21],
                                              const cg_battle_magic_start_context *context, int *count);
/* 0x140272850 start; FP payment belongs to the caller, FF to the completed command. */
int cg_battle_magic_attack_start(int position, int target, const cg_battle_magic_start_context *context,
                                    cg_battle_magic_start_result *result, int *reflection_count);
int cg_battle_magic_attack_calculate_target(int position, const cg_battle_magic_start_result *started,
                                              int32_t base, const cg_battle_magic_calculation_context *actors,
                                              const cg_battle_magic_attack_calculation_context *formula,
                                              cg_battle_magic_target_result *result);
int cg_battle_magic_attack_apply_target(const cg_battle_magic_target_result *calculated,
                                          const cg_battle_magic_calculation_context *context,
                                          const cg_battle_hit_context *gates, int combined_reflections,
                                          cg_battle_magic_reflections *reflections, cg_battle_magic_hit_result *result);
int cg_battle_magic_attack_apply_reflections(int caster, const cg_battle_magic_calculation_context *context,
                                              const cg_battle_hit_context *gates,
                                              const cg_battle_magic_reflections *reflections,
                                              cg_battle_magic_hit_result *result);
int cg_battle_magic_attack_output_target(const cg_battle_magic_target_result *calculated,
                                            const cg_battle_magic_hit_result *hit, uint32_t outcome_flags,
                                            const cg_battle_magic_calculation_context *context,
                                            const cg_battle_magic_equipment_context *equipment,
                                            cg_battle_magic_equipment_result *result);
int cg_battle_magic_attack_execute_target(const cg_battle_magic_target_result *calculated,
                                            const cg_battle_magic_calculation_context *context,
                                            const cg_battle_hit_context *gates, int combined_reflections,
                                            cg_battle_magic_reflections *reflections,
                                            const cg_battle_death_resolution_context *death,
                                            const cg_battle_magic_death_notifications *notifications,
                                            const cg_battle_magic_equipment_context *equipment,
                                            cg_battle_magic_attack_execution_result *result);
int cg_battle_magic_attack_replay_reflections(int caster, int attacker,
                                                const cg_battle_magic_reflections *reflections, uint32_t outcome_flags,
                                                const cg_battle_magic_calculation_context *context,
                                                const cg_battle_magic_equipment_context *equipment,
                                                cg_battle_magic_equipment_result *result);
int cg_battle_magic_attack_execute_reflections(int caster, int32_t maximum_level,
                                                 const cg_battle_magic_calculation_context *context,
                                                 const cg_battle_hit_context *gates,
                                                 cg_battle_magic_reflections *reflections,
                                                 const cg_battle_death_resolution_context *death,
                                                 const cg_battle_magic_death_notifications *notifications,
                                                 const cg_battle_magic_equipment_context *equipment,
                                                 cg_battle_magic_attack_execution_result *result);
/* HP/effect application after calculation. gates supplies barrier/guard callbacks;
   resource synchronization writes the concrete player/pet/enemy records here.
   Includes post-hit equipment display flags; death and output follow this phase. */
int cg_battle_magic_apply_target(const cg_battle_magic_target_result *calculated,
                                    const cg_battle_magic_calculation_context *context,
                                    const cg_battle_hit_context *gates,
                                    cg_battle_magic_reflections *reflections, cg_battle_magic_hit_result *result);
/* Combined reflection application in ec650, before reflected-death accounting.
   Individual records retain their original damage; this phase does not wake sleep.
   Returns 1 applied, 0 no reflection, -1 invalid. */
int cg_battle_magic_apply_reflections(int caster, const cg_battle_magic_calculation_context *context,
                                        const cg_battle_hit_context *gates,
                                        cg_battle_magic_reflections *reflections, cg_battle_magic_hit_result *result);
/* After ordinary death handling, including 2d73f0 item updates/recalculation.
   outcome_flags includes prepared death/injury flags. Deferred hits return 0;
   other hits emit their result. Enemy equipment uses the shared item pool and
   skips wear. Removed enemies are emitted by execute_target; errors retain
   preceding mutations and output fragments. Unknown equipment actors return -2. */
int cg_battle_magic_output_target(const cg_battle_magic_target_result *calculated,
                                    const cg_battle_magic_hit_result *hit, uint32_t outcome_flags,
                                    const cg_battle_magic_calculation_context *context,
                                    const cg_battle_magic_equipment_context *equipment,
                                    cg_battle_magic_equipment_result *result);
/* After combined-reflection death handling: earlier records precede wear hints;
   the last record ORs durability flags, then self/self equipment aftermath runs.
   Enemy casters skip wear. Returns 1 replayed, 0 empty, -1 invalid,
   -2 unknown caster equipment. */
int cg_battle_magic_replay_reflections(int caster, const cg_battle_magic_reflections *reflections,
                                        uint32_t outcome_flags,
                                        const cg_battle_magic_calculation_context *context,
                                        const cg_battle_magic_equipment_context *equipment,
                                        cg_battle_magic_equipment_result *result);
/* ec650 calculated target through HP/death/equipment/output. work_830 is the
   resolved victim's native field. Deferred reflections append no target output.
   Returns 1 processed, negative on interruption/unsupported equipment. */
int cg_battle_magic_execute_target(const cg_battle_magic_target_result *calculated, int32_t work_830,
                                    const cg_battle_magic_calculation_context *context,
                                    const cg_battle_hit_context *gates, cg_battle_magic_reflections *reflections,
                                    const cg_battle_death_resolution_context *death,
                                    const cg_battle_magic_death_notifications *notifications,
                                    const cg_battle_magic_equipment_context *equipment,
                                    cg_battle_magic_execution_result *result);
/* ec650 combined reflection through caster death and original-record replay.
   Called after the target loop and before FP/skill-XP/final FF processing.
   Returns 1 processed, 0 no reflection, negative on interruption. */
int cg_battle_magic_execute_reflections(int caster, int32_t work_830,
                                        const cg_battle_magic_calculation_context *context,
                                        const cg_battle_hit_context *gates, cg_battle_magic_reflections *reflections,
                                        const cg_battle_death_resolution_context *death,
                                        const cg_battle_magic_death_notifications *notifications,
                                        const cg_battle_magic_equipment_context *equipment,
                                        cg_battle_magic_execution_result *result);
/* ec650 command: header/gate/targets, each surviving target, combined reflection,
   then FP/skill XP and FF. Optional work_830 supplies a value preserving the
   native == 1 test without mutation and returns 1 on success; NULL uses the
   concrete settlement_credit_tag adapter. Treatment rates reset once per cast.
   Returns 1 finished, 0 blocked/empty, negative on interruption; result records
   completed targets and the last attempted target. */
int cg_battle_magic_execute(int position, const cg_battle_magic_execution_context *context,
                                cg_battle_magic_command_result *result);

#endif
