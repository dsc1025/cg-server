#ifndef CG_GUILD_SQLITE_H
#define CG_GUILD_SQLITE_H

#include "database.h"
#include <stdint.h>

int cg_guild_sqlite_dissolve(cg_database *database, int32_t guild_id, uint32_t *failed_queries);

#endif
