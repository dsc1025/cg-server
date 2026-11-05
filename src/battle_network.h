#ifndef CG_BATTLE_NETWORK_H
#define CG_BATTLE_NETWORK_H

#include "battle_settlement.h"
#include "battle_exit.h"
#include "login_network.h"
#include "battle_physical.h"
#include "battle_dispatch.h"
#include "battle_submit.h"

struct cg_battle_network_command_input_context;

typedef struct {
    cg_login_network *network;
    cg_character_pool *characters;
    cg_battle_enemy_store *enemies;
    cg_battle_runtime *battles;
    size_t battle_count;
    const cg_localized_messages *messages;
    int messages_enabled;
    const cg_login_character_status_context *status;
    const cg_login_inventory_context *inventory;
    const cg_character_skill_view_context *skill_view;
    const cg_character_skill_display_context *skill_display;
    const cg_character_login_calculation_context *calculation;
    const cg_character_pet_loyalty_context *loyalty;
    const cg_character_pet_mount_context *mount;
    const cg_character_pet_dismount_context *dismount;
    int32_t maximum_fever_hours;
    const cg_battle_equipment_snapshot_context *death_snapshot;
    const cg_battle_equipment_flag_context *appearance_types;
    const char *counter_miss;
    const char *counter_normal;
    const char *counter_critical;
    const char *counter_guard;
    const char *combination_start;
    const char *combination_normal;
    const char *combination_critical;
    cg_battle_output *experience_chat;
    int (*duel_persist)(void *context, cg_character_runtime *character);
    void *duel_context;
    const char *escape_experience_format;
    void (*capture_audit)(void *context, const cg_character_runtime *owner, const cg_character_pet_slot *pet);
    void *capture_context;
    const cg_login_pet_skill_context *capture_pet_skills;
    void (*item_deleted)(void *context, const cg_character_runtime *owner, int32_t item_id);
    void *item_deleted_context;
    const char *skill_experience_locked_message;
    const char *experience_gained_message;
    const char *level_up_message;
    const char *passive_experience_format;
    const char *encounter_busy_message;
    const cg_title_names *titles;
    const cg_title_rules *title_rules;
    const struct cg_battle_network_command_input_context *command_input;
    const char *timeout_battle_message;
    const char *timeout_character_message;
    const char *encounter_item_inactive_message;
} cg_battle_network_context;

typedef struct {
    const cg_battle_submit_context *submit;
    const cg_battle_submit_attack_context *attack;
    const cg_battle_withdraw_context *withdraw;
    const cg_battle_submit_skill_input_context *skills;
    const cg_battle_join_context *join;
} cg_battle_network_command_input;

typedef struct cg_battle_network_command_input_context {
    cg_battle_network_context *network;
    int (*configure)(void *context, int battle, cg_battle_network_command_input *out);
    void *context;
} cg_battle_network_command_input_context;

/* Decoded Rg callback; automatic commands exclude Lua AutoBattleCommandEvent. */
int cg_battle_network_receive_command(void *context, int slot, int character, const char *command);
int cg_battle_network_receive_withdraw(void *context, int slot, int character);
int cg_battle_network_leave_party(void *context, int character);
int cg_battle_network_bind_command_input(cg_battle_network_command_input_context *context);
int cg_battle_network_bind_runtime(cg_battle_network_command_input_context *context,
                                    const cg_battle_runtime_context *runtime);
int cg_battle_network_bind_walk_encounter(cg_battle_network_context *context,
                                           const cg_battle_encounter_create_context *creation);
int cg_battle_network_work_result(void *context, int character, int32_t success, int32_t type, const char *details);
void cg_battle_network_disable_account(void *context, int character);
int cg_battle_network_bind_submit(cg_battle_network_context *context, cg_battle_submit_context *submit);
int cg_battle_network_return_fever(void *context, int character);
int cg_battle_network_return_titles(void *context, int character);
/* Bind return callbacks; re-entry uses command_input.configure's join context. */
int cg_battle_network_bind_return(cg_battle_network_context *context, cg_battle_return_context *returning);

/* 0x140073760 / 0x140042330. Callback context is cg_battle_network_context. */
int cg_battle_network_text(void *context, int character, const char *message);
int cg_battle_network_turn_result(void *context, int character, const char *text);
int cg_battle_network_scene(void *context, int character, const char *text);
/* 0416f0 / dAgg; 1 queued or disconnected, 0 invalid/queue failure. */
int cg_battle_network_mode(void *context, int character, int category, uint32_t resource);
int cg_battle_network_entered(void *context, int character, int battle);
int cg_battle_network_clear_effect(void *context, int character);
int cg_battle_network_connected(void *context, int character);
int cg_battle_network_entry_flush(void *context, int character);
int cg_battle_network_bind_encounter_items(cg_battle_network_context *context, cg_battle_entry_context *entry);
int cg_battle_network_bind_party_entry(cg_battle_network_context *context,
                                          cg_battle_party_entry_context *party);
typedef struct {
    cg_battle_network_context *network;
    const cg_battle_entry_context *entry;
    const cg_battle_command_skill_context *skills;
} cg_battle_network_join_context;

int cg_battle_network_bind_join(cg_battle_network_context *context,
                                    cg_battle_network_join_context *storage,
                                    const cg_battle_command_skill_context *skills,
                                    cg_battle_join_context *join);
int cg_battle_network_finish_speed(void *context, int battle);
int cg_battle_network_bind_finish(cg_battle_network_context *context, cg_battle_finish_context *finish);
int cg_battle_network_bind_settlement(cg_battle_network_context *context,
                                       cg_battle_settlement_context *settlement);
/* Upstream availability is checked when the score is delivered, after service startup. */
int cg_battle_network_bind_finish_actor(cg_battle_network_context *context,
                                           cg_battle_finish_actor_context *actor);
int cg_battle_network_appearance(void *context, int character);
int cg_battle_network_bind_encounter_success(cg_battle_network_context *context,
                                                cg_battle_encounter_success_context *success);
int cg_battle_network_bind_watch_success(cg_battle_network_context *context,
                                            cg_battle_encounter_success_context *success);
int cg_battle_network_bind_duel_success(cg_battle_network_context *context,
                                           cg_battle_encounter_success_context *success);
typedef struct {
    cg_battle_network_context *network;
    const cg_battle_duel_create_context *duel;
    const cg_battle_watch_create_context *watch;
    const char *prefix;
    const char *direct_failed_message;
    const char *no_eligible_message;
    const char *empty_message;
    const char *selection_failed_message;
} cg_battle_network_duel_request_context;

int cg_battle_network_duel_request(const cg_battle_network_duel_request_context *context,
                                      int character, int *battle_number);
int cg_battle_network_duel_select(const cg_battle_network_duel_request_context *context,
                                     int character, int button, const char *selection, int *battle_number);
typedef struct {
    cg_battle_network_context *network;
    cg_battle_duel_menu_context scan;
    size_t character_count;
    const char *prefix;
    const char *empty_message;
    const char *watch_failed_message;
} cg_battle_network_duel_menu_context;

int cg_battle_network_duel_menu(cg_battle_network_duel_menu_context *context, int character);
int cg_battle_network_duel_menu_toggle(cg_battle_network_duel_menu_context *context, int character);
int cg_battle_network_nearby_watch(cg_battle_network_duel_menu_context *context, int character,
                                      const cg_battle_watch_create_context *watch, int *battle_number);
int cg_battle_network_duel_menu_select(cg_battle_network_duel_menu_context *context, int character,
                                          int button, const char *selection,
                                          const cg_battle_watch_create_context *watch, int *battle_number);
typedef struct {
    cg_battle_network_duel_menu_context *menu;
    const cg_battle_watch_create_context *watch;
    int restricted;
    const cg_battle_network_duel_request_context *duel;
    const int32_t *allowed_floors;
    size_t floor_count;
} cg_battle_network_watch_window_context;

int cg_battle_network_bind_watch_window(cg_battle_network_watch_window_context *storage,
                                            cg_battle_network_duel_menu_context *menu,
                                            const cg_battle_watch_create_context *watch);
int cg_battle_network_refresh_duel_menus(void *context);
int cg_battle_network_bind_duel_menus(cg_battle_network_context *context,
                                         cg_battle_network_duel_menu_context *storage,
                                         cg_battle_duel_create_context *duel);
int cg_battle_network_watch_ready(void *context, int character, int observed);
int cg_battle_network_bind_watch_create(cg_battle_network_context *context,
                                           cg_battle_watch_create_context *watch);
int cg_battle_network_bind_encounter_start(cg_battle_network_context *context,
                                              cg_battle_encounter_start_context *start);
int cg_battle_network_encounter_chat(cg_battle_network_context *context, int leader, int32_t object,
                                        const char *name, const char *text, int32_t color, int32_t mode);
typedef struct {
    cg_battle_network_context *network;
    const cg_battle_level_average_context *levels;
} cg_battle_network_encounter_context;

int cg_battle_network_bind_level_averages(cg_battle_network_context *context,
                                             cg_battle_network_encounter_context *storage,
                                             cg_battle_level_average_context *levels);
int cg_battle_network_watcher_commands(cg_battle_network_context *context, int watcher, const char *scene);
int cg_battle_network_command_ready(void *context, int battle, uint32_t mask);
int cg_battle_network_bind_commands(cg_battle_network_context *context, cg_battle_command_cycle_context *cycle,
                                       cg_battle_command_player_context *player, cg_battle_command_finish_context *finish);
int cg_battle_network_bind_turn_result(cg_battle_network_context *context,
                                         cg_battle_dispatch_finalize_context *finalize);
int cg_battle_network_guard_message(void *context, int battle, int character, int position);
int cg_battle_network_bind_guard(cg_battle_network_context *context, cg_battle_dispatch_context *dispatch);
int cg_battle_network_bind_substitute(cg_battle_network_context *context,
                                          cg_battle_substitute_context *substitute);
typedef struct {
    cg_battle_network_context *network;
    const cg_battle_erosion_context *erosion;
} cg_battle_network_erosion_context;

int cg_battle_network_bind_erosion(cg_battle_network_context *context,
                                      cg_battle_network_erosion_context *storage,
                                      cg_battle_erosion_context *erosion);
int cg_battle_network_bind_mount(cg_battle_network_context *context,
                                     cg_battle_riding_mount_context *mount);
int cg_battle_network_bind_riding_cleanup(cg_battle_network_context *context,
                                              cg_battle_riding_cleanup_context *riding);
int cg_battle_network_bind_position(cg_battle_network_context *context, cg_battle_position_context *position);
int cg_battle_network_bind_initialization(cg_battle_network_context *context,
                                             cg_battle_initialization_context *initialization,
                                             cg_battle_position_context *position);
/* Exit callback encoders for 042810 / 041010. Context is cg_battle_network_context;
   returns 1 queued or disconnected, 0 invalid/queue failure. */
int cg_battle_network_exit_flags(void *context, int character, uint8_t flags);
int cg_battle_network_exit_position(void *context, int character, int32_t x, int32_t y, int32_t direction);
int cg_battle_network_player_primary(void *context, int character, uint32_t flags);
int cg_battle_network_player_secondary(void *context, int character, uint32_t flags);
int cg_battle_network_player_points(void *context, int character);
int cg_battle_network_map_updated(void *context, int character);
int cg_battle_network_level_updated(void *context, int character);
int cg_battle_network_bind_reward_grant(cg_battle_network_context *context,
                                            cg_battle_reward_grant_context *grant);
int cg_battle_network_reward_message(void *context, int character, int level_up, int32_t value);
int cg_battle_network_bind_reward_player(cg_battle_network_context *context,
                                             cg_battle_reward_player_context *player);
int cg_battle_network_pet_changed(void *context, int character, int slot, uint32_t flags);
int cg_battle_network_pet_status(void *context, int character, int slot);
int cg_battle_network_pet_points(void *context, int character, int slot);
int cg_battle_network_reward_result(void *context, int character, const char *text);
int cg_battle_network_bind_reward_tail(cg_battle_network_context *context,
                                           cg_battle_reward_tail_context *tail);
int cg_battle_network_pet_reward_message(void *context, int character, int slot, int level_up, int32_t value);
int cg_battle_network_bind_reward_pet(cg_battle_network_context *context,
                                          cg_battle_reward_pet_context *pet);
int cg_battle_network_equipment_slots(void *context, int character, const int *slots, size_t count);
int cg_battle_network_equipment_updated(void *context, int character, int slot);
int cg_battle_network_skill_updated(void *context, int character, int slot);
int cg_battle_network_skill_summary(void *context, int character, int slot, const cg_skill_exp_table *experience);
typedef struct {
    cg_battle_network_context *network;
    const cg_battle_skill_experience_context *experience;
    int (*extended_recipe)(void *context, cg_character_runtime *owner, int id);
    void *recipe_context;
} cg_battle_network_skill_experience_context;

int cg_battle_network_bind_skill_experience(cg_battle_network_context *context,
                                               cg_battle_network_skill_experience_context *storage,
                                               cg_battle_skill_experience_context *experience);
typedef struct {
    cg_battle_network_context *network;
    const cg_character_judge_execution_context *updates;
} cg_battle_network_riding_experience_context;

int cg_battle_network_bind_riding_experience(cg_battle_network_context *context,
                                               cg_battle_network_riding_experience_context *storage,
                                               cg_character_judge_execution_context *updates);
/* Binds action-64 item notification, retaining formats, chat and diagnostics.
   Existing callback context must be NULL or this network context. */
int cg_battle_network_bind_steal(cg_battle_network_context *context,
                                cg_battle_steal_notifications *notifications);
int cg_battle_network_bind_extort(cg_battle_network_context *context, cg_battle_extort_context *extort);
int cg_battle_network_support_blocked(void *context, int character, cg_battle_output *output);
int cg_battle_network_bind_support(cg_battle_network_context *context, cg_battle_support_context *support);
int cg_battle_network_bind_combination(cg_battle_network_context *context,
                                         cg_battle_combination_execution_context *combination);
int cg_battle_network_bind_random_sacrifice(cg_battle_network_context *context,
                                              cg_battle_random_sacrifice_context *sacrifice);
int cg_battle_network_cure_message(void *context, int battle, int caster, int target,
                                    const cg_battle_cure_result *result);
int cg_battle_network_bind_cure(cg_battle_network_context *context, cg_battle_cure_context *cure);
int cg_battle_network_reverse_message(void *context, int battle, int character, int enabled);
int cg_battle_network_bind_reverse(cg_battle_network_context *context, cg_battle_reverse_context *reverse);
int cg_battle_network_forced_death_message(void *context, int battle, int target, int32_t rate, int succeeded);
int cg_battle_network_bind_forced_death(cg_battle_network_context *context, cg_battle_forced_death_context *forced);
int cg_battle_network_percent_message(void *context, int battle, int character, int32_t amount);
int cg_battle_network_bind_percent(cg_battle_network_context *context, cg_battle_heal_execution_context *heal);
typedef struct {
    cg_battle_network_context *network;
    cg_battle_output *chat;
} cg_battle_network_revive_context;

int cg_battle_network_bind_revive(cg_battle_network_context *context,
                                    cg_battle_network_revive_context *storage, cg_battle_output *chat,
                                    cg_battle_revive_context *revive);
int cg_battle_network_bind_gold(cg_battle_network_context *context,
                                cg_battle_gold_hit_notifications *notifications);
int cg_battle_network_experience_hit(cg_battle_network_context *context, int battle,
                                    const cg_battle_experience_hit_result *result, cg_battle_output *chat);
int cg_battle_network_bind_experience(cg_battle_network_context *context,
                                    cg_battle_experience_execution_context *execution, cg_battle_output *chat);
/* Concrete player/carried-pet/enemy 282c20 adapters; update state without sending. */
int cg_battle_network_recalculate(void *context, int character);
int cg_battle_network_pet_recalculate(void *context, int character, int slot);
/* 076ea0 state/notification phase using network.current_time. */
int cg_battle_network_resume_fever(void *context, int character);
int cg_battle_network_fever_updated(void *context, int character, int active);
int cg_battle_network_check_fever(void *context, int character);
int cg_battle_network_bind_rewards(cg_battle_network_context *context, cg_battle_reward_context *rewards);
int cg_battle_network_reward_debug(void *context, int owner, int character, int32_t original, int32_t credited);
int cg_battle_network_bind_reward_credit(cg_battle_network_context *context,
                                             cg_battle_reward_credit_context *credit);
/* Refresh before a turn so time consumption uses the current native clock snapshot. */
int cg_battle_network_bind_action_fever(cg_battle_network_context *context, cg_battle_action_fever_context *fever);
int cg_battle_network_bind_action_treatment(cg_battle_network_context *context,
                                             cg_battle_action_treatment_context *treatment);
/* Prepare immediately before a new entry so the native clock snapshot is current. */
int cg_battle_network_bind_duel_entry(cg_battle_network_context *context, int battle_type,
                                        cg_battle_duel_entry_context *entry);
/* Binds concrete notification callbacks, retaining other exit phases.
   Existing callback context must be NULL or this network context. */
int cg_battle_network_bind_exit_notifications(cg_battle_network_context *context, cg_battle_exit_context *exit);
/* Bind ebe30 recalculation/status adapters to the same actor and item pools.
   Existing callback context must be NULL or this network context. */
int cg_battle_network_bind_equipment_removal(cg_battle_network_context *context,
                                                const cg_battle_skill_context *skills,
                                                cg_battle_equipment_removal_context *removal);
/* The snapshot configuration supplies the current battle roster/output and must
   remain valid through death handling. Soul output is independent of message enable. */
int cg_battle_network_bind_normal_death(cg_battle_network_context *context,
                                        cg_battle_normal_death_notifications *notifications);
/* ec650 preparation: refresh the stored image and notify the previous pet slot,
   including the native -1 empty-slot packet. */
int cg_battle_network_bind_magic_death(cg_battle_network_context *context,
                                        cg_battle_magic_death_notifications *notifications);
/* Bind dee20 success/resistance messages, retaining native/default seal handling.
   Existing callback context must be NULL or this network context. */
int cg_battle_network_bind_status_application(cg_battle_network_context *context,
                                                cg_battle_status_application_context *application);
/* Binds e5020 message preparation/broadcast; NULL formats use empty text.
   Existing callback context must be NULL or this network context. */
int cg_battle_network_bind_counter(cg_battle_network_context *context,
                                    cg_battle_physical_counter_execution_context *counter);
/* d50d0 messages 280/281/282 before death handling. Reflection reverses the
   displayed source/victim; outcome 4 has no broadcast in the native path. */
int cg_battle_network_physical_message(void *context, int battle, const cg_battle_physical_hit_result *hit);
int cg_battle_network_gold_message(void *context, int battle, const cg_battle_gold_execution_result *hit);
int cg_battle_network_bind_gold_hit(cg_battle_network_context *context, cg_battle_gold_finish_context *hit);
int cg_battle_network_bind_equipment_change(cg_battle_network_context *context,
                                            cg_battle_equipment_change_context *change);
int cg_battle_network_bind_escape_item(cg_battle_network_context *context,
                                        cg_battle_escape_item_context *item);
typedef struct {
    cg_battle_network_context *network;
    cg_battle_output *output;
} cg_battle_network_escape_context;

int cg_battle_network_bind_escape_decision(cg_battle_network_context *context,
                                            cg_battle_network_escape_context *storage,
                                            cg_battle_escape_decision_context *decision);
int cg_battle_network_bind_escape_execution(cg_battle_network_context *context,
                                            cg_battle_escape_execution_context *execution);
int cg_battle_network_bind_escape_experience(cg_battle_network_context *context,
                                            cg_battle_skill_experience_context *experience);
int cg_battle_network_bind_passive_experience(cg_battle_network_context *context,
                                             cg_battle_skill_experience_context *experience);
int cg_battle_network_bind_capture(cg_battle_network_context *context,
                                    cg_battle_capture_execution_context *capture);
int cg_battle_network_bind_dummy_items(cg_battle_network_context *context,
                                      cg_battle_dummy_context *dummy,
                                      cg_character_item_consumption_context *storage);
int cg_battle_network_bind_protection_items(cg_battle_network_context *context,
                                               cg_battle_equipment_protection_context *protection,
                                               cg_character_item_consumption_context *storage);
int cg_battle_network_bind_projectile_items(cg_battle_network_context *context,
                                            cg_battle_item_command_context *item,
                                            cg_character_item_consumption_context *storage);
int cg_battle_network_bind_capture_items(cg_battle_network_context *context,
                                        cg_battle_capture_context *capture,
                                        cg_character_item_consumption_context *storage);
int cg_battle_network_bind_physical_hit(cg_battle_network_context *context,
                                        cg_battle_physical_hit_execution_context *hit);
/* 0x140287130; disabled messages and an empty recipient set succeed. */
int cg_battle_network_broadcast(cg_battle_network_context *context, int battle, const char *message);
void cg_battle_network_timeout_notice(void *context, int battle);
/* The context and borrowed configuration must outlive the bound callbacks. */
int cg_battle_network_bind_messages(cg_battle_network_context *context, const char *fly_format,
                                        cg_battle_death_messages *messages);

#endif
