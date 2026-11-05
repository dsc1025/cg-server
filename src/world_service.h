#ifndef CG_WORLD_SERVICE_H
#define CG_WORLD_SERVICE_H

#include "character_login_state.h"
#include "login_service.h"
#include "map_objects.h"
#include "ship_data.h"

typedef struct {
    const cg_map_registry *maps;
    const cg_map_objects *objects;
    int (*character_event)(void *context, int index, int *kind, int *event);
    void *character_context;
    /* Returns 1 visible record, 0 hidden, -1 failure; record must be NUL-terminated. */
    int (*object_display)(void *context, const cg_character_login_state *viewer,
                            const cg_map_object *object, char *record, size_t capacity);
    void *object_context;
    /* Returns a borrowed runtime for the native ship ID, or NULL when absent. */
    const cg_ship_runtime *(*ship_runtime)(void *context, int id);
    const cg_ship_route *(*ship_route)(void *context, int id);
    void *ship_context;
} cg_world_map_service;

/* runtime_value is the native character field at offset 0x918. */
int cg_world_map_service_send_header(const cg_world_map_service *service,
                                    const cg_character_login_state *character, int32_t runtime_value,
                                    int slot, cg_login_emit emit, void *context);
int cg_world_map_service_send_entry_region(const cg_world_map_service *service,
                                            const cg_character_login_state *character,
                                            int slot, cg_login_emit emit, void *context);
int cg_world_map_service_send_cell_at(const cg_world_map_service *service, const int32_t location[4],
                                        int slot, cg_login_emit emit, void *context);
int cg_world_map_service_send_cell(const cg_world_map_service *service,
                                    const cg_character_login_state *character,
                                    int slot, cg_login_emit emit, void *context);
int cg_world_map_service_send_projected(const cg_world_map_service *service, unsigned group, int floor,
                                        int x, int y, int target_x, int target_y,
                                        int slot, cg_login_emit emit, void *context);
int cg_world_map_service_send_objects(const cg_world_map_service *service,
                                        const cg_character_login_state *character, int own_object,
                                        int slot, cg_login_emit emit, void *context);
int cg_world_map_service_send_entered_objects(const cg_world_map_service *service,
                                                const cg_character_login_state *character,
                                                int x_step, int y_step, int slot,
                                                cg_login_emit emit, void *context,
                                                int (*character_entered)(void *context, const cg_map_object *object));
int cg_world_map_service_send_visible_objects(const cg_world_map_service *service,
                                                const cg_character_login_state *character, int slot,
                                                cg_login_emit emit, void *context,
                                                int (*character_entered)(void *context, const cg_map_object *object));
int cg_world_map_service_send_entered_at(const cg_world_map_service *service,
                                        const cg_character_login_state *character,
                                        unsigned group, int floor, int x, int y, int x_step, int y_step, int slot,
                                        cg_login_emit emit, void *context,
                                        int (*character_entered)(void *context, const cg_map_object *object));
/* Returns -1 for another protocol without modifying packet, 1 handled, 0 failure. */
int cg_world_map_service_receive(const cg_world_map_service *service,
                                cg_login_session *session,
                                const cg_character_login_state *character,
                                int slot, char *packet, cg_login_emit emit, void *context);

#endif
