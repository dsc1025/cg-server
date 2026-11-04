#ifndef CG_BATTLE_STATUS_H
#define CG_BATTLE_STATUS_H

#include "battle_roster.h"
#include "battle_output.h"
#include "enemy_ai.h"
#include "battle_skill.h"

typedef struct {
    int number;
    int kind;
    int rider;
    int slot;
    /* Native work_738..74c (detail values 4..9). */
    int32_t resistance[6];
    const int32_t *techs; /* Ten learned technique IDs for nonplayers. */
    const cg_enemy_ai *tactics;
    /* Native work_820 and the side's raw roster slot, respectively. */
    cg_battle_entry *effects_entry;
    cg_battle_entry *roster_entry;
} cg_battle_status_application_actor;

int cg_battle_status_application_character_read(cg_character_pool *pool, int number,
                                                cg_battle_status_application_actor *out);
/* effects_entry is the separately resolved work_820 entry, including NULL.
   Raw slot and riding substitution are resolved independently for seal handling. */
int cg_battle_status_application_bind(cg_battle_status_application_actor *actor,
                                        cg_battle_runtime *battle, int side,
                                        const cg_battle_character_access *characters,
                                        cg_battle_entry *effects_entry);

typedef struct {
    const cg_battle_skill_context *skills;
    uint32_t resistance_flags;
    int messages_enabled;
    void (*message)(void *context, int message, int character, int slot, int32_t duration);
    uint32_t (*select_sealed)(void *context, int character);
    /* NULL uses native flags-0 pending-command cancellation. */
    void (*sealed_updated)(void *context, int character, uint32_t sealed);
    void *context;
} cg_battle_status_application_context;

/* Native dee20/deff0 without Lua. Returns 1 successful roll/application,
   0 rejected, -1 invalid input. scratch preserves native malformed-option parsing. */
int cg_battle_status_inflict(const cg_battle_status_application_actor *actor, int ailment,
                                int32_t chance, int32_t duration, int32_t *scratch,
                                const cg_battle_status_application_context *context);
int cg_battle_status_random_seal(const cg_battle_status_application_actor *actor, int32_t duration,
                                    const cg_battle_status_application_context *context, cg_battle_runtime *battle,
                                    const cg_battle_skill_experience_context *experience, uint32_t *flags);
int cg_battle_status_skill_inflict(const cg_battle_status_application_actor *actor, int type_state,
                                    int32_t effect, int32_t override, int32_t chance, int32_t duration,
                                    int32_t *scratch, const cg_battle_status_application_context *context,
                                    uint32_t *flags);
typedef struct {
    int draw;
    int succeeded;
    int cleared;
    uint32_t flags;
} cg_battle_cure_result;

int cg_battle_status_cure(cg_battle_entry *entry, int type_state, int32_t rate,
                            cg_enemy_ai_random random, void *random_context, cg_battle_cure_result *result);
/* Action-25/d76e9 inner phase. chance already uses the 0..9999 scale;
   ailment/selection and sealed are chosen before this call. Unlike dee20,
   duration is adjusted after the success message. Native seal writes retain
   the selected mask in the effects entry's duration slot. */
int cg_battle_status_panic_inflict(const cg_battle_status_application_actor *actor, int ailment,
                                    int32_t chance, int32_t duration, uint32_t sealed, int32_t *scratch,
                                    const cg_battle_status_application_context *context);

typedef struct {
    int number;
    int kind;
    int type_state;
    int treatment;
    int32_t hp;
    int32_t fp;
    int32_t maximum_hp;
    int32_t maximum_fp;
    int32_t recovery;
    int32_t attributes[5];
    int riding;
    int32_t rider_hp;
    int32_t rider_fp;
    int32_t rider_maximum_hp;
    int32_t rider_maximum_fp;
    int32_t rider_attributes[5];
    int32_t pet_hp;
    int32_t pet_fp;
    int32_t pet_maximum_hp;
    int32_t pet_maximum_fp;
} cg_battle_status_actor;

typedef struct {
    float hp_poison_rate;
    float fp_poison_rate;
    const int32_t (*treatments)[20];
    size_t treatment_count;
    cg_enemy_ai_random random;
    void *random_context;
    cg_battle_output *output;
} cg_battle_status_context;

/* Native 0x1400dc8c0, before the action: 1 can continue, 0 blocked, -1 invalid. */
int cg_battle_status_reflect(cg_battle_status_actor *actor, cg_battle_entry *entry,
                                cg_battle_entry *roster_entry, int position,
                                const cg_battle_status_context *context);
int cg_battle_status_character_read(cg_character_pool *pool, int number, cg_battle_status_actor *out);
int cg_battle_status_character_write(cg_character_pool *pool, const cg_battle_status_actor *actor);
/* Native 0x1400d50d0 result phase; effects belong to the original target before cover.
   The returned bits are added to the attack packet flags. */
uint32_t cg_battle_status_after_physical(cg_battle_effects *effects, int victim_action,
                                        int32_t damage, int32_t hit_flags, int preserve_sleep);

#endif
