#ifndef CG_BATTLE_ENEMY_H
#define CG_BATTLE_ENEMY_H

#include "battle_ai.h"
#include "battle_hit.h"
#include "battle_status.h"
#include "battle_skill.h"
#include "character_status.h"
#include "item_pool.h"
#include "battle_magic.h"
#include "battle_strike.h"
#include "battle_injury.h"
#include "battle_guild.h"
#include "localized_messages.h"

typedef struct {
    int active;
    int number;
    int map_object;
    cg_character_login_state state;
    cg_character_status_values status;
    cg_character_detail_values details;
    int status_valid;
    cg_battle_actor_state actor;
    int32_t work_6c4[4];
    int32_t modifiers[8];
    int32_t skills[10];
    int32_t skill_sequences[10];
    int32_t allocation[5];
    int items[28];
    char extra[64];
    int32_t work_780;
    int32_t work_784;
    int32_t work_7e8;
    const cg_guild_guardian *guild_guardian;
    int32_t work_7f4;
    int32_t work_7f8;
    int32_t work_804;
    int32_t work_7fc;
    int32_t work_8c8;
    int32_t work_800;
    uint32_t work_814;
    cg_battle_entry *work_820;
    int32_t work_828;
    int32_t work_82c;
    int32_t work_830;
    int32_t work_834;
    int32_t work_838;
    int32_t work_83c[2];
    int32_t work_844;
    int32_t work_84c;
    int32_t work_850;
    char work_854[64];
    int32_t work_8b8;
    int32_t work_894;
    int32_t head_effects[3];
    uint32_t other_flags;
    int32_t work_a94[4];
    int reserved;
} cg_battle_enemy;

typedef struct cg_battle_enemy_store {
    cg_battle_enemy *entries;
    size_t count;
    uint32_t (*type_mask)(void *context, int type);
    void *context;
    size_t *available;
    size_t available_head;
    size_t available_count;
    int first_number;
    cg_item_pool *items;
    cg_character_pool *shared_characters;
} cg_battle_enemy_store;

typedef struct {
    cg_battle_enemy_store *store;
    const cg_battle_actor_speed_context *speed;
} cg_battle_enemy_speed_access;

typedef struct {
    const cg_character_pet_source_context *source;
    cg_item_pool *items;
    const cg_character_item_factory *factory;
    uint32_t current_time;
    int32_t default_90;
    int32_t default_a8;
} cg_battle_enemy_generation_context;

typedef struct cg_battle_enemy_generation_access {
    cg_battle_enemy_store *store;
    const cg_battle_enemy_generation_context *generation;
    /* 1 reserves a numbered inactive store entry, 0 exhausted, negative error. */
    int (*reserve)(void *context, int *number);
    int (*release)(void *context, int number);
    void *context;
} cg_battle_enemy_generation_access;

/* Initialize fresh entries and queue storage with store->count slots each.
   Partitioned characters share the NPC/monster queue and require matching capacity. */
int cg_battle_enemy_bind_pool(cg_battle_enemy_generation_access *access, cg_character_pool *characters,
                                size_t *available);

int cg_battle_enemy_summon_generate(void *context, int battle, int enemy_index, int *number);
/* aee40 reservation/generation; returns 1 created, 0 skipped, -1 invalid or release failure. */
int cg_battle_enemy_create(const cg_battle_enemy_generation_access *access, int battle, int enemy_index,
                              int32_t level, int32_t level_range, int *number);
/* f1090 allocation/generation; 1 created, 0 exhausted/failed, -1 invalid or release failure. */
int cg_battle_enemy_guardian_generate(const cg_battle_enemy_generation_access *access,
                                         const cg_guild_guardian *guardian,
                                         const cg_battle_guild_source_context *source, int *number);
int cg_battle_enemy_guardian_leave(int number, cg_battle_runtime *battle,
                                     const cg_battle_enemy_generation_access *access, cg_battle_output *output);

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    cg_battle_enemy_store *store;
    const cg_guild_monster_table *definitions;
    const cg_tech_table *techs;
    const cg_localized_messages *messages;
    cg_battle_output *output;
} cg_battle_guardian_appearance_context;

int cg_battle_enemy_guardian_appearance(int position, const cg_battle_guardian_appearance_context *context);

typedef struct {
    cg_item_pool *items;
    cg_battle_output *output;
    int maximum_items;
    int (*updated)(void *context, int number, int slot);
    void *context;
} cg_battle_enemy_summon_finish_context;

/* Action 81 after entry_begin; initialize flags to 1 once for the whole summon loop. */
int cg_battle_enemy_summon_finish(cg_battle_enemy *enemy, cg_battle_entry *entry, int position,
                                    uint32_t *flags, const cg_battle_enemy_summon_finish_context *context);
cg_battle_enemy *cg_battle_enemy_get(cg_battle_enemy_store *store, int number);
/* Type-2 branch of 0x1400c34e0 / 0x140078230, after defeat credit and exit messages.
   Returns 1 removed, 0 no matching normal entry, -1 invalid. */
int cg_battle_enemy_leave(int number, cg_battle_runtime *battle, cg_battle_enemy_store *store,
                            cg_item_pool *items, int maximum_items);
/* Generates into a newly reserved entry. A negative drop_source skips item generation. */
int cg_battle_enemy_generate(cg_battle_enemy *enemy, int number, int drop_source, int enemy_index,
                                int32_t level, int32_t level_range,
                                const cg_battle_enemy_generation_context *context);
/* Initializes a newly reserved entry; releases of a previous occupant belong to its caller. */
int cg_battle_enemy_initialize(cg_battle_enemy *enemy, int number, int32_t default_90, int32_t default_a8);
/* Base-generation portion of 0x1400aee40, on an entry initialized from character defaults.
   Final stat/template/drop processing follows; status_valid is cleared on success. */
int cg_battle_enemy_generate_base(cg_battle_enemy *enemy, int enemy_index, int32_t level, int32_t level_range,
                                    const cg_character_pet_source_context *context, int32_t *steps);
/* f1090 on an initialized entry, through base fields/skills/name; final calculation follows. */
int cg_battle_enemy_guardian_base(cg_battle_enemy *enemy, const cg_guild_guardian *guardian,
                                    const cg_battle_guild_source *source,
                                    const cg_character_pet_source_context *context,
                                    uint32_t (*random)(void *context), void *random_context);
/* f1090 on a newly reserved entry; guardian is borrowed for the character's lifetime. */
int cg_battle_enemy_generate_guardian(cg_battle_enemy *enemy, int number, const cg_guild_guardian *guardian,
                                        const cg_battle_guild_source *source,
                                        const cg_battle_enemy_generation_context *context,
                                        uint32_t (*random)(void *context), void *random_context);
int cg_battle_enemy_recalculate(cg_battle_enemy *enemy, const cg_character_stat_tables *tables);
int cg_battle_enemy_skill_modifiers(cg_battle_enemy_store *store, int number,
                                    const cg_battle_skill_context *context, int *attacks);
/* other callback for cg_battle_actor_speed_context; context is cg_battle_enemy_speed_access. */
int cg_battle_enemy_action_speed(void *context, int number, int secondary, int mode,
                                    const cg_battle_effects *effects, int32_t *speed);
/* emit creates and places the item immediately, preserving shared random-source order. */
int cg_battle_enemy_generate_drops(const cg_enemy *definition, int enemy_index,
                                    cg_enemy_ai_random random, void *random_context,
                                    void (*emit)(void *context, int slot, int item_id), void *context);
int cg_battle_enemy_populate_drops(cg_battle_enemy *enemy, const cg_enemy *definition, int enemy_index,
                                    cg_item_pool *items, const cg_character_item_factory *factory,
                                    uint32_t current_time, cg_enemy_ai_random random, void *random_context);
/* Final template fields of 0x1400aee40, after stat calculation; drop processing is separate. */
int cg_battle_enemy_apply_definition(cg_battle_enemy *enemy, const cg_enemy *definition,
                                    const cg_enemy_base *base);
/* Experience portion of 0x1400aee40; steps is the generation level multiplier, not display level. */
int cg_battle_enemy_set_experience(cg_battle_enemy *enemy, const cg_enemy *definition,
                                    const cg_enemy_base *base, int32_t steps,
                                    cg_enemy_ai_random random, void *random_context);
/* Callback context is cg_battle_enemy_store. */
int cg_battle_enemy_character_read(void *context, int number, cg_battle_character_view *out);
int cg_battle_enemy_fp_read(void *context, int number, int32_t *fp);
int cg_battle_enemy_actor_read(void *context, int number, cg_battle_actor_state *out);
int cg_battle_enemy_actor_write(void *context, int number, const cg_battle_actor_state *state);
int cg_battle_enemy_ai_read(void *context, int number, cg_battle_ai_actor *out);
int cg_battle_enemy_rule_selected(void *context, int number, int rule);
int cg_battle_enemy_status_read(void *context, int number, cg_battle_status_actor *out);
int cg_battle_enemy_status_application_read(cg_battle_enemy_store *store,
                                            const cg_enemy_ai_table *tactics, int number,
                                            cg_battle_status_application_actor *out);
int cg_battle_enemy_status_write(void *context, const cg_battle_status_actor *actor);
int cg_battle_enemy_injury_read(void *context, int number, cg_battle_injury_actor *out);
int cg_battle_enemy_injury_write(void *context, const cg_battle_injury_actor *actor);
int cg_battle_enemy_bind_injury(cg_battle_enemy_store *store, cg_battle_injury_context *injury);
int cg_battle_enemy_magic_read(cg_battle_enemy_store *store, int number,
                                const cg_battle_magic_parameters *parameters,
                                const cg_battle_effects *effects, cg_battle_magic_actor *out);
uint32_t cg_battle_enemy_equipment_flags(const cg_battle_enemy *enemy, cg_item_pool *items);
/* Same initialized weapon-field/lifetime contract as strike_character_read. */
int cg_battle_enemy_strike_read(cg_battle_enemy_store *store, cg_item_pool *items, int number,
                                cg_battle_entry *entry, const cg_battle_effects *effects,
                                const cg_tech_table *techs, cg_battle_strike_actor *out);
int cg_battle_enemy_status_reflect(void *context, int number, cg_battle_entry *entry, int position,
                                    const cg_battle_status_context *status);
int cg_battle_enemy_hit_read(cg_battle_enemy_store *store, int number, int ranged, uint32_t weapon_flags,
                            cg_battle_effects *effects, cg_battle_hit_actor *out);
int cg_battle_enemy_hit_write(cg_battle_enemy_store *store, const cg_battle_hit_actor *actor);
void cg_battle_enemy_hit_synchronize(void *context, cg_battle_hit_actor *actor);
uint32_t cg_battle_enemy_type_mask(void *context, int type);
/* Installs the enemy callbacks; existing player/pet pool pointers are retained. */
int cg_battle_enemy_bind(cg_battle_enemy_store *store, cg_battle_character_access *characters,
                        cg_battle_actor_access *actors, cg_battle_ai_context *ai);

#endif
