#ifndef CG_BATTLE_SETTLEMENT_H
#define CG_BATTLE_SETTLEMENT_H

#include "battle_death.h"
#include "battle_enemy.h"
#include "battle_exit.h"
#include "battle_loot.h"

typedef struct {
    int character;
    int32_t change;
    int32_t total;
} cg_battle_duel_update;

typedef struct {
    int deaths;
    size_t update_count;
    cg_battle_duel_update updates[20];
} cg_battle_special_settlement_result;

typedef struct {
    const cg_battle_death_context *death;
    const cg_battle_loot_context *loot;
    cg_battle_enemy_store *enemies;
    int (*duel_updated)(void *context, const cg_battle_duel_update *score);
    void *duel_context;
} cg_battle_settlement_context;

typedef struct {
    int recipient;
    cg_battle_special_settlement_result special;
} cg_battle_settlement_result;

/* c7680 reward qualification; 1 eligible, 0 ineligible, -1 invalid. */
int cg_battle_settlement_reward_eligible(int number, const cg_battle_death_context *context);

typedef struct {
    int participants;
    int eligible_players;
} cg_battle_reward_preparation;

/* 2e92c0 non-duel reward preparation; selected pet slots are written to entry
   field 10. Called once before distribution; preserves the accumulated work_60. */
int cg_battle_settlement_reward_prepare(const cg_battle_death_context *context,
                                           cg_battle_reward_preparation *result);

typedef struct {
    const cg_battle_death_context *death;
    const cg_battle_reward_preparation *preparation;
    const int32_t *party_rates;
    int32_t experience_rate;
    /* Native 076d60: 1 active, 0 inactive, negative interrupted. */
    int (*fever)(void *context, int character);
    void *context;
} cg_battle_reward_context;

/* 2e92c0 non-duel experience amounts, after reward_prepare; writes work_778.
   party_rates has five entries. Applying experience and level-ups follows. */
int cg_battle_settlement_reward_amounts(const cg_battle_reward_context *context);

/* Non-duel 2e92c0 preparation/amounts/pooled-loot sequence, after any special
   completion handler. Returns 1 distributed, 0 outside this branch, -1 interrupted. */
int cg_battle_settlement_reward_distribution(const cg_battle_reward_context *context,
                                               const cg_battle_loot_context *loot,
                                               cg_battle_reward_preparation *preparation);

typedef struct {
    cg_character_pool *characters;
    int custom_party_rates;
    const int32_t *party_rates;
    int (*debug)(void *context, int owner, int character, int32_t original, int32_t credited);
    void *context;
} cg_battle_reward_credit_context;

/* 2ee230 without GetExpEvent: party adjustment and experience credit, before
   gain_levels. Custom party_rates has five leader/member pairs. */
int cg_battle_settlement_reward_credit(int number, const cg_battle_reward_credit_context *context,
                                          cg_battle_reward_credit *result);

typedef struct {
    const cg_battle_reward_credit_context *credit;
    const cg_character_growth_context *growth;
    int messages_enabled;
    int (*message)(void *context, int character, int level_up, int32_t value);
    int (*points_updated)(void *context, int character);
    int (*recalculate)(void *context, int character);
    int (*primary)(void *context, int character, uint32_t flags);
    int (*secondary)(void *context, int character, uint32_t flags);
    int (*map_updated)(void *context, int character);
    void *context;
} cg_battle_reward_player_context;

/* 2f8b50 player credit/growth/status phase. Address-book updates, skill and
   inventory lists, carried-pet processing and the final result packet follow. */
int cg_battle_settlement_reward_player(int number, const cg_battle_reward_player_context *context,
                                          cg_battle_reward_player_result *result);

typedef struct {
    const cg_battle_reward_credit_context *credit;
    const cg_character_growth_context *growth;
    const cg_character_pet_loyalty_context *loyalty;
    const cg_battle_skill_context *skills;
    int messages_enabled;
    int (*message)(void *context, int owner, int slot, int level_up, int32_t value);
    int (*points_updated)(void *context, int owner, int slot);
    int (*recalculate)(void *context, int owner, int slot);
    int (*changed)(void *context, int owner, int slot, uint32_t flags);
    int (*details)(void *context, int owner, int slot);
    void *context;
} cg_battle_reward_pet_context;

/* One carried-pet iteration of 2f8b50; processed marks modes 1/2 included in
   the final reward packet. Returns 1 handled, 0 absent, -1 interrupted. */
int cg_battle_settlement_reward_pet(int number, int slot, const cg_battle_reward_pet_context *context,
                                       cg_battle_reward_pet_result *result);

/* 2f8b50 skill reward tail: consumes positive entry totals and their level-up
   bits. Returns 1 processed, 0 dead, -1 invalid; side/slot are raw roster indexes. */
int cg_battle_settlement_reward_skills(int side, int slot, const cg_battle_death_context *context,
                                          cg_battle_output *output);

typedef struct {
    const cg_battle_death_context *death;
    const cg_battle_loot_reward_context *loot;
    int (*deliver)(void *context, int character, const char *text);
    int (*inventory)(void *context, int character, const int *slots, size_t count);
    void *context;
    const cg_passive_skill_table *passive;
    const cg_battle_skill_experience_context *experience;
} cg_battle_reward_tail_context;

/* Normal-side 2f8b50 tail after player/pet growth: passive skill experience,
   fame, drops, skill totals, Gn, then inventory refresh. */
int cg_battle_settlement_reward_tail(int side, int slot, const cg_battle_reward_player_result *player,
                                        const cg_battle_reward_pet_result pets[5],
                                        const cg_battle_reward_tail_context *context);

typedef struct {
    const cg_battle_reward_player_context *player;
    const cg_battle_reward_pet_context *pet;
    const cg_battle_reward_tail_context *tail;
    int (*level_updated)(void *context, int character);
    int (*skill_updated)(void *context, int character, int slot);
    int (*inventory)(void *context, int character, const int *slots, size_t count);
    void *context;
} cg_battle_reward_grant_context;

/* Normal-side 2f8b50, without Lua callbacks; level_updated supplies the native
   address-book/upstream update. Returns 1 granted, 0 excluded, -1 interrupted. */
int cg_battle_settlement_reward_grant(int side, int slot, const cg_battle_reward_grant_context *context,
                                         cg_battle_reward_grant_result *result);

typedef struct {
    const cg_battle_death_context *death;
    cg_battle_enemy_store *enemies;
    const cg_battle_reward_grant_context *grant;
    int (*duel_updated)(void *context, const cg_battle_duel_update *score);
    void *context;
} cg_battle_finish_actor_context;

/* settle callback for cg_battle_exit_finished_actors: mode-9 fame before the
   ordinary reward/duel-score branch. */
int cg_battle_settlement_finish_actor(void *context, int side, int slot);

typedef struct cg_battle_finish_context {
    cg_battle_runtime *battles;
    size_t count;
    const cg_battle_exit_context *exit;
    const cg_battle_finish_actor_context *actors;
    const cg_battle_reward_context *rewards;
    const cg_battle_loot_context *loot;
    int maximum_items;
    int pooled;
    int (*speed_check)(void *context, int battle);
    void *context;
} cg_battle_finish_context;

/* 2e92c0 without Lua: completion, speed check, distribution, actor grants and
   exits, watcher exits/releases, then main release. */
int cg_battle_settlement_finish(const cg_battle_finish_context *context);

typedef struct {
    cg_battle_settlement_result accounting;
    cg_battle_death_pet_change pet_change;
    uint32_t flags;
    int appearance_refreshes;
} cg_battle_magic_death_preparation;

typedef struct {
    int (*appearance)(void *context, int character);
    int (*pet_changed)(void *context, int owner, int previous_pet, uint32_t flags);
    void *context;
} cg_battle_magic_death_notifications;

typedef struct {
    int enabled;
    int (*emit)(void *context, int battle, int character, int message_id);
    void *context;
    const char *fly_format;
    int (*text)(void *context, int character, const char *message);
} cg_battle_death_messages;

typedef struct {
    int (*soul_lost)(void *context, int character);
    int (*recalculate)(void *context, int character);
    int (*snapshot)(void *context, int character);
    void *context;
} cg_battle_normal_death_notifications;

typedef struct {
    cg_battle_death_penalty_result penalties;
    cg_battle_exit_result exit;
    int removed;
} cg_battle_normal_death_result;

typedef struct {
    const cg_login_point_table *points;
    cg_login_point_random random;
    void *random_context;
    const cg_character_party_leave_context *party;
    const char *player_format;
    int (*move)(void *context, int character, const int32_t destination[4]);
    int (*map_updated)(void *context, int character);
    void *context;
} cg_battle_player_fly_context;

typedef struct {
    cg_battle_exit_result pet_exit;
    cg_battle_normal_death_result player;
} cg_battle_player_fly_result;

/* 2d9180 player branch after success: no death penalties or fame. */
int cg_battle_settlement_forced_player_exit(int victim, const cg_battle_exit_context *exit_context,
                                               const cg_battle_player_fly_context *fly,
                                               cg_battle_player_fly_result *result);
int cg_battle_settlement_forced_pet_exit(int victim, const cg_battle_exit_context *exit_context,
                                            cg_battle_exit_result *result);

typedef struct {
    const cg_battle_settlement_context *settlement;
    const cg_battle_ai_context *ai;
    const cg_battle_talk_context *talk;
    const cg_battle_death_messages *messages;
    const cg_battle_normal_death_notifications *notifications;
    const cg_battle_exit_context *exit;
    const cg_battle_player_fly_context *fly;
} cg_battle_death_resolution_context;

typedef struct {
    cg_battle_normal_death_result normal;
    cg_battle_player_fly_result player_fly;
    int removed;
} cg_battle_death_resolution_result;

typedef struct {
    cg_battle_magic_death_preparation preparation;
    cg_battle_death_resolution_result resolution;
    uint32_t flags;
} cg_battle_magic_death_result;

typedef struct {
    cg_battle_settlement_result accounting;
    cg_battle_death_pet_change pet_change;
    cg_battle_death_resolution_result resolution;
    uint32_t flags;
} cg_battle_physical_death_result;

/* Callback for magic execution's work_830 predicate. Context is the settlement
   context. Players/enemies retain the native integer; pet owner pointers are
   represented by 0 because their aligned low word cannot equal 1.
   The returned value is only for the native == 1 credit/fame checks. */
int cg_battle_settlement_credit_tag(void *context, int character, int32_t *value);

typedef struct {
    int participants;
    int processed;
    int recipients[10];
    int last_member;
} cg_battle_combination_credit_result;

int cg_battle_settlement_combination_credit(int victim, const int positions[11], int credit_index,
                                              const cg_battle_settlement_context *context,
                                              cg_battle_combination_credit_result *result);
int cg_battle_settlement_combination_target_death(int victim, int last_attacker, int severity,
                                                    const int positions[11],
                                                    const cg_battle_death_resolution_context *context,
                                                    const cg_battle_magic_death_notifications *notifications,
                                                    cg_battle_physical_death_result *result);
int cg_battle_settlement_combination_reflected_death(int victim, int attacker, int last_victim, int severity,
                                                       int positions[11],
                                                       const cg_battle_death_resolution_context *context,
                                                       const cg_battle_magic_death_notifications *notifications,
                                                       cg_battle_physical_death_result *result);

/* Native 0x1402e5dd0 special mode and 0x1403040d0 score writes, without Lua.
   Returned updates require the native client notification and duel-record persistence. */
int cg_battle_settlement_special(const int positions[10], cg_battle_enemy_store *enemies,
                                    const cg_battle_death_context *context,
                                    cg_battle_special_settlement_result *result);
typedef struct {
    int recipients;
    int32_t penalty;
    int32_t share;
} cg_battle_duel_escape_result;

int cg_battle_settlement_duel_escape(int character, const cg_battle_death_context *context,
                                    cg_battle_duel_escape_result *result);
int cg_battle_settlement_duel_sacrifice(int character, const cg_battle_settlement_context *context,
                                         cg_battle_duel_escape_result *result);
int cg_battle_settlement_duel_score(int side, int slot, cg_battle_enemy_store *enemies,
                                    const cg_battle_death_context *context,
                                    cg_battle_duel_update *result, int *notify);
/* 2e92c0 score distribution branch before per-actor scoring. side_bonus maps
   native side offset 0x80; the caller selects this branch instead of normal XP. */
int cg_battle_settlement_duel_distribution(const cg_battle_death_context *context);
/* Native 0x1402e5dd0 mode dispatch. Normal mode also counts non-enemy deaths.
   Returns 1 processed, -1 invalid; result may contain partial changes on error. */
int cg_battle_settlement_account(int victim, int attacker, const int positions[10],
                                    const cg_battle_settlement_context *context,
                                    cg_battle_settlement_result *result);
/* 0x1400ec650 mode-2 fame through injury, before 0x1400e15b0 / 0x1400e2840.
   Notifications are required for the player/pet branches that invoke them.
   Returns 1 prepared, 0 no immediate death, -1 invalid or interrupted. */
int cg_battle_settlement_magic_prepare(int attacker, cg_battle_hit_actor *victim,
                                        const cg_battle_magic_hit_result *hit, int32_t work_830,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_magic_death_preparation *result);
/* ec650 combined-reflection death: credit each valid reflector's fame, then
   account the caster's self-inflicted death once. Remaining death penalties follow. */
int cg_battle_settlement_reflected_prepare(int caster, const cg_battle_magic_reflections *reflections,
                                            const cg_battle_magic_hit_result *hit, int32_t work_830,
                                            const cg_battle_settlement_context *context,
                                            const cg_battle_magic_death_notifications *notifications,
                                            cg_battle_magic_death_preparation *result);
/* Type-2 victim in 0x1400e15b0, after injury and accounting. NULL messages disables
   the optional death message. Returns 1 processed, -1 invalid or interrupted. */
int cg_battle_settlement_enemy_normal(int victim, int attacker,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_ai_context *ai, const cg_battle_talk_context *talk,
                                        const cg_battle_death_messages *messages, int *removed);
/* Player/pet retained branch of e15b0, after injury/accounting. Soul callbacks
   precede effect clearing; snapshot is gated by the attacker's death flag.
   Returns 1 processed, -1 invalid/interrupted, -2 branch requiring actor removal. */
int cg_battle_settlement_character_normal(int victim, int attacker,
                                            const cg_battle_settlement_context *context,
                                            const cg_battle_ai_context *ai, const cg_battle_talk_context *talk,
                                            const cg_battle_death_messages *messages,
                                            const cg_battle_normal_death_notifications *notifications,
                                            cg_battle_death_penalty_result *result);
/* e15b0 ordinary death dispatch, after injury/accounting. Removal credits and
   the optional death message precede c34e0. Returns 1 processed, -1 interrupted,
   -2 unsupported victim kind; earlier changes remain on interruption. */
int cg_battle_settlement_normal(int victim, int attacker, int32_t work_830,
                                    const cg_battle_settlement_context *context,
                                    const cg_battle_ai_context *ai, const cg_battle_talk_context *talk,
                                    const cg_battle_death_messages *messages,
                                    const cg_battle_normal_death_notifications *notifications,
                                    const cg_battle_exit_context *exit_context,
                                    cg_battle_normal_death_result *result);
/* Type-2 victim in 0x1400e2840; attacker -1 represents native NULL.
   text sends 0x140042330 and returns negative on error, zero if disconnected. */
int cg_battle_settlement_enemy_severe(int victim, int attacker,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_ai_context *ai, const cg_battle_talk_context *talk,
                                        const cg_battle_death_messages *messages, int *removed);
/* Unridden pet branch of e2840. Clears the pet's experience share/state before
   c34e0 and broadcasts afterward, including in duels. Attacker -1 is NULL.
   Returns 1 processed, -1 interrupted, -2 rider/player branch. */
int cg_battle_settlement_pet_severe(int victim, int attacker,
                                    const cg_battle_settlement_context *context,
                                    const cg_battle_death_messages *messages,
                                    const cg_battle_exit_context *exit_context,
                                    cg_battle_normal_death_result *result);
/* e2840 player branch, including mounted-pet redirection; attacker -1 is NULL.
   move applies the selected login point; map_updated follows it before exit.
   Both callbacks return 1 on success. NULL messages disables all text delivery;
   enabled controls ordinary/self messages, not the final fly-away broadcast.
   Returns 1 processed, -1 interrupted, -2 other victim kind. */
int cg_battle_settlement_player_severe(int victim, int attacker,
                                        const cg_battle_settlement_context *context,
                                        const cg_battle_death_messages *messages,
                                        const cg_battle_normal_death_notifications *notifications,
                                        const cg_battle_exit_context *exit_context,
                                        const cg_battle_player_fly_context *fly,
                                        cg_battle_player_fly_result *result);
/* Dispatch e15b0/e2840 after accounting and injury: mode 0 ordinary, 1 fly-away.
   Returns 1 processed, -1 invalid/interrupted, -2 unsupported victim kind. */
int cg_battle_settlement_resolve(int victim, int attacker, int mode, int32_t work_830,
                                    const cg_battle_death_resolution_context *context,
                                    cg_battle_death_resolution_result *result);
int cg_battle_settlement_random_self_exit(int caster, const cg_battle_death_resolution_context *context,
                                            cg_battle_death_resolution_result *result);
int cg_battle_settlement_random_self_prepare(int caster, const cg_battle_death_resolution_context *context,
                                               const cg_battle_magic_death_notifications *notifications,
                                               cg_battle_death_pet_change *pet_change);
typedef struct {
    const cg_battle_death_resolution_context *death;
    cg_battle_output *output;
    int32_t animation;
} cg_battle_direct_death_context;

typedef struct {
    cg_battle_settlement_result accounting;
    cg_battle_death_resolution_result death;
    int performed;
    int finished;
} cg_battle_direct_death_result;

int cg_battle_settlement_direct_death(int position, int target,
                                        const cg_battle_direct_death_context *context,
                                        cg_battle_direct_death_result *result);
int cg_battle_settlement_instant_death(int victim, int attacker, uint32_t flags,
                                        const cg_battle_death_resolution_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_physical_death_result *result);
/* Action 73: forced zero HP, ordinary death, rider zeroing before injury; no kill fame. */
int cg_battle_settlement_forced_normal_death(int victim, int attacker,
                                              const cg_battle_death_resolution_context *context,
                                              const cg_battle_magic_death_notifications *notifications,
                                              cg_battle_physical_death_result *result);
/* Action 66 effect 9, after its discarded draw and before its distinct removal phase. */
int cg_battle_settlement_random_death_prepare(int victim, int attacker,
                                                const cg_battle_settlement_context *context,
                                                const cg_battle_magic_death_notifications *notifications,
                                                cg_battle_physical_death_result *result);
int cg_battle_settlement_random_death_resolve(int victim, int attacker,
                                                const cg_battle_death_resolution_context *context,
                                                cg_battle_death_resolution_result *result);
int cg_battle_settlement_sacrifice_death(int caster, const cg_battle_death_resolution_context *context,
                                           const cg_battle_magic_death_notifications *notifications,
                                           cg_battle_physical_death_result *result);
int cg_battle_settlement_sacrifice_target_death(int victim, int caster, int mode, uint32_t flags,
                                                 const cg_battle_death_resolution_context *context,
                                                 const cg_battle_magic_death_notifications *notifications,
                                                 cg_battle_physical_death_result *result);
int cg_battle_settlement_random_sacrifice_target_death(int victim, int caster, int mode, uint32_t flags,
                                                        const cg_battle_death_resolution_context *context,
                                                        const cg_battle_magic_death_notifications *notifications,
                                                        cg_battle_physical_death_result *result);
/* ec650 death sequence after HP application, before hit output/equipment wear.
   NULL reflections selects a normal target; otherwise victim/attacker must be
   the caster and combined reflected damage has already been applied.
   Returns 1 settled, 0 no immediate death, negative as resolve; flags remain
   available for output. Errors retain earlier accounting/state/notifications. */
int cg_battle_settlement_magic_death(int victim, int attacker, int32_t work_830,
                                        const cg_battle_magic_hit_result *hit,
                                        const cg_battle_magic_reflections *reflections,
                                        const cg_battle_magic_death_notifications *notifications,
                                        const cg_battle_death_resolution_context *context,
                                        cg_battle_magic_death_result *result);
/* 0x140272850 ordinary/single-reflection death, before equipment and hit output. */
int cg_battle_settlement_magic_attack_death(int caster, int target, const cg_battle_magic_hit_result *hit,
                                              const cg_battle_magic_death_notifications *notifications,
                                              const cg_battle_death_resolution_context *context,
                                              cg_battle_physical_death_result *result);
int cg_battle_settlement_magic_attack_reflected_fame(int caster, const cg_battle_magic_reflections *reflections,
                                                      const cg_battle_settlement_context *context);
/* 0x140272850 accounting, after fame; fly-away output and injury precede this phase. */
int cg_battle_settlement_magic_attack_reflected_account(int caster, cg_battle_magic_reflections *reflections,
                                                          uint32_t (*random)(void *context), void *random_context,
                                                          const cg_battle_settlement_context *context,
                                                          cg_battle_settlement_result *result, int *last_attacker);
/* Combined-reflection fly-away phase after kill fame, before output/equipment/accounting. */
int cg_battle_settlement_magic_attack_reflected_severe_prepare(int caster, int32_t maximum_level,
                                                                const cg_battle_settlement_context *context,
                                                                const cg_battle_magic_death_notifications *notifications,
                                                                cg_battle_physical_death_result *result);
int cg_battle_settlement_magic_attack_reflected_cleanup(int caster, const cg_battle_settlement_context *context,
                                                          const cg_battle_magic_death_notifications *notifications);
/* d50d0 after HP/status writes and its kill-fame phase. Attacker/victim are the
   resolved roles after cover/reflection; mode 0 ordinary, 1 fly-away. Appearance
   refresh is required for every kind. Severe pet notification precedes accounting.
   Returns 1 settled, 0 living, negative on interruption/unsupported victim. */
int cg_battle_settlement_physical_death(int victim, int attacker, int mode, uint32_t flags,
                                        int32_t work_830, const cg_battle_death_resolution_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_physical_death_result *result);
/* e31a0 target death: accounting precedes player-only appearance cleanup and
   severe pet removal. The caller performs mode-2 kill fame first. */
int cg_battle_settlement_riding_death(int victim, int attacker, int mode, uint32_t flags,
                                         int32_t work_830, const cg_battle_death_resolution_context *context,
                                         const cg_battle_magic_death_notifications *notifications,
                                         cg_battle_physical_death_result *result);
/* 2e3b20 uses the same cleanup/removal sequence without the preceding 2e5dd0
   accounting call. Its caller retains original source/target roles. */
int cg_battle_settlement_collateral_death(int victim, int attacker, int mode, uint32_t flags,
                                            int32_t work_830, const cg_battle_death_resolution_context *context,
                                            const cg_battle_magic_death_notifications *notifications,
                                            cg_battle_physical_death_result *result);
/* e5020 after kill fame and severe-mode selection. Counter accounting/appearance
   precede severe actor fields; pet cancellation/notification follow injury. */
int cg_battle_settlement_counter_death(int victim, int attacker, int mode, uint32_t flags,
                                        int32_t work_830, const cg_battle_death_resolution_context *context,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_physical_death_result *result);

#endif
