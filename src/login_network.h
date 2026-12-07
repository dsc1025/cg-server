#ifndef CG_LOGIN_NETWORK_H
#define CG_LOGIN_NETWORK_H

#include <time.h>
#include "login_service.h"
#include "protocol_stream.h"
#include "protocol_compression.h"
#include "world_service.h"
#include "character_pool.h"
#include "character_items.h"
#include "item_pool.h"
#include "npc_warp.h"
#include "effect_file.h"
#include "login_upstream.h"
#include "debugger_data.h"
#include "morph_table.h"
#include "guild_runtime.h"
#include "game_data.h"

typedef struct {
    const cg_morph_table *morphs;
    /* Returns success after updating calculated state and head effects. */
    int (*recalculate)(void *context, cg_character_runtime *character);
    void *context;
} cg_login_character_action_context;

typedef struct {
    int32_t server_number;
    const cg_character_addressbook_entry *members;
    size_t count;
} cg_login_guild_chat;

typedef struct {
    const cg_character_chat_context *distribution;
    cg_item_template_random random;
    void *random_context;
    const cg_localized_messages *messages;

    /* Returns 1 found, 0 no guild, -1 failed; members remain borrowed for this request. */
    int (*guild)(void *context, const cg_character_runtime *sender, cg_login_guild_chat *out);
    void *context;
} cg_login_chat_context;

typedef struct {
    int (*forward)(void *context, const char *sender, int32_t sender_registration,
                    const char *destination, int32_t destination_registration, const char *payload,
                    int32_t flags, int32_t sender_server, int32_t destination_server);
    void (*audit)(void *context, const cg_character_runtime *sender, const char *event, const char *payload);
    void (*received)(void *context, const cg_character_runtime *recipient,
                        const char *sender, int32_t sender_registration, const char *payload);
    void *context;
} cg_login_mail_context;

typedef struct cg_login_entry_context cg_login_entry_context;
typedef struct cg_login_growth_context cg_login_growth_context;
typedef struct cg_login_riding_context cg_login_riding_context;
typedef struct cg_login_inventory_action_context cg_login_inventory_action_context;
typedef struct cg_login_pet_action_context cg_login_pet_action_context;
typedef struct cg_login_walk_action_context cg_login_walk_action_context;
typedef struct cg_login_bank_pet_context cg_login_bank_pet_context;
typedef struct cg_login_bank_window_binding cg_login_bank_window_binding;
typedef struct cg_login_trade_context cg_login_trade_context;
typedef struct cg_login_stall_browse_context cg_login_stall_browse_context;
typedef struct cg_login_stall_purchase_context cg_login_stall_purchase_context;

typedef struct {
    int (*configure)(void *context, const cg_character_runtime *character,
                        uint32_t current_time, cg_character_logout_context *out);
    int (*cleanup)(void *context, const cg_character_runtime *character, uint32_t current_time);
    void *context;
} cg_login_logout_binding;

typedef struct {
    /* Output slots borrow the canonical item references for this request. */
    int (*configure)(void *context, cg_character_runtime *character, uint32_t current_time,
                        cg_item_pool **items, cg_item_equipment_owner owners[6],
                        cg_item_pet_equipment_context *movement);
    void *context;
    /* Used with the character pool's slot binding when configure is NULL. */
    cg_item_pet_equipment_context movement;
} cg_login_pet_equipment_binding;

typedef struct {
    long offset;
    uint32_t if_false;
    uint32_t if_else;
    unsigned if_depth;
    int response_matches;
} cg_login_event_subroutine;

typedef struct {
    int socket_fd;
    char ip[16];
    cg_login_session session;
    cg_protocol_stream input;
    cg_protocol_stream output;
    cg_protocol_stream wire_output;
    cg_protocol_client_wire client_wire;
    char motions[4096];
    size_t motion_size;
    char removals[4096];
    size_t removal_size;
    int compression_state;
    int32_t work_c19c;
    unsigned errors;
    uint32_t last_receive;
    uint32_t fc_start;
    uint32_t fc_deadline;
    uint32_t fc_count;
    int32_t walk_time[2];
    int32_t walk_x;
    int32_t walk_y;
    int32_t walk_floor;
    int32_t walk_distance;
    int32_t walk_fast_count;
    int32_t walk_fast_percent;
    int32_t walk_fast_distance;
    cg_character_bundle *loaded_character;
    cg_character_bundle *disconnect_bundle;
    int disconnect_cleanup_done;
    int disconnect_created_guild;
    int disconnect_guild_id;
    int disconnect_leader_sequence;
    const cg_character_bundle *house_saved_bundle;
    cg_map_object house_saved_objects[25];
    size_t house_saved_count;
    int house_saved_floor;
    const cg_npc_record *event_definition;
    const cg_npc_record *shop_quote_definition;
    int shop_quote_object;
    int shop_window_sequence;
    const cg_npc_record *house_offer_definition;
    int house_offer_object;
    long event_offset;
    struct {
        long offset;
        uint32_t if_false;
        uint32_t if_else;
        unsigned if_depth;
        cg_login_event_subroutine subroutines[2];
        size_t subroutine_count;
    } event_window_history[32];
    size_t event_window_count;
    cg_login_event_subroutine event_subroutines[2];
    size_t event_subroutine_count;
    int event_item_slot;
    int event_item_number;
    int32_t event_item_id;
    int32_t event_item_created;
    char event_item_filename[32];
    int event_previous_label;
    int event_next_label;
    int event_selection_labels[8];
    uint8_t event_local_counts[32];
    int32_t event_local_count32;
    int32_t album_value;
    uint32_t event_local_flags[9];
    uint32_t event_if_false;
    uint32_t event_if_else;
    unsigned event_if_depth;
    int event_object;
    int event_button;
    /* Borrowed from the character runtime; retain until detached. */
    const cg_character_login_state *world_character;
    cg_character_pool *character_pool;
    int character_number;
    uint64_t addressbook_registered;
    int unlock_pending;
    int32_t unlock_registration;
    int32_t unlock_lock_time;
    int32_t selected_lock_time;
    int close_after_output;
    int32_t battle_fast_count;
} cg_login_connection;

typedef struct {
    cg_login_connection *connections;
    size_t count;
    size_t buffer_capacity;
    /* Borrowed dictionary; retain until the network is freed. */
    const cg_protocol_compression *compression;
    uint32_t next_serial;
    int32_t current_time;
    int32_t current_microseconds;
    int accept_more;
    const char *extra_ip;
    cg_login_queue *queue;
    int error_limit;
    int saac_read_count;
    int32_t fctime;
    uint32_t fccount;
    int32_t fcwait;
    int unfair_user_down;
    int32_t game_time_offset;
    const char *checksys_log_path;
    int no_compress;
    int macro_user_down;
    int32_t macro_tq_values[2];
    _Atomic int32_t rescue_percent;
    char (*gm_accounts)[sizeof(((cg_login_session *)0)->cdkey)];
    size_t gm_account_count;
    const char *tech_area_path;
    const char *stored_tech_area_path;
    size_t tech_area_reserve;
    cg_tech_area_table *tech_areas;
    const char *messages_path;
    cg_message_file *gm_messages;
    const char *bad_messages_path;
    cg_message_file **bad_messages;
    const char *suit_path;
    const char *head_cover_path;
    const cg_head_cover_table **selection_head_covers;
    cg_game_data *gm_game_data;
    const char *experience_path;
    const char *enemy_experience_path;
    const char *party_experience_path;
    const char *enemy_ai_path;
    cg_enemy_ai_table *enemy_ai;
    const char *rss_path;
    cg_rss_table *rss;
    const char *gene_box_rate_path;
    cg_gene_box_rate_table **gene_box_rates;
    const cg_item_catalog *gm_item_catalog;
    cg_debugger_table *gm_debuggers;
    const cg_guild_monster_favorite_table *gm_guild_monster_favorites;
    int64_t fame_get_limit;
    int anitcheatingflg;
    int highspeedblock;
    int32_t highspeedmovenum;
    int (*disable_account)(void *context, const char *cdkey);
    void *disable_account_context;
    const cg_localized_messages *macro_messages;
    int use_channel;
    int newcomer_channel[500];
    int profession_channels[5][200];
    cg_login_emit upstream_emit;
    void *upstream_context;
    int upstream_slot;
    cg_login_upstream *upstream;
    char upstream_name[257];
    char upstream_password[257];
    int upstream_number;
    uint64_t addressbook_registration_sequence;
    const char *(*addressbook_guild_name)(void *context, const cg_character_addressbook_entry *entry, int single);
    void *addressbook_context;
    int (*guild_parameters_updated)(void *context, cg_character_runtime *character, uint32_t mask);
    void *guild_parameters_context;
    int (*guild_metadata_updated)(void *context, cg_character_runtime *character, int field, const char *text);
    int (*guild_presence_updated)(void *context, cg_character_runtime *character, int online);
    const char *guild_leader_title_message;
    const char *guild_member_removed_message;
    const char *guild_dissolved_message;
    const char *guild_dissolution_message;
    const char *guild_leader_leave_message;
    const char *guild_low_members_message;
    const char *guild_leader_remove_message;
    const char *guild_permission_message;
    const char *guild_invite_invalid_message;
    const char *guild_invite_cancelled_message;
    const char *guild_full_message;
    const char *guild_inviter_party_message;
    const char *guild_target_party_message;
    const char *guild_invite_none_message;
    const char *guild_invite_list_message;
    const char *guild_invite_sent_message;
    const char *guild_invite_existing_message;
    void (*upstream_login)(void *context, const char *status, const char *message);
    void *upstream_login_context;
    void (*upstream_database_reply)(void *context, const char *command, const char *status);
    void *upstream_database_context;
    /* Decoded fields are borrowed for the duration of this callback. */
    void (*upstream_entry_string)(void *context, const char *status, const char *value,
                                    const char *table, const char *key);
    void *upstream_entry_context;
    void (*upstream_rank)(void *context, const char *status, int32_t value,
                            const char *text, int32_t first, int32_t second);
    void (*upstream_count)(void *context, const char *status, const char *first,
                            const char *second, int32_t value, int32_t start, int32_t count);
    /* Return nonzero when the native message branch requires MessageAck. */
    int (*upstream_message)(void *context, const char *first, int32_t first_number,
                                const char *second, int32_t second_number, const char *text,
                                int32_t third_number, int32_t fourth_number);
    void *upstream_result_context;
    const cg_login_mail_context *mail;
    cg_guild_registry *guilds;
    cg_guild_review *guild_reviews;
    cg_guild_review *review_cursor;
    cg_guild_review *review_waiting;
    time_t review_sent;
    int review_session_ready;
    int review_through_operation;
    int guild_limit;
    const char *guild_default_leader_title;
    const char *guild_default_member_title;
    void (*selection_ready)(void *context, int slot, const cg_login_job *job);
    void *selection_context;
    int (*entry_context)(void *context, int slot, const cg_login_job *job,
                            cg_login_entry_context *out);
    void *entry_context_data;
    const cg_world_map_service *world;
    const cg_world_map_service *npc_base_world;
    cg_world_map_service npc_world;
    cg_character_pool *npc_world_pool;
    cg_character_pool **npc_event_pools;
    size_t npc_event_pool_count;
    const cg_character_skill_execution_context *skill_execution;
    const cg_login_riding_context *riding;
    const cg_login_growth_context *growth;
    const cg_login_character_action_context *character_actions;
    const cg_character_item_watch_context *item_watch;
    const cg_character_gold_watch_context *gold_watch;
    const cg_character_pet_watch_expiry_context *pet_watch_expiry;
    const cg_login_inventory_action_context *inventory_actions;
    const cg_login_pet_action_context *pet_actions;
    const cg_login_pet_equipment_binding *pet_equipment;
    const cg_login_walk_action_context *walk_actions;
    const cg_login_bank_window_binding *bank_windows;
    const cg_character_item_target_context *target_actions;
    const cg_character_item_activation_context *item_activation;
    const cg_character_stall_start_context *stall_start;
    const cg_login_stall_browse_context *stall_browse;
    const cg_login_stall_purchase_context *stall_purchase;
    const cg_character_pet_mail_send_context *pet_mail;
    const cg_character_pet_mail_tick_context *pet_mail_tick;
    int pet_log_enabled;
    int64_t pet_log_last_scan;
    cg_character_pool *pet_mail_pool;
    int profile_request_mode;
    /* Native mailcharge, the third profile-options field. */
    int32_t profile_search_cost;
    cg_profile_table *profile_categories;
    cg_profile_table *about_categories;
    int (*profile_guild_member)(void *context, const cg_character_runtime *owner, int index,
                                cg_character_addressbook_entry *out);
    const char *(*profile_guild_name)(void *context, const cg_character_runtime *character);
    void *profile_context;
    const cg_effect_table *map_effects;
    const cg_skill_table *target_skills;
    const char *trade_empty_message;
    const char *trade_busy_message;
    const char *trade_cancel_message;
    const char *trade_success_message;
    const cg_login_trade_context *trade_actions;
    const cg_character_item_use_context *item_use;
    const char *pet_name_locked_message;
    int guild_monster_time_active;
    int morph_mode;
    /* Borrowed configuration; the factory returns an instantiated template 9200 value. */
    const cg_character_creation_options *creation_options;
    int (*create_water_crystal)(void *context, uint32_t current_time, cg_character_item *out);
    void *creation_context;
    /* Produces an independently owned complete bundle from current runtime state. */
    int (*prepare_logout)(void *context, const cg_character_runtime *character,
                            uint32_t current_time, cg_character_bundle **out);
    void *logout_context;
    const cg_login_logout_binding *logout_binding;
    const cg_character_login_gate_context *login_gate;
    const cg_login_chat_context *chat;
    const cg_message_file *npc_messages;
    const cg_character_box_loot_context *npc_box_loot;
    const cg_item_recipes *npc_recipes;
    const cg_job_ancestry_table *npc_job_ancestry;
    const cg_harbor_table *npc_harbors;
    const cg_ship_table *npc_ships;
    int (*close_gm_dungeon)(void *context, int config, int sequence);
    int dungeon_expire_sequences[256];
    size_t dungeon_expire_count;
    void *gm_dungeon_context;
    struct cg_dungeon_workers *dungeon_workers;
    cg_dungeon_runtime_entry *npc_dungeons;
    size_t npc_dungeon_count;
    int npc_mine_repeat_limit;
    const char *npc_event_directory;
    const cg_character_pet_source_context *npc_pet_generation;
    const cg_character_pet_creation_context *npc_pet_creation;
    const char *house_contract_directory;
    cg_map_registry *house_sign_maps;
    cg_character_pool *house_master_pool;
    uint32_t house_expiry_checked_at;
    int32_t house_contract_duration;
    const cg_house_rooms *house_rooms;
    uint64_t shop_stock_revision;
    int32_t npc_gold_limit; /* Carried gold cap for NPC sales. */
    int32_t bank_gold_limit;
    int (*watch_window)(void *context, int character, int sequence, int button, const char *selection);
    int (*nearby_watch)(void *context, int character);
    int (*companion_watch)(void *context, int character, int target_state, int battle);
    int (*duel_request)(void *context, int character);
    int (*watch_command)(void *context, int character, const char *command, int privileged);
    void *watch_window_context;
    int (*battle_command)(void *context, int slot, int character, const char *command);
    void *battle_command_context;
    const struct cg_battle_runtime_context *battle_runtime;
    const struct cg_battle_encounter_create_context *battle_encounter;
    int (*battle_withdraw)(void *context, int slot, int character);
    int (*battle_return)(void *context, int character);
    void *battle_return_context;
} cg_login_network;

typedef struct {
    int maximum_items;
    uint32_t current_time;
    const cg_item_limit_table *limits;
    int (*display)(void *context, const cg_character_login_state *character,
                    const cg_character_item *item, cg_character_item_view_context *out);
    void *context;
    int (*pet_type_flags)(void *context, int type);
    const cg_job_table *jobs;
    const cg_character_item_effects_context *effects;
} cg_login_inventory_context;

struct cg_login_character_status_context;

typedef struct {
    cg_login_network *network;
    const cg_login_inventory_context *inventory;
    const cg_localized_messages *messages;
    const cg_character_pet_mail_delivery_context *configuration;
    const struct cg_login_character_status_context *status;
    int success;
} cg_login_pet_mail_delivery_binding;

typedef struct {
    cg_login_network *network;
    const cg_map_tiles *tiles;
    const cg_character_pet_mail_send_context *configuration;
    int success;
} cg_login_pet_mail_departure_binding;

int cg_login_network_prepare_pet_mail_departure(cg_login_pet_mail_departure_binding *binding,
                                                cg_character_pet_mail_send_context *out);

int cg_login_network_prepare_pet_mail_delivery(cg_login_pet_mail_delivery_binding *binding,
                                                cg_character_pet_mail_delivery_context *out);

typedef struct {
    cg_login_network *network;
    const cg_login_inventory_context *inventory;
    const cg_localized_messages *messages;
    void (*audit)(void *context, const cg_character_runtime *character,
                    const cg_character_item *item, const char *message);
    void (*released)(void *context, cg_character_item *item);
    void *context;
    int success;
} cg_login_item_expiry_binding;

typedef struct {
    cg_login_network *network;
    const cg_localized_messages *messages;
    cg_character_item_watch_context configuration;
    int success;
} cg_login_item_watch_binding;

typedef struct {
    cg_login_network *network;
    cg_character_pet_watch_expiry_context configuration;
    const cg_character_pet_walk_step_context *walk;
    cg_character_pet_watch_reaction_context reaction;
    cg_character_pet_walk_step_context prepared_walk;
    int success;
} cg_login_pet_watch_binding;

typedef struct {
    cg_login_network *network;
    const cg_localized_messages *messages;
    int success;
    const cg_login_growth_context *growth;
    void (*recalculate)(void *context, const cg_character_item_target *target);
    void (*party_updated)(void *context, cg_character_runtime *character);
    void *context;
    const cg_login_inventory_context *inventory;
    cg_item_template_random random;
    void *random_context;
    int (*loyalty_allowed)(void *context, const cg_character_runtime *owner, const cg_character_runtime *pet);
    void (*audit)(void *context, const cg_character_runtime *owner, const cg_character_item *item, const char *message);
    void (*released)(void *context, cg_character_item *item);
} cg_login_item_use_binding;

void cg_login_network_item_use_rejected(void *context, cg_character_runtime *owner,
                                        const cg_character_item_target *target, cg_character_item_use_rejection reason);
void cg_login_network_item_use_messages(void *context, cg_character_runtime *owner,
                                        const cg_character_item_target *target,
                                        const cg_character_item_field_values *effects, const int32_t actual[7]);
void cg_login_network_item_use_applied(void *context, cg_character_runtime *owner,
                                        const cg_character_item_target *target,
                                        const cg_character_item_field_values *effects, const int32_t actual[7]);
int cg_login_network_bind_item_use(cg_login_item_use_binding *binding, cg_character_item_use_context *out,
                                    cg_character_item_consumption_context *consumption);

int cg_login_network_prepare_item_expiry(cg_login_item_expiry_binding *binding,
                                        cg_character_item_expiry_context *out);
int cg_login_network_prepare_item_watch(cg_login_item_watch_binding *binding,
                                        cg_character_item_watch_context *out);
int cg_login_network_prepare_pet_watch(cg_login_pet_watch_binding *binding,
                                        cg_character_pet_watch_expiry_context *out);

typedef struct cg_login_character_status_context {
    const cg_experience_table *experience;
    int use_custom_experience;
    int maximum_level;
    int mode;
} cg_login_character_status_context;

struct cg_login_stall_browse_context {
    const cg_login_inventory_context *inventory;
    const cg_login_character_status_context *status;
    const cg_tech_table *techs;
};

typedef struct {
    int32_t carried_limit;
    int32_t bank_limit;
    int status_mode;
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void *context;
} cg_login_bank_gold_context;

int cg_login_network_bank_gold(cg_login_network *network, int slot, int32_t object,
                                int deposit, int32_t amount, const cg_login_bank_gold_context *context);

typedef struct {
    const cg_character_bank_item_context *movement;
    const cg_login_inventory_context *inventory;
    int status_mode;
    int (*extended_image)(void *context, int type, int *image);
    void *image_context;
} cg_login_bank_item_context;

int cg_login_network_send_bank_items(cg_login_network *network, int slot, int32_t object,
                                    const int *slots, size_t count,
                                    int (*extended_image)(void *context, int type, int *image),
                                    void *image_context);
int cg_login_network_send_bank_pets(cg_login_network *network, int slot, int32_t object,
                                    const int *slots, size_t count, const cg_tech_table *techs);
int cg_login_network_move_bank_item(cg_login_network *network, int slot, int32_t object,
                                    int source_bank, int source, int destination_bank, int destination,
                                    int32_t quantity, const cg_login_bank_item_context *context);
int cg_login_network_bank_item_request(cg_login_network *network, int slot, int32_t object,
                                        int source, int destination, int32_t quantity, uint32_t current_time,
                                        const cg_login_bank_item_context *context);
typedef struct {
    const cg_login_bank_gold_context *gold;
    const cg_login_bank_item_context *items;
    const cg_login_bank_pet_context *pets;
    const cg_character_bank_batch_context *batch;
} cg_login_bank_window_context;

int cg_login_network_bank_batch_request(cg_login_network *network, int slot, int32_t object,
                                        const char *text, uint32_t current_time,
                                        const cg_login_bank_window_context *context);
int cg_login_network_send_bank_page(cg_login_network *network, int slot, int32_t object,
                                    const cg_login_bank_window_context *context);
int cg_login_network_open_bank(cg_login_network *network, int slot,
                                const cg_character_runtime *talker, const cg_login_bank_window_context *context);

struct cg_login_bank_window_binding {
    const cg_login_bank_window_context *window;
    int (*is_bank_npc)(void *context, const cg_character_runtime *character);
    void *context;
};

int cg_login_network_bank_pet_request(cg_login_network *network, int slot, int32_t object,
                                        int source, int destination, uint32_t current_time,
                                        const cg_login_bank_pet_context *context);
int cg_login_network_bank_window(cg_login_network *network, int slot,
                                    const cg_character_runtime *talker, int32_t sequence, int32_t buttons,
                                    const char *text, uint32_t current_time,
                                    const cg_login_bank_window_context *context);

struct cg_login_riding_context {
    const cg_character_riding_skill_context *skill;
    const cg_login_character_status_context *status;
    const cg_character_pet_loyalty_context *loyalty;
    const cg_skill_exp_table *skill_experience;
    const cg_character_skill_view_context *skills;
    const cg_character_skill_display_context *skill_display;
    int32_t maximum_fever_hours;
    const char *rejection_messages[4];
};

struct cg_login_growth_context {
    const cg_login_character_status_context *status;
    const cg_character_login_calculation_context *calculation;
    const cg_character_pet_loyalty_context *loyalty;
    void (*pet_audit)(void *context, const cg_character_runtime *owner,
                        const cg_character_pet_slot *pet, const char *message);
    void *audit_context;
};

typedef struct {
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_tech_table *techs;
    const cg_message_file *messages;
    const cg_character_skill_option_context *options;
} cg_login_pet_skill_context;

struct cg_login_stall_purchase_context {
    const cg_character_stall_item_purchase_context *items;
    const cg_character_stall_pet_purchase_context *pets;
    const cg_item_template_table *templates;
    const cg_login_pet_skill_context *pet_skills;
};

struct cg_login_trade_context {
    const cg_login_inventory_context *inventory;
    const cg_tech_table *techs;
    const char *pet_level_message;
    const cg_character_trade_commit_context *commit;
    const cg_login_character_status_context *status;
    const char *failure_message;
    const cg_login_pet_skill_context *pet_skills;
};

struct cg_login_bank_pet_context {
    const cg_character_bank_pet_context *movement;
    const cg_login_character_status_context *status;
    const cg_login_pet_skill_context *skills;
    const cg_login_inventory_context *inventory;
};

typedef struct {
    const cg_login_character_status_context *status;
    const cg_character_skill_view_context *skills;
    const cg_character_skill_display_context *skill_display;
    const cg_skill_exp_table *skill_experience;
    const cg_title_names *titles;
    const cg_login_inventory_context *inventory;
    const cg_encounter_file *encounters;
    const cg_login_pet_skill_context *pet_skills;
} cg_login_entry_state_context;

struct cg_login_walk_action_context {
    /* Commands are borrowed for this call; receive performs native queueing and execution. */
    int (*receive)(void *context, cg_character_pool *pool, int number,
                    int32_t x, int32_t y, const char *commands, int projected);
    void *context;
    const cg_character_walk_queue_context *queue;
};

struct cg_login_pet_action_context {
    const cg_login_character_status_context *status;
    const cg_login_pet_skill_context *skills;
    const cg_login_inventory_context *inventory;
    const cg_character_pet_state_context *states;
    const cg_character_pet_drop_context *drop;
    void (*verify_position)(void *context, cg_character_runtime *character, int32_t x, int32_t y);
    void *position_context;
    const cg_character_pet_dismount_context *dismount;
    const cg_character_pickup_search_context *pickup;
    const cg_character_pickup_context *pickup_actions;
    const cg_localized_messages *messages;
    const cg_character_item_drop_context *item_drop;
    const cg_character_gold_drop_context *gold_drop;
};

typedef struct {
    int32_t ilz_value;
    /* NULL uses the connection peer address. */
    const char *lsz_text;
    int32_t tq_values[2];
    uint32_t current_time;
    const char *rankdown_message;
    const cg_effect_table *effects;
    /* Resume, different server, replaced dungeon, invalid saved location. */
    const char *position_messages[4];
    const cg_character_login_daily_context *daily;
    const cg_localized_messages *messages;
} cg_login_entry_tail_context;

typedef struct {
    int skill_limit;
    int tech_limit;
    int maximum_items;
    const cg_skill_exp_table *skill_experience;
    const cg_tech_table *techs;
    const cg_character_login_calculation_context *calculation;
    const cg_character_pet_loyalty_context *loyalty;
    const cg_character_login_position_context *position;
    const cg_head_cover_table *head_covers;
    const cg_head_gear_table *head_gear;
    int head_mode;
    int blocked;
    uint32_t (*random)(void *context);
    void *random_context;
    int beta_server;
    const cg_debugger_table *debuggers;
    int bank_pages;
    const cg_character_item_factory *item_factory;
} cg_login_selection_context;

struct cg_login_inventory_action_context {
    const cg_login_selection_context *selection;
    const cg_login_entry_state_context *state;
    const cg_character_inventory_move_context *movement;
    const cg_title_rules *title_rules;
    int extra_pages;
};

struct cg_login_entry_context {
    cg_character_pool *pool;
    const cg_login_selection_context *selection;
    const cg_login_entry_state_context *state;
    const cg_login_entry_tail_context *tail;
    int32_t time;
    int32_t server;
    int32_t server_value;
    int32_t runtime_value;
    uint32_t current_time;
    int (*expired_item_message)(void *context, const cg_character_item *item,
                                char *output, size_t capacity);
    void *expired_item_context;
    const cg_title_rules *title_rules;
};

int cg_login_network_init(cg_login_network *network, size_t count,
                            size_t buffer_capacity, cg_login_queue *queue);
void cg_login_network_free(cg_login_network *network);
void cg_login_network_load_gm_accounts(cg_login_network *network);
int cg_login_network_attach(cg_login_network *network, int socket_fd, const char *ip);
void cg_login_network_detach(cg_login_network *network, size_t slot);
int cg_login_network_bind_entry(cg_login_network *network,
                                int (*configure)(void *context, int slot, const cg_login_job *job,
                                                    cg_login_entry_context *out), void *context);
/* Binding and its referenced configuration remain caller-owned. */
int cg_login_network_bind_logout(cg_login_network *network, const cg_login_logout_binding *binding);
int cg_login_network_logout_battle(cg_login_network *network, int slot);
int cg_login_network_battle_resource(cg_login_network *network, int slot, int category, uint32_t resource);
int cg_login_network_logout_dismount(cg_login_network *network, int slot);
int cg_login_network_emit(void *context, int slot, const char *data, size_t length);
/* Returns 0 when the record cannot be queued; overflow does not flush or change existing records. */
int cg_login_network_queue_motion(cg_login_network *network, int slot, const char *record, size_t length);
int cg_login_network_flush_motions(cg_login_network *network, int slot);
int cg_login_network_queue_removal(cg_login_network *network, int slot, int32_t number);
int cg_login_network_flush_removals(cg_login_network *network, int slot);
int cg_login_network_queue_departed(cg_login_network *network, int slot, int x_step, int y_step);
int cg_login_network_send_entered_objects(cg_login_network *network, int slot, int x_step, int y_step);
int cg_login_network_send_item_targets(cg_login_network *network, int slot, int mode, int tech_type);
int cg_login_network_send_trade_targets(cg_login_network *network, int slot);
int cg_login_network_request_trade(cg_login_network *network, int slot, int index);
int cg_login_network_cancel_trade(cg_login_network *network, int slot);
int cg_login_network_confirm_trade(cg_login_network *network, int slot, int32_t command);
int cg_login_network_trade_offer(cg_login_network *network, int slot,
                                    const char *items, const char *pets, int32_t gold);
int cg_login_network_send_item_target(cg_login_network *network, int slot, int index, int mode);
void cg_login_network_character_entered(void *context, cg_character_runtime *character,
                                        const cg_character_walk_origin *origin);
void cg_login_network_character_departed(void *context, cg_character_runtime *character,
                                        const cg_character_walk_origin *origin);
int cg_login_network_broadcast_walk(cg_login_network *network, int slot, int32_t speed);
int cg_login_network_character_parameter(cg_login_network *network, cg_character_pool *pool,
                                            int number, int event, int include_self, int32_t value);
int cg_login_network_character_action_event(cg_login_network *network, cg_character_pool *pool,
                                               int number, int event, int include_self);
int cg_login_network_character_refresh(cg_login_network *network, cg_character_pool *pool, int number);
int cg_login_network_character_warp(cg_login_network *network, cg_character_pool *pool, int number,
                                       const int32_t destination[4]);
int cg_login_network_battle_return_map(cg_login_network *network, cg_character_pool *pool, int number);
int cg_login_network_level_updated(cg_login_network *network, cg_character_pool *pool, int number);
int cg_login_network_broadcast_action(cg_login_network *network, int slot, int event, int include_self);
int cg_login_network_broadcast_parameters(cg_login_network *network, int slot, int event,
                                            int include_self, const int32_t values[3]);
void cg_login_network_character_action(void *context, cg_character_runtime *character, int event, int include_self);
void cg_login_network_character_walk(void *context, cg_character_runtime *character, int32_t speed);
/* Walk interaction callbacks; bind context to the network after NPC pool setup. */
int cg_login_network_npc_talk_ready(void *context, int number);
void cg_login_network_npc_talk(void *context, int number, cg_character_runtime *owner);
typedef struct {
    cg_login_network *network;
    cg_character_pool *pool;
    cg_character_walk_context base;
    cg_character_walk_context walk;
} cg_login_npc_walk_binding;

/* Copies optional callbacks; the binding and borrowed callback state must outlive walk users. */
int cg_login_network_bind_npc_walk(cg_login_npc_walk_binding *binding, cg_login_network *network,
                                     cg_character_pool *pool, const cg_game_data *data,
                                     const cg_character_walk_context *configuration);
void cg_login_network_pet_action(void *context, cg_character_pet_slot *pet, int event);
void cg_login_network_pet_walk(void *context, cg_character_pet_slot *pet, int32_t speed);
void cg_login_network_pet_entered(void *context, cg_character_pet_slot *pet,
                                    const cg_character_walk_origin *origin);
void cg_login_network_pet_departed(void *context, cg_character_pet_slot *pet,
                                    const cg_character_walk_origin *origin);
void cg_login_network_character_injury(void *context, cg_character_runtime *character);
void cg_login_network_character_party(void *context, cg_character_runtime *character);
int cg_login_network_pet_mail_effect(cg_login_network *network, cg_character_pool *pool,
                                        const cg_character_pet_slot *pet, int group, int floor,
                                        int x, int y, int direction, int arriving, int route);
void cg_login_network_pet_mail_arrived(void *context, const cg_character_pet_slot *pet);
void cg_login_network_pet_mail_removed(void *context, const cg_map_object *object);
int cg_login_network_ground_item_created(cg_login_network *network, cg_character_pool *pool,
                                            const cg_map_object *object);
int cg_login_network_prepare_pet_mail_move(cg_login_network *network, cg_character_pet_mail_move_context *out);
void cg_login_network_pet_mail_history(void *context, cg_character_runtime *recipient, int sender_index,
                                        const cg_character_pet_mail_message *message,
                                        const cg_character_pet_slot *pet, int item_image);
int cg_login_network_send_pet_mail_history(cg_login_network *network, int slot, int32_t serial,
                                            int sender_index, const cg_character_pet_mail_message *message,
                                            const cg_character_pet_slot *pet, int item_image);
int cg_login_network_stamp_item(cg_login_network *network, int slot, int32_t serial, int target, int tool);
int cg_login_network_send_profile_detail(cg_login_network *network, int slot, int32_t serial, int mode, int target);
int cg_login_network_send_profile_categories(cg_login_network *network, int slot, int32_t serial, uint32_t flags);
int cg_login_network_update_profile(cg_login_network *network, int slot, int32_t serial,
                                        const int32_t fields[3], const char *const texts[4]);
int cg_login_network_set_profile_visibility(cg_login_network *network, int slot, int32_t serial, int32_t value);
int cg_login_network_remove_profile_contact(cg_login_network *network, int slot, int32_t serial,
                                                int recipient, const char *name);
int cg_login_network_send_profile_mail(cg_login_network *network, int slot, int32_t serial,
                                        int recipient, const char *name, const char *text, int32_t flags);
int cg_login_network_exchange_addressbook(cg_login_network *network, int slot, int32_t serial, int target);
int cg_login_network_send_addressbook_entry(cg_login_network *network, int slot, int32_t serial,
                                            int position, int32_t update);
int cg_login_network_initialize_addressbook(cg_login_network *network, int slot, int32_t serial);
int cg_login_network_send_addressbook(cg_login_network *network, int slot, int32_t serial);
int cg_login_network_send_guild(cg_login_network *network, int slot, int32_t serial);
int cg_login_network_remove_addressbook(cg_login_network *network, int slot, int32_t serial, int position);
int cg_login_network_send_pet_mail(cg_login_network *network, int slot, int32_t serial,
                                    uint32_t recipient, int pet_slot, int attachment_slot,
                                    const char *text, uint32_t flags);
int cg_login_network_buy_stall(cg_login_network *network, int slot, int32_t serial, int position);
int cg_login_network_browse_stall(cg_login_network *network, int slot, int32_t serial, int object);
int cg_login_network_start_stall(cg_login_network *network, int slot, int32_t serial,
                                    const char *name, const char *description, const char *prices);
int cg_login_network_end_stall(cg_login_network *network, int slot, int32_t serial);
int cg_login_network_join_party(cg_login_network *network, int slot, int32_t serial, int target);
int cg_login_network_leave_party(cg_login_network *network, int slot, int32_t serial, int notify);
int cg_login_network_item_handler_registered(void *context, const char *handler);
int cg_login_network_invoke_item_handler(void *context, cg_character_runtime *owner,
                                            int target, int slot, const char *handler, int mode);
void cg_login_network_reject_item(void *context, cg_character_runtime *owner,
                                    cg_character_item_activation_rejection reason);
typedef struct {
    cg_login_network *network;
    cg_character_pool *pool;
    int success;
} cg_login_party_leave_binding;

int cg_login_network_bind_party_leave(cg_login_network *network, cg_character_pool *pool,
                                         cg_login_party_leave_binding *binding,
                                         cg_character_party_leave_context *configuration);
int cg_login_network_character_leave_party(cg_login_network *network, cg_character_pool *pool,
                                             int number, int notify);
int cg_login_network_send_party_member(cg_login_network *network, int slot, int32_t serial, int member_slot);
int cg_login_network_send_party_roster(cg_login_network *network, cg_character_pool *pool, int number);
int cg_login_network_dismount(void *context, cg_character_runtime *character);
void cg_login_network_character_dismount(void *context, cg_character_runtime *character);
int cg_login_network_riding_extra_cost(void *context, cg_character_runtime *character);
void cg_login_network_display_pet_injury(void *context, cg_character_runtime *character, int pet_slot);
int cg_login_network_character_connection(void *context, const cg_character_runtime *character, int *type, int *phase);
void cg_login_network_character_area(void *context, cg_character_runtime *character);
void cg_login_network_character_cell(void *context, cg_character_runtime *character);
void cg_login_network_character_position(void *context, cg_character_runtime *character);
void cg_login_network_character_projected(void *context, cg_character_runtime *character,
                                            unsigned group, int floor, int x, int y, int target_x, int target_y);
void cg_login_network_character_step_projected(void *context, cg_character_runtime *character,
                                                const cg_character_walk_origin *origin);
int cg_login_network_step(cg_login_network *network);
/* Stop accepting clients first and keep workers running. Returns 1 drained, 0 pending, -1 on error. */
int cg_login_network_drain(cg_login_network *network);
int cg_login_network_accept(cg_login_network *network, int listener, int no_delay);
int cg_login_network_upstream_receive(cg_login_network *network, int slot, char *packet);
int cg_login_network_bind_upstream(cg_login_network *network, int slot,
                                    const char *name, const char *password, int number);
int cg_login_network_connect_upstream(cg_login_network *network, const char *host, uint16_t port,
                                        const char *name, const char *password, int number);
int cg_login_network_start_upstream(cg_login_network *network, const char *host, uint16_t port,
                                        const char *name, const char *password, int number);
/* Options, factory and their referenced tables remain caller-owned. */
int cg_login_network_bind_creation(cg_login_network *network,
                                    const cg_character_creation_options *options,
                                    const cg_character_item_factory *factory);
/* The NPC definition and messages must outlive the network binding. */
/* The network and NPCs borrow game data. On failure, spawned counts new NPCs already registered. */
/* Individual spawn failures are skipped; spawned counts successful new entities only. */
int cg_login_network_spawn_game_npcs(cg_login_network *network, cg_character_pool *pool,
                                     const cg_game_data *data, size_t *spawned);
int cg_login_network_step_npc_generation(cg_login_network *network, cg_character_pool *pool,
                                           const cg_game_data *data, size_t *cursor, size_t *spawned);
int cg_login_network_spawn_npc(cg_login_network *network, cg_character_pool *pool,
                                const cg_npc_record *definition, const cg_message_file *messages);
int cg_login_network_execute_warp(cg_login_network *network, int slot, const cg_npc_warp_config *config);
/* Trigger 1 is contact, 2 is dialogue; contact callers validate the target cell. */
int cg_login_network_encounter_npc(cg_login_network *network, int slot,
                                    const cg_character_runtime *npc, int trigger);
int cg_login_network_clone_dungeon_npc(cg_login_network *network, cg_character_pool *pool,
                                        const cg_game_data *data, int template_number, int number,
                                        const cg_map_file *map, int x, int y, int direction);
int cg_login_network_release_dungeon_npcs(cg_login_network *network, cg_character_pool *pool,
                                            cg_npc_table *table, const cg_map_file *map);
int cg_login_network_spawn_dungeon_boss(cg_login_network *network, cg_character_pool *pool,
                                         const cg_game_data *data, const cg_dungeon_config *config,
                                         const cg_map_file *map, int direction,
                                         const int32_t destination[4], int32_t template_floor,
                                         const int32_t template_position[2]);
int cg_login_network_spawn_dungeon_pilot(cg_login_network *network, cg_character_pool *pool,
                                          const cg_game_data *data, const cg_dungeon_config *config,
                                          const cg_map_file *map, int x, int y,
                                          cg_dungeon_mt_random *random, int *condition_item);
typedef struct {
    cg_login_network *network;
    cg_character_pool *pool;
    const cg_game_data *data;
    const cg_dungeon_workspace *workspace;
    const cg_dungeon_special_floors *specials;
    cg_dungeon_generation_hooks base_hooks;
    void *base_user;
    cg_dungeon_generation_hooks hooks;
    cg_dungeon_fixed_npc_hooks fixed_hooks;
    cg_dungeon_template_npc_hooks template_hooks;
    int condition_item;
} cg_login_dungeon_npc_context;

/* NULL base position/ready hooks use map-cell walkability and native floor NPC creation. */
int cg_login_network_bind_dungeon_npcs(cg_login_dungeon_npc_context *binding,
                                         cg_login_network *network, cg_character_pool *pool,
                                         const cg_game_data *data, cg_dungeon_generation_job *job);
int cg_login_network_create_fixed_npc(void *context, cg_dungeon_fixed_floor_kind kind,
                                        const cg_dungeon_config *config, const cg_map_file *map);
void cg_login_network_destroy_fixed_npcs(void *context, const cg_map_file *map);
int cg_login_network_cleanup_dungeon_npcs(void *context, const cg_dungeon_runtime_entry *entry);
int cg_login_network_warn_dungeon(cg_login_dungeon_npc_context *binding,
                                     const cg_dungeon_runtime_entry *entry);
/* Does not remove pets or ground objects; failure may follow earlier player moves. */
int cg_login_network_evacuate_dungeon_players(cg_login_dungeon_npc_context *binding,
                                                const cg_dungeon_runtime_entry *entry);
/* Removes unowned ground items and accounts for live boxes before runtime release. */
int cg_login_network_cleanup_dungeon_items(cg_login_dungeon_npc_context *binding,
                                             const cg_dungeon_runtime_entry *entry,
                                             cg_item_box_runtime *boxes);
int cg_login_network_cleanup_dungeon_pets(cg_login_dungeon_npc_context *binding,
                                            const cg_dungeon_runtime_entry *entry);
int cg_login_network_spawn_dungeon_warps(cg_login_dungeon_npc_context *binding, int number, int sequence);
int cg_login_network_bind_character(cg_login_network *network, int slot, int32_t serial,
                                    cg_character_pool *pool, int number);
int cg_login_network_prepare_selection(cg_login_network *network, int slot, int32_t serial,
                                        cg_character_pool *pool,
                                        const cg_login_selection_context *context,
                                        uint32_t current_time);
int cg_login_network_enter_selected(cg_login_network *network, int slot, int32_t serial,
                                        const cg_login_entry_context *context, uint32_t current_time);
/* Call after runtime initialization and placement, before the remaining entry sync. */
int cg_login_network_begin_entry(cg_login_network *network, int slot, int32_t serial,
                                    int32_t time, int32_t server, int32_t server_value,
                                    int32_t runtime_value, uint32_t current_time);
/* Core state packets after begin_entry; other entry notifications remain caller-owned. */
int cg_login_network_send_entry_state(cg_login_network *network, int slot, int32_t serial,
                                        const cg_login_entry_state_context *context);
int cg_login_network_send_entry_tail(cg_login_network *network, int slot, int32_t serial,
                                        const cg_login_entry_tail_context *context);
int cg_login_network_send_objects(cg_login_network *network, int slot, int32_t serial);
int cg_login_network_send_status(cg_login_network *network, int slot, int32_t serial,
                                    int32_t status_mask, int32_t detail_mask,
                                    const cg_login_character_status_context *context);
int cg_login_network_send_item_use_status(cg_login_network *network, int slot,
                                            const cg_login_character_status_context *context);
int cg_login_network_send_status_mask(cg_login_network *network, int slot, int32_t mask,
                                            const cg_login_character_status_context *context);
int cg_login_network_send_detail_mask(cg_login_network *network, int slot, int32_t mask);
int cg_login_network_send_job(cg_login_network *network, int slot, int32_t serial,
                                const cg_job_table *jobs);
int cg_login_network_send_titles(cg_login_network *network, int slot, int32_t serial,
                                    const cg_title_names *names);
int cg_login_network_send_entry_flags(cg_login_network *network, int slot, int32_t serial);
int cg_login_network_send_map_effects(cg_login_network *network, int slot, int32_t serial, uint32_t current_time);
int cg_login_network_send_warp_state(cg_login_network *network, int slot, int32_t serial,
                                        const cg_encounter_file *encounters);
int cg_login_network_send_area(cg_login_network *network, int slot, int32_t serial,
                                const cg_encounter_file *encounters);
int cg_login_network_send_pet_points(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, uint32_t flags);
int cg_login_network_send_pet_status(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, int32_t mask,
                                        const cg_experience_table *experience,
                                        int use_custom, int maximum_level);
int cg_login_network_send_pet_details(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, int32_t mask);
/* Returns 1 synchronized, 0 rejected, -1 created but notification failed; pet_slot records creation. */
int cg_login_network_create_pet(cg_login_network *network, int slot, int32_t serial,
                                    const cg_character_pet_source *source,
                                    const cg_character_pet_creation_context *creation,
                                    const cg_character_stat_tables *stats,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits, int *pet_slot);
int cg_login_network_send_pet_skills(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, const cg_login_pet_skill_context *context);
/* The display callback receives a pet state (kind 3) for pet equipment. */
int cg_login_network_send_pet_inventory(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, int item_slot,
                                        const cg_login_inventory_context *context);
int cg_login_network_send_skill_summary(cg_login_network *network, int slot, int32_t serial,
                                        const cg_skill_table *skills, const cg_job_table *jobs,
                                        const cg_skill_exp_table *experience);
int cg_login_network_send_work_result(cg_login_network *network, int slot, int32_t serial,
                                        int32_t success, int32_t type, const char *details);
int cg_login_network_send_skills(cg_login_network *network, int slot, int32_t serial,
                                    const cg_character_skill_view_context *view,
                                    const cg_character_skill_display_context *display);
int cg_login_network_send_skill(cg_login_network *network, int slot, int32_t serial, int skill_slot,
                                    const cg_character_skill_view_context *view,
                                    const cg_character_skill_display_context *display);
int cg_login_network_send_inventory(cg_login_network *network, int slot, int32_t serial,
                                    const int *slots, size_t count,
                                    const cg_login_inventory_context *context);
int cg_login_network_submit_checkpoint(cg_login_network *network, int slot, int32_t serial);
/* Success transfers the complete bundle, including independently owned rows, to the queue. */
int cg_login_network_submit_save(cg_login_network *network, int slot, int32_t serial,
                                cg_character_bundle *prepared);
/* Success transfers an independently owned, fully initialized new character to the queue. */
int cg_login_network_submit_create(cg_login_network *network, int slot, int32_t serial,
                                    cg_character_bundle *prepared);

#endif
