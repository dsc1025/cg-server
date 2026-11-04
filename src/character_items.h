#ifndef CG_CHARACTER_ITEMS_H
#define CG_CHARACTER_ITEMS_H

#include "character_snapshot.h"
#include "character_relations.h"
#include "job_data.h"
#include "character_stats.h"
#include "character_login_state.h"
#include "item_template.h"
#include "item_recipe.h"
#include "item_material.h"
#include "item_limit.h"
#include "world_protocol.h"
#include "suit_data.h"
#include "localized_messages.h"
#include "message_file.h"
#include "enemy_data.h"

#include <stdint.h>

typedef struct {
    int32_t fields[79];
    char strings[13][32];
    int pool;
    int place;
} cg_character_item;

typedef struct {
    int present;
    cg_character_item item;
    int runtime_enabled;
    int participating;
    /* Runtime pool handle; zero denotes an unmanaged value. */
    int number;
} cg_character_inventory_entry;

typedef struct {
    const cg_character_login_state *character;
    const cg_job_table *jobs;
    int32_t level_limit;
    int crystal_locked;
    int (*extended_category)(void *context, int type);
    int (*extended_rank)(void *context, int job_index, int type);
    int (*extended_shield)(void *context, int type);
    void (*attach)(void *context, cg_character_item *item);
    void (*detach)(void *context, cg_character_item *item);
    void *context;
    void (*moved)(void *context, int source, int destination);
    void (*updated)(void *context, int slot);
    void *notification_context;
    void (*equipment_changed)(void *context);
    void (*equipment_prepared)(void *context);
    void (*rejected)(void *context, int message);
    int (*dismount)(void *context);
    void (*riding_level_changed)(void *context, int level);
    int (*appearance_updated)(void *context);
} cg_character_inventory_move_context;

typedef struct {
    int source;
    int destination;
    int displaced_source;
    int displaced_destination;
    /* Native result bits: unequip 1, equip 2, backpack 4, equipment exchange 8. */
    uint32_t operations;
    int recalculate;
    int equipment_attempted;
} cg_character_inventory_move_result;

typedef struct {
    const char *cdkey;
    const char *effects;
    int use_result;
    int runtime_2ec;
    int category;
    uint32_t type_mask_38;
    int (*extended_image)(void *context, int type, int *image);
    void *image_context;
    const struct cg_character_item_effects_context *effects_context;
} cg_character_item_view_context;

typedef struct {
    /* Highest prize first; probability remaining out of 100000 loses. */
    int32_t gold[6];
    int32_t pet[4];
    int32_t item[6];
} cg_character_lottery_weights;

typedef struct {
    const cg_item_template_table *templates;
    const cg_item_limit_table *limits;
    cg_item_template_random random;
    void *random_context;
    /* Overrides native initialization for nonempty function names; zero aborts creation. */
    int (*initialize)(void *context, const char *name, cg_character_item *item);
    void *initialize_context;
    const cg_character_lottery_weights *lottery;
} cg_character_item_factory;

typedef struct cg_character_item_effects_context {
    const cg_localized_messages *messages;
    const cg_message_file *descriptions;
    const cg_item_limit_table *limits;
    const cg_enemy_base_table *enemies;
    const cg_suit_table *suits;
    const cg_character_inventory_entry *inventory;
    size_t inventory_count;
    int owner_kind;
    const char *extended_type_name;
    uint32_t extended_category;
    /* Resolved native item function 0x140107d10. */
    int show_special_value;
} cg_character_item_effects_context;

typedef struct {
    unsigned mask;
    int32_t values[7];
} cg_character_item_field_values;

int cg_character_item_initialize(cg_character_item *item, const cg_character_lottery_weights *lottery,
                                    cg_item_template_random random, void *context);
int cg_character_item_create(const cg_character_item_factory *factory, int id,
                            uint32_t current_time, cg_character_item *out);
int cg_character_item_read(const cg_character_snapshot *row, cg_character_item *item);
int cg_character_item_write(const cg_character_item *item, const char *cdkey, int registration,
                            cg_character_snapshot **out);
int cg_character_storage2_inventory_write(const cg_character_inventory_entry *inventory, size_t count,
                                            const cg_character_rows *retained, const char *cdkey,
                                            int registration, cg_character_rows **out);
int cg_character_storage2_inventory_load(const cg_character_rows *rows,
                                            cg_character_inventory_entry **out, size_t *count);
int cg_character_item_start_timer(cg_character_item *item, const cg_item_limit_table *limits,
                                    uint32_t current_time);
int cg_character_item_recovery_values(const cg_character_item *item, cg_item_template_random random,
                                        void *context, int32_t values[2], unsigned *mask);
int cg_character_item_apply_recovery(int32_t current[2], const int32_t maximum[2],
                                        const int32_t values[2], unsigned mask, int32_t actual[2]);
int cg_character_item_field_effects(const cg_character_item *item, int target_kind, int loyalty_allowed,
                                    cg_item_template_random random, void *context, cg_character_item_field_values *out);
/* Slots: HP, MP, charm, loyalty, injury, unused, skill slots. Rejections retain earlier writes. */
int cg_character_item_apply_field_effects(int32_t current[7], const int32_t maximum[2],
                                            const cg_character_item_field_values *effects,
                                            uint32_t *other_flags, int32_t actual[7]);
int cg_character_inventory_slot(int slot, int item_limit, int maximum_items, int page,
                                int *physical_slot);
void cg_character_item_prepare_login(cg_character_item *item);
/* Transfers a detached item; returns its physical slot, maximum_items when full, or -1 invalid. */
int cg_character_inventory_add(cg_character_inventory_entry *inventory, size_t count,
                                int item_limit, int maximum_items, int page,
                                cg_character_inventory_entry *item);
/* Transfers the slot without gameplay callbacks; returns 1 detached, 0 empty, -1 invalid. */
int cg_character_inventory_detach(cg_character_inventory_entry *inventory, size_t count,
                                    int slot, cg_character_inventory_entry *out);
/* Physical backpack slots only; returns 2 exchanged, 1 quantities changed, 0 rejected, -1 invalid. */
int cg_character_inventory_move_backpack(cg_character_inventory_entry *inventory, size_t count,
                                            int source, int destination, int32_t quantity);
typedef enum {
    CG_CHARACTER_BANK_ITEM_EXCHANGE,
    CG_CHARACTER_BANK_ITEM_SPLIT,
    CG_CHARACTER_BANK_ITEM_STACK,
    CG_CHARACTER_BANK_ITEM_STACK_RELEASE
} cg_character_bank_item_operation;

typedef struct {
    cg_character_bank_item_operation operation;
    int32_t source_quantity;
    int32_t destination_quantity;
} cg_character_bank_item_plan;

int cg_character_bank_plan_item(const cg_character_inventory_entry *source, int source_bank,
                                const cg_character_inventory_entry *destination, int destination_bank,
                                int32_t quantity, int32_t gold, cg_character_bank_item_plan *out);
typedef struct {
    int source_bank;
    int source;
    int destination_bank;
    int destination;
} cg_character_bank_item_slots;

int cg_character_bank_resolve_item_slots(int source, int destination, int inventory_page,
                                        int bank_page, cg_character_bank_item_slots *out);
int cg_character_inventory_move(cg_character_inventory_entry *inventory, size_t count,
                                int source, int destination, int32_t quantity,
                                const cg_character_inventory_move_context *context,
                                cg_character_inventory_move_result *result);
/* Caller frees the owned inventory array. */
int cg_character_inventory_load(const cg_character_rows *rows, int item_limit, int maximum_items,
                                cg_character_inventory_entry **out, size_t *count);
int cg_character_bank_inventory_load(const cg_character_rows *rows, int item_limit, int maximum_items,
                                        cg_character_inventory_entry **out, size_t *count);
/* Replaces loaded physical slots and retains bank and unrepresented rows. */
int cg_character_inventory_write(const cg_character_inventory_entry *inventory, size_t count,
                                    const cg_character_rows *retained, const char *cdkey,
                                    int registration, cg_character_rows **out);
int cg_character_bank_inventory_write(const cg_character_inventory_entry *inventory, size_t count,
                                        const cg_character_rows *retained, const char *cdkey,
                                        int registration, cg_character_rows **out);
/* enabled contains item runtime field 0x2ec for the first eight physical slots. */
int cg_character_equipment_suits(const cg_character_item *const *equipment, size_t count,
                                    const int enabled[8], const cg_suit_table *suits,
                                    int32_t active[16], size_t *active_count);
int cg_character_inventory_suits(const cg_character_inventory_entry *inventory, size_t count,
                                    const int enabled[8], const cg_suit_table *suits,
                                    int32_t active[16], size_t *active_count);
const char *cg_character_item_display_name(const cg_character_item *item);
/* Returns 1 encoded, 0 hidden, -1 invalid. */
int cg_character_item_ground_record(const cg_character_item *item, int32_t number,
                                    int32_t x, int32_t y,
                                    int (*extended_image)(void *context, int type, int *image),
                                    void *context, char *output, size_t capacity, size_t *length);
/* The optional registry callback returns 1 found, 0 absent. */
int cg_character_item_display_image(const cg_character_item *item,
                                    int (*extended_image)(void *context, int type, int *image),
                                    void *context, int32_t *out);
/* use_result is the native character-item check result; runtime_2ec is item work state. */
int cg_character_item_display_flags(const cg_character_item *item, const char *cdkey,
                                    int use_result, int runtime_2ec, uint32_t *out);
int cg_character_item_description_kind(const cg_character_item *item, int *out);
int cg_character_item_bank_view(const cg_character_item *item,
                                int (*extended_image)(void *context, int type, int *image),
                                void *context, cg_world_bank_item *out);
int cg_character_item_category(int type, int extended_category);
int cg_character_item_riding_level(const cg_character_item *item, int use_result);
int cg_character_item_use_check(const cg_character_login_state *character,
                                const cg_character_item *item, const cg_job_table *jobs,
                                int category, int32_t level_limit,
                                int (*extended_rank)(void *context, int job_index, int type),
                                void *context, int *out);
int cg_character_pet_item_type_flags(int type);
int cg_character_pet_item_use_check(const cg_character_login_state *pet,
                                    const cg_character_item *item, int type_flags, int *out);
int cg_character_item_stat_text(const cg_character_item *item, const cg_localized_messages *messages,
                                char *output, size_t capacity, size_t *length, int *stat_count);
int cg_character_item_basic_text(const cg_character_item *item, const cg_localized_messages *messages,
                                    const char *extended_type_name, char *output, size_t capacity,
                                    size_t *length, int *stat_count);
int cg_character_item_timer_text(const cg_character_item *item, const cg_item_limit_table *limits,
                                    const cg_localized_messages *messages, char *output,
                                    size_t capacity, size_t *length);
/* line_budget is the remaining description layout budget; unknown extended categories use UINT32_MAX. */
int cg_character_item_footer_text(const cg_character_item *item, const cg_localized_messages *messages,
                                    const char *description, int line_budget, uint32_t extended_category,
                                    char *output, size_t capacity, size_t *length);
int cg_character_item_suit_text(const cg_character_item *item, int owner_kind,
                                const cg_character_inventory_entry *inventory, size_t count,
                                const cg_suit_table *suits, const cg_localized_messages *messages,
                                char *output, size_t capacity, size_t *length);
int cg_character_item_effects_text(const cg_character_item *item,
                                    const cg_character_item_effects_context *context,
                                    char *output, size_t capacity, size_t *length);
/* Texts in the view borrow the item and context storage. */
int cg_character_item_display_view(const cg_character_item *item,
                                    const cg_character_item_view_context *context,
                                    cg_world_inventory_display *out);
int32_t cg_character_item_scale(const cg_character_item *item, int32_t value);
int cg_character_item_stat(const cg_character_item *item, size_t field,
                            int32_t *flat, int32_t *percent);
int cg_character_item_base_adjustment(const cg_character_item *item,
                                        cg_character_stat_adjustment *adjustment);
int cg_character_equipment_base_adjustment(const cg_character_item *const *equipment,
                                            const int *participating, size_t count,
                                            cg_character_stat_adjustment *adjustment);
int cg_character_items_equipment(const cg_character_rows *rows, int item_limit,
                                    int maximum_items, cg_character_item equipment[8],
                                    unsigned *present);
int cg_character_equipment_level_limit(const cg_character_item *const equipment[8],
                                        int level, const cg_job_table *jobs, int job,
                                        int (*extended_rank)(void *context, int job_index, int type),
                                        void *context, int *limit);
/* Skipped slots retain their previous runtime enabled value. */
int cg_character_equipment_enabled(const cg_character_item *const *equipment, size_t count,
                                    const cg_job_table *jobs, int job, int level_limit,
                                    int (*extended_rank)(void *context, int job_index, int type),
                                    void *context, int *enabled, int *participating);

typedef struct {
    const cg_item_material_table *materials;
    const cg_item_material_mappings *mappings;
    cg_item_material_category category;
    void *category_context;
    cg_item_material_random random;
    void *random_context;
    int scale_enabled;
    int scale_percent;
} cg_character_recipe_material_context;

cg_map_result cg_character_recipe_apply_material(cg_character_item *item, const cg_character_item *material,
                                                    const cg_character_recipe_material_context *context);
typedef enum {
    CG_CHARACTER_MARK_ALLOWED,
    CG_CHARACTER_MARK_OTHER_OWNER,
    CG_CHARACTER_MARK_UNIDENTIFIED,
    CG_CHARACTER_MARK_STACKABLE,
    CG_CHARACTER_MARK_INVALID
} cg_character_item_mark_rejection;

cg_character_item_mark_rejection cg_character_item_mark_check(const cg_character_item *item, const char *cdkey);
typedef struct {
    int prize;
    int revealed;
    int pairs;
    int already_complete;
    char text[1024];
} cg_character_lottery_reveal;

int cg_character_item_reveal_lottery(cg_character_item *item, int kind,
                                        const cg_localized_messages *messages, cg_character_lottery_reveal *out);
int cg_character_item_lottery_prize(cg_character_item *item, const cg_character_lottery_reveal *reveal,
                                    const cg_localized_messages *messages);

int cg_character_item_key_targets(const cg_character_item *key, int32_t targets[16]);
int cg_character_item_key_matches(const cg_character_item *key, int32_t target);
int cg_character_item_map_hint(const cg_character_login_state *owner, const cg_dungeon_runtime_entry *target);
/* Returns -1 invalid, 0 unavailable, 1 resolved, 2 different server, 3 expired. */
int cg_character_item_map_target(cg_character_item *item, const cg_dungeon_runtime_table *runtime,
                                    int32_t server, cg_item_template_random random, void *context, size_t *index);
int cg_character_item_drop_dice(cg_character_item *item, const cg_localized_messages *messages,
                                    cg_item_template_random random, void *context);
int cg_character_item_pickup_dice(cg_character_item *item);
int cg_character_item_show_window(cg_character_item *item, const cg_character_login_state *owner);
/* Returns 1 parsed, 0 incomplete, -1 invalid; destination is group, floor, x, y. */
int cg_character_item_warp_destination(const cg_character_item *item, int32_t destination[4]);
int cg_character_item_exchange_target(const cg_character_item *item, cg_item_template_random random,
                                        void *context, int *item_id);
int cg_character_item_box_durability(cg_character_item *item, cg_item_template_random random, void *context);
int cg_character_item_add_fame(const cg_character_item *item, cg_character_login_state *owner,
                                int32_t maximum_fame, cg_item_template_random random, void *context, int32_t *amount);
int cg_character_item_mark(cg_character_item *item, const char *text, const char *cdkey);
int cg_character_item_stamp(cg_character_item *item, const cg_character_login_state *owner, int *stamped);
int cg_character_item_repair_chance(const cg_character_login_state *owner, const cg_character_item *item,
                                    int32_t level, int32_t adjustment, int32_t *out);
int cg_character_item_repair_roll(const cg_character_login_state *owner, const cg_character_item *item,
                                    int32_t level, int32_t adjustment, int enforce_level, int pet_assisted,
                                    cg_item_template_random random, void *context, int *success);
int cg_character_item_repair(cg_character_item *item, int pet_assisted);
int32_t cg_character_gather_cost(int32_t reduction);
int cg_character_gather_failure(const cg_character_login_state *owner, int kind, int32_t total,
                                    int32_t base, int32_t reduction, int pet_assisted, int32_t *out);
int cg_character_gather_quantity(cg_character_item *item, const cg_character_login_state *owner,
                                    cg_item_template_random random, void *context);
int32_t cg_character_item_judge_cost(int32_t rank, int32_t reduction);
int cg_character_item_judge_roll(const cg_character_login_state *owner, const cg_character_item *item,
                                    int32_t level, int32_t adjustment, int enforce_level,
                                    cg_item_template_random random, void *context, int *success);
int32_t cg_character_recipe_fp_cost(int32_t rank, int32_t level, int32_t reduction, int cooking_reduction);
int cg_character_recipe_bonus(cg_character_item *item, int skill_id, const int32_t attributes[3],
                                    int pet_assisted, cg_item_template_random random, void *context);
int cg_character_recipe_failure(int skill_id, const int32_t attributes[3], int32_t reduction,
                                    cg_item_template_random random, void *context, int *failed);
int cg_character_recipe_materials(const cg_item_recipe *recipe, const cg_item_template_table *templates,
                                    const cg_character_item *const materials[], const int slots[],
                                    size_t count, int *available_slot);

#endif
