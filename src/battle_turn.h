#ifndef CG_BATTLE_TURN_H
#define CG_BATTLE_TURN_H

#include "battle_roster.h"
#include "battle_actor.h"
#include "battle_output.h"

struct cg_battle_enemy_store;

typedef struct {
    int character;
    int side;
    int32_t speed;
    int position;
    int combination;
    uint32_t side_flags;
    int secondary;
    int row_changed;
} cg_battle_turn_action;

typedef struct {
    cg_battle_turn_action actions[42];
    size_t count;
    int players[20];
    size_t player_count;
    int mode;
} cg_battle_turn_order;

typedef struct {
    int attack_counts[40];
    int targets[80];
} cg_battle_turn_workspace;

/* 2f2ab0's shared command workspace: counts start at 1, targets at -1. */
int cg_battle_turn_workspace_initialize(cg_battle_turn_workspace *workspace);
/* Native count slots 40/41 overlap the first two target slots. */
int *cg_battle_turn_attack_slot(cg_battle_turn_workspace *workspace, size_t index);
/* Models the observed targets[-1] access as the preceding count slot, without
   pointer arithmetic outside targets. Other accepted indices are 0..79. */
int *cg_battle_turn_target_slot(cg_battle_turn_workspace *workspace, int index);
int cg_battle_turn_secondary_factor(const cg_battle_roster *roster, int position,
                                    const cg_battle_character_access *characters, float *factor);
int cg_battle_turn_secondary_queue(cg_battle_roster *roster, const int *positions, size_t capacity,
                                      int *count, int current_action,
                                      const cg_battle_character_access *characters, cg_battle_output *output,
                                      size_t *processed);

typedef struct {
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    const cg_battle_actor_speed_context *speed;
    int normal_mode_chance;
    int duel_mode_chance;
    cg_enemy_ai_random random;
    void *random_context;
} cg_battle_turn_context;

int cg_battle_turn_modifier_tick(cg_battle_roster *roster, int character, int position,
                                const cg_battle_character_access *characters,
                                const cg_battle_actor_access *actors, cg_battle_output *output);
int cg_battle_turn_modifier_record(const cg_battle_roster *roster, int character,
                                    const cg_battle_character_access *characters,
                                    int *positions, size_t capacity, int *count);
int cg_battle_turn_modifier_queue(cg_battle_roster *roster, const int *positions, size_t capacity,
                                    int *count, const cg_battle_character_access *characters,
                                    const cg_battle_actor_access *actors, cg_battle_output *output,
                                    size_t *processed);
/* Native 0x1402f2ab0 collection phase; passive/extra actions are added before sorting. */
int cg_battle_turn_collect(cg_battle_roster *roster, int type, int round, const uint32_t side_flags[2],
                            int override_mode, int mode_chance, const cg_battle_turn_context *context,
                            cg_battle_turn_order *out);
/* c8ed0 player pre-pass, before command masks and notifications. */
int cg_battle_turn_command_prepare(cg_battle_roster *roster, const cg_battle_character_access *characters);
int cg_battle_turn_command_prepare_player(cg_battle_roster *roster, int side, int slot,
                                             const cg_battle_character_access *characters, int *force);
int cg_battle_turn_command_wait(const cg_battle_roster *roster, const cg_battle_actor_access *actors);
int cg_battle_turn_command_cleanup(cg_battle_roster *roster, const cg_battle_character_access *characters,
                                      const cg_battle_actor_access *actors, struct cg_battle_enemy_store *enemies,
                                      int (*recalculate)(void *context, int number), void *context);
int cg_battle_turn_scene_flags(cg_battle_entry *entry, int number, uint32_t side_flags,
                                  const cg_battle_actor_access *actors, struct cg_battle_enemy_store *enemies,
                                  uint32_t *flags);
/* c8ed0 base menu flags, before selected-pet/skill/weapon restrictions. */
int cg_battle_turn_command_player_flags(cg_battle_roster *roster, const uint32_t side_flags[2],
                                          int side, int slot, const cg_battle_character_access *characters,
                                          uint32_t *flags);
/* pet_effects describes the selected pet's separately resolved work_820 entry, or NULL. */
int cg_battle_turn_command_pet_flags(const cg_battle_roster *roster, int side, int slot,
                                       const cg_battle_character_access *characters,
                                       const cg_battle_effects *pet_effects, uint32_t incoming,
                                       uint32_t *flags, int *pet_number);
void cg_battle_turn_sort(cg_battle_turn_order *order);
int cg_battle_turn_command_riding_allowed(cg_character_pool *characters, int number,
                                            const cg_character_login_calculation_context *calculation,
                                            const cg_ride_pet_table *rides, const cg_battle_effects *pet_effects);
/* Native 0x1400c63d0 A-packet ready mask, before recipient selection. */
int cg_battle_turn_ready_mask(const cg_battle_roster *roster,
                                const cg_battle_character_access *characters, uint32_t *mask);
int cg_battle_turn_ready(cg_battle_roster *roster, int side, int side_kind,
                            const cg_battle_character_access *characters,
                            const cg_battle_actor_access *actors,
                            void (*leave)(void *context, int character), void *context);

#endif
