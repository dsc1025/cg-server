#ifndef CG_GUILD_SQLITE_H
#define CG_GUILD_SQLITE_H

#include "database.h"
#include "guild_runtime.h"
#include <stdint.h>

int cg_guild_sqlite_create_records(cg_database *database, cg_guild *guild, int guild_limit, int leader_sequence);
int cg_guild_sqlite_dissolve(cg_database *database, int32_t guild_id, cg_guild_review *review, uint32_t *failed_queries);
int cg_guild_sqlite_load_reviews(cg_database *database, int server, cg_guild_review **head);
int cg_guild_sqlite_finish_review(cg_database *database, cg_guild_review *review);
int cg_guild_sqlite_load_registry(cg_database *database, cg_guild_registry *registry,
                                const cg_guild_monster_table *definitions);

#endif
