#include "character_titles.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

int cg_character_titles_read(const cg_character_snapshot *snapshot, cg_character_title out[48])
{
    cg_character_title pending[48];
    size_t i;

    if (snapshot == NULL || out == NULL || snapshot->count != 431 ||
        snapshot->values == NULL || snapshot->lengths == NULL) return 0;
    for (i = 0; i < 48; ++i) {
        size_t column = i < 24 ? 272 + i * 2 : 343 + (i - 24) * 2;

        pending[i].id = snapshot->values[column] == NULL ? 0 :
                            atoi((const char *)snapshot->values[column]);
        pending[i].maker = -1;
        if (pending[i].id != -1) {
            pending[i].maker = snapshot->values[column + 1] == NULL ? 0 :
                                atoi((const char *)snapshot->values[column + 1]);
        }
    }
    memcpy(out, pending, sizeof(pending));
    return 1;
}

int cg_character_titles_write(const cg_character_title titles[48],
                                const cg_character_snapshot *retained, cg_character_snapshot **out)
{
    cg_character_snapshot *pending;
    size_t i;

    if (titles == NULL || retained == NULL || retained->count != 431 || out == NULL ||
        !cg_character_snapshot_clone(retained, &pending)) return 0;
    for (i = 0; i < 96; ++i) {
        size_t slot = i / 2;
        size_t column = (slot < 24 ? 272 + slot * 2 : 343 + (slot - 24) * 2) + i % 2;
        int32_t value = i % 2 == 0 ? titles[slot].id : titles[slot].maker;
        unsigned char *text;
        char number[16];
        int length = snprintf(number, sizeof(number), "%d", (int)value);

        if (length < 0 || (size_t)length >= sizeof(number)) goto failed;
        text = malloc((size_t)length + 1);
        if (text == NULL) goto failed;
        memcpy(text, number, (size_t)length + 1);
        free(pending->values[column]);
        pending->values[column] = text;
        pending->lengths[column] = (size_t)length;
    }
    *out = pending;
    return 1;

failed:
    cg_character_snapshot_free(pending);
    return 0;
}

int cg_character_titles_view(const cg_character_title titles[48], const cg_title_names *names,
                                cg_world_title out[48])
{
    cg_world_title pending[48] = {0};
    size_t i;

    if (titles == NULL || names == NULL || out == NULL ||
        (names->count != 0 && names->entries == NULL)) return 0;
    for (i = 0; i < 48; ++i) {
        int index;

        if (titles[i].id < 0) continue;
        index = cg_title_names_find_index(names, titles[i].id);
        if (index < 0) continue;
        if (memchr(names->entries[index].name, '\0', sizeof(names->entries[index].name)) == NULL) return 0;
        pending[i].present = 1;
        pending[i].id = titles[i].id;
        pending[i].maker = titles[i].maker;
        memcpy(pending[i].name, names->entries[index].name, sizeof(pending[i].name));
    }
    memcpy(out, pending, sizeof(pending));
    return 1;
}

int32_t cg_character_titles_add(cg_character_title titles[48], const cg_title_names *names, int32_t id)
{
    int32_t maximum = -1;
    int empty = -1;
    size_t i;

    if (titles == NULL || names == NULL || id < 0 ||
        (names->count != 0 && names->entries == NULL) ||
        cg_title_names_find_index(names, id) < 0) return 0;
    for (i = 0; i < 48; ++i) {
        if (titles[i].id == id) return 0;
        if (titles[i].id == -1) {
            if (empty == -1) empty = (int)i;
        } else if (titles[i].id >= 0 && cg_title_names_find_index(names, titles[i].id) >= 0) {
            if (titles[i].maker > maximum) maximum = titles[i].maker;
        } else {
            titles[i].id = -1;
            titles[i].maker = -1;
        }
    }
    if (empty == -1) return 0;
    titles[empty].id = id;
    titles[empty].maker = maximum == INT32_MAX ? INT32_MIN : maximum + 1;
    return id;
}

int cg_character_titles_remove(cg_character_title titles[48], const cg_title_names *names,
                                int32_t id, int32_t *equipped_slot)
{
    size_t i;
    int removed = 0;

    if (titles == NULL || names == NULL || equipped_slot == NULL || id < 0 ||
        (names->count != 0 && names->entries == NULL) ||
        cg_title_names_find_index(names, id) < 0) return 0;
    for (i = 0; i < 48; ++i) {
        if (titles[i].id != id) continue;
        if (*equipped_slot == (int32_t)i) *equipped_slot = -1;
        titles[i].id = -1;
        titles[i].maker = -1;
        removed = 1;
    }
    return removed;
}

static int compare_value(int32_t value, int argument, int operation)
{
    switch (operation) {
    case 0: return value <= argument;
    case 1: return value >= argument;
    case 2: return value != argument;
    case 3: return value > argument;
    case 4: return value < argument;
    case 5: return value == argument;
    default: return 0;
    }
}

static const cg_character_inventory_entry *title_inventory_item(const cg_character_title_context *context,
                                                                size_t slot)
{
    if (context->item != NULL) return context->item(context->item_context, slot);
    return context->inventory + slot;
}

static int title_condition(const cg_character_title_context *context, int type,
                            const int arguments[20], int operation)
{
    static const int fields[51] = {
        -1, -1, -1, 61, -1, -1, 11, 12, 13, 14, 15, 57, 58, 59, 50, 16,
        28, 29, 30, 31, 34, 35, 36, 54, 67, 68, 69, 70, 71, 72, 73, 74,
        75, 76, 245, -1, -1, -1, -1, -1, -1, -1, -1, -1, 2, -1, -1,
        -1, -1, -1, -1
    };
    int32_t value;
    size_t i;

    if (type == 2) return 1;
    /* Native SKILL validation rejects the copied character used by title evaluation. */
    if (type == 5 || type == 50) return 0;
    if (type == 49) {
        uint32_t event = (uint32_t)arguments[0];
        uint32_t adjusted = arguments[0] < 0 ? event + 31u : event;

        if (arguments[0] == -1 || adjusted >= 1024) return 0;
        return ((uint32_t)context->state->integers[83 + adjusted / 32] >> (event & 31u)) & 1u;
    }
    if (type == 0 || type == 1) {
        size_t count = context->inventory_count;

        if (type == 1 && count > 8) count = 8;
        if (operation == 2) {
            if (arguments[0] == -1) return 1;
            for (i = 0; i < count; ++i) {
                const cg_character_inventory_entry *entry = title_inventory_item(context, i);

                if (entry != NULL && entry->present && entry->item.fields[0] == arguments[0]) return 0;
            }
            return 1;
        }
        for (i = 0; i < 20 && arguments[i] != -1; ++i) {
            size_t slot;

            for (slot = 0; slot < count; ++slot) {
                const cg_character_inventory_entry *entry = title_inventory_item(context, slot);

                if (entry != NULL && entry->present && entry->item.fields[63] != 0 &&
                    compare_value(entry->item.fields[0], arguments[i], operation)) return 1;
            }
        }
        return 0;
    }
    if (fields[type] >= 0) value = context->state->integers[fields[type]];
    else if (type == 4) value = context->status->fame;
    else if (type >= 35 && type <= 41) value = context->status->values[type - 35];
    else if (type == 42 || type == 43) value = context->status->values[0];
    else if (type >= 45 && type <= 48) value = context->details->fields[type - 45];
    else return 0;
    for (i = 0; i < 20 && arguments[i] != -1; ++i) {
        if (compare_value(value, arguments[i], operation)) return 1;
    }
    return 0;
}

int cg_character_titles_update(cg_character_title titles[48], const cg_title_names *names,
                                const cg_title_rules *rules, int event,
                                const cg_character_title_context *context, int *added, int *removed)
{
    struct title_result {
        int id;
        int matched;
    } *results;
    cg_character_title_context copied;
    cg_character_login_state state;
    size_t count = 0;
    size_t i;
    int additions = 0;
    int removals = 0;

    if (titles == NULL || names == NULL || rules == NULL || context == NULL ||
        context->state == NULL || context->status == NULL || context->details == NULL ||
        added == NULL || removed == NULL || event < 0 || event > 2 ||
        (names->count != 0 && names->entries == NULL) ||
        (rules->count != 0 && rules->entries == NULL) ||
        (context->inventory_count != 0 && context->inventory == NULL && context->item == NULL) ||
        rules->count > SIZE_MAX / sizeof(*results)) return 0;
    results = calloc(rules->count == 0 ? 1 : rules->count, sizeof(*results));
    if (results == NULL) return 0;
    state = *context->state;
    copied = *context;
    copied.state = &state;
    for (i = 0; i < rules->count; ++i) {
        const cg_title_rule *rule = rules->entries + i;
        int matched = 1;
        size_t slot;
        size_t group;

        if (event != 0 && rule->event_flags[event - 1] != 1) continue;
        for (slot = 0; slot < 20 && rule->arguments[slot][0] != -1; ++slot) {
            if (rule->types[slot] < 0 || rule->types[slot] > 50) {
                free(results);
                return 0;
            }
            if (!title_condition(&copied, rule->types[slot], rule->arguments[slot],
                                    rule->operators[slot])) {
                matched = 0;
                break;
            }
        }
        for (group = 0; group < count; ++group) {
            if (results[group].id == rule->title_id) break;
        }
        if (group == count) {
            results[count].id = rule->title_id;
            ++count;
        }
        if (matched) results[group].matched = 1;
    }
    for (i = 0; i < count; ++i) {
        if (results[i].id == -1) break;
        if (results[i].matched) {
            if (cg_character_titles_add(titles, names, results[i].id) != 0) ++additions;
        } else {
            removals += cg_character_titles_remove(titles, names, results[i].id,
                                                    &context->state->integers[62]);
        }
    }
    free(results);
    *added = additions;
    *removed = removals;
    return 1;
}
