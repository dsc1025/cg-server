#include "character_sqlite.h"
#include "utf8.h"

#include "database.h"
#include <stdio.h>
#include <string.h>

static int transfer_rows(cg_database *database, const char *source, int registration,
                                      const char *destination, int new_registration, int new_place)
{
    static const char *const updates[] = {
        "UPDATE tbl_character SET CdKey=?1,RegistNumber=?2,DataPlaceNumber=?5 WHERE CdKey=?3 AND RegistNumber=?4",
        "UPDATE tbl_item SET CdKey=?1,RegistNumber=?2 WHERE CdKey=?3 AND RegistNumber=?4",
        "UPDATE tbl_pet SET CdKey=?1,RegistNumber=?2,NamedCdKey=?1,OwnerCdKey=?1 WHERE CdKey=?3 AND RegistNumber=?4",
        "UPDATE tbl_skill SET CdKey=?1,RegistNumber=?2 WHERE CdKey=?3 AND RegistNumber=?4",
        "UPDATE tbl_addressbook SET CdKey=?1,RegistNumber=?2 WHERE CdKey=?3 AND RegistNumber=?4"
    };
    if (database == NULL || source == NULL || destination == NULL || !*source || !*destination ||
        strcmp(source, destination) == 0 || new_place < 0 || new_place > 1 ||
        cg_database_get_autocommit(database)) return 0;
    for (size_t i = 0; i < sizeof(updates) / sizeof(updates[0]); ++i) {
        cg_database_statement *query = NULL;
        int ok = cg_database_prepare(database, updates[i], &query) == CG_DATABASE_OK &&
            cg_database_bind_text(query, 1, destination, -1) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 2, new_registration) == CG_DATABASE_OK &&
            cg_database_bind_text(query, 3, source, -1) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 4, registration) == CG_DATABASE_OK &&
            (i != 0 || cg_database_bind_int(query, 5, new_place) == CG_DATABASE_OK) &&
            cg_database_step(query) == CG_DATABASE_DONE && (i != 0 || cg_database_changes(database) == 1);
        cg_database_finalize(query);
        if (!ok) return 0;
    }
    return 1;
}

static const char *lookup_job(void *context, int id)
{
    cg_character_data_lookup *data = context;
    int index = cg_job_find_index(data->jobs, id);

    return index < 0 ? NULL : (const char *)data->jobs->entries[index].names[0];
}

static int lookup_guild(void *context, int id)
{
    cg_character_data_lookup *data = context;

    return data->guild_available != NULL && data->guild_available(data->guild_context, id);
}

void cg_character_list_bind_data(cg_character_data_lookup *data,
                                    cg_character_list_lookup *lookup)
{
    if (data == NULL || lookup == NULL) return;
    lookup->context = data;
    lookup->job_name = lookup_job;
    lookup->guild_available = lookup_guild;
}

static int prepare(cg_database *database, const char *sql, const char *cdkey,
                    cg_database_statement **query)
{
    if (cg_database_prepare(database, sql, query) != CG_DATABASE_OK) return 0;
    if (cg_database_bind_text(*query, 1, cdkey, -1) == CG_DATABASE_OK) return 1;
    cg_database_finalize(*query);
    *query = NULL;
    return 0;
}

static int transfer_lock(cg_database *database, const char *key, int acquire)
{
    const char *sql = acquire ?
        "INSERT INTO tbl_lock (CdKey,ServerName,RegistNumber,LoginTime) VALUES (?,'movechar',-1,0)" :
        "DELETE FROM tbl_lock WHERE CdKey=? AND ServerName='movechar' AND RegistNumber=-1 AND LoginTime=0";
    cg_database_statement *query = NULL;
    int ok = prepare(database, sql, key, &query) && cg_database_step(query) == CG_DATABASE_DONE &&
             cg_database_changes(database) == 1;
    cg_database_finalize(query);
    return ok;
}

int cg_character_sqlite_transfer(cg_database *database, const char *source, int registration,
                                 const char *destination, int *new_registration)
{
    if (database == NULL || source == NULL || destination == NULL || new_registration == NULL ||
        !*source || !*destination || strcmp(source, destination) == 0 || !cg_database_get_autocommit(database) ||
        cg_database_exec(database, "BEGIN") != CG_DATABASE_OK) return 0;
    int source_first = strcmp(source, destination) < 0;
    if (!transfer_lock(database, source_first ? source : destination, 1) ||
        !transfer_lock(database, source_first ? destination : source, 1)) goto failed;

    cg_database_statement *query = NULL;
    int ok = prepare(database, "UPDATE tbl_user SET SequenceNumber=SequenceNumber+1 "
        "WHERE CdKey=? AND SequenceNumber<2147483647", destination, &query) &&
        cg_database_step(query) == CG_DATABASE_DONE && cg_database_changes(database) == 1;
    cg_database_finalize(query);
    if (!ok) goto failed;
    query = NULL;
    if (!prepare(database, "SELECT u.SequenceNumber,c.DataPlaceNumber FROM tbl_user u "
        "LEFT JOIN tbl_character c ON c.CdKey=u.CdKey WHERE u.CdKey=?", destination, &query)) goto failed;
    int step = cg_database_step(query);
    int next = -1;
    int place = 0;
    if (step == CG_DATABASE_ROW) {
        next = cg_database_column_int(query, 0);
        if (cg_database_column_type(query, 1) != CG_DATABASE_NULL) {
            int occupied = cg_database_column_int(query, 1);
            place = occupied == 0 ? 1 : occupied == 1 ? 0 : -1;
        }
        step = cg_database_step(query);
    }
    cg_database_finalize(query);
    if (step != CG_DATABASE_DONE || next < 0 || place < 0 ||
        !transfer_rows(database, source, registration, destination, next, place) ||
        !transfer_lock(database, source, 0) || !transfer_lock(database, destination, 0) ||
        cg_database_exec(database, "COMMIT") != CG_DATABASE_OK) goto failed;
    *new_registration = next;
    return 1;
failed:
    cg_database_exec(database, "ROLLBACK");
    return 0;
}

static int finish_lock_change(cg_database *database, int success)
{
    if (success && cg_database_exec(database, "RELEASE cg_character_lock") == CG_DATABASE_OK) return 1;
    if (cg_database_exec(database, "ROLLBACK TO cg_character_lock") == CG_DATABASE_OK) {
        cg_database_exec(database, "RELEASE cg_character_lock");
    }
    return 0;
}

static int unlock_character(cg_database *database, const char *cdkey, const char *server,
                            int registration, int login_time, int require_match)
{
    static const char *const statements[] = {
        "DELETE FROM tbl_lock WHERE CdKey=?",
        "DELETE FROM tbl_lock2 WHERE CdKey=?"
    };
    size_t i;

    if (database == NULL || cdkey == NULL ||
        cg_database_exec(database, "SAVEPOINT cg_character_lock") != CG_DATABASE_OK) return 0;
    for (i = 0; i < 2; ++i) {
        cg_database_statement *query = NULL;
        const char *sql = i == 0 && server != NULL ?
            "DELETE FROM tbl_lock WHERE CdKey=? AND ServerName=? AND RegistNumber=? AND LoginTime=?" :
            statements[i];
        int result;

        if (!prepare(database, sql, cdkey, &query)) return finish_lock_change(database, 0);
        result = CG_DATABASE_OK;
        if (i == 0 && server != NULL) {
            result = cg_database_bind_text(query, 2, server, -1);
            if (result == CG_DATABASE_OK) result = cg_database_bind_int(query, 3, registration);
            if (result == CG_DATABASE_OK) result = cg_database_bind_int(query, 4, login_time);
        }
        if (result == CG_DATABASE_OK) result = cg_database_step(query);
        cg_database_finalize(query);
        if (result != CG_DATABASE_DONE) return finish_lock_change(database, 0);
        if (i == 0 && server != NULL && cg_database_changes(database) == 0) {
            return finish_lock_change(database, 1) ? (require_match ? -1 : 1) : 0;
        }
    }
    return finish_lock_change(database, 1);
}

int cg_character_sqlite_unlock(cg_database *database, const char *cdkey)
{
    return unlock_character(database, cdkey, NULL, 0, 0, 0);
}

int cg_character_sqlite_unlock_selection(cg_database *database, const char *cdkey,
                                        const char *server, int registration, int login_time)
{
    if (server == NULL) return 0;
    return unlock_character(database, cdkey, server, registration, login_time, 0);
}

int cg_character_sqlite_unlock_owned(cg_database *database, const char *cdkey,
                                    const char *server, int registration, int login_time)
{
    if (server == NULL) return 0;
    return unlock_character(database, cdkey, server, registration, login_time, 1);
}

int cg_character_sqlite_owns_lock(cg_database *database, const char *cdkey,
                                  const char *server, int registration, int login_time)
{
    cg_database_statement *query = NULL;
    int result;

    if (database == NULL || cdkey == NULL || server == NULL ||
        !prepare(database,
            "SELECT 1 FROM tbl_lock WHERE CdKey=? AND ServerName=? AND RegistNumber=? AND LoginTime=?",
            cdkey, &query)) return -1;
    result = cg_database_bind_text(query, 2, server, -1);
    if (result == CG_DATABASE_OK) result = cg_database_bind_int(query, 3, registration);
    if (result == CG_DATABASE_OK) result = cg_database_bind_int(query, 4, login_time);
    if (result == CG_DATABASE_OK) result = cg_database_step(query);
    cg_database_finalize(query);
    return result == CG_DATABASE_ROW ? 1 : result == CG_DATABASE_DONE ? 0 : -1;
}

int cg_character_sqlite_lock(cg_database *database, const char *cdkey,
                            const char *server, int registration, int login_time,
                            const char *ip)
{
    cg_database_statement *query = NULL;
    int result;

    if (database == NULL || cdkey == NULL || server == NULL || ip == NULL ||
        cg_database_exec(database, "SAVEPOINT cg_character_lock") != CG_DATABASE_OK) return 0;
    if (!prepare(database, cg_database_is_mysql(database) ?
        "INSERT INTO tbl_lock (CdKey,ServerName,RegistNumber,LoginTime) VALUES (?,?,?,?)" :
        "INSERT INTO tbl_lock (CdKey,ServerName,RegistNumber,LoginTime) "
        "SELECT ?1,?2,?3,?4 WHERE NOT EXISTS (SELECT 1 FROM tbl_lock WHERE CdKey=?1)",
        cdkey, &query)) return finish_lock_change(database, 0);
    result = cg_database_bind_text(query, 2, server, -1);
    if (result == CG_DATABASE_OK) result = cg_database_bind_int(query, 3, registration);
    if (result == CG_DATABASE_OK) result = cg_database_bind_int(query, 4, login_time);
    if (result == CG_DATABASE_OK) result = cg_database_step(query);
    cg_database_finalize(query);
    if (result != CG_DATABASE_DONE || cg_database_changes(database) != 1) return finish_lock_change(database, 0);
    query = NULL;
    if (!prepare(database, "INSERT INTO tbl_lock2 (CdKey, IP)VALUES (?, ?)", cdkey, &query)) {
        return finish_lock_change(database, 0);
    }
    result = cg_database_bind_text(query, 2, ip, -1);
    if (result == CG_DATABASE_OK) result = cg_database_step(query);
    cg_database_finalize(query);
    return finish_lock_change(database, result == CG_DATABASE_DONE);
}

int cg_character_sqlite_check_lock(cg_database *database, const char *cdkey,
                                    char *server, size_t capacity)
{
    cg_database_statement *query = NULL;
    char name[256] = {0};
    int result;
    size_t length;

    if (database == NULL || cdkey == NULL || server == NULL || capacity == 0) return -1;
    if (!prepare(database, "SELECT ServerName from tbl_lock WHERE CdKey=?", cdkey, &query)) return -1;
    result = cg_database_step(query);
    if (result == CG_DATABASE_DONE) {
        cg_database_finalize(query);
        server[0] = '\0';
        return 0;
    }
    if (result != CG_DATABASE_ROW) {
        cg_database_finalize(query);
        return -1;
    }
    if (cg_database_column_text(query, 0) != NULL) {
        snprintf(name, sizeof(name), "%s", (const char *)cg_database_column_text(query, 0));
    }
    result = cg_database_step(query);
    cg_database_finalize(query);
    if (result != CG_DATABASE_DONE && result != CG_DATABASE_ROW) return -1;
    if (result == CG_DATABASE_ROW) name[0] = '\0';
    length = strlen(name);
    if (length >= capacity) return -1;
    memcpy(server, name, length + 1);
    return 1;
}

int cg_character_sqlite_user_flags(cg_database *database, const char *cdkey, int *trial, int *down)
{
    cg_database_statement *query = NULL;
    int result;

    if (database == NULL || cdkey == NULL || trial == NULL || down == NULL ||
        !prepare(database, "SELECT TrialFlg,DownFlg from tbl_user WHERE CdKey=? ", cdkey, &query)) return 0;
    result = cg_database_step(query);
    if (result == CG_DATABASE_ROW) {
        *trial = cg_database_column_int(query, 0);
        *down = cg_database_column_int(query, 1);
    }
    cg_database_finalize(query);
    return result == CG_DATABASE_ROW;
}

int cg_character_sqlite_list(cg_database *database, const char *cdkey,
                            const cg_character_list_lookup *lookup,
                            char *output, size_t capacity, int *trial)
{
    cg_database_statement *query = NULL;
    char list[2048] = {0};
    size_t used = 0;
    int trial_value;
    int down;
    int result;

    if (database == NULL || cdkey == NULL || output == NULL || capacity == 0 ||
        trial == NULL) return -1;
    if (!prepare(database, "SELECT ServerName from tbl_lock WHERE CdKey=?", cdkey, &query)) return -1;
    result = cg_database_step(query);
    if (result == CG_DATABASE_ROW) {
        const char *server = (const char *)cg_database_column_text(query, 0);
        int length = snprintf(list, 256, "%s", server == NULL ? "" : server);

        if (length < 0) {
            cg_database_finalize(query);
            return -1;
        }
        result = cg_database_step(query);
        cg_database_finalize(query);
        if (result != CG_DATABASE_DONE && result != CG_DATABASE_ROW) return -1;
        if (result == CG_DATABASE_ROW) list[0] = '\0';
        used = strlen(list);
        if (used + 8 > capacity) return -1;
        memcpy(output, "locked:", 7);
        memcpy(output + 7, list, used + 1);
        return 0;
    }
    cg_database_finalize(query);
    if (result != CG_DATABASE_DONE) return -1;
    if (!cg_character_sqlite_user_flags(database, cdkey, &trial_value, &down)) return -1;
    if (!prepare(database,
        "SELECT Name,RegistNumber,DataPlaceNumber,FaceImageNumber,Lv, Vital,Str,Tough,Quick,Magic,Attrib_Earth,Attrib_Water,Attrib_Fire,Attrib_Wind,LoginCount,MainJob,RenewalFlg,BaseBaseImageNumber,titleID,guildID from tbl_character WHERE CdKey=?",
        cdkey, &query)) return -1;
    while ((result = cg_database_step(query)) == CG_DATABASE_ROW) {
        const char *columns[20];
        const char *job_name = NULL;
        cg_character_list_entry entry;
        char record[1024];
        size_t length;
        size_t i;
        int guild_available = 0;

        for (i = 0; i < 20; ++i) columns[i] = (const char *)cg_database_column_text(query, (int)i);
        if (lookup != NULL && lookup->job_name != NULL) {
            job_name = lookup->job_name(lookup->context, cg_database_column_int(query, 15));
        }
        if (lookup != NULL && lookup->guild_available != NULL) {
            guild_available = lookup->guild_available(lookup->context, cg_database_column_int(query, 19));
        }
        if (!cg_character_list_from_columns(columns, 20, job_name, guild_available, &entry) ||
            !cg_character_list_format(&entry, record, sizeof(record))) {
            cg_database_finalize(query);
            return -1;
        }
        length = strlen(record);
        if (length > sizeof(list) - 1 - used) length = sizeof(list) - 1 - used;
        memcpy(list + used, record, length);
        used += length;
        list[used] = '\0';
    }
    cg_database_finalize(query);
    if (result != CG_DATABASE_DONE || used >= capacity) return -1;
    memcpy(output, list, used + 1);
    *trial = trial_value;
    return 1;
}

static int delete_execute(cg_database *database, const char *sql, const char *cdkey,
                            int registration)
{
    cg_database_statement *query = NULL;
    int result;

    if (!prepare(database, sql, cdkey, &query)) return 0;
    result = cg_database_bind_int(query, 2, registration);
    if (result == CG_DATABASE_OK) result = cg_database_step(query);
    cg_database_finalize(query);
    return result == CG_DATABASE_DONE;
}

int cg_character_sqlite_delete(cg_database *database, const char *cdkey, int registration,
                                const cg_character_delete_hooks *hooks)
{
    static const char *const backups[] = {
        "REPLACE INTO tbl_character_bak SELECT * FROM tbl_character WHERE CdKey=? and RegistNumber=?",
        "REPLACE INTO tbl_item_bak SELECT * FROM tbl_item WHERE CdKey=? and RegistNumber=?",
        "REPLACE INTO tbl_pet_bak SELECT * FROM tbl_pet WHERE CdKey=? and RegistNumber=?",
        "REPLACE INTO tbl_skill_bak SELECT * FROM tbl_skill WHERE CdKey=? and RegistNumber=?",
        "REPLACE INTO tbl_addressbook_bak SELECT * FROM tbl_addressbook WHERE CdKey=? and RegistNumber=?"
    };
    static const char *const statements[] = {
        "DELETE from tbl_character WHERE CdKey=? and RegistNumber=?",
        "DELETE FROM tbl_skill WHERE CdKey=? and RegistNumber=?",
        "DELETE FROM tbl_addressbook WHERE CdKey=? and RegistNumber=?",
        "DELETE FROM tbl_item WHERE CdKey=? and RegistNumber=?",
        "DELETE FROM tbl_pet WHERE CdKey=? and RegistNumber=?"
    };
    cg_database_statement *query = NULL;
    int own_transaction;
    int result = 1;
    size_t i;

    if (database == NULL || cdkey == NULL) return 0;
    own_transaction = cg_database_get_autocommit(database);
    if (own_transaction && cg_database_exec(database, "BEGIN") != CG_DATABASE_OK) return 0;
    if (prepare(database,
            "SELECT guildID,titleID,sequence,Name from tbl_character where CdKey = ? and RegistNumber = ?",
            cdkey, &query)) {
        int status = cg_database_bind_int(query, 2, registration);

        if (status == CG_DATABASE_OK) status = cg_database_step(query);
        if (status == CG_DATABASE_DONE) {
            cg_database_finalize(query);
            result = -1;
            goto failed;
        }
        if (status == CG_DATABASE_ROW && hooks != NULL && hooks->before_delete != NULL) {
            const unsigned char *text = cg_database_column_text(query, 3);
            size_t length = (size_t)cg_database_column_bytes(query, 3);
            size_t position = 0;
            char name[32];

            if (text == NULL) length = 0;
            while (position < length && position < 31 && text[position] != '\0') {
                size_t width = cg_utf8_width(text[position]);

                if (width == 0 || width > length - position || width > 31 - position) break;
                position += width;
            }
            if (position != 0) memcpy(name, text, position);
            name[position] = '\0';
            hooks->before_delete(hooks->context, cdkey, registration,
                                    cg_database_column_int(query, 0), cg_database_column_int(query, 2), name);
        }
        cg_database_finalize(query);
    }
    /* The original ignores backup failures and does not retain addressbook deletion failure. */
    for (i = 0; i < sizeof(backups) / sizeof(backups[0]); ++i) {
        delete_execute(database, backups[i], cdkey, registration);
    }
    for (i = 0; i < sizeof(statements) / sizeof(statements[0]); ++i) {
        int status = delete_execute(database, statements[i], cdkey, registration);

        if (!status && i != 2) result = 0;
    }
    if (result && (!own_transaction || cg_database_exec(database, "COMMIT") == CG_DATABASE_OK)) {
        return 1;
    }
    result = 0;

failed:
    if (own_transaction) cg_database_exec(database, "ROLLBACK");
    return result;
}
