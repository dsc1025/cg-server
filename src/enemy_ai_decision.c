#include "enemy_ai.h"

static const struct {
    int skill;
    int action;
} actions[] = {
    {0, 16},
    {1, 17},
    {3, 17},
    {4, 18},
    {5, 22},
    {6, 23},
    {7, 40},
    {8, 43},
    {9, 41},
    {10, 44},
    {11, 42},
    {12, 60},
    {19, 46},
    {20, 46},
    {21, 46},
    {22, 46},
    {23, 46},
    {24, 46},
    {25, 46},
    {26, 46},
    {27, 46},
    {28, 46},
    {29, 46},
    {30, 46},
    {31, 47},
    {32, 48},
    {33, 48},
    {34, 48},
    {35, 48},
    {36, 48},
    {37, 48},
    {38, 48},
    {39, 48},
    {40, 48},
    {41, 48},
    {42, 48},
    {43, 48},
    {44, 48},
    {45, 48},
    {46, 48},
    {47, 48},
    {48, 48},
    {49, 48},
    {50, 58},
    {51, 58},
    {52, 58},
    {53, 58},
    {88, 58},
    {54, 59},
    {55, 51},
    {56, 55},
    {57, 52},
    {58, 54},
    {59, 53},
    {60, 56},
    {61, 45},
    {62, 45},
    {63, 45},
    {64, 57},
    {65, 57},
    {66, 57},
    {67, 49},
    {72, 64},
    {75, 74},
    {76, 74},
    {77, 74},
    {78, 74},
    {79, 74},
    {80, 74},
    {81, 80},
    {82, 78},
    {83, 79},
    {84, 77},
    {85, 75},
    {86, 73},
    {87, 76},
    {93, 81},
    {94, 25},
    {95, 24},
    {96, 26},
    {97, 82},
    {257, 2601},
    {258, 2600},
    {259, 2602}
};

static void convert_action(int skill, int *action)
{
    size_t i;

    for (i = 0; i < sizeof(actions) / sizeof(actions[0]); ++i) {
        if (actions[i].skill == skill) {
            *action = actions[i].action;
            return;
        }
    }
    if (skill >= 1001 && skill <= 1006) {
        if (skill == 1003) *action = 74;
        else if (skill == 1004) *action = 2501;
        else if (skill == 1005) *action = 2502;
        else if (skill == 1006) *action = 2503;
        else *action = 2500;
    }
    else if (skill == 2005) *action = 4000;
    else if (skill >= 4001 && skill <= 4003) *action = skill;
}

static int special_action(int id, int *action)
{
    switch (id) {
    case 7300:
        *action = 4;
        return 1;
    case 7400:
        *action = 1;
        return 1;
    case 15000:
    case 16000:
        *action = 2;
        return 1;
    case 15001:
        *action = 6;
        return 1;
    case 15002:
        *action = 0;
        return 1;
    default:
        return 0;
    }
}

int cg_enemy_ai_choose(const cg_enemy_ai *ai, const cg_enemy_ai_self_state *self,
                        const cg_enemy_ai_battle_state *battle, int actor_position,
                        int previous_rule_one_based, const cg_tech_table *techs,
                        const cg_skill_table *skills, cg_enemy_ai_random random, void *context,
                        cg_enemy_ai_command *command)
{
    size_t slot;

    if (ai == NULL || self == NULL || battle == NULL || techs == NULL || skills == NULL ||
        random == NULL || command == NULL || battle->self_side < 0 || battle->self_side > 1) {
        return -2;
    }
    for (slot = 0; slot < 10; ++slot) {
        cg_enemy_ai_rule rule;
        int passes;
        int target;
        int tech_index;
        int skill_id = -1;
        int skill_index;

        if (previous_rule_one_based == (int)slot + 1) continue;
        cg_enemy_ai_get_rule(ai, slot, &rule);
        if (rule.condition < 0 || rule.condition > 94) continue;
        passes = cg_enemy_ai_battle_condition(rule.condition, rule.parameter, self, battle,
                                               random, context);
        if (passes < 0) return -2;
        if (!passes) continue;
        if (rule.target >= 0 && rule.target <= 43) {
            target = cg_enemy_ai_select_target(rule.target, battle, actor_position, random, context);
            if (target == -1) continue;
            command->target = target;
        }
        command->tech_id = -1;
        if (special_action(rule.action, &command->action)) return (int)slot;
        tech_index = cg_tech_find_index(techs, rule.action);
        if (tech_index >= 0) skill_id = techs->entries[tech_index].fields[2];
        if ((battle->battle_flags & 0x10) != 0 && battle->block_count > 0) {
            skill_index = cg_skill_find_index(skills, skill_id);
            if (skill_index >= 0 && skills->entries[skill_index].fields[2] == 3) continue;
        }
        convert_action(skill_id, &command->action);
        command->tech_id = rule.action;
        return (int)slot;
    }
    return -1;
}

