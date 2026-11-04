#include "guild_sqlite.h"

#include <stddef.h>

int cg_guild_sqlite_dissolve(sqlite3 *database, int32_t guild_id, uint32_t *failed_queries)
{
    static const char *const statements[] = {
        "REPLACE INTO tbl_guild_bak SELECT * FROM tbl_guild WHERE guildID=?",
        "REPLACE INTO tbl_guildMonster_bak SELECT * FROM tbl_guildMonster WHERE guildID=%d ",
        "DELETE FROM tbl_guild WHERE guildID=?",
        "DELETE FROM tbl_guildMonster WHERE guildID=?",
        "DELETE FROM tbl_guildItemBoxPet_bak WHERE guildID=?",
        "REPLACE INTO tbl_guildItemBoxPet_bak SELECT * FROM tbl_guildItemBoxPet WHERE guildID=?",
        "DELETE FROM tbl_guildItemBoxPet WHERE guildID=?",
        "DELETE FROM tbl_guildItemBox_bak WHERE GuildId=?",
        "REPLACE INTO tbl_guildItemBox_bak SELECT * FROM tbl_guildItemBox WHERE GuildId=? ",
        "DELETE FROM tbl_guildItemBox WHERE GuildId=?"
    };
    size_t i;

    if (database == NULL || failed_queries == NULL) return 0;
    *failed_queries = 0;
    for (i = 0; i < sizeof(statements) / sizeof(statements[0]); ++i) {
        sqlite3_stmt *query = NULL;
        int result = sqlite3_prepare_v2(database, statements[i], -1, &query, NULL);

        if (result == SQLITE_OK) result = sqlite3_bind_int(query, 1, guild_id);
        if (result == SQLITE_OK) result = sqlite3_step(query);
        if (result != SQLITE_DONE) *failed_queries |= UINT32_C(1) << i;
        sqlite3_finalize(query);
    }
    return 1;
}
