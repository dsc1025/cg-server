#ifndef CG_CHARACTER_TITLES_H
#define CG_CHARACTER_TITLES_H

#include "character_snapshot.h"
#include "title_name.h"
#include "world_protocol.h"
#include "character_status.h"
#include "title_config.h"

typedef struct {
    int32_t id;
    int32_t maker;
} cg_character_title;

typedef struct {
    cg_character_login_state *state;
    const cg_character_status_values *status;
    const cg_character_detail_values *details;
    const cg_character_inventory_entry *inventory;
    size_t inventory_count;
    const cg_character_inventory_entry *(*item)(void *context, size_t slot);
    void *item_context;
} cg_character_title_context;

int cg_character_titles_read(const cg_character_snapshot *snapshot, cg_character_title out[48]);
int cg_character_titles_write(const cg_character_title titles[48],
                                const cg_character_snapshot *retained, cg_character_snapshot **out);
int cg_character_titles_view(const cg_character_title titles[48], const cg_title_names *names,
                                cg_world_title out[48]);
/* Returns the added title ID; zero also represents no addition. */
int32_t cg_character_titles_add(cg_character_title titles[48], const cg_title_names *names, int32_t id);
int cg_character_titles_remove(cg_character_title titles[48], const cg_title_names *names,
                                int32_t id, int32_t *equipped_slot);
/* event: 0 all rules, 1 equipment events, 2 fame events. */
int cg_character_titles_update(cg_character_title titles[48], const cg_title_names *names,
                                const cg_title_rules *rules, int event,
                                const cg_character_title_context *context, int *added, int *removed);

#endif
