#include "battle_command.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

static int handler_equal(const unsigned char *left, const char *right)
{
    unsigned char a;
    unsigned char b;

    do {
        a = *left++;
        b = (unsigned char)*right++;
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a + ('a' - 'A'));
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b + ('a' - 'A'));
        if (a != b) return 0;
    } while (a != 0);
    return 1;
}

int cg_battle_command_pet_skill_base_mask(const int32_t techniques[10], int weapon_type, uint32_t weapon_flags,
                                            uint32_t sealed, const cg_tech_table *techs,
                                            const cg_skill_table *skills, uint32_t *mask)
{
    const cg_tech_record *tech;
    uint32_t pending = 0;
    int slot;
    int index;

    if (techniques == NULL || techs == NULL || skills == NULL || mask == NULL ||
        (techs->count != 0 && techs->entries == NULL) ||
        (skills->count != 0 && skills->entries == NULL)) return 0;
    for (slot = 0; slot < 10; ++slot) {
        if (techniques[slot] == -1) continue;
        index = cg_tech_find_index(techs, techniques[slot]);
        if (index < 0) continue;
        tech = &techs->entries[index];
        if (tech->fields[2] == -1) continue;
        index = cg_skill_find_index(skills, tech->fields[2]);
        if (index < 0 || ((uint32_t)skills->entries[index].fields[2] & ~UINT32_C(2)) != 1) continue;
        if (memchr(tech->text[1], '\0', sizeof(tech->text[1])) == NULL) return 0;
        if (handler_equal(tech->text[1], "TECH_GuardBreak") &&
            ((uint32_t)weapon_type - 4u <= 2u || (weapon_flags & UINT32_C(0x70)) != 0)) continue;
        pending |= UINT32_C(1) << slot;
    }
    *mask = pending & ~sealed;
    return 1;
}

int cg_battle_command_restrict_skill_mask(int kind, const int32_t *ids, size_t count, uint32_t restriction_flags,
                                            int force, uint32_t incoming, uint32_t *mask)
{
    uint32_t pending = incoming;
    size_t slot;

    if (mask == NULL) return 0;
    if (((restriction_flags & UINT32_C(4)) != 0 || force > 0) && (kind == 1 || kind == 2 || kind == 3)) {
        if ((count != 0 && ids == NULL) || (kind != 1 && count != 10)) return 0;
        for (slot = 0; slot < count; ++slot) {
            if ((kind == 1 && ids[slot] == 98) ||
                (kind != 1 && (uint32_t)ids[slot] - 9800u < 100u))
                pending &= ~(UINT32_C(1) << (slot & 31u));
        }
    }
    *mask = pending;
    return 1;
}

int cg_battle_command_pet_skill_mask(const int32_t techniques[10], int weapon_type, uint32_t weapon_flags,
                                       uint32_t sealed, uint32_t battle_flags, uint32_t restriction_flags, int force,
                                       const cg_tech_table *techs,
                                       const cg_skill_table *skills, uint32_t *mask)
{
    uint32_t pending;
    int slot;
    int index;

    if (mask == NULL || !cg_battle_command_pet_skill_base_mask(techniques, weapon_type, weapon_flags,
            sealed, techs, skills, &pending) ||
        !cg_battle_command_restrict_skill_mask(3, techniques, 10, restriction_flags, force, pending, &pending)) return 0;
    if ((battle_flags & UINT32_C(0x10)) != 0) {
        for (slot = 0; slot < 10; ++slot) {
            if ((pending & (UINT32_C(1) << slot)) == 0) continue;
            index = cg_tech_find_index(techs, techniques[slot]);
            if (index < 0) continue;
            index = cg_skill_find_index(skills, techs->entries[index].fields[2]);
            if (index >= 0 && skills->entries[index].fields[2] == 3) pending &= ~(UINT32_C(1) << slot);
        }
    }
    *mask = pending;
    return 1;
}

int cg_battle_command_player_skill_base_mask(const int32_t *ids, size_t count,
                                               const cg_battle_command_player_skill_state *state,
                                               const cg_skill_table *skills, const cg_job_table *jobs, uint32_t *mask)
{
    const cg_skill_record *skill;
    uint32_t pending = 0;
    uint32_t weapons;
    uint32_t bit;
    size_t slot;
    int weapon;
    int index;

    if ((count != 0 && ids == NULL) || count > INT_MAX || state == NULL || skills == NULL || jobs == NULL ||
        mask == NULL || (skills->count != 0 && skills->entries == NULL) ||
        (jobs->count != 0 && jobs->entries == NULL)) return 0;
    weapon = state->weapon_type < 0 ? 7 : state->weapon_type;
    for (slot = 0; slot < count; ++slot) {
        if (ids[slot] < 0) continue;
        index = cg_skill_find_index(skills, ids[slot]);
        if (index < 0) continue;
        skill = &skills->entries[index];
        bit = UINT32_C(1) << (slot & 31u);
        if (((uint32_t)skill->fields[2] & ~UINT32_C(2)) == 1) {
            weapons = (uint32_t)skill->fields[7];
            if (weapons != 0 && (weapons & (UINT32_C(1) << ((uint32_t)weapon & 31u))) == 0 &&
                (weapons & state->weapon_flags) == 0) continue;
            if (ids[slot] == 8) {
                if (state->skill_8_allowed) pending |= bit;
            } else if (cg_skill_job_limit(skills, jobs, ids[slot], state->job) > 0) pending |= bit;
        }
        if (skill->fields[2] == 4 && state->category_4_allowed) pending |= bit;
    }
    *mask = pending;
    return 1;
}

int cg_battle_command_player_skill_mask(const int32_t *ids, size_t count,
                                          const cg_battle_command_player_skill_state *state,
                                          uint32_t sealed, uint32_t battle_flags, uint32_t restriction_flags,
                                          int force, int battle_type,
                                          int inventory_space, const cg_skill_table *skills,
                                          const cg_job_table *jobs, uint32_t *mask)
{
    uint32_t pending;
    size_t slot;
    int index;

    if (mask == NULL || !cg_battle_command_player_skill_base_mask(ids, count, state, skills, jobs, &pending) ||
        !cg_battle_command_restrict_skill_mask(1, ids, count, restriction_flags, force,
                                                pending & ~sealed, &pending)) return 0;
    for (slot = 0; slot < count; ++slot) {
        if (ids[slot] == 2002 || (ids[slot] == 72 && (battle_type == 2 || !inventory_space))) {
            pending &= ~(UINT32_C(1) << (slot & 31u));
            continue;
        }
        if ((battle_flags & UINT32_C(0x10)) == 0 || ids[slot] < 0) continue;
        index = cg_skill_find_index(skills, ids[slot]);
        if (index >= 0 && skills->entries[index].fields[2] == 3)
            pending &= ~(UINT32_C(1) << (slot & 31u));
    }
    *mask = pending;
    return 1;
}

uint32_t cg_battle_command_player_weapon_flags(uint32_t incoming, uint32_t side_flags, uint32_t data_flags,
                                                 const cg_battle_effects *effects, int weapon_type,
                                                 uint32_t weapon_flags)
{
    uint32_t pending = incoming;
    uint32_t byte;

    if (!cg_battle_effects_can_act(effects) || (data_flags & UINT32_C(1)) != 0) pending |= UINT32_C(0x14);
    if ((side_flags & UINT32_C(1)) != 0) pending |= UINT32_C(0x2001c);
    if ((weapon_flags & UINT32_C(0x10)) != 0) byte = 1;
    else if ((weapon_flags & UINT32_C(0x20)) != 0) byte = 4;
    else if ((weapon_flags & UINT32_C(0x40)) != 0) byte = 2;
    else if (weapon_type == 5) byte = 4;
    else if (weapon_type == 6) byte = 2;
    else return pending | (weapon_type == 4 ? UINT32_C(0x100) : UINT32_C(0x80));
    return (pending & ~UINT32_C(0xff00)) | (byte << 8);
}

int32_t cg_battle_escape_rate(int kind, int32_t attempts, int32_t level, int32_t luck,
                                int32_t enemy_base, const cg_battle_escape_opponent opponents[10])
{
    int32_t opposing_level = 0;
    int32_t difference;
    int32_t rate;
    uint32_t raw;
    int i;

    raw = (uint32_t)attempts * 30u;
    if (kind == 2) raw += (uint32_t)enemy_base;
    else {
        if (opponents == NULL) return 0;
        for (i = 0; i < 10; ++i) {
            if (!opponents[i].present) continue;
            if ((opponents[i].flags & UINT32_C(0x40)) != 0) {
                raw = (uint32_t)opposing_level - 200u;
                opposing_level = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
                break;
            }
            if (opposing_level < opponents[i].level) opposing_level = opponents[i].level;
        }
        if (opposing_level == 0) return 100;
        raw = (uint32_t)level - (uint32_t)opposing_level;
        difference = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        if (luck < 1) luck = 1;
        if (luck > 5) luck = 5;
        raw = (uint32_t)(difference / 2) + (uint32_t)attempts * 30u + (uint32_t)luck * 3u;
    }
    rate = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    return rate < 1 ? 1 : rate;
}

int cg_battle_surprise(int32_t luck, float own_level, float opposing_level, int32_t equipment_bonus,
                          cg_enemy_ai_random random, void *context)
{
    static const int thresholds[18] = {90, 80, 70, 60, 50, 40, 30, 20, 10, 1, 0, -1, -10, -20, -30, -40, -50, -60};
    static const int first[18] = {55, 45, 35, 30, 25, 20, 15, 12, 10, 8, 6, 6, 6, 6, 6, 6, 6, 6};
    static const int second[18] = {1, 1, 1, 1, 1, 1, 1, 3, 5, 7, 10, 15, 20, 25, 30, 40, 50, 60};
    volatile float value;
    volatile float difference;
    int32_t score;
    int index;
    int draw;

    value = (float)luck * 5.0f;
    difference = own_level - opposing_level;
    difference = difference * 0.5f;
    value = value + (float)equipment_bonus;
    value = value + difference;
    score = (double)value >= INT32_MIN && (double)value < 2147483648.0 ? (int32_t)value : INT32_MIN;
    for (index = 0; index < 18; ++index) if (score >= thresholds[index]) break;
    if (index == 18) return 0;
    if (random == NULL) return -1;
    draw = random(context, 0, 99);
    if (draw < 0 || draw > 99) return -1;
    if (draw < first[index]) return 1;
    return draw < first[index] + second[index] && luck != 5 ? 2 : 0;
}

int cg_battle_action_speed(const cg_battle_speed_actor *actor, int secondary, int mode,
                            int32_t threshold, float excess_rate, cg_enemy_ai_random random,
                            void *context, int32_t *speed)
{
    int32_t adjustment;
    int32_t luck;
    uint32_t raw;
    int draw;
    volatile float agility;
    volatile float value;
    volatile float resource_factor;
    float base;
    float extra;

    if (actor == NULL || speed == NULL || secondary < 0 || secondary > 1) return 0;
    if (mode >= 2) {
        if (random == NULL) return 0;
        draw = mode == 5 ? random(context, 0, 500) : random(context, 501, 1000);
        if (draw < (mode == 5 ? 0 : 501) || draw > (mode == 5 ? 500 : 1000)) return 0;
        *speed = draw;
        return 1;
    }
    if ((float)actor->maximum_hp + (float)actor->maximum_fp == 0.0f) {
        *speed = INT32_MIN;
        return 1;
    }
    if (actor->action[0] == 9 || actor->action[0] == 6) adjustment = 50;
    else if (actor->action[0] == 3) adjustment = -50;
    else if (actor->action[0] == 4) adjustment = 0;
    else adjustment = actor->tech_speed[secondary];
    agility = (float)actor->agility;
    if (actor->effects != NULL && actor->effects->work_e0[2] != 0) {
        volatile double change = (double)(float)actor->effects->work_e0[2] * 0.01;

        change = change * (double)agility;
        agility = (float)(change + (double)agility);
    }
    if (agility < 0.0f) agility = 0.0f;
    if ((float)threshold < agility) {
        agility = agility - (float)threshold;
        agility = agility * excess_rate;
        agility = agility + (float)threshold;
    }
    value = (float)actor->luck;
    luck = value >= INT32_MIN && (double)value < 2147483648.0 ? (int32_t)value : INT32_MIN;
    raw = (uint32_t)luck * 5u;
    luck = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    base = actor->action[0] == 2500 || (secondary && actor->action[1] == 2500) ? 0.0f : 1000.0f;
    extra = secondary ? -600.0f : 0.0f;
    resource_factor = ((float)actor->hp + (float)actor->fp) /
                      ((float)actor->maximum_hp + (float)actor->maximum_fp);
    resource_factor = 2.0f - resource_factor;
    value = agility * 0.5f;
    value = value + 50.0f;
    value = value + (float)luck;
    value = value + (float)adjustment;
    value = value - 50.0f;
    value = value * resource_factor;
    value = value + base;
    value = value + extra;
    *speed = value >= INT32_MIN && (double)value < 2147483648.0 ? (int32_t)value : INT32_MIN;
    return 1;
}

int cg_battle_command_target_allowed(int target, uint32_t flags)
{
    if (target == 42) return (flags & UINT32_C(0x200)) != 0;
    if (target == 40 || target == 41) return (flags & UINT32_C(0x100)) != 0;
    if ((uint32_t)target - 20u < 20u) return (flags & UINT32_C(0x80)) != 0;
    return 1;
}
