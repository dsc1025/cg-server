#ifndef CG_CHARACTER_POOL_H
#define CG_CHARACTER_POOL_H

#include "character_bundle.h"
#include "character_login_state.h"
#include "character_status.h"
#include "character_skills.h"
#include "character_items.h"
#include "item_pool.h"
#include "item_catalog.h"
#include "item_box_runtime.h"
#include "character_titles.h"
#include "character_area.h"
#include "character_pets.h"
#include "character_growth.h"
#include "map_objects.h"
#include "house_data.h"
#include "npc_data.h"
#include "npc_stand_enemy.h"
#include "npc_mine_master.h"
#include "npc_boss_box.h"
#include "npc_pilot.h"
#include "ride_pet.h"
#include "rebirth_data.h"
#include "tech_area.h"
#include "profile_data.h"

typedef struct {
    int32_t partner_fd;
    int32_t gold;
    int32_t items[20];
    int32_t pets[5];
    int32_t phase;
} cg_character_trade_state;

typedef struct {
    int active;
    int number;
    int map_object;
    const cg_npc_record *npc_definition;
    cg_npc_warp_config npc_warp;
    cg_npc_stand_enemy_options npc_stand_enemy;
    cg_npc_mine_master_config npc_mine_master;
    cg_npc_boss_box_config npc_boss_box;
    cg_npc_pilot_config npc_pilot;
    char npc_mine_name[32];
    char npc_mine_owner[32];
    uint32_t npc_timer_origin[2];
    int npc_timers_initialized;
    int npc_battle_respawning;
    int32_t npc_battle_respawn_time;
    int32_t npc_battle_respawn_image;
    int *shop_stock;
    int shop_stock_count;
    uint64_t shop_stock_revision;
    cg_house_contract house_contract;
    cg_character_login_state state;
    cg_character_status_values status;
    cg_character_detail_values details;
    int status_valid;
    cg_character_skill *skills;
    size_t skill_count;
    int32_t *skill_techs;
    size_t *skill_tech_counts;
    size_t tech_limit;
    cg_character_inventory_entry *inventory;
    int *inventory_numbers;
    size_t inventory_count;
    int inventory_page;
    cg_character_inventory_entry *bank_inventory;
    int *bank_inventory_numbers;
    size_t bank_inventory_count;
    int bank_page;
    cg_character_inventory_entry *storage2_inventory;
    int *storage2_inventory_numbers;
    size_t storage2_inventory_count;
    cg_character_title titles[48];
    cg_character_addressbook_entry addressbook[60];
    cg_character_addressbook_entry profile_contacts[20];
    cg_character_area_state area;
    cg_character_pet_slot pets[5];
    int pets_loaded;
    cg_character_pet_slot *bank_pets;
    cg_character_pet_slot *house_pets;
    size_t bank_pet_count;
    int trial;
    int display_pet;
    int32_t pet_frame;
    int32_t pet_direction;
    int32_t work_82c;
    /* Native extension 0x5170..0x5190, represented by runtime character numbers; -1 is NULL. */
    int party_members[5];
    int work_5198[7];
    int duel_targets[10];
    int party_targets[10];
    int addressbook_targets[10];
    int item_targets[10];
    cg_character_trade_state trade;
    uint32_t other_flags;
    int32_t work_698;
    int32_t work_69c;
    int32_t work_6a0;
    int32_t work_6a4;
    int32_t work_6a8;
    int32_t work_6ac;
    int32_t work_6b0;
    int32_t work_6b4;
    int32_t work_6b8;
    uint32_t work_6bc;
    int32_t work_734;
    int32_t work_760;
    int32_t work_808;
    int32_t work_80c;
    int32_t work_810;
    uint32_t work_814;
    int32_t work_818;
    struct cg_battle_entry *work_820;
    int32_t work_70c;
    int32_t work_710;
    int32_t work_714;
    int32_t work_720;
    int32_t work_718;
    int32_t work_71c;
    int32_t work_724;
    int32_t work_728;
    int32_t work_72c;
    int32_t work_730;
    int32_t work_77c;
    int32_t work_778;
    int32_t work_784;
    int32_t work_768[2];
    int32_t work_770[2];
    int32_t work_a3c;
    int32_t work_a40;
    int32_t work_7f8;
    int32_t work_7f0;
    int32_t work_7fc;
    int32_t work_800;
    int32_t work_804;
    /* Native pointer 0x5390, represented by a runtime character number; -1 is NULL. */
    int work_5390;
    int work_5388;
    int32_t work_7f4;
    int32_t work_7d8;
    int32_t work_7dc;
    int32_t work_7e0;
    int32_t work_7e8;
    int32_t work_7ec;
    int32_t work_864;
    int32_t work_868;
    int32_t work_86c;
    int32_t work_870;
    int32_t work_874;
    int32_t work_878[5];
    int32_t work_88c;
    char work_78c[64];
    int32_t work_8a8;
    int32_t work_8ac;
    int32_t work_848;
    int32_t work_830;
    int32_t work_890;
    int32_t work_894;
    int32_t work_898;
    int32_t work_8b4;
    int32_t work_8bc;
    int32_t work_8c0;
    int32_t work_8e4;
    int32_t work_918;
    int32_t work_920;
    uint32_t map_effect_mask;
    int login_position_result;
    int newcomer_channel;
    int profession_channel;
    uint32_t login_time;
    int32_t eat_deadline;
    int32_t fever_deadline;
    int work_4148;
    int work_414c;
    int work_4154;
    int32_t work_4158;
    int32_t work_415c;
    int32_t work_4160;
    int32_t work_4164;
    int32_t work_4168;
    int32_t stall_pet_prices[5];
    int32_t stall_item_prices[20];
    char stall_name[32];
    char stall_description[96];
    /* Native pointer 0x5378, represented by a runtime character number; -1 is NULL. */
    int work_5378;
    /* Presence of the native extension pointer at 0x5380. */
    int work_5380;
    int work_5380_number;
    int32_t work_4250;
    int32_t work_4254;
    int32_t profile_fields[3];
    char profile_text[3][30];
    char profile_description[120];
    int32_t work_5398;
    int32_t work_539c;
    int work_a94;
    int32_t work_a90;
    int32_t work_a9c;
    int32_t work_a98;
    int32_t work_aa0;
    uint32_t work_aa4;
    int32_t active_suits[16];
    size_t active_suit_count;
    int equipment_enabled[8];
    int equipment_participating[8];
    cg_character_stat_adjustment equipment_adjustment;
    int32_t head_effects[3];
    int32_t level_limit;
    const cg_character_bundle *source;
} cg_character_runtime;

typedef struct cg_character_pool cg_character_pool;

typedef struct {
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    void (*flag_updated)(void *context, cg_character_runtime *owner, int value);
    void (*result)(void *context, cg_character_runtime *owner, int value);
    void *context;
} cg_character_stall_end_context;

typedef struct {
    int enabled;
    int battle_capacity;
    size_t maximum_stalls;
    int32_t maximum_gold;
    int32_t current_time;
    uint32_t *next_id;
    int (*map_allowed)(void *context, int32_t floor);
    void (*dismount)(void *context, cg_character_runtime *owner);
    void (*permissions_updated)(void *context, cg_character_runtime *owner, uint32_t flags);
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    void (*flag_updated)(void *context, cg_character_runtime *owner, int value);
    void (*message)(void *context, cg_character_runtime *owner, int message_id);
    void (*result)(void *context, cg_character_runtime *owner, int value);
    void *context;
} cg_character_stall_start_context;

int cg_character_pool_start_stall(cg_character_pool *pool, int number, const char *name,
                                    const char *description, const char *prices,
                                    const cg_character_stall_start_context *context);

typedef struct {
    int32_t current_time;
    int (*prepare)(void *context, cg_character_runtime *owner, cg_character_runtime *seller);
    void (*result)(void *context, cg_character_runtime *owner, cg_character_runtime *seller,
                    int object, int value);
    void *context;
} cg_character_stall_browse_context;

int cg_character_pool_browse_stall(cg_character_pool *pool, int number, int object,
                                    const cg_character_stall_browse_context *context);

typedef struct {
    int seller;
    int slot;
    int destination;
    int32_t price;
} cg_character_stall_purchase;

typedef struct {
    int battle_capacity;
    int maximum_items;
    int32_t maximum_gold;
    void (*result)(void *context, cg_character_runtime *owner, int value);
    void (*message)(void *context, cg_character_runtime *owner, int message_id, int32_t value);
    void *context;
} cg_character_stall_purchase_context;

/* Native distance failure emits result 100 but can continue preparing a purchase. */
int cg_character_pool_prepare_stall_purchase(cg_character_pool *pool, int number, int slot,
                                            const cg_character_stall_purchase_context *context,
                                            cg_character_stall_purchase *out);

typedef struct {
    const cg_character_stall_purchase_context *prepare;
    void (*item_audit)(void *context, cg_character_runtime *owner, int32_t item_id, int buying);
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*seller_recalculated)(void *context, cg_character_runtime *seller);
    void (*gold_audit)(void *context, cg_character_runtime *owner, int32_t amount, int buying);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*message)(void *context, cg_character_runtime *owner, int message_id, int32_t item_id, int32_t price);
    void *context;
    void *notification_context;
} cg_character_stall_item_purchase_context;

int cg_character_pool_buy_stall_item(cg_character_pool *pool, int number, int slot,
                                        const cg_character_stall_item_purchase_context *context);

typedef struct {
    const cg_character_stall_purchase_context *prepare;
    void (*stop_field)(void *context, cg_character_runtime *owner, int slot);
    void (*dismount)(void *context, cg_character_runtime *owner);
    void (*battle_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    void (*pet_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*pet_recalculated)(void *context, cg_character_pet_slot *pet);
    void (*pet_inventory_updated)(void *context, cg_character_pet_slot *pet, int slot);
    void (*pet_audit)(void *context, cg_character_runtime *owner, const cg_character_pet_slot *pet, int buying);
    void (*gold_audit)(void *context, cg_character_runtime *owner, int32_t amount, int buying);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*message)(void *context, cg_character_runtime *owner, int message_id,
                    const cg_character_pet_slot *pet, int32_t price);
    void *context;
    void *notification_context;
    void (*stop_field_audit)(void *context, const cg_character_runtime *owner, const cg_character_pet_slot *pet);
} cg_character_stall_pet_purchase_context;

int cg_character_pool_buy_stall_pet(cg_character_pool *pool, int number, int slot,
                                    const cg_character_stall_pet_purchase_context *context);

typedef struct {
    cg_character_addressbook_entry recipient;
    int pet_slot;
    int pet_number;
    int attachment_slot;
    int attachment_number;
    uint32_t flags;
} cg_character_pet_mail_request;

typedef struct {
    int (*guild_recipient)(void *context, cg_character_runtime *owner, uint32_t index,
                            cg_character_addressbook_entry *out);
    void *context;
} cg_character_pet_mail_target_context;

int cg_character_pool_prepare_pet_mail(cg_character_pool *pool, int number, uint32_t recipient,
                                        int pet_slot, int attachment_slot, uint32_t flags,
                                        const cg_character_pet_mail_target_context *context,
                                        cg_character_pet_mail_request *out);

typedef struct {
    int active;
    int64_t created;
    uint32_t flags;
    char text[512];
    char recipient_cdkey[32];
    char recipient_name[32];
    int32_t recipient_registration;
    char sender_cdkey[32];
    char sender_name[32];
    int32_t sender_registration;
    int pet_number;
} cg_character_pet_mail_message;

int cg_character_pool_configure_pet_mail(cg_character_pool *pool, size_t capacity);
int cg_character_pool_queue_pet_mail(cg_character_pool *pool, int number,
                                        const cg_character_pet_mail_request *request,
                                        const char *text, int64_t current_time, int *index);
const cg_character_pet_mail_message *cg_character_pool_get_pet_mail(const cg_character_pool *pool, int index);
int cg_character_pool_release_pet_mail(cg_character_pool *pool, int index);
int cg_character_pet_mail_record_encode(int index, const cg_character_pet_mail_message *message,
                                        char *output, size_t capacity, size_t *length);
/* Native reload leaves active and registration numbers zero. */
int cg_character_pet_mail_record_decode(const char *text, int *index, cg_character_pet_mail_message *out);
int cg_character_pool_export_pet_mail(const cg_character_pool *pool,
                                        int (*emit)(void *context, const char *text, size_t length),
                                        void *context);

typedef struct cg_character_pet_mail_center_context cg_character_pet_mail_center_context;
typedef struct cg_character_pet_mail_arrival_context cg_character_pet_mail_arrival_context;
typedef struct cg_character_pet_mail_move_context cg_character_pet_mail_move_context;
typedef struct cg_character_pet_mail_near_context cg_character_pet_mail_near_context;

typedef struct {
    uint32_t current_time;
    int (*map_blocked)(void *context, int32_t group, int32_t floor);
    void (*move_to_wait)(void *context, cg_character_pet_slot *pet);
    const cg_character_pet_mail_move_context *move_config;
    void (*deliver)(void *context, cg_character_pet_slot *pet, cg_character_runtime *recipient);
    const cg_character_pet_mail_arrival_context *arrival;
    void (*center)(void *context, cg_character_pet_slot *pet);
    const cg_character_pet_mail_center_context *center_config;
    void *context;
} cg_character_pet_mail_wait_context;

int cg_character_pool_wait_pet_mail(cg_character_pool *pool, int pet_number,
                                        cg_character_runtime *recipient,
                                        const cg_character_pet_mail_wait_context *context);

typedef struct cg_character_pet_mail_attachment_return_context cg_character_pet_mail_attachment_return_context;
typedef struct cg_character_pet_mail_timeout_context cg_character_pet_mail_timeout_context;
typedef struct cg_character_pet_mail_center_expiry_context cg_character_pet_mail_center_expiry_context;
typedef struct cg_character_pet_mail_approach_context cg_character_pet_mail_approach_context;

typedef struct {
    uint32_t current_time;
    /* Return 1 after attempting a valid step; write the native walk result to walk_result. */
    int (*approach)(void *context, cg_character_pet_slot *pet, cg_character_runtime *owner,
                        int *walk_result);
    const cg_character_pet_mail_approach_context *approach_config;
    void (*choose_near)(void *context, cg_character_runtime *owner, int32_t position[2]);
    const cg_character_pet_mail_near_context *near_config;
    void (*move)(void *context, cg_character_pet_slot *pet, int32_t group, int32_t floor,
                    int32_t x, int32_t y);
    const cg_character_pet_mail_move_context *move_config;
    void (*return_attachment)(void *context, cg_character_pet_slot *pet, cg_character_runtime *owner);
    void (*timeout_attachment)(void *context, cg_character_pet_slot *pet);
    const cg_character_pet_mail_attachment_return_context *attachment;
    const cg_character_pet_mail_timeout_context *timeout;
    void (*center)(void *context, cg_character_pet_slot *pet);
    const cg_character_pet_mail_center_context *center_config;
    void (*expired)(void *context, cg_character_pet_slot *pet, cg_character_runtime *owner);
    const cg_character_pet_mail_center_expiry_context *expiry;
    void *context;
} cg_character_pet_mail_return_context;

typedef struct cg_character_pet_mail_drop_context cg_character_pet_mail_drop_context;

int cg_character_pool_return_pet_mail(cg_character_pool *pool, int pet_number,
                                        cg_character_runtime *owner,
                                        const cg_character_pet_mail_return_context *context);

struct cg_character_pet_mail_attachment_return_context {
    int maximum_items;
    int (*drop)(void *context, cg_character_pet_slot *pet);
    const cg_character_pet_mail_drop_context *ground;
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*audit)(void *context, cg_character_runtime *owner, const cg_character_pet_slot *pet,
                    int item_id, const char *action);
    void (*message)(void *context, cg_character_runtime *owner, int id, const char *pet_name);
    void *context;
};

int cg_character_pool_return_mail_attachment(cg_character_pool *pool, int pet_number, int owner_number,
                                                const cg_character_pet_mail_attachment_return_context *context);

struct cg_character_pet_mail_timeout_context {
    const cg_character_pet_mail_drop_context *ground;
    void (*audit)(void *context, const cg_character_pet_slot *pet, int item_id, const char *action);
    void *context;
};

int cg_character_pool_expire_mail_attachment(cg_character_pool *pool, int pet_number,
                                                const cg_character_pet_mail_timeout_context *context);

struct cg_character_pet_mail_center_context {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    uint32_t current_time;
    int (*random)(void *context, uint32_t *value);
    void (*item_audit)(void *context, const cg_character_pet_slot *pet, int item_id, const char *action);
    void (*pet_audit)(void *context, const cg_character_pet_slot *pet, const char *action);
    void (*message)(void *context, const cg_character_pet_slot *pet, int id);
    void (*move)(void *context, cg_character_pet_slot *pet, int group, int floor, int x, int y);
    void *context;
};

int cg_character_pool_center_mail_pet(cg_character_pool *pool, int pet_number, int reason,
                                        const cg_character_pet_mail_center_context *context);

struct cg_character_pet_mail_center_expiry_context {
    uint32_t current_time;
    void (*audit)(void *context, const cg_character_pet_slot *pet, const char *action);
    void (*message)(void *context, cg_character_runtime *owner, int id);
    void (*object_removed)(void *context, const cg_map_object *object);
    void *context;
};

int cg_character_pool_expire_center_pet(cg_character_pool *pool, int pet_number, int owner_number,
                                            const cg_character_pet_mail_center_expiry_context *context);

typedef struct {
    const cg_tech_table *techs;
    int maximum_items;
    int (*guild_sender)(void *context, cg_character_runtime *recipient,
                            const cg_character_pet_slot *pet, int *index);
    int (*map_blocked)(void *context, int32_t group, int32_t floor);
    void (*item_recovered)(void *context, cg_character_runtime *recipient, int item_number);
    void (*inventory_updated)(void *context, cg_character_runtime *recipient, int slot);
    void (*item_audit)(void *context, cg_character_runtime *recipient,
                        const cg_character_pet_slot *pet, int item_id, const char *action);
    void (*history)(void *context, cg_character_runtime *recipient, int sender_index,
                    const cg_character_pet_mail_message *message, const cg_character_pet_slot *pet,
                    int item_image);
    void (*message)(void *context, cg_character_runtime *recipient, int id,
                    const cg_character_pet_slot *pet, int item_number);
    void (*completed)(void *context, const cg_character_pet_slot *pet,
                        const cg_character_pet_mail_message *message);
    void *context;
    void *notification_context;
    void *recovery_context;
    void *guild_context;
} cg_character_pet_mail_delivery_context;

int cg_character_pool_deliver_pet_mail(cg_character_pool *pool, int pet_number, int recipient_number,
                                        const cg_character_pet_mail_delivery_context *context);

struct cg_character_pet_mail_move_context {
    const cg_map_registry *maps;
    void (*removed)(void *context, const cg_map_object *object);
    void (*arrived)(void *context, const cg_character_pet_slot *pet);
    void *context;
};

int cg_character_pool_move_mail_pet(cg_character_pool *pool, int pet_number,
                                        const int32_t destination[4],
                                        const cg_character_pet_mail_move_context *context);

struct cg_character_pet_mail_near_context {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    int (*random)(void *context, uint32_t *value);
    void *context;
};

int cg_character_pool_mail_near_position(cg_character_pool *pool, int recipient_number,
                                            const cg_character_pet_mail_near_context *context,
                                            int32_t position[2]);

struct cg_character_pet_mail_arrival_context {
    const cg_character_pet_mail_near_context *near;
    const cg_character_pet_mail_move_context *move;
    const cg_character_pet_mail_delivery_context *delivery;
};

int cg_character_pool_arrive_pet_mail(cg_character_pool *pool, int pet_number, int recipient_number,
                                        const cg_character_pet_mail_arrival_context *context);

typedef struct {
    const cg_character_pet_mail_wait_context *waiting;
    const cg_character_pet_mail_return_context *returning;
    cg_character_runtime *(*player)(void *context, cg_character_pool *pool, const char *cdkey, int registration);
    void *context;
} cg_character_pet_mail_tick_context;

int cg_character_pool_step_pet_mail(cg_character_pool *pool, int number, uint32_t now,
                                    const cg_character_pet_mail_tick_context *context);
int cg_character_pool_tick_pet_mail(cg_character_pool *pool, const int32_t current_time[2],
                                        const cg_character_pet_mail_tick_context *context);

/* Add returns 1 inserted, 0 occupied, 2 at maximum, or -1 on invalid input/allocation failure. */
int cg_character_pool_add_stall_position(cg_character_pool *pool, int32_t floor, int32_t x, int32_t y,
                                        size_t maximum);
int cg_character_pool_release_stall_position(cg_character_pool *pool, int number);
int cg_character_pool_remove_stall_position(cg_character_pool *pool, int32_t floor, int32_t x, int32_t y);
int cg_character_pool_end_stall(cg_character_pool *pool, int number,
                                    const cg_character_stall_end_context *context);

typedef struct {
    cg_item_pool *items;
    /* Returned arrays contain runtime inventory_count or bank_inventory_count references. */
    int *(*inventory)(void *context, const cg_character_runtime *owner, int bank);
    /* Returned arrays contain five references. */
    int *(*pet_equipment)(void *context, const cg_character_runtime *owner, int bank, int pet_slot);
    void *context;
} cg_character_item_access;

void cg_character_trade_reset(cg_character_trade_state *trade);
int cg_character_pool_build_trade_targets(cg_character_pool *pool, int number, size_t *count);
int cg_character_pool_trade_reachable(cg_character_pool *pool, int number, int target);
int cg_character_pool_begin_trade(cg_character_pool *pool, int number, int target,
                                    int32_t requester_fd, int32_t target_fd);
int cg_character_pool_prepare_trade_offer(cg_character_pool *pool, int number, int target,
                                            int32_t requester_fd, int32_t target_fd);
int cg_character_pool_trade_offer_item(cg_character_pool *pool, int number, int slot, size_t *count);
int cg_character_pool_trade_offer_pet(cg_character_pool *pool, int number, int target, int slot, size_t *count);
int cg_character_pool_finish_trade_offer(cg_character_pool *pool, int number, int32_t gold);
int cg_character_pool_confirm_trade(cg_character_pool *pool, int number, int target,
                                    int32_t requester_fd, int32_t target_fd, int *changed, int *ready);
int cg_character_pool_trade_gold_precheck(cg_character_pool *pool, int number, int target, int32_t limit);
typedef struct {
    int32_t before[2];
    int32_t after[2];
    int32_t offered[2];
} cg_character_trade_gold_result;

int cg_character_pool_exchange_trade_gold(cg_character_pool *pool, int number, int target,
                                            int32_t limit, cg_character_trade_gold_result *out);
typedef struct {
    int slots[2][20];
    size_t count[2];
} cg_character_trade_item_plan;

int cg_character_pool_trade_item_precheck(cg_character_pool *pool, int number, int target,
                                            int maximum_items, cg_character_trade_item_plan *out);
typedef struct {
    int maximum_items;
    int (*number)(void *context, const cg_character_runtime *owner, int slot);
    const cg_character_item *(*item)(void *context, int number);
    int (*detach)(void *context, cg_character_runtime *owner, int slot, int number);
    int (*attach)(void *context, cg_character_runtime *owner, int slot, int number);
    void (*audit)(void *context, const cg_character_runtime *owner, int number, int received);
    void (*updated)(void *context, cg_character_runtime *owner, const int *slots, size_t count, int recalculate);
    void *context;
} cg_character_trade_item_context;

int cg_character_pool_exchange_trade_items(cg_character_pool *pool, int number, int target,
                                            const cg_character_trade_item_context *context);
typedef struct {
    int slots[2][5];
    size_t count[2];
    int rejected_side;
    int rejected_slot;
} cg_character_trade_pet_plan;

int cg_character_pool_trade_pet_precheck(cg_character_pool *pool, int number, int target,
                                            cg_character_trade_pet_plan *out);
typedef struct {
    cg_character_pet_slot *(*pet)(void *context, int number);
    int (*detach)(void *context, cg_character_runtime *owner, int slot, int number);
    int (*attach)(void *context, cg_character_runtime *owner, int number);
    int (*recall)(void *context, cg_character_runtime *owner, int slot);
    int (*dismount)(void *context, cg_character_runtime *owner);
    int (*recalculate)(void *context, cg_character_pet_slot *pet);
    void (*battle_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    void (*audit)(void *context, const cg_character_runtime *owner, const cg_character_pet_slot *pet, int received);
    void (*updated)(void *context, cg_character_runtime *owner, const int *slots, size_t count);
    void *context;
    void *notification_context;
    /* Used by the network default recall for the native StopField audit. */
    void (*recall_audit)(void *context, const cg_character_runtime *owner, const cg_character_pet_slot *pet);
} cg_character_trade_pet_context;

int cg_character_pool_exchange_trade_pets(cg_character_pool *pool, int number, int target,
                                            const cg_character_trade_pet_context *context);
typedef struct {
    int32_t gold_limit;
    const cg_character_trade_item_context *items;
    const cg_character_trade_pet_context *pets;
    void (*rejected)(void *context, cg_character_runtime *owner, cg_character_runtime *other,
                        const cg_character_trade_pet_plan *pet_plan);
    void (*gold_audit)(void *context, const cg_character_runtime *owner, int32_t before, int32_t after);
    void (*gold_updated)(void *context, cg_character_runtime *owner);
    void (*completed)(void *context, cg_character_runtime *owner, cg_character_runtime *other, int success);
    void *context;
} cg_character_trade_commit_context;

int cg_character_trade_commit_context_valid(const cg_character_trade_commit_context *context);
int cg_character_pool_commit_trade(cg_character_pool *pool, int number, int target,
                                    const cg_character_trade_commit_context *context);
typedef struct {
    int (*item)(void *context, cg_character_runtime *owner, int slot, int32_t display);
    int (*items_completed)(void *context);
    int (*pet)(void *context, cg_character_runtime *owner, cg_character_runtime *recipient,
                    int slot, int32_t display, int accepted);
    int (*completed)(void *context, cg_character_runtime *owner);
    void *context;
} cg_character_trade_offer_context;

int cg_character_pool_trade_offer(cg_character_pool *pool, int number, int target,
                                    int32_t requester_fd, int32_t target_fd,
                                    const char *items, const char *pets, int32_t gold,
                                    const cg_character_trade_offer_context *context);
typedef struct cg_character_walk_step_context cg_character_walk_step_context;

typedef struct {
    void (*expired)(void *context, cg_character_runtime *character, int slot,
                        const cg_character_item *item);
    void (*updated)(void *context, cg_character_runtime *character, int slot, int32_t current_time);
    void (*released)(void *context, cg_character_item *item);
    void *context;
} cg_character_item_expiry_context;

typedef struct {
    void (*used)(void *context, const cg_character_runtime *character, const cg_character_item *item);
    void (*updated)(void *context, cg_character_runtime *character, int slot, int32_t current_time);
    void (*released)(void *context, cg_character_item *item);
    void *context;
} cg_character_item_consumption_context;

typedef struct {
    int (*clone)(void *context, const cg_character_inventory_entry *source, cg_character_inventory_entry *out);
    void (*released)(void *context, cg_character_item *item);
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*bank_updated)(void *context, cg_character_runtime *owner, const int *slots, size_t count);
    void *context;
} cg_character_bank_item_context;

typedef struct {
    int (*dismount)(void *context, cg_character_runtime *owner);
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    void (*object_removed)(void *context, const cg_map_object *object);
    void (*field_updated)(void *context, int slot);
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*pet_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*bank_updated)(void *context, cg_character_runtime *owner, const int *slots, size_t count);
    void *context;
} cg_character_bank_pet_context;

typedef struct {
    int32_t withdraw_items;
    int32_t deposit_items;
    int32_t withdraw_pets;
    int32_t deposit_pets;
    int32_t withdraw_gold;
    int32_t deposit_gold;
} cg_character_bank_batch_request;

int cg_character_pool_bank_batch_precheck(cg_character_pool *pool, int number,
                                            const cg_character_bank_batch_request *request,
                                            int32_t carried_limit, int32_t bank_limit);
typedef struct {
    int maximum_items;
    void (*updated)(void *context, cg_character_runtime *owner, int slot);
    void (*unplaced)(void *context, const cg_character_inventory_entry *item);
    void *context;
} cg_character_bank_batch_item_context;

int cg_character_pool_bank_batch_items(cg_character_pool *pool, int number,
                                        const cg_character_bank_batch_request *request,
                                        const cg_character_bank_batch_item_context *context);
typedef struct {
    void (*updated)(void *context, cg_character_runtime *owner, int slot, int withdrawn);
    void *context;
} cg_character_bank_batch_pet_context;

int cg_character_pool_bank_batch_pets(cg_character_pool *pool, int number,
                                        const cg_character_bank_batch_request *request,
                                        const cg_character_bank_batch_pet_context *context);

typedef struct {
    int32_t carried_limit;
    int32_t bank_limit;
    const cg_character_bank_batch_item_context *items;
    const cg_character_bank_batch_pet_context *pets;
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*completed)(void *context, cg_character_runtime *owner);
    void *context;
} cg_character_bank_batch_context;

int cg_character_pool_bank_batch(cg_character_pool *pool, int number,
                                    const cg_character_bank_batch_request *request,
                                    const cg_character_bank_batch_context *context);

typedef struct {
    void (*ordinary)(void *context, cg_character_runtime *character);
    void *context;
} cg_character_tick_context;

typedef struct {
    cg_character_runtime *(*pet_owner)(void *context, const cg_character_runtime *pet);
    int (*npc_image_enabled)(void *context, int32_t image);
    void *context;
} cg_character_item_target_context;

typedef struct {
    cg_character_runtime *character;
    const cg_character_pet_slot *pet;
} cg_character_item_target;

typedef struct {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    void (*move)(void *context, cg_character_runtime *character, const int32_t destination[4]);
    void *context;
} cg_character_item_warp_context;

struct cg_character_judge_execution_context;
struct cg_character_key_use_context;

typedef enum {
    CG_CHARACTER_ITEM_ACTIVATION_UNIDENTIFIED,
    CG_CHARACTER_ITEM_ACTIVATION_NO_HANDLER
} cg_character_item_activation_rejection;

typedef struct {
    int maximum_items;
    int (*equip)(void *context, cg_character_runtime *owner, int source, int destination);
    /* Zero means unregistered, positive means invoked, negative means failure. */
    int (*invoke)(void *context, cg_character_runtime *owner, int target, int slot, const char *handler, int mode);
    void (*rejected)(void *context, cg_character_runtime *owner, cg_character_item_activation_rejection reason);
    void (*check_titles)(void *context, cg_character_runtime *owner);
    void *context;
    int32_t maximum_fever_hours;
    int32_t maximum_skill_level;
    const struct cg_character_judge_execution_context *skill_experience;
    int32_t maximum_fame;
    cg_item_template_random random;
    void *random_context;
    const cg_character_item_factory *factory;
    int lottery_fast[3];
    void (*audited)(void *context, const cg_character_runtime *owner, const cg_character_item *item, const char *action);
    int incense_mode;
    const int32_t *incense_floors;
    size_t incense_floor_count;
    const cg_character_item_warp_context *warp;
    const cg_dungeon_runtime_table *map_dungeons;
    const struct cg_character_key_use_context *keys;
    void (*mystery)(void *context, cg_character_runtime *owner, const char *event);
    void (*encounter)(void *context, cg_character_runtime *target, int kind);
} cg_character_item_activation_context;

int cg_character_pool_activate_item(cg_character_pool *pool, int number, int target, int slot, int mode,
                                    const cg_character_item_activation_context *context);

typedef enum {
    CG_ITEM_USE_FOOD_ACTIVE,
    CG_ITEM_USE_PET_SKILL_SLOTS,
    CG_ITEM_USE_INJURY_WORSEN,
    CG_ITEM_USE_INJURY_HEAL,
    CG_ITEM_USE_NO_SKILL_SLOTS
} cg_character_item_use_rejection;

typedef struct {
    const cg_character_item_target_context *targets;
    const cg_character_item_consumption_context *consumption;
    cg_item_template_random random;
    void *random_context;
    int (*loyalty_allowed)(void *context, const cg_character_runtime *owner,
                            const cg_character_runtime *pet);
    void (*rejected)(void *context, cg_character_runtime *owner, const cg_character_item_target *target,
                        cg_character_item_use_rejection reason);
    void (*applied)(void *context, cg_character_runtime *owner, const cg_character_item_target *target,
                        const cg_character_item_field_values *effects, const int32_t actual[7]);
    void *context;
} cg_character_item_use_context;

typedef struct {
    const char *already_enabled;
    const char *another_enabled;
    const char *enabled;
    void (*message)(void *context, cg_character_runtime *character, const char *text);
    void (*recalculate)(void *context, cg_character_runtime *character);
    void (*owner_updated)(void *context, cg_character_runtime *character);
    void (*details_updated)(void *context, cg_character_runtime *character);
    void (*party_updated)(void *context, cg_character_runtime *character);
    void *context;
    void (*prepared)(void *context, cg_character_runtime *character, int slot, cg_character_item *item);
    void (*updated)(void *context, cg_character_runtime *character, int slot, int32_t current_time);
    void (*exhausted)(void *context, cg_character_runtime *character, const cg_character_item *item);
    void (*released)(void *context, cg_character_item *item);
} cg_character_periodic_item_context;

typedef struct {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    int (*character_event)(void *context, int number, int *kind, int *event);
    void *context;
    void (*broadcast_action)(void *context, cg_character_runtime *owner, int event, int include_self);
    int (*talk_ready)(void *context, int number);
    /* Native talk invocation uses empty text, color 0 and mode 1. */
    void (*talk)(void *context, int number, cg_character_runtime *owner);
    /* Native kind 40/event 2 collision handler, invoked with mode 1 before facing changes. */
    void (*special_block)(void *context, int number, cg_character_runtime *owner);
    void (*broadcast_walk)(void *context, cg_character_runtime *owner, int32_t speed);
} cg_character_walk_context;

typedef struct {
    int32_t current_time[2];
    void (*verify_position)(void *context, cg_character_runtime *owner, int32_t x, int32_t y);
    void (*projected)(void *context, cg_character_runtime *owner, unsigned group, int floor,
                        int x, int y, int target_x, int target_y);
    int (*step)(void *context, cg_character_runtime *owner, int direction, int action);
    /* Native extension 0x5378 following, after ordinary party members. */
    void (*linked_follow)(void *context, cg_character_runtime *owner, int x, int y);
    void *context;
    const cg_character_walk_step_context *player_step;
    const cg_map_registry *maps;
    void (*correct_position)(void *context, cg_character_runtime *owner);
    void (*linked_position)(void *context, cg_character_runtime *owner, int x, int y);
    const cg_character_item_expiry_context *item_expiry;
    int maximum_items;
    const cg_character_tick_context *handlers;
    const cg_character_periodic_item_context *periodic_item;
    void (*linked_warp)(void *context, cg_character_runtime *character, const int32_t destination[4]);
    void *linked_warp_context;
} cg_character_walk_queue_context;

typedef struct {
    void (*area_override_expired)(void *context, cg_character_runtime *owner);
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    int (*riding_extra_cost)(void *context, cg_character_runtime *owner);
    void (*dismount)(void *context, cg_character_runtime *owner);
    void *context;
} cg_character_walk_effect_context;

typedef struct {
    const cg_map_registry *maps;
    const cg_encounter_file *encounters;
    cg_item_template_random random;
    int (*connection)(void *context, const cg_character_runtime *owner, int *type, int *phase);
    void (*area_updated)(void *context, cg_character_runtime *owner);
    void (*encounter)(void *context, cg_character_runtime *owner);
    void *context;
    void *encounter_context;
} cg_character_walk_area_context;

typedef struct {
    int x;
    int y;
    unsigned direction;
    int result;
    int blocker_number;
    int blocker_kind;
    int blocker_event;
} cg_character_walk_plan;

typedef struct {
    unsigned group;
    int floor;
    int x;
    int y;
    int x_step;
    int y_step;
} cg_character_walk_origin;

typedef struct {
    cg_character_pool *pool;
    const cg_character_walk_context *walk;
    int32_t (*blocked_speed)(void *context, const cg_character_pet_slot *pet);
    void (*special_block)(void *context, int number, cg_character_pet_slot *pet);
    void (*entered)(void *context, cg_character_pet_slot *pet, const cg_character_walk_origin *origin);
    void (*departed)(void *context, cg_character_pet_slot *pet, const cg_character_walk_origin *origin);
    void (*broadcast_walk)(void *context, cg_character_pet_slot *pet, int32_t speed);
    void *context;
} cg_character_pet_walk_step_context;

struct cg_character_pet_mail_approach_context {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    const cg_character_pet_walk_step_context *step;
};

int cg_character_pool_approach_mail_owner(void *context, cg_character_pet_slot *pet,
                                            cg_character_runtime *owner, int *walk_result);

struct cg_character_walk_step_context {
    cg_character_pool *pool;
    const cg_character_walk_context *walk;
    const cg_character_walk_effect_context *effects;
    const cg_character_walk_area_context *area;
    void (*map_cell)(void *context, cg_character_runtime *owner);
    void (*entered)(void *context, cg_character_runtime *owner, const cg_character_walk_origin *origin);
    void (*projected)(void *context, cg_character_runtime *owner, const cg_character_walk_origin *origin);
    void (*departed)(void *context, cg_character_runtime *owner, const cg_character_walk_origin *origin);
    void *context;
};

typedef struct {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    uint32_t current_time;
    int (*pet_number)(void *context, const cg_character_runtime *owner, int slot);
    int (*character_kind)(void *context, int number);
    void (*object_added)(void *context, const cg_map_object *object);
    void (*object_removed)(void *context, const cg_map_object *object);
    void (*pet_updated)(void *context, int slot);
    void (*owner_updated)(void *context);
    void (*display_updated)(void *context, int slot);
    void *context;
    void *notification_context;
} cg_character_pet_state_context;

typedef struct {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    const cg_house_rooms *rooms;
    uint32_t current_time;
    const cg_character_item *(*item)(void *context, int number);
    /* Return 1 after clearing the owner's riding slot; failure stops the drop. */
    int (*dismount)(void *context, cg_character_runtime *owner);
    void (*pet_updated)(void *context, int slot, uint32_t mask);
    void (*skills_updated)(void *context, int slot);
    void (*object_updated)(void *context, const cg_map_object *object);
    void (*dropped)(void *context, const cg_character_pet_slot *pet);
    void (*owner_updated)(void *context);
    void *context;
} cg_character_pet_drop_context;

typedef struct {
    const cg_character_pet_mail_target_context *target;
    const cg_character_pet_drop_context *drop;
    int64_t current_time;
    int32_t current_microseconds;
    int maximum_bp;
    int maximum_items;
    int (*random)(void *context, uint32_t *value);
    int (*dismount)(void *context, cg_character_runtime *owner);
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    void (*watch_start)(void *context, cg_character_pet_slot *pet);
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*item_audit)(void *context, cg_character_runtime *owner, int item_number, const char *action);
    void (*recipient_ready)(void *context, const cg_character_pet_mail_request *request);
    void (*pet_audit)(void *context, const cg_character_pet_slot *pet, const char *action);
    void (*item_recovered)(void *context, cg_character_runtime *owner, int item_number);
    void (*depart)(void *context, cg_character_runtime *owner, cg_character_pet_slot *pet);
    void (*message)(void *context, cg_character_runtime *owner, int id, const char *name);
    void *context;
    void *departure_context;
} cg_character_pet_mail_send_context;

int cg_character_pool_send_pet_mail(cg_character_pool *pool, int number, uint32_t recipient,
                                        int pet_slot, int attachment_slot, const char *text, uint32_t flags,
                                        const cg_character_pet_mail_send_context *context);

typedef struct {
    void (*effect)(void *context, const cg_character_runtime *owner, int type,
                    const int32_t *values, size_t count);
    void (*owner_updated)(void *context, uint32_t mask);
    void (*recalculate)(void *context, cg_character_runtime *owner, int slot);
    void (*pet_updated)(void *context, int slot, uint32_t mask);
    void (*skill_updated)(void *context, cg_character_runtime *owner, int slot, int32_t level);
    void *context;
} cg_character_pet_dismount_context;

typedef struct {
    const cg_ride_pet_table *rides;
    const cg_tech_table *techs;
    const cg_character_skill_option_context *options;
    void (*effect)(void *context, const cg_character_runtime *owner, int type,
                    const int32_t *values, size_t count);
    void (*injury_updated)(void *context, cg_character_runtime *owner);
    void (*owner_updated)(void *context, uint32_t mask);
    void (*recalculate)(void *context, cg_character_runtime *owner, int slot);
    void (*pet_updated)(void *context, int slot, uint32_t mask);
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    void *context;
} cg_character_pet_mount_context;

typedef struct {
    int32_t maximum_level_difference;
    int alternate_pass;
    int allow_other_named;
    void (*recalculate)(void *context, cg_character_runtime *owner, int slot);
    void (*pet_loaded)(void *context, cg_character_runtime *owner, int slot, int refresh_equipment);
    void (*pet_updated)(void *context, int slot, uint32_t mask);
    void (*object_removed)(void *context, const cg_map_object *object);
    void (*picked)(void *context, cg_character_runtime *owner, int slot);
    void *context;
} cg_character_pet_pickup_context;

typedef struct {
    /* Return 1 to finish, 0 to continue, -1 to advance to the next cell. */
    int (*visit)(void *context, cg_character_runtime *owner, const cg_map_object *object, int alternate_pass);
    void (*turned)(void *context, cg_character_runtime *owner);
    void *context;
} cg_character_pickup_search_context;

typedef enum {
    CG_PET_PICKUP_OTHER_OWNER,
    CG_PET_PICKUP_FULL,
    CG_PET_PICKUP_LEVEL,
    CG_PET_PICKUP_NAMED,
    CG_PET_PICKUP_RESTRICTED
} cg_character_pet_pickup_rejection;

typedef struct {
    int32_t limit_units;
    void (*effect)(void *context, cg_character_runtime *owner, const int32_t values[2]);
    void (*owner_updated)(void *context, uint32_t mask);
    void (*object_removed)(void *context, const cg_map_object *object);
    void (*object_updated)(void *context, const cg_map_object *object);
    void (*completed)(void *context, cg_character_runtime *owner, int32_t amount);
    void *context;
} cg_character_gold_pickup_context;

typedef struct {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    int32_t limit_units;
    uint32_t current_time;
    const cg_character_item *(*item)(void *context, int number);
    void (*placed)(void *context, cg_character_runtime *owner, const cg_map_object *object, int32_t amount);
    void (*object_updated)(void *context, const cg_map_object *object);
    void (*effect)(void *context, cg_character_runtime *owner, const int32_t values[2]);
    void (*owner_updated)(void *context, uint32_t mask);
    void (*rejected)(void *context, cg_character_runtime *owner, int message);
    void (*completed)(void *context, cg_character_runtime *owner, int32_t amount);
    void *context;
    void *notification_context;
} cg_character_gold_drop_context;

typedef struct {
    int32_t delete_time;
    void (*expired)(void *context, const cg_map_object *object);
    void *context;
} cg_character_gold_watch_context;

typedef struct {
    cg_item_template_random random;
    void (*walk)(void *context, cg_character_pet_slot *pet, int direction);
    void (*action)(void *context, cg_character_pet_slot *pet, int event);
    void *context;
} cg_character_pet_watch_reaction_context;

typedef struct {
    int32_t delete_time;
    const cg_character_pet_watch_reaction_context *reaction;
    void (*expired)(void *context, const cg_character_pet_slot *pet);
    void *context;
} cg_character_pet_watch_expiry_context;

typedef struct {
    const cg_character_item *(*item)(void *context, int number);
    void (*object_assigned)(void *context, int number, int object_number);
    void (*object_updated)(void *context, const cg_map_object *object);
    void *context;
    void *notification_context;
} cg_character_item_ground_context;

typedef struct {
    uint32_t delete_time;
    size_t scan_characters;
    int maximum_items;
    const cg_character_item *(*item)(void *context, int number);
    void (*released)(void *context, int number);
    void (*expired)(void *context, const cg_character_item *item, const cg_map_object *object);
    void (*deleted_by_watch)(void *context, const cg_character_item *item,
                                const cg_character_runtime *watcher);
    /* Resolves the floor to a house before applying key cleanup. */
    void (*house_key_expired)(void *context, int group, int floor);
    void *context;
} cg_character_item_watch_context;

typedef struct {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    const cg_house_rooms *rooms;
    const cg_character_item *(*item)(void *context, int number);
    int (*character_drop)(void *context, int character_number, int item_number);
    void *context;
} cg_character_item_drop_position_context;

struct cg_character_pet_mail_drop_context {
    const cg_character_item_drop_position_context *position;
    const cg_character_item_ground_context *ground;
    uint32_t current_time;
    void (*on_drop)(void *context, cg_character_pet_slot *pet, int item_number);
    void (*deleting)(void *context, cg_character_pet_slot *pet, const cg_character_item *item);
    void (*recalculate)(void *context, cg_character_pet_slot *pet);
    void (*audit)(void *context, const cg_character_pet_slot *pet, int item_id, int x, int y);
    void (*effect)(void *context, const cg_character_pet_slot *pet, int object_number);
    void *context;
    const cg_localized_messages *messages;
    cg_item_template_random random;
    void *random_context;
};

int cg_character_pool_drop_mail_attachment(cg_character_pool *pool, int pet_number,
                                            const cg_character_pet_mail_drop_context *context);

typedef struct {
    const cg_character_item_drop_position_context *position;
    const cg_character_item_ground_context *ground;
    uint32_t current_time;
    int (*number)(void *context, const cg_character_runtime *owner, int slot);
    void (*unequip)(void *context, cg_character_runtime *owner, int slot);
    void (*on_drop)(void *context, cg_character_runtime *owner, int slot, int number);
    void (*deleting)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    /* Copy the borrowed data into ground storage, or release the runtime number when deleted. */
    void (*detached)(void *context, cg_character_runtime *owner, int number,
                        const cg_character_inventory_entry *item, int object_number, int deleted);
    /* Returns whether the recalculation changed the owner's appearance. */
    int (*recalculate)(void *context, cg_character_runtime *owner);
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    void (*owner_updated)(void *context, cg_character_runtime *owner);
    int (*dismount)(void *context, cg_character_runtime *owner);
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*effect)(void *context, cg_character_runtime *owner, const int32_t values[2]);
    void (*rejected)(void *context, cg_character_runtime *owner, int reason);
    void (*completed)(void *context, cg_character_runtime *owner, int slot, int number, int deleted);
    void *context;
    void *notification_context;
    const cg_localized_messages *messages;
    cg_item_template_random random;
    void *random_context;
} cg_character_item_drop_context;

typedef struct {
    int maximum_items;
    cg_character_inventory_entry *(*item)(void *context, int number);
    /* Return 1 to proceed, 0 to skip the cell, -1 to finish without picking up. */
    int (*before)(void *context, cg_character_runtime *owner, int number);
    /* Rebind the runtime number to the carried slot and clear its ground-object reference. */
    void (*attached)(void *context, cg_character_runtime *owner, int slot, int number);
    void (*after)(void *context, cg_character_runtime *owner, int slot, int number);
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*effect)(void *context, cg_character_runtime *owner, const int32_t values[2]);
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*owner_updated)(void *context, cg_character_runtime *owner);
    void (*object_removed)(void *context, const cg_map_object *object);
    void (*full)(void *context, cg_character_runtime *owner);
    void (*collected)(void *context, cg_character_runtime *owner, int slot, int number);
    void (*completed)(void *context, cg_character_runtime *owner, int slot, int number);
    void (*displayed)(void *context, const cg_map_object *object);
    void *context;
    void *notification_context;
    const struct cg_character_box_open_context *boxes;
} cg_character_item_pickup_context;

typedef struct {
    const cg_character_pet_pickup_context *pet;
    const cg_character_gold_pickup_context *gold;
    const cg_character_item_pickup_context *item;
    int (*other)(void *context, cg_character_runtime *owner, const cg_map_object *object);
    void (*rejected)(void *context, cg_character_runtime *owner, const cg_character_pet_slot *pet,
                        cg_character_pet_pickup_rejection reason);
    void (*turned)(void *context, cg_character_runtime *owner);
    void *context;
    void *notification_context;
} cg_character_pickup_context;

typedef struct {
    const cg_character_stat_tables *stats;
    const cg_job_table *jobs;
    const cg_suit_table *suits;
    const cg_skill_table *skills;
    const cg_skill_group_table *groups;
    const cg_character_suit_limits *limits;
    int (*extended_rank)(void *context, int job_index, int type);
    void *context;
    const cg_character_skill_option_context *riding_options;
} cg_character_login_calculation_context;

typedef enum {
    CG_CHARACTER_RIDING_NO_EQUIPMENT,
    CG_CHARACTER_RIDING_NO_PET,
    CG_CHARACTER_RIDING_NO_PET_SKILL,
    CG_CHARACTER_RIDING_NO_IMAGE,
    CG_CHARACTER_RIDING_BUSY
} cg_character_riding_rejection;

typedef struct {
    const cg_character_login_calculation_context *calculation;
    const cg_character_pet_mount_context *mount;
    const cg_character_pet_dismount_context *dismount;
    int (*cost)(void *context, cg_character_runtime *owner, int tech_id, int32_t *amount);
    void (*rejected)(void *context, cg_character_runtime *owner, cg_character_riding_rejection reason);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*party_updated)(void *context, cg_character_runtime *owner);
    void *context;
} cg_character_riding_skill_context;

typedef struct {
    const cg_skill_table *skills;
    const cg_tech_table *techs;
    const cg_suit_table *suits;
    int tech_limit;
    cg_item_template_random random;
    int (*available)(void *context, const cg_tech_record *tech);
    int (*invoke)(void *context, cg_character_runtime *owner, const cg_tech_record *tech, int argument);
    void *context;
    const cg_character_riding_skill_context *riding;
} cg_character_suit_skill_context;

typedef struct cg_character_gather_execution_context cg_character_gather_execution_context;
typedef struct cg_character_recipe_execution_context cg_character_recipe_execution_context;
typedef struct cg_character_judge_execution_context cg_character_judge_execution_context;
typedef struct cg_character_judge_execution_context cg_character_item_work_execution_context;

typedef struct {
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_tech_table *techs;
    const cg_character_suit_skill_context *suits;
    int (*invoke)(void *context, cg_character_runtime *owner, int skill_slot, int tech_slot,
                    int target, const cg_tech_record *tech, const char *argument);
    void *context;
    const cg_character_riding_skill_context *riding;
    const cg_character_recipe_execution_context *recipe;
    const cg_character_judge_execution_context *judge;
    const cg_character_item_work_execution_context *repair;
    const cg_character_item_work_execution_context *mark;
    const cg_character_gather_execution_context *gather;
} cg_character_skill_execution_context;

typedef struct {
    const cg_character_login_position_context *position;
    uint32_t retry_window;
    int32_t fever_hours;
    int house_item_floor;
    cg_map_object *house_saved_objects;
    size_t *house_saved_count;
    const cg_character_item_drop_context *drop;
    const struct cg_character_party_leave_context *party;
    const cg_character_pet_state_context *pets;
} cg_character_logout_context;

typedef struct {
    const cg_title_names *titles;
    const cg_head_gear_table *head_gear;
    int head_mode;
    const char *guild_name;
    const char *guild_title;
    int32_t extra_flags;
    const char *extra;
} cg_character_object_context;

typedef struct {
    cg_character_pool *pool;
    cg_character_object_context appearance;
    int (*configure)(void *context, const cg_character_runtime *character,
                        cg_character_object_context *out);
    const cg_character_item *(*item)(void *context, int number);
    int (*extended_image)(void *context, int type, int *image);
    int (*other)(void *context, const cg_character_login_state *viewer,
                    const cg_map_object *object, char *output, size_t capacity);
    void *context;
} cg_character_world_display;

int cg_character_npc_object_record(const cg_character_runtime *npc, const cg_map_object *object,
                                   char *output, size_t capacity);
int cg_character_pool_object_display(void *context, const cg_character_login_state *viewer,
                                    const cg_map_object *object, char *output, size_t capacity);

/* Caller synchronizes access; the object pool and borrowed bundles outlive their entries. */
int cg_character_pool_create(size_t capacity, cg_map_objects *objects, cg_character_pool **out);
/* Native numbering: players, pets, then NPCs/monsters; player and other queues are separate. */
int cg_character_pool_create_partitioned(size_t players, size_t pets, size_t npcs,
                                            cg_map_objects *objects, cg_character_pool **out);
size_t cg_character_pool_pet_number_base(const cg_character_pool *pool);
size_t cg_character_pool_other_capacity(const cg_character_pool *pool);
size_t cg_character_pool_other_used(const cg_character_pool *pool);
size_t cg_character_pool_other_number_base(const cg_character_pool *pool);
/* Reserve an inactive slot from the NPC/monster queue; 1 reserved, 0 exhausted, -1 invalid. */
int cg_character_pool_reserve_other(cg_character_pool *pool, int *number);
int cg_character_pool_release_other(cg_character_pool *pool, int number);
/* Copies the binding once; the item pool, context and slot arrays remain borrowed. */
int cg_character_pool_bind_item_access(cg_character_pool *pool, const cg_character_item_access *access);
/* Configure pet numbers first, then bind before loading; the item pool remains borrowed. */
int cg_character_pool_bind_item_pool(cg_character_pool *pool, cg_item_pool *items);
/* Legacy pools place pets after all character slots; partitioned pools set the base at creation. */
int cg_character_pool_configure_pet_numbers(cg_character_pool *pool, size_t capacity);

typedef struct {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    const cg_character_stat_tables *stats;
    const cg_suit_table *suits;
    const cg_character_suit_limits *limits;
} cg_character_ground_pet_restore_context;

int cg_character_pool_load_house_pets(cg_character_pool *pool, int number);
int cg_character_pool_restore_house_pets(cg_character_pool *pool, int number, int floor, uint32_t now,
                                    const cg_character_ground_pet_restore_context *context,
                                    void (*restored)(void *, const cg_map_object *), void *notification_context);
int cg_character_pool_restore_ground_pet(cg_character_pool *pool, const cg_character_pet_ground_record *record,
                                            const cg_character_ground_pet_restore_context *context);
int cg_character_pool_ground_pet_record(cg_character_pool *pool, int pet_number,
                                            cg_character_pet_ground_record *out);

int cg_character_pool_restore_ground_pet_text(cg_character_pool *pool, const char *text,
                                                const cg_character_pet *defaults,
                                                const cg_character_ground_pet_restore_context *context);
int cg_character_pool_export_ground_pets(cg_character_pool *pool, int guild,
                                            int (*emit)(void *context, const char *text, size_t length),
                                            void *context);

size_t cg_character_pool_capacity(const cg_character_pool *pool);
void cg_character_pool_player_usage(const cg_character_pool *pool, size_t *used, size_t *capacity);
int cg_character_pool_uses_objects(const cg_character_pool *pool, const cg_map_objects *objects);
size_t cg_character_pool_pet_capacity(const cg_character_pool *pool);
size_t cg_character_pool_pet_used(const cg_character_pool *pool);
int cg_character_pool_carried_pet_free_slots(const cg_character_pool *pool, int number);
int cg_character_pool_pet_number(void *context, const cg_character_runtime *owner, int slot);
/* Releases detached data and its managed number; carried pets must be detached first. */
int cg_character_pool_free_detached_pet(cg_character_pool *pool, cg_character_pet_slot *pet);
/* Success transfers detached data into the pool without allocating another number. */
int cg_character_pool_store_pet(cg_character_pool *pool, cg_character_pet_slot *pet);
/* Returns the pet number, or -1 without changing the carried slot. */
int cg_character_pool_store_carried_pet(cg_character_pool *pool, int owner_number, int slot);
cg_character_pet_slot *cg_character_pool_pet(const cg_character_pool *pool, int owner_number, int bank, int slot);
cg_character_pet_slot *cg_character_pool_pet_by_number(cg_character_pool *pool, int number);
cg_character_inventory_entry *cg_character_pool_pet_mail_attachment(cg_character_pool *pool, int pet_number);
int cg_character_pool_set_pet_mail_attachment(cg_character_pool *pool, int pet_number, int item_number);
cg_character_runtime *cg_character_pool_pet_owner(cg_character_pool *pool, int number);
const cg_character_pet_slot *cg_character_pool_get_pet(const cg_character_pool *pool, int number);
/* Returns the carried slot, or -1; preserves runtime state for operation-specific cleanup. */
int cg_character_pool_attach_pet(cg_character_pool *pool, int owner_number, int pet_number);
/* Candidate object comes from the pickup cell search; returns the carried slot, or -1. */
int cg_character_pool_pickup_pet(cg_character_pool *pool, int owner_number, int object_number,
                                    const cg_character_pet_pickup_context *context);
/* Returns 1 completed, 0 exhausted, -1 invalid; the visitor handles pickup and rejection messages. */
int cg_character_pool_pickup_search(cg_character_pool *pool, int owner_number, int32_t direction,
                                    const cg_character_pickup_search_context *context);
int cg_character_pool_pickup(cg_character_pool *pool, int owner_number, int32_t direction,
                                    const cg_character_pickup_context *context);
/* Returns 1 processed (including zero pickup), 0 invalid gold amount, -1 invalid context. */
int cg_character_pool_pickup_gold(cg_character_pool *pool, int owner_number, int object_number,
                                    const cg_character_gold_pickup_context *context);
/* Returns 1 dropped, 0 rejected or allocation failed, -1 invalid configuration. */
int cg_character_pool_drop_gold(cg_character_pool *pool, int owner_number, int32_t amount,
                                    const cg_character_gold_drop_context *context);
/* Returns 1 pickup allowed, 0 intercepted, -1 invalid; changed denotes a new display. */
int cg_character_pool_pickup_show_window(cg_character_pool *pool, int owner_number, cg_character_item *item,
                                            int maximum_items, int *changed);
/* Visitor result: 1 finished, 0 continue, -1 next cell, -2 invalid configuration. */
int cg_character_pool_dig_item(cg_character_pool *pool, int owner_number, int object_number,
                                    const cg_character_item_pickup_context *context);
int cg_character_pool_pickup_item(cg_character_pool *pool, int owner_number, int object_number,
                                    const cg_character_item_pickup_context *context);
/* Returns the object number or -1; a valid item's assignment callback also receives creation failure. */
int cg_character_pool_place_item(cg_character_pool *pool, int item_number, unsigned group, int floor,
                                    int x, int y, uint32_t current_time,
                                    const cg_character_item_ground_context *context);
int cg_character_pool_watch_pet(cg_character_pool *pool, int object_number, int watcher_object,
                                    int event, int32_t current_time, const cg_character_pet_watch_expiry_context *context);
int cg_character_pool_expire_watched_pet(cg_character_pool *pool, int object_number, int watcher_object,
                                    int32_t current_time, const cg_character_pet_watch_expiry_context *context);
int cg_character_pool_watch_gold(cg_character_pool *pool, int object_number, int32_t current_time,
                                    const cg_character_gold_watch_context *context);
int cg_character_pool_watch_item(cg_character_pool *pool, int object_number, int watcher_object,
                                    uint32_t current_time, const cg_character_item_watch_context *context);
/* Returns 1 found, 0 blocked, -1 handled, -2 invalid configuration, -3 house limit reached. */
int cg_character_pool_item_drop_position(cg_character_pool *pool, int owner_number, int item_number,
                                    const cg_character_item_drop_position_context *context, int *x, int *y);
/* Returns 1 completed, 0 rejected, -1 invalid configuration. Earlier unequip callbacks may remain. */
int cg_character_pool_bury_item(cg_character_pool *pool, int owner_number, int slot,
                                    const cg_character_item_drop_context *context);
int cg_character_pool_drop_item(cg_character_pool *pool, int owner_number, int slot,
                                    const cg_character_item_drop_context *context);
int cg_character_pool_release_stored_pet(cg_character_pool *pool, int pet_number);
int cg_character_pool_release_ground_pet(cg_character_pool *pool, int pet_number);
void cg_character_pool_free(cg_character_pool *pool);
int cg_character_pool_get_event(cg_character_pool *pool, int number, int current, int event);
int cg_character_pool_set_event(cg_character_pool *pool, int number, int current, int event, int value);
int cg_character_pool_acquire(cg_character_pool *pool, const cg_character_bundle *bundle);
/* The NPC table must outlive the spawned entity. */
int cg_character_pool_spawn_npc(cg_character_pool *pool, const cg_npc_record *definition);
int cg_character_pool_spawn_warp(cg_character_pool *pool, const cg_npc_record *definition,
                                    cg_map_registry *maps, uint32_t current_time);
int cg_character_pool_npc_event(void *context, int number, int *kind, int *event);
int cg_character_pool_spawn_stand_enemy(cg_character_pool *pool, const cg_npc_record *definition);
int cg_character_pool_spawn_mine_master(cg_character_pool *pool, const cg_npc_record *definition,
                                          uint32_t current_time);
int cg_character_pool_spawn_boss_box(cg_character_pool *pool, const cg_npc_record *definition);
int cg_character_pool_spawn_pilot(cg_character_pool *pool, const cg_npc_record *definition);
int cg_character_pool_pilot_plan(cg_character_pool *pool, int owner_number,
                                    const cg_npc_pilot_config *config, int maximum_items,
                                    cg_npc_pilot_party_plan *out);
int cg_character_pool_release(cg_character_pool *pool, int number);
cg_character_runtime *cg_character_pool_get(cg_character_pool *pool, int number);
int cg_character_pool_carried_item_referenced(cg_character_pool *pool, int number, int maximum_items);
int cg_character_pool_player_event_visible(cg_character_pool *pool, int source, int recipient, int event);
typedef struct {
    void (*leader_created)(void *context, cg_character_runtime *leader);
    void (*member_updated)(void *context, cg_character_runtime *recipient, int slot);
    void (*joined)(void *context, cg_character_runtime *recipient, const cg_character_runtime *member);
    void (*sound)(void *context, cg_character_runtime *recipient, int sound);
    void (*roster_updated)(void *context, cg_character_runtime *member);
    void (*appearance_updated)(void *context, cg_character_runtime *member);
    void *context;
} cg_character_party_join_context;

typedef struct {
    int32_t server_number;
    void (*registered)(void *context, cg_character_runtime *owner, int slot);
    void (*updated)(void *context, cg_character_runtime *owner, int slot);
    void (*message)(void *context, cg_character_runtime *owner, int message_id, const char *name);
    void (*action)(void *context, cg_character_runtime *owner, int event);
    void (*sound)(void *context, cg_character_runtime *owner, int sound);
    void *context;
} cg_character_addressbook_exchange_context;

/* Tables are borrowed until the character pool is freed. */
int cg_character_pool_bind_profile_tables(cg_character_pool *pool, cg_profile_table *profile, cg_profile_table *about);
int cg_character_pool_update_profile(cg_character_pool *pool, int number, const int32_t fields[3],
                                        const char *const texts[4]);
int cg_character_pool_set_profile_visibility(cg_character_pool *pool, int number, int32_t value);
int cg_character_pool_register_profile(cg_character_pool *pool, int number);
int cg_character_pool_unregister_profile(cg_character_pool *pool, int number);
int cg_character_pool_close_profile(cg_character_pool *pool, int number,
                                    void (*removed)(void *context, cg_character_runtime *recipient,
                                                        const cg_character_runtime *departing),
                                    void *context);
cg_character_runtime *cg_character_pool_profile_by_index(cg_character_pool *pool, int index);
cg_character_runtime *cg_character_pool_profile_player(cg_character_pool *pool, int index, const char *name);
int cg_character_pool_remove_profile_contact(cg_character_pool *pool, int number, int target,
                                                int *reciprocal_removed);
int cg_character_pool_find_profile_contact(cg_character_pool *pool, int number, int target);
int cg_character_pool_set_profile_contact(cg_character_pool *pool, int number, int target,
                                            int slot, int32_t server_number);
int cg_character_pool_addressbook_candidates(cg_character_pool *pool, int number, size_t *count, int *found);
int cg_character_pool_addressbook_selection(cg_character_pool *pool, int number, int index, int *target);
int cg_character_pool_fill_addressbook(cg_character_pool *pool, int number, int32_t server, uint64_t *registration_order);
int cg_character_pool_addressbook_candidate(cg_character_pool *pool, int number);
int cg_character_pool_exchange_addressbook(cg_character_pool *pool, int number, int target,
                                            const cg_character_addressbook_exchange_context *context);

int cg_character_pool_party_candidates(cg_character_pool *pool, int number, size_t *count, int *found);
int cg_character_pool_party_selection(cg_character_pool *pool, int number, int index, int *target);
int cg_character_pool_duel_candidates(cg_character_pool *pool, int number, size_t *count, int *found);
int cg_character_pool_duel_selection(cg_character_pool *pool, int number, int index, int *target);
int cg_character_pool_join_party(cg_character_pool *pool, int number, int target,
                                    const cg_character_party_join_context *context);
typedef struct cg_character_party_leave_context {
    void (*left)(void *context, cg_character_runtime *member);
    void (*leader_removed)(void *context, cg_character_runtime *leader);
    void (*member_updated)(void *context, cg_character_runtime *recipient, int slot);
    void (*message)(void *context, cg_character_runtime *recipient, int message_id, const char *name);
    void (*sound)(void *context, cg_character_runtime *recipient, int sound);
    void (*appearance_updated)(void *context, cg_character_runtime *member);
    void (*step)(void *context, cg_character_runtime *member, int direction);
    void *context;
} cg_character_party_leave_context;

typedef struct {
    uint32_t current_time;
    int seconds_since_midnight;
    const cg_character_login_daily_context *daily;
    const cg_login_point_table *points;
    cg_login_point_random random;
    void *random_context;
    const cg_character_item_drop_context *drop;
    void (*battle_exit)(void *context, cg_character_runtime *owner);
    void (*fever_updated)(void *context, cg_character_runtime *owner);
    void (*daily_updated)(void *context, cg_character_runtime *owner, int days);
    void (*dismount)(void *context, cg_character_runtime *owner);
    void (*leave_party)(void *context, cg_character_runtime *owner);
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*appearance_updated)(void *context, cg_character_runtime *owner);
    void (*pet_updated)(void *context, cg_character_runtime *owner, int slot, uint32_t mask);
    void (*flags_updated)(void *context, cg_character_runtime *owner, uint32_t flags);
    void (*gold_rank_updated)(void *context, cg_character_runtime *owner);
    void (*save)(void *context, cg_character_runtime *owner);
    void (*move)(void *context, cg_character_runtime *owner, const int32_t destination[4]);
    void *context;
} cg_character_login_gate_context;

int cg_character_pool_login_gate(cg_character_pool *pool, int number,
                                    const cg_character_login_gate_context *context);

int cg_character_pool_leave_party(cg_character_pool *pool, int number, int notify,
                                    const cg_character_party_leave_context *context);
/* Returns 0 allowed, 2 invalid destination, 6 blocked, -1 invalid context; does not commit movement. */
int cg_character_pool_same_party(cg_character_pool *pool, int number, int target);
int cg_character_pool_can_hear(cg_character_pool *pool, int number, int target, int force);

typedef struct {
    char text[512];
    int color;
    int volume;
    int mode;
} cg_character_chat_request;

int cg_character_pool_prepare_chat(cg_character_pool *pool, int number, const char *text,
                                    int color, int volume, int mode, cg_character_chat_request *out);
int cg_character_chat_range(const char *text, int volume);
cg_character_runtime *cg_character_pool_chat_target(cg_character_pool *pool, const char *name);
const cg_character_runtime *cg_character_pool_find_identity(cg_character_pool *pool,
                                                            const char *cdkey, int32_t registration);

typedef struct {
    int (*has_handler)(void *context, const cg_character_runtime *recipient);
    void (*deliver)(void *context, cg_character_runtime *recipient,
                        cg_character_runtime *sender, const cg_character_chat_request *request);
    /* Returns 1 handled, 0 no active battle, -1 invalid configuration. */
    int (*battle)(void *context, cg_character_runtime *sender, const cg_character_chat_request *request,
                    const int excluded[5]);
    void *context;
} cg_character_chat_context;

int cg_character_pool_distribute_chat(cg_character_pool *pool, int number,
                                        const cg_character_chat_request *request,
                                        const cg_character_chat_context *context);
cg_character_runtime *cg_character_pool_party_member(cg_character_pool *pool, int number, int slot);
int cg_character_pool_party_members(cg_character_pool *pool, int number, int members[5]);
/* Returns 1 linked, 2 existing follow removed, 0 rejected, -1 invalid follower. */
int cg_character_pool_follow(cg_character_pool *pool, int number, int target);
int cg_character_pool_item_target(cg_character_pool *pool, int number, int index,
                                    const cg_character_item_target_context *context, cg_character_item_target *out);
int cg_character_pool_apply_item_effects(cg_character_pool *pool, int number,
                                        const cg_character_item_field_values *effects, int32_t actual[7]);
int cg_character_pool_apply_riding_stats(cg_character_pool *pool, int number, int pet_slot,
                                        const cg_tech_table *techs, const cg_character_skill_option_context *options);
/* Returns 1 allowed, 2 while the previous food effect remains active, or 0 invalid. */
int cg_character_pool_prepare_food(cg_character_pool *pool, int number, const cg_character_item *item,
                                    int32_t current_time);
int cg_character_pool_select_item_target(cg_character_pool *pool, int number, int index,
                                            const cg_character_item_target_context *context);
int cg_character_pool_build_item_targets(cg_character_pool *pool, int number, int mode, int tech_type,
                                            const cg_character_item_target_context *context,
                                            size_t *party_count, size_t *count);
int cg_character_pool_pet_walk_step(const cg_character_pet_walk_step_context *context,
                                    cg_character_pet_slot *pet, int direction);
int cg_character_pool_prepare_pet_step(cg_character_pool *pool, int number, int direction,
                                    const cg_character_walk_context *context, cg_character_walk_plan *out);
int cg_character_pool_commit_pet_step(cg_character_pool *pool, int number, const cg_character_walk_plan *plan);
int cg_character_pool_prepare_step(cg_character_pool *pool, int number, int direction,
                                    const cg_character_walk_context *context, cg_character_walk_plan *out);
/* Commits a successful adjacent plan; returns 1 committed, 0 stale/rejected, -1 object movement failed. */
int cg_character_pool_commit_step(cg_character_pool *pool, int number, const cg_character_walk_plan *plan);
/* Dispatches current-cell touches, then clears the action only for result 0; accepts results 0 and 6. */
int cg_character_pool_step_touch(cg_character_pool *pool, int number, int result,
                                    const cg_character_walk_context *context);
int cg_character_pool_interact(cg_character_pool *pool, int number, int direction,
                                const cg_character_walk_context *context);
int cg_character_pool_blocked_step(cg_character_pool *pool, int number,
                                    const cg_character_walk_plan *plan, const cg_character_walk_context *context);
int cg_character_pool_walk_timers(cg_character_pool *pool, int number,
                                    const cg_character_walk_effect_context *context);
int cg_character_pool_walk_ride(cg_character_pool *pool, int number,
                                const cg_character_walk_effect_context *context);
int cg_character_pool_walk_area(cg_character_pool *pool, int number, unsigned group, int floor,
                                int x, int y, int eligible, const cg_character_walk_area_context *context);
int cg_character_pool_walk_step(const cg_character_walk_step_context *context,
                                cg_character_runtime *owner, int direction, int action);
int cg_character_pool_set_walk_commands(cg_character_pool *pool, int number, const char *commands);
/* Returns 1 with the front command, 0 empty, -1 invalid; direction is masked to 0..7. */
int cg_character_pool_walk_command(cg_character_pool *pool, int number, int *direction, int *action);
int cg_character_pool_pop_walk_command(cg_character_pool *pool, int number);
int cg_character_pool_follow_linked_walk(cg_character_pool *pool, int number, int x, int y,
                                            const cg_character_walk_queue_context *context);
int cg_character_pool_execute_walk(cg_character_pool *pool, int number,
                                    const cg_character_walk_queue_context *context);
int cg_character_pool_walk_due(cg_character_pool *pool, int number, const int32_t current_time[2]);
int cg_character_pool_tick_walk(cg_character_pool *pool, const cg_character_walk_queue_context *context);
int cg_character_pool_tick_handlers(cg_character_pool *pool, int number, const int32_t current_time[2],
                                    const cg_character_tick_context *context);
int cg_character_pool_verify_walk(cg_character_pool *pool, int number, int32_t x, int32_t y,
                                    const cg_character_walk_queue_context *context);
int cg_character_pool_receive_walk(cg_character_pool *pool, int number, int32_t x, int32_t y,
                                    const char *commands, int projected,
                                    const cg_character_walk_queue_context *context);
const cg_character_runtime *cg_character_pool_find_cdkey(const cg_character_pool *pool,
                                                        const char *cdkey, int except);
int cg_character_pool_place(cg_character_pool *pool, int number,
                            const cg_character_login_position_context *context, int blocked);
int cg_character_pool_unplace(cg_character_pool *pool, int number);
/* Moves an existing object with its character; destination is group, floor, x, y. */
int cg_character_pool_relocate(cg_character_pool *pool, int number, const int32_t destination[4]);
typedef struct {
    /* read: 1 present, 0 absent, negative failure; write: 1 stored. */
    int (*read)(void *context, cg_character_runtime *owner, const char *key, uint32_t *value);
    int (*write)(void *context, cg_character_runtime *owner, const char *key, uint32_t value);
    void *context;
} cg_character_recipe_extension_context;

int cg_character_pool_learn_extended_recipe(void *context, cg_character_runtime *owner, int id);
int cg_character_pool_refresh_skill_techs(cg_character_pool *pool, int number,
                                            const cg_skill_table *definitions, const cg_job_table *jobs,
                                            const cg_tech_table *techs,
                                            int (*extended_recipe)(void *context, cg_character_runtime *owner, int id),
                                            int (*updated)(void *context, cg_character_runtime *owner, int slot),
                                            void *context);
int cg_character_pool_load_skills(cg_character_pool *pool, int number, int slot_limit,
                                    const cg_skill_table *definitions, const cg_job_table *jobs,
                                    const cg_skill_exp_table *experience,
                                    const cg_tech_table *techs, int tech_limit);
int cg_character_pool_load_inventory(cg_character_pool *pool, int number, int maximum_items);
int cg_character_pool_initialize_inventory(cg_character_pool *pool, int number, int bank,
                                            const cg_character_item_factory *factory);
int cg_character_pool_load_storage2_inventory(cg_character_pool *pool, int number);
int cg_character_pool_restore_house_items(cg_character_pool *pool, int number, int floor,
                                          uint32_t now, const cg_character_item_ground_context *ground);
cg_character_inventory_entry *cg_character_pool_storage2_item(cg_character_pool *pool, int number, int slot);
int cg_character_pool_load_bank_inventory(cg_character_pool *pool, int number, int maximum_items);
int cg_character_pool_load_bank_pets(cg_character_pool *pool, int number, int maximum_pets);
int cg_character_pool_recalculate_bank_pets(cg_character_pool *pool, int number,
                                            const cg_character_stat_tables *stats,
                                            const cg_suit_table *suits, const cg_character_suit_limits *limits,
                                            const cg_character_pet_loyalty_context *loyalty);
int cg_character_pool_exchange_bank_pets(cg_character_pool *pool, int number, int carried, int bank);
int cg_character_pool_move_bank_pet(cg_character_pool *pool, int number, int source_bank, int source,
                                    int destination_bank, int destination, const cg_character_bank_pet_context *context);
int cg_character_pool_exchange_bank_slots(cg_character_pool *pool, int number, int carried, int bank);
int cg_character_pool_move_bank_item(cg_character_pool *pool, int number, int source_bank, int source,
                                        int destination_bank, int destination, int32_t quantity,
                                        const cg_character_bank_item_context *context);
/* Negative means empty or unavailable; zero is an occupied unmanaged slot. */
int cg_character_pool_pack_backpack(cg_character_pool *pool, int number, int limit);
int cg_character_pool_inventory_number(cg_character_pool *pool, int number, int bank, int slot);
cg_character_inventory_entry *cg_character_pool_inventory_item(cg_character_pool *pool, int number,
                                                                int bank, int slot);
cg_character_inventory_entry *cg_character_pool_pet_equipment_item(cg_character_pool *pool, int number,
                                                                    int bank, int pet_slot, int slot);
int cg_character_pool_pet_equipment_storage(cg_character_pool *pool, int number,
                                            cg_item_pool **items, cg_item_equipment_owner owners[6]);
int cg_character_pool_add_inventory(cg_character_pool *pool, int number, int maximum_items,
                                    cg_character_inventory_entry *item);
/* Borrowed; owned by the caller that configured the item binding. */
cg_item_pool *cg_character_pool_items(cg_character_pool *pool);
int cg_character_pool_attach_inventory(cg_character_pool *pool, int number, int slot, int item_number);
typedef struct {
    const cg_item_catalog *catalog;
    const cg_character_item_factory *factory;
    cg_item_template_random random;
    void *random_context;
    uint32_t current_time;
    int maximum_items;
    int32_t maximum_gold;
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*item_awarded)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    void (*gold_awarded)(void *context, cg_character_runtime *owner, int32_t amount);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void *context;
} cg_character_box_loot_context;

int cg_character_pool_box_loot(cg_character_pool *pool, const int *members, size_t count,
                                int box_id, int32_t rank, const cg_character_box_loot_context *context);

typedef struct cg_character_box_open_context {
    const cg_character_box_loot_context *loot;
    void (*opened)(void *context, cg_character_runtime *owner, int encounter);
    void (*encounter)(void *context, cg_character_runtime *leader, int kind);
    /* Resolves dungeon floors to their box sequence before decrementing the count. */
    void (*released)(void *context, int group, int floor);
    void (*object_removed)(void *context, const cg_map_object *object);
    void *context;
    cg_item_box_runtime *runtime;
    const cg_map_registry *maps;
    const cg_dungeon_config_table *configs;
} cg_character_box_open_context;

int cg_character_pool_open_box(cg_character_pool *pool, int number, int item_number,
                                const cg_character_box_open_context *context);

typedef struct cg_character_key_use_context {
    const cg_character_box_open_context *boxes;
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    /* Native NPC work values: box id, bound key id, opened flag. */
    int (*npc_box)(void *context, const cg_character_runtime *npc, int32_t values[3]);
    void (*npc_open)(void *context, cg_character_runtime *npc, cg_character_runtime *owner);
    void (*rejected)(void *context, cg_character_runtime *owner, int message_id);
    void *context;
} cg_character_key_use_context;

int cg_character_pool_use_key(cg_character_pool *pool, int number, int slot,
                                const cg_character_key_use_context *context);

int cg_character_pool_use_bomb_attack(cg_character_pool *pool, int number, int slot,
                                        void (*encounter)(void *context, cg_character_runtime *target, int kind),
                                        void *context);

typedef struct {
    void (*recorded)(void *context, cg_character_runtime *owner, const cg_character_item *item, int32_t quantity);
    void (*destroyed)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    void (*updated)(void *context, cg_character_runtime *owner, int slot);
    void *context;
} cg_character_recipe_consumption_context;

typedef struct {
    void (*audited)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    void (*exhausted)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    void (*updated)(void *context, cg_character_runtime *owner, int slot);
    void *context;
} cg_character_cooking_equipment_context;

typedef struct {
    const cg_tech_area_table *areas;
    const cg_item_template_table *templates;
    int maximum_items;
    cg_item_template_random random;
    void *random_context;
} cg_character_gather_selection_context;

/* Returns 0 for no eligible output, 1 for selection, 2 for a failed roll, or negative for invalid input. */
int cg_character_pool_select_gather_item(cg_character_pool *pool, int number, int skill_id,
                                            int level, int kind, int32_t reduction, int pet_assisted,
                                            const cg_character_gather_selection_context *context, int *item_id);

int cg_character_pool_use_cooking_equipment(cg_character_pool *pool, int number, int maximum_items,
                                                const cg_character_cooking_equipment_context *context, int *reduced);

typedef struct {
    int materials[5];
    int slots[5];
    size_t count;
    int extra_number;
    int extra_slot;
} cg_character_recipe_selection;

typedef struct {
    const cg_item_recipes *recipes;
    const cg_item_template_table *templates;
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_tech_table *techs;
    const cg_rebirth_table *rebirth;
    const cg_character_cooking_equipment_context *cooking;
    int maximum_items;
    int32_t maximum_level;
    int32_t fever_hours;
    uint32_t current_time;
    cg_item_template_random random;
    void *random_context;
    void (*fever_updated)(void *context, cg_character_runtime *owner);
    void (*no_space)(void *context, cg_character_runtime *owner);
    int speed_check_enabled;
    int speed_block;
    int (*too_fast)(void *context, cg_character_runtime *owner);
    void *speed_context;
    void *context;
} cg_character_recipe_prepare_context;

typedef struct {
    const cg_item_recipe *recipe;
    int recipe_index;
    int immediate_rejection;
    int skill_id;
    int32_t level;
    int32_t rank;
    int32_t cost;
    cg_character_recipe_selection selection;
    int destination;
} cg_character_recipe_preparation;

typedef struct {
    const cg_character_login_calculation_context *calculation;
    const cg_rebirth_table *rebirth;
    const cg_character_cooking_equipment_context *cooking;
    int maximum_items;
    int level_limit_enabled;
    cg_item_template_random random;
    void *random_context;
    void (*exhausted)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*pet_updated)(void *context, cg_character_runtime *owner, int slot, uint32_t mask);
    void *context;
} cg_character_recipe_pet_context;

int cg_character_pool_apply_cooking_equipment(cg_character_pool *pool, int number, int product_number,
                                                int maximum_items,
                                                const cg_character_cooking_equipment_context *context);
int cg_character_pool_recipe_attributes(cg_character_pool *pool, int number, int skill_id,
                                        const cg_rebirth_table *rebirth, cg_item_template_random random,
                                        void *random_context, int32_t attributes[3]);
int cg_character_pool_recipe_rebirth_product(cg_character_pool *pool, int number, int product_number,
                                                int skill_id, const cg_rebirth_table *rebirth,
                                                cg_item_template_random random, void *random_context);
int cg_character_pool_recipe_pet_bonus(cg_character_pool *pool, int number, int product_number, int32_t rank,
                                        int skill_id,
                                        const cg_character_recipe_pet_context *context);
typedef struct {
    const cg_character_login_calculation_context *calculation;
    int level_limit_enabled;
    cg_item_template_random random;
    void *random_context;
    void (*exhausted)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*pet_updated)(void *context, cg_character_runtime *owner, int slot, uint32_t mask);
    void *context;
} cg_character_work_pet_context;

typedef struct {
    int maximum_items;
    int32_t injury_threshold;
    cg_item_template_random random;
    void *random_context;
    void (*protection_used)(void *context, cg_character_runtime *owner, const cg_character_item *item, int broken);
    void (*protection_broken)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*parameters_updated)(void *context, cg_character_runtime *owner);
    void (*injured)(void *context, cg_character_runtime *owner);
    void (*injury_updated)(void *context, cg_character_runtime *owner);
    void (*restored)(void *context, cg_character_runtime *owner, const cg_character_item *item, int32_t amount);
    void *context;
} cg_character_gather_settlement_context;

int cg_character_pool_gather_injury(cg_character_pool *pool, int number, int32_t level,
                                    const cg_character_gather_settlement_context *context);
int cg_character_pool_gather_consume_mp(cg_character_pool *pool, int number, int32_t cost,
                                        const cg_character_gather_settlement_context *context);

int cg_character_pool_gather_pet(cg_character_pool *pool, int number,
                                    const cg_character_login_calculation_context *context,
                                    int level_limit_enabled, int *selected);
int cg_character_pool_store_gather_item(cg_character_pool *pool, int number, int item_number, int maximum_items,
                                        void (*updated)(void *, cg_character_runtime *, int), void *context);
int cg_character_pool_apply_gather_pet(cg_character_pool *pool, int number, int item_number, int selected,
                                        const cg_character_work_pet_context *context, int *assisted);

typedef enum {
    CG_CHARACTER_JUDGE_READY,
    CG_CHARACTER_JUDGE_INVALID_SKILL,
    CG_CHARACTER_JUDGE_UNAVAILABLE,
    CG_CHARACTER_JUDGE_NO_ITEM,
    CG_CHARACTER_JUDGE_IDENTIFIED,
    CG_CHARACTER_JUDGE_NO_FEVER,
    CG_CHARACTER_JUDGE_NO_MP,
    CG_CHARACTER_JUDGE_TOO_FAST,
    CG_CHARACTER_ITEM_WORK_UNIDENTIFIED,
    CG_CHARACTER_ITEM_WORK_UNREPAIRABLE,
    CG_CHARACTER_ITEM_WORK_WRONG_TYPE,
    CG_CHARACTER_ITEM_WORK_FULL_DURABILITY,
    CG_CHARACTER_ITEM_WORK_OTHER_OWNER,
    CG_CHARACTER_ITEM_WORK_STACKABLE,
    CG_CHARACTER_GATHER_NO_SPACE
} cg_character_judge_rejection;

typedef struct {
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_rebirth_table *rebirth;
    int32_t maximum_level;
    uint32_t current_time;
    int32_t fever_hours;
    cg_item_template_random random;
    void *random_context;
    int enforce_level;
    int speed_check_enabled;
    int speed_block;
    int (*too_fast)(void *context, cg_character_runtime *owner);
    void *speed_context;
    void (*fever_updated)(void *context, cg_character_runtime *owner);
    void (*rejected)(void *context, cg_character_runtime *owner, cg_character_judge_rejection reason);
    void *context;
    const cg_tech_table *techs;
} cg_character_judge_prepare_context;

typedef struct {
    int skill_id;
    int definition_index;
    int slot;
    int item_number;
    int32_t level;
    int32_t rank;
    int32_t cost;
    cg_character_judge_rejection reason;
    int32_t maximum_durability;
    int32_t current_durability;
} cg_character_judge_preparation;

typedef cg_character_judge_prepare_context cg_character_item_work_prepare_context;
typedef cg_character_judge_preparation cg_character_item_work_preparation;

struct cg_character_judge_execution_context {
    const cg_character_judge_prepare_context *prepare;
    const cg_skill_exp_table *experience;
    const cg_character_recipe_experience_context *gain;
    const cg_item_recipes *recipes;
    const cg_item_template_table *templates;
    const cg_character_work_pet_context *pet;
    int32_t maximum_fame;
    void (*check_titles)(void *context, cg_character_runtime *owner);
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*inventory_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*parameters_updated)(void *context, cg_character_runtime *owner);
    void (*skill_levels_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*skill_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*skill_audited)(void *context, cg_character_runtime *owner, int skill_id,
                            int32_t before, int32_t after, int32_t amount);
    void (*injured)(void *context, cg_character_runtime *owner);
    void (*injury_updated)(void *context, cg_character_runtime *owner);
    void (*party_updated)(void *context, cg_character_runtime *owner);
    void (*bonuses_notified)(void *context, cg_character_runtime *owner, const int32_t bonuses[3]);
    int (*result)(void *context, cg_character_runtime *owner, int32_t success, int32_t type, const char *details);
    void *context;
    void *result_context;
};

struct cg_character_gather_execution_context {
    const cg_character_item_work_execution_context *work;
    const cg_character_gather_selection_context *selection;
    const cg_character_item_factory *factory;
    const cg_character_gather_settlement_context *settlement;
    int speed_check_enabled;
    int (*too_fast)(void *context, cg_character_runtime *owner);
    void *speed_context;
    void (*created)(void *context, cg_character_runtime *owner, int item_id);
    void *context;
};

int cg_character_pool_use_gather(cg_character_pool *pool, int number, int skill_slot, int kind,
                                const cg_character_gather_execution_context *context);

int cg_character_pool_use_mark(cg_character_pool *pool, int number, int skill_slot, int32_t target,
                                const char *text, const cg_character_item_work_execution_context *context);
int cg_character_pool_use_repair(cg_character_pool *pool, int number, int skill_slot, int tech_slot,
                                int32_t target, const cg_character_item_work_execution_context *context);
int cg_character_pool_use_judge(cg_character_pool *pool, int number, int skill_slot, int32_t target,
                                const cg_character_judge_execution_context *context);
int cg_character_pool_prepare_repair(cg_character_pool *pool, int number, int skill_slot, int tech_slot,
                                        int32_t target, const cg_character_item_work_prepare_context *context,
                                        cg_character_item_work_preparation *out);
int cg_character_pool_prepare_judge(cg_character_pool *pool, int number, int skill_slot, int32_t target,
                                    const cg_character_judge_prepare_context *context,
                                    cg_character_judge_preparation *out);
int cg_character_pool_work_pet(cg_character_pool *pool, int number, int32_t rank, int mode,
                                const cg_character_login_calculation_context *context,
                                int level_limit_enabled, int *selected);
int cg_character_pool_judge_pet(cg_character_pool *pool, int number, int item_number,
                                const cg_character_work_pet_context *context);
int cg_character_pool_recipe_pet(cg_character_pool *pool, int number, int32_t rank,
                                    const cg_character_login_calculation_context *context,
                                    int level_limit_enabled, int *selected);
int cg_character_pool_prepare_recipe_request(cg_character_pool *pool, int number, int skill_slot,
                                                const char *argument,
                                                const cg_character_recipe_prepare_context *context,
                                                cg_character_recipe_preparation *out);
int cg_character_pool_prepare_recipe(cg_character_pool *pool, int number, int skill_slot, int recipe_id,
                                        const int32_t slots[], size_t count,
                                        const cg_character_recipe_prepare_context *context,
                                        cg_character_recipe_preparation *out);

int cg_character_pool_check_recipe_materials(cg_character_pool *pool, int number, int maximum_items,
                                                const cg_item_recipe *recipe, const cg_item_template_table *templates,
                                                const int32_t slots[], size_t count,
                                                cg_character_recipe_selection *out, int *destination);
int cg_character_pool_select_recipe_materials(cg_character_pool *pool, int number, int maximum_items,
                                                const int32_t slots[], size_t count,
                                                cg_character_recipe_selection *out);

typedef struct {
    const cg_character_recipe_consumption_context *consumption;
    void (*extra_audited)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    void (*created)(void *context, cg_character_runtime *owner, const cg_character_item *item);
    void *context;
} cg_character_recipe_finish_context;

typedef struct {
    const cg_character_item_factory *factory;
    const cg_character_recipe_material_context *material;
    const cg_character_recipe_pet_context *pet;
    const cg_character_recipe_finish_context *finish;
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_skill_exp_table *experience;
    const cg_character_recipe_experience_context *gain;
    int32_t maximum_fame;
    int32_t fever_hours;
    void (*fever_updated)(void *context, cg_character_runtime *owner);
    void *fever_context;
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*parameters_updated)(void *context, cg_character_runtime *owner);
    void (*skill_levels_updated)(void *context, cg_character_runtime *owner, int slot);
    void (*skill_updated)(void *context, cg_character_runtime *owner, int slot);
    void *context;
    uint32_t current_time;
} cg_character_recipe_production_context;

typedef struct {
    int product_number;
    int failed;
    int32_t experience_amount;
    int32_t experience_before;
    int32_t experience_after;
    int32_t activity;
    int check_titles;
    cg_character_skill_experience_result experience_result;
} cg_character_recipe_production;

typedef struct {
    const cg_skill_table *skills;
    const cg_rebirth_table *rebirth;
    uint32_t current_time;
    int32_t fever_hours;
    int32_t injury_threshold;
    cg_item_template_random random;
    void *random_context;
    const char *materials;
    void (*check_titles)(void *context, cg_character_runtime *owner);
    void (*recalculate)(void *context, cg_character_runtime *owner);
    void (*fever_updated)(void *context, cg_character_runtime *owner);
    void (*parameters_updated)(void *context, cg_character_runtime *owner);
    void (*injured)(void *context, cg_character_runtime *owner);
    void (*injury_updated)(void *context, cg_character_runtime *owner);
    void (*owner_updated)(void *context, cg_character_runtime *owner, uint32_t mask);
    void (*party_updated)(void *context, cg_character_runtime *owner);
    void (*bonuses_notified)(void *context, cg_character_runtime *owner, const int32_t bonuses[3]);
    int (*result)(void *context, cg_character_runtime *owner, int32_t success, int32_t type, const char *details);
    void *context;
    void *result_context;
} cg_character_recipe_completion_context;

struct cg_character_recipe_execution_context {
    const cg_character_recipe_prepare_context *prepare;
    const cg_character_recipe_production_context *production;
    const cg_character_recipe_completion_context *completion;
};

int cg_character_pool_use_recipe(cg_character_pool *pool, int number, int skill_slot, const char *argument,
                                    const cg_character_recipe_execution_context *context);
int cg_character_pool_complete_recipe(cg_character_pool *pool, int number,
                                        const cg_character_recipe_preparation *preparation,
                                        const cg_character_recipe_production *production,
                                        const cg_character_recipe_completion_context *context);
int cg_character_pool_produce_recipe(cg_character_pool *pool, int number, int skill_slot,
                                        const cg_character_recipe_preparation *preparation,
                                        const cg_character_recipe_production_context *context,
                                        cg_character_recipe_production *out);
int cg_character_pool_finish_recipe(cg_character_pool *pool, int number, const cg_item_recipe *recipe,
                                    int product_number, int destination, int extra_number, int extra_slot,
                                    const int materials[], const int slots[], size_t count,
                                    const cg_character_recipe_finish_context *context);

int cg_character_pool_consume_recipe(cg_character_pool *pool, int number, const cg_item_recipe *recipe,
                                    const int materials[], const int slots[], size_t count,
                                    const cg_character_recipe_consumption_context *context);
int cg_character_pool_release_item(cg_character_pool *pool, int item_number);
int cg_character_pool_release_ground_item(cg_character_pool *pool, int object_number);
int cg_character_pool_release_ground_gold(cg_character_pool *pool, int object_number);
int cg_character_pool_move_house_object(cg_character_pool *pool, int object_number, int floor, int x, int y);
const cg_character_pet_slot *cg_character_pool_house_pet_for_save(const cg_character_pool *pool,
                                      const cg_map_object *object, const char *cdkey);
int cg_character_pool_release_saved_house_object(cg_character_pool *pool, const cg_map_object *saved,
                                                  const char *cdkey);
int cg_character_pool_detach_inventory(cg_character_pool *pool, int number, int slot,
                                        cg_character_inventory_entry *out);
int cg_character_pool_expire_inventory(cg_character_pool *pool, int number, int maximum_items,
                                        int32_t current_time, const cg_character_item_expiry_context *context);
int cg_character_pool_consume_field_item(cg_character_pool *pool, int number, int slot, int32_t current_time,
                                            const cg_character_item_consumption_context *context);
int cg_character_pool_consume_battle_item(cg_character_pool *pool, int number, int slot, int32_t current_time,
                                            const cg_character_item_consumption_context *context);
int cg_character_pool_use_field_item_direct(cg_character_pool *pool, int number, int slot, int target_number,
                                            int32_t current_time, const cg_character_item_use_context *context);
int cg_character_pool_use_field_item(cg_character_pool *pool, int number, int slot, int target_index,
                                        int32_t current_time, const cg_character_item_use_context *context);
int cg_character_pool_enable_periodic_item(cg_character_pool *pool, int number, int slot,
                                            const cg_character_periodic_item_context *context);
int cg_character_pool_tick_periodic_item(cg_character_pool *pool, int number, int maximum_items,
                                            int32_t current_time, const cg_character_periodic_item_context *context);
int cg_character_pool_rebuild_suits(cg_character_pool *pool, int number,
                                    const int enabled[8], const cg_suit_table *suits);
int cg_character_pool_prepare_equipment(cg_character_pool *pool, int number,
                                        const cg_job_table *jobs, const cg_suit_table *suits,
                                        const cg_skill_table *skills,
                                        const cg_skill_group_table *groups,
                                        int (*extended_rank)(void *context, int job_index, int type),
                                        void *context);
/* Call after preparing equipment enabled values. */
int cg_character_pool_prepare_head_covers(cg_character_pool *pool, int number,
                                            const cg_head_cover_table *covers,
                                            const cg_head_gear_table *gear, int mode);
/* Returns 1 encoded, 0 hidden, -1 invalid; context supplies current display overrides. */
int cg_character_runtime_object_record(const cg_character_runtime *character,
                                        const cg_map_object *object,
                                        const cg_character_object_context *context,
                                        char *output, size_t capacity, size_t *length);
int cg_character_pool_load_pets(cg_character_pool *pool, int number, uint32_t current_time);
/* Slot sequences stay in place; updated runs for both slots before selected indices change. */
int cg_character_pool_swap_pets(cg_character_pool *pool, int number, int source, int destination,
                                void (*updated)(void *context, int slot), void *context);
/* Returns 1 detached, 0 empty, -1 invalid; caller performs operation-specific selection cleanup. */
int cg_character_pool_detach_pet(cg_character_pool *pool, int number, int slot,
                                    cg_character_pet_slot *out);
/* removed runs before object release; updated runs after the pet state becomes zero. */
int cg_character_pool_recall_pet(cg_character_pool *pool, int number, int slot,
                                    void (*removed)(void *context, const cg_map_object *object),
                                    void (*updated)(void *context, int slot), void *context);
/* Returns 1 allowed, 0 rejected, -1 invalid or missing house data. */
int cg_character_pool_pet_drop_allowed(const cg_character_pool *pool, int owner_number, int slot,
                                    const cg_map_registry *maps, const cg_house_rooms *rooms);
/* Ordinary drop; returns 1 accepted, 0 rejected, -1 missing configuration or allocation failure. */
int cg_character_pool_drop_pet(cg_character_pool *pool, int owner_number, int slot,
                                    const cg_character_pet_drop_context *context);
int cg_character_pool_place_mail_pet(cg_character_pool *pool, int owner_number, int slot,
                                        const cg_character_pet_drop_context *context);
/* Returns 1 processed, -1 invalid; a present mount requires the recalculation callback. */
int cg_character_pool_dismount(cg_character_pool *pool, int owner_number,
                                    const cg_character_pet_dismount_context *context);
int cg_character_pool_mount(cg_character_pool *pool, int owner_number, int slot, int tech_id,
                                const cg_character_pet_mount_context *context);
int cg_character_pool_riding_level(cg_character_pool *pool, int owner_number,
                                    const cg_character_login_calculation_context *context, int *level);
int cg_character_pool_use_riding_skill(cg_character_pool *pool, int owner_number, int tech_id,
                                        const cg_character_riding_skill_context *context);
int cg_character_pool_skill_fp_cost(cg_character_pool *pool, int number, int tech_id,
                                    const cg_skill_table *skills, const cg_tech_table *techs, int32_t *cost);
int cg_character_pool_try_suit_skill(cg_character_pool *pool, int number, int tech_id, int argument,
                                    const cg_character_suit_skill_context *context);
int cg_character_pool_execute_skill(cg_character_pool *pool, int number, int skill_slot, int tech_slot,
                                    int target, const char *argument, const cg_character_skill_execution_context *context);
/* Returns 1 available, 0 blocked, -1 missing lookup configuration. */
int cg_character_pool_pet_drop_cell(const cg_character_pool *pool,
                                    const cg_map_registry *maps, const cg_map_tiles *tiles,
                                    unsigned group, int floor, int x, int y,
                                    const cg_character_item *(*item)(void *context, int number),
                                    void *context);
/* Returns 1 resolved, -1 invalid; native fallback uses the owner's occupied cell. */
int cg_character_pool_pet_drop_position(const cg_character_pool *pool, int owner_number,
                                    const cg_map_registry *maps, const cg_map_tiles *tiles,
                                    const cg_character_item *(*item)(void *context, int number),
                                    void *context, int *x, int *y);
/* Creates the field object only; pet_number comes from the native character-number allocator. */
int cg_character_pool_field_pet(cg_character_pool *pool, int number, int slot, int pet_number,
                                    const cg_map_registry *maps, const cg_map_tiles *tiles,
                                    int (*character_kind)(void *context, int number), void *context,
                                    uint32_t current_time);
int cg_character_pool_reconcile_pet_owners(cg_character_pool *pool, int number,
                                            void (*removed)(void *context, int slot), void *context);
int cg_character_pool_prepare_pet_states(cg_character_pool *pool, int number, const int32_t states[5],
                                        cg_character_pet_state_plan *out);
/* Returns 1 accepted, 0 rejected, -1 placement failed; earlier slot changes can remain on rejection. */
int cg_character_pool_set_pet_states(cg_character_pool *pool, int number, const int32_t states[5],
                                        const cg_character_pet_state_context *context);
/* Returns the carried slot, or -1; source is an already generated enemy. */
int cg_character_pool_create_pet(cg_character_pool *pool, int number,
                                    const cg_character_pet_source *source,
                                    const cg_character_pet_creation_context *creation,
                                    const cg_character_stat_tables *stats,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits);
int cg_character_pool_generate_pet(cg_character_pool *pool, int number, int enemy_index,
                                    int32_t level, int32_t level_range,
                                    const cg_character_pet_source_context *generation,
                                    const cg_character_pet_creation_context *creation,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits);
/* Caller applies logout timers and position changes before serializing. */
int cg_character_runtime_write(const cg_character_runtime *character, uint32_t current_time,
                                cg_character_bundle **out);
/* World cleanup, including item drops, precedes this non-mutating save preparation. */
int cg_character_runtime_logout_write(const cg_character_runtime *character,
                                        const cg_character_logout_context *context,
                                        uint32_t current_time, cg_character_bundle **out);
int cg_character_pool_write(cg_character_pool *pool, int number, uint32_t current_time,
                            cg_character_bundle **out);
int cg_character_pool_checkpoint_write(cg_character_pool *pool, int number, int house_item_floor,
                                        uint32_t current_time, cg_character_bundle **out);
int cg_character_pool_logout_write(cg_character_pool *pool, int number,
                                    const cg_character_logout_context *context,
                                    uint32_t current_time, cg_character_bundle **out);
int cg_character_pool_set_pet_status(cg_character_pool *pool, int number, int pet_slot,
                                        const cg_character_pet_status_values *values);
int cg_character_pool_set_status(cg_character_pool *pool, int number,
                                    const cg_character_status_values *values,
                                    const cg_character_detail_values *details);
int cg_character_pool_refresh_image(cg_character_pool *pool, int number, int *changed);
/* Inputs precede suit, MP penalty and injury adjustments. */
int cg_character_pool_finish_status(cg_character_pool *pool, int number,
                                    const cg_character_status_values *values,
                                    const cg_character_detail_values *details,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits);
int cg_character_pool_recalculate_login(cg_character_pool *pool, int number,
                                        const cg_character_login_calculation_context *context);
int cg_character_pool_recalculate_pets(cg_character_pool *pool, int number,
                                        const cg_character_stat_tables *stats,
                                        const cg_suit_table *suits,
                                        const cg_character_suit_limits *limits,
                                        const cg_character_pet_loyalty_context *loyalty,
                                        const cg_character_skill_option_context *riding_options);
int cg_character_pool_recalculate_pet(cg_character_pool *pool, int number, int pet_slot,
                                        const cg_character_stat_tables *stats,
                                        const cg_suit_table *suits,
                                        const cg_character_suit_limits *limits,
                                        const cg_character_pet_loyalty_context *loyalty,
                                        const cg_character_skill_option_context *riding_options);
int cg_character_pool_adjust_pet_loyalty(cg_character_pool *pool, int number, int32_t amount,
                                            const cg_character_pet_loyalty_context *context);
/* pet_slot -1 selects the owner; 0..4 select a carried pet. */
int cg_character_pool_advance_levels(cg_character_pool *pool, int number, int pet_slot,
                                        const cg_character_growth_context *growth,
                                        const cg_character_login_calculation_context *calculation,
                                        const cg_character_pet_loyalty_context *loyalty, int *levels);
int cg_character_pool_move_inventory(cg_character_pool *pool, int number,
                                        int source, int destination, int32_t quantity,
                                        const cg_character_inventory_move_context *movement,
                                        const cg_character_login_calculation_context *calculation,
                                        const cg_character_pet_loyalty_context *loyalty,
                                        cg_character_inventory_move_result *result);
int cg_character_pool_status_view(cg_character_pool *pool, int number,
                                    const cg_experience_table *experience, int use_custom,
                                    int maximum_level, cg_world_character_status *out);

#endif
