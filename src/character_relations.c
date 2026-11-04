#include "character_relations.h"

#include <sqlite3.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>
#include <stdio.h>

int cg_character_rows_clone(const cg_character_rows *source, cg_character_rows **out)
{
    cg_character_rows *pending;
    size_t i;

    if (source == NULL || out == NULL || (source->count != 0 && source->rows == NULL) ||
        source->count > SIZE_MAX / sizeof(*pending->rows)) return 0;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    if (source->count != 0) {
        pending->rows = calloc(source->count, sizeof(*pending->rows));
        if (pending->rows == NULL) goto failed;
    }
    for (i = 0; i < source->count; ++i) {
        if (!cg_character_snapshot_clone(source->rows[i], pending->rows + pending->count)) goto failed;
        ++pending->count;
    }
    *out = pending;
    return 1;

failed:
    cg_character_rows_free(pending);
    return 0;
}

void cg_character_rows_free(cg_character_rows *rows)
{
    size_t i;

    if (rows == NULL) return;
    for (i = 0; i < rows->count; ++i) cg_character_snapshot_free(rows->rows[i]);
    free(rows->rows);
    free(rows);
}

static int replace_rows(sqlite3 *database, const char *cdkey, int registration,
                        const cg_character_rows *rows, cg_character_relation relation)
{
    static const char *const deletes[4] = {
        "DELETE FROM tbl_skill WHERE CdKey=? and RegistNumber=?",
        "DELETE FROM tbl_addressbook WHERE CdKey=? and RegistNumber=?",
        "DELETE FROM tbl_item WHERE CdKey=? and RegistNumber=?",
        "DELETE FROM tbl_pet WHERE CdKey=? and RegistNumber=?"
    };
    static const char *const prefixes[4] = {
        "INSERT INTO tbl_skill VALUES (", "INSERT INTO tbl_addressbook VALUES(",
        "INSERT INTO tbl_item VALUES (", "INSERT INTO tbl_pet VALUES("
    };
    static const size_t widths[4] = {5, 12, 96, 110};
    static const size_t owners[4] = {SIZE_MAX, 0, 91, 99};
    char insert_sql[256];
    size_t width;
    size_t owner;
    size_t parameters;
    size_t prefix_length;
    sqlite3_stmt *remove = NULL;
    sqlite3_stmt *insert = NULL;
    size_t i;
    int result = 0;

    if (database == NULL || cdkey == NULL || rows == NULL ||
        (rows->count != 0 && rows->rows == NULL) ||
        relation < CG_CHARACTER_SKILLS || relation > CG_CHARACTER_PETS) return 0;
    width = widths[relation];
    owner = owners[relation];
    parameters = relation == CG_CHARACTER_SKILLS ? width + 2 : width;
    prefix_length = strlen(prefixes[relation]);
    if (parameters > (sizeof(insert_sql) - prefix_length - 1) / 2) return 0;
    memcpy(insert_sql, prefixes[relation], prefix_length);
    for (i = 0; i < parameters; ++i) {
        insert_sql[prefix_length + i * 2] = '?';
        insert_sql[prefix_length + i * 2 + 1] = i + 1 == parameters ? ')' : ',';
    }
    insert_sql[prefix_length + parameters * 2] = '\0';
    for (i = 0; i < rows->count; ++i) {
        const cg_character_snapshot *row = rows->rows[i];
        size_t column;

        if (row == NULL || row->count != width || row->values == NULL || row->lengths == NULL) return 0;
        for (column = 0; column < width; ++column) {
            if (column == owner || (owner != SIZE_MAX && column == owner + 1)) continue;
            if (row->values[column] != NULL && row->lengths[column] > INT_MAX) return 0;
        }
    }
    if (rows->count != 0 && sqlite3_prepare_v2(database, insert_sql, -1, &insert, NULL) != SQLITE_OK) goto done;
    if (sqlite3_prepare_v2(database, deletes[relation], -1, &remove, NULL) != SQLITE_OK ||
        sqlite3_bind_text(remove, 1, cdkey, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(remove, 2, registration) != SQLITE_OK ||
        sqlite3_step(remove) != SQLITE_DONE) goto done;
    for (i = 0; i < rows->count; ++i) {
        const cg_character_snapshot *row = rows->rows[i];
        size_t column;
        int key_parameter = owner == SIZE_MAX ? 1 : (int)owner + 1;

        if (sqlite3_bind_text(insert, key_parameter, cdkey, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
            sqlite3_bind_int(insert, key_parameter + 1, registration) != SQLITE_OK) goto done;
        for (column = 0; column < width; ++column) {
            int parameter = (int)column + (relation == CG_CHARACTER_SKILLS ? 3 : 1);
            int bound;

            if (column == owner || (owner != SIZE_MAX && column == owner + 1)) continue;
            if (row->values[column] == NULL) bound = sqlite3_bind_null(insert, parameter);
            else bound = sqlite3_bind_text(insert, parameter, (const char *)row->values[column],
                                            (int)row->lengths[column], SQLITE_TRANSIENT);
            if (bound != SQLITE_OK) goto done;
        }
        if (sqlite3_step(insert) != SQLITE_DONE || sqlite3_reset(insert) != SQLITE_OK ||
            sqlite3_clear_bindings(insert) != SQLITE_OK) goto done;
    }
    result = 1;

done:
    if (sqlite3_finalize(remove) != SQLITE_OK) result = 0;
    if (sqlite3_finalize(insert) != SQLITE_OK) result = 0;
    return result;
}

int cg_character_skills_replace(sqlite3 *database, const char *cdkey, int registration,
                                const cg_character_rows *rows)
{
    return replace_rows(database, cdkey, registration, rows, CG_CHARACTER_SKILLS);
}

int cg_character_addressbook_replace(sqlite3 *database, const char *cdkey, int registration,
                                    const cg_character_rows *rows)
{
    return replace_rows(database, cdkey, registration, rows, CG_CHARACTER_ADDRESSBOOK);
}

int cg_character_items_replace(sqlite3 *database, const char *cdkey, int registration,
                                const cg_character_rows *rows)
{
    return replace_rows(database, cdkey, registration, rows, CG_CHARACTER_ITEMS);
}

int cg_character_pets_replace(sqlite3 *database, const char *cdkey, int registration,
                                const cg_character_rows *rows)
{
    return replace_rows(database, cdkey, registration, rows, CG_CHARACTER_PETS);
}

static int load_relations(sqlite3 *database, const char *cdkey, int registration,
                            cg_character_relation relation, int complete_items, cg_character_rows **out)
{
    static const char *const queries[] = {
        "SELECT SkillNum,SkillID,SkillLevel,SkillExp,SeqNo FROM tbl_skill WHERE CdKey=? and RegistNumber=?",
        "SELECT CdKey, RegistNumber, DataPlaceNumber, Level, GraphicNo, RegistSeqNumber, ToRegistNumber, ToCdKey, CharName, OwnTitle, ToGuildID, ToGuildTitleID FROM tbl_addressbook WHERE CdKey=? and RegistNumber=?",
        "SELECT * from tbl_item WHERE CdKey=? and RegistNumber=? and IsPoolItem <= ?",
        "SELECT * from tbl_pet WHERE CdKey=? and RegistNumber=?"
    };
    static const size_t widths[] = {5, 12, 96, 110};
    cg_character_rows *rows = NULL;
    sqlite3_stmt *query = NULL;
    size_t capacity = 0;
    int result;

    if (database == NULL || cdkey == NULL || out == NULL ||
        relation < CG_CHARACTER_SKILLS || relation > CG_CHARACTER_PETS) return 0;
    if (sqlite3_prepare_v2(database, relation == CG_CHARACTER_ITEMS && complete_items ?
            "SELECT * from tbl_item WHERE CdKey=? and RegistNumber=?" : queries[relation],
            -1, &query, NULL) != SQLITE_OK) return 0;
    if (sqlite3_bind_text(query, 1, cdkey, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(query, 2, registration) != SQLITE_OK ||
        (relation == CG_CHARACTER_ITEMS && !complete_items &&
            sqlite3_bind_int(query, 3, 2) != SQLITE_OK)) goto failed;
    rows = calloc(1, sizeof(*rows));
    if (rows == NULL) goto failed;
    while ((result = sqlite3_step(query)) == SQLITE_ROW) {
        cg_character_snapshot *row;
        size_t i;

        if ((size_t)sqlite3_column_count(query) != widths[relation]) goto failed;
        if (rows->count == capacity) {
            size_t next = capacity == 0 ? 8 : capacity * 2;
            cg_character_snapshot **pending;

            if (capacity > SIZE_MAX / 2 || next > SIZE_MAX / sizeof(*pending)) goto failed;
            pending = realloc(rows->rows, next * sizeof(*pending));
            if (pending == NULL) goto failed;
            rows->rows = pending;
            capacity = next;
        }
        row = calloc(1, sizeof(*row));
        if (row == NULL) goto failed;
        rows->rows[rows->count++] = row;
        row->values = calloc(widths[relation], sizeof(*row->values));
        row->lengths = calloc(widths[relation], sizeof(*row->lengths));
        if (row->values == NULL || row->lengths == NULL) goto failed;
        row->count = widths[relation];
        for (i = 0; i < row->count; ++i) {
            const unsigned char *value;
            int length;

            if (sqlite3_column_type(query, (int)i) == SQLITE_NULL) continue;
            value = sqlite3_column_text(query, (int)i);
            length = sqlite3_column_bytes(query, (int)i);
            if (value == NULL || length < 0) goto failed;
            row->values[i] = malloc((size_t)length + 1);
            if (row->values[i] == NULL) goto failed;
            memcpy(row->values[i], value, (size_t)length);
            row->values[i][length] = '\0';
            row->lengths[i] = (size_t)length;
        }
    }
    if (result != SQLITE_DONE) goto failed;
    sqlite3_finalize(query);
    *out = rows;
    return 1;

failed:
    sqlite3_finalize(query);
    cg_character_rows_free(rows);
    return 0;
}

int cg_character_relations_load(sqlite3 *database, const char *cdkey, int registration,
                                cg_character_relation relation, cg_character_rows **out)
{
    return load_relations(database, cdkey, registration, relation, 0, out);
}

int cg_character_items_load_complete(sqlite3 *database, const char *cdkey, int registration,
                                        cg_character_rows **out)
{
    return load_relations(database, cdkey, registration, CG_CHARACTER_ITEMS, 1, out);
}

static void addressbook_text(char output[32], const cg_character_snapshot *row, size_t column)
{
    size_t size = 0;

    if (row->values[column] != NULL) {
        while (size < 31 && size < row->lengths[column] && row->values[column][size] != '\0') ++size;
        memcpy(output, row->values[column], size);
    }
    output[size] = '\0';
}

int cg_character_addressbook_remove(cg_character_addressbook_entry entries[60], int slot)
{
    if (entries == NULL || (uint32_t)slot >= 60u) return 0;
    memset(entries + slot, 0, sizeof(*entries));
    return 1;
}

int cg_character_addressbook_read(const cg_character_rows *rows, cg_character_addressbook_entry out[60])
{
    size_t i;

    if (rows == NULL || out == NULL || (rows->count != 0 && rows->rows == NULL)) return 0;
    memset(out, 0, 60 * sizeof(*out));
    for (i = 0; i < rows->count; ++i) {
        const cg_character_snapshot *row = rows->rows[i];
        cg_character_addressbook_entry *entry;
        int slot;

        if (row == NULL || row->count != 12 || row->values == NULL || row->lengths == NULL) continue;
        slot = row->values[2] == NULL ? 0 : atoi((const char *)row->values[2]);
        if ((uint32_t)slot >= 60u) continue;
        entry = out + slot;
        entry->present = 1;
        entry->level = row->values[3] == NULL ? 0 : atoi((const char *)row->values[3]);
        entry->image = row->values[4] == NULL ? 0 : atoi((const char *)row->values[4]);
        entry->sequence = row->values[5] == NULL ? 0 : atoi((const char *)row->values[5]);
        entry->registration = row->values[6] == NULL ? 0 : atoi((const char *)row->values[6]);
        addressbook_text(entry->cdkey, row, 7);
        addressbook_text(entry->name, row, 8);
        addressbook_text(entry->own_title, row, 9);
        entry->guild_id = row->values[10] == NULL ? 0 : atoi((const char *)row->values[10]);
        entry->guild_title_id = row->values[11] == NULL ? 0 : atoi((const char *)row->values[11]);
    }
    return 1;
}


int cg_character_addressbook_write(const cg_character_addressbook_entry entries[60], const char *cdkey,
                                    int32_t registration, cg_character_rows **out)
{
    cg_character_rows *pending;
    size_t i;

    if (entries == NULL || cdkey == NULL || out == NULL) return 0;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    pending->rows = calloc(60, sizeof(*pending->rows));
    if (pending->rows == NULL) goto failed;
    for (i = 0; i < 60; ++i) {
        const cg_character_addressbook_entry *entry = entries + i;
        cg_character_snapshot *row;
        int32_t numbers[12] = {0};
        size_t column;

        if (!entry->present) continue;
        if (memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL ||
            memchr(entry->name, '\0', sizeof(entry->name)) == NULL ||
            memchr(entry->own_title, '\0', sizeof(entry->own_title)) == NULL) goto failed;
        row = calloc(1, sizeof(*row));
        if (row == NULL) goto failed;
        pending->rows[pending->count++] = row;
        row->values = calloc(12, sizeof(*row->values));
        row->lengths = calloc(12, sizeof(*row->lengths));
        if (row->values == NULL || row->lengths == NULL) goto failed;
        row->count = 12;
        numbers[1] = registration;
        numbers[2] = (int32_t)i;
        numbers[3] = entry->level;
        numbers[4] = entry->image;
        numbers[5] = entry->sequence;
        numbers[6] = entry->registration;
        numbers[10] = entry->guild_id;
        numbers[11] = entry->guild_title_id;
        for (column = 0; column < row->count; ++column) {
            const char *text;
            char number[16];
            size_t size;

            if (column == 0) text = cdkey;
            else if (column == 7) text = entry->cdkey;
            else if (column == 8) text = entry->name;
            else if (column == 9) text = entry->own_title;
            else {
                int written = snprintf(number, sizeof(number), "%d", (int)numbers[column]);

                if (written < 0 || (size_t)written >= sizeof(number)) goto failed;
                text = number;
            }
            size = strlen(text);
            if (size == SIZE_MAX) goto failed;
            row->values[column] = malloc(size + 1);
            if (row->values[column] == NULL) goto failed;
            memcpy(row->values[column], text, size + 1);
            row->lengths[column] = size;
        }
    }
    *out = pending;
    return 1;

failed:
    cg_character_rows_free(pending);
    return 0;
}
