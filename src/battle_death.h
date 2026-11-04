#ifndef CG_BATTLE_DEATH_H
#define CG_BATTLE_DEATH_H

#include "battle_skill.h"
#include "battle_injury.h"

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    const cg_battle_skill_context *skills;
    const cg_battle_injury_context *injury;
    const cg_battle_fame_context *fame;
    float loyalty_job_rate;
} cg_battle_death_context;

typedef struct {
    int victim;
    int soul_lost;
    int soul_capped;
} cg_battle_death_penalty_result;

/* Penalty portion of native 0x1400e15b0 for type 1, field 0x18 == 0.
   Called after injury; the caller processes soul notification/stat refresh before clearing effects.
   Returns 1 processed, 0 outside this branch, -1 invalid. */
int cg_battle_death_normal_penalties(int victim, int attacker, const cg_battle_death_context *context,
                                    cg_battle_death_penalty_result *result);
/* Penalty portion of 0x1400e2840; a mounted pet redirects this phase to its rider. */
int cg_battle_death_severe_penalties(int victim, int attacker, const cg_battle_death_context *context,
                                    cg_battle_death_penalty_result *result);
/* Ordinary-death tail: 0x1400c28f0 then 0x1400c2690, after soul/stat notifications. */
int cg_battle_death_clear_effects(int victim, const cg_battle_death_context *context);
/* Fame phase before the remaining death penalties / enemy death event. */
int cg_battle_death_fame(int victim, int attacker, const cg_battle_death_context *context);
/* Normal-mode prefix of 0x1402e5dd0, before drop distribution. experience is the
   victim's stored field 0xb0. Returns 1 eligible, 0 outside this branch, -1 invalid. */
int cg_battle_death_account_start(int victim, int attacker, int32_t experience,
                                    const cg_battle_death_context *context, int *recipient);
/* 0x1402e5700 prefix, before first-recipient drop distribution. */
int cg_battle_death_reflected_experience(int victim, int attacker, int32_t experience, int participants,
                                          const cg_battle_death_context *context, int *recipient);
/* Special-mode experience phase of 0x1402e5dd0, before marking/removing the victim.
   recipients contains ten resolved character numbers, with -1 terminating the list.
   stored_experience is player field 0x3e0 or enemy field 0xcc. */
int cg_battle_death_special_experience(int victim, int side, int source_side,
                                        const int recipients[10], int32_t stored_experience,
                                        const cg_battle_death_context *context);
int cg_battle_death_special_recipients(const int positions[10], int *source_side, int recipients[10],
                                        const cg_battle_death_context *context);
/* Kill-credit portion of 0x1400e15b0 / 0x1400e2840, before removing the victim.
   work_830 is the native victim field, not a runtime owner number.
   Returns 1 credited, 0 outside the credit branch, -1 invalid. */
int cg_battle_death_credit(int victim, int attacker, int severe, int32_t work_830,
                            const cg_battle_death_context *context);
/* c34e0 player exit, after slot removal: subtract positive player/pet credits
   from the battle pool, then clear every carried pet's credit. The player's own
   credit remains unchanged. Returns 1 player processed, 0 other kind, -1 invalid. */
int cg_battle_death_exit_experience(int number, const cg_battle_death_context *context);

#endif
