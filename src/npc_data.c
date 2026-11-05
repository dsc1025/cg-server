#include "npc_data.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const types[] = {
    "Warp", "Jobsmaster", "Skillmaster", "Skillmasterd", "TownPeople", "Boltac",
    "Itemshop", "Healer", "Event", "StandEnemy", "BossBox", "Pilot", "SimpleTrade",
    "MineMaster", "Windowman", "Itemshop2", "Itemshop3", "Windowhealer", "HouseMaster",
    "HouseWarp", "Injurydoctor", "Dengon", "Judgeman", "Repairman", "Bankman",
    "Billboard", "Techshop", "Titleman", "Spiritman", "Brushman", "DuelRanking",
    "Timecard", "GoldRanking", "Disemployment", "Charm", "Mic", "Petshop", "Equipman",
    "Windowhealer2", "HouseWarp2", "Dust", "WatchEvent", "ItemCount", "GuildNew",
    "GuildDel", "GuildWarp", "GldMonMaster", "SEPlay", "WatchEx", "ItemBox",
    "GuildMonster", "FoodBox", "DustBox", "orthopedist", "ItemboxEX", "guildtax",
    "PlayerSearch", "Vehicle", "TechshopEX", "exchanger", "replaceGM"
};

int cg_npc_fixed_runtime_kind(const cg_npc_record *definition)
{
    const char *type;

    if (definition == NULL || definition->argument == NULL ||
        definition->fields[7] != definition->fields[9] ||
        definition->fields[8] != definition->fields[10]) return 0;
    type = cg_npc_type_name(definition->type);
    if (type == NULL) return 0;
    if (strcmp(type, "Itemshop2") == 0) return 25;
    if (strcmp(type, "Event") == 0) return 29;
    if (strcmp(type, "HouseMaster") == 0) return 45;
    if (strcmp(type, "HouseWarp2") == 0) return 46;
    return 0;
}

const char *cg_npc_type_name(int type)
{
    if (type < 0 || (size_t)type >= sizeof(types) / sizeof(types[0])) return NULL;
    return types[type];
}

static int find_type(const char *name)
{
    size_t i;

    for (i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
        const unsigned char *first = (const unsigned char *)name;
        const unsigned char *second = (const unsigned char *)types[i];

        while (*first != '\0' && *second != '\0') {
            unsigned int a = *first;
            unsigned int b = *second;

            if (a >= 'A' && a <= 'Z') a += 'a' - 'A';
            if (b >= 'A' && b <= 'Z') b += 'a' - 'A';
            if (a != b) break;
            ++first;
            ++second;
        }
        if (*first == '\0' && *second == '\0') return (int)i;
    }
    return -1;
}

static void copy_field(unsigned char *out, size_t capacity, const char *text, int delimited)
{
    size_t length = strlen(text);

    if (delimited || length >= capacity) {
        size_t position = 0;

        while (position < length && position < capacity - 1) {
            size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

            if (width > length - position || width > capacity - 1 - position) break;
            position += width;
        }
        length = position;
    }
    memcpy(out, text, length);
    out[length] = '\0';
}

static cg_map_result count_records(FILE *file, size_t *count)
{
    char line[65536];

    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (*count == SIZE_MAX / sizeof(cg_npc_record)) return CG_MAP_NO_MEMORY;
        ++*count;
    }
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) return CG_MAP_IO_ERROR;
    return CG_MAP_OK;
}

static cg_map_result read_records(FILE *file, cg_npc_table *table,
                                    cg_encounter_dungeon_lookup lookup, void *context)
{
    char line[65536];
    unsigned char value[16384];

    while (fgets(line, sizeof(line), file) != NULL) {
        cg_npc_record record = {0};
        char *field = line;
        size_t column;
        size_t length;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (column = 0; column < 25 && field != NULL; ++column) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            copy_field(value, sizeof(value), field, next != NULL);
            if (column == 0) {
                record.type = find_type((const char *)value);
                if (record.type < 0) break;
            } else if (column == 1) {
                copy_field(record.name, sizeof(record.name), (const char *)value, 0);
            } else if (column < 24) {
                int number = atoi((const char *)value);

                if (column >= 9 && column <= 12 && number < 0) {
                    uint32_t absolute = 0u - (uint32_t)number;

                    number = absolute <= INT_MAX ? (int)absolute :
                                 -1 - (int)(UINT32_MAX - absolute);
                }
                record.fields[column - 2] = number;
                if (column == 4 && record.fields[0] == 1 &&
                    (lookup == NULL || !lookup(context, record.fields[1], record.fields[2]))) {
                    break;
                }
            }
            field = next;
        }
        if (column != 25) continue;
        if (table->count >= table->capacity) return CG_MAP_INVALID_FORMAT;
        length = strlen((const char *)value) + 1;
        record.argument = malloc(length);
        if (record.argument == NULL) return CG_MAP_NO_MEMORY;
        memcpy(record.argument, value, length);
        table->entries[table->count++] = record;
    }
    return ferror(file) ? CG_MAP_IO_ERROR : CG_MAP_OK;
}

cg_map_result cg_npc_load(const char *path, const char *stored_path, size_t reserve_count,
                            cg_encounter_dungeon_lookup lookup, void *context,
                            cg_npc_table **out)
{
    cg_npc_table *table;
    FILE *file;
    FILE *stored = NULL;
    cg_map_result result;

    if (path == NULL || out == NULL ||
        reserve_count > SIZE_MAX / sizeof(cg_npc_record)) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    table->capacity = reserve_count;
    result = count_records(file, &table->capacity);
    if (result != CG_MAP_OK) goto done;
    if (stored_path != NULL) stored = fopen(stored_path, "rb");
    if (stored != NULL) {
        result = count_records(stored, &table->capacity);
        if (result != CG_MAP_OK) goto done;
    }
    if (table->capacity != 0) {
        table->entries = calloc(table->capacity, sizeof(*table->entries));
        if (table->entries == NULL) {
            result = CG_MAP_NO_MEMORY;
            goto done;
        }
    }
    result = read_records(file, table, lookup, context);
    if (result != CG_MAP_OK) goto done;
    table->base_count = table->count;
    if (stored != NULL) result = read_records(stored, table, lookup, context);

done:
    fclose(file);
    if (stored != NULL) fclose(stored);
    if (result != CG_MAP_OK) {
        cg_npc_free(table);
        return result;
    }
    *out = table;
    return CG_MAP_OK;
}

cg_map_result cg_npc_save_dungeons(const char *path, const cg_npc_table *table)
{
    FILE *file;
    size_t i;
    int failed = 0;

    if (path == NULL || table == NULL || table->count > table->capacity ||
        (table->count != 0 && table->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    for (i = 0; i < table->count; ++i) {
        const cg_npc_record *record = &table->entries[i];

        if (record->fields[0] == 1 &&
            (cg_npc_type_name(record->type) == NULL || record->argument == NULL)) {
            return CG_MAP_INVALID_FORMAT;
        }
    }
    file = fopen(path, "wb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    for (i = 0; i < table->count && !failed; ++i) {
        const cg_npc_record *record = &table->entries[i];
        size_t j;

        if (record->fields[0] != 1) continue;
        if (fprintf(file, "%s\t%.*s\t", cg_npc_type_name(record->type),
                    (int)sizeof(record->name), (const char *)record->name) < 0) {
            failed = 1;
            break;
        }
        for (j = 0; j < 22; ++j) {
            if (fprintf(file, "%d\t", record->fields[j]) < 0) {
                failed = 1;
                break;
            }
        }
        if (!failed && (fputs((const char *)record->argument, file) == EOF ||
                        fputc('\n', file) == EOF)) failed = 1;
    }
    if (fclose(file) != 0) failed = 1;
    return failed ? CG_MAP_IO_ERROR : CG_MAP_OK;
}

void cg_npc_free(cg_npc_table *table)
{
    size_t i;

    if (table == NULL) return;
    for (i = 0; i < table->count; ++i) free(table->entries[i].argument);
    free(table->entries);
    free(table);
}
