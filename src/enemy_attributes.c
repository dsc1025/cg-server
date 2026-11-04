#include "enemy_data.h"

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int32_t truncate_value(float value)
{
    return value >= -2147483648.0 && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

static void allocation_weights(uint32_t weights[21])
{
    uint32_t counts[21] = {1};
    size_t attribute;
    size_t total;

    for (attribute = 0; attribute < 5; ++attribute) {
        uint32_t next[21] = {0};

        for (total = 0; total <= 20; ++total) {
            size_t drop;

            for (drop = 0; drop <= 4 && drop <= total; ++drop) next[total] += counts[total - drop];
        }
        for (total = 0; total <= 20; ++total) counts[total] = next[total];
    }
    weights[0] = counts[0];
    for (total = 1; total <= 20; ++total) weights[total] = weights[total - 1] + counts[total];
}

int cg_enemy_generate_allocation(int maximum_drop, cg_dungeon_random *shuffle,
                                    cg_enemy_attribute_random random, void *context, uint32_t *out)
{
    uint32_t weights[21];
    uint32_t pending = 0;
    int order[5] = {0, 1, 2, 3, 4};
    int remaining = 0;
    int roll;
    int i;

    if (out == NULL) return 0;
    if (maximum_drop <= 0) {
        *out = 0x44444u;
        return 1;
    }
    if (shuffle == NULL || shuffle->state == 0 || shuffle->state >= 2147483647u || random == NULL) return 0;
    if (maximum_drop > 20) maximum_drop = 20;
    allocation_weights(weights);
    roll = random(context, 0, (int)weights[maximum_drop] - 1);
    if (roll < 0 || (uint32_t)roll >= weights[maximum_drop]) return 0;
    for (i = maximum_drop - 1; i >= 0; --i) {
        if (weights[i] < (uint32_t)roll) {
            remaining = i + 1;
            break;
        }
    }
    if (remaining == 0) {
        *out = 0x44444u;
        return 1;
    }
    for (i = 1; i < 5; i += 2) {
        int pair;
        int first;
        int second;
        int value;

        if (!cg_dungeon_random_range(shuffle, 0, (i + 1) * (i + 2) - 1, &pair)) return 0;
        first = pair / (i + 2);
        second = pair % (i + 2);
        value = order[i];
        order[i] = order[first];
        order[first] = value;
        value = order[i + 1];
        order[i + 1] = order[second];
        order[second] = value;
    }
    for (i = 0; i < 5; ++i) {
        int drop = 0;

        if (remaining != 0) {
            int limit = remaining < 4 ? remaining : 4;

            drop = random(context, 0, limit);
            if (drop < 0 || drop > limit) return 0;
            remaining -= drop;
        }
        pending |= (uint32_t)(4 - drop) << (order[i] * 4);
    }
    *out = pending;
    return 1;
}

static int calculate_initial_attributes(const cg_enemy_base *base, int32_t level_steps,
                                            int growth_roll, uint32_t allocation_roll,
                                            const int bonus_rolls[10], int32_t maximum_allocation,
                                            int clamp_negative, cg_enemy_initial_attributes *out)
{
    static const unsigned shifts[5] = {24, 18, 12, 6, 0};
    cg_enemy_initial_attributes pending = {0};
    int32_t allocation[5];
    uint32_t packed = 0;
    uint32_t total = 0;
    volatile double deduction;
    double base_growth;
    volatile float growth;
    volatile float steps;
    volatile float initial;
    volatile float scale;
    size_t i;

    if (base == NULL || bonus_rolls == NULL || out == NULL || growth_roll < 5 || growth_roll > 10) return 0;
    for (i = 0; i < 10; ++i) {
        if (bonus_rolls[i] < 0 || bonus_rolls[i] > 4) return 0;
    }
    deduction = (double)growth_roll * 0.1;
    base_growth = clamp_negative ? (double)base->fields[2] : (double)(float)base->fields[2];
    growth = (float)(base_growth - deduction);
    for (i = 0; i < 5; ++i) {
        int32_t value = signed_value((uint32_t)base->fields[4 + i] +
                                        ((allocation_roll >> (i * 4)) & 7u) - 2u);

        if (clamp_negative && value < 0) value = 0;
        allocation[i] = value;
        pending.allocation[i] = value < maximum_allocation ? value : maximum_allocation;
        packed += (uint32_t)value << shifts[i];
        total += (uint32_t)base->fields[4 + i];
    }
    pending.packed_allocation = signed_value(packed);
    for (i = 0; i < 10; ++i) {
        size_t attribute = (size_t)bonus_rolls[i];

        allocation[attribute] = signed_value((uint32_t)allocation[attribute] + 1u);
    }
    steps = (float)level_steps;
    initial = (float)base->fields[1];
    scale = steps * growth;
    scale = scale + initial;
    for (i = 0; i < 5; ++i) {
        volatile float value = (float)allocation[i];

        value = value * scale;
        pending.attributes[i] = truncate_value(value);
    }
    if (signed_value(total) >= 100) pending.rank = 0;
    else if (signed_value(total) >= 95) pending.rank = 1;
    else if (signed_value(total) >= 90) pending.rank = 2;
    else if (signed_value(total) >= 85) pending.rank = 3;
    else if (signed_value(total) >= 80) pending.rank = 4;
    else pending.rank = signed_value(total) >= 0 ? 5 : 0;
    *out = pending;
    return 1;
}

int cg_enemy_calculate_initial_attributes(const cg_enemy_base *base, int32_t level_steps,
                                            int growth_roll, uint32_t allocation_roll,
                                            const int bonus_rolls[10], int32_t maximum_allocation,
                                            cg_enemy_initial_attributes *out)
{
    return calculate_initial_attributes(base, level_steps, growth_roll, allocation_roll, bonus_rolls,
                                            maximum_allocation, 1, out);
}

int cg_enemy_calculate_guardian_attributes(const cg_enemy_base *base, int32_t level_steps,
                                             int growth_roll, uint32_t allocation_roll,
                                             const int bonus_rolls[10], int32_t maximum_allocation,
                                             cg_enemy_initial_attributes *out)
{
    return calculate_initial_attributes(base, level_steps, growth_roll, allocation_roll, bonus_rolls,
                                            maximum_allocation, 0, out);
}
