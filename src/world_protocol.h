#ifndef CG_WORLD_PROTOCOL_H
#define CG_WORLD_PROTOCOL_H

#include "map_file.h"
#include "head_cover.h"
#include "profile_data.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int32_t present;
    int32_t sequence;
    int32_t level;
    int32_t online_server;
    int32_t image;
    const char *name;
    const char *own_title;
    const char *guild_name;
} cg_world_addressbook_entry;

typedef struct {
    const char *name;
    const char *job;
    const char *own_title;
    const char *guild_name;
    int32_t level;
    int32_t image;
    int32_t categories[3];
    const char *texts[3];
    const char *description;
} cg_world_profile_detail;

int cg_world_protocol_profile_detail(const cg_world_profile_detail *detail,
                                        char *output, size_t capacity, size_t *length);

int cg_world_protocol_profile_options(const int32_t fields[4], char *output, size_t capacity, size_t *length);
int cg_world_protocol_profile_categories(const cg_profile_table *table, int about,
                                            char *output, size_t capacity, size_t *length);
int cg_world_protocol_profile_mail_removed(int32_t sender, const char *name,
                                            char *output, size_t capacity, size_t *length);
int cg_world_protocol_mail_payload(const int date[5], const char *text,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_mail(int32_t sender, const char *payload, int32_t flags,
                            char *output, size_t capacity, size_t *length);
int cg_world_protocol_profile_mail_payload(const int date[5], const char *text,
                                            char *output, size_t capacity, size_t *length);
int cg_world_protocol_profile_mail(int32_t sender, const char *payload, int32_t flags,
                                    char *output, size_t capacity, size_t *length);
typedef struct {
    int32_t guild_id;
    const char *name;
    const char *room_name;
    int32_t title_id;
    int32_t updated_time;
    int32_t sort;
    int32_t server_number;
    int32_t permissions;
    const char *monster_names[3];
    int32_t sequence;
} cg_world_guild_status;

int cg_world_protocol_guild_status(const cg_world_guild_status *status,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_guild_invite_window(int selection, const char *text,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_guild_absent(char *output, size_t capacity, size_t *length);
int cg_world_protocol_guild_removed(int32_t value, int own, char *output, size_t capacity, size_t *length);
int cg_world_protocol_guild_roster(const cg_world_addressbook_entry entries[110], const int32_t titles[110],
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_guild_member(int32_t sequence, const cg_world_addressbook_entry *entry, int32_t title_id,
                                    char *output, size_t capacity, size_t *length);
typedef struct {
    const char *name;
    int32_t permissions;
} cg_world_guild_title;

int cg_world_protocol_guild_titles(const cg_world_guild_title titles[32], int index,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_guild_name(const char *name, int room,
                                char *output, size_t capacity, size_t *length);
int cg_world_protocol_guild_member_state(int32_t title_id, int32_t updated_time, int32_t permissions, int own,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_addressbook_window(const char *text, char *output, size_t capacity, size_t *length);
int cg_world_protocol_addressbook_payload(const cg_world_addressbook_entry entries[60], int guild,
                                            char *output, size_t capacity, size_t *length);
int cg_world_protocol_addressbook_entry(int32_t slot, const cg_world_addressbook_entry *entry,
                                        int32_t update, char *output, size_t capacity, size_t *length);
int cg_world_protocol_addressbook(const char *payload, int guild,
                                    char *output, size_t capacity, size_t *length);

int cg_world_protocol_profile(const int32_t fields[15], const char *description, const char *name,
                                char *output, size_t capacity, size_t *length);
int cg_world_protocol_profile_registered(int32_t id, char *output, size_t capacity, size_t *length);
typedef struct {
    int32_t id;
    int32_t rank;
    int32_t product;
    const char *name;
    const char *description;
    int32_t cost;
    int32_t available;
    int32_t materials[5];
    const char *material_names[5];
    int32_t quantities[5];
} cg_world_recipe;

int cg_world_protocol_recipe_record(const cg_world_recipe *recipe,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_recipe_list(int32_t slot, const char *payload,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_recipe_material(const char *name, int32_t quantity,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_work_result(int32_t success, int32_t type, const char *details,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_window(int32_t type, int32_t buttons, int32_t sequence, int32_t object,
                                const char *text, char *output, size_t capacity, size_t *length);
int cg_world_protocol_bank_gold(int32_t object, int32_t gold,
                                char *output, size_t capacity, size_t *length);
int cg_world_protocol_trade_request(const char *name, int32_t level,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_trade_targets(const char *const *names, size_t count,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_trade_status(int32_t status, char *output, size_t capacity, size_t *length);
int cg_world_protocol_trade_gold(int32_t gold, char *output, size_t capacity, size_t *length);
int cg_world_protocol_map_event_reply(int32_t sequence, int success,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_shop_buy_record_optional(const char *name, const int32_t *image, const int32_t *price,
                                        const char *description, int allowed, int32_t stack,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_shop_buy_record(const char *name, int32_t image, int32_t price,
                                        const char *description, int allowed, int32_t stack,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_trade_items(const char *payload, char *output, size_t capacity, size_t *length);
int cg_world_protocol_trade_pet(int32_t index, const char *payload, int skills,
                                char *output, size_t capacity, size_t *length);
int cg_world_protocol_trade_offer_end(char *output, size_t capacity, size_t *length);

typedef struct {
    /* Native values for mask bits 1 through 28, in that order. */
    int32_t numbers[28];
    char own_title[32];
    char name[32];
    int32_t extra;
} cg_world_character_status;

typedef struct {
    int32_t numbers[18];
    /* Six wire values after bits 17 and 18; configuration rates are already scaled. */
    int32_t extra[6];
} cg_world_character_details;

typedef struct {
    char name[128];
    char description[128];
    /* Native order: availability, MP cost, tech field 0x10, packed level/flags. */
    int32_t numbers[4];
} cg_world_skill_level;

typedef struct {
    int present;
    int32_t slot;
    int32_t id;
    char name[64];
    int32_t numbers[8];
} cg_world_skill_summary;

typedef struct {
    int32_t slot;
    int32_t id;
    const char *name;
    const char *description;
    int32_t numbers[4];
} cg_world_pet_skill;

typedef struct {
    /* Ten integers after the slot number, in native wire order. */
    int32_t numbers[10];
    const char *texts[3];
} cg_world_inventory_display;

typedef struct {
    int32_t image;
    int32_t quantity;
    int32_t flags;
    const char *name;
    const char *description;
    int32_t description_kind;
} cg_world_bank_item;

int cg_world_protocol_shop_sell_record_optional_price(int32_t slot, const cg_world_bank_item *item,
                                        const int32_t *price, const char *description,
                                        int32_t available, int32_t unit,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_shop_sell_record(int32_t slot, const cg_world_bank_item *item,
                                        int32_t price, const char *description,
                                        int32_t available, int32_t unit,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_bank_item_record(int32_t slot, const cg_world_bank_item *item,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_bank_items(int32_t object, const char *const *records, size_t count,
                                    char *output, size_t capacity, size_t *length);

typedef struct {
    int32_t numbers[23];
    const char *name;
    const char *base_name;
    const char *skills[10];
} cg_world_bank_pet;

typedef struct {
    int32_t numbers[21];
    const char *name;
    const char *base_name;
} cg_world_trade_pet;

int cg_world_protocol_trade_pet_record(const cg_world_trade_pet *pet,
                                        char *output, size_t capacity, size_t *length);

int cg_world_protocol_bank_pet_record(int32_t slot, const cg_world_bank_pet *pet,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_bank_pets(int32_t object, const char *const *records, size_t count,
                                char *output, size_t capacity, size_t *length);
int cg_world_protocol_bank_page(int32_t object, const cg_world_bank_item *const items[20],
                                const cg_world_bank_pet *const pets[5], int32_t gold,
                                char *output, size_t capacity, size_t *length);
typedef struct {
    int32_t numbers[17];
    const char *name;
    const char *skills[10];
} cg_world_bank_batch_pet;

int cg_world_protocol_bank_batch_page(int32_t object, const cg_world_bank_item *const items[20],
                                        const cg_world_bank_batch_pet *const pets[5], int32_t gold,
                                        char *output, size_t capacity, size_t *length);

typedef struct {
    int present;
    char name[32];
    int32_t maker;
    int32_t id;
} cg_world_title;

typedef struct {
    /* Bits 1..21, followed by bits 24 and 25; text bits are 22 and 23. */
    int32_t numbers[23];
    char name[32];
    char own_title[32];
} cg_world_pet_status;

typedef struct {
    int32_t numbers[19];
} cg_world_pet_details;

typedef struct {
    int32_t kind;
    int32_t number;
    int32_t x;
    int32_t y;
    int32_t direction;
    int32_t image;
    int32_t level;
    int32_t name_color;
    int32_t popup_color;
    const char *name;
    const char *own_title;
    const char *guild_name;
    const char *guild_title;
    const char *title;
    int32_t extra_flags;
    /* Prepared native suffix, empty or beginning with a field separator. */
    const char *extra;
} cg_world_character_object;

int cg_world_protocol_object(int32_t number, int32_t time, int32_t server,
                            int32_t server_value, char *output, size_t capacity,
                            size_t *length);
int cg_world_protocol_job(int32_t value, const char *name, char *output,
                            size_t capacity, size_t *length);
int cg_world_protocol_titles(const cg_world_title titles[48], char *output,
                                size_t capacity, size_t *length);
int cg_world_protocol_oahi(int32_t first, int32_t second, char *output,
                            size_t capacity, size_t *length);
int cg_world_protocol_battle_resource(int32_t category, uint32_t resource, char *output,
                                         size_t capacity, size_t *length);
int cg_world_protocol_entry_flags(int32_t flags, char *output,
                                    size_t capacity, size_t *length);
int cg_world_protocol_wib(int32_t value, char *output, size_t capacity, size_t *length);
int cg_world_protocol_ov(int32_t value, char *output, size_t capacity, size_t *length);
int cg_world_protocol_kg(int32_t points, char *output, size_t capacity, size_t *length);
int cg_world_protocol_album(int32_t value, const int32_t album[30],
                            char *output, size_t capacity, size_t *length);
int cg_world_protocol_sound(int32_t sound, char *output, size_t capacity, size_t *length);
int cg_world_protocol_script_sound(const int32_t fields[3], char *output, size_t capacity, size_t *length);
int cg_world_protocol_change_palette(const int32_t fields[2], char *output, size_t capacity, size_t *length);
int cg_world_protocol_position(int32_t x, int32_t y, int32_t direction,
                                char *output, size_t capacity, size_t *length);
int cg_world_protocol_map_object_effect(int32_t value, int32_t group, int32_t floor,
                                        int32_t x, int32_t y, char *output,
                                        size_t capacity, size_t *length);
int cg_world_protocol_inventory_move(int32_t source, int32_t destination, char *output,
                                        size_t capacity, size_t *length);
int cg_world_protocol_tq(int32_t first, int32_t second, char *output,
                            size_t capacity, size_t *length);
int cg_world_protocol_fever(int32_t remaining, int32_t active, char *output,
                            size_t capacity, size_t *length);
int cg_world_protocol_map_effect(int32_t mask, int32_t enabled, char *output,
                                    size_t capacity, size_t *length);
/* The native sender's formatted list never reaches its transmitted buffer. */
int cg_world_protocol_ilz(int32_t value, char *output, size_t capacity, size_t *length);
int cg_world_protocol_lsz(const char *text, char *output, size_t capacity, size_t *length);
int cg_world_protocol_chat(int32_t object, const char *payload, int32_t color, int32_t mode,
                            char *output, size_t capacity, size_t *length);
int cg_world_protocol_heard_chat(int32_t object, const char *name, const char *text,
                                    const char *interjection, int group, int32_t color, int32_t mode,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_chat_message(int32_t object, const char *name, const char *text,
                                    const char *interjection, int32_t color, int32_t mode,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_bank_pet_error(int32_t object, const char *text,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_zd(const char *text, char *output, size_t capacity, size_t *length);
int cg_world_protocol_duel_score(int32_t change, int32_t total, char *output, size_t capacity, size_t *length);
int cg_world_protocol_objects(const char *const *records, size_t count,
                                char *output, size_t capacity, size_t *length);
int cg_world_protocol_walk_record(int32_t number, int32_t x, int32_t y, int32_t direction,
                                    int32_t speed, char *output, size_t capacity, size_t *length);
int cg_world_protocol_parameter_record(int32_t number, int32_t x, int32_t y, int32_t event,
                                        int32_t direction, int32_t value, char *output,
                                        size_t capacity, size_t *length);
int cg_world_protocol_parameters_record(int32_t number, int32_t x, int32_t y, int32_t event,
                                        int32_t direction, const int32_t values[3], char *output,
                                        size_t capacity, size_t *length);
int cg_world_protocol_action_record(int32_t number, int32_t x, int32_t y, int32_t event,
                                    int32_t direction, char *output, size_t capacity, size_t *length);
int cg_world_protocol_motions(const char *const *records, size_t count,
                                char *output, size_t capacity, size_t *length);
int cg_world_protocol_motion_payload(const char *payload, char *output, size_t capacity, size_t *length);
int cg_world_protocol_removal_payload(const char *payload, char *output, size_t capacity, size_t *length);
int cg_world_protocol_object_payload(const char *payload, char *output, size_t capacity, size_t *length);
int cg_world_protocol_remove_object(int32_t number, char *output,
                                    size_t capacity, size_t *length);
int cg_world_protocol_display_pet_injury(int32_t number, int32_t x, int32_t y,
                                        int32_t direction, int injured, char *output,
                                        size_t capacity, size_t *length);
int cg_world_protocol_character_record(const cg_world_character_object *character,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_character_effects(int mode, const int32_t effects[3],
                                        const cg_head_gear_table *gear, char *output, size_t capacity,
                                        size_t *length, int32_t *flags);
int cg_world_protocol_ground_item_record(int32_t number, int32_t x, int32_t y,
                                            int32_t image, int32_t flags, const char *name,
                                            int32_t quantity, char *output,
                                            size_t capacity, size_t *length);
int cg_world_protocol_ground_gold_record(int32_t number, int32_t x, int32_t y,
                                            int32_t amount, char *output,
                                            size_t capacity, size_t *length);
int cg_world_protocol_pet_points(int32_t slot, int32_t points, char *output,
                                    size_t capacity, size_t *length);
int cg_world_protocol_pet_status_payload(const cg_world_pet_status *status, int32_t mask,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_pet_details_payload(const cg_world_pet_details *details, int32_t mask,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_pet_status(int32_t slot, const cg_world_pet_status *status, int32_t mask,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_pet_details(int32_t slot, const cg_world_pet_details *details, int32_t mask,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_pet_skills(int32_t slot, const cg_world_pet_skill *skills, size_t count,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_map(const int32_t fields[12], char *output,
                            size_t capacity, size_t *length);
int cg_world_protocol_map_name(const char *name, char *output,
                                size_t capacity, size_t *length);
int cg_world_protocol_map_region(int32_t group, int32_t floor,
                                const cg_map_rectangle *region,
                                const uint16_t *tiles, const uint16_t *objects,
                                const uint16_t *information, size_t information_count, char *output,
                                size_t capacity, size_t *length);
int cg_world_protocol_map_checksum(int32_t group, int32_t floor, const cg_map_rectangle *region,
                                    const uint16_t checksums[3], char *output, size_t capacity, size_t *length);
int cg_world_protocol_character_status(const cg_world_character_status *status,
                                        int32_t mask, int mode, char *output,
                                        size_t capacity, size_t *length);
int cg_world_protocol_character_details(const cg_world_character_details *details,
                                        int32_t mask, char *output,
                                        size_t capacity, size_t *length);
int cg_world_protocol_skill(int32_t slot, const cg_world_skill_level *levels,
                            size_t count, char *output, size_t capacity, size_t *length);
int cg_world_protocol_skill_summary(const cg_world_skill_summary *skills, size_t count,
                                    char *output, size_t capacity, size_t *length);
/* Each record is a prepared native 14-field slot display, without its final separator. */
int cg_world_protocol_inventory(const char *const *records, size_t count,
                                char *output, size_t capacity, size_t *length);
int cg_world_protocol_pet_inventory(int pet_slot, const char *record,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_target_name_record(const char *name, int non_player,
                                            char *output, size_t capacity, size_t *length);
int cg_world_protocol_target_status_record(const char *name, const int32_t values[6],
                                            char *output, size_t capacity, size_t *length);
int cg_world_protocol_target_list(const char *payload, int detailed, int mode,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_stall_browse(int32_t result, int32_t object, const char *name,
                                    const char *description, const char *items, const char *pets,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_stall_item_record(int32_t price, int32_t slot, const cg_world_inventory_display *display,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_stall_pet_record(int32_t price, int32_t slot, const char *status,
                                        const char *details, int32_t field42, const char *const *skills,
                                        size_t skill_count, char *output, size_t capacity, size_t *length);
int cg_world_protocol_stall_purchased(int32_t result, char *output, size_t capacity, size_t *length);
int cg_world_protocol_stall_started(int32_t result, char *output, size_t capacity, size_t *length);
int cg_world_protocol_stall_ended(int32_t result, char *output, size_t capacity, size_t *length);
int cg_world_protocol_party_result(int32_t action, int32_t success, char *output, size_t capacity, size_t *length);
/* values: object, level, maximum HP, HP, MP; NULL values/name denotes an empty slot. */
int cg_world_protocol_party_member(int32_t slot, const int32_t values[5], const char *name,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_party_roster(const int32_t *objects, const int32_t (*values)[4], size_t count,
                                    char *output, size_t capacity, size_t *length);
int cg_world_protocol_party_status(int32_t object, const int32_t values[4],
                                    char *output, size_t capacity, size_t *length);
/* A null display encodes an empty slot. */
int cg_world_protocol_inventory_record(int32_t slot, const cg_world_inventory_display *display,
                                        char *output, size_t capacity, size_t *length);

int cg_world_protocol_pet_mail_payload(const int date[5], const char *text, int32_t image,
                                        int32_t level, const char *pet_name, int32_t item_image,
                                        char *output, size_t capacity, size_t *length);
int cg_world_protocol_pet_mail(int32_t sender_index, const char *payload, uint32_t flags, int guild,
                                char *output, size_t capacity, size_t *length);

int cg_world_protocol_pet_mail_effect(const int32_t fields[7], const char *record,
                                        char *output, size_t capacity, size_t *length);

#endif
