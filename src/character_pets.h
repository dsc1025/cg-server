#ifndef CG_CHARACTER_PETS_H
#define CG_CHARACTER_PETS_H

#include "character_relations.h"
#include "experience_data.h"
#include "world_protocol.h"
#include "character_login_state.h"
#include "tech_data.h"
#include "message_file.h"
#include "character_items.h"
#include "character_status.h"
#include "character_identity.h"
#include "map_objects.h"

#include <stdint.h>

struct cg_battle_entry;

typedef struct {
    int32_t fields[73];
    int32_t skills[10];
    int32_t skill_sequences[10];
    char strings[5][32];
    int pool;
    int place;
    uint32_t data_flags;
    int32_t work_894;
    char extra[64];
    int32_t bonus[5];
} cg_character_pet;

typedef struct {
    int32_t values[7];
    int32_t elements[4];
    int32_t loyalty;
    int32_t luck;
    /* Native 750,754,758,75c,738,73c,740,744,748,74c after recalculation. */
    int32_t combat[10];
    int32_t attributes[5];
    int32_t base_recovery;
} cg_character_pet_status_values;

typedef struct {
    int present;
    cg_character_pet pet;
    cg_character_pet_status_values status;
    cg_character_pet_status_values status_before_injury;
    int status_before_injury_valid;
    int status_valid;
    cg_character_inventory_entry equipment[5];
    int equipment_numbers[5];
    int mail_attachment_number;
    int equipment_numbered;
    int32_t equipment_weight;
    int32_t sequence;
    int32_t work_838;
    int32_t work_83c;
    int32_t work_840;
    int32_t work_844;
    int32_t work_848;
    int32_t work_84c;
    int32_t eat_deadline;
    int map_object;
    int number;
    int owner_number;
    int32_t work_3e0;
    int32_t work_77c;
    int32_t work_778;
    int32_t work_850;
    /* Native rider pointer: presence at 858, runtime character number at 85c. */
    int32_t work_858;
    int32_t work_85c;
    int32_t work_860;
    int32_t work_864;
    int32_t work_868;
    int32_t work_86c;
    int mail_watch;
    int32_t work_770[2];
    int32_t work_988;
    int32_t work_98c;
    int32_t work_784;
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
    int32_t work_718;
    int32_t work_71c;
    int32_t work_720;
    int32_t work_724;
    int32_t work_728;
    int32_t work_72c;
    int32_t work_730;
    uint32_t work_aa4;
    int32_t work_7e4;
    int32_t work_7e8;
    int32_t work_7f4;
    int32_t work_7f8;
    int32_t work_7fc;
    int32_t work_410;
    int32_t work_8c8;
    int32_t work_800;
    int32_t work_804;
    uint32_t other_flags;
    int32_t work_a94[4];
    int32_t head_effects[3];
} cg_character_pet_slot;

typedef struct {
    uint8_t states[5];
    int battle_slot;
    int display_slot;
} cg_character_pet_state_plan;

/* Native first pass only; field placement and per-pet rejection occur later, in slot order. */
int cg_character_pet_prepare_state_refs(const cg_character_pet_slot *const pets[5], const int32_t states[5],
                                    int riding_slot, cg_character_pet_state_plan *out);
int cg_character_pet_prepare_states(const cg_character_pet_slot pets[5], const int32_t states[5],
                                    int riding_slot, cg_character_pet_state_plan *out);
/* Returns 1 visible, 0 hidden, -1 invalid; uses the pet's current runtime head effects. */
int cg_character_pet_object_record(const cg_character_pet_slot *pet, const cg_map_object *object,
                                    int head_mode, const cg_head_gear_table *gear,
                                    char *output, size_t capacity, size_t *length);
int cg_character_pet_prepare_head_covers(cg_character_pet_slot *pet,
                                            const cg_head_cover_table *covers,
                                            const cg_head_gear_table *gear, int mode);

typedef struct {
    const cg_character_login_state *state;
    int32_t skills[10];
    int32_t skill_sequences[10];
    /* Native source 0x898..0x8a8, copied to pet 0x870..0x880. */
    int32_t allocation[5];
    char extra[64];
} cg_character_pet_source;

typedef struct {
    const cg_enemy_table *enemies;
    const cg_enemy_base_table *bases;
    const cg_character_stat_tables *stats;
    int maximum_drop;
    int32_t maximum_allocation;
    cg_dungeon_random *shuffle;
    cg_item_template_random random;
    void *random_context;
    int (*identity)(void *context, char output[64]);
    void *identity_context;
    cg_character_identity *identity_generator;
} cg_character_pet_source_context;

typedef struct {
    const cg_experience_table *experience;
    int use_custom_experience;
    int maximum_level;
    int32_t skill_limit;
    int32_t walk_interval;
    cg_item_template_random random;
    void *random_context;
} cg_character_pet_creation_context;

typedef struct {
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_tech_table *techs;
    int owner_has_skill;
    const int32_t *owner_techs;
    size_t owner_tech_count;
    int32_t level_limit;
    float job_rate;
    int32_t skill_rate;
    int32_t default_limit;
    int32_t override_level;
    int32_t override_value;
} cg_character_pet_loyalty_context;

int cg_character_pet_loyalty(const cg_character_pet *pet,
                                const cg_character_login_state *owner, int32_t charm,
                                const cg_character_pet_loyalty_context *context, int32_t *out);
int cg_character_pet_adjust_loyalty(cg_character_pet *pet,
                                    const cg_character_login_state *owner,
                                    const cg_character_pet_loyalty_context *context, int32_t amount);

int cg_character_pet_read(const cg_character_snapshot *row, cg_character_pet *out);
/* Generates only data consumed by pet conversion; source borrows the supplied state output. */
int cg_character_pet_generate_source(int enemy_index, int32_t level, int32_t level_range,
                                        const cg_character_pet_source_context *context,
                                        cg_character_login_state *state, cg_character_pet_source *source);
int cg_character_pet_create(const cg_character_pet_source *source,
                            const cg_character_pet_creation_context *context, cg_character_pet *out);
int cg_character_pet_set_owner(cg_character_pet *pet, const cg_character_login_state *owner);
/* Returns 1 accepted, 0 named by another account, -1 invalid. */
int cg_character_pet_rename(cg_character_pet *pet, const char *cdkey, const char *name);
/* Checks a dropped pet only; alternate_pass selects the native fallback rules. */
int cg_character_pet_pickup_allowed(const cg_character_pet *pet,
                                    const cg_character_login_state *owner,
                                    int32_t maximum_level_difference, int alternate_pass,
                                    int allow_other_named);
/* Returns the first empty slot, or -1; preserves the supplied pet's current calculated state. */
int cg_character_pets_add(cg_character_pet_slot pets[5], const cg_character_login_state *owner,
                            const cg_character_pet_slot *pet);
/* Transfers the carried data to out; the slot sequence and selected owner indices remain in place. */
int cg_character_pets_detach(cg_character_pet_slot pets[5], int slot, cg_character_pet_slot *out);
int cg_character_pet_write(const cg_character_pet *pet, const char *cdkey, int registration,
                            cg_character_snapshot **out);
int cg_character_pets_load(const cg_character_rows *rows, cg_character_pet_slot out[5]);
int cg_character_house_pets_load(const cg_character_rows *rows, cg_character_pet_slot out[5]);
int cg_character_house_pets_write(const cg_character_pet_slot pets[5], const cg_character_rows *retained,
                                   const char *cdkey, int registration, cg_character_rows **out);
int cg_character_bank_pets_load(const cg_character_rows *rows, size_t count, cg_character_pet_slot **out);
int cg_character_bank_pets_write(const cg_character_pet_slot *pets, size_t count,
                                const cg_character_rows *retained, const char *cdkey,
                                int registration, cg_character_rows **out);
int cg_character_bank_pet_view(const cg_character_pet_slot *pet, const cg_tech_table *techs, cg_world_bank_pet *out);
int cg_character_trade_pet_view(const cg_character_pet_slot *pet, cg_world_trade_pet *out);
int cg_character_bank_batch_pet_view(const cg_character_pet_slot *pet, const cg_tech_table *techs,
                                    cg_world_bank_batch_pet *out);
int cg_character_house_pet_equipment_write(const cg_character_pet_slot pets[5], const cg_character_rows *retained,
                                            const char *cdkey, int registration, cg_character_rows **out);
int cg_character_house_pets_load_equipment(const cg_character_rows *rows, cg_character_pet_slot pets[5]);
int cg_character_pets_load_equipment(const cg_character_rows *rows, cg_character_pet_slot pets[5]);
int cg_character_bank_pets_load_equipment(const cg_character_rows *rows, cg_character_pet_slot *pets, size_t count);
int cg_character_pet_prepare_weight(cg_character_pet_slot *pet);
int cg_character_pet_equipment_write(const cg_character_pet_slot pets[5],
                                        const cg_character_rows *retained, const char *cdkey,
                                        int registration, cg_character_rows **out);
int cg_character_bank_pet_equipment_write(const cg_character_pet_slot *pets, size_t count,
                                            const cg_character_rows *retained, const char *cdkey,
                                            int registration, cg_character_rows **out);
/* Replaces active slots while retaining warehouse and other unrepresented rows. */
int cg_character_pets_write(const cg_character_pet_slot pets[5], const cg_character_rows *retained,
                            const char *cdkey, int registration, cg_character_rows **out);
/* Texts borrow the tech and message tables; rate uses native thousandths. */
int cg_character_pet_skills_view(const cg_character_pet *pet, const cg_tech_table *techs,
                                    const cg_message_file *messages, int32_t cost_rate,
                                    cg_world_pet_skill out[10], size_t *count);
/* Base stage only; caller applies later runtime adjustments before setting status. */
int cg_character_pet_calculate_base(const cg_character_pet *pet,
                                    const cg_character_stat_tables *tables,
                                    int32_t attributes[5], int32_t values[7]);
int cg_character_pet_recalculate(cg_character_pet_slot *pet,
                                    const cg_character_stat_tables *stats,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits,
                                    const cg_character_login_state *owner, int32_t charm,
                                    const cg_character_pet_loyalty_context *loyalty);
int cg_character_pet_riding_stats(cg_character_pet_slot *pet, const cg_character_login_state *owner,
                                    const cg_character_status_values *status, const int32_t combat[4], int32_t rate);
int cg_character_pet_backup_riding_resources(cg_character_pet_slot *pet);
int cg_character_pet_split_riding_resource(cg_character_pet_slot *pet, cg_character_login_state *owner,
                                            const cg_character_status_values *status, int resource);
int cg_character_pet_riding_tech(const cg_character_pet *pet);
int cg_character_pet_equipment_stats(const cg_character_inventory_entry equipment[5],
                                        const int32_t combat_limits[10], int32_t luck_limit,
                                        cg_character_pet_status_values *values, int32_t *luck);
int cg_character_pet_status_view(const cg_character_pet *pet,
                                    const cg_character_pet_status_values *values, const char *cdkey,
                                    const cg_experience_table *experience, int use_custom,
                                    int maximum_level, cg_world_pet_status *out);
/* combat follows native 750,754,758,75c,738,73c,740,744,748,74c. */
int cg_character_pet_details_view(const cg_character_pet *pet, const int32_t combat[10],
                                    int32_t sequence, int32_t equipment_weight,
                                    cg_world_pet_details *out);

int cg_character_pet_mail_effect_delay(int effect);
int cg_character_pet_mail_delay(const cg_character_pet *pet);

/* Returns native route 0..3; roll is 0..99. Invalid input returns -1. */
int cg_character_pet_mail_route(const cg_character_pet *pet, int maximum_bp, uint32_t roll);

int cg_character_pet_mail_roll(const cg_character_pet *pet, int maximum_bp,
                                int (*random)(void *context, uint32_t *value), void *context);

int cg_character_pet_backup_encode(const cg_character_pet *pet, char *output, size_t capacity, size_t *length);
int cg_character_pet_backup_decode(const char *text, const cg_character_pet *defaults, cg_character_pet *out);

typedef struct {
    cg_character_pet pet;
    int32_t group;
    int32_t floor;
    int32_t x;
    int32_t y;
    int64_t created;
} cg_character_pet_ground_record;

int cg_character_pet_ground_encode(const cg_character_pet_ground_record *record,
                                    char *output, size_t capacity, size_t *length);
int cg_character_pet_ground_decode(const char *text, const cg_character_pet *defaults,
                                    cg_character_pet_ground_record *out);

#endif
