#ifndef CG_ITEM_POOL_H
#define CG_ITEM_POOL_H

#include "character_items.h"
#include "item_auto.h"

typedef struct cg_item_pool cg_item_pool;

typedef struct {
    const int *numbers;
    size_t count;
} cg_item_references;

typedef struct {
    int number;
    int kind;
    int *slots;
    size_t count;
    int item_limit;
    int page;
    int32_t level;
    int32_t *weight;
    const int32_t *capacity;
} cg_item_equipment_owner;

typedef struct {
    int maximum_items;
    int (*type_flags)(void *context, int type);
    int (*attach)(void *context, int owner, int item);
    void (*detach)(void *context, int owner, int item);
    void (*updated)(void *context, int owner, int slot);
    void (*recalculate)(void *context, int owner);
    void (*pet_updated)(void *context, int pet_slot);
    void (*rejected)(void *context, int no_space);
    void *context;
} cg_item_pet_equipment_context;

/* Owners use Cpa indices: player 0, carried pets 1..5. Failure may retain earlier moves. */
int cg_item_pool_move_pet_equipment(cg_item_pool *pool, cg_item_equipment_owner owners[6],
                                    int source_owner, int source, int destination_owner, int destination,
                                    const cg_item_pet_equipment_context *context);

int cg_item_pool_create(size_t capacity, cg_item_pool **out);
void cg_item_pool_usage(const cg_item_pool *pool, size_t *used, size_t *capacity);
void cg_item_pool_free(cg_item_pool *pool);
int cg_item_pool_reserve(cg_item_pool *pool);
int cg_item_pool_generate_auto(cg_item_pool *pool, const cg_item_auto_record *record, int32_t level,
                               cg_item_template_random random, void *context);
int cg_item_pool_generate(cg_item_pool *pool, const cg_character_item_factory *factory,
                            int id, uint32_t current_time);
int cg_item_pool_read(cg_item_pool *pool, const cg_character_snapshot *row);
int cg_item_pool_load_inventory(cg_item_pool *pool, const cg_character_rows *rows, int storage,
                                int item_limit, int maximum_items, int **out, size_t *count);
int cg_item_pool_load_pet_equipment(cg_item_pool *pool, const cg_character_rows *rows, int bank,
                                    cg_item_equipment_owner *pets, size_t count);
int cg_item_pool_inventory_view(cg_item_pool *pool, const int *numbers, size_t count, int storage,
                                cg_character_inventory_entry *out);
int cg_item_pool_pet_equipment_view(cg_item_pool *pool, const int numbers[5], int bank, int pet_slot,
                                    cg_character_inventory_entry out[5]);
int cg_item_pool_write_inventory(cg_item_pool *pool, const int *numbers, size_t count, int storage,
                                const cg_character_rows *retained, const char *cdkey,
                                int registration, cg_character_rows **out);
int cg_item_pool_clone(cg_item_pool *pool, int number);
int cg_item_pool_move_bank(cg_item_pool *pool, int *source, int source_bank, int source_place,
                            int *destination, int destination_bank, int destination_place,
                            int32_t quantity, int32_t gold);
int cg_item_pool_move_inventory(cg_item_pool *pool, int *slots, size_t count,
                                int source, int destination, int32_t quantity,
                                const cg_character_inventory_move_context *context,
                                cg_character_inventory_move_result *result);
int cg_item_pool_move_backpack(cg_item_pool *pool, int *slots, size_t count,
                                int source, int destination, int32_t quantity);
/* Native random grants sample the retained ID even after a slot is released. */
int cg_item_pool_sample_id(const cg_item_pool *pool, int index, int *id);
cg_character_inventory_entry *cg_item_pool_entry(cg_item_pool *pool, int number);
cg_character_inventory_entry *cg_item_pool_get(cg_item_pool *pool, int number);
int cg_item_pool_object(cg_item_pool *pool, int number);
int cg_item_pool_set_object(cg_item_pool *pool, int number, int object);
int cg_item_pool_owner(cg_item_pool *pool, int number);
int cg_item_pool_set_owner(cg_item_pool *pool, int number, int owner);
int cg_item_pool_detach(cg_item_pool *pool, int *slots, size_t count, int slot,
                        const cg_item_references *other, size_t other_count);
int cg_item_pool_attach(cg_item_pool *pool, int owner, int *slots, size_t count, int slot, int number,
                        const cg_item_references *other, size_t other_count);
int cg_item_pool_add_inventory(cg_item_pool *pool, int owner, int *slots, size_t count,
                                int item_limit, int maximum_items, int page, int number);
/* Transfers detached views without allocating or copying their canonical items. */
int cg_item_pool_add_inventory_entry(cg_item_pool *pool, int owner, int *slots, size_t count,
                                    int item_limit, int maximum_items, int page,
                                    cg_character_inventory_entry *item);
int cg_item_pool_detach_inventory_entry(cg_item_pool *pool, int *slots, size_t count, int slot,
                                        const cg_item_references *other, size_t other_count,
                                        cg_character_inventory_entry *out);
int cg_item_pool_cancel(cg_item_pool *pool, int number);
int cg_item_pool_release(cg_item_pool *pool, int number);
int cg_item_pool_clear_inventory(cg_item_pool *pool, int *slots, size_t count);

#endif
