#ifndef CG_BATTLE_INJURY_H
#define CG_BATTLE_INJURY_H

#include "battle_runtime.h"
#include "battle_output.h"

typedef struct {
    int number;
    int kind;
    int32_t level;
    int32_t attributes[5];
    int32_t injury;
    uint32_t flags;
    uint32_t dirty;
    char name[33];
} cg_battle_injury_actor;

typedef struct {
    const cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    cg_enemy_ai_random random;
    void *random_context;
    cg_battle_output *output;
    const char *message_format;
    int (*other_read)(void *context, int number, cg_battle_injury_actor *actor);
    int (*other_write)(void *context, const cg_battle_injury_actor *actor);
    void *context;
} cg_battle_injury_context;

/* Native 0x1400dc320, without BattleInjuryEvent Lua overrides.
   mode 1 applies the death roll; level_override 0 uses the attacker's level.
   Returns 0 if any injury applied, -1 if none, -2 for invalid inputs. */
int cg_battle_injury_apply(int victim, int attacker, int mode, int32_t level_override,
                            const cg_battle_injury_context *context);
/* Native 0x1400e0bf0; 1 protected, 0 unprotected, -1 invalid. Consumes flag 0x2000 first. */
int cg_battle_injury_soul_protected(int character, const cg_battle_injury_context *context);
int cg_battle_injury_read(int character, const cg_battle_injury_context *context, cg_battle_injury_actor *actor);
typedef struct {
    int32_t before;
    int32_t after;
    int worsening_draw;
    int soul_draw;
    uint32_t flags;
} cg_battle_surgery_result;

int cg_battle_injury_surgery(int character, int band, int succeeded, int32_t amount,
                                const cg_battle_injury_context *context, cg_battle_surgery_result *result);

#endif
