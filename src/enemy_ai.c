#include "enemy_ai.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_enemy_ai_load(const char *path, cg_enemy_ai_table **out)
{
    char line[256];
    cg_enemy_ai pending;
    cg_enemy_ai_table *table;
    size_t capacity = 0;
    size_t i;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    for (i = 0; i < 41; ++i) {
        pending.fields[i] = -1;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        field = line;
        for (i = 0; i < 41 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) {
                *next++ = '\0';
            }
            if (field[0] != '\0') {
                pending.fields[i] = atoi(field);
            }
            field = next;
        }
        if (i != 41) {
            continue;
        }
        if (table->count == capacity) {
            cg_enemy_ai *entries;
            size_t new_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                fclose(file);
                cg_enemy_ai_free(table);
                return CG_MAP_NO_MEMORY;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                fclose(file);
                cg_enemy_ai_free(table);
                return CG_MAP_NO_MEMORY;
            }
            table->entries = entries;
            capacity = new_capacity;
        }
        table->entries[table->count++] = pending;
        for (i = 0; i < 41; ++i) {
            pending.fields[i] = -1;
        }
    }
    if (ferror(file)) {
        fclose(file);
        cg_enemy_ai_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;
}

void cg_enemy_ai_free(cg_enemy_ai_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

int cg_enemy_ai_find_index(const cg_enemy_ai_table *table, int id)
{
    size_t i;

    if (table == NULL) {
        return -1;
    }
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].fields[0] == id) {
            return (int)i;
        }
    }
    return -1;
}

int cg_enemy_ai_get_rule(const cg_enemy_ai *ai, size_t slot, cg_enemy_ai_rule *rule)
{
    if (ai == NULL || rule == NULL || slot >= 10) return 0;
    rule->condition = ai->fields[1 + slot];
    rule->target = ai->fields[11 + slot];
    rule->action = ai->fields[21 + slot];
    rule->parameter = ai->fields[31 + slot];
    return 1;
}

static int condition_roll(int threshold, cg_enemy_ai_random random, void *context)
{
    int draw = random(context, 0, 99);

    if (draw < 0 || draw > 99) return -1;
    return draw <= threshold;
}

static int basic_condition(int type, const cg_enemy_ai_self_state *state,
                                 cg_enemy_ai_random random, void *context)
{
    int gate;

    if (random == NULL) return -1;
    if (((type >= 4 && type <= 10) || (type >= 90 && type <= 92)) && state == NULL) return -1;
    switch (type) {
    case 0:
    case 28:
        break;
    case 1:
    case 2:
    case 3:
        gate = type == 1 ? 76 : type == 2 ? 51 : 26;
        return condition_roll(gate - 1, random, context);
    case 4:
        if (state->hp != state->maximum_hp) return 0;
        break;
    case 5:
        if ((double)state->maximum_hp * 0.75 > (double)state->hp) return 0;
        break;
    case 6:
        if ((double)state->maximum_hp * 0.5 > (double)state->hp) return 0;
        break;
    case 7:
        if ((double)state->hp >= (double)state->maximum_hp * 0.5) return 0;
        break;
    case 8:
        if ((double)state->hp >= (double)state->maximum_hp * 0.25) return 0;
        break;
    case 9:
        if ((double)state->maximum_fp * 0.5 > (double)state->fp) return 0;
        break;
    case 10:
        if ((double)state->fp >= (double)state->maximum_fp * 0.5) return 0;
        break;
    case 90:
    case 91:
    case 92:
        if ((double)state->fp >= (double)state->maximum_fp *
            (type == 90 ? 0.25 : type == 91 ? 0.15 : 0.05)) return 0;
        break;
    default:
        return -1;
    }
    return 1;
}

int cg_enemy_ai_basic_condition(int type, int parameter, const cg_enemy_ai_self_state *state,
                                 cg_enemy_ai_random random, void *context)
{
    int result = basic_condition(type, state, random, context);

    return result <= 0 ? result : condition_roll(parameter, random, context);
}

static int member_count(const cg_enemy_ai_battle_state *battle, int side, int threshold)
{
    float rate = (float)((double)threshold * 0.01);
    int count = 0;
    size_t i;

    for (i = 0; i < 10; ++i) {
        const cg_enemy_ai_member *member = &battle->members[side][i];

        if (!member->valid || !member->active || (member->flags & 1) != 0 || member->hp <= 0) {
            continue;
        }
        if (threshold < 0 || (float)member->hp < (float)((float)member->maximum_hp * rate)) ++count;
    }
    return count;
}

static int status_count(const cg_enemy_ai_battle_state *battle, int side, int status, int absent)
{
    int count = 0;
    size_t i;

    for (i = 0; i < 10; ++i) {
        const cg_enemy_ai_member *member = &battle->members[side][i];

        if (!member->valid || !member->active || (member->flags & 1) != 0 || member->hp <= 0) {
            continue;
        }
        if (absent ? member->status[status] < 1 : member->status[status] > 0) ++count;
    }
    return count;
}

static int kind_count(const cg_enemy_ai_battle_state *battle, int side, int kind)
{
    int count = 0;
    size_t i;

    for (i = 0; i < 10; ++i) {
        const cg_enemy_ai_member *member = &battle->members[side][i];

        if (member->valid && member->active && (member->flags & 1) == 0 &&
            member->hp > 0 && member->kind == kind) ++count;
    }
    return count;
}

static int extended_count(const cg_enemy_ai_battle_state *battle, int type)
{
    int count = 0;
    size_t i;

    for (i = 0; i < 10; ++i) {
        const cg_enemy_ai_member *member = &battle->members[battle->self_side][i];
        int present;
        size_t first;

        if (!member->valid || !member->active || (member->flags & 1) != 0 || member->hp <= 0 ||
            !member->has_extended_state) continue;
        if (type == 50) present = member->extended_state[6] > 0;
        else {
            first = type == 51 || type == 52 ? 3 : 0;
            present = member->extended_state[first] > 0 ||
                      member->extended_state[first + 1] > 0 ||
                      member->extended_state[first + 2] > 0;
            if (type == 52 || type == 54) present = !present;
        }
        if (present) ++count;
    }
    return count;
}

static int weapon_count(const cg_enemy_ai_battle_state *battle)
{
    int count = 0;
    size_t i;

    for (i = 0; i < 10; ++i) {
        const cg_enemy_ai_member *member = &battle->members[battle->self_side][i];

        if (!member->valid || !member->active || (member->flags & 1) != 0 || member->hp <= 0) {
            continue;
        }
        if ((member->kind == 1 && member->action == 38 &&
             (uint32_t)member->tech_id - UINT32_C(200200) <= 10) ||
            ((uint32_t)member->weapon_type - 4 <= 2) || (member->weapon_flags & 0x70) != 0) {
            ++count;
        }
    }
    return count;
}

static int position_present(const cg_enemy_ai_battle_state *battle, int position)
{
    size_t i;

    for (i = 0; i < 10; ++i) {
        const cg_enemy_ai_member *member = &battle->members[battle->self_side ^ 1][i];

        if (member->valid && member->active && member->position == position) return 1;
    }
    return 0;
}

int cg_enemy_ai_test_condition(int type,
                                  const cg_enemy_ai_self_state *self,
                                  const cg_enemy_ai_battle_state *battle,
                                  cg_enemy_ai_random random, void *context)
{
    int own;
    int opposing;
    int passes;
    int64_t round;
    uint32_t tick;
    static const int status_order[6] = {0, 4, 2, 1, 3, 5};

    if ((type >= 0 && type <= 10) || type == 28 || (type >= 90 && type <= 92)) {
        return basic_condition(type, self, random, context);
    }
    if (random == NULL || battle == NULL || battle->self_side < 0 || battle->self_side > 1) {
        return -1;
    }
    switch (type) {
    case 11:
    case 12:
        passes = member_count(battle, battle->self_side ^ 1, type == 11 ? 50 : 25) > 0;
        break;
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
        passes = status_count(battle, battle->self_side ^ 1, status_order[type - 13], 0) > 0;
        break;
    case 19:
    case 20:
    case 21:
        own = member_count(battle, battle->self_side, -1);
        opposing = member_count(battle, battle->self_side ^ 1, -1);
        passes = type == 19 ? opposing == own : type == 20 ? opposing > own : opposing < own;
        break;
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
        opposing = member_count(battle, battle->self_side ^ 1, -1);
        if (type == 22) passes = opposing == 10;
        else if (type == 23) passes = opposing > 7;
        else if (type == 24) passes = opposing > 4;
        else if (type == 25) passes = opposing < 5;
        else if (type == 26) passes = opposing < 4;
        else passes = opposing < 2;
        break;
    case 31:
    case 32:
    case 33:
        own = member_count(battle, battle->self_side, -1);
        passes = own > member_count(battle, battle->self_side,
                                     type == 31 ? 100 : type == 32 ? 75 : 50);
        break;
    case 34:
    case 35:
        passes = member_count(battle, battle->self_side, type == 34 ? 50 : 25) > 0;
        break;
    case 36:
    case 37:
        own = weapon_count(battle);
        passes = type == 36 ? own > 0 : own == 0;
        break;
    case 29:
    case 30:
        own = battle->counters[battle->self_side];
        opposing = battle->counters[battle->self_side ^ 1];
        passes = type == 29 ? own <= opposing : own > opposing;
        break;
    case 38:
    case 39:
    case 40:
    case 41:
    case 42:
    case 43:
    case 44:
    case 45:
    case 46:
    case 47:
    case 48:
    case 49:
        passes = status_count(battle, battle->self_side, status_order[(type - 38) / 2],
                                (type - 38) % 2) > 0;
        break;
    case 50:
    case 51:
    case 52:
    case 53:
    case 54:
        passes = extended_count(battle, type) > 0;
        break;
    case 55:
        passes = (((uint32_t)battle->round + 1) & 1) == 0;
        break;
    case 56:
    case 57:
    case 87:
    case 88:
        round = (int64_t)battle->round + 1;
        if (round > INT32_MAX) round -= (int64_t)UINT32_MAX + 1;
        if (type == 56) passes = round != 0 && round % 2 == 1;
        else {
            int divisor = type == 57 ? 3 : type == 87 ? 4 : 5;

            passes = round >= divisor && round % divisor == 0;
        }
        break;
    case 60:
    case 61:
        own = kind_count(battle, battle->self_side, 3);
        passes = type == 60 ? own > 0 : own == 0;
        break;
    case 58:
    case 59:
        tick = (((battle->timestamp + UINT32_C(0xc517fa19)) % UINT32_C(0x278d00)) %
                UINT32_C(0x34bc0)) % UINT32_C(0x1c20);
        if (type == 58) {
            passes = ((UINT32_C(0xf8007f) >> (tick / 300)) & 1) == 0 &&
                     tick > UINT32_C(0x4af) && tick < UINT32_C(0x12c0);
        }
        else passes = tick / 300 - UINT32_C(0x13) < 5 || tick < UINT32_C(0x4b0);
        break;
    case 62:
    case 63:
    case 64:
    case 65:
    case 66:
    case 67:
    case 68:
    case 69:
    case 70:
    case 71:
        passes = position_present(battle, type - 52);
        break;
    case 72:
    case 73:
    case 74:
    case 75:
    case 76:
    case 77:
    case 78:
    case 79:
    case 80:
    case 81:
        passes = !position_present(battle, type - 62);
        break;
    case 82:
    case 83:
    case 84:
    case 85:
    case 86:
        own = kind_count(battle, battle->self_side, 1);
        passes = type == 82 ? own == 1 : type == 86 ? own == 5 : own > type - 82;
        break;
    case 89:
        passes = battle->round == 0;
        break;
    case 93:
    case 94:
        opposing = battle->side_markers[battle->self_side ^ 1];
        passes = type == 93 ? opposing != 0 : opposing == 0;
        break;
    default:
        return -1;
    }
    return passes != 0;
}

int cg_enemy_ai_battle_condition(int type, int parameter,
                                  const cg_enemy_ai_self_state *self,
                                  const cg_enemy_ai_battle_state *battle,
                                  cg_enemy_ai_random random, void *context)
{
    int result = cg_enemy_ai_test_condition(type, self, battle, random, context);

    return result <= 0 ? result : condition_roll(parameter, random, context);
}
