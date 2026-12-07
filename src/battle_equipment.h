#ifndef CG_BATTLE_EQUIPMENT_H
#define CG_BATTLE_EQUIPMENT_H

#include "character_items.h"
#include "enemy_ai.h"
#include "character_pool.h"
#include "battle_output.h"
#include "battle_enemy.h"
#include "battle_capture.h"

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    const cg_character_item_activation_context *activation;
    int (*registered)(void *context, const char *handler);
    void *context;
    cg_battle_enemy_store *enemies;
    const cg_battle_capture_context *capture;
    const cg_battle_capture_execution_context *capture_execution;
    cg_battle_capture_execution_result *capture_result;
    const cg_character_item_consumption_context *projectile_consumption;
    int32_t projectile_time;
    int (*projectile)(void *context, int character, int target, int slot, int item, int tech);
    void *projectile_context;
    int (*magic_attack)(void *context, int character, int target, int slot, int item);
    void *magic_attack_context;
    int (*guild_charge)(void *context, int character, int slot, int item);
    void *guild_charge_context;
    int (*recovery)(void *context, int character, int slot);
    void *recovery_context;
    int magic_attack_audits_use;
} cg_battle_item_command_context;

int cg_battle_equipment_use_item(int position, const cg_battle_item_command_context *context);
int cg_battle_equipment_modifier_rate(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                        int number, int32_t base, int32_t *rate);
/* Action 75, after the 1..20 draw and rider redirection; item numbers are raw slots. */
int cg_battle_equipment_sabotage_slot(const int items[8], int draw, int *slot);
typedef struct {
    int character;
    int slot;
    int item;
} cg_battle_sabotage_selection;

int cg_battle_equipment_sabotage_select(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                          int number, int draw, cg_battle_sabotage_selection *result);

typedef struct {
    int slot;
    int item;
    int32_t quantity;
} cg_battle_escape_item_result;

int cg_battle_equipment_escape_item(cg_character_pool *characters, int number, int maximum_items,
                                    cg_battle_escape_item_result *result);

typedef struct {
    cg_character_pool *characters;
    int maximum_items;
    int (*used)(void *context, int character, const cg_character_item *item);
    int (*updated)(void *context, int character, int slot);
    void (*released)(void *context, cg_character_item *item);
    void *context;
} cg_battle_escape_item_context;

int cg_battle_equipment_use_escape_item(int number, const cg_battle_escape_item_context *context,
                                        cg_battle_escape_item_result *result);

int cg_battle_equipment_unequip_plan(const int *slots, int count, int maximum_items, int page,
                                    int main_shield, int off_shield, int *source, int *destination);
/* Native e0b10 / 08d190: 1 weapon, 2 shield, 0 other, -1 missing extended lookup. */
int cg_battle_equipment_hand_kind(const cg_character_item *item,
                                    const cg_character_inventory_move_context *context);
int cg_battle_equipment_equip_plan(const int *slots, int count, int maximum_items, int page, int selection,
                                    cg_item_pool *items, const cg_character_inventory_move_context *context,
                                    int *source, int *destination);

typedef struct {
    cg_character_pool *characters;
    int maximum_items;
    const cg_character_inventory_move_context *movement;
    const cg_character_login_calculation_context *calculation;
    const cg_character_pet_loyalty_context *loyalty;
    cg_battle_output *output;
    int (*message)(void *context, int battle, int character);
    int (*updated)(void *context, int character, int slot);
    void *context;
} cg_battle_equipment_change_context;

typedef struct {
    cg_character_inventory_move_result movement;
    int source;
    int destination;
    int changed;
    int emit;
    int notify_slot;
} cg_battle_equipment_change_result;

int cg_battle_equipment_change_inventory(int number, int selection,
                                        const cg_battle_equipment_change_context *context,
                                        cg_battle_equipment_change_result *result);
int cg_battle_equipment_change_output(cg_character_pool *characters, int number, int position,
                                        cg_battle_output *output);
int cg_battle_equipment_change_execute(int number, int battle, int position, int selection,
                                        const cg_battle_equipment_change_context *context,
                                        cg_battle_equipment_change_result *result);

typedef struct {
    int32_t light_chance;
    int32_t light_change;
    int32_t normal_chance;
    int32_t normal_change;
    int32_t hard_chance;
    int32_t hard_percent;
    int32_t super_chance;
    int32_t super_percent;
    cg_enemy_ai_random random;
    void *context;
} cg_battle_equipment_wear_context;

typedef struct {
    cg_enemy_ai_random random;
    int (*extended_enabled)(void *context, int type);
    void *context;
} cg_battle_equipment_attack_count_context;

/* cafd0 slots 2 then 3. NULL means an empty slot; enabled extended types use
   fields 14/15 too. The second qualifying slot replaces the first draw.
   Returns 1 read, 0 invalid/interrupted; count is clamped to 1..40. */
int cg_battle_equipment_attack_count(const cg_character_item *const equipment[2],
                                    const cg_battle_equipment_attack_count_context *context, int *count);

typedef struct {
    int slot;
    int item;
    int reason;
    int32_t previous;
    int32_t current;
} cg_battle_equipment_wear_result;

typedef struct {
    int mode;
    const int32_t *floors;
    size_t count;
} cg_battle_equipment_floor_context;

typedef struct {
    int character;
    size_t count;
    cg_battle_equipment_wear_result items[8];
} cg_battle_equipment_wear_scan;

typedef struct {
    cg_character_pool *characters;
    const cg_localized_messages *messages;
    cg_battle_output *output;
    const char *first_item_format;
    const char *separator;
    const char *suffix;
} cg_battle_equipment_wear_output_context;

typedef struct {
    cg_character_pool *characters;
    int maximum_items;
    int32_t current_time;
    const cg_localized_messages *messages;
    cg_battle_output *output;
    const cg_character_item_consumption_context *consumption;
    cg_battle_enemy_store *enemies;
    cg_item_pool *items;
} cg_battle_equipment_protection_context;

typedef struct {
    int character;
    int broken_count;
    uint32_t flags;
} cg_battle_equipment_restore_result;

typedef struct {
    cg_character_pool *characters;
    int (*category)(void *context, int type);
    uint32_t (*type_mask)(void *context, int type);
    void *context;
    cg_battle_enemy_store *enemies;
    cg_item_pool *items;
} cg_battle_equipment_flag_context;

int cg_battle_equipment_skill_8_allowed(int number, const cg_battle_equipment_flag_context *context);

typedef struct {
    const cg_battle_equipment_flag_context *equipment;
    const cg_battle_ai_context *weapons;
    const cg_character_login_calculation_context *calculation;
    const cg_ride_pet_table *rides;
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_tech_table *techs;
} cg_battle_command_skill_context;

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_ai_context *weapons;
    cg_battle_enemy_store *enemies;
    int head_mode;
    const cg_head_gear_table *head_gear;
    cg_battle_output *output;
} cg_battle_scene_context;

int cg_battle_equipment_scene(uint32_t flags, const cg_battle_scene_context *context);

int cg_battle_equipment_command_skill_masks(int number, const cg_battle_effects *player_effects,
                                              const cg_battle_effects *pet_effects, int inventory_space,
                                              int player_force, int pet_force,
                                              const cg_battle_command_skill_context *context,
                                              uint32_t *player_mask, uint32_t *pet_mask);
/* c8990 base availability used by cc370, before command-turn restrictions. */
int cg_battle_equipment_join_skill_mask(int number, const cg_battle_command_skill_context *context,
                                           uint32_t *mask);

typedef struct {
    const cg_battle_command_skill_context *skills;
    cg_battle_runtime *battle;
    int (*pet_details)(void *context, int character, int slot);
    void *context;
} cg_battle_command_player_context;

int cg_battle_equipment_command_player(int side, int slot, const cg_battle_effects *player_effects,
                                         const cg_battle_effects *pet_effects, int inventory_space,
                                         const cg_battle_command_player_context *context, cg_battle_output *output);
int cg_battle_equipment_command_inventory_space(cg_character_pool *characters, int number, int maximum_items);
int cg_battle_equipment_surprise(const cg_battle_runtime *battle, const cg_battle_character_access *characters,
                                    int independent_rates, cg_enemy_ai_random random, void *context);

typedef struct cg_battle_initialization_context {
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    const struct cg_battle_position_context *position;
    int messages_enabled;
    int (*locked)(void *context, int character);
    void *message_context;
    int independent_rates;
    cg_enemy_ai_random random;
    void *random_context;
} cg_battle_initialization_context;

int cg_battle_equipment_initialize(const cg_battle_initialization_context *context);

typedef struct cg_battle_command_cycle_context {
    const cg_battle_scene_context *scene;
    const cg_battle_command_player_context *player;
    const cg_battle_command_finish_context *finish;
    cg_battle_runtime *battles;
    size_t battle_count;
    int maximum_items;
    /* work_820 query: 1 present, 0 no entry, negative failure. */
    int (*effects)(void *context, int character, cg_battle_effects *effects);
    void *effects_context;
    int (*request)(void *context, int character, const char *text);
    int (*scene_packet)(void *context, int character, const char *text);
    int (*watcher)(void *context, int battle, const char *scene);
    void *context;
    void (*timeout_notice)(void *context, int battle);
    void (*timed_out)(void *context, int character);
} cg_battle_command_cycle_context;

int cg_battle_equipment_command_cycle(int32_t now, const cg_battle_command_cycle_context *context);

int cg_battle_equipment_attack_count_read(int number, const cg_battle_equipment_flag_context *equipment,
                                            const cg_battle_equipment_attack_count_context *context, int *count);

typedef struct {
    uint32_t flags;
    int broken_slots[5];
    size_t broken_count;
} cg_battle_equipment_flag_result;

typedef struct {
    const cg_battle_skill_context *skills;
    void (*released)(void *context, cg_character_item *item);
    int (*updated)(void *context, int number, int slot);
    int (*recalculate)(void *context, int number);
    int (*player_primary)(void *context, int number, int index);
    int (*player_secondary)(void *context, int number, int index);
    int (*pet_changed)(void *context, int owner, int slot, uint32_t flags);
    int (*pet_status)(void *context, int owner, int slot);
    void *context;
    cg_battle_enemy_store *enemies;
    cg_item_pool *items;
} cg_battle_equipment_removal_context;

typedef struct {
    const cg_battle_equipment_flag_context *types;
    const cg_character_inventory_move_context *movement;
    const cg_battle_equipment_protection_context *protection;
    const cg_battle_equipment_removal_context *removal;
    int (*message)(void *context, int number, const cg_character_item *item);
    void *context;
} cg_battle_sabotage_context;

typedef struct {
    uint32_t flags;
    int amount;
    int appearance;
    int changed;
} cg_battle_sabotage_result;

typedef struct {
    cg_character_pool *characters;
    cg_battle_enemy_store *enemies;
    const cg_localized_messages *messages;
    cg_battle_output *output;
} cg_battle_sabotage_message_context;

int cg_battle_equipment_sabotage_message(void *context, int number, const cg_character_item *item);
int cg_battle_equipment_sabotage_apply(const cg_battle_sabotage_selection *selection, int succeeded,
                                        const cg_battle_sabotage_context *context,
                                        cg_battle_sabotage_result *result);

typedef struct {
    const cg_battle_roster *roster;
    const cg_battle_character_access *characters;
    int head_mode;
    const cg_head_gear_table *head_gear;
    cg_battle_output *output;
    cg_battle_enemy_store *enemies;
} cg_battle_equipment_snapshot_context;

typedef struct {
    const cg_battle_equipment_removal_context *removal;
    const cg_battle_equipment_flag_context *types;
    cg_battle_output *output;
    const char *actor_format;
    const char *item_format;
    const char *separator;
    const char *suffix;
    const cg_battle_equipment_snapshot_context *snapshot;
    cg_battle_output *appearance_output;
} cg_battle_equipment_break_context;

typedef struct {
    size_t count;
    size_t removed;
    int slots[8];
} cg_battle_equipment_break_result;

typedef struct {
    cg_character_pool *characters;
    const cg_battle_equipment_flag_context *types;
    cg_battle_output *output;
    const char *actor_format;
    const char *item_format;
    const char *separator;
    const char *suffix;
} cg_battle_equipment_threshold_context;

typedef struct {
    cg_battle_enemy_store *enemies;
    const cg_battle_equipment_floor_context *floors;
    const cg_battle_equipment_threshold_context *half;
    const cg_battle_equipment_threshold_context *low;
    const cg_battle_equipment_break_context *broken;
} cg_battle_equipment_aftermath_context;

typedef struct {
    int character;
    int half;
    int weapon;
    int armor;
    cg_battle_equipment_break_result selected;
    cg_battle_equipment_break_result all;
} cg_battle_equipment_aftermath_actor;

typedef struct {
    size_t count;
    cg_battle_equipment_aftermath_actor actors[2];
} cg_battle_equipment_aftermath_result;

/* Native 0x1400c49e0: 1 exempt, 0 wears, -1 invalid configuration. */
int cg_battle_equipment_floor_exempt(int32_t floor, const cg_battle_equipment_floor_context *context);
/* 2d9730 successful action-2600 durability phase; excludes Lua callbacks.
   Returns modified-slot count or -1 invalid actor. */
int cg_battle_equipment_erode_all(cg_character_pool *characters, int number, uint32_t eligible);
/* Native startup rates; preserves the random callback and its state. */
int cg_battle_equipment_wear_defaults(cg_battle_equipment_wear_context *context);
/* One-item state phase of 0x1402908b0, without ItemDurabilityChangedEvent Lua.
   reason is native 0 ordinary, 1 SUPER, 2 HARD. Returns 1 processed, 0 skipped,
   -1 invalid. Messages, item updates and recalculation follow the equipment scan. */
int cg_battle_equipment_configure_wear(int chances, const int32_t values[4], cg_battle_equipment_wear_context *out);
int cg_battle_equipment_wear_item(cg_character_inventory_entry *item,
                                    const cg_battle_equipment_wear_context *context, int *reason);
/* 0x1402908b0 slot scan, on canonical item bindings when present. Message and
   audit processing use the ordered receipts; riding/map selection belongs to 2911a0. */
int cg_battle_equipment_wear_character(cg_character_pool *characters, int number,
                                        const cg_battle_equipment_wear_context *context,
                                        cg_battle_equipment_wear_result results[8], size_t *count);
/* Native 0x1402911a0 selection and state updates, preserving pet-before-rider order.
   Returns 1 scanned, 0 exempt/non-player, -1 invalid; scan receipts retain partial changes. */
int cg_battle_equipment_wear_hit(cg_character_pool *characters, int number,
                                    const cg_battle_equipment_wear_context *wear,
                                    const cg_battle_equipment_floor_context *floors,
                                    cg_battle_equipment_wear_scan scans[2], size_t *count);
/* Each actor's hints precede the next actor's durability changes. */
int cg_battle_equipment_wear_hit_output(cg_character_pool *characters, int number,
                                        const cg_battle_equipment_wear_context *wear,
                                        const cg_battle_equipment_floor_context *floors,
                                        const cg_battle_equipment_wear_output_context *hints,
                                        cg_battle_equipment_wear_scan scans[2], size_t *count);
/* 2908b0 SUPER hints from an unchanged set of equipment slots. Returns the number
   of SUPER items, or -1 invalid; full output buffers retain native fragment dropping. */
int cg_battle_equipment_wear_output(const cg_battle_equipment_wear_scan *scan,
                                        const cg_battle_equipment_wear_output_context *context);
/* Native 0x1400e8df0: consume the first matching backpack protection item.
   The caller restores equipment durability after 1; returns 0 absent, -1 invalid. */
int cg_battle_equipment_protect(int number, const cg_character_item *equipment,
                                const cg_battle_equipment_protection_context *context);
void cg_battle_equipment_snapshot_durability(cg_character_pool *characters, int number, int slots);
/* 2d3cc0 broken-equipment prefix, after its two-character map gate. A mounted
   pet redirects to its rider. Later durability thresholds add to result.flags. */
int cg_battle_equipment_restore(int number, const cg_battle_equipment_protection_context *context,
                                cg_battle_equipment_restore_result *result);
/* Remaining 2d3cc0 threshold/break classification, after restore. broken_slots
   preserves native ItemBreak audit order, including repeated slots. */
int cg_battle_equipment_flags(const cg_battle_equipment_restore_result *restored,
                                const cg_battle_equipment_flag_context *context,
                                cg_battle_equipment_flag_result *result);
/* 078860 image refresh for player/pet/enemy; no client notification. */
int cg_battle_equipment_refresh_image(int number, const cg_battle_equipment_flag_context *context);
/* 2d3cc0 player/pet state phase. Floors are resolved before rider redirection.
   Returns 1 processed, 0 both exempt, -1 invalid; later failure retains restoration. */
int cg_battle_equipment_restore_hit(int number, int32_t attacker_floor, int32_t defender_floor,
                                    const cg_battle_equipment_floor_context *floors,
                                    const cg_battle_equipment_protection_context *protection,
                                    const cg_battle_equipment_flag_context *flags,
                                    cg_battle_equipment_restore_result *restored,
                                    cg_battle_equipment_flag_result *result);
/* Resolves native map fields for the gate, including an off-map pet's owner.
   The defender is a player/pet; the attacker may also be an enemy. */
int cg_battle_equipment_restore_actors(int attacker, int defender, cg_battle_enemy_store *enemies,
                                        const cg_battle_equipment_floor_context *floors,
                                        const cg_battle_equipment_protection_context *protection,
                                        const cg_battle_equipment_flag_context *flags,
                                        cg_battle_equipment_restore_result *restored,
                                        cg_battle_equipment_flag_result *result);
/* State phase of 0x1400ebe30 on a selected broken slot: 1 detached/released,
   0 retained with previous durability cleared, -1 invalid. Item notification,
   stat recalculation and player/pet refresh follow each detached item. */
int cg_battle_equipment_remove_broken(cg_character_pool *characters, int number, int slot,
                                        void (*released)(void *context, cg_character_item *item), void *context);
/* 0x1400ebe30 with per-item update/recalculation and owner refresh. Primary and
   secondary are native 30b860 and 30b7d0, in that order. Returns as the state phase;
   notification failure returns -1 after retaining the completed state changes. */
int cg_battle_equipment_finish_broken(int number, int slot,
                                        const cg_battle_equipment_removal_context *context);
/* 2d4ef0 final CBC after equipment changes. Returns 1 processed (including buffer
   drop), 0 dead, -1 invalid. Uses mount HP/MP but the actor's own head effects. */
int cg_battle_equipment_snapshot(int number, const cg_battle_equipment_snapshot_context *context);
/* e15b0/e2840 soul-loss CBC: caller applies the native attacker/victim gate.
   This encoder does not skip a victim already carrying the death flag. */
int cg_battle_equipment_death_snapshot(int number, const cg_battle_equipment_snapshot_context *context);
/* 2d73f0's frame/mount/effects fragment in the main battle stream. This fragment
   follows selected-item CBC even when the actor's death flag is set. */
int cg_battle_equipment_appearance(int number, const cg_battle_equipment_snapshot_context *context,
                                    cg_battle_output *output);
/* 2d4ef0 scan/hints/deletion and final CBC, in slot order. Returns 1 scanned, -1 error;
   result retains completed slots and earlier output/state changes on failure. */
int cg_battle_equipment_break_scan(int number, const cg_battle_equipment_break_context *context,
                                    cg_battle_equipment_break_result *result);
/* 2d73f0 selected phase: non-shield 2/3, then type-55 5/6, sharing hints/CBC,
   then appearance_output. The full-slot scan follows separately. */
int cg_battle_equipment_selected_break_scan(int number, const cg_battle_equipment_break_context *context,
                                            cg_battle_equipment_break_result *result);
/* Native 2d5be0 / 2d6850 hints, before break scanning. Suffix selects the matching
   configured message. Returns qualifying item count, -1 invalid; no state changes. */
int cg_battle_equipment_half_hint(int number, const cg_battle_equipment_threshold_context *context);
int cg_battle_equipment_armor_hint(int number, const cg_battle_equipment_threshold_context *context);
/* 2d73f0's separate ten-percent hint for non-shield slots 2 and 3. */
int cg_battle_equipment_weapon_hint(int number, const cg_battle_equipment_threshold_context *context);
/* Player/pet 2d73f0, after hit-result output. A ridden pet receives half/armor/
   full-break processing before its rider's complete sequence. Returns 1 processed,
   0 map exempt, -1 invalid; receipts retain partial output and state changes. */
int cg_battle_equipment_aftermath(int attacker, int defender,
                                    const cg_battle_equipment_aftermath_context *context,
                                    cg_battle_equipment_aftermath_result *result);
/* c34e0 equipment prefix, before pet-to-rider redirection. Reports slots whose
   current durability is below the saved previous value, including disabled items.
   Returns notification count, -1 invalid/interrupted; no equipment state changes. */
int cg_battle_equipment_exit_updates(cg_character_pool *characters, int number,
                                        int (*updated)(void *context, int number, int slot), void *context);

#endif
