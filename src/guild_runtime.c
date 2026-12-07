#include "guild_runtime.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct cg_guild_registry_node {
    cg_guild guild;
    cg_guild_registry_node *next;
};

void cg_guild_registry_clear(cg_guild_registry *registry)
{
    if (registry == NULL) return;
    while (registry->created != NULL) {
        cg_guild_registry_node *node = registry->created;

        registry->created = node->next;
        free(node);
    }
}

static int32_t integer(const cg_character_snapshot *row, size_t column, int32_t fallback)
{
    return row->values[column] == NULL ? fallback : atoi((const char *)row->values[column]);
}

static void copy_text(char *output, size_t capacity, const unsigned char *text, size_t length)
{
    size_t used = 0;

    if (text == NULL) length = 0;
    while (used < length && text[used] != '\0' && used < capacity - 1) {
        size_t width = text[used] >= 0x80 ? 2 : 1;

        if (width > length - used || width > capacity - used - 1) break;
        used += width;
    }
    if (used != 0) memcpy(output, text, used);
    output[used] = '\0';
}

int cg_guild_read(const cg_character_snapshot *row, int32_t default_floor,
                    int32_t member_count, cg_guild *out)
{
    cg_guild pending = {0};
    size_t i;

    if (row == NULL || out == NULL || row->count < 76 || row->values == NULL || row->lengths == NULL) return 0;
    pending.id = integer(row, 0, -1);
    copy_text(pending.cdkey, sizeof(pending.cdkey), row->values[1], row->lengths[1]);
    pending.registration = integer(row, 2, -1);
    pending.server_number = integer(row, 3, -1);
    pending.room_type = integer(row, 4, -1);
    copy_text(pending.name, sizeof(pending.name), row->values[5], row->lengths[5]);
    copy_text(pending.room_name, sizeof(pending.room_name), row->values[6], row->lengths[6]);
    copy_text(pending.brief, sizeof(pending.brief), row->values[7], row->lengths[7]);
    pending.create_time = integer(row, 8, -1);
    pending.last_access = integer(row, 9, -1);
    pending.floor = integer(row, 10, -1);
    if (pending.floor == -1) pending.floor = default_floor;
    for (i = 0; i < 32; ++i) {
        size_t column = 11 + i * 2;

        copy_text(pending.titles[i], sizeof(pending.titles[i]), row->values[column], row->lengths[column]);
        pending.permissions[i] = integer(row, column + 1, 0);
    }
    pending.mark = integer(row, 75, 0);
    pending.member_count = member_count;
    for (i = 0; i < 110; ++i) pending.members[i].character_number = -1;
    *out = pending;
    return 1;
}

int cg_guild_update_title(cg_guild *guild, int title, int32_t permissions, const char *name)
{
    if (guild == NULL || name == NULL || title < 0 || title >= 32) return 0;
    copy_text(guild->titles[title], sizeof(guild->titles[title]), (const unsigned char *)name, strlen(name));
    guild->permissions[title] = name[0] == '\0' ? 0 : permissions;
    return 1;
}

int cg_guild_set_title(cg_guild *guild, uint32_t title, uint32_t permissions, const char *name)
{
    if (guild == NULL || name == NULL || title >= 32u) return 0;
    permissions = title == 0 ? 0x9fu : permissions | 0x40u;
    copy_text(guild->titles[title], sizeof(guild->titles[title]), (const unsigned char *)name, strlen(name));
    guild->permissions[title] = permissions <= INT32_MAX ? (int32_t)permissions : -1 - (int32_t)(UINT32_MAX - permissions);
    return 1;
}

int cg_guild_set_names(cg_guild *guild, const char *name, const char *room_name, uint32_t current_time)
{
    char next_name[32] = {0};
    char next_room[32] = {0};
    int changed = 0;

    if (guild == NULL || name == NULL || room_name == NULL ||
        memchr(guild->name, '\0', sizeof(guild->name)) == NULL ||
        memchr(guild->room_name, '\0', sizeof(guild->room_name)) == NULL) return -1;
    copy_text(next_name, sizeof(next_name), (const unsigned char *)name, strlen(name));
    copy_text(next_room, sizeof(next_room), (const unsigned char *)room_name, strlen(room_name));
    if (strcmp(guild->name, next_name) != 0) changed |= 4;
    if (strcmp(guild->room_name, next_room) != 0) changed |= 8;
    memcpy(guild->name, next_name, sizeof(guild->name));
    memcpy(guild->room_name, next_room, sizeof(guild->room_name));
    guild->updated_time = current_time <= INT32_MAX ? (int32_t)current_time : -1 - (int32_t)(UINT32_MAX - current_time);
    return changed;
}

int cg_guild_member_read(cg_guild *guild, const cg_character_snapshot *row)
{
    cg_guild_member pending = {0};
    int32_t maximum = -1;
    uint32_t next;
    size_t slot;
    size_t i;

    if (guild == NULL || row == NULL || row->count < 8 || row->values == NULL || row->lengths == NULL) return -1;
    for (slot = 0; slot < 110 && guild->members[slot].present; ++slot) {}
    if (slot == 110) return -1;
    for (i = 0; i < 110; ++i) {
        int32_t sequence = i == slot ? 0 : guild->members[i].sequence;

        if (sequence > maximum) maximum = sequence;
    }
    next = (uint32_t)maximum + 1u;
    pending.work_78 = next <= INT32_MAX ? (int32_t)next : -1 - (int32_t)(UINT32_MAX - next);
    pending.present = 1;
    pending.level = integer(row, 0, 0);
    pending.image = integer(row, 1, 0);
    pending.sequence = integer(row, 2, 0);
    pending.registration = integer(row, 3, 0);
    copy_text(pending.cdkey, sizeof(pending.cdkey), row->values[4], row->lengths[4]);
    copy_text(pending.name, sizeof(pending.name), row->values[5], row->lengths[5]);
    pending.title_id = integer(row, 6, 0);
    pending.work_74 = pending.title_id;
    copy_text(pending.own_title, sizeof(pending.own_title), row->values[7], row->lengths[7]);
    pending.guild_id = guild->id;
    pending.character_number = -1;
    guild->members[slot] = pending;
    return (int)slot;
}

int cg_guild_guardian_read(cg_guild *guild, const cg_character_snapshot *row)
{
    cg_guild_guardian *guardian;
    int32_t index;
    int32_t active;
    size_t column;

    if (guild == NULL || row == NULL || row->count != 83 || row->values == NULL || row->lengths == NULL ||
        integer(row, 0, 0) != guild->id) return 0;
    index = integer(row, 1, 0);
    if ((uint32_t)index >= 3u) return 0;
    guardian = guild->guardians + index;
    active = integer(row, 5, 0);
    if (active == 0) {
        memset(guardian, 0, sizeof(*guardian));
        return 1;
    }
    guardian->active = active;
    copy_text(guardian->name, sizeof(guardian->name), row->values[6], row->lengths[6]);
    for (column = 7; column < 42; ++column) guardian->fields[column - 7] = integer(row, column, 0);
    guardian->type = integer(row, 82, 0);
    return 1;
}

int cg_guild_guardian_link(cg_guild_guardian *guardian, const cg_guild_monster_table *definitions)
{
    int32_t index;

    if (guardian == NULL) return -1;
    if (guardian->active == 0) return 0;
    if (definitions == NULL || (definitions->count != 0 && definitions->entries == NULL)) return -1;
    index = guardian->fields[0];
    if (index < 0 || (size_t)index >= definitions->count) return -1;
    guardian->enemy_id = definitions->entries[index].fields[4];
    return 1;
}

const char *cg_guild_guardian_name(const cg_guild *guild, int display_slot)
{
    size_t i;

    if (guild == NULL || (unsigned)display_slot >= 3u) return NULL;
    for (i = 0; i < 3; ++i) {
        const cg_guild_guardian *guardian = guild->guardians + i;

        if (guardian->active == 1 && guardian->display_slot == display_slot) return guardian->name;
    }
    return NULL;
}

static cg_guild_member *allocate_member(cg_guild *guild)
{
    cg_guild_member *member = NULL;
    int32_t sequence = -1;
    uint32_t next;
    size_t i;

    if (guild == NULL) return NULL;
    for (i = 0; i < 110; ++i) {
        if (!guild->members[i].present) {
            member = guild->members + i;
            break;
        }
    }
    if (member == NULL) return NULL;
    memset(member, 0, sizeof(*member));
    for (i = 0; i < 110; ++i) {
        if (guild->members[i].sequence > sequence) sequence = guild->members[i].sequence;
    }
    next = (uint32_t)sequence + 1u;
    member->sequence = next <= INT32_MAX ? (int32_t)next : -1 - (int32_t)(UINT32_MAX - next);
    member->work_78 = member->sequence;
    member->present = 1;
    member->character_number = -1;
    return member;
}

cg_guild_member *cg_guild_member_add(cg_guild *guild, const char *cdkey, int32_t registration, const char *record)
{
    cg_guild_member *member;
    uint32_t count;

    if (guild == NULL || cdkey == NULL || record == NULL ||
        cg_guild_member_identity(guild, cdkey, registration) != NULL) return NULL;
    member = allocate_member(guild);
    if (member == NULL) return NULL;
    copy_text(member->cdkey, sizeof(member->cdkey), (const unsigned char *)cdkey, strlen(cdkey));
    member->registration = registration;
    member->guild_id = guild->id;
    count = (uint32_t)guild->member_count + 1u;
    guild->member_count = count <= INT32_MAX ? (int32_t)count : -1 - (int32_t)(UINT32_MAX - count);
    cg_guild_member_update(member, record);
    return member;
}

cg_guild_member *cg_guild_member_create(cg_guild *guild, cg_character_login_state *owner,
                                        int character_number, int32_t server_number)
{
    cg_guild_member *member;

    if (guild == NULL || owner == NULL ||
        memchr(owner->cdkey, '\0', sizeof(owner->cdkey)) == NULL ||
        memchr(owner->name, '\0', sizeof(owner->name)) == NULL ||
        memchr(owner->own_title, '\0', sizeof(owner->own_title)) == NULL) return NULL;
    member = allocate_member(guild);
    if (member == NULL) return NULL;
    member->work_74 = 31;
    member->title_id = 31;
    member->level = owner->integers[8];
    member->image = owner->integers[53];
    member->registration = owner->integers[49];
    memcpy(member->cdkey, owner->cdkey, sizeof(member->cdkey));
    memcpy(member->name, owner->name, sizeof(member->name));
    memcpy(member->own_title, owner->own_title, sizeof(member->own_title));
    member->guild_id = guild->id;
    member->online_server = server_number;
    member->character_number = character_number;
    owner->guild_id = guild->id;
    owner->guild_title_id = 31;
    owner->guild_sequence = member->sequence;
    memset(owner->guild_closeness, 0, sizeof(owner->guild_closeness));
    owner->guild_sort = 0;
    return member;
}

cg_guild *cg_guild_find_member(cg_guild_registry *registry, const char *cdkey, int32_t registration,
                              cg_guild_member **out)
{
    if (out == NULL) return NULL;
    *out = NULL;
    if (registry == NULL || (registry->count != 0 && registry->entries == NULL)) return NULL;
    for (size_t i = 0; i < registry->count; ++i) {
        *out = cg_guild_member_identity(registry->entries + i, cdkey, registration);
        if (*out != NULL) return registry->entries + i;
    }
    for (cg_guild_registry_node *node = registry->created; node != NULL; node = node->next) {
        *out = cg_guild_member_identity(&node->guild, cdkey, registration);
        if (*out != NULL) return &node->guild;
    }
    return NULL;
}

cg_guild *cg_guild_find(cg_guild_registry *registry, int32_t id)
{
    cg_guild_registry_node *node;
    size_t i;

    if (registry == NULL || id < 0 || (registry->count != 0 && registry->entries == NULL)) return NULL;
    for (i = 0; i < registry->count; ++i) {
        if (registry->entries[i].id == id) return registry->entries + i;
    }
    for (node = registry->created; node != NULL; node = node->next) {
        if (node->guild.id == id) return &node->guild;
    }
    return NULL;
}

cg_guild *cg_guild_register_created(cg_guild_registry *registry, const cg_guild *created)
{
    if (registry == NULL || created == NULL || created->id < 0 ||
        (registry->count != 0 && registry->entries == NULL)) return NULL;
    cg_guild *guild = cg_guild_find(registry, created->id);
    if (guild != NULL) {
        if (guild->state != 2 || guild->dissolution_pending) return NULL;
        *guild = *created;
        return guild;
    }
    cg_guild_registry_node *node = malloc(sizeof(*node));
    if (node == NULL) return NULL;
    node->guild = *created;
    node->next = registry->created;
    registry->created = node;
    return &node->guild;
}

cg_guild_member *cg_guild_member_sequence(cg_guild *guild, int32_t sequence)
{
    size_t i;

    if (guild == NULL) return NULL;
    for (i = 0; i < 110; ++i) {
        if (guild->members[i].present && guild->members[i].sequence == sequence) return guild->members + i;
    }
    return NULL;
}

cg_guild_member *cg_guild_member_identity(cg_guild *guild, const char *cdkey, int32_t registration)
{
    size_t i;

    if (guild == NULL || cdkey == NULL) return NULL;
    for (i = 0; i < 110; ++i) {
        cg_guild_member *member = guild->members + i;

        if (member->present && member->registration == registration &&
            memchr(member->cdkey, '\0', sizeof(member->cdkey)) != NULL &&
            strcmp(member->cdkey, cdkey) == 0) return member;
    }
    return NULL;
}

static void update_field(const char **cursor, char output[128])
{
    const char *text = *cursor;
    const char *end;

    if (text == NULL) { output[0] = '\0'; return; }
    end = strchr(text, '|');
    copy_text(output, 128, (const unsigned char *)text, end == NULL ? strlen(text) : (size_t)(end - text));
    *cursor = end == NULL ? NULL : end + 1;
}

void cg_guild_initialize_titles(cg_guild *guild, const char *leader_title, const char *member_title)
{
    char field[128];
    if (leader_title == NULL) leader_title = "";
    if (member_title == NULL) member_title = "";
    copy_text(guild->titles[0], sizeof(guild->titles[0]), (const unsigned char *)leader_title, strlen(leader_title));
    guild->permissions[0] = 0x1f;
    for (int i = 1; i < 32; ++i) {
        snprintf(field, sizeof(field), "%s%2d", member_title, i);
        copy_text(guild->titles[i], sizeof(guild->titles[i]), (const unsigned char *)field, strlen(field));
        guild->permissions[i] = 0x40;
    }
}

static int guild_organization_integer(const char **cursor, int32_t *value)
{
    const char *start = *cursor;
    char *end;
    if (start == NULL) return 0;
    long long parsed = strtoll(start, &end, 10);
    if (end == start || (*end != '|' && *end != '\0') ||
        parsed < INT32_MIN || parsed > INT32_MAX) return 0;
    *value = (int32_t)parsed;
    *cursor = *end == '|' ? end + 1 : NULL;
    return 1;
}

cg_guild *cg_guild_organize(cg_guild_registry *registry, int32_t id, const char *record,
                            const char *leader_title, const char *member_title)
{
    cg_guild_registry_node *node;
    cg_guild *guild;
    const char *cursor = record;
    char field[128];
    size_t i;

    if (registry == NULL || id < 0 || record == NULL ||
        (registry->count != 0 && registry->entries == NULL)) return NULL;
    cg_guild *previous = cg_guild_find(registry, id);
    if (previous != NULL && (previous->state != 2 || previous->dissolution_pending)) return previous;
    node = calloc(1, sizeof(*node));
    if (node == NULL) return NULL;
    guild = &node->guild;
    guild->id = id;
    guild->room_type = -1;
    int valid_access = guild_organization_integer(&cursor, &guild->last_access);
    update_field(&cursor, field);
    if (!valid_access || field[0] == '\0' || strlen(field) >= sizeof(guild->cdkey) ||
        !guild_organization_integer(&cursor, &guild->registration) ||
        !guild_organization_integer(&cursor, &guild->server_number) ||
        !guild_organization_integer(&cursor, &guild->create_time) ||
        !guild_organization_integer(&cursor, &guild->floor)) {
        free(node);
        return NULL;
    }
    copy_text(guild->cdkey, sizeof(guild->cdkey), (const unsigned char *)field, strlen(field));
    if (previous != NULL && (guild->server_number != previous->server_number ||
        guild->create_time <= previous->create_time)) {
        free(node);
        return previous;
    }
    cg_guild_initialize_titles(guild, leader_title, member_title);
    for (i = 0; i < 110; ++i) guild->members[i].character_number = -1;
    if (previous != NULL) {
        *previous = *guild;
        free(node);
        return previous;
    }
    node->next = registry->created;
    registry->created = node;
    return guild;
}

static void unescape_text(char *text)
{
    size_t input = 0;
    size_t used = 0;

    while (text[input] != '\0') {
        unsigned char value = (unsigned char)text[input++];

        if (value >= 0x80 && text[input] != '\0') {
            text[used++] = (char)value;
            text[used++] = text[input++];
        } else if (value == '\\') {
            value = (unsigned char)text[input];
            if (value == '\0') break;
            ++input;
            if (value == 'n') text[used++] = '\n';
            else if (value == 'c') text[used++] = ',';
            else if (value == 'z') text[used++] = '|';
            else if (value == 'y') text[used++] = '\\';
        } else text[used++] = (char)value;
    }
    text[used] = '\0';
}

int cg_guild_member_update(cg_guild_member *member, const char *record)
{
    const char *cursor = record;
    char field[128];
    uint32_t mask;

    if (member == NULL || record == NULL) return 0;
    update_field(&cursor, field);
    mask = (uint32_t)atoi(field);
    if ((mask & 1u) != 0) {
        update_field(&cursor, field);
        unescape_text(field);
        copy_text(member->name, sizeof(member->name), (const unsigned char *)field, strlen(field));
    }
    if ((mask & 2u) != 0) {
        update_field(&cursor, field);
        unescape_text(field);
        copy_text(member->own_title, sizeof(member->own_title), (const unsigned char *)field, strlen(field));
    }
    if ((mask & 4u) != 0) {
        update_field(&cursor, field);
        member->sequence = atoi(field);
        member->work_78 = member->sequence;
    }
    if ((mask & 8u) != 0) {
        uint32_t title;

        update_field(&cursor, field);
        title = (uint32_t)atoi(field);
        member->title_id = title < 32u ? (int32_t)title : 31;
        member->work_74 = member->title_id;
    }
    if ((mask & 0x10u) != 0) {
        update_field(&cursor, field);
        member->level = atoi(field);
    }
    if ((mask & 0x20u) != 0) {
        update_field(&cursor, field);
        member->online_server = atoi(field);
    }
    if ((mask & 0x40u) != 0) {
        update_field(&cursor, field);
        member->image = atoi(field);
    }
    return 1;
}

int cg_guild_member_presence(cg_guild *guild, int32_t sequence, int32_t server_number, int32_t image)
{
    cg_guild_member *member = cg_guild_member_sequence(guild, sequence);

    if (member == NULL) return 0;
    member->online_server = server_number;
    member->image = image;
    return 1;
}

int cg_guild_member_addressbook(const cg_guild_member *member, cg_character_addressbook_entry *out)
{
    cg_character_addressbook_entry pending = {0};

    if (member == NULL || out == NULL || !member->present) return 0;
    pending.present = 1;
    pending.level = member->level;
    pending.image = member->image;
    pending.sequence = member->sequence;
    pending.online_server = member->online_server;
    pending.registration = member->registration;
    memcpy(pending.cdkey, member->cdkey, sizeof(pending.cdkey));
    memcpy(pending.name, member->name, sizeof(pending.name));
    memcpy(pending.own_title, member->own_title, sizeof(pending.own_title));
    pending.guild_id = member->guild_id;
    pending.guild_title_id = member->title_id;
    *out = pending;
    return 1;
}
