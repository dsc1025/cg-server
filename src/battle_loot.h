#ifndef CG_BATTLE_LOOT_H
#define CG_BATTLE_LOOT_H

#include "battle_runtime.h"
#include "item_pool.h"
#include "battle_enemy.h"
#include "battle_death.h"
#include "battle_output.h"
#include "battle_target.h"

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    cg_item_pool *items;
    int maximum_items;
    int pooled;
    cg_enemy_ai_random random;
    void *context;
} cg_battle_loot_context;

typedef struct {
    int owner;
    int32_t before;
    int32_t after;
    int32_t amount;
} cg_battle_gold_hit_result;

int cg_battle_loot_gold_hit(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                            int target, int type_state, int32_t damage,
                            cg_battle_gold_hit_result *result);
int cg_battle_loot_extort_transfer(cg_battle_enemy *enemy, int player, cg_character_pool *characters,
                                    cg_battle_gold_hit_result *result);

typedef struct {
    cg_battle_output *chat;
    const char *lost;
    const char *unchanged;
    int (*updated)(void *context, int character, uint32_t flags);
    void *context;
} cg_battle_gold_hit_notifications;

int cg_battle_loot_gold_notify(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                const cg_battle_gold_hit_result *result,
                                const cg_battle_gold_hit_notifications *notifications);

/* Native 0x1402e5dd0 detached-item assignment. Returns 1 handled, -1 invalid. */
int cg_battle_loot_assign(int number, const cg_battle_loot_context *context);
int cg_battle_loot_enemy(cg_battle_enemy *enemy, const cg_battle_loot_context *context);
typedef struct {
    int slot;
    int available;
} cg_battle_loot_candidate;

/* 2e92c0 pooled-drop recipients, in raw side-0 slot order. */
int cg_battle_loot_reward_candidates(const cg_battle_loot_context *context,
                                        cg_battle_loot_candidate candidates[10], size_t *count);
/* 2e92c0 pooled distribution before individual grants; assigned pool entries
   become -1, while loot_count remains unchanged. */
int cg_battle_loot_reward_distribute(const cg_battle_loot_context *context);
typedef struct {
    const cg_battle_loot_context *loot;
    const cg_character_item_view_context *display;
    void (*awarded)(void *context, int character, const cg_character_item *item);
    void *context;
} cg_battle_loot_reward_context;

typedef struct {
    int slots[3];
    size_t count;
} cg_battle_loot_reward_result;

/* 2f8b50 three temporary drops, without BattleGetProfitEvent. Successful slots
   are notified after the final reward packet. Returns 1 processed, 0 dead, -1 invalid. */
int cg_battle_loot_reward(int side, int slot, const cg_battle_loot_reward_context *context,
                              cg_battle_output *output, cg_battle_loot_reward_result *result);
int cg_battle_loot_account_reflected(int victim, int attacker, int participants, int first,
                                      cg_battle_enemy_store *enemies, const cg_battle_death_context *death,
                                      const cg_battle_loot_context *context, int *recipient);
/* Action-64 success-roll transfer stage: detach enemy slot 23, then use the
   player's native backpack-page search. Caller checks capacity before rolling.
   Returns 1 attempted (slot is the unmodified add result), 0 no transferable
   item/reserved owner, -1 invalid. A failed add retains the detached item. */
int cg_battle_loot_steal_transfer(cg_battle_enemy *enemy, int player,
                                    const cg_battle_loot_context *context, int *slot);

typedef enum {
    CG_BATTLE_STEAL_NO_ITEM,
    CG_BATTLE_STEAL_RESERVED,
    CG_BATTLE_STEAL_FULL,
    CG_BATTLE_STEAL_MISSED,
    CG_BATTLE_STEAL_SUCCESS
} cg_battle_steal_outcome;

typedef struct {
    cg_battle_steal_outcome outcome;
    int item;
    int slot;
    int32_t rate;
} cg_battle_steal_result;

typedef struct {
    cg_battle_output *chat;
    const char *success;
    const char *missed;
    const char *full;
    const char *no_item;
    int (*item_updated)(void *context, int player, int slot);
    void (*diagnostic)(void *context, int message, int player, int slot, int item);
    void *context;
} cg_battle_steal_notifications;

typedef struct {
    const cg_battle_loot_context *loot;
    const cg_battle_target_context *targets;
    const cg_battle_skill_context *skills;
    cg_battle_enemy_store *enemies;
    cg_battle_output *output;
    cg_battle_output *chat;
    int header_value; /* Native DAT_140991550. */
} cg_battle_steal_start_context;

typedef struct {
    int player;
    int target;
    int target_position;
    int tech;
    int32_t cost;
} cg_battle_steal_start_result;

typedef struct {
    const cg_battle_steal_start_context *start;
    const cg_battle_steal_notifications *notifications;
    const cg_battle_skill_experience_context *experience;
    const cg_battle_fame_context *fame;
    float *damage_factor;
    int *weather;
    /* Native d50d0 result codes; format is 6. */
    int (*attack)(void *context, int attacker_position, int target_position, int format);
    /* Native e5020: 0 stops, 1 continues; negative means adapter failure. */
    int (*counter)(void *context, int attacker_position, int target_position);
    void *context;
    void *counter_context; /* NULL uses context, for shared legacy adapters. */
    void *attack_context; /* NULL uses context, for shared legacy adapters. */
} cg_battle_steal_execution_context;

typedef struct {
    cg_battle_steal_start_result started;
    cg_battle_steal_result attempt;
    int attacked;
    int counters;
    int finished;
} cg_battle_steal_command_result;

/* Action 64 including optional physical attack/counter callbacks, without Lua.
   Physical/counter adapters still require concrete caller binding. */
int cg_battle_loot_steal_execute(int position, const cg_battle_steal_execution_context *context,
                                cg_battle_steal_command_result *result);

/* Player action-64 entry through SKL/CHT headers, excluding Lua target edits.
   Returns 1 started, 0 native gate rejected, -1 invalid/interrupted. */
int cg_battle_loot_steal_start(int position, const cg_battle_steal_start_context *context,
                                cg_battle_steal_start_result *result);

/* Appends attempt text after the command's CHT prefix, then notifies the
   received slot on success. NULL formats use the native empty fallback. */
int cg_battle_loot_steal_notify(cg_battle_enemy *enemy, int player, const cg_battle_steal_result *result,
                                const cg_battle_loot_context *context,
                                const cg_battle_steal_notifications *notifications);

/* Action-64 attempt after header emission. Caller retains the native message,
   item notification, FP/experience and optional attack phases. SUCCESS means
   the roll succeeded; slot retains the raw inventory-add result. */
int cg_battle_loot_steal_attempt(cg_battle_enemy *enemy, int player,
                                    const cg_battle_loot_context *context,
                                    const cg_battle_skill_context *skills, cg_battle_steal_result *result);
/* After attempt messages/item notification, before optional attack output.
   All attempt outcomes pay FP/experience; only successful theft awards fame. */
int cg_battle_loot_steal_finish(int player, int target_position, const cg_battle_steal_result *result,
                                const cg_battle_loot_context *context,
                                const cg_battle_skill_context *skills,
                                const cg_battle_skill_experience_context *experience,
                                const cg_battle_fame_context *fame);
typedef struct {
    const cg_battle_steal_start_context *start;
    const cg_battle_skill_experience_context *experience;
    const cg_battle_fame_context *fame;
    const char *success;
    const char *missed;
    const char *blocked;
    const char *already;
    int (*counter)(void *context, int attacker_position, int target_position);
    void *context;
} cg_battle_extort_context;

typedef struct {
    cg_battle_steal_start_result started;
    cg_battle_gold_hit_result gold;
    int32_t rate;
    int draw;
    int already;
    int countered;
    int succeeded;
    int finished;
} cg_battle_extort_result;

int cg_battle_loot_extort_execute(int position, const cg_battle_extort_context *context,
                                    cg_battle_extort_result *result);

/* Normal-mode enemy defeat accounting and drop transfer; special mode remains separate. */
int cg_battle_loot_account_enemy(int victim, int attacker, cg_battle_enemy_store *enemies,
                                    const cg_battle_death_context *death,
                                    const cg_battle_loot_context *context, int *recipient);

#endif
