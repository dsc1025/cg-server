#include "battle_capture.h"
#include "primary_config.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int32_t default_rarity_rates[] = {0, 150, 300};
static const int32_t default_ordinary_divisors[] = {2, 35, 100};

static char *capture_config_trim(char *value)
{
    char *end;

    while (isspace((unsigned char)*value)) ++value;
    end = value + strlen(value);
    while (end > value && isspace((unsigned char)end[-1])) --end;
    *end = '\0';
    return value;
}

static size_t capture_config_list(char *value, int32_t *out, size_t capacity, int jobs)
{
    size_t count = 0;

    value += strspn(value, ",");
    while (*value != '\0' && count < capacity) {
        char *next = strchr(value, ',');
        long number;

        if (next != NULL) *next++ = '\0';
        errno = 0;
        number = strtol(value, NULL, 10);
        if (errno == ERANGE || number < INT32_MIN || number > INT32_MAX) return SIZE_MAX;
        if (!jobs || number >= 0) out[count++] = (int32_t)number;
        if (next == NULL) break;
        value = next + strspn(next, ",");
    }
    return count;
}

int cg_battle_capture_configure(const cg_primary_config *primary,
                                    cg_battle_capture_config *storage, cg_battle_capture_context *context)
{
    static const char *const keys[] = {"sealjobs", "sealrarerate", "sealjobrate"};
    static const char *const defaults[] = {"90", "0,150,300", "2,35,100"};
    cg_battle_capture_config pending = {{90}, {0}, {0}};
    size_t jobs = 0;
    char text[1026];

    if (primary == NULL || storage == NULL || context == NULL) return 0;
    for (size_t i = 0; i < 3; ++i) {
        int32_t *values = i == 0 ? pending.preferred_jobs :
                          i == 1 ? pending.rarity_rates : pending.ordinary_divisors;
        char *value;
        size_t count;

        cg_primary_config_string(primary, keys[i], text, sizeof(text), defaults[i]);
        value = capture_config_trim(text);
        count = capture_config_list(value, values, i == 0 ? 512 : 3, i == 0);
        if (count == SIZE_MAX) return 0;
        if (i == 0) jobs = count;
        else if (count != 0) {
            for (; count < 3; ++count) values[count] = values[count - 1];
        } else {
            memcpy(values, i == 1 ? default_rarity_rates : default_ordinary_divisors, 3 * sizeof(*values));
        }
    }
    *storage = pending;
    context->preferred_jobs = storage->preferred_jobs;
    context->preferred_job_count = jobs;
    context->rarity_rates = storage->rarity_rates;
    context->ordinary_divisors = storage->ordinary_divisors;
    context->rarity_count = 3;
    context->ordinary_level_one_limit = cg_primary_config_integer(primary, "sealmaxnormaljobrate", 4);
    return 1;
}

int cg_battle_capture_load_config(const char *path, cg_battle_capture_config *storage,
                                    cg_battle_capture_context *context)
{
    static const char *const keys[] = {"sealjobs", "sealrarerate", "sealjobrate", "sealmaxnormaljobrate"};
    cg_battle_capture_config pending = {{90}, {0}, {0}};
    char line[1026];
    size_t jobs = 1;
    int32_t limit = 4;
    unsigned seen = 0;
    FILE *file;
    int valid = 1;

    if (path == NULL || storage == NULL || context == NULL) return 0;
    file = fopen(path, "rb");
    if (file == NULL) return 0;
    memcpy(pending.rarity_rates, default_rarity_rates, sizeof(pending.rarity_rates));
    memcpy(pending.ordinary_divisors, default_ordinary_divisors, sizeof(pending.ordinary_divisors));
    while (valid && fgets(line, sizeof(line), file) != NULL) {
        char *key;
        char *value;
        char *end;
        char quote = '\0';
        size_t i;

        if (strlen(line) == sizeof(line) - 1 && line[sizeof(line) - 2] != '\n') {
            int ch;

            do { ch = fgetc(file); } while (ch != '\n' && ch != EOF);
            continue;
        }
        for (end = line; *end != '\0' && *end != '\r' && *end != '\n'; ++end) {
            if (*end == quote) quote = '\0';
            else if (quote == '\0') {
                if (*end == '#' || *end == ';') break;
                if (*end == '\'' || *end == '"') quote = *end;
            }
        }
        *end = '\0';
        if ((size_t)(end - line) > 1023) continue;
        key = capture_config_trim(line);
        if (*key == '[' && key[strlen(key) - 1] == ']') break;
        value = strchr(key, '=');
        if (value == NULL) continue;
        *value++ = '\0';
        key = capture_config_trim(key);
        for (end = key; *end != '\0'; ++end) *end = (char)tolower((unsigned char)*end);
        for (i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
            if (strcmp(key, keys[i]) == 0) break;
        }
        if (i == sizeof(keys) / sizeof(keys[0]) || (seen & (1u << i)) != 0) continue;
        seen |= 1u << i;
        value = capture_config_trim(value);
        if (*value == '\0') continue;
        if (i == 3) {
            long number;

            errno = 0;
            number = strtol(value, NULL, 0);
            valid = errno != ERANGE && number >= INT32_MIN && number <= INT32_MAX;
            if (valid) limit = (int32_t)number;
            continue;
        }
        end = value + strlen(value) - 1;
        if (end > value && (*value == '\'' || *value == '"') && *end == *value) {
            *end = '\0';
            ++value;
        }
        if (i == 0) {
            jobs = capture_config_list(value, pending.preferred_jobs,
                sizeof(pending.preferred_jobs) / sizeof(pending.preferred_jobs[0]), 1);
            valid = jobs != SIZE_MAX;
        } else {
            int32_t *rates = i == 1 ? pending.rarity_rates : pending.ordinary_divisors;
            size_t count = capture_config_list(value, rates, 3, 0);

            valid = count != SIZE_MAX;
            if (valid && count != 0) {
                for (; count < 3; ++count) rates[count] = rates[count - 1];
            }
        }
    }
    if (ferror(file)) valid = 0;
    if (fclose(file) != 0 || !valid) return 0;
    *storage = pending;
    context->preferred_jobs = storage->preferred_jobs;
    context->preferred_job_count = jobs;
    context->rarity_rates = storage->rarity_rates;
    context->ordinary_divisors = storage->ordinary_divisors;
    context->rarity_count = sizeof(storage->rarity_rates) / sizeof(storage->rarity_rates[0]);
    context->ordinary_level_one_limit = limit;
    return 1;
}

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int32_t converted(float value)
{
    return (double)value >= -2147483648.0 && (double)value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

int cg_battle_capture_skill_bonus(const cg_character_runtime *owner,
                                    const cg_skill_table *skills, const cg_job_table *jobs,
                                    const cg_tech_table *techs,
                                    const cg_character_skill_option_context *options,
                                    int32_t *bonus, int *selected_suit)
{
    size_t slot;
    size_t i;
    int limit;
    int32_t level;
    int base = 0;

    if (owner == NULL || owner->state.integers[0] != 1 || bonus == NULL || selected_suit == NULL ||
        skills == NULL || jobs == NULL || techs == NULL ||
        (owner->skill_count != 0 && (owner->skills == NULL || owner->skill_tech_counts == NULL)) ||
        (owner->tech_limit != 0 && owner->skill_count > SIZE_MAX / owner->tech_limit) ||
        (techs->count != 0 && techs->entries == NULL)) return 0;
    *bonus = 0;
    *selected_suit = -1;
    for (slot = 0; slot < owner->skill_count; ++slot) {
        if (owner->skills[slot].id == 69) break;
    }
    if (slot == owner->skill_count) return 1;
    if (owner->skill_tech_counts[slot] > owner->tech_limit ||
        (owner->skill_tech_counts[slot] != 0 && owner->skill_techs == NULL)) return 0;
    limit = cg_skill_job_limit(skills, jobs, 69, owner->state.integers[50]);
    level = owner->state.integers[8];
    if (owner->level_limit < level) level = owner->level_limit;
    for (i = owner->skill_tech_counts[slot]; i != 0; --i) {
        int index = cg_tech_find_index(techs, owner->skill_techs[slot * owner->tech_limit + i - 1]);
        const cg_tech_record *tech;
        const char *marker;

        if (index < 0) continue;
        tech = techs->entries + index;
        if (tech->fields[2] != 69 || tech->fields[3] > limit ||
            ((int64_t)tech->fields[3] - 1) * 10 > level) continue;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
        marker = strstr((const char *)tech->text[2], "AR:");
        if (marker == NULL) continue;
        if (sscanf(marker + 3, "%d", &base) != 1) base = 0;
        return cg_character_skill_option_value(&owner->state, tech, "AR:", base, options,
                                                bonus, selected_suit);
    }
    return 1;
}

int cg_battle_capture_rate(const cg_battle_capture_values *values, int32_t *rate)
{
    int32_t numerator;
    int32_t denominator;
    int32_t resistance;
    int32_t pending;
    volatile float value;
    volatile float hp_ratio;

    if (values == NULL || rate == NULL) return 0;
    numerator = signed_value((uint32_t)values->skill_bonus + (uint32_t)values->work_708 * 2u);
    denominator = signed_value((uint32_t)values->rarity_rate + (uint32_t)values->level);
    resistance = values->resistance < 1 ? 1 : values->resistance;
    value = (float)values->card_roll / (float)resistance;
    value = value * (float)numerator;
    value = value / (float)denominator;
    hp_ratio = (float)values->hp / (float)values->maximum_hp;
    hp_ratio = 1.0f - hp_ratio;
    value = value * hp_ratio;
    if (!values->preferred_job) value /= (float)values->ordinary_job_divisor;
    if (value > 0.0f) value += 0.5f;
    pending = converted(value);
    value = (float)pending;
    if (values->level == 1 && !values->preferred_job &&
        (float)values->ordinary_level_one_limit < value) value = (float)values->ordinary_level_one_limit;
    *rate = converted(value);
    return 1;
}

int cg_battle_capture_roll(const cg_battle_capture_values *values,
                            cg_enemy_ai_random random, void *context,
                            int32_t *rate, int *captured)
{
    int draw;
    int32_t pending;

    if (random == NULL || rate == NULL || captured == NULL ||
        !cg_battle_capture_rate(values, &pending)) return 0;
    draw = random(context, 0, 99);
    if (draw < 0 || draw > 99) return 0;
    *rate = pending;
    *captured = draw < pending;
    return 1;
}

static int32_t increment(int32_t value)
{
    return value == INT32_MAX ? INT32_MIN : value + 1;
}

typedef struct {
    const cg_battle_capture_execution_context *context;
    cg_battle_capture_execution_result *result;
} capture_execution;

static void capture_created(void *context, cg_character_runtime *owner, int slot, int target)
{
    capture_execution *binding = context;

    binding->result->pet_slot = slot;
    binding->context->pet_changed(binding->context->context, owner->number, slot, UINT32_MAX);
    binding->context->pet_status(binding->context->context, owner->number, slot);
    binding->context->created(binding->context->context, owner->number, slot, target);
}

static void capture_creation_failed(void *context, cg_character_runtime *owner)
{
    capture_execution *binding = context;

    binding->context->creation_failed(binding->context->context, owner->number);
}

static void capture_fame(void *context, cg_character_runtime *owner, int target)
{
    capture_execution *binding = context;

    (void)owner;
    (void)target;
    if (cg_battle_skill_capture_fame(binding->context->battle, binding->result->position, binding->result->target,
                                    binding->context->characters, binding->context->fame) < 0)
        binding->result->failed = 1;
}

static void capture_leave(void *context, int battle, int target)
{
    capture_execution *binding = context;
    const cg_battle_capture_execution_context *access = binding->context;

    if (battle != access->battle->number ||
        cg_battle_enemy_leave(target, access->battle, access->enemies, access->items, access->maximum_items) != 1)
        binding->result->failed = 1;
}

static void capture_pet_notifications(void *context, cg_character_runtime *owner, int slot, int target)
{
    capture_execution *binding = context;
    int i;

    (void)slot;
    (void)target;
    for (i = 0; i < 5; ++i) {
        binding->context->pet_changed(binding->context->context, owner->number, i, UINT32_MAX);
        binding->context->pet_skills(binding->context->context, owner->number, i);
    }
}

static void capture_result(void *context, cg_character_runtime *owner, int target, int captured)
{
    capture_execution *binding = context;

    (void)owner;
    (void)target;
    binding->result->captured = captured;
    if (cg_battle_capture_output(binding->context->output, binding->result->position,
                                binding->result->target, captured) < 0) binding->result->failed = 1;
}

static void capture_skill_used(void *context, cg_character_runtime *owner, int slot)
{
    capture_execution *binding = context;

    if ((size_t)slot < owner->skill_count && cg_battle_skill_escape_experience(binding->context->battle,
            owner->number, slot, binding->context->experience) < 0) binding->result->failed = 1;
}

static void capture_card_deleted(void *context, const cg_character_runtime *owner, int32_t item_id)
{
    capture_execution *binding = context;
    const cg_battle_capture_context *capture = binding->context->capture;

    if (capture->card_deleted != NULL) capture->card_deleted(
        capture->card_deleted_context == NULL ? capture->context : capture->card_deleted_context, owner, item_id);
}

int cg_battle_capture_execute(int owner, int target, int card_slot,
                                const cg_battle_capture_execution_context *context,
                                cg_battle_capture_execution_result *result)
{
    cg_battle_capture_context capture;
    capture_execution binding;
    cg_battle_enemy *enemy;
    cg_battle_character_view view;
    cg_character_login_state state = {0};
    cg_character_pet_source source = {0};
    cg_battle_capture_target selected = {0};
    int status;

    if (context == NULL || context->capture == NULL || context->battle == NULL || !context->battle->active ||
        context->characters == NULL ||
        context->experience == NULL || context->experience->skills == NULL ||
        context->experience->skills->actors == NULL || context->output == NULL || result == NULL ||
        context->experience->skills->actors->characters != context->characters->characters ||
        context->created == NULL || context->creation_failed == NULL || context->pet_changed == NULL ||
        context->pet_status == NULL || context->pet_skills == NULL ||
        context->maximum_items < 0 || context->maximum_items > 28) return -1;
    memset(result, 0, sizeof(*result));
    result->pet_slot = -1;
    result->position = cg_battle_roster_position(&context->battle->roster, owner, context->characters);
    result->target = cg_battle_roster_position(&context->battle->roster, target, context->characters);
    if (result->position < 0 || result->target < 0) return -1;
    binding.context = context;
    binding.result = result;
    capture = *context->capture;
    capture.created = capture_created;
    capture.creation_failed = capture_creation_failed;
    capture.capture_experience = capture_fame;
    capture.leave = capture_leave;
    capture.captured = capture_pet_notifications;
    capture.result = capture_result;
    capture.skill_used = capture_skill_used;
    capture.card_deleted = capture_card_deleted;
    capture.card_deleted_context = &binding;
    capture.context = &binding;
    enemy = cg_battle_enemy_get(context->enemies, target);
    if (enemy != NULL) {
        if (context->items == NULL ||
            (context->enemies->available != NULL && context->enemies->items != context->items)) return -1;
        status = cg_battle_capture_enemy_card(context->characters->characters, owner, card_slot, enemy, &capture);
    } else {
        if (cg_battle_character_read(context->characters, target, &view) != 1 || view.kind == 2) return -1;
        state.integers[0] = view.kind;
        source.state = &state;
        selected.number = target;
        selected.source = &source;
        status = cg_battle_capture_use_card(context->characters->characters, owner, card_slot, &selected, &capture);
    }
    if (status < 0 || result->failed) return -1;
    result->finished = 1;
    return status;
}

int cg_battle_capture_output(cg_battle_output *output, int position, int target, int captured)
{
    if (output == NULL || (captured != 0 && captured != 1)) return -1;
    return cg_battle_output_append(output, "ITM|e%X|a%X|d%X|%X|", 6u, (unsigned)position,
                                    (unsigned)target, (unsigned)captured) < 0 ? -1 : 1;
}

int cg_battle_capture_enemy_card(cg_character_pool *pool, int number, int card_slot,
                                const cg_battle_enemy *enemy, const cg_battle_capture_context *context)
{
    cg_character_pet_source source = {0};
    cg_battle_capture_target target = {0};

    if (enemy == NULL || !enemy->active || (enemy->state.integers[0] == 2 && !enemy->status_valid)) return -1;
    source.state = &enemy->state;
    memcpy(source.skills, enemy->skills, sizeof(source.skills));
    memcpy(source.skill_sequences, enemy->skill_sequences, sizeof(source.skill_sequences));
    memcpy(source.allocation, enemy->allocation, sizeof(source.allocation));
    memcpy(source.extra, enemy->extra, sizeof(source.extra));
    target.number = enemy->number;
    target.source = &source;
    target.enabled = enemy->work_828 != 0;
    target.flags = enemy->actor.flags;
    target.resistance = enemy->work_834;
    target.maximum_hp = enemy->status.values[0];
    return cg_battle_capture_use_card(pool, number, card_slot, &target, context);
}

int cg_battle_capture_consume_card(cg_character_pool *pool, int number, int slot,
                                    const cg_battle_capture_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_inventory_entry *item;
    cg_character_item_consumption_context consumption;
    int32_t item_id;

    if (owner == NULL || context == NULL || context->consumption == NULL) return -1;
    consumption = *context->consumption;
    if (consumption.updated == NULL || (consumption.released == NULL && cg_character_pool_items(pool) == NULL)) return -1;
    item = cg_character_pool_inventory_item(pool, number, 0, slot);
    if (item == NULL) return 0;
    item_id = signed_value((uint32_t)item->item.fields[9] - 1u) > 0 ? item->item.fields[0] : -1;
    consumption.used = NULL;
    if (!cg_character_pool_consume_battle_item(pool, number, slot, context->current_time, &consumption)) return -1;
    if (context->card_deleted != NULL) context->card_deleted(
        context->card_deleted_context == NULL ? context->context : context->card_deleted_context, owner, item_id);
    return 1;
}

int cg_battle_capture_use_card(cg_character_pool *pool, int number, int card_slot,
                                const cg_battle_capture_target *target,
                                const cg_battle_capture_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    const cg_character_login_state *enemy;
    const cg_character_inventory_entry *card;
    cg_character_skill_option_context options = {0};
    cg_battle_capture_values values = {0};
    const cg_enemy_base *base;
    int index;
    int album;
    char *tribe_end;
    long card_tribe;
    int32_t card_low;
    int32_t card_high;
    int slot = -1;
    int selected;
    int captured;
    int default_rates;
    int pet_recalculated = 1;
    int32_t rate;
    size_t i;

    if (owner == NULL || owner->state.integers[0] != 1 || target == NULL ||
        target->source == NULL || target->source->state == NULL) return -1;
    if ((uint32_t)owner->work_698 < 2u) return 0;
    if (context == NULL || context->bases == NULL || context->skills == NULL || context->jobs == NULL ||
        context->techs == NULL || context->creation == NULL || context->stats == NULL ||
        context->suits == NULL || context->limits == NULL || context->loyalty == NULL || context->consumption == NULL ||
        context->consumption->updated == NULL ||
        context->random == NULL || context->leave == NULL || context->captured == NULL ||
        context->capture_experience == NULL ||
        context->skill_used == NULL || context->result == NULL || !owner->pets_loaded || !owner->status_valid ||
        (context->preferred_job_count != 0 && context->preferred_jobs == NULL) ||
        (owner->skill_count != 0 && owner->skills == NULL) || owner->skill_count > INT32_MAX ||
        (context->bases->count != 0 && context->bases->entries == NULL)) return -1;
    enemy = target->source->state;
    if (enemy->integers[0] != 2 || !target->enabled) goto finish;
    for (i = 0; i < 5; ++i) {
        if (cg_character_pool_pet(pool, number, 0, (int)i) == NULL) break;
    }
    if (i == 5 || signed_value((uint32_t)owner->state.integers[8] + 5u) < enemy->integers[8] ||
        (target->flags & UINT32_C(0x400)) != 0) goto finish;
    index = cg_enemy_base_find_index(context->bases, enemy->integers[58]);
    if (index < 0) goto finish;
    base = context->bases->entries + index;
    album = base->fields[32];
    if (album < 1 || album > 1024 ||
        (((uint32_t)owner->state.integers[211 + (album - 1) / 32] >> ((album - 1) & 31)) & 1u) == 0) goto finish;
    card = cg_character_pool_inventory_item(pool, number, 0, card_slot);
    if (card == NULL || card->item.fields[45] != 3 || card->item.strings[3][0] == '\0') goto finish;
    if (memchr(card->item.strings[3], '\0', sizeof(card->item.strings[3])) == NULL) return -1;
    errno = 0;
    card_tribe = strtol(card->item.strings[3], &tribe_end, 10);
    if (tribe_end == card->item.strings[3] || errno == ERANGE ||
        card_tribe < INT32_MIN || card_tribe > INT32_MAX) goto finish;
    if ((card_tribe != 10 && card_tribe != enemy->integers[17]) || enemy->integers[17] == 9) goto finish;
    card_low = card->item.fields[46];
    card_high = card->item.fields[47];
    if (card_low > card_high) {
        int32_t bound = card_low;

        card_low = card_high;
        card_high = bound;
    }
    values.card_roll = card_low;
    if (card_low != card_high) {
        values.card_roll = context->random(context->random_context, card_low, card_high);
        if (values.card_roll < card_low || values.card_roll > card_high) return -1;
    }
    if (owner->active_suit_count > sizeof(owner->active_suits) / sizeof(owner->active_suits[0])) return -1;
    if (context->options != NULL) options = *context->options;
    if (options.suits == NULL) options.suits = context->suits;
    if (options.random == NULL) {
        options.random = context->random;
        options.context = context->random_context;
    }
    options.active = owner->active_suits;
    options.count = owner->active_suit_count;
    if (!cg_battle_capture_skill_bonus(owner, context->skills, context->jobs, context->techs,
                                        &options, &values.skill_bonus, &selected)) return -1;
    if (selected >= 0) owner->work_a94 = selected;
    index = enemy->integers[54];
    default_rates = context->rarity_count == 0 && context->rarity_rates == NULL &&
                    context->ordinary_divisors == NULL;
    if (default_rates) {
        if ((size_t)index >= sizeof(default_rarity_rates) / sizeof(default_rarity_rates[0])) return -1;
        values.rarity_rate = default_rarity_rates[index];
        values.ordinary_job_divisor = default_ordinary_divisors[index];
        values.ordinary_level_one_limit = 4;
    } else {
        if ((size_t)index >= context->rarity_count || context->rarity_rates == NULL ||
            context->ordinary_divisors == NULL) return -1;
        values.rarity_rate = context->rarity_rates[index];
        values.ordinary_job_divisor = context->ordinary_divisors[index];
        values.ordinary_level_one_limit = context->ordinary_level_one_limit;
    }
    values.resistance = target->resistance;
    values.work_708 = owner->status.luck;
    values.level = enemy->integers[8];
    values.hp = enemy->integers[9];
    values.maximum_hp = target->maximum_hp;
    if (context->preferred_jobs == NULL)
        values.preferred_job = owner->state.integers[52] == 90 || owner->state.integers[50] == 90;
    for (i = 0; i < context->preferred_job_count; ++i) {
        if (context->preferred_jobs[i] == owner->state.integers[52] ||
            context->preferred_jobs[i] == owner->state.integers[50]) {
            values.preferred_job = 1;
            break;
        }
    }
    if (!cg_battle_capture_roll(&values, context->random, context->random_context, &rate, &captured)) return -1;
    if (captured) {
        slot = cg_character_pool_create_pet(pool, number, target->source, context->creation,
                                            context->stats, context->suits, context->limits);
        if (slot >= 0) {
            cg_character_pet_slot *pet = cg_character_pool_pet(pool, number, 0, slot);

            if (pet == NULL) return -1;
            pet->pet.fields[53] = pet->pet.fields[8];
            if (context->created != NULL) context->created(context->context, owner, slot, target->number);
            if (owner->state.integers[52] == 90) context->capture_experience(context->context, owner, target->number);
            owner->state.integers[69] = increment(owner->state.integers[69]);
            owner->state.integers[76] = increment(owner->state.integers[76]);
            context->leave(context->context, owner->work_69c, target->number);
            pet_recalculated = cg_character_pool_recalculate_pet(pool, number, slot, context->stats,
                context->suits, context->limits, context->loyalty, context->options);
            pet->pet.fields[51] = 0;
            context->captured(context->context, owner, slot, target->number);
        } else if (context->creation_failed != NULL) context->creation_failed(context->context, owner);
    }

finish:
    context->result(context->context, owner, target->number, slot >= 0);
    for (i = 0; i < owner->skill_count; ++i) {
        if (owner->skills[i].id == 69) break;
    }
    context->skill_used(context->context, owner, (int)i);
    if (cg_battle_capture_consume_card(pool, number, card_slot, context) < 0) return -1;
    return pet_recalculated ? 1 : -1;
}
