#include "character_status.h"

#include <stdint.h>
#include <string.h>

int cg_character_base_status(cg_character_login_state *state, const cg_character_login_state *source,
                                int32_t level_limit, int32_t source_limit,
                                const cg_character_stat_tables *tables,
                                cg_character_status_values *values,
                                cg_character_detail_values *details)
{
    static const size_t columns[10] = {28, 29, 30, 31, 22, 23, 24, 25, 26, 27};
    cg_character_login_state pending_state;
    cg_character_status_values pending = {0};
    cg_character_detail_values pending_details;
    size_t i;

    if (state == NULL || source == NULL || state->integers[0] != 1 || tables == NULL ||
        values == NULL || details == NULL) return 0;
    pending_state = *state;
    if (!cg_character_login_calculate_base(&pending_state, source == state ? &pending_state : source,
                                            level_limit, source_limit,
                                            tables, pending.attributes, pending.values)) return 0;
    pending.base_recovery = pending.values[6];
    pending.power = state->integers[57];
    pending.dex = state->integers[58];
    pending.intelligence = state->integers[59];
    pending.charm = state->integers[60];
    pending.fame = state->integers[61];
    pending.luck = state->integers[16];
    pending_details = *details;
    for (i = 0; i < 10; ++i) pending_details.fields[i] = state->integers[columns[i]];
    pending_details.fields[10] = state->integers[17];
    pending_details.extra[0] = 0;
    pending_details.extra[1] = 0;
    state->integers[254] = pending_state.integers[254];
    *values = pending;
    *details = pending_details;
    return 1;
}

int cg_character_login_base_status(cg_character_login_state *state, int32_t level_limit,
                                    const cg_character_stat_tables *tables,
                                    cg_character_status_values *values,
                                    cg_character_detail_values *details)
{
    return cg_character_base_status(state, state, level_limit, level_limit, tables, values, details);
}

int cg_character_status_equipment(const cg_character_item *const *equipment,
                                    const int *participating, size_t count,
                                    const cg_character_suit_limits *limits,
                                    cg_character_status_values *values,
                                    cg_character_detail_values *details)
{
    static const size_t fields[18] = {29, 30, 31, 39, 40, 41, 42, 43, 44,
                                        23, 24, 25, 26, 36, 37, 38, 74, 55};
    static const int32_t minimum[18] = {1, 0, 0, -100, -100, -100, -100, -100, -100,
                                        -100, -100, -100, -100, -100, -100, -100, 0, 0};
    cg_character_status_values pending;
    cg_character_detail_values pending_details;
    cg_character_stat_adjustment base;
    uint32_t flat[18] = {0};
    uint32_t percent[18] = {0};
    uint32_t elements[4] = {0};
    int32_t *targets[18];
    int32_t maximum[18];
    size_t i;
    size_t j;

    if (equipment == NULL || participating == NULL || limits == NULL ||
        values == NULL || details == NULL) return 0;
    pending = *values;
    pending_details = *details;
    pending_details.fields[11] = 0;
    if (!cg_character_equipment_base_adjustment(equipment, participating, count, &base) ||
        !cg_character_base_apply(pending.values, &base, pending.values)) return 0;
    targets[0] = &pending.luck;
    targets[1] = &pending.fame;
    targets[2] = &pending.charm;
    maximum[0] = 5;
    maximum[1] = limits->work_840[1];
    maximum[2] = limits->work_840[0];
    for (j = 0; j < 10; ++j) {
        size_t index = j < 6 ? j + 4 : j - 6;

        targets[3 + j] = pending_details.fields + index;
        maximum[3 + j] = limits->details[index];
    }
    targets[13] = &pending.power;
    targets[14] = &pending.dex;
    targets[15] = &pending.intelligence;
    targets[16] = pending_details.extra;
    targets[17] = pending_details.extra + 1;
    for (j = 0; j < 5; ++j) maximum[13 + j] = limits->work_850[j];
    for (i = 0; i < count; ++i) {
        if (equipment[i] == NULL || !participating[i]) continue;
        if (equipment[i]->fields[45] == 6 && (uint32_t)equipment[i]->fields[46] <= 11u) {
            pending_details.fields[10] = equipment[i]->fields[46];
        }
        if (equipment[i]->fields[45] == 11) pending_details.fields[11] = equipment[i]->fields[46];
        for (j = 0; j < 18; ++j) {
            int32_t addition;
            int32_t rate;

            if (!cg_character_item_stat(equipment[i], fields[j], &addition, &rate)) return 0;
            flat[j] += (uint32_t)addition;
            percent[j] += (uint32_t)rate;
        }
        for (j = 0; j < 2; ++j) {
            int32_t element = equipment[i]->fields[32 + j];

            if (element >= 1 && element <= 4) {
                elements[element - 1] += (uint32_t)equipment[i]->fields[34 + j];
            }
        }
    }
    for (j = 0; j < 18; ++j) {
        int32_t addition = flat[j] <= INT32_MAX ? (int32_t)flat[j] : -1 - (int32_t)(UINT32_MAX - flat[j]);
        int32_t rate = percent[j] <= INT32_MAX ? (int32_t)percent[j] : -1 - (int32_t)(UINT32_MAX - percent[j]);
        volatile double multiplier = (double)rate * 0.01;
        volatile double scaled = multiplier * (double)*targets[j];
        volatile double combined = scaled + (double)*targets[j];
        volatile double result = combined + (double)addition;
        int32_t value = result >= -2147483648.0 && result < 2147483648.0 ? (int32_t)result : INT32_MIN;

        if (value > maximum[j]) value = maximum[j];
        if (value < minimum[j]) value = minimum[j];
        *targets[j] = value;
    }
    for (j = 0; j < 4; ++j) {
        uint32_t combined = (uint32_t)pending.elements[j] + elements[j];
        int32_t value = combined <= INT32_MAX ? (int32_t)combined :
                            -1 - (int32_t)(UINT32_MAX - combined);

        pending.elements[j] = value > 100 ? 100 : value;
    }
    *values = pending;
    *details = pending_details;
    return 1;
}

int cg_character_status_substitute_equipment(const cg_character_item *const *equipment,
                                                const int *enabled, size_t count,
                                                const cg_character_suit_limits *limits,
                                                cg_character_status_values *values,
                                                cg_character_detail_values *details)
{
    static const size_t fields[17] = {18, 19, 20, 21, 22, 39, 40, 41, 42, 43, 44, 23, 24, 25, 26, 74, 55};
    cg_character_status_values pending;
    cg_character_detail_values pending_details;
    uint32_t flat[17] = {0};
    uint32_t percent[17] = {0};
    int32_t *targets[17];
    int32_t maximum[17];
    size_t i;
    size_t j;

    if (equipment == NULL || enabled == NULL || count < 8 || limits == NULL ||
        values == NULL || details == NULL) return 0;
    pending = *values;
    pending_details = *details;
    for (j = 0; j < 5; ++j) {
        targets[j] = pending.values + j + 2;
        maximum[j] = 10000000;
    }
    for (j = 0; j < 10; ++j) {
        size_t index = j < 6 ? j + 4 : j - 6;

        targets[j + 5] = pending_details.fields + index;
        maximum[j + 5] = limits->details[index];
    }
    for (j = 0; j < 2; ++j) {
        targets[j + 15] = pending_details.extra + j;
        maximum[j + 15] = limits->work_850[j + 3];
    }
    for (i = 0; i < 8; ++i) {
        if (equipment[i] == NULL || !enabled[i] || equipment[i]->fields[65] < 1) continue;
        for (j = 0; j < 17; ++j) {
            int32_t addition;
            int32_t rate;

            if (!cg_character_item_stat(equipment[i], fields[j], &addition, &rate)) return 0;
            flat[j] += (uint32_t)addition;
            percent[j] += (uint32_t)rate;
        }
    }
    for (j = 0; j < 17; ++j) {
        int32_t addition = flat[j] <= INT32_MAX ? (int32_t)flat[j] : -1 - (int32_t)(UINT32_MAX - flat[j]);
        int32_t rate = percent[j] <= INT32_MAX ? (int32_t)percent[j] : -1 - (int32_t)(UINT32_MAX - percent[j]);
        int32_t minimum = j == 0 || j >= 15 ? 0 : -100;
        volatile double multiplier = (double)rate * 0.01 + 1.0;
        volatile double scaled = multiplier * (double)addition;
        volatile double result = scaled + (double)*targets[j];
        int32_t value = result >= -2147483648.0 && result < 2147483648.0 ? (int32_t)result : INT32_MIN;

        if (value > maximum[j]) value = maximum[j];
        if (value < minimum) value = minimum;
        *targets[j] = value;
    }
    *values = pending;
    *details = pending_details;
    return 1;
}

static int32_t injury_reduce(int32_t value, double rate)
{
    volatile float base = (float)value;
    volatile double scaled = (double)base * rate;
    volatile float reduction = (float)scaled;
    volatile float result = base - reduction;

    return result >= -2147483648.0 && result < 2147483648.0 ? (int32_t)result : INT32_MIN;
}

static int32_t suit_value(int32_t value, int32_t amount, int percent)
{
    uint32_t result;

    if (percent) {
        volatile float base = (float)value;
        volatile float rate = (float)amount;
        volatile float scaled = base * rate;
        volatile float increment = scaled / 100.0f;

        amount = increment >= -2147483648.0 && increment < 2147483648.0 ?
                    (int32_t)increment : INT32_MIN;
    }
    result = (uint32_t)value + (uint32_t)amount;
    return result <= INT32_MAX ? (int32_t)result : -1 - (int32_t)(UINT32_MAX - result);
}

int cg_character_status_item_bonus(const cg_character_item *item, cg_character_status_values *values,
                                    cg_character_detail_values *details)
{
    static const size_t base_fields[7] = {27, 28, 18, 19, 20, 21, 22};
    static const size_t detail_fields[10] = {23, 24, 25, 26, 39, 40, 41, 42, 43, 44};
    size_t j;

    if (item == NULL || values == NULL || details == NULL) return 0;
    if (item->fields[45] != 22 || item->fields[47] <= 0) return 1;
    for (j = 0; j < 7; ++j) values->values[j] = suit_value(values->values[j], item->fields[base_fields[j]], 0);
    for (j = 0; j < 10; ++j) details->fields[j] = suit_value(details->fields[j], item->fields[detail_fields[j]], 0);
    values->power = suit_value(values->power, item->fields[36], 0);
    values->dex = suit_value(values->dex, item->fields[37], 0);
    values->intelligence = suit_value(values->intelligence, item->fields[38], 0);
    values->charm = suit_value(values->charm, item->fields[31], 0);
    values->luck = suit_value(values->luck, item->fields[29], 0);
    for (j = 0; j < 2; ++j) {
        int32_t element = item->fields[32 + j];

        if (element >= 1 && element <= 4) {
            values->elements[element - 1] = suit_value(values->elements[element - 1], item->fields[34 + j], 0);
        }
    }
    return 1;
}

int cg_character_status_inventory_bonus(const cg_character_inventory_entry *inventory,
                                            size_t count, cg_character_status_values *values,
                                            cg_character_detail_values *details)
{
    size_t i;

    if ((count != 0 && inventory == NULL) || values == NULL || details == NULL) return 0;
    for (i = 8; i < count; ++i) {
        const cg_character_item *item = &inventory[i].item;

        if (!inventory[i].present || item->fields[45] != 22 || item->fields[47] <= 0) continue;
        return cg_character_status_item_bonus(item, values, details);
    }
    return 1;
}

int cg_character_status_suits(int kind, const cg_suit_table *suits,
                                const int32_t *active, size_t count,
                                const cg_character_suit_limits *limits,
                                cg_character_status_values *values,
                                cg_character_detail_values *details, int32_t *luck)
{
    static const size_t fields[10] = {12, 13, 14, 15, 28, 29, 30, 31, 32, 33};
    cg_character_status_values pending;
    cg_character_detail_values pending_details;
    int32_t pending_luck;
    size_t i;

    if ((kind != 1 && kind != 3) || suits == NULL ||
        (suits->count != 0 && suits->entries == NULL) ||
        (count != 0 && active == NULL) || limits == NULL ||
        values == NULL || details == NULL || luck == NULL) return 0;
    pending = *values;
    pending_details = *details;
    pending_luck = *luck;
    for (i = 0; i < count; ++i) {
        const cg_suit_record *suit = cg_suit_find(suits, active[i]);
        size_t j;
        int percent;

        if (suit == NULL || suit->fields[6] <= 0) continue;
        percent = suit->fields[6] == 1;
        if (!cg_character_suit_base_stats(suits, active + i, 1, pending.values, pending.values)) return 0;
        for (j = 0; j < 10; ++j) {
            int32_t value = suit_value(pending_details.fields[j], suit->fields[fields[j]], percent);

            if (value > limits->details[j]) value = limits->details[j];
            if (value < -100) value = -100;
            pending_details.fields[j] = value;
        }
        pending.luck = suit_value(pending.luck, suit->fields[18], percent);
        if (kind == 1) {
            static const size_t extra_fields[5] = {25, 26, 27, 34, 35};

            for (j = 0; j < 2; ++j) {
                int32_t *field = j == 0 ? &pending.charm : &pending.fame;
                int32_t value = suit_value(*field, suit->fields[20 - j], percent);

                if (value > limits->work_840[j]) value = limits->work_840[j];
                if (value < 0) value = 0;
                *field = value;
            }
            for (j = 0; j < 5; ++j) {
                int32_t *field = j == 0 ? &pending.power : j == 1 ? &pending.dex :
                                    j == 2 ? &pending.intelligence : pending_details.extra + j - 3;
                int32_t value = suit_value(*field, suit->fields[extra_fields[j]], percent);

                if (value > limits->work_850[j]) value = limits->work_850[j];
                if (value < -100) value = -100;
                *field = value;
            }
        }
        for (j = 0; j < 2; ++j) {
            int32_t element = suit->fields[21 + j];

            if (element >= 1 && element <= 4) {
                pending.elements[element - 1] = suit_value(pending.elements[element - 1],
                                                            suit->fields[23 + j], percent);
            }
        }
        for (j = 0; j < 4; ++j) {
            if (pending.elements[j] > 100) pending.elements[j] = 100;
            if (pending.elements[j] < 0) pending.elements[j] = 0;
        }
        if (pending_luck > limits->luck) pending_luck = limits->luck;
        if (pending_luck < 1) pending_luck = 1;
    }
    *values = pending;
    *details = pending_details;
    *luck = pending_luck;
    return 1;
}

int cg_character_status_injury(int32_t injury, cg_character_status_values *values,
                                cg_character_detail_values *details)
{
    if (values == NULL || details == NULL) return 0;
    if (injury < 1) return 1;
    if (injury <= 25) {
        details->fields[3] = injury_reduce(details->fields[3], 0.15);
    } else if (injury <= 50) {
        details->fields[3] = injury_reduce(details->fields[3], 0.3);
        values->values[2] = injury_reduce(values->values[2], 0.15);
    } else if (injury <= 75) {
        details->fields[3] = injury_reduce(details->fields[3], 0.6);
        values->values[2] = injury_reduce(values->values[2], 0.3);
        values->values[3] = injury_reduce(values->values[3], 0.15);
    } else {
        details->fields[3] = 0;
        values->values[2] = injury_reduce(values->values[2], 0.6);
        values->values[3] = injury_reduce(values->values[3], 0.3);
        details->fields[0] = injury_reduce(details->fields[0], 0.5);
    }
    return 1;
}

int cg_character_status_view(const cg_character_login_state *state,
                                const cg_character_status_values *values,
                                const cg_experience_table *experience, int use_custom,
                                int maximum_level, cg_world_character_status *out)
{
    cg_world_character_status pending = {0};
    int next;
    size_t i;

    if (state == NULL || values == NULL || out == NULL || state->integers[0] != 1 ||
        state->integers[8] < 0 || state->integers[8] == INT32_MAX ||
        memchr(state->name, '\0', sizeof(state->name)) == NULL ||
        memchr(state->own_title, '\0', sizeof(state->own_title)) == NULL ||
        !cg_level_experience_get(experience, use_custom, maximum_level,
                                state->integers[8] + 1, &next)) return 0;
    pending.numbers[0] = state->integers[9];
    pending.numbers[1] = values->values[0];
    pending.numbers[2] = state->integers[10];
    pending.numbers[3] = values->values[1];
    for (i = 0; i < 5; ++i) pending.numbers[4 + i] = values->attributes[i];
    pending.numbers[9] = values->power;
    pending.numbers[10] = values->dex;
    pending.numbers[11] = values->intelligence;
    pending.numbers[12] = state->integers[41];
    pending.numbers[13] = next;
    pending.numbers[14] = state->integers[8];
    for (i = 0; i < 5; ++i) pending.numbers[15 + i] = values->values[2 + i];
    pending.numbers[20] = values->charm;
    pending.numbers[21] = values->fame;
    for (i = 0; i < 4; ++i) pending.numbers[22 + i] = values->elements[i];
    pending.numbers[26] = state->integers[54];
    pending.numbers[27] = state->integers[62];
    pending.extra = state->integers[55];
    memcpy(pending.name, state->name, sizeof(pending.name));
    memcpy(pending.own_title, state->own_title, sizeof(pending.own_title));
    *out = pending;
    return 1;
}

int cg_character_details_view(const cg_character_login_state *state,
                                const cg_character_detail_values *values,
                                cg_world_character_details *out)
{
    cg_world_character_details pending = {0};
    size_t i;

    if (state == NULL || values == NULL || out == NULL || state->integers[0] != 1) return 0;
    for (i = 0; i < 10; ++i) pending.numbers[i] = values->fields[i];
    pending.numbers[10] = state->integers[245];
    pending.numbers[11] = state->integers[38];
    pending.numbers[12] = values->fields[10];
    pending.numbers[13] = state->integers[254];
    pending.numbers[14] = values->fields[11];
    pending.numbers[15] = state->integers[53];
    pending.numbers[16] = state->integers[33];
    pending.numbers[17] = values->fields[12];
    memcpy(pending.extra, values->extra, sizeof(pending.extra));
    *out = pending;
    return 1;
}
