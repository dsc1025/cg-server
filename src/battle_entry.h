#ifndef CG_BATTLE_ENTRY_H
#define CG_BATTLE_ENTRY_H

#include "battle_runtime.h"
#include "battle_guild.h"
#include "map_battle_resource.h"
#include "enemy_formation.h"
#include "battle_equipment.h"
#include "map_objects.h"

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    const cg_battle_duel_entry_context *duel;
    const cg_battle_guild_context *guild;
    void (*encounter_item_updated)(void *context, int character, int slot);
    void (*encounter_item_inactive)(void *context, int character);
    void (*encounter_item_used)(void *context, int initiator, int enemy, int party);
    void *encounter_item_context;
} cg_battle_entry_context;

typedef struct {
    cg_character_pool *characters;
    int (*recalculate)(void *context, int character);
    int (*map_updated)(void *context, int character);
    int (*busy)(void *context, int character);
    void *context;
} cg_battle_encounter_start_context;

/* cd7d0 before allocation: transformation restoration precedes the busy check.
   Returns 0 ready, 6 invalid actor, 9 busy, -1 interrupted. */
int cg_battle_entry_encounter_start(int number, const cg_battle_encounter_start_context *context);
/* 27dab0 watcher placement; native status 0 success, 2 inactive, 4 full,
   5 wrong kind/side, 6 invalid actor, -1 invalid context. */
int cg_battle_entry_watch(int number, const cg_battle_entry_context *context, int *slot);

/* cd7d0 header and guild-mode setup after reserving a battle, before party entry. */
int cg_battle_entry_encounter_prepare(int number, const cg_map_registry *maps,
                                          const cg_battle_entry_context *context);
/* ccee0 after resource selection, before reservation: 0 ready, 9 busy,
   10 same party, -1 invalid actor. */
int cg_battle_entry_duel_check(cg_character_pool *characters, int number, int opponent);
/* ccee0 after resource selection and reservation, before either party enters.
   Returns 0 prepared, 9 busy, 10 same party, -1 invalid context. */
int cg_battle_entry_duel_prepare(int number, int opponent, uint32_t resource,
                                    const cg_map_registry *maps,
                                    const cg_battle_equipment_floor_context *floors,
                                    const cg_battle_entry_context *context);
int cg_battle_entry_encounter_minimum_level(cg_character_pool *characters, int number, int32_t *level);
/* cd7d0 avoidance check using the minimum level saved before formation selection:
   1 avoided, 0 unchanged, -1 invalid. */
int cg_battle_entry_encounter_avoidance(cg_character_pool *characters, int number, int encounter_type,
                                           int option, int32_t maximum_enemy_level, int32_t minimum_level,
                                           cg_map_resource_random random, void *random_context);

/* cb240 placement, duel backup, common initialization and guild/player tail.
   Other battle setup follows. Returns native placement status (0 success,
   4 full, 5 wrong side kind, 6 invalid) or -1 interrupted after partial changes.
   slot is retained after placement even when later preparation fails. */
int cg_battle_entry_begin(int number, int side, int preferred_slot,
                            const cg_battle_entry_context *context, int *slot);
/* cb240 player cleanup after e7000 guild processing. Clears substitute state
   and riding battle counters; returns 1 player processed, 0 other kind, -1 invalid. */
int cg_battle_entry_player_cleanup(int number, const cg_battle_entry_context *context);
typedef struct {
    int pet;
    int slot;
    int placement;
    int mounted;
} cg_battle_pet_entry_result;

int cg_battle_entry_selected_pet(int number, int side, const cg_battle_entry_context *context,
                                int (*recalculate)(void *context, int character), void *recalculate_context,
                                cg_battle_pet_entry_result *result);

typedef struct {
    const cg_battle_entry_context *entry;
    int (*flush)(void *context, int character);
    int (*recalculate)(void *context, int character);
    void *context;
} cg_battle_party_entry_context;

/* cc810: enters the requested character, then idle party slots 1..4.
   flush sends both pending message groups in native order. */
int cg_battle_entry_party(int number, int side, const cg_battle_party_entry_context *context);
/* ccee0: enter side 0, then side 1; reset each side only after successful
   entry. Returns placement status or -1; caller handles failed-battle cleanup. */
int cg_battle_entry_duel_parties(int number, int opponent,
                                    const cg_battle_party_entry_context *context);
typedef struct {
    const cg_battle_entry_context *entry;
    int (*recalculate)(void *context, int character);
    int (*notify)(void *context, int character, int status);
    void *context;
} cg_battle_join_context;

/* cc370: join the target actor's side, notify, then clear accumulated rewards.
   The callback handles the native announcement/mode/P request or failure text.
   Returns placement status, 3 invalid side, 7 invalid battle, -1 interrupted. */
int cg_battle_entry_join(int number, int target, const cg_battle_join_context *context);
/* 2e8a20 watcher party: leader, then idle raw party slots 1..4, flushing both
   pending message groups after each successful placement. */
int cg_battle_entry_watch_party(int number, const cg_battle_party_entry_context *context);

struct cg_battle_enemy_generation_access;
struct cg_battle_enemy_store;

typedef struct {
    cg_character_pool *characters;
    int character;
    int maximum_items;
} cg_battle_encounter_item_context;

/* affb0 required/forbidden item predicate, including equipped slots. */
int cg_battle_entry_encounter_has_item(void *context, int item_id);

typedef struct {
    cg_battle_runtime *battle;
    cg_character_pool *characters;
    struct cg_battle_enemy_store *enemies;
    const cg_map_registry *maps;
    const cg_map_duel_policy *policy;
    cg_map_resource_random random;
    void *random_context;
    int category;
    uint32_t resource;
} cg_battle_encounter_presentation_context;

int cg_battle_entry_encounter_presentation(int category, cg_battle_encounter_presentation_context *context);
/* entered callback for the cd7d0 enemy loop. */
int cg_battle_entry_encounter_enemy(void *context, int number);
int cg_battle_entry_encounter_presentation_finish(cg_battle_encounter_presentation_context *context);

typedef struct {
    const cg_battle_entry_context *entry;
    const struct cg_battle_enemy_generation_access *generation;
    int (*entered)(void *context, int character);
    void *context;
} cg_battle_encounter_enemies_context;

int cg_battle_entry_bind_encounter_presentation(cg_battle_encounter_enemies_context *enemies,
                                                   cg_battle_encounter_presentation_context *presentation);

typedef struct {
    int count;
    int32_t maximum_level;
} cg_battle_encounter_enemies_result;

/* cd7d0 formation metadata and initial resource category (1, 4 or 5), -1 invalid. */
int cg_battle_entry_encounter_formation(int encounter_type, const cg_enemy_encounter_formation *formation,
                                           const cg_enemy_table *enemies, cg_battle_runtime *battle);
/* c4860 and the enemy loop after resource selection; uses the supplied formation levels. */
int cg_battle_entry_encounter_spawn(const cg_enemy_encounter_formation *formation, int positions[10],
                                       const cg_battle_encounter_enemies_context *context,
                                       cg_battle_encounter_enemies_result *result);

typedef struct cg_battle_next_wave_context {
    const cg_battle_entry_context *entry;
    const struct cg_battle_enemy_generation_access *generation;
    const cg_encounter_file *encounters;
    const cg_enemy_group_table *groups;
    cg_enemy_group_has_item has_item;
    void *item_context;
} cg_battle_next_wave_context;

/* 2e10f0 table-driven wave path, without Lua events. A valid formation returns
   1 even if generation or placement leaves no enemies; 0 ends waves, -1 invalid. */
int cg_battle_entry_next_wave(const cg_battle_next_wave_context *context);

/* cd7d0 after enemy generation and avoidance, before notifications or rollback.
   Returns native creation status (8 no enemies, 11 avoided) or -1 invalid. */
int cg_battle_entry_encounter_result(int encounter_type, int avoidance_option, int entry_status, int32_t minimum_level,
                                        const cg_battle_encounter_enemies_result *enemies,
                                        cg_battle_encounter_presentation_context *presentation);

typedef struct {
    cg_battle_encounter_presentation_context *presentation;
    /* 1 connected, 0 disconnected, negative invalid. */
    int (*connected)(void *context, int character);
    int (*notify)(void *context, int character, int category, uint32_t resource);
    int (*refresh_image)(void *context, int character);
    int (*clear_effect)(void *context, int character);
    int (*entered)(void *context, int character, int battle);
    void *context;
    int (*bind_items)(void *context, cg_battle_entry_context *entry);
} cg_battle_encounter_success_context;

/* cd7d0 successful creation tail; returns 1 completed, -1 interrupted. */
int cg_battle_entry_encounter_success(const cg_battle_encounter_success_context *context);
/* 2e8a20 resource/effect/event-42 tail. The entered callback must encode 42;
   chat announcement and the final P request follow separately. */
int cg_battle_entry_watch_success(const cg_battle_encounter_success_context *context);
/* ccee0 resource/effect/event-44 tail for both parties. The entered callback
   must encode 44; the floor-specific idle-player refresh follows separately. */
int cg_battle_entry_duel_success(int opponent, const cg_battle_encounter_success_context *context);

/* cd7d0 enemy loop after c4860 position selection; entered handles per-enemy
   appearance/music processing before count and maximum-level updates.
   Returns placement status, or -1 interrupted; prior entries remain in place. */
int cg_battle_entry_encounter_enemies(const int enemy_indexes[10], const int positions[10],
                                         int32_t level, int32_t level_range,
                                         const cg_battle_encounter_enemies_context *context,
                                         cg_battle_encounter_enemies_result *result);

typedef struct {
    int rider;
    int pet;
    int position;
    int companion_position;
    unsigned dead;
    cg_battle_pet_entry_result entry;
} cg_battle_riding_separation_result;

/* df7c0 state/death-effect phase; RID snapshot output follows. */
int cg_battle_entry_separate_riding(int position, const cg_battle_entry_context *context,
                                      const cg_character_pet_dismount_context *dismount,
                                      int (*recalculate)(void *context, int character), void *recalculate_context,
                                      cg_battle_riding_separation_result *result);
/* df7c0 explicit pair, also usable after reflection clears the pet's rider. */
int cg_battle_entry_separate_pair(int rider, int pet, const cg_battle_entry_context *context,
                                     const cg_character_pet_dismount_context *dismount,
                                     int (*recalculate)(void *context, int character), void *recalculate_context,
                                     cg_battle_riding_separation_result *result);
int cg_battle_entry_riding_snapshot(const cg_battle_riding_separation_result *separated,
                                       const cg_battle_entry_context *context, cg_battle_output *output);
int cg_battle_entry_riding_snapshot_flags(const cg_battle_riding_separation_result *separated,
                                             const cg_battle_entry_context *context, cg_battle_output *output,
                                             uint32_t flags);

typedef struct {
    const cg_battle_entry_context *entry;
    const cg_character_login_calculation_context *calculation;
    const cg_character_pet_dismount_context *dismount;
    cg_battle_output *output;
    int (*recalculate)(void *context, int character);
    void *context;
} cg_battle_riding_cleanup_context;

int cg_battle_entry_riding_cleanup(const cg_battle_riding_cleanup_context *context);

typedef struct {
    const cg_battle_entry_context *entry;
    const cg_battle_skill_context *skills;
    const cg_character_pet_mount_context *mount;
    cg_battle_output *output;
} cg_battle_riding_mount_context;

/* 2dc350 player branch; native failed attempts can remove the rear slot. */
int cg_battle_entry_mount(int position, const cg_battle_riding_mount_context *context);

typedef struct {
    int battle;
    int side;
    int leader;
    int paired;
    char label[80];
} cg_battle_duel_menu_entry;

typedef struct {
    cg_battle_duel_menu_entry entries[7];
    size_t count;
    int found_player;
} cg_battle_duel_menu;

typedef struct {
    cg_character_pool *characters;
    const cg_map_objects *objects;
    const cg_battle_runtime *battles;
    size_t battle_count;
    const char *(*localized)(void *context, int message);
    void *context;
} cg_battle_duel_menu_context;

int cg_battle_entry_duel_menu_scan(const cg_battle_duel_menu_context *context, cg_battle_duel_menu *result);
int cg_battle_entry_watch_candidates(int number, const cg_battle_duel_menu_context *context,
                                         cg_battle_duel_menu *result);

#endif
