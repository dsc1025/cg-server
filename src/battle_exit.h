#ifndef CG_BATTLE_EXIT_H
#define CG_BATTLE_EXIT_H

#include "battle_death.h"
#include "battle_equipment.h"
#include "battle_entry.h"

typedef struct {
    cg_character_pool *characters;
    /* b7cb0 mode 1 and conditional title-list/10000000 updates. */
    int (*titles)(void *context, int character);
    /* Object refresh, visible-area refresh, then the current map name. */
    int (*map)(void *context, int character);
    int (*effect)(void *context, int character, int event, int value);
    int (*join)(void *context, int character, int leader);
    int (*text)(void *context, int character, const char *message);
    const char *join_failed_message;
    int (*injury)(void *context, int character);
    int (*display_injury)(void *context, int character, int pet_slot);
    int (*party)(void *context, int character);
    int (*fever)(void *context, int character);
    void *context;
} cg_battle_return_context;

/* d03e0 / eL, excluding ResetCharaBattleStateEvent Lua. */
int cg_battle_exit_return(int number, const cg_battle_return_context *context);

typedef struct {
    const cg_battle_death_context *death;
    const cg_character_login_calculation_context *calculation;
    const cg_character_pet_mount_context *mount;
    const cg_character_pet_dismount_context *dismount;
    cg_item_pool *items;
    int (*equipment_updated)(void *context, int number, int slot);
    int (*skill_updated)(void *context, int number, int slot);
    int (*recalculate)(void *context, int number);
    int (*resume_fever)(void *context, int number);
    int (*pet_recalculate)(void *context, int owner, int slot);
    int (*pet_changed)(void *context, int owner, int slot, uint32_t flags);
    int (*pet_status)(void *context, int owner, int slot);
    int (*player_primary)(void *context, int number, uint32_t flags);
    int (*player_secondary)(void *context, int number, uint32_t flags);
    int (*equipment_slots)(void *context, int number, const int *slots, size_t count);
    int (*client_flags)(void *context, int number, uint8_t flags);
    int (*position)(void *context, int number, int32_t x, int32_t y, int32_t direction);
    void *context;
} cg_battle_exit_context;

typedef struct {
    int character;
    int equipment_updates;
    size_t count;
    int sides[2];
    int slots[2];
    int companions[2];
    cg_battle_exit_resources resources[2];
} cg_battle_exit_result;

/* c34e0 player/pet state phase, without BattleExitEvent Lua. Runs equipment
   updates before rider redirection, removes the normal entries, and restores
   player resources. Companion cleanup, saved-slot/duel restoration, dismount,
   recalculation and client notifications still follow this phase.
   Returns 1 removed, 0 no match/inactive battle, -1 invalid/interrupted. */
int cg_battle_exit_detach(int number, const cg_battle_exit_context *context, cg_battle_exit_result *result);
/* Player/pet c34e0 with the remaining restore/recalculate/notify phases, without
   BattleExitEvent Lua. Each matching side completes before the next side scans.
   Returns as detach; errors retain earlier state and queued notifications.
   Player exits retain completed phases in the battle for retries after roster removal. */
int cg_battle_exit_complete(int number, const cg_battle_exit_context *context, cg_battle_exit_result *result);
/* char_login logout prefix: duel escape accounting and mode-6 fame before c34e0. */
int cg_battle_exit_logout(int number, const cg_battle_exit_context *context, cg_battle_exit_result *result);

typedef struct {
    const cg_battle_exit_context *exit;
    const cg_character_party_leave_context *party;
    const char *message;
    int (*text)(void *context, int character, const char *message);
    void *context;
    int (*leave_party)(void *context, int character);
} cg_battle_withdraw_context;

/* c6370: complete actor exit, leave party, then send the configured notice. */
int cg_battle_exit_withdraw(int number, const cg_battle_withdraw_context *context);
/* c46b0 ordinary player/pet/enemy sweep, before releasing the battle slot.
   Each original actor's state becomes 0 after its exit, including removed enemies. */
int cg_battle_exit_clear_all(const cg_battle_exit_context *context,
                                 cg_battle_enemy_store *enemies, int maximum_items);
/* 2e92c0 actor loop: side 0 then 1, raw slots 9..0, callback before exit,
   original actor state 6 after exit. settle supplies job-100/110 processing and
   ordinary rewards or duel scoring. Partial mutations survive interruption. */
int cg_battle_exit_finished_actors(const cg_battle_exit_context *context,
                                       cg_battle_enemy_store *enemies, int maximum_items,
                                       int (*settle)(void *context, int side, int slot), void *settlement_context);
/* 2e92c0 watcher tail: exit all side-0 viewers first, then release the watcher
   battles. The main battle is retained; type 3 returns 0 without traversing. */
int cg_battle_exit_finished_watchers(const cg_battle_exit_context *context,
                                         cg_battle_runtime *battles, size_t count,
                                         cg_battle_enemy_store *enemies, int maximum_items, int pooled);
/* 2e92c0 common tail after reward/duel distribution: actors, watchers, main
   release. Returns 1 completed, -1 interrupted with earlier mutations retained. */
int cg_battle_exit_finished(const cg_battle_exit_context *context,
                                cg_battle_runtime *battles, size_t count,
                                cg_battle_enemy_store *enemies, int maximum_items, int pooled,
                                int (*settle)(void *context, int side, int slot), void *settlement_context);

typedef struct {
    const cg_battle_exit_context *exit;
    cg_battle_enemy_store *enemies;
    cg_battle_runtime *battles;
    size_t battle_count;
    int maximum_items;
    int pooled_items;
    int (*notify)(void *context, int character, int category, uint32_t resource);
    void *context;
} cg_battle_encounter_failure_context;

/* cd7d0 failure tail: clear actors, release battle resources, then dAgg category 0. */
int cg_battle_exit_encounter_failed(const cg_battle_encounter_presentation_context *presentation,
                                       const cg_battle_encounter_failure_context *context);
/* ccee0 after duel preparation: enter both parties, then notify or clear and
   release on placement failure. Success callbacks must encode event 44.
   Returns native placement status (0 success), -1 interrupted. */
int cg_battle_duel_enter(int opponent, const cg_battle_party_entry_context *party,
                             const cg_battle_encounter_success_context *success,
                             const cg_battle_encounter_failure_context *failure);

typedef struct {
    const cg_battle_party_entry_context *party;
    const cg_battle_encounter_enemies_context *enemies;
    const cg_battle_encounter_success_context *success;
    const cg_battle_encounter_failure_context *failure;
    const cg_encounter_file *encounters;
    const cg_enemy_group_table *groups;
    cg_enemy_group_has_item has_item;
    void *item_context;
    int avoidance_option;
} cg_battle_normal_encounter_context;

/* cd7d0 ordinary encounter after slot allocation and pre-entry transform cleanup.
   Returns native creation status (0 success), -1 invalid/interrupted. */
int cg_battle_encounter_normal(int number, const cg_battle_normal_encounter_context *context);
/* cd7d0 types 2/3, using the same preallocated-battle boundary as normal. */
int cg_battle_encounter_special(int number, int kind, const cg_battle_normal_encounter_context *context);
typedef struct {
    int selector;
    int32_t level;
    int32_t level_range;
    int encounter_id;
} cg_battle_configured_encounter;

/* cd7d0 type 4. Values come from NPC battle offsets 18/1c/20 and argument
   field 3; NPC argument parsing is outside this entry. */
int cg_battle_encounter_configured(int number, const cg_battle_configured_encounter *request,
                                       const cg_battle_normal_encounter_context *context);
typedef struct {
    const int *encounter_ids;
    size_t count;
    int scale_to_map;
    unsigned map_group;
    int floor;
    int side_marker;
} cg_battle_list_encounter;

/* cd7d0 type 1; list and map coordinates are resolved from the target NPC. */
int cg_battle_encounter_list(int number, const cg_battle_list_encounter *request,
                                 const cg_battle_normal_encounter_context *context);

typedef struct {
    int kind;
    const cg_battle_configured_encounter *configured;
    const cg_battle_list_encounter *list;
    void *completion_context;
    void (*completion)(int battle, void *context);
    const int32_t *event_win_destination;
} cg_battle_encounter_request;

typedef struct cg_battle_encounter_create_context {
    const cg_battle_encounter_start_context *start;
    cg_battle_runtime *battles;
    size_t count;
    size_t *cursor;
    int pooled;
    int32_t current_time;
    int32_t current_microseconds;
    /* count prebound contexts, indexed by reserved battle number. */
    const cg_battle_normal_encounter_context *encounters;
} cg_battle_encounter_create_context;

typedef struct {
    const cg_battle_encounter_create_context *creation;
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    const cg_battle_equipment_floor_context *floors;
    cg_map_resource_random random;
    void *random_context;
    int (*refresh_watchers)(void *context);
    void *context;
} cg_battle_duel_create_context;

/* ccee0; per-slot success contexts must encode event 44. refresh_watchers
   rebuilds menus for idle subscribed players on the native special-floor tail. */
int cg_battle_duel_create(int number, int opponent, const cg_battle_duel_create_context *context,
                              int *battle_number);

/* cd7d0 creation, excluding Lua and NPC configuration parsing. battle_number is
   -1 until reserved, and remains the reserved number after creation failure. */
int cg_battle_encounter_create(int number, const cg_battle_encounter_request *request,
                                   const cg_battle_encounter_create_context *context, int *battle_number);

typedef struct {
    const cg_battle_encounter_create_context *creation;
    int (*failed)(void *context, int character);
    int (*ready)(void *context, int character, int observed);
    void *context;
} cg_battle_watch_create_context;

/* 2e8a20. target_state is the observed actor's state supplied by the caller.
   Per-slot success contexts must use watch-success callbacks. */
int cg_battle_watch_create(int number, int target_state, int observed,
                               const cg_battle_watch_create_context *context, int *battle_number);
/* c47c0 before player fly-away/escape: exit the selected battle pet unless it
   is the current mount. Returns 1 removed, 0 no eligible pet, -1 interrupted. */
int cg_battle_exit_battle_pet(int number, const cg_battle_exit_context *context, cg_battle_exit_result *result);
typedef struct {
    cg_battle_exit_result exit;
    int owner;
    int slot;
    int emitted;
} cg_battle_pet_recall_result;

int cg_battle_pet_recall(int position, int selection, const cg_battle_exit_context *context,
                            cg_battle_output *output, cg_battle_pet_recall_result *result);
/* Action 66 effect 8 mutates a player target to its selected pet's position. */
int cg_battle_pet_random_recall(int *position, const cg_battle_exit_context *context,
                                  cg_battle_output *output, cg_battle_pet_recall_result *result);
typedef struct {
    cg_battle_pet_recall_result recall;
    cg_battle_pet_entry_result entry;
    int summoned;
} cg_battle_pet_change_result;

int cg_battle_pet_change(int position, int selection, const cg_battle_entry_context *entry,
                            const cg_battle_exit_context *exit, cg_battle_output *output,
                            cg_battle_pet_change_result *result);
/* c34e0 companion phase, after the player's recalculation/restoration and before
   its final notifications. Does not release drops or shift the companion position.
   Returns 1 cleared, 0 absent/non-player exit, -1 invalid/interrupted. */
int cg_battle_exit_companion(const cg_battle_exit_context *context,
                                const cg_battle_exit_result *detached, size_t index);
/* c34e0 after riding separation/dismount and before duel restoration. Native
   30a700 refreshes the tech list for skill 0x3f1; it does not remove the skill.
   Returns refreshed slot count, -1 invalid/interrupted; type 3 skips this phase. */
int cg_battle_exit_skill_updates(int number, const cg_battle_exit_context *context);
/* c34e0 carried-pet tail, after player/equipment notifications. Restores minimum
   HP, recalculates each pet and sends 30b690, with 285780 for the active mount
   when native work_7e8 is positive. Returns processed count, -1 interrupted. */
int cg_battle_exit_pet_updates(int number, const cg_battle_exit_context *context);
/* c34e0 final player notification sequence, after companion cleanup. Includes
   equipment slots, all carried pets, duel client flags and final coordinates.
   Returns 1 player processed, 0 other kind, -1 invalid/interrupted. */
int cg_battle_exit_notify(int number, const cg_battle_exit_context *context);
/* c34e0 type-2 player, pet and mount backup restoration.
   Returns 1 restored, 0 other branch, -1 invalid/interrupted. */
int cg_battle_exit_duel_resources(int number, const cg_battle_exit_context *context);
/* Pet-state/resource part of the preceding function. Returns pet count,
   0 other branch, -1 invalid/interrupted; last matching pet selects each role. */
int cg_battle_exit_duel_pets(int number, const cg_battle_exit_context *context);
/* c34e0 mount restoration after pet backups. Preserves the old mount's HP/MP
   around dismount; remount uses tech 0x6784 and restores the saved duration.
   Returns 1 processed, 0 other branch, -1 invalid/interrupted. */
int cg_battle_exit_duel_mount(int number, const cg_battle_exit_context *context);

typedef struct {
    const cg_battle_exit_context *exit;
    cg_battle_output *output;
    /* Native side base plus raw_index*0x138. Return 1 resolved (character -1 may mean invalid). */
    int (*raw_character)(void *context, int side, int raw_index, int *character);
    void *context;
} cg_battle_clear_side_context;

int cg_battle_exit_clear_side(int position, const cg_battle_clear_side_context *context);

#endif
