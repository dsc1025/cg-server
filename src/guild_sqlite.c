#include "guild_sqlite.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bind_guild_text(cg_database_statement *query, int index, const char *value, size_t capacity)
{
    const char *end = memchr(value, '\0', capacity);
    int length = end == NULL ? (int)capacity : (int)(end - value);
    return cg_database_bind_text(query, index, value, length);
}

int cg_guild_sqlite_load_reviews(cg_database *database, int server, cg_guild_review **head)
{
    cg_database_statement *query = NULL;
    int step;
    if (server < 0 || head == NULL || *head != NULL || cg_database_prepare(database,
        "SELECT operationID,globalID,lastAccess,reviewStatus FROM tbl_guild_dissolution "
        "WHERE operationID IN (SELECT MAX(operationID) FROM tbl_guild_dissolution "
        "WHERE globalID>=1000000*? AND globalID<1000000*(?+1) GROUP BY globalID)",
        &query) != CG_DATABASE_OK) return 0;
    if (cg_database_bind_int(query, 1, server) != CG_DATABASE_OK ||
        cg_database_bind_int(query, 2, server) != CG_DATABASE_OK) {
        cg_database_finalize(query);
        return 0;
    }
    while ((step = cg_database_step(query)) == CG_DATABASE_ROW) {
        cg_guild_review *review = calloc(1, sizeof(*review));
        if (review == NULL) break;
        review->operation = cg_database_column_int(query, 0);
        review->global_id = cg_database_column_int(query, 1);
        review->last_access = cg_database_column_int(query, 2);
        review->status = cg_database_column_int(query, 3);
        review->next = *head;
        *head = review;
    }
    cg_database_finalize(query);
    return step == CG_DATABASE_DONE;
}

int cg_guild_sqlite_finish_review(cg_database *database, cg_guild_review *review)
{
    cg_database_statement *query = NULL;
    if (review == NULL || review->operation <= 0 ||
        (review->status != CG_GUILD_REVIEW_MATCHED && review->status != CG_GUILD_REVIEW_CONFLICT)) return 0;
    if (review->status == CG_GUILD_REVIEW_MATCHED) {
        /* The upstream key and value carry no generation identifier. */
        int ok = cg_database_prepare(database,
            "SELECT EXISTS(SELECT 1 FROM tbl_guild WHERE guildID=?) OR EXISTS("
            "SELECT 1 FROM tbl_guild_dissolution WHERE globalID=? AND lastAccess=? AND operationID<>?)",
            &query) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 1, review->global_id % 1000000) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 2, review->global_id) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 3, review->last_access) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 4, review->operation) == CG_DATABASE_OK &&
            cg_database_step(query) == CG_DATABASE_ROW;
        if (ok && cg_database_column_int(query, 0)) review->status = CG_GUILD_REVIEW_CONFLICT;
        cg_database_finalize(query);
        if (!ok) return 0;
        query = NULL;
    }
    int ok = cg_database_prepare(database, "UPDATE tbl_guild_dissolution SET reviewStatus=? "
        "WHERE operationID=? AND globalID=? AND reviewStatus=0", &query) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 1, review->status) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 2, review->operation) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 3, review->global_id) == CG_DATABASE_OK &&
        cg_database_step(query) == CG_DATABASE_DONE && cg_database_changes(database) == 1;
    cg_database_finalize(query);
    return ok;
}

static int available_guild_id(cg_database *database, int server, int limit)
{
    static const char occupied[] =
        "SELECT guildID FROM tbl_guild WHERE guildID BETWEEN ? AND ? "
        "UNION SELECT guildID FROM tbl_character WHERE guildID BETWEEN ? AND ? "
        "UNION SELECT guildID FROM tbl_guild_dissolution WHERE guildID BETWEEN ? AND ? AND reviewStatus IN (0,2) ORDER BY guildID";
    cg_database_statement *query = NULL;
    if (limit <= 0 || server < 0 || server > (INT32_MAX - 9999) / 10000) return -1;
    int first = server * 10000 + 1;
    int last = first - 1 + (limit >= 5000 ? 9999 : limit * 2 - 1);
    int allowed = cg_database_prepare(database, "SELECT COUNT(*) FROM tbl_guild WHERE serverNumber=?", &query) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 1, server) == CG_DATABASE_OK &&
        cg_database_step(query) == CG_DATABASE_ROW && cg_database_column_int(query, 0) < limit;
    cg_database_finalize(query);
    if (!allowed) return -1;

    query = NULL;
    int step = cg_database_prepare(database, occupied, &query);
    for (int i = 1; step == CG_DATABASE_OK && i <= 6; ++i)
        step = cg_database_bind_int(query, i, i % 2 ? first : last);
    int candidate = first;
    if (step == CG_DATABASE_OK) {
        while ((step = cg_database_step(query)) == CG_DATABASE_ROW) {
            if (cg_database_column_int(query, 0) != candidate) break;
            ++candidate;
        }
    }
    cg_database_finalize(query);
    return (step == CG_DATABASE_ROW || step == CG_DATABASE_DONE) && candidate <= last ? candidate : -1;
}

static int store_member_titles(cg_database *database, const cg_guild *guild, int id)
{
    char sql[1024] = "UPDATE tbl_guild SET ";
    size_t used = strlen(sql);
    for (int title = 1; title < 32; ++title) {
        int length = snprintf(sql + used, sizeof(sql) - used, "%stitleName%d=?,commition%d=?",
                              title == 1 ? "" : ",", title, title);
        if (length < 0 || (size_t)length >= sizeof(sql) - used) return 0;
        used += (size_t)length;
    }
    static const char where[] = " WHERE guildID=? AND serverNumber=?";
    if (sizeof(where) > sizeof(sql) - used) return 0;
    memcpy(sql + used, where, sizeof(where));

    cg_database_statement *query = NULL;
    int ok = cg_database_prepare(database, sql, &query) == CG_DATABASE_OK;
    int parameter = 1;
    for (int title = 1; ok && title < 32; ++title) {
        ok = bind_guild_text(query, parameter++, guild->titles[title], sizeof(guild->titles[title])) == CG_DATABASE_OK &&
             cg_database_bind_int(query, parameter++, guild->permissions[title]) == CG_DATABASE_OK;
    }
    ok = ok && cg_database_bind_int(query, parameter++, id) == CG_DATABASE_OK &&
         cg_database_bind_int(query, parameter, guild->server_number) == CG_DATABASE_OK &&
         cg_database_step(query) == CG_DATABASE_DONE && cg_database_changes(database) == 1;
    cg_database_finalize(query);
    return ok;
}

int cg_guild_sqlite_create_records(cg_database *database, cg_guild *guild, int guild_limit, int leader_sequence)
{
    static const char insert_guild[] =
        "INSERT INTO tbl_guild (guildID,CdKey,RegistNumber,serverNumber,roomType,guildName,roomName,"
        "createTime,lastAccess,titleName0,commition0,floorID) VALUES (?,?,?,?,?,?,?,?,?,?,31,?)";
    static const char insert_room[] =
        "INSERT INTO tbl_guildmonster (guildID,roomNumber,CdKey,RegistNumber,isUse) VALUES (?,?,?,?,0)";
    static const char update_leader[] =
        "UPDATE tbl_character SET guildID=?,titleID=0,sequence=?,closenessMonster0=0,"
        "closenessMonster1=0,closenessMonster2=0,sortType=0 WHERE CdKey=? AND RegistNumber=? AND guildID=-1";
    cg_database_statement *query = NULL;
    if (database == NULL || guild == NULL || leader_sequence < 0 ||
        cg_database_exec(database, "SAVEPOINT guild_create_records") != CG_DATABASE_OK) return 0;
    int id = available_guild_id(database, guild->server_number, guild_limit);
    int ok = id >= 0 && cg_database_prepare(database, insert_guild, &query) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 1, id) == CG_DATABASE_OK &&
        bind_guild_text(query, 2, guild->cdkey, sizeof(guild->cdkey)) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 3, guild->registration) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 4, guild->server_number) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 5, guild->room_type) == CG_DATABASE_OK &&
        bind_guild_text(query, 6, guild->name, sizeof(guild->name)) == CG_DATABASE_OK &&
        bind_guild_text(query, 7, guild->room_name, sizeof(guild->room_name)) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 8, guild->create_time) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 9, guild->last_access) == CG_DATABASE_OK &&
        bind_guild_text(query, 10, guild->titles[0], sizeof(guild->titles[0])) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 11, guild->floor) == CG_DATABASE_OK &&
        cg_database_step(query) == CG_DATABASE_DONE && cg_database_changes(database) == 1;
    cg_database_finalize(query);
    if (ok) ok = store_member_titles(database, guild, id);
    for (int room = 0; ok && room < 3; ++room) {
        query = NULL;
        ok = cg_database_prepare(database, insert_room, &query) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 1, id) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 2, room) == CG_DATABASE_OK &&
            bind_guild_text(query, 3, guild->cdkey, sizeof(guild->cdkey)) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 4, guild->registration) == CG_DATABASE_OK &&
            cg_database_step(query) == CG_DATABASE_DONE && cg_database_changes(database) == 1;
        cg_database_finalize(query);
    }
    if (ok) {
        query = NULL;
        ok = cg_database_prepare(database, update_leader, &query) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 1, id) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 2, leader_sequence) == CG_DATABASE_OK &&
            bind_guild_text(query, 3, guild->cdkey, sizeof(guild->cdkey)) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 4, guild->registration) == CG_DATABASE_OK &&
            cg_database_step(query) == CG_DATABASE_DONE && cg_database_changes(database) == 1;
        cg_database_finalize(query);
    }
    if (ok && cg_database_exec(database, "RELEASE guild_create_records") == CG_DATABASE_OK) {
        guild->id = id;
        return 1;
    }
    if (cg_database_exec(database, "ROLLBACK TO guild_create_records") == CG_DATABASE_OK)
        cg_database_exec(database, "RELEASE guild_create_records");
    return 0;
}

int cg_guild_sqlite_load_registry(cg_database *database, cg_guild_registry *registry,
                                const cg_guild_monster_table *definitions)
{
    static const char *const queries[] = {
        "SELECT `guildID`,`CdKey`,`RegistNumber`,`serverNumber`,`roomType`,`guildName`,`roomName`,`brief`,"
        "`createTime`,`lastAccess`,`floorID`,`titleName0`,`commition0`,`titleName1`,`commition1`,"
        "`titleName2`,`commition2`,`titleName3`,`commition3`,`titleName4`,`commition4`,`titleName5`,"
        "`commition5`,`titleName6`,`commition6`,`titleName7`,`commition7`,`titleName8`,`commition8`,"
        "`titleName9`,`commition9`,`titleName10`,`commition10`,`titleName11`,`commition11`,`titleName12`,"
        "`commition12`,`titleName13`,`commition13`,`titleName14`,`commition14`,`titleName15`,`commition15`,"
        "`titleName16`,`commition16`,`titleName17`,`commition17`,`titleName18`,`commition18`,`titleName19`,"
        "`commition19`,`titleName20`,`commition20`,`titleName21`,`commition21`,`titleName22`,`commition22`,"
        "`titleName23`,`commition23`,`titleName24`,`commition24`,`titleName25`,`commition25`,`titleName26`,"
        "`commition26`,`titleName27`,`commition27`,`titleName28`,`commition28`,`titleName29`,`commition29`,"
        "`titleName30`,`commition30`,`titleName31`,`commition31`,`guildMark` "
        "FROM tbl_guild",
        "SELECT Lv,FaceImageNumber,sequence,RegistNumber,CdKey,Name,titleID,OwnTitle,guildID "
        "FROM tbl_character WHERE guildID>=0 ORDER BY guildID,sequence",
        "SELECT `guildID`,`roomNumber`,`CdKey`,`RegistNumber`,`updateTime`,`isUse`,`monsterName`,`monsterID`,"
        "`metamorph`,`imageNumber`,`eggImage`,`totalAge`,`year`,`yearCount`,`maxIntake`,`hunger`,`escapeCnt`,"
        "`mostFavoriteCnt`,`elements1`,`elements2`,`elements3`,`elements4`,`personality1`,`personality2`,"
        "`personality3`,`personality4`,`personality5`,`personality6`,`personality7`,`personality8`,"
        "`favorite1`,`favorite2`,`favorite3`,`favorite4`,`favorite5`,`mostFavoriteNum`,`mostFavorite1`,"
        "`mostFavorite2`,`mostFavorite3`,`mostFavorite4`,`mostFavorite5`,`poolGold`,`itemBox1`,`itemBox2`,"
        "`itemBox3`,`itemBox4`,`itemBox5`,`itemBox6`,`itemBox7`,`itemBox8`,`itemBox9`,`itemBox10`,"
        "`itemBox11`,`itemBox12`,`itemBox13`,`itemBox14`,`itemBox15`,`itemBox16`,`itemBox17`,`itemBox18`,"
        "`itemBox19`,`itemBox20`,`foodBox1`,`foodBox2`,`foodBox3`,`foodBox4`,`foodBox5`,`foodBox6`,"
        "`foodBox7`,`foodBox8`,`foodBox9`,`foodBox10`,`foodBox11`,`foodBox12`,`foodBox13`,`foodBox14`,"
        "`foodBox15`,`foodBox16`,`foodBox17`,`foodBox18`,`foodBox19`,`foodBox20`,`roomID` "
        "FROM tbl_guildmonster"
    };
    const int columns[] = {76, 9, 83};
    cg_guild_registry pending = {0};
    if (database == NULL || registry == NULL || registry->entries != NULL || registry->created != NULL ||
        registry->count != 0 || cg_database_exec(database, "BEGIN") != CG_DATABASE_OK) return 0;
    for (int table = 0; table < 3; ++table) {
        cg_database_statement *query = NULL;
        int step = cg_database_prepare(database, queries[table], &query);
        if (step == CG_DATABASE_OK) step = cg_database_step(query);
        while (step == CG_DATABASE_ROW) {
            unsigned char *values[83];
            size_t lengths[83];
            cg_character_snapshot row = {values, lengths, (size_t)columns[table]};
            if (cg_database_column_count(query) != columns[table]) break;
            for (int i = 0; i < columns[table]; ++i) {
                values[i] = (unsigned char *)cg_database_column_text(query, i);
                lengths[i] = (size_t)cg_database_column_bytes(query, i);
            }
            if (table == 0) {
                cg_guild guild;
                if (!cg_guild_read(&row, -1, 0, &guild)) break;
                if (cg_guild_register_created(&pending, &guild) == NULL) break;
            } else {
                int id = cg_database_column_int(query, table == 1 ? 8 : 0);
                cg_guild *guild = cg_guild_find(&pending, id);
                if (guild != NULL && table == 1) {
                    if (cg_guild_member_read(guild, &row) < 0) break;
                    ++guild->member_count;
                } else if (guild != NULL) {
                    if (!cg_guild_guardian_read(guild, &row)) break;
                    int room = cg_database_column_int(query, 1);
                    cg_guild_guardian_link(&guild->guardians[room], definitions);
                }
            }
            step = cg_database_step(query);
        }
        cg_database_finalize(query);
        if (step != CG_DATABASE_DONE) goto failed;
    }
    if (cg_database_exec(database, "COMMIT") != CG_DATABASE_OK) goto failed;
    *registry = pending;
    return 1;
failed:
    cg_database_exec(database, "ROLLBACK");
    cg_guild_registry_clear(&pending);
    return 0;
}

int cg_guild_sqlite_dissolve(cg_database *database, int32_t guild_id, cg_guild_review *review, uint32_t *failed_queries)
{
    static const char *const statements[] = {
        "REPLACE INTO tbl_guild_bak SELECT * FROM tbl_guild WHERE guildID=?",
        "REPLACE INTO tbl_guildmonster_bak SELECT * FROM tbl_guildmonster WHERE guildID=?",
        "DELETE FROM tbl_guild WHERE guildID=?",
        "DELETE FROM tbl_guildmonster WHERE guildID=?",
        "DELETE FROM tbl_guilditemboxpet_bak WHERE guildID=?",
        "REPLACE INTO tbl_guilditemboxpet_bak SELECT * FROM tbl_guilditemboxpet WHERE guildID=?",
        "DELETE FROM tbl_guilditemboxpet WHERE guildID=?",
        "DELETE FROM tbl_guilditembox_bak WHERE GuildId=?",
        "REPLACE INTO tbl_guilditembox_bak SELECT * FROM tbl_guilditembox WHERE GuildId=? ",
        "DELETE FROM tbl_guilditembox WHERE GuildId=?",
        "UPDATE tbl_character SET guildID=-1,titleID=-1,sequence=-1,closenessMonster0=0,"
        "closenessMonster1=0,closenessMonster2=0,sortType=0 WHERE guildID=?"
    };
    size_t i;

    if (database == NULL || review == NULL || failed_queries == NULL ||
        review->global_id < 0 || review->global_id % 1000000 != guild_id) return 0;
    review->operation = 0;
    *failed_queries = 0;
    if (!cg_database_get_autocommit(database) ||
        cg_database_exec(database, "BEGIN") != CG_DATABASE_OK) return 0;
    for (i = 0; i < sizeof(statements) / sizeof(statements[0]); ++i) {
        cg_database_statement *query = NULL;
        int result = cg_database_prepare(database, statements[i], &query);

        if (result == CG_DATABASE_OK) result = cg_database_bind_int(query, 1, guild_id);
        if (result == CG_DATABASE_OK) result = cg_database_step(query);
        cg_database_finalize(query);
        if (result != CG_DATABASE_DONE || (i == 2 && cg_database_changes(database) != 1)) {
            *failed_queries = UINT32_C(1) << i;
            break;
        }
    }
    if (*failed_queries == 0) {
        cg_database_statement *query = NULL;
        int ok = cg_database_prepare(database, "INSERT INTO tbl_guild_dissolution "
            "(guildID,globalID,lastAccess) VALUES (?,?,?)", &query) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 1, guild_id) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 2, review->global_id) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 3, review->last_access) == CG_DATABASE_OK &&
            cg_database_step(query) == CG_DATABASE_DONE;
        cg_database_finalize(query);
        query = NULL;
        const char *identity = cg_database_is_mysql(database) ? "SELECT LAST_INSERT_ID()" : "SELECT last_insert_rowid()";
        if (ok && cg_database_prepare(database, identity, &query) == CG_DATABASE_OK &&
            cg_database_step(query) == CG_DATABASE_ROW)
            review->operation = cg_database_column_int(query, 0);
        cg_database_finalize(query);
        if (review->operation <= 0) *failed_queries = UINT32_C(1) << 11;
    }
    if (*failed_queries == 0 && cg_database_exec(database, "COMMIT") == CG_DATABASE_OK) return 1;
    cg_database_exec(database, "ROLLBACK");
    return 0;
}
