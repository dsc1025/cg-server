#ifndef CG_STARTUP_BATTLE_H
#define CG_STARTUP_BATTLE_H

#include "game_resources.h"

typedef struct cg_startup_battle cg_startup_battle;

/* Even on failure, non-NULL output storage outlives the service and game resources. */
int cg_startup_battle_create(cg_game_resources *resources, const cg_game_service_context *service,
                                cg_startup_battle **out);
void cg_startup_battle_free(cg_startup_battle *battle);
void cg_startup_battle_collect(cg_startup_battle *battle);
/* Complete command/return bindings after the world walk binding, before service start. */
int cg_startup_battle_bind_world(cg_startup_battle *battle);

#endif
