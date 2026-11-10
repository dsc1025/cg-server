#include "npc_data.h"
#include "resource_text.h"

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
    if (strcmp(type, "Warp") == 0) return 7;
    if (strcmp(type, "Itemshop2") == 0) return 25;
    if (strcmp(type, "Event") == 0) return 29;
    if (strcmp(type, "StandEnemy") == 0) return 40;
    if (strcmp(type, "BossBox") == 0) return 41;
    if (strcmp(type, "Pilot") == 0) return 42;
    if (strcmp(type, "MineMaster") == 0) return 44;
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

static cg_map_result read_records(FILE *file, const char *path, iconv_t converter, cg_npc_table *table,
                                    cg_encounter_dungeon_lookup lookup, void *context)
{
    char line[65536];
    char converted[sizeof(line)];
    unsigned char value[16384];
    size_t line_number = 0;

    while (fgets(line, sizeof(line), file) != NULL) {
        cg_npc_record record = {0};
        char *field;
        size_t column;
        size_t length;

        ++line_number;
        if (line[0] == '#' || line[0] == '\n') continue;
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            fprintf(stderr, "%s:%zu: NPC row cannot be converted to CP950\n", path, line_number);
            return CG_MAP_INVALID_FORMAT;
        }
        field = converter == (iconv_t)-1 ? line : converted;
        field[strcspn(field, "\r\n")] = '\0';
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
    iconv_t converter = (iconv_t)-1;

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
    result = cg_resource_text_open(file, &converter);
    if (result != CG_MAP_OK) goto done;
    result = read_records(file, path, converter, table, lookup, context);
    if (result != CG_MAP_OK) goto done;
    table->base_count = table->count;
    if (stored != NULL) result = read_records(stored, stored_path, (iconv_t)-1, table, lookup, context);

done:
    if (converter != (iconv_t)-1) iconv_close(converter);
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

cg_map_result cg_npc_register_dungeon(cg_npc_table *table, const cg_npc_record *record, size_t *index)
{
    cg_npc_record pending;
    size_t slot;
    size_t length;

    if (table == NULL || record == NULL || index == NULL || table->count > table->capacity ||
        table->base_count > table->count || (table->capacity != 0 && table->entries == NULL) ||
        record->fields[0] != 1 || record->argument == NULL || cg_npc_type_name(record->type) == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    for (slot = table->base_count; slot < table->count; ++slot) {
        if (table->entries[slot].argument == NULL && table->entries[slot].fields[0] == 0) break;
    }
    if (slot == table->capacity) return CG_MAP_NO_MEMORY;
    length = strlen((const char *)record->argument);
    if (length == SIZE_MAX) return CG_MAP_NO_MEMORY;
    pending = *record;
    pending.created_count = 0;
    pending.creation_time[0] = 0;
    pending.creation_time[1] = 0;
    pending.argument = malloc(length + 1);
    if (pending.argument == NULL) return CG_MAP_NO_MEMORY;
    memcpy(pending.argument, record->argument, length + 1);
    table->entries[slot] = pending;
    if (slot == table->count) ++table->count;
    *index = slot;
    return CG_MAP_OK;
}

cg_map_result cg_npc_clone_dungeon(cg_npc_table *table, int template_number, int number, int sequence,
                                    const cg_map_file *map, int x, int y, int direction, size_t *index)
{
    cg_npc_record pending;
    size_t source;

    if (table == NULL || map == NULL || index == NULL || table->count > table->capacity ||
        (table->count != 0 && table->entries == NULL) || map->id == 0 || map->id > INT_MAX ||
        x < 0 || y < 0 || x >= map->width || y >= map->height || direction < 0 || direction > 7) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    for (source = 0; source < table->count; ++source) {
        if (table->entries[source].argument != NULL && table->entries[source].fields[1] == template_number) break;
    }
    if (source == table->count) return CG_MAP_NOT_FOUND;
    pending = table->entries[source];
    pending.fields[0] = 1;
    pending.fields[1] = number;
    pending.fields[2] = sequence;
    pending.fields[3] = 1;
    pending.fields[4] = 1;
    pending.fields[5] = 1;
    pending.fields[6] = (int)map->id;
    for (size_t i = 7; i <= 14; i += 2) {
        pending.fields[i] = x;
        pending.fields[i + 1] = y;
    }
    pending.fields[17] = direction;
    pending.fields[19] = 0;
    pending.fields[20] = 1;
    pending.fields[21] = 0;
    return cg_npc_register_dungeon(table, &pending, index);
}

cg_map_result cg_npc_register_dungeon_warp(cg_npc_table *table, const cg_map_warp *warp,
                                            int number, size_t *index)
{
    cg_npc_record pending = {0};
    char argument[256];
    int length;

    if (warp == NULL || !warp->dynamic || warp->source_group > INT_MAX ||
        warp->destination_group > INT_MAX) return CG_MAP_INVALID_ARGUMENT;
    length = snprintf(argument, sizeof(argument), "%d|%d|%d|%d|15|%d|%d|%d|0|0|0|0|0|%d|",
        (int)warp->destination_group, warp->destination_floor, warp->destination_x, warp->destination_y,
        warp->condition_item, warp->condition_flags[0], warp->condition_flags[1], warp->source_flag);
    if (length < 0 || (size_t)length >= sizeof(argument)) return CG_MAP_INVALID_FORMAT;
    pending.type = 0;
    pending.argument = (unsigned char *)argument;
    pending.fields[0] = 1;
    pending.fields[1] = number;
    pending.fields[2] = warp->sequence;
    pending.fields[3] = 1;
    pending.fields[4] = 1;
    pending.fields[5] = (int)warp->source_group;
    pending.fields[6] = warp->source_floor;
    for (size_t i = 7; i <= 14; i += 2) {
        pending.fields[i] = warp->source_x;
        pending.fields[i + 1] = warp->source_y;
    }
    pending.fields[18] = warp->source_image;
    pending.fields[20] = 1;
    return cg_npc_register_dungeon(table, &pending, index);
}

int cg_npc_release_dungeon(cg_npc_table *table, size_t index)
{
    cg_npc_record *record;

    if (table == NULL || table->count > table->capacity || table->base_count > table->count ||
        table->entries == NULL || index < table->base_count || index >= table->count) return 0;
    record = table->entries + index;
    if (record->fields[0] != 1 || record->argument == NULL) return 0;
    free(record->argument);
    memset(record, 0, sizeof(*record));
    return 1;
}

void cg_npc_free(cg_npc_table *table)
{
    size_t i;

    if (table == NULL) return;
    for (i = 0; i < table->count; ++i) free(table->entries[i].argument);
    free(table->entries);
    free(table);
}
