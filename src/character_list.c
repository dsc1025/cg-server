#include "character_list.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cg_character_list_format(const cg_character_list_entry *entry,
                                char *output, size_t capacity)
{
    char record[1024];
    size_t job_length;
    int length;

    if (entry == NULL || entry->name == NULL || entry->job_name == NULL ||
        output == NULL || capacity == 0) return 0;
    job_length = strlen(entry->job_name);
    if (job_length > 62) {
        job_length = 62;
        while (job_length != 0 && ((unsigned char)entry->job_name[job_length] & 0xc0) == 0x80) --job_length;
    }
    length = snprintf(record, sizeof(record),
        "%s|%d\\z%d\\z%d\\z%d\\z%d\\z%d\\z%d\\z%d\\z%d\\z%d\\z%d\\z%d\\z%d\\z%s\\z%d\\z%.*s\\z%d\\z%d\\z%d|",
        entry->name, entry->data_place, entry->face_image, entry->level,
        entry->vital / 100, entry->strength / 100, entry->toughness / 100,
        entry->quickness / 100, entry->magic / 100,
        entry->earth, entry->water, entry->fire, entry->wind, entry->login_count,
        entry->name, entry->registration, (int)job_length, entry->job_name,
        entry->renewal, entry->base_image, entry->guild_title);
    if (length < 0) return 0;
    if ((size_t)length >= sizeof(record)) return 0;
    if ((size_t)length >= capacity) return 0;
    memcpy(output, record, (size_t)length + 1);
    return 1;
}

int cg_character_list_build(const cg_character_list_entry *entries, size_t count,
                            char *output, size_t capacity)
{
    char list[2048];
    char record[1024];
    size_t used = 0;
    size_t i;

    if ((entries == NULL && count != 0) || output == NULL || capacity == 0) return 0;
    list[0] = '\0';
    for (i = 0; i < count; ++i) {
        size_t length;
        size_t remaining = sizeof(list) - 1 - used;

        if (!cg_character_list_format(entries + i, record, sizeof(record))) return 0;
        length = strlen(record);
        if (length > remaining) return 0;
        memcpy(list + used, record, length);
        used += length;
        list[used] = '\0';
    }
    if (used >= capacity) return 0;
    memcpy(output, list, used + 1);
    return 1;
}

int cg_character_list_from_columns(const char *const *columns, size_t count,
                                    const char *job_name, int guild_available,
                                    cg_character_list_entry *entry)
{
    cg_character_list_entry pending = {0};
    int values[20] = {0};
    size_t i;

    if (columns == NULL || count != 20 || entry == NULL) return 0;
    for (i = 1; i < 20; ++i) {
        if (columns[i] != NULL) values[i] = atoi(columns[i]);
    }
    pending.name = columns[0] == NULL ? "" : columns[0];
    pending.registration = values[1];
    pending.data_place = values[2];
    pending.face_image = values[3];
    pending.level = values[4];
    pending.vital = values[5];
    pending.strength = values[6];
    pending.toughness = values[7];
    pending.quickness = values[8];
    pending.magic = values[9];
    pending.earth = values[10];
    pending.water = values[11];
    pending.fire = values[12];
    pending.wind = values[13];
    pending.login_count = values[14];
    pending.job_name = job_name == NULL ? "?" : job_name;
    pending.renewal = columns[16] == NULL ? -1 : values[16];
    pending.base_image = values[17];
    pending.guild_title = columns[18] == NULL || columns[19] == NULL ||
                          values[19] == -1 || !guild_available ? -1 : values[18];
    *entry = pending;
    return 1;
}
