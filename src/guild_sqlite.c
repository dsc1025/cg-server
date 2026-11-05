#include "guild_sqlite.h"

#include <stddef.h>

int cg_guild_sqlite_dissolve(cg_database *database, int32_t guild_id, uint32_t *failed_queries)
{
    static const char *const statements[] = {
        "REPLACE INTO tbl_guild_bak SELECT * FROM tbl_guild WHERE guildID=?",
        "REPLACE INTO tbl_guildmonster_bak SELECT * FROM tbl_guildmonster WHERE guildID=%d ",
        "DELETE FROM tbl_guild WHERE guildID=?",
        "DELETE FROM tbl_guildmonster WHERE guildID=?",
        "DELETE FROM tbl_guilditemboxpet_bak WHERE guildID=?",
        "REPLACE INTO tbl_guilditemboxpet_bak SELECT * FROM tbl_guilditemboxpet WHERE guildID=?",
        "DELETE FROM tbl_guilditemboxpet WHERE guildID=?",
        "DELETE FROM tbl_guilditembox_bak WHERE GuildId=?",
        "REPLACE INTO tbl_guilditembox_bak SELECT * FROM tbl_guilditembox WHERE GuildId=? ",
        "DELETE FROM tbl_guilditembox WHERE GuildId=?"
    };
    size_t i;

    if (database == NULL || failed_queries == NULL) return 0;
    *failed_queries = 0;
    for (i = 0; i < sizeof(statements) / sizeof(statements[0]); ++i) {
        cg_database_statement *query = NULL;
        int result = cg_database_prepare(database, statements[i], &query);

        if (result == CG_DATABASE_OK) result = cg_database_bind_int(query, 1, guild_id);
        if (result == CG_DATABASE_OK) result = cg_database_step(query);
        if (result != CG_DATABASE_DONE) *failed_queries |= UINT32_C(1) << i;
        cg_database_finalize(query);
    }
    return 1;
}
