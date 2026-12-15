#include "character_skills.h"
#include "utf8.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static int32_t integer(const cg_character_snapshot *row, size_t column)
{
    return row->values[column] == NULL ? 0 : atoi((const char *)row->values[column]);
}

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_character_skill_add_experience(cg_character_login_state *owner, cg_character_skill *skill,
                                        const cg_skill_table *definitions, const cg_job_table *jobs,
                                        const cg_skill_exp_table *experience, int32_t amount,
                                        cg_character_skill_experience_result *result)
{
    cg_character_skill_experience_result pending = {0};
    const cg_skill_record *definition;
    int index;
    int group;
    int32_t level;
    size_t i;

    if (owner == NULL || owner->integers[0] != 1 || skill == NULL || definitions == NULL ||
        jobs == NULL || experience == NULL || result == NULL || experience->level_count > 128 ||
        (experience->count != 0 && experience->entries == NULL)) return 0;
    if (amount == 0 || skill->level >= cg_skill_job_limit(definitions, jobs, skill->id, owner->integers[50])) goto done;
    index = cg_skill_find_index(definitions, skill->id);
    if (index < 0) return 0;
    definition = definitions->entries + index;
    skill->experience = signed_value((uint32_t)skill->experience + (uint32_t)amount);
    pending.changed = 1;
    group = cg_skill_exp_find_index(experience, definition->fields[8]);
    if (group < 0) goto done;
    pending.refresh = 1;
    level = skill->level;
    if (level < 0 || (size_t)level >= experience->level_count ||
        experience->entries[group].values[level] > skill->experience) goto done;
    skill->level = signed_value((uint32_t)level + 1u);
    pending.level_changed = 1;
    if (owner->integers[51] > 0 && level > 3) {
        for (i = 0; i < 3; ++i) {
            int32_t current = owner->integers[57 + i];
            int32_t delta = definition->fields[12 + i];
            int32_t total = signed_value((uint32_t)current + (uint32_t)delta);

            if (total > 100) delta = signed_value(100u - (uint32_t)current);
            else if (total < 0) delta = current;
            pending.bonuses[i] = delta;
            owner->integers[57 + i] = signed_value((uint32_t)current + (uint32_t)delta);
        }
    }
    owner->integers[60] = signed_value((uint32_t)owner->integers[60] + 1u);
    if (owner->integers[60] > 100) owner->integers[60] = 100;

done:
    *result = pending;
    return 1;
}

int cg_character_skill_option_value(const cg_character_login_state *owner, const cg_tech_record *tech,
                                    const char *marker, int32_t base, const cg_character_skill_option_context *options,
                                    int32_t *value, int *selected_suit)
{
    int32_t pending = base;
    int selected = -1;
    size_t i;

    if (owner == NULL || tech == NULL || marker == NULL || value == NULL || selected_suit == NULL) return 0;
    if (owner->integers[0] != 1 || options == NULL || options->count == 0) goto done;
    if (options->suits == NULL || options->active == NULL || options->random == NULL ||
        (options->suits->count != 0 && options->suits->entries == NULL) || options->suits->count > INT32_MAX) return 0;
    for (i = 0; i < options->count; ++i) {
        const cg_suit_record *suit = cg_suit_find(options->suits, options->active[i]);
        const char *text;
        int delta = 0;
        int roll;

        if (suit == NULL || suit->fields[1] != 0) continue;
        if (suit->fields[2] == 0 && suit->fields[3] != tech->fields[2]) continue;
        if (suit->fields[2] == 1 && suit->fields[3] != tech->fields[0]) continue;
        roll = options->random(options->context, 0, 100);
        if (roll < 0 || roll > 100) return 0;
        if (roll > suit->fields[4]) continue;
        selected = (int)(suit - options->suits->entries);
        if (memchr(suit->text[1], '\0', sizeof(suit->text[1])) == NULL) return 0;
        text = strstr(suit->text[1], marker);
        if (text != NULL && sscanf(text + strlen(marker), "%d", &delta) != 1) break;
        pending = signed_value((uint32_t)pending + (uint32_t)delta);
        break;
    }
done:
    *value = pending;
    *selected_suit = selected;
    return 1;
}

int cg_character_riding_rate(const cg_character_login_state *owner, const cg_tech_record *tech,
                                const cg_character_skill_option_context *options, int32_t *rate, int *selected_suit)
{
    const char *marker;
    int base = 0;

    if (owner == NULL || tech == NULL || rate == NULL || selected_suit == NULL ||
        memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    marker = strstr((const char *)tech->text[2], "DD:");
    if (marker == NULL) {
        *rate = 0;
        *selected_suit = -1;
        return 1;
    }
    if (sscanf(marker + 3, "%d", &base) != 1) base = 0;
    return cg_character_skill_option_value(owner, tech, "DD:", base, options, rate, selected_suit);
}

int cg_character_riding_steps(const cg_character_login_state *owner, const cg_tech_record *tech,
                                int32_t loyalty, const cg_character_skill_option_context *options,
                                int32_t *steps, int *selected_suit)
{
    const char *marker;
    int base;
    int32_t rate = 100;
    int selected = -1;

    if (owner == NULL || owner->integers[0] != 1 || steps == NULL || selected_suit == NULL) return 0;
    if (tech != NULL) {
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
        marker = strstr((const char *)tech->text[2], "CH:");
        if (marker != NULL) {
            if (sscanf(marker + 3, "%d", &base) != 1 ||
                !cg_character_skill_option_value(owner, tech, "CH:", base, options, &rate, &selected)) return 0;
        }
    }
    if (loyalty < 20) loyalty = 20;
    *steps = signed_value((uint32_t)loyalty * (uint32_t)rate) / 100;
    *selected_suit = selected;
    return 1;
}

int cg_character_skill_fp_cost(const cg_character_login_state *owner, const cg_character_skill *runtime,
                                size_t count, const cg_skill_table *definitions, const cg_tech_record *tech,
                                int32_t *cost)
{
    const cg_skill_record *definition;
    int32_t pending;
    int32_t rate;
    int job;
    int index;
    size_t i;

    if (owner == NULL || owner->integers[0] != 1 || (count != 0 && runtime == NULL) ||
        definitions == NULL || tech == NULL || cost == NULL ||
        (definitions->count != 0 && definitions->entries == NULL)) return 0;
    index = cg_skill_find_index(definitions, tech->fields[2]);
    if (index < 0) {
        *cost = 0;
        return 1;
    }
    definition = definitions->entries + index;
    pending = tech->fields[8];
    for (i = 0; i < count; ++i) {
        volatile double fraction;
        volatile double adjusted;

        if (runtime[i].id != definition->fields[0]) continue;
        rate = signed_value(100u - (uint32_t)runtime[i].cost_adjustment);
        if (rate < 1) rate = 1;
        fraction = (double)(float)rate * 0.01;
        adjusted = fraction * (double)pending;
        pending = adjusted >= -2147483648.0 && adjusted < 2147483648.0 ? (int32_t)adjusted : INT32_MIN;
        break;
    }
    job = definition->fields[16];
    if ((uint32_t)job - 200u > 0x117u && job != 1010 && job != 0 && owner->integers[52] == job) {
        pending = pending < 2 ? pending == 1 : pending / 2;
    }
    *cost = pending;
    return 1;
}

int cg_character_pet_skill_cost_rate(const cg_character_login_state *owner,
                                    const cg_skill_table *skills, const cg_job_table *jobs,
                                    const cg_tech_table *techs, const int32_t *tech_ids,
                                    size_t count, int32_t level_limit,
                                    const cg_character_skill_option_context *options,
                                    int32_t *rate, int *selected_suit)
{
    const cg_tech_record *tech = NULL;
    int32_t pending = 1000;
    int selected = -1;
    int limit;
    size_t i;

    if (rate == NULL || selected_suit == NULL ||
        (count != 0 && tech_ids == NULL)) return 0;
    if (owner == NULL) goto done;
    if (owner->integers[0] != 1 || skills == NULL || jobs == NULL || techs == NULL ||
        (techs->count != 0 && techs->entries == NULL)) return 0;
    limit = cg_skill_job_limit(skills, jobs, 71, owner->integers[50]);
    if (owner->integers[8] < level_limit) level_limit = owner->integers[8];
    for (i = count; i != 0; --i) {
        int index = cg_tech_find_index(techs, tech_ids[i - 1]);
        const char *marker;
        int value;

        if (index < 0) continue;
        tech = &techs->entries[index];
        if (tech->fields[2] != 71 || tech->fields[3] > limit ||
            signed_value(((uint32_t)tech->fields[3] - 1u) * 10u) > level_limit) continue;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
        marker = strstr((const char *)tech->text[2], "AR:");
        if (marker == NULL) continue;
        if (sscanf(marker + 3, "%d", &value) == 1) pending = value;
        break;
    }
    if (i == 0 || options == NULL || options->count == 0) goto done;
    if (options->suits == NULL || options->active == NULL || options->random == NULL ||
        (options->suits->count != 0 && options->suits->entries == NULL) ||
        options->suits->count > INT32_MAX) return 0;
    for (i = 0; i < options->count; ++i) {
        const cg_suit_record *suit = cg_suit_find(options->suits, options->active[i]);
        const char *marker;
        int delta = 0;
        int roll;

        if (suit == NULL || suit->fields[1] != 0) continue;
        if (suit->fields[2] == 0 && suit->fields[3] != tech->fields[2]) continue;
        if (suit->fields[2] == 1 && suit->fields[3] != tech->fields[0]) continue;
        roll = options->random(options->context, 0, 100);
        if (roll < 0 || roll > 100) return 0;
        if (roll > suit->fields[4]) continue;
        selected = (int)(suit - options->suits->entries);
        if (memchr(suit->text[1], '\0', sizeof(suit->text[1])) == NULL) return 0;
        marker = strstr(suit->text[1], "AR:");
        if (marker != NULL && sscanf(marker + 3, "%d", &delta) != 1) break;
        pending = signed_value((uint32_t)pending + (uint32_t)delta);
        break;
    }
done:
    *rate = pending;
    *selected_suit = selected;
    return 1;
}

int cg_character_skill_read(const cg_character_snapshot *row, cg_character_skill *out)
{
    cg_character_skill pending = {0};

    if (row == NULL || out == NULL || row->count != 5 ||
        row->values == NULL || row->lengths == NULL) return 0;
    pending.slot = integer(row, 0);
    pending.id = integer(row, 1);
    pending.level = integer(row, 2);
    pending.experience = integer(row, 3);
    pending.sequence = integer(row, 4);
    *out = pending;
    return 1;
}

int cg_character_skill_write(const cg_character_skill *skill, cg_character_snapshot **out)
{
    cg_character_snapshot *pending;
    int32_t values[5];
    size_t i;

    if (skill == NULL || out == NULL) return 0;
    values[0] = skill->slot;
    values[1] = skill->id;
    values[2] = skill->level;
    values[3] = skill->experience;
    values[4] = skill->sequence;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    pending->values = calloc(5, sizeof(*pending->values));
    pending->lengths = calloc(5, sizeof(*pending->lengths));
    if (pending->values == NULL || pending->lengths == NULL) goto failed;
    pending->count = 5;
    for (i = 0; i < 5; ++i) {
        char number[16];
        int length = snprintf(number, sizeof(number), "%d", (int)values[i]);

        if (length < 0 || (size_t)length >= sizeof(number)) goto failed;
        pending->values[i] = malloc((size_t)length + 1);
        if (pending->values[i] == NULL) goto failed;
        memcpy(pending->values[i], number, (size_t)length + 1);
        pending->lengths[i] = (size_t)length;
    }
    *out = pending;
    return 1;

failed:
    cg_character_snapshot_free(pending);
    return 0;
}

int cg_character_skills_write(const cg_character_skill *skills, size_t count,
                                const cg_character_rows *retained, cg_character_rows **out)
{
    cg_character_rows *pending;
    size_t capacity;
    size_t i;

    if ((count != 0 && skills == NULL) || count > INT32_MAX || retained == NULL || out == NULL ||
        (retained->count != 0 && retained->rows == NULL) || retained->count > SIZE_MAX - count) return 0;
    capacity = retained->count + count;
    if (capacity > SIZE_MAX / sizeof(*pending->rows)) return 0;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    if (capacity != 0) {
        pending->rows = calloc(capacity, sizeof(*pending->rows));
        if (pending->rows == NULL) goto failed;
    }
    for (i = 0; i < retained->count; ++i) {
        const cg_character_snapshot *row = retained->rows[i];
        int slot;

        if (row == NULL || row->count != 5 || row->values == NULL || row->lengths == NULL) goto failed;
        slot = integer(row, 0);
        if (slot >= 0 && (size_t)slot < count) continue;
        if (!cg_character_snapshot_clone(row, pending->rows + pending->count)) goto failed;
        ++pending->count;
    }
    for (i = 0; i < count; ++i) {
        cg_character_skill skill;

        if (skills[i].id == -1) continue;
        skill = skills[i];
        skill.slot = (int32_t)i;
        if (!cg_character_skill_write(&skill, pending->rows + pending->count)) goto failed;
        ++pending->count;
    }
    *out = pending;
    return 1;

failed:
    cg_character_rows_free(pending);
    return 0;
}

int cg_character_skills_load(const cg_character_rows *rows, int slot_limit,
                                cg_character_skill **out)
{
    cg_character_skill *slots;
    size_t i;

    if (rows == NULL || out == NULL || slot_limit < 1 ||
        (size_t)slot_limit > SIZE_MAX / sizeof(*slots) ||
        (rows->count != 0 && rows->rows == NULL)) return 0;
    slots = calloc((size_t)slot_limit, sizeof(*slots));
    if (slots == NULL) return 0;
    for (i = 0; i < (size_t)slot_limit; ++i) {
        slots[i].slot = (int32_t)i;
        slots[i].id = -1;
        slots[i].level = 1;
        slots[i].sequence = -1;
    }
    for (i = 0; i < rows->count; ++i) {
        cg_character_skill skill;

        if (!cg_character_skill_read(rows->rows[i], &skill)) {
            free(slots);
            return 0;
        }
        if (skill.slot >= 0 && skill.slot < slot_limit) slots[skill.slot] = skill;
    }
    *out = slots;
    return 1;
}

int cg_character_skills_find(const cg_character_rows *rows, int slot, int slot_limit,
                                cg_character_skill *out)
{
    cg_character_skill pending;
    size_t i;
    int found = 0;

    if (rows == NULL || out == NULL || slot < 0 || slot >= slot_limit ||
        (rows->count != 0 && rows->rows == NULL)) return -1;
    for (i = 0; i < rows->count; ++i) {
        cg_character_skill skill;

        if (!cg_character_skill_read(rows->rows[i], &skill)) return -1;
        if (skill.slot != slot) continue;
        pending = skill;
        found = 1;
    }
    if (found) *out = pending;
    return found;
}

int cg_character_skill_prepare(cg_character_skill *skill, const cg_skill_table *skills,
                                const cg_job_table *jobs, const cg_skill_exp_table *experience,
                                int job_id)
{
    int index;
    int limit;

    if (skill == NULL || skills == NULL || jobs == NULL ||
        (experience != NULL && (experience->level_count > 128 ||
            (experience->count != 0 && experience->entries == NULL)))) return 0;
    index = cg_skill_find_index(skills, skill->id);
    if (index < 0) return 1;
    limit = cg_skill_job_limit(skills, jobs, skill->id, job_id);
    if (limit < 1) {
        skill->id = -1;
    } else if (skill->level < 1) {
        skill->level = 1;
    } else if (skill->level > limit) {
        int group = skills->entries[index].fields[8];

        skill->level = limit;
        index = cg_skill_exp_find_index(experience, group);
        if (index >= 0) {
            skill->experience = (size_t)(limit - 1) < experience->level_count ?
                                experience->entries[index].values[limit - 1] : -1;
        }
    }
    return 1;
}

int cg_character_skills_equipment_adjustments(cg_character_skill *skills, size_t count,
                                            const cg_character_item *const *equipment,
                                            const int *participating, size_t equipment_count,
                                            const cg_skill_table *definitions,
                                            const cg_skill_group_table *groups,
                                            int experience_mode, int cost_mode)
{
    size_t i;

    if ((count != 0 && skills == NULL) || equipment == NULL || participating == NULL ||
        definitions == NULL || (definitions->count != 0 && definitions->entries == NULL) ||
        (groups != NULL && groups->count != 0 && groups->entries == NULL)) return 0;
    for (i = 0; i < count; ++i) {
        if (skills[i].id != -1) {
            skills[i].experience_adjustment = 0;
            skills[i].cost_adjustment = 0;
        }
    }
    for (i = 0; i < equipment_count; ++i) {
        const cg_character_item *item = equipment[i];
        size_t j;

        if (item == NULL || !participating[i] ||
            (item->fields[45] != 1 && item->fields[45] != 2 && item->fields[45] != 24)) continue;
        if (item->fields[45] != 24 && cg_skill_find_index(definitions, item->fields[46]) < 0) continue;
        for (j = 0; j < count; ++j) {
            uint32_t result;
            int32_t *adjustment;
            int mode;

            if (skills[j].id < 0) continue;
            if (item->fields[45] == 24) {
                if (!cg_skill_group_contains(groups, item->fields[46], skills[j].id)) continue;
            } else if (skills[j].id != item->fields[46]) continue;
            adjustment = item->fields[45] == 1 ? &skills[j].experience_adjustment : &skills[j].cost_adjustment;
            mode = item->fields[45] == 1 ? experience_mode : cost_mode;
            if (mode == 1) {
                int32_t first = signed_value(100u - (uint32_t)*adjustment);
                int32_t second = signed_value(100u - (uint32_t)item->fields[47]);
                uint32_t product;

                if (item->fields[45] != 1) {
                    if (first < 0) first = 0;
                    if (second < 0) second = 0;
                }
                product = (uint32_t)first * (uint32_t)second;

                result = 100u - (uint32_t)(signed_value(product) / 100);
            } else {
                result = (uint32_t)*adjustment + (uint32_t)item->fields[47];
            }
            *adjustment = signed_value(result);
            if (item->fields[45] != 24) break;
        }
    }
    return 1;
}

int cg_character_skill_summary_view(const cg_character_login_state *state,
                                    const cg_character_skill *skill, const cg_skill_table *skills,
                                    const cg_job_table *jobs, const cg_skill_exp_table *experience,
                                    cg_world_skill_summary *out)
{
    cg_world_skill_summary pending = {0};
    const cg_skill_record *definition;
    int index;
    int32_t rate;

    if (state == NULL || skill == NULL || skills == NULL || jobs == NULL || out == NULL ||
        state->integers[0] != 1 || (experience != NULL && (experience->level_count > 128 ||
            (experience->count != 0 && experience->entries == NULL)))) return 0;
    pending.slot = skill->slot;
    index = cg_skill_find_index(skills, skill->id);
    if (index < 0) {
        *out = pending;
        return 1;
    }
    definition = skills->entries + index;
    if (memchr(definition->name, '\0', sizeof(definition->name)) == NULL) return 0;
    pending.present = 1;
    pending.id = skill->id;
    memcpy(pending.name, definition->name, sizeof(pending.name));
    pending.numbers[0] = skill->level;
    pending.numbers[1] = skill->experience;
    pending.numbers[2] = cg_skill_job_limit(skills, jobs, skill->id, state->integers[50]);
    index = cg_skill_exp_find_index(experience, definition->fields[8]);
    if (index >= 0) {
        pending.numbers[3] = skill->level < 0 ? -1 :
            (size_t)skill->level < experience->level_count ?
                experience->entries[index].values[skill->level] : 99999999;
    }
    pending.numbers[4] = definition->fields[9];
    if (pending.numbers[4] > 2 && state->integers[52] != 0 &&
        state->integers[52] == definition->fields[16]) pending.numbers[4] = 1;
    pending.numbers[5] = skill->sequence;
    if (definition->fields[2] == 2) pending.numbers[6] = signed_value((uint32_t)definition->fields[10] + 1u);
    else if (definition->fields[2] == 4) pending.numbers[6] = 5;
    rate = signed_value(100u - (uint32_t)skill->experience_adjustment);
    pending.numbers[7] = rate < 1 ? 1 : rate;
    *out = pending;
    return 1;
}

int cg_character_skill_techs(const cg_character_skill *skill, const cg_skill_table *skills,
                                const cg_job_table *jobs, const cg_tech_table *techs,
                                int job_id, int tech_limit, int32_t *ids,
                                size_t capacity, size_t *count)
{
    return cg_character_skill_refresh_techs(skill, skills, jobs, techs, job_id, tech_limit,
        ids, capacity, count, NULL, NULL);
}

int cg_character_skill_refresh_techs(const cg_character_skill *skill, const cg_skill_table *skills,
                                        const cg_job_table *jobs, const cg_tech_table *techs,
                                        int job_id, int tech_limit, int32_t *ids, size_t capacity, size_t *count,
                                        int (*learn_recipe)(void *context, int id), void *context)
{
    size_t *selected;
    size_t used = 0;
    size_t written = 0;
    size_t i;
    int limit;

    if (skill == NULL || skills == NULL || jobs == NULL || techs == NULL ||
        ids == NULL || count == NULL || tech_limit < 1 || capacity < (size_t)tech_limit ||
        (size_t)tech_limit > SIZE_MAX / sizeof(*selected) ||
        (techs->count != 0 && techs->entries == NULL)) return 0;
    selected = malloc((size_t)tech_limit * sizeof(*selected));
    if (selected == NULL) return 0;
    limit = cg_skill_job_limit(skills, jobs, skill->id, job_id);
    for (i = 0; i < techs->count; ++i) {
        const cg_tech_record *tech = techs->entries + i;

        if (tech->fields[2] != skill->id || tech->fields[3] > skill->level) continue;
        if (used == (size_t)tech_limit) --used;
        if (tech->fields[9] == 0 && tech->fields[3] > limit) continue;
        selected[used++] = i;
    }
    if (used != 0) {
        for (i = 0; i + 1 < used; ++i) {
            const cg_tech_record *tech = techs->entries + selected[i];

            if (tech->fields[9] != 0) continue;
            if (tech->fields[3] != limit) {
                if (learn_recipe != NULL &&
                    ((tech->fields[10] >= 0 && learn_recipe(context, tech->fields[10]) != 1) ||
                     (tech->fields[11] >= 0 && learn_recipe(context, tech->fields[11]) != 1))) {
                    free(selected);
                    return 0;
                }
                selected[i] = SIZE_MAX;
            }
            else limit = -2;
        }
        if (limit == -2) selected[used - 1] = SIZE_MAX;
    }
    for (i = 0; i < used; ++i) {
        if (selected[i] != SIZE_MAX) ids[written++] = techs->entries[selected[i]].fields[0];
    }
    free(selected);
    *count = written;
    return 1;
}

int cg_character_skill_level_numbers(const cg_character_login_state *state,
                                        const cg_character_skill *skill,
                                        const cg_skill_table *skills, const cg_job_table *jobs,
                                        const cg_tech_record *tech, int32_t equipment_limit,
                                        int32_t level_limit, int32_t out[4])
{
    const cg_skill_record *definition = NULL;
    int32_t cost;
    int32_t level;
    int32_t required;
    int index;
    int half;
    int enabled;
    int limit;

    if (state == NULL || skill == NULL || skills == NULL || jobs == NULL ||
        tech == NULL || out == NULL || state->integers[0] != 1) return 0;
    index = cg_skill_find_index(skills, skill->id);
    if (index >= 0) definition = skills->entries + index;
    half = state->integers[52] == -1;
    if (definition != NULL) {
        int job = definition->fields[16];

        half = (uint32_t)job - 200u > 0x117u && job != 1010 && job != 0 &&
                state->integers[52] == job;
    }
    cost = tech->fields[8];
    if (half) cost = cost < 2 ? cost == 1 : cost / 2;
    limit = cg_skill_job_limit(skills, jobs, skill->id, state->integers[50]);
    enabled = tech->fields[3] <= limit;
    if (definition != NULL && definition->fields[2] == 4) {
        enabled = enabled && tech->fields[3] <= equipment_limit;
    } else if (definition == NULL || definition->fields[2] != 2) {
        level = state->integers[8];
        if (level_limit < level) level = level_limit;
        required = signed_value(((uint32_t)tech->fields[3] * 5u - 5u) * 2u);
        enabled = enabled && required <= level;
    }
    out[0] = enabled;
    out[1] = cost;
    out[2] = tech->fields[4];
    out[3] = signed_value(((uint32_t)tech->fields[3] << 12) | (uint32_t)tech->fields[5]);
    return 1;
}

int cg_character_skill_levels(const cg_character_login_state *state,
                                const cg_character_skill *skill,
                                const cg_character_skill_view_context *context,
                                const cg_character_skill_display_context *display,
                                cg_world_skill_level **out, size_t *count)
{
    cg_world_skill_level *levels;
    int32_t *ids;
    size_t selected;
    size_t used = 0;
    size_t i;

    if (state == NULL || skill == NULL || context == NULL || out == NULL || count == NULL ||
        state->integers[0] != 1 || context->tech_limit < 1 ||
        (size_t)context->tech_limit > SIZE_MAX / sizeof(*ids) ||
        (size_t)context->tech_limit > SIZE_MAX / sizeof(*levels)) return 0;
    ids = malloc((size_t)context->tech_limit * sizeof(*ids));
    if (ids == NULL) return 0;
    if (!cg_character_skill_techs(skill, context->skills, context->jobs, context->techs,
                                    state->integers[50], context->tech_limit, ids,
                                    (size_t)context->tech_limit, &selected)) {
        free(ids);
        return 0;
    }
    levels = calloc((size_t)context->tech_limit, sizeof(*levels));
    if (levels == NULL) {
        free(ids);
        return 0;
    }
    for (i = 0; i < selected; ++i) {
        const cg_tech_record *tech;
        const char *description;
        const unsigned char *end;
        size_t length;
        int index;

        if (ids[i] == -1) break;
        index = cg_tech_find_index(context->techs, ids[i]);
        if (index < 0) continue;
        tech = context->techs->entries + index;
        end = memchr(tech->text[0], '\0', sizeof(tech->text[0]));
        if (end == NULL || !cg_character_skill_level_numbers(state, skill,
                context->skills, context->jobs, tech, context->equipment_limit,
                context->level_limit, levels[used].numbers)) goto failure;
        length = (size_t)(end - tech->text[0]);
        if (length >= sizeof(levels[used].name)) length = sizeof(levels[used].name) - 1;
        memcpy(levels[used].name, tech->text[0], length);
        description = cg_message_file_get(context->messages, tech->fields[1]);
        length = strlen(description);
        if (length >= sizeof(levels[used].description)) length = sizeof(levels[used].description) - 1;
        memcpy(levels[used].description, description, length);
        if (display != NULL && !cg_character_skill_suit_text(tech, context->techs,
                                        context->messages, display, levels + used)) goto failure;
        ++used;
    }
    free(ids);
    *out = levels;
    *count = used;
    return 1;

failure:
    free(levels);
    free(ids);
    return 0;
}

int cg_character_skill_base_levels(const cg_character_login_state *state,
                                    const cg_character_skill *skill,
                                    const cg_character_skill_view_context *context,
                                    cg_world_skill_level **out, size_t *count)
{
    return cg_character_skill_levels(state, skill, context, NULL, out, count);
}

int cg_character_skill_suit_match(const cg_suit_table *suits, const int32_t *active,
                                    size_t count, const cg_tech_table *techs,
                                    const cg_tech_record *tech, cg_character_skill_suit *out)
{
    size_t i;

    if (techs == NULL || tech == NULL || out == NULL ||
        (techs->count != 0 && techs->entries == NULL)) return -1;
    if (count == 0) return 0;
    if (suits == NULL || active == NULL ||
        (suits->count != 0 && suits->entries == NULL)) return -1;
    for (i = 0; i < count; ++i) {
        const cg_suit_record *suit = cg_suit_find(suits, active[i]);
        const char *text;
        int id;
        int index;

        if (suit == NULL) continue;
        if (suit->fields[2] == 0) {
            if (suit->fields[3] != tech->fields[2]) continue;
        } else if (suit->fields[2] == 1) {
            if (suit->fields[3] != tech->fields[0]) continue;
        } else continue;
        if (suit->fields[1] == 0) {
            out->suit = suit;
            out->replacement = NULL;
            return 1;
        }
        text = suit->text[1];
        if (memchr(text, '\0', sizeof(suit->text[1])) == NULL) return -1;
        if (suit->fields[2] == 0) {
            int level = tech->fields[3];

            if (level < 1) text = "";
            while (level > 1) {
                text = strchr(text, ',');
                if (text == NULL) break;
                ++text;
                --level;
            }
            if (text == NULL) continue;
        }
        id = atoi(text);
        if (id == -1) continue;
        index = cg_tech_find_index(techs, id);
        if (index < 0) continue;
        out->suit = suit;
        out->replacement = techs->entries + index;
        return 1;
    }
    return 0;
}

int cg_character_skill_suit_text(const cg_tech_record *tech,
                                    const cg_tech_table *techs, const cg_message_file *messages,
                                    const cg_character_skill_display_context *display,
                                    cg_world_skill_level *level)
{
    cg_character_skill_suit match;
    cg_world_skill_level pending;
    const char *format;
    const char *description;
    const char *marker;
    char annotation[128];
    int result;

    if (display == NULL || level == NULL || tech == NULL ||
        memchr(tech->text[0], '\0', sizeof(tech->text[0])) == NULL) return 0;
    result = cg_character_skill_suit_match(display->suits, display->active,
                                            display->count, techs, tech, &match);
    if (result < 0) return 0;
    if (result == 0) return 1;
    pending = *level;
    if (match.replacement == NULL) {
        if (memchr(match.suit->text[2], '\0', sizeof(match.suit->text[2])) == NULL) return 0;
        format = display->cost_format == NULL ? "" : display->cost_format;
        result = snprintf(annotation, sizeof(annotation), format,
                            match.suit->fields[4], match.suit->text[2]);
    } else {
        if (memchr(match.replacement->text[0], '\0', sizeof(match.replacement->text[0])) == NULL) return 0;
        format = display->replacement_format == NULL ? "" : display->replacement_format;
        result = snprintf(annotation, sizeof(annotation), format,
                            match.suit->fields[4], tech->text[0], match.replacement->text[0]);
    }
    if (result < 0) return 0;
    marker = display->name_marker == NULL ? "" : display->name_marker;
    if (match.suit->fields[1] == 0 || match.suit->fields[1] == 1) {
        result = snprintf(pending.name, sizeof(pending.name), "%-16s%s", tech->text[0], marker);
    } else {
        result = snprintf(pending.name, sizeof(pending.name), "%s", tech->text[0]);
    }
    if (result < 0) return 0;
    description = cg_message_file_get(messages, tech->fields[1]);
    format = display->client_kind == 1 ? "%s\n%s" : "%s(%s)";
    if (snprintf(pending.description, sizeof(pending.description), format,
                    description, annotation) < 0) return 0;
    *level = pending;
    return 1;
}

int32_t cg_character_recipe_level(int32_t learned, int32_t job_limit, int alternate, int32_t maximum_level)
{
    int32_t level = learned < job_limit ? learned : job_limit;

    if (alternate) {
        level = signed_value((uint32_t)level + 1u);
        if (level > maximum_level) level = maximum_level;
    }
    return level;
}

int cg_character_recipe_allowed(const cg_character_login_state *owner, int recipe_id,
                                int skill_id, int level, int alternate, const cg_tech_table *techs)
{
    size_t i;

    if (owner == NULL) return 0;
    if (cg_character_login_has_recipe(owner, recipe_id)) return 1;
    if (!alternate || techs == NULL || (techs->count != 0 && techs->entries == NULL)) return 0;
    for (i = 0; i < techs->count; ++i) {
        const cg_tech_record *tech = techs->entries + i;

        if (tech->fields[2] == skill_id && tech->fields[3] == level &&
            (tech->fields[10] == recipe_id || tech->fields[11] == recipe_id)) return 1;
    }
    return 0;
}

int cg_character_skill_experience_amount(const cg_character_login_state *owner,
                                            const cg_skill_record *definition, float base,
                                            int fever_active, int32_t *out)
{
    volatile float amount = base;
    volatile float scaled;
    int32_t tenths;

    if (owner == NULL || owner->integers[0] != 1 || definition == NULL || out == NULL) return 0;
    if (fever_active) amount = amount + amount;
    if (owner->integers[52] == definition->fields[16] && definition->fields[17] > 0) {
        scaled = (float)definition->fields[17] * amount;
        amount = scaled / 100.0f;
    }
    scaled = amount * 10.0f;
    tenths = scaled >= -2147483648.0f && scaled < 2147483648.0f ? (int32_t)scaled : INT32_MIN;
    if (tenths < 10) *out = tenths > 4;
    else *out = amount >= -2147483648.0f && amount < 2147483648.0f ? (int32_t)amount : INT32_MIN;
    return 1;
}

int cg_character_recipe_experience(const cg_character_login_state *owner,
                                    const cg_character_skill *skill, const cg_skill_record *definition, int32_t learned_level,
                                    const cg_item_recipe *recipe, int32_t recipe_index, int32_t product_rank,
                                    int32_t job_limit, const cg_character_recipe_experience_context *context,
                                    int32_t *out)
{
    volatile double adjusted;
    volatile float rate;
    volatile float factor;
    volatile float amount;
    int32_t scale;
    int32_t divisor;
    int32_t whole;
    int32_t level;
    int32_t gained;

    if (owner == NULL || owner->integers[0] != 1 || skill == NULL || definition == NULL ||
        context == NULL || out == NULL) return 0;
    scale = context->scale < 1 ? 1 : context->scale;
    divisor = context->divisor < 1 ? 1 : context->divisor;
    adjusted = (double)definition->fields[11] / 1000.0;
    adjusted = adjusted * (double)scale;
    whole = adjusted >= -2147483648.0 && adjusted < 2147483648.0 ? (int32_t)adjusted : INT32_MIN;
    rate = (float)whole / (float)divisor;
    if ((double)rate < 0.1) rate = 0.1f;
    else if (rate >= 1.0f) rate = 1.0f;
    level = learned_level;
    factor = 0.0f;
    if (definition->fields[10] == 0) {
        volatile float weight;

        if (recipe == NULL) return 0;
        weight = recipe->fields[3] < 0 ? 1.0f : (float)recipe->fields[3];
        if (level < product_rank) product_rank = level;
        factor = (float)product_rank * weight;
        factor = factor / (float)level;
    } else if (definition->fields[10] == 1 || definition->fields[10] == 2 || definition->fields[10] == 3) {
        if (recipe_index < level) level = recipe_index;
        factor = (float)level / (float)learned_level;
        if (definition->fields[10] != 3) factor = factor * 15.0f;
    }
    amount = factor * rate;
    amount = (float)context->base * amount;
    if (!cg_character_skill_experience_amount(owner, definition, amount, context->fever_active, &gained)) return 0;
    amount = (float)gained;
    if (definition->fields[0] == 217) amount = amount * 1.5f;
    if (definition->fields[15] == 1 || skill->level >= job_limit) *out = 0;
    else *out = amount >= -2147483648.0f && amount < 2147483648.0f ? (int32_t)amount : INT32_MIN;
    return 1;
}

int cg_character_recipe_parse(const char *argument, cg_character_recipe_request *out)
{
    cg_character_recipe_request pending = {0};
    const char *start = argument;
    size_t field;

    if (argument == NULL || out == NULL) return 0;
    for (field = 0; field < 7; ++field) {
        const char *end = strchr(start, '|');
        size_t length = end == NULL ? strlen(start) : (size_t)(end - start);
        char token[128];
        size_t copied = 0;
        int32_t value;

        while (copied < length) {
            size_t width = cg_utf8_width(start[copied]);

            if (width == 0 || width > length - copied || width > sizeof(token) - 1 - copied) break;
            memcpy(token + copied, start + copied, width);
            copied += width;
        }
        token[copied] = '\0';
        value = atoi(token);
        if (field == 0) pending.recipe_id = value;
        else pending.slots[pending.count++] = value;
        if (end == NULL) break;
        start = end + 1;
    }
    *out = pending;
    return 1;
}

static int skill_fame_available(cg_character_login_state *owner)
{
    int32_t job = owner->integers[52];
    int32_t cap;

    if ((uint32_t)job - 200u < 170u) cap = 47999;
    else if ((uint32_t)job - 370u < 80u) cap = 57999;
    else if ((uint32_t)job - 450u < 30u) cap = 43999;
    else cap = 160999;
    if (owner->integers[61] <= cap) return 1;
    owner->integers[61] = cap;
    return 0;
}

int cg_character_recipe_fame(cg_character_login_state *owner, const cg_skill_record *definition,
                                int32_t product_rank, int32_t level, int success, int32_t maximum_fame,
                                int32_t *activity, int *check_titles)
{
    int32_t amount;

    if (owner == NULL || owner->integers[0] != 1 || definition == NULL ||
        activity == NULL || check_titles == NULL) return 0;
    *activity = 0;
    *check_titles = owner->integers[52] == definition->fields[16];
    if (!*check_titles) return 1;
    *activity = 1;
    if (owner->integers[50] == 1) return 1;
    if (success) {
        if (!skill_fame_available(owner) || owner->integers[78] < 1) return 1;
        amount = (uint32_t)definition->fields[0] - 215u < 2u ? 10 : 30;
        if (product_rank >= level / 2) amount *= 2;
        owner->integers[61] = signed_value((uint32_t)owner->integers[61] + (uint32_t)amount);
        owner->integers[78] = signed_value((uint32_t)owner->integers[78] - (uint32_t)amount);
        *activity = amount;
    }
    if (owner->integers[61] > maximum_fame) owner->integers[61] = maximum_fame;
    if (owner->integers[78] < 0) owner->integers[78] = 0;
    return 1;
}

int cg_character_item_work_fame(cg_character_login_state *owner, const cg_skill_record *definition,
                                    int success, int32_t maximum_fame, int32_t *activity, int *check_titles)
{
    int32_t amount;

    if (owner == NULL || owner->integers[0] != 1 || definition == NULL ||
        activity == NULL || check_titles == NULL) return 0;
    *activity = 0;
    *check_titles = owner->integers[52] == definition->fields[16];
    if (!*check_titles) return 1;
    *activity = 1;
    if (owner->integers[50] == 1) return 1;
    if (success) {
        if (!skill_fame_available(owner) || owner->integers[78] < 1) return 1;
        amount = owner->integers[52] == 390 || owner->integers[52] == 400 ? 50 : 60;
        owner->integers[61] = signed_value((uint32_t)owner->integers[61] + (uint32_t)amount);
        owner->integers[78] = signed_value((uint32_t)owner->integers[78] - (uint32_t)amount);
        *activity = amount;
    }
    if (owner->integers[61] > maximum_fame) owner->integers[61] = maximum_fame;
    if (owner->integers[78] < 0) owner->integers[78] = 0;
    return 1;
}

int cg_character_gather_fame(cg_character_login_state *owner, const cg_skill_record *definition,
                                int success, int32_t maximum_fame, int32_t *activity, int *check_titles)
{
    if (owner == NULL || owner->integers[0] != 1 || definition == NULL ||
        activity == NULL || check_titles == NULL) return 0;
    *activity = 0;
    *check_titles = owner->integers[52] == definition->fields[16];
    if (!*check_titles || owner->integers[50] == 1) return 1;
    if (success) {
        if (!skill_fame_available(owner) || owner->integers[78] < 1) return 1;
        owner->integers[61] = signed_value((uint32_t)owner->integers[61] + 2u);
        owner->integers[78] = signed_value((uint32_t)owner->integers[78] - 2u);
        *activity = 2;
    }
    if (owner->integers[61] > maximum_fame) owner->integers[61] = maximum_fame;
    if (owner->integers[78] < 0) owner->integers[78] = 0;
    return 1;
}

int cg_character_skill_item_select(const cg_character_login_state *owner, const cg_character_skill *skills,
                                    size_t count, const cg_skill_table *definitions, const cg_job_table *jobs,
                                    int32_t maximum_level, cg_item_template_random random, void *context, int *slot)
{
    size_t limit;
    size_t i;
    int known = 0;

    if (owner == NULL || owner->integers[0] != 1 || definitions == NULL || jobs == NULL || slot == NULL ||
        owner->integers[33] < 0 || (size_t)owner->integers[33] > count ||
        (count != 0 && skills == NULL) ||
        (definitions->count != 0 && definitions->entries == NULL) ||
        (jobs->count != 0 && jobs->entries == NULL)) return -1;
    *slot = -1;
    limit = (size_t)owner->integers[33];
    for (i = 0; i < limit; ++i) {
        if (cg_skill_find_index(definitions, skills[i].id) < 0) continue;
        known = 1;
        if (skills[i].level < cg_skill_job_limit(definitions, jobs, skills[i].id, owner->integers[50]) &&
            skills[i].level < maximum_level) break;
    }
    if (i == limit) return known ? 2 : 0;
    if (limit > 1 && random == NULL) return -1;
    for (;;) {
        int selected = limit == 1 ? 0 : random(context, 0, (int)limit - 1);

        if (selected < 0 || (size_t)selected >= limit) return -1;
        if (cg_skill_find_index(definitions, skills[selected].id) < 0) continue;
        if (skills[selected].level >= cg_skill_job_limit(definitions, jobs, skills[selected].id, owner->integers[50])) continue;
        *slot = selected;
        return 1;
    }
}
