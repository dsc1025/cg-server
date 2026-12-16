#include "game_resources.h"
#include "battle_settlement.h"
#include "battle_dispatch.h"
#include "battle_equipment.h"
#include "world_protocol.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "database.h"

struct cg_game_generation_resources {
    cg_dungeon_random random[2];
    cg_dungeon_mt_random shuffle_random[2];
    cg_dungeon_workspace *workspaces[2];
    cg_dungeon_special_floors specials[2];
    cg_dungeon_generation_hooks hooks[2];
    cg_dungeon_generation_job jobs[2];
    cg_login_dungeon_npc_context npcs[2];
    cg_game_dungeon_context service;
    unsigned char base_name[64];
};

struct cg_game_session_resources {
    cg_game_entry_state_binding state;
    cg_game_entry_binding entry;
    cg_game_logout_binding logout;
    cg_login_entry_context entry_configuration;
    cg_login_entry_tail_context tail;
    cg_character_logout_context logout_configuration;
};

struct cg_game_walk_resources {
    cg_login_network *network;
    cg_game_pools *pools;
    cg_login_walk_action_context actions;
    cg_character_walk_queue_context queue;
    cg_character_walk_step_context base_step;
    cg_character_walk_step_context step;
    cg_character_walk_effect_context effects;
    cg_character_walk_effect_context base_effects;
    const cg_localized_messages *messages;
    cg_character_walk_area_context area;
    cg_character_walk_area_context base_area;
    cg_login_npc_walk_binding npc;
};

struct cg_game_riding_resources {
    cg_login_riding_context configuration;
    cg_character_riding_skill_context skill;
    cg_character_pet_mount_context mount;
    cg_character_pet_dismount_context dismount;
};

typedef struct {
    cg_battle_support_context command;
    cg_battle_target_context targets;
    cg_enemy_ai_random target_random;
    void *target_random_context;
    uint32_t (*target_random_u32)(void *context);
    void *target_random_u32_context;
    cg_battle_substitute_context substitute;
    cg_battle_erosion_context erosion;
    cg_battle_network_erosion_context erosion_binding;
    cg_battle_banish_context banish;
    cg_battle_status_skill_context status_skill;
    cg_battle_status_application_context status_application;
    cg_battle_barrier_context status_barrier;
    cg_battle_cure_context cure;
    cg_battle_barrier_context cure_barrier;
    cg_battle_forced_death_context forced_death;
    cg_battle_sacrifice_context sacrifice;
    cg_battle_sacrifice_damage_context sacrifice_damage;
    cg_battle_sacrifice_damage_context direct_damage;
    cg_battle_sabotage_command_context sabotage;
    cg_battle_summon_context summon;
    cg_battle_enemy_summon_finish_context summon_finish;
    cg_battle_enemy_generation_access summon_generation;
    cg_battle_enemy_generation_context summon_generation_configuration;
    cg_character_pet_source_context summon_generation_source;
    cg_battle_revive_context revive;
    cg_battle_network_revive_context revive_binding;
    cg_battle_random_effect_context random_effect;
    cg_battle_status_skill_context random_status;
    cg_battle_status_application_context random_application;
    cg_battle_barrier_context random_status_barrier;
    cg_battle_sacrifice_context random_death;
    cg_battle_revive_context random_revive;
    cg_battle_network_revive_context random_revive_binding;
    cg_battle_random_sacrifice_context random_sacrifice;
    cg_battle_sacrifice_damage_context random_damage;
    cg_battle_sacrifice_context random_damage_death;
    cg_battle_reverse_context reverse;
    cg_battle_instant_context instant;
    cg_battle_aid_context aid;
    cg_battle_aid_context surgery;
    cg_battle_injury_context surgery_injury;
} cg_game_battle_support_resources;

typedef struct {
    cg_game_battle_resources *battle;
    cg_game_battle_support_resources support;
    cg_battle_party_entry_context base;
    cg_battle_party_entry_context configuration;
    cg_battle_entry_context entry;
    cg_battle_encounter_enemies_context enemies;
    cg_battle_encounter_success_context base_success;
    cg_battle_encounter_success_context success;
    cg_battle_encounter_failure_context base_failure;
    cg_battle_encounter_failure_context failure;
    const cg_battle_exit_context *base_exit;
    cg_battle_exit_context exit;
    cg_battle_exit_context failure_exit;
    cg_battle_death_context death;
    cg_battle_death_context failure_death;
    cg_battle_scene_context scene;
    cg_battle_command_player_context player;
    cg_battle_command_finish_context command_finish;
    cg_battle_player_effects_context effects;
    cg_battle_entry_context wave_entry;
    cg_battle_network_encounter_context levels;
    cg_battle_dispatch_step_context step;
    cg_battle_dispatch_context dispatch;
    cg_battle_action_open_context open;
    cg_battle_action_begin_context begin;
    cg_battle_action_finish_context action_finish;
    cg_battle_action_close_context close;
    cg_battle_dispatch_physical_context physical;
    cg_battle_physical_preparation_context physical_preparation;
    cg_battle_physical_groups_context physical_groups;
    cg_battle_physical_retry_context physical_retry;
    cg_battle_physical_execution_context physical_attack;
    cg_battle_physical_finish_context physical_finish;
    cg_battle_physical_resolution_context physical_resolution;
    cg_battle_physical_hit_execution_context physical_hit;
    cg_battle_physical_resolution_context physical_secondary_resolution;
    cg_battle_physical_hit_execution_context physical_secondary_hit;
    cg_battle_physical_header_context physical_header;
    cg_battle_physical_command_tail_context physical_tail;
    cg_battle_physical_counter_execution_context physical_counter;
    cg_battle_physical_collateral_execution_context physical_secondary;
    cg_battle_heal_execution_context heal;
    cg_battle_heal_access heal_access;
    cg_battle_target_context heal_targets;
    cg_battle_magic_execution_context magic;
    cg_battle_magic_command_result magic_result;
    cg_battle_magic_attack_command_result magic_attack_result;
    cg_battle_magic_calculation_context magic_calculation;
    cg_battle_magic_context magic_damage;
    cg_battle_hit_context magic_gates;
    cg_battle_dummy_context magic_dummy;
    cg_character_item_consumption_context magic_dummy_consumption;
    cg_battle_tribe_context magic_tribes;
    cg_battle_magic_start_context magic_start;
    cg_battle_target_context magic_targets;
    cg_enemy_ai_random magic_target_random;
    void *magic_target_random_context;
    uint32_t (*magic_target_random_u32)(void *context);
    void *magic_target_random_u32_context;
    cg_battle_magic_attack_calculation_context magic_attack_formula;
    cg_battle_magic_attack_rates magic_attack_rates;
    cg_battle_damage_context magic_relation;
    cg_battle_death_resolution_context magic_resolution;
    cg_battle_settlement_context magic_settlement;
    cg_battle_loot_context magic_loot;
    cg_battle_death_context magic_death;
    cg_battle_injury_context magic_injury;
    cg_battle_exit_context magic_exit;
    cg_battle_magic_death_notifications magic_notifications;
    cg_battle_normal_death_notifications magic_normal_notifications;
    cg_battle_equipment_snapshot_context magic_snapshot;
    cg_battle_player_fly_context magic_fly;
    cg_character_party_leave_context magic_fly_party;
    cg_login_party_leave_binding magic_fly_party_binding;
    cg_battle_death_messages magic_messages;
    int magic_messages_default;
    cg_battle_magic_equipment_context magic_equipment;
    cg_battle_equipment_wear_context magic_wear;
    cg_battle_equipment_floor_context magic_floors;
    cg_battle_equipment_wear_output_context magic_wear_hints;
    cg_battle_equipment_protection_context magic_protection;
    cg_character_item_consumption_context magic_protection_consumption;
    int magic_protection_default;
    cg_battle_equipment_aftermath_context magic_aftermath;
    cg_battle_equipment_threshold_context magic_half;
    cg_battle_equipment_threshold_context magic_low;
    cg_battle_equipment_break_context magic_broken;
    cg_battle_equipment_removal_context magic_removal;
    cg_battle_equipment_flag_context magic_types;
    cg_battle_equipment_flag_context magic_break_types;
    cg_battle_equipment_snapshot_context magic_break_snapshot;
    int magic_break_snapshot_default;
    cg_battle_finish_actor_context finish_actor;
    cg_battle_reward_grant_context grant;
    cg_battle_reward_player_context reward_player;
    cg_battle_reward_pet_context reward_pet;
    cg_battle_reward_tail_context reward_tail;
    cg_battle_reward_context rewards;
    cg_battle_loot_context loot;
    cg_battle_loot_reward_context reward_loot;
    cg_character_item_view_context loot_display;
    int32_t party_rates[5];
    cg_character_growth_context growth;
    cg_battle_reward_credit_context credit;
    int32_t credit_rates[10];
} cg_game_battle_party_resources;

typedef struct {
    cg_battle_join_context join;
    cg_battle_network_join_context binding;
    cg_battle_submit_context submit;
    cg_battle_submit_attack_context attack;
    cg_battle_target_context targets;
    cg_battle_submit_skill_input_context skills;
    cg_character_skill_execution_context execution;
    cg_battle_skill_suit_command_context suits;
    cg_battle_withdraw_context withdraw;
} cg_game_battle_command_resources;

struct cg_game_battle_resources {
    cg_game_resources *resources;
    cg_battle_runtime_context runtime;
    cg_battle_encounter_create_context creation;
    cg_battle_encounter_start_context start;
    cg_battle_encounter_start_context base_start;
    cg_battle_dispatch_execution_context *executions;
    cg_battle_dispatch_turn_context *turns;
    cg_battle_dispatch_finalize_context *finalizations;
    cg_battle_finish_context *finishes;
    cg_battle_initialization_context *initializations;
    cg_battle_position_context *positions;
    cg_battle_command_cycle_context *cycles;
    cg_battle_level_average_context *levels;
    cg_battle_next_wave_context *waves;
    cg_battle_enemy_command_context enemy_commands;
    cg_battle_normal_encounter_context *encounters;
    cg_game_battle_party_resources *parties;
    cg_battle_network_context network;
    cg_battle_network_command_input_context command_input;
    cg_battle_network_command_input *inputs;
    cg_game_battle_command_resources *commands;
    cg_battle_return_context returning;
};

static int battle_magic_target_random(void *context, int minimum, int maximum)
{
    cg_game_battle_party_resources *party = context;

    return party->magic_target_random(party->magic_target_random_context, minimum, maximum);
}

static uint32_t battle_magic_target_random_u32(void *context)
{
    cg_game_battle_party_resources *party = context;

    return party->magic_target_random_u32(party->magic_target_random_u32_context);
}

static int battle_copy_magic(cg_game_battle_party_resources *party, const cg_battle_dispatch_context *source,
                                 const cg_game_pools *pools, const cg_battle_finish_context *finish,
                                 const cg_battle_action_context *action)
{
    cg_battle_magic_calculation_context default_calculation = {0};
    cg_battle_magic_start_context default_start = {0};
    cg_battle_magic_equipment_context default_equipment = {0};
    cg_battle_equipment_aftermath_context default_aftermath = {0};
    cg_battle_equipment_break_context default_broken = {0};
    cg_battle_equipment_removal_context default_removal = {0};
    cg_battle_equipment_flag_context default_types = {0};
    const cg_battle_magic_calculation_context *calculation;
    const cg_battle_magic_start_context *start;
    const cg_battle_magic_equipment_context *equipment;
    const cg_battle_equipment_aftermath_context *aftermath;
    const cg_battle_equipment_break_context *broken;
    const cg_battle_equipment_removal_context *removal;
    const cg_battle_equipment_flag_context *types;
    cg_battle_enemy_store *enemies;

    if (source->magic == NULL) return 1;
    calculation = source->magic->calculation == NULL ? &default_calculation : source->magic->calculation;
    if (calculation->start != NULL) start = calculation->start;
    else {
        if (action == NULL) return 0;
        default_start.battle = action->battle;
        default_start.skills = action->skills;
        default_start.targets = action->targets;
        default_start.output = action->output;
        start = &default_start;
    }
    if (start->battle != source->battle || start->skills == NULL || start->skills->actors != source->actors ||
        start->targets == NULL || start->targets->roster != &source->battle->roster ||
        start->targets->characters != source->characters || start->targets->actors != source->actors ||
        start->output != source->output) return 0;
    enemies = calculation->enemies;
    if (enemies == NULL) enemies = party->finish_actor.enemies;
    default_aftermath.enemies = enemies;
    default_broken.appearance_output = start->output;
    default_removal.skills = start->skills;
    default_types.characters = pools->characters;
    equipment = source->magic->equipment == NULL ? &default_equipment : source->magic->equipment;
    aftermath = equipment->aftermath == NULL ? &default_aftermath : equipment->aftermath;
    broken = aftermath->broken == NULL ? &default_broken : aftermath->broken;
    removal = broken->removal == NULL ? &default_removal : broken->removal;
    types = equipment->flags == NULL ? &default_types : equipment->flags;
    if ((aftermath->floors != NULL && equipment->floors != NULL && aftermath->floors != equipment->floors) ||
        (aftermath->enemies != NULL && aftermath->enemies != enemies) ||
        (removal->skills != NULL && removal->skills != start->skills) ||
        (broken->appearance_output != NULL && broken->appearance_output != start->output) ||
        (equipment->hints != NULL && (equipment->hints->characters != start->skills->actors->characters ||
            equipment->hints->output != start->output)) ||
        (equipment->protection != NULL && (equipment->protection->characters != start->skills->actors->characters ||
            equipment->protection->output != start->output)) ||
        (types->characters != NULL && types->characters != start->skills->actors->characters)) return 0;
    party->magic = *source->magic;
    if (party->magic.gates != NULL) party->magic_gates = *party->magic.gates;
    party->magic.gates = &party->magic_gates;
    party->magic_equipment = *equipment;
    if (equipment->protection != NULL) party->magic_protection = *equipment->protection;
    else {
        party->magic_protection_default = 1;
        party->magic_protection.characters = pools->characters;
        party->magic_protection.output = start->output;
    }
    if (party->magic_protection.items == NULL) party->magic_protection.items = pools->items;
    if (party->magic_protection.enemies == NULL) party->magic_protection.enemies = enemies;
    if (party->magic_protection.items != pools->items || party->magic_protection.enemies != enemies) return 0;
    if (party->magic_protection.consumption != NULL)
        party->magic_protection_consumption = *party->magic_protection.consumption;
    party->magic_protection.consumption = &party->magic_protection_consumption;
    party->magic_equipment.protection = &party->magic_protection;
    if (equipment->hints != NULL) party->magic_wear_hints = *equipment->hints;
    else {
        party->magic_wear_hints.characters = pools->characters;
        party->magic_wear_hints.output = start->output;
    }
    party->magic_equipment.hints = &party->magic_wear_hints;
    party->magic_types = *types;
    if (party->magic_types.characters == NULL) party->magic_types.characters = pools->characters;
    if (party->magic_types.items == NULL) party->magic_types.items = pools->items;
    if (party->magic_types.enemies == NULL) party->magic_types.enemies = enemies;
    if (party->magic_types.items != pools->items || party->magic_types.enemies != enemies) return 0;
    party->magic_equipment.flags = &party->magic_types;
    party->magic_aftermath = *aftermath;
    if (party->magic_aftermath.enemies == NULL) party->magic_aftermath.enemies = enemies;
    if (equipment->floors != NULL) party->magic_floors = *equipment->floors;
    else if (aftermath->floors != NULL) party->magic_floors = *aftermath->floors;
    if (party->magic_floors.mode != 0 && party->magic_floors.count != 0 && party->magic_floors.floors == NULL) return 0;
    party->magic_equipment.floors = &party->magic_floors;
    party->magic_aftermath.floors = &party->magic_floors;
    party->magic_broken = *broken;
    if (party->magic_broken.appearance_output == NULL) party->magic_broken.appearance_output = start->output;
    if (party->magic_broken.types == NULL || party->magic_broken.types == equipment->flags)
        party->magic_broken.types = &party->magic_types;
    else {
        party->magic_break_types = *party->magic_broken.types;
        if (party->magic_break_types.items == NULL) party->magic_break_types.items = pools->items;
        if (party->magic_break_types.enemies == NULL) party->magic_break_types.enemies = enemies;
        if (party->magic_break_types.characters != pools->characters || party->magic_break_types.items != pools->items ||
            party->magic_break_types.enemies != enemies) return 0;
        party->magic_broken.types = &party->magic_break_types;
    }
    if (party->magic_broken.output == NULL) party->magic_broken.output = start->output;
    if (party->magic_broken.snapshot != NULL) party->magic_break_snapshot = *party->magic_broken.snapshot;
    else {
        party->magic_break_snapshot_default = 1;
        party->magic_break_snapshot.roster = &start->battle->roster;
        party->magic_break_snapshot.characters = source->characters;
        party->magic_break_snapshot.output = party->magic_broken.output;
        party->magic_break_snapshot.enemies = enemies;
    }
    if (party->magic_break_snapshot.enemies == NULL) party->magic_break_snapshot.enemies = enemies;
    if (party->magic_break_snapshot.roster != &start->battle->roster ||
        party->magic_break_snapshot.characters != source->characters ||
        party->magic_break_snapshot.output != party->magic_broken.output ||
        party->magic_break_snapshot.enemies != enemies) return 0;
    party->magic_broken.snapshot = &party->magic_break_snapshot;
    party->magic_removal = *removal;
    if (party->magic_removal.skills == NULL) party->magic_removal.skills = start->skills;
    if (party->magic_removal.items == NULL) party->magic_removal.items = pools->items;
    if (party->magic_removal.enemies == NULL) party->magic_removal.enemies = enemies;
    if (party->magic_removal.items != pools->items || party->magic_removal.enemies != enemies) return 0;
    party->magic_broken.removal = &party->magic_removal;
    party->magic_aftermath.broken = &party->magic_broken;
    {
        const cg_battle_equipment_threshold_context *supplied[2] = {aftermath->half, aftermath->low};
        cg_battle_equipment_threshold_context *owned[2] = {&party->magic_half, &party->magic_low};
        size_t i;

        for (i = 0; i < 2; ++i) {
            if (supplied[i] != NULL) *owned[i] = *supplied[i];
            else {
                owned[i]->characters = pools->characters;
                owned[i]->output = party->magic_broken.output;
            }
            if (owned[i]->types == NULL || owned[i]->types == equipment->flags) owned[i]->types = &party->magic_types;
            else if (broken->types != NULL && owned[i]->types == broken->types)
                owned[i]->types = party->magic_broken.types;
            if (owned[i]->characters != pools->characters || owned[i]->output != party->magic_broken.output ||
                owned[i]->types->characters != pools->characters) return 0;
        }
        party->magic_aftermath.half = &party->magic_half;
        party->magic_aftermath.low = &party->magic_low;
    }
    party->magic_equipment.aftermath = &party->magic_aftermath;
    if (equipment->wear != NULL) party->magic_wear = *equipment->wear;
    else if (!cg_battle_equipment_wear_defaults(&party->magic_wear)) return 0;
    if (party->magic_wear.random == NULL) {
        if (party->magic_wear.context != NULL || pools->item_factory.random == NULL) return 0;
        party->magic_wear.random = pools->item_factory.random;
        party->magic_wear.context = pools->item_factory.random_context;
    }
    party->magic_equipment.wear = &party->magic_wear;
    party->magic.equipment = &party->magic_equipment;
    party->magic_calculation = *calculation;
    party->magic_calculation.enemies = enemies;
    if (party->magic_calculation.calculation == NULL) {
        cg_game_resources *resources = party->battle->resources;

        if (!cg_primary_config_magic(resources->primary, &party->magic_damage,
                &party->magic_calculation.maximum_level) || pools->item_factory.random == NULL) return 0;
        party->magic_damage.damage.random = pools->item_factory.random;
        party->magic_damage.damage.random_context = pools->item_factory.random_context;
        party->magic_damage.damage.treatments = &resources->data->battle_treatments;
        party->magic_damage.treatments = resources->data->battle_treatments.entries;
        party->magic_damage.treatment_count = resources->data->battle_treatments.count;
        party->magic_calculation.calculation = &party->magic_damage;
    }
    party->magic_start = *start;
    party->magic_targets = *start->targets;
    if (party->magic_targets.random == NULL && party->magic_targets.random_u32 == NULL &&
        party->magic_targets.random_context != NULL) return 0;
    party->magic_target_random = party->magic_targets.random;
    party->magic_target_random_context = party->magic_targets.random_context;
    party->magic_target_random_u32 = party->magic_targets.random_u32;
    party->magic_target_random_u32_context = party->magic_targets.random_context;
    if (party->magic_target_random == NULL) {
        party->magic_target_random = pools->item_factory.random;
        party->magic_target_random_context = pools->item_factory.random_context;
    }
    if (party->magic_target_random_u32 == NULL) {
        cg_game_resources *resources = party->battle->resources;
        const cg_login_inventory_action_context *actions = resources->network.inventory_actions;

        if (actions != NULL && actions->selection != NULL && actions->selection->random != NULL) {
            party->magic_target_random_u32 = actions->selection->random;
            party->magic_target_random_u32_context = actions->selection->random_context;
        } else {
            party->magic_target_random_u32 = resources->selection_random;
            party->magic_target_random_u32_context = resources->selection_random_context;
        }
    }
    if (party->magic_target_random == NULL || party->magic_target_random_u32 == NULL) return 0;
    party->magic_targets.random = battle_magic_target_random;
    party->magic_targets.random_u32 = battle_magic_target_random_u32;
    party->magic_targets.random_context = party;
    if (party->magic_targets.techs == NULL) party->magic_targets.techs = start->skills->techs;
    party->magic_start.targets = &party->magic_targets;
    if (party->magic_start.fame == NULL) party->magic_start.fame = &pools->fame;
    party->magic_calculation.start = &party->magic_start;
    party->magic.calculation = &party->magic_calculation;
    if (source->magic->death != NULL) party->magic_resolution = *source->magic->death;
    if (party->magic_resolution.settlement != NULL) party->magic_settlement = *party->magic_resolution.settlement;
    if (party->magic_settlement.death == NULL) party->magic_settlement.death = &party->death;
    if (party->magic_settlement.enemies == NULL) party->magic_settlement.enemies = enemies;
    if (party->magic_settlement.death->battle != start->battle ||
        party->magic_settlement.death->characters != source->characters ||
        party->magic_settlement.death->skills != start->skills || party->magic_settlement.enemies != enemies) return 0;
    {
        cg_battle_loot_context *loot;

        if (finish->loot != NULL && (party->magic_settlement.loot == NULL || party->magic_settlement.loot == finish->loot))
            loot = &party->loot;
        else {
            loot = &party->magic_loot;
            if (party->magic_settlement.loot != NULL) *loot = *party->magic_settlement.loot;
            else {
                loot->battle = start->battle;
                loot->characters = source->characters;
                loot->items = pools->items;
                loot->maximum_items = finish->maximum_items;
                loot->pooled = finish->pooled;
            }
        }
        if (loot->battle != start->battle || loot->characters != source->characters || loot->items != pools->items ||
            loot->maximum_items != finish->maximum_items || loot->pooled != finish->pooled) return 0;
        if (loot->random == NULL) {
            if (loot->context != NULL || pools->item_factory.random == NULL) return 0;
            loot->random = pools->item_factory.random;
            loot->context = pools->item_factory.random_context;
        }
        party->magic_settlement.loot = loot;
    }
    party->magic_death = *party->magic_settlement.death;
    if (party->magic_death.fame == NULL) party->magic_death.fame = &pools->fame;
    {
        if (party->magic_death.injury != NULL) party->magic_injury = *party->magic_death.injury;
        else {
            party->magic_injury.battle = start->battle;
            party->magic_injury.characters = source->characters;
            party->magic_injury.output = start->output;
        }
        if (party->magic_injury.battle != start->battle || party->magic_injury.characters != source->characters ||
            party->magic_injury.output != start->output) return 0;
        if (party->magic_injury.random == NULL) {
            if (party->magic_injury.random_context != NULL || pools->item_factory.random == NULL) return 0;
            party->magic_injury.random = pools->item_factory.random;
            party->magic_injury.random_context = pools->item_factory.random_context;
        }
        if (party->magic_injury.other_read == NULL && party->magic_injury.other_write == NULL &&
            party->magic_injury.context == NULL && party->magic_calculation.enemies == &pools->battle_enemies &&
            !cg_battle_enemy_bind_injury(party->magic_calculation.enemies, &party->magic_injury)) return 0;
        party->magic_death.injury = &party->magic_injury;
    }
    if (party->magic_resolution.exit != NULL) {
        party->magic_exit = *party->magic_resolution.exit;
        if (party->magic_exit.death == party->magic_settlement.death ||
            (party->magic_settlement.death == &party->death && party->magic_exit.death == finish->actors->death))
            party->magic_exit.death = &party->magic_death;
    } else {
        party->magic_exit = party->exit;
        party->magic_exit.death = &party->magic_death;
    }
    party->magic_resolution.exit = &party->magic_exit;
    party->magic_settlement.death = &party->magic_death;
    party->magic_resolution.settlement = &party->magic_settlement;
    party->magic.death = &party->magic_resolution;
    if (source->magic->notifications != NULL) party->magic_notifications = *source->magic->notifications;
    party->magic.notifications = &party->magic_notifications;
    if (party->magic_resolution.notifications != NULL)
        party->magic_normal_notifications = *party->magic_resolution.notifications;
    party->magic_resolution.notifications = &party->magic_normal_notifications;
    {
        if (party->magic_resolution.fly != NULL) party->magic_fly = *party->magic_resolution.fly;
        if (party->magic_fly.party != NULL) {
            party->magic_fly_party = *party->magic_fly.party;
            party->magic_fly.party = &party->magic_fly_party;
        }
        if (party->magic_fly.random == NULL) {
            if (party->magic_fly.random_context != NULL || pools->item_factory.random == NULL) return 0;
            party->magic_fly.random = pools->item_factory.random;
            party->magic_fly.random_context = pools->item_factory.random_context;
        }
        party->magic_resolution.fly = &party->magic_fly;
    }
    if (party->magic_resolution.messages != NULL) {
        party->magic_messages = *party->magic_resolution.messages;
    } else party->magic_messages_default = 1;
    party->magic_resolution.messages = &party->magic_messages;
    party->dispatch.magic = &party->magic;
    if (party->dispatch.magic_result == NULL) party->dispatch.magic_result = &party->magic_result;
    if (party->dispatch.magic_attack_result == NULL) party->dispatch.magic_attack_result = &party->magic_attack_result;
    if (source->magic_attack_formula != NULL) {
        if (source->magic_attack_formula->battle != start->battle ||
            source->magic_attack_formula->skills != start->skills ||
            source->magic_attack_formula->calculation != calculation->calculation) return 0;
        party->magic_attack_formula = *source->magic_attack_formula;
    } else {
        party->magic_attack_formula.battle = start->battle;
        party->magic_attack_formula.skills = start->skills;
        party->magic_attack_formula.scale = 1.0f;
    }
    party->magic_attack_formula.calculation = party->magic_calculation.calculation;
    if (party->magic_attack_formula.rates == NULL || party->magic_attack_formula.relation == NULL) {
        cg_game_resources *resources = party->battle->resources;

        if (!cg_primary_config_magic_attack(resources->primary, &party->magic_attack_rates,
                &party->magic_relation)) return 0;
        party->magic_relation.random = pools->item_factory.random;
        party->magic_relation.random_context = pools->item_factory.random_context;
        party->magic_relation.treatments = &resources->data->battle_treatments;
        if (party->magic_attack_formula.rates == NULL) party->magic_attack_formula.rates = &party->magic_attack_rates;
        if (party->magic_attack_formula.relation == NULL) party->magic_attack_formula.relation = &party->magic_relation;
    }
    if (party->magic_attack_formula.rss == NULL) party->magic_attack_formula.rss = party->battle->resources->data->rss;
    if (party->magic_attack_formula.rss != NULL && party->magic_attack_formula.rss->count != 0 &&
        party->magic_attack_formula.rss->entries == NULL) return 0;
    party->dispatch.magic_attack_formula = &party->magic_attack_formula;
    return 1;
}

static int battle_copy_physical(cg_game_battle_party_resources *party, const cg_battle_dispatch_context *source)
{
    const cg_battle_dispatch_physical_context *physical = source->physical;
    const cg_battle_physical_resolution_context *resolution = NULL;

    if (physical == NULL) return 1;
    if (physical->preparation == NULL || physical->preparation->calculation == NULL ||
        physical->groups == NULL || physical->groups->header == NULL || physical->tail == NULL ||
        physical->groups->header != physical->tail->header || physical->groups->started != physical->tail->started ||
        physical->groups->header->output != source->output) return 0;
    party->physical = *physical;
    party->physical_preparation = *physical->preparation;
    party->physical_groups = *physical->groups;
    party->physical_header = *physical->groups->header;
    party->physical_tail = *physical->tail;
    party->physical.preparation = &party->physical_preparation;
    party->physical.groups = &party->physical_groups;
    party->physical.tail = &party->physical_tail;
    if (party->physical_groups.retry != NULL) {
        party->physical_retry = *party->physical_groups.retry;
        if (party->physical_retry.fame == NULL) party->physical_retry.fame = &party->battle->resources->pools->fame;
        if (party->physical_retry.attack != NULL) {
            party->physical_attack = *party->physical_retry.attack;
            resolution = party->physical_attack.resolution;
            if (resolution != NULL) {
                party->physical_resolution = *resolution;
                if (resolution->hit != NULL) {
                    party->physical_hit = *resolution->hit;
                    party->physical_resolution.hit = &party->physical_hit;
                }
                party->physical_attack.resolution = &party->physical_resolution;
            }
            if (party->physical_attack.finish != NULL) {
                party->physical_finish = *party->physical_attack.finish;
                party->physical_attack.finish = &party->physical_finish;
            }
            party->physical_retry.attack = &party->physical_attack;
        }
        party->physical_groups.retry = &party->physical_retry;
    }
    party->physical_groups.header = &party->physical_header;
    party->physical_tail.header = &party->physical_header;
    if (party->physical_tail.counter != NULL) {
        party->physical_counter = *party->physical_tail.counter;
        party->physical_tail.counter = &party->physical_counter;
    }
    if (party->physical_tail.secondary != NULL) {
        party->physical_secondary = *party->physical_tail.secondary;
        if (resolution != NULL && party->physical_secondary.resolution == resolution)
            party->physical_secondary.resolution = &party->physical_resolution;
        else if (party->physical_secondary.resolution != NULL) {
            party->physical_secondary_resolution = *party->physical_secondary.resolution;
            if (party->physical_secondary_resolution.hit != NULL) {
                if (resolution != NULL && party->physical_secondary_resolution.hit == resolution->hit)
                    party->physical_secondary_resolution.hit = &party->physical_hit;
                else {
                    party->physical_secondary_hit = *party->physical_secondary_resolution.hit;
                    party->physical_secondary_resolution.hit = &party->physical_secondary_hit;
                }
            }
            party->physical_secondary.resolution = &party->physical_secondary_resolution;
        }
        party->physical_tail.secondary = &party->physical_secondary;
    }
    party->dispatch.physical = &party->physical;
    return 1;
}

static int battle_copy_heal(cg_game_battle_party_resources *party, const cg_battle_dispatch_context *source,
                                cg_game_pools *pools, const cg_battle_action_context *action)
{
    if (source->heal == NULL) return 1;
    party->heal = *source->heal;
    if (party->heal.battle == NULL) party->heal.battle = source->battle;
    if (party->heal.skills == NULL && action != NULL) party->heal.skills = action->skills;
    if (party->heal.targets == NULL && action != NULL) party->heal.targets = action->targets;
    if (party->heal.output == NULL) party->heal.output = source->output;
    if (party->heal.battle != source->battle || party->heal.skills == NULL ||
        party->heal.skills->actors != source->actors || party->heal.targets == NULL ||
        party->heal.targets->roster != &source->battle->roster ||
        party->heal.targets->characters != source->characters ||
        party->heal.targets->actors != source->actors || party->heal.output != source->output) return 0;
    {
        const cg_battle_target_context *shared = source->support == NULL ? NULL : source->support->targets;

        if (source->support != NULL && shared == NULL && action != NULL) shared = action->targets;
        if (shared != NULL && party->heal.targets == shared) party->heal.targets = &party->support.targets;
        else {
            party->heal_targets = *party->heal.targets;
            if (party->heal_targets.techs == NULL) party->heal_targets.techs = party->heal.skills->techs;
            if (party->heal_targets.random == NULL && party->heal_targets.random_u32 == NULL &&
                party->heal_targets.random_context == NULL) {
                party->heal_targets.random = pools->item_factory.random;
                party->heal_targets.random_context = pools->item_factory.random_context;
            }
            party->heal.targets = &party->heal_targets;
        }
    }
    if (party->heal.fame == NULL) party->heal.fame = &pools->fame;
    if (party->heal.access != NULL) party->heal_access = *party->heal.access;
    if (party->heal_access.characters == NULL) party->heal_access.characters = pools->characters;
    if (party->heal_access.read == NULL && party->heal_access.write == NULL && party->heal_access.context == NULL) {
        if (source->actors != &pools->battle_actors) return 0;
        party->heal_access.characters = pools->characters;
        party->heal_access.read = cg_battle_enemy_status_read;
        party->heal_access.write = cg_battle_enemy_status_write;
        party->heal_access.context = &pools->battle_enemies;
    }
    if (party->heal_access.characters != pools->characters) return 0;
    party->heal.access = &party->heal_access;
    if (party->heal.calculation.treatments == NULL) {
        const cg_game_data *data = party->battle->resources->data;

        if (party->heal.calculation.treatment_count != 0) return 0;
        party->heal.calculation.treatments = data->battle_treatments.entries;
        party->heal.calculation.treatment_count = data->battle_treatments.count;
    }
    if (party->heal.calculation.random == NULL) {
        if (party->heal.calculation.context != NULL || pools->item_factory.random == NULL) return 0;
        party->heal.calculation.random = pools->item_factory.random;
        party->heal.calculation.context = pools->item_factory.random_context;
    }
    party->dispatch.heal = &party->heal;
    return 1;
}

static int battle_copy_support_barrier(const cg_battle_support_context *command,
                                          const cg_battle_barrier_context *source, cg_battle_barrier_context *out)
{
    if (command == NULL || command->battle == NULL || command->targets == NULL || command->skills == NULL) return 0;
    if (source != NULL) *out = *source;
    else {
        out->sides = command->battle->barriers;
        out->characters = command->targets->characters;
        out->actors = command->skills->actors;
        out->techs = command->skills->techs;
    }
    return out->sides == command->battle->barriers && out->characters == command->targets->characters &&
        out->actors == command->skills->actors && out->techs == command->skills->techs;
}

static int battle_copy_status_application(cg_battle_status_skill_context *status,
                                             cg_battle_status_application_context *application,
                                             const cg_game_battle_party_resources *party)
{
    const cg_game_resources *resources = party->battle->resources;
    const cg_primary_config *primary = resources->primary;

    if (status->command == NULL) return 0;
    if (status->enemies == NULL) status->enemies = party->finish_actor.enemies;
    if (status->tactics == NULL && resources->data->enemies != NULL)
        status->tactics = resources->data->enemies->ai;
    if (status->tactics != NULL && status->tactics->count != 0 && status->tactics->entries == NULL) return 0;
    if (status->application != NULL) *application = *status->application;
    else {
        if (primary == NULL) return 0;
        memset(application, 0, sizeof(*application));
        application->resistance_flags = (uint32_t)cg_primary_config_integer(primary, "statusresistancemode", 0);
    }
    if (application->skills == NULL) application->skills = status->command->skills;
    if (application->skills != status->command->skills) return 0;
    status->application = application;
    return 1;
}

static int battle_copy_aid_injury(cg_battle_aid_context *aid, cg_battle_injury_context *injury,
                                    cg_battle_enemy_store *enemies)
{
    const cg_battle_support_context *command = aid->command;

    if (command == NULL || command->skills == NULL || command->targets == NULL ||
        command->targets->characters == NULL) return 0;
    if (aid->injury != NULL) *injury = *aid->injury;
    else memset(injury, 0, sizeof(*injury));
    if (injury->characters == NULL) injury->characters = command->targets->characters;
    if (injury->random == NULL) {
        if (injury->random_context != NULL) return 0;
        injury->random = command->skills->random;
        injury->random_context = command->skills->random_context;
    }
    if (injury->characters != command->targets->characters || injury->random != command->skills->random ||
        injury->random_context != command->skills->random_context) return 0;
    if (injury->other_read == NULL && injury->other_write == NULL && injury->context == NULL &&
        injury->characters->other == cg_battle_enemy_character_read && injury->characters->context == enemies &&
        !cg_battle_enemy_bind_injury(enemies, injury)) return 0;
    aid->injury = injury;
    return 1;
}

static int battle_support_target_random(void *context, int minimum, int maximum)
{
    cg_game_battle_support_resources *support = context;

    return support->target_random(support->target_random_context, minimum, maximum);
}

static uint32_t battle_support_target_random_u32(void *context)
{
    cg_game_battle_support_resources *support = context;

    return support->target_random_u32(support->target_random_u32_context);
}

static int battle_copy_support_targets(cg_game_battle_party_resources *party, const cg_game_pools *pools)
{
    cg_game_battle_support_resources *support = &party->support;
    cg_game_resources *resources = party->battle->resources;
    const cg_login_inventory_action_context *actions = resources->network.inventory_actions;

    support->targets = *support->command.targets;
    if (support->targets.random == NULL && support->targets.random_u32 == NULL &&
        support->targets.random_context != NULL) return 0;
    support->target_random = support->targets.random;
    support->target_random_context = support->targets.random_context;
    support->target_random_u32 = support->targets.random_u32;
    support->target_random_u32_context = support->targets.random_context;
    if (support->target_random == NULL) {
        support->target_random = pools->item_factory.random;
        support->target_random_context = pools->item_factory.random_context;
    }
    if (support->target_random_u32 == NULL) {
        if (actions != NULL && actions->selection != NULL && actions->selection->random != NULL) {
            support->target_random_u32 = actions->selection->random;
            support->target_random_u32_context = actions->selection->random_context;
        } else {
            support->target_random_u32 = resources->selection_random;
            support->target_random_u32_context = resources->selection_random_context;
        }
    }
    if (support->target_random == NULL) return 0;
    support->targets.random = battle_support_target_random;
    if (support->target_random_u32 != NULL) support->targets.random_u32 = battle_support_target_random_u32;
    support->targets.random_context = support;
    if (support->targets.techs == NULL) support->targets.techs = support->command.skills->techs;
    support->command.targets = &support->targets;
    return 1;
}

static int battle_copy_support(cg_game_battle_party_resources *party, const cg_battle_dispatch_context *source,
                                   const cg_game_pools *pools, const cg_battle_finish_context *finish,
                                   const cg_battle_action_context *action)
{
    cg_game_battle_support_resources *support = &party->support;

    if (source->support == NULL) return 1;
    support->command = *source->support;
    if (support->command.battle == NULL) support->command.battle = source->battle;
    if (support->command.skills == NULL && action != NULL) support->command.skills = action->skills;
    if (support->command.targets == NULL && action != NULL) support->command.targets = action->targets;
    if (support->command.output == NULL) support->command.output = source->output;
    if (support->command.battle != source->battle || support->command.skills == NULL ||
        support->command.skills->actors != source->actors || support->command.targets == NULL ||
        support->command.targets->roster != &source->battle->roster ||
        support->command.targets->characters != source->characters ||
        support->command.targets->actors != source->actors || support->command.output != source->output) return 0;
    if (!battle_copy_support_targets(party, pools)) return 0;
    if (support->command.fame == NULL) support->command.fame = &pools->fame;
    party->dispatch.support = &support->command;
    if (source->substitute != NULL) {
        support->substitute = *source->substitute;
        if (support->substitute.command == NULL || support->substitute.command == source->support) support->substitute.command = &support->command;
        party->dispatch.substitute = &support->substitute;
    }
    if (source->erosion != NULL) {
        support->erosion = *source->erosion;
        if (support->erosion.command == NULL || support->erosion.command == source->support) support->erosion.command = &support->command;
        party->dispatch.erosion = &support->erosion;
    }
    if (source->banish != NULL) {
        support->banish = *source->banish;
        if (support->banish.command == NULL || support->banish.command == source->support) support->banish.command = &support->command;
        if (support->banish.exit == NULL || support->banish.exit == party->base_exit)
            support->banish.exit = &party->exit;
        if (support->banish.enemies == NULL) support->banish.enemies = party->finish_actor.enemies;
        party->dispatch.banish = &support->banish;
    }
    if (source->status_skill != NULL) {
        support->status_skill = *source->status_skill;
        if (support->status_skill.command == NULL || support->status_skill.command == source->support) support->status_skill.command = &support->command;
        if (!battle_copy_support_barrier(support->status_skill.command, support->status_skill.barrier,
            &support->status_barrier)) return 0;
        support->status_skill.barrier = &support->status_barrier;
        if (!battle_copy_status_application(&support->status_skill, &support->status_application,
            party)) return 0;
        party->dispatch.status_skill = &support->status_skill;
    }
    if (source->cure != NULL) {
        support->cure = *source->cure;
        if (support->cure.command == NULL || support->cure.command == source->support) support->cure.command = &support->command;
        if (!battle_copy_support_barrier(support->cure.command, support->cure.barrier, &support->cure_barrier)) return 0;
        support->cure.barrier = &support->cure_barrier;
        party->dispatch.cure = &support->cure;
    }
    if (source->forced_death != NULL) {
        support->forced_death = *source->forced_death;
        if (support->forced_death.command == NULL || support->forced_death.command == source->support) support->forced_death.command = &support->command;
        party->dispatch.forced_death = &support->forced_death;
    }
    if (source->sacrifice != NULL) {
        support->sacrifice = *source->sacrifice;
        if (support->sacrifice.command == NULL || support->sacrifice.command == source->support) support->sacrifice.command = &support->command;
        party->dispatch.sacrifice = &support->sacrifice;
    }
    if (source->sabotage != NULL) {
        support->sabotage = *source->sabotage;
        if (support->sabotage.command == NULL || support->sabotage.command == source->support) support->sabotage.command = &support->command;
        party->dispatch.sabotage = &support->sabotage;
    }
    if (source->summon != NULL) {
        support->summon = *source->summon;
        if (support->summon.command == NULL || support->summon.command == source->support) support->summon.command = &support->command;
        if (support->summon.enemies == NULL) support->summon.enemies = party->finish_actor.enemies;
        if (support->summon.definitions == NULL && party->battle->resources->data->enemies != NULL)
            support->summon.definitions = party->battle->resources->data->enemies->enemies;
        if (support->summon.entry == NULL || support->summon.entry == party->base.entry)
            support->summon.entry = &party->entry;
        if (support->summon.command->targets == NULL || support->summon.command->skills == NULL ||
            support->summon.entry->battle != support->summon.command->battle ||
            support->summon.entry->characters != support->summon.command->targets->characters ||
            support->summon.entry->actors != support->summon.command->skills->actors ||
            (support->summon.definitions != NULL && support->summon.definitions->count != 0 &&
                support->summon.definitions->entries == NULL)) return 0;
        {
            if (support->summon.finish != NULL) support->summon_finish = *support->summon.finish;
            else {
                memset(&support->summon_finish, 0, sizeof(support->summon_finish));
                support->summon_finish.maximum_items = finish->maximum_items;
            }
            if (support->summon_finish.output == NULL) support->summon_finish.output = support->summon.command->output;
            if (support->summon_finish.items == NULL) support->summon_finish.items = pools->items;
            if (support->summon_finish.output != support->summon.command->output ||
                support->summon_finish.items != pools->items ||
                support->summon_finish.maximum_items < 8 || support->summon_finish.maximum_items > 28) return 0;
            support->summon.finish = &support->summon_finish;
        }
        if ((support->summon.generate == NULL && support->summon.context == NULL) ||
            support->summon.generate == cg_battle_enemy_summon_generate) {
            const cg_battle_enemy_generation_access *generation = support->summon.generate == NULL ?
                party->enemies.generation : support->summon.context;

            if (generation == NULL || generation->generation == NULL || generation->generation->source == NULL) return 0;
            support->summon_generation = *generation;
            support->summon_generation_configuration = *support->summon_generation.generation;
            support->summon_generation_source = *support->summon_generation_configuration.source;
            support->summon_generation_configuration.source = &support->summon_generation_source;
            support->summon_generation.generation = &support->summon_generation_configuration;
            support->summon.context = NULL;
            if (!cg_battle_support_bind_summon_generation(&support->summon, &support->summon_generation)) return 0;
        }
        party->dispatch.summon = &support->summon;
    }
    if (source->revive != NULL) {
        support->revive = *source->revive;
        if (support->revive.enemies == NULL) support->revive.enemies = party->finish_actor.enemies;
        if (support->revive.command == NULL || support->revive.command == source->support) support->revive.command = &support->command;
        party->dispatch.revive = &support->revive;
    }
    if (source->sacrifice_damage != NULL) {
        support->sacrifice_damage = *source->sacrifice_damage;
        if (source->sacrifice != NULL && support->sacrifice_damage.sacrifice == source->sacrifice)
            support->sacrifice_damage.sacrifice = &support->sacrifice;
        party->dispatch.sacrifice_damage = &support->sacrifice_damage;
    }
    if (source->direct_damage != NULL) {
        support->direct_damage = *source->direct_damage;
        if (source->sacrifice != NULL && support->direct_damage.sacrifice == source->sacrifice)
            support->direct_damage.sacrifice = &support->sacrifice;
        party->dispatch.direct_damage = &support->direct_damage;
    }
    if (source->random_effect != NULL) {
        support->random_effect = *source->random_effect;
        if (support->random_effect.command == NULL || support->random_effect.command == source->support) support->random_effect.command = &support->command;
        if (support->random_effect.exit == NULL || support->random_effect.exit == party->base_exit)
            support->random_effect.exit = &party->exit;
        party->dispatch.random_effect = &support->random_effect;
    }
    if (source->reverse != NULL) {
        support->reverse = *source->reverse;
        if (support->reverse.command == NULL || support->reverse.command == source->support) support->reverse.command = &support->command;
        party->dispatch.reverse = &support->reverse;
    }
    if (source->instant != NULL) {
        support->instant = *source->instant;
        if (support->instant.command == NULL || support->instant.command == source->support) support->instant.command = &support->command;
        party->dispatch.instant = &support->instant;
    }
    if (source->aid != NULL) {
        support->aid = *source->aid;
        if (support->aid.enemies == NULL) support->aid.enemies = party->finish_actor.enemies;
        if (support->aid.command == NULL || support->aid.command == source->support) support->aid.command = &support->command;
        party->dispatch.aid = &support->aid;
    }
    if (source->surgery != NULL) {
        support->surgery = *source->surgery;
        if (support->surgery.command == NULL || support->surgery.command == source->support) support->surgery.command = &support->command;
        if (!battle_copy_aid_injury(&support->surgery, &support->surgery_injury,
            party->finish_actor.enemies)) return 0;
        party->dispatch.surgery = &support->surgery;
    }
    if (source->random_effect != NULL) {
        if (source->status_skill != NULL && support->random_effect.status == source->status_skill)
            support->random_effect.status = &support->status_skill;
        else if (support->random_effect.status != NULL) {
            support->random_status = *support->random_effect.status;
            if (support->random_status.command == NULL || support->random_status.command == source->support) support->random_status.command = &support->command;
            if (!battle_copy_support_barrier(support->random_status.command, support->random_status.barrier,
                &support->random_status_barrier)) return 0;
            support->random_status.barrier = &support->random_status_barrier;
            if (source->status_skill != NULL && source->status_skill->application != NULL &&
                support->random_status.application == source->status_skill->application) {
                if (!battle_copy_status_application(&support->random_status, &support->random_application, party) ||
                    support->random_status.command->skills != support->status_application.skills) return 0;
                support->random_status.application = &support->status_application;
            } else if (!battle_copy_status_application(&support->random_status, &support->random_application,
                party)) return 0;
            support->random_effect.status = &support->random_status;
        }
        if (source->sacrifice != NULL && support->random_effect.death == source->sacrifice)
            support->random_effect.death = &support->sacrifice;
        else if (support->random_effect.death != NULL) {
            support->random_death = *support->random_effect.death;
            if (support->random_death.command == NULL || support->random_death.command == source->support) support->random_death.command = &support->command;
            support->random_effect.death = &support->random_death;
        }
        if (source->revive != NULL && support->random_effect.revive == source->revive)
            support->random_effect.revive = &support->revive;
        else if (support->random_effect.revive != NULL) {
            support->random_revive = *support->random_effect.revive;
            if (support->random_revive.enemies == NULL) support->random_revive.enemies = party->finish_actor.enemies;
            if (support->random_revive.command == NULL || support->random_revive.command == source->support) support->random_revive.command = &support->command;
            support->random_effect.revive = &support->random_revive;
        }
        if (support->random_effect.sacrifice != NULL) {
            support->random_sacrifice = *support->random_effect.sacrifice;
            if (source->sacrifice_damage != NULL && support->random_sacrifice.damage == source->sacrifice_damage)
                support->random_sacrifice.damage = &support->sacrifice_damage;
            else if (source->direct_damage != NULL && support->random_sacrifice.damage == source->direct_damage)
                support->random_sacrifice.damage = &support->direct_damage;
            else if (support->random_sacrifice.damage != NULL) {
                support->random_damage = *support->random_sacrifice.damage;
                if (source->sacrifice != NULL && support->random_damage.sacrifice == source->sacrifice)
                    support->random_damage.sacrifice = &support->sacrifice;
                else if (source->random_effect->death != NULL &&
                    support->random_damage.sacrifice == source->random_effect->death)
                    support->random_damage.sacrifice = support->random_effect.death;
                else if (support->random_damage.sacrifice != NULL) {
                    support->random_damage_death = *support->random_damage.sacrifice;
                    if (support->random_damage_death.command == NULL || support->random_damage_death.command == source->support)
                        support->random_damage_death.command = &support->command;
                    support->random_damage.sacrifice = &support->random_damage_death;
                }
                support->random_sacrifice.damage = &support->random_damage;
            }
            support->random_effect.sacrifice = &support->random_sacrifice;
        }
    }
    return 1;
}

static void free_battle(cg_game_battle_resources *battle)
{
    if (battle == NULL) return;
    free(battle->executions);
    free(battle->turns);
    free(battle->finalizations);
    free(battle->finishes);
    free(battle->initializations);
    free(battle->positions);
    free(battle->cycles);
    free(battle->levels);
    free(battle->waves);
    free(battle->encounters);
    free(battle->parties);
    free(battle->inputs);
    free(battle->commands);
    free(battle);
}

static void free_generation(cg_game_generation_resources *generation)
{
    if (generation == NULL) return;
    for (unsigned i = 0; i < 2; ++i) cg_dungeon_workspace_free(generation->workspaces[i]);
    free(generation);
}

void cg_game_resources_free(cg_game_resources *resources)
{
    if (resources == NULL) return;
    if (resources->network_initialized) cg_login_network_free(&resources->network);
    if (resources->queue_initialized) cg_login_queue_free(&resources->queue);
    for (size_t i = 0; i < resources->worker_count; ++i) {
        cg_database_close(resources->workers[i].database);
    }
    free(resources->workers);
    free(resources->server_name);
    free_generation(resources->generation);
    free(resources->sessions);
    free(resources->walk);
    free(resources->riding);
    free(resources->skills);
    free_battle(resources->battle);
    cg_game_pools_free(resources->pools);
    cg_game_data_free(resources->data);
    cg_setup_config_free(resources->setup);
    cg_primary_config_free(resources->primary);
    free(resources);
}

int cg_game_resources_create_loaded(const cg_game_resources_context *context,
                                       cg_primary_config *primary, cg_setup_config *setup,
                                       cg_localized_messages *messages, cg_game_resources **out)
{
    cg_game_resources *resources;
    cg_game_data_paths paths;
    cg_game_data_limits limits;
    cg_dungeon_runtime_table dungeons;
    cg_encounter_dungeon_lookup lookup;
    void *lookup_context;
    size_t connection_count;
    int32_t fdnum;

    if (out == NULL) return 0;
    *out = NULL;
    if (context == NULL || setup == NULL || primary == NULL ||
        context->random == NULL ||
        context->connection_count > INT_MAX || context->buffer_capacity == 0 ||
        context->queue_capacity == 0) return 0;
    resources = calloc(1, sizeof(*resources));
    if (resources == NULL) return 0;
    resources->primary = primary;
    resources->setup = setup;
    paths = context->paths;
    limits = context->limits;
    connection_count = context->connection_count;
    if (connection_count == 0) {
        if (!cg_setup_config_integer(resources->setup, "fdnum", &fdnum) || fdnum <= 0) goto fail;
        connection_count = (size_t)fdnum;
    }
    if (!cg_setup_config_apply_data(resources->setup, &paths, &limits) ||
        !cg_primary_config_apply_data(resources->primary, &paths, &limits) ||
        !cg_game_pools_prepare_dungeons(resources->setup, &resources->pools)) goto fail;
    dungeons.entries = resources->pools->dungeons;
    dungeons.count = resources->pools->dungeon_count;
    lookup = context->dungeon_lookup;
    lookup_context = context->dungeon_context;
    if (lookup == NULL) {
        lookup = cg_dungeon_runtime_contains;
        lookup_context = &dungeons;
    }
    if (cg_game_data_load_startup(&paths, &limits, lookup, lookup_context,
                                  messages, &resources->data) != CG_MAP_OK ||
        !cg_game_pools_initialize(resources->pools, resources->setup, resources->primary,
                                  resources->data, context->random, context->random_context)) goto fail;
    if (!cg_login_queue_init(&resources->queue, context->queue_capacity)) goto fail;
    resources->queue_initialized = 1;
    if (!cg_login_network_init(&resources->network, connection_count,
                                 context->buffer_capacity, &resources->queue)) goto fail;
    resources->network_initialized = 1;
    cg_login_network_load_gm_accounts(&resources->network);
    resources->network.tech_area_path = paths.maps.tech_areas;
    resources->network.stored_tech_area_path = paths.maps.stored_tech_areas;
    resources->network.tech_area_reserve = limits.tech_area_reserve;
    resources->network.tech_areas = resources->data->maps->tech_areas;
    resources->network.messages_path = paths.messages;
    resources->network.gm_messages = resources->data->messages;
    resources->network.bad_messages_path = paths.bad_messages;
    resources->network.bad_messages = &resources->data->bad_messages;
    resources->network.gm_game_data = resources->data;
    resources->network.suit_path = paths.suits;
    resources->network.head_cover_path = paths.head_covers;
    resources->network.experience_path = paths.experience;
    resources->network.enemy_experience_path = paths.enemy_experience;
    resources->network.party_experience_path = paths.party_experience;
    resources->network.enemy_ai_path = paths.enemies.ai;
    resources->network.enemy_ai = resources->data->enemies->ai;
    resources->network.rss_path = paths.rss;
    resources->network.rss = resources->data->rss;
    resources->network.gene_box_rate_path = paths.gene_box_rates;
    resources->network.gene_box_rates = &resources->data->gene_box_rates;
    resources->network.compression = resources->data->compression;
    resources->selection_random = context->selection_random;
    resources->selection_random_context = context->selection_random_context;
    *out = resources;
    return 1;

fail:
    resources->primary = NULL;
    resources->setup = NULL;
    if (messages != NULL && resources->data != NULL) resources->data->localized_messages = NULL;
    cg_game_resources_free(resources);
    return 0;
}

int cg_game_resources_create(const cg_game_resources_context *context, cg_game_resources **out)
{
    cg_primary_config *primary = NULL;
    cg_setup_config *setup = NULL;

    if (out == NULL) return 0;
    *out = NULL;
    if (context == NULL || context->primary_path == NULL || context->setup_path == NULL) return 0;
    if (cg_primary_config_load(context->primary_path, &primary) == CG_MAP_OK &&
        cg_setup_config_load_startup(context->setup_path, context->debug_level, &setup) == CG_MAP_OK &&
        cg_game_resources_create_loaded(context, primary, setup, NULL, out)) return 1;
    cg_setup_config_free(setup);
    cg_primary_config_free(primary);
    return 0;
}

static int open_workers(cg_game_resources *resources, const char *database_path,
                            const cg_database_mysql_config *mysql, size_t count,
                            const char *server_name, int ip_limit, int busy_milliseconds)
{
    cg_login_worker *workers;
    char *name;
    size_t length;
    size_t i;

    if (server_name == NULL && resources != NULL && resources->setup != NULL) {
        server_name = cg_setup_config_string(resources->setup, "gameservname");
    }
    if (resources == NULL || (mysql == NULL && (database_path == NULL || *database_path == '\0' ||
        strcmp(database_path, ":memory:") == 0 || strncmp(database_path, "file:", 5) == 0)) ||
        server_name == NULL || *server_name == '\0' || count == 0 || count > SIZE_MAX / sizeof(*workers) ||
        busy_milliseconds < 0 || resources->workers != NULL || resources->worker_count != 0 ||
        resources->data == NULL || resources->data->skills == NULL ||
        resources->data->skills->jobs == NULL) return 0;
    length = strlen(server_name) + 1;
    name = malloc(length);
    workers = calloc(count, sizeof(*workers));
    if (name == NULL || workers == NULL) goto fail;
    memcpy(name, server_name, length);
    for (i = 0; i < count; ++i) {
        int result = mysql == NULL ? cg_database_open_sqlite(database_path, &workers[i].database) :
                                    cg_database_open_mysql(mysql, &workers[i].database);

        if (result != CG_DATABASE_OK ||
            cg_database_busy_timeout(workers[i].database, busy_milliseconds) != CG_DATABASE_OK) goto fail;
        workers[i].server_name = name;
        workers[i].ip_limit = ip_limit;
        workers[i].registration = cg_registration_config_read(resources->setup);
    }
    resources->character_lookup.jobs = resources->data->skills->jobs;
    for (i = 0; i < count; ++i) {
        cg_character_list_bind_data(&resources->character_lookup, &workers[i].lookup);
    }
    resources->workers = workers;
    resources->worker_count = count;
    resources->server_name = name;
    return 1;

fail:
    if (workers != NULL) {
        for (i = 0; i < count; ++i) {
            if (workers[i].database != NULL) cg_database_close(workers[i].database);
        }
    }
    free(workers);
    free(name);
    return 0;
}

int cg_game_resources_open_workers(cg_game_resources *resources, const char *database_path,
                                     size_t count, const char *server_name,
                                     int ip_limit, int busy_milliseconds)
{
    return open_workers(resources, database_path, NULL, count, server_name, ip_limit, busy_milliseconds);
}

int cg_game_resources_open_mysql_workers(cg_game_resources *resources, size_t count,
                                           const char *server_name, int ip_limit)
{
    cg_database_mysql_config config;
    int32_t port = 0;

    if (resources == NULL || resources->setup == NULL) return 0;
    cg_setup_config_integer(resources->setup, "dbport", &port);
    if (port > 65535) return 0;
    config.host = cg_setup_config_string(resources->setup, "dbservname");
    config.user = cg_setup_config_string(resources->setup, "dbusername");
    config.password = cg_setup_config_string(resources->setup, "dbpassword");
    config.name = cg_setup_config_string(resources->setup, "dbdatabasename");
    config.charset = cg_setup_config_string(resources->setup, "dbcharset");
    config.port = port < 1 ? 3306 : (unsigned)port;
    return open_workers(resources, NULL, &config, count, server_name, ip_limit, 0);
}

int cg_game_resources_bind_service(cg_game_resources *resources, cg_game_service_context *context,
                                      cg_login_selection_context *selection,
                                      cg_login_inventory_action_context *actions)
{
    cg_game_service_context pending;

    if (resources == NULL || context == NULL || selection == NULL || actions == NULL ||
        resources->setup == NULL || resources->primary == NULL || resources->data == NULL ||
        resources->pools == NULL || !resources->network_initialized || !resources->queue_initialized ||
        resources->network.queue != &resources->queue || resources->workers == NULL ||
        resources->worker_count == 0 ||
        (selection->random == NULL && resources->selection_random == NULL) ||
        (context->network != NULL && context->network != &resources->network) ||
        (context->characters != NULL && context->characters != resources->pools->characters) ||
        (context->data != NULL && context->data != resources->data) ||
        (context->workers != NULL && context->workers != resources->workers) ||
        (context->worker_count != 0 && context->worker_count != resources->worker_count) ||
        (context->setup != NULL && context->setup != resources->setup) ||
        (context->primary != NULL && context->primary != resources->primary)) return 0;
    pending = *context;
    pending.network = &resources->network;
    pending.characters = resources->pools->characters;
    pending.data = resources->data;
    pending.workers = resources->workers;
    pending.worker_count = resources->worker_count;
    if (!cg_game_service_bind_inventory(&pending, resources->pools, resources->setup,
                                           resources->primary, selection, actions)) return 0;
    if (selection->random == NULL) {
        selection->random = resources->selection_random;
        selection->random_context = resources->selection_random_context;
    }
    if (resources->network.chat == NULL) {
        resources->chat.random = resources->pools->item_factory.random;
        resources->chat.random_context = resources->pools->item_factory.random_context;
        resources->chat.messages = resources->data->localized_messages;
        resources->network.chat = &resources->chat;
    }
    *context = pending;
    return 1;
}

int cg_game_resources_bind_generation(cg_game_resources *resources, cg_game_service_context *service,
                                         const cg_game_generation_context *context)
{
    cg_game_generation_resources *generation;

    if (resources == NULL || service == NULL || context == NULL || resources->generation != NULL ||
        resources->pools == NULL || resources->data == NULL || !resources->network_initialized ||
        service->network != &resources->network || service->characters != resources->pools->characters ||
        service->data != resources->data || service->dungeons != NULL ||
        context->base_name == NULL || strlen((const char *)context->base_name) >= 64 ||
        context->capacity < 20 || context->capacity > 1019 ||
        context->hooks[0].specials != NULL || context->hooks[1].specials != NULL ||
        resources->pools->dungeon_queue_count == 0 || resources->pools->dungeon_count == 0) return 0;
    generation = calloc(1, sizeof(*generation));
    if (generation == NULL) return 0;
    memcpy(generation->base_name, context->base_name, strlen((const char *)context->base_name) + 1);
    for (unsigned i = 0; i < 2; ++i) {
        if (!cg_dungeon_random_seed(generation->random + i, context->floor_seeds[i])) goto fail;
        cg_dungeon_mt_seed(generation->shuffle_random + i, context->shuffle_seeds[i]);
        if (cg_dungeon_workspace_create(context->capacity, generation->random + i,
                generation->shuffle_random + i, generation->workspaces + i) != CG_MAP_OK) goto fail;
        generation->hooks[i] = context->hooks[i];
        generation->hooks[i].specials = generation->specials + i;
        if (generation->hooks[i].messages == NULL) generation->hooks[i].messages = resources->data->messages;
        generation->jobs[i].workspace = generation->workspaces[i];
        generation->jobs[i].base_name = generation->base_name;
        generation->jobs[i].debug = context->debug;
        generation->jobs[i].hooks = generation->hooks + i;
        generation->jobs[i].user = context->users[i];
    }
    if (!cg_game_service_bind_generation_pair(service, resources->pools,
                                                 generation->jobs, generation->npcs)) goto fail;
    generation->service.pools = resources->pools;
    generation->service.npcs = generation->npcs;
    generation->service.lifecycle = context->lifecycle;
    generation->service.user = context->lifecycle_context;
    generation->service.jobs = generation->jobs;
    resources->generation = generation;
    service->dungeons = &generation->service;
    return 1;

fail:
    free_generation(generation);
    return 0;
}

int cg_game_resources_bind_sessions(cg_game_resources *resources, const cg_game_service_context *service,
                                       cg_login_inventory_action_context *actions,
                                       const cg_game_session_context *context)
{
    cg_game_session_resources *sessions;
    cg_login_network *network;
    const cg_login_entry_state_context *previous_state;

    if (resources == NULL || service == NULL || actions == NULL || context == NULL ||
        resources->sessions != NULL || resources->pools == NULL || !resources->network_initialized ||
        service->network != &resources->network || service->characters != resources->pools->characters ||
        service->data != resources->data || resources->network.inventory_actions != actions ||
        context->entry.tail == NULL ||
        (context->entry.state != NULL && context->entry.state != actions->state)) return 0;
    network = &resources->network;
    if (network->entry_context != NULL || network->entry_context_data != NULL ||
        network->selection_ready != NULL || network->selection_context != NULL ||
        network->prepare_logout != NULL || network->logout_context != NULL || network->logout_binding != NULL) return 0;
    sessions = calloc(1, sizeof(*sessions));
    if (sessions == NULL) return 0;
    previous_state = actions->state;
    sessions->entry_configuration = context->entry;
    sessions->tail = *context->entry.tail;
    sessions->entry_configuration.tail = &sessions->tail;
    sessions->entry_configuration.state = &sessions->state.state;
    sessions->logout_configuration = context->logout;
    if (!cg_game_service_bind_entry_state(service, &sessions->state, actions, &context->state) ||
        !cg_game_service_bind_entry(service, resources->pools, &sessions->entry, &sessions->entry_configuration) ||
        !cg_game_service_bind_logout(service, resources->pools, &sessions->logout, &sessions->logout_configuration,
                                         context->cleanup, context->cleanup_context)) {
        actions->state = previous_state;
        network->entry_context = NULL;
        network->entry_context_data = NULL;
        network->selection_ready = NULL;
        network->selection_context = NULL;
        network->prepare_logout = NULL;
        network->logout_context = NULL;
        network->logout_binding = NULL;
        free(sessions);
        return 0;
    }
    resources->sessions = sessions;
    return 1;
}

static void walk_cell(void *context, cg_character_runtime *owner)
{
    cg_game_walk_resources *walk = context;

    if (walk->base_step.map_cell != NULL) walk->base_step.map_cell(walk->base_step.context, owner);
    else cg_login_network_character_cell(walk->network, owner);
}

static void walk_entered(void *context, cg_character_runtime *owner, const cg_character_walk_origin *origin)
{
    cg_game_walk_resources *walk = context;

    if (walk->base_step.entered != NULL) walk->base_step.entered(walk->base_step.context, owner, origin);
    else cg_login_network_character_entered(walk->network, owner, origin);
}

static void walk_projected(void *context, cg_character_runtime *owner, const cg_character_walk_origin *origin)
{
    cg_game_walk_resources *walk = context;

    if (walk->base_step.projected != NULL) walk->base_step.projected(walk->base_step.context, owner, origin);
    else cg_login_network_character_step_projected(walk->network, owner, origin);
}

static void walk_departed(void *context, cg_character_runtime *owner, const cg_character_walk_origin *origin)
{
    cg_game_walk_resources *walk = context;

    if (walk->base_step.departed != NULL) walk->base_step.departed(walk->base_step.context, owner, origin);
    else cg_login_network_character_departed(walk->network, owner, origin);
}

static void walk_area_expired(void *context, cg_character_runtime *owner)
{
    cg_game_walk_resources *walk = context;
    char packet[1048];
    size_t length;

    if (walk->base_effects.area_override_expired != NULL) {
        walk->base_effects.area_override_expired(walk->base_effects.context, owner);
        return;
    }
    if (!cg_world_protocol_zd(cg_localized_message_get(walk->messages, 1339), packet, sizeof(packet), &length)) return;
    for (size_t i = 0; i < walk->network->count; ++i) {
        const cg_login_connection *connection = walk->network->connections + i;

        if (connection->character_pool == walk->pools->characters &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == owner &&
            connection->world_character == &owner->state) {
            cg_login_network_emit(walk->network, (int)i, packet, length);
            return;
        }
    }
}

static void walk_recalculate(void *context, cg_character_runtime *owner)
{
    cg_game_walk_resources *walk = context;

    if (walk->base_effects.recalculate != NULL) walk->base_effects.recalculate(walk->base_effects.context, owner);
    else cg_character_pool_recalculate_login(walk->pools->characters, owner->number,
                                                walk->network->inventory_actions->selection->calculation);
}

static void walk_appearance(void *context, cg_character_runtime *owner)
{
    cg_game_walk_resources *walk = context;

    if (walk->base_effects.appearance_updated != NULL) walk->base_effects.appearance_updated(walk->base_effects.context, owner);
    else cg_login_network_character_refresh(walk->network, walk->pools->characters, owner->number);
}

static int walk_riding_cost(void *context, cg_character_runtime *owner)
{
    cg_game_walk_resources *walk = context;

    return walk->base_effects.riding_extra_cost(walk->base_effects.context, owner);
}

static void walk_dismount(void *context, cg_character_runtime *owner)
{
    cg_game_walk_resources *walk = context;

    walk->base_effects.dismount(walk->base_effects.context, owner);
}

static int walk_area_random(void *context, int minimum, int maximum)
{
    cg_game_walk_resources *walk = context;

    return walk->base_area.random == NULL ?
        walk->pools->item_factory.random(walk->pools->item_factory.random_context, minimum, maximum) :
        walk->base_area.random(walk->base_area.context, minimum, maximum);
}

static int walk_connection(void *context, const cg_character_runtime *owner, int *type, int *phase)
{
    cg_game_walk_resources *walk = context;

    if (walk->base_area.connection != NULL) {
        return walk->base_area.connection(walk->base_area.context, owner, type, phase);
    }
    for (size_t i = 0; i < walk->network->count; ++i) {
        const cg_login_connection *connection = walk->network->connections + i;

        if (connection->socket_fd >= 0 && connection->session.active &&
            connection->character_pool == walk->pools->characters &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == owner &&
            connection->loaded_character == owner->source && connection->world_character == &owner->state) {
            *type = connection->session.connection_type;
            *phase = connection->session.phase;
            return 1;
        }
    }
    return 0;
}

static void walk_area_updated(void *context, cg_character_runtime *owner)
{
    cg_game_walk_resources *walk = context;

    if (walk->base_area.area_updated != NULL) walk->base_area.area_updated(walk->base_area.context, owner);
    else cg_login_network_character_area(walk->network, owner);
}

static void walk_encounter(void *context, cg_character_runtime *owner)
{
    cg_game_walk_resources *walk = context;
    void *original = walk->base_area.encounter_context == NULL ?
                     walk->base_area.context : walk->base_area.encounter_context;

    walk->base_area.encounter(original, owner);
}

int cg_game_resources_bind_walk(cg_game_resources *resources, const cg_game_service_context *service,
                                   const cg_login_walk_action_context *configuration)
{
    cg_game_walk_resources *walk;
    const cg_character_walk_step_context *step;
    const cg_character_walk_area_context *area;
    const cg_character_walk_area_context empty_area = {0};
    const cg_character_walk_effect_context *effects;
    const cg_character_walk_effect_context empty_effects = {0};
    cg_login_network *network;

    if (resources == NULL || service == NULL || configuration == NULL || resources->walk != NULL ||
        resources->pools == NULL || resources->data == NULL || resources->data->maps == NULL ||
        !resources->network_initialized || service->network != &resources->network ||
        service->characters != resources->pools->characters || service->data != resources->data ||
        configuration->queue == NULL || configuration->queue->step != NULL ||
        configuration->queue->player_step == NULL) return 0;
    network = &resources->network;
    step = configuration->queue->player_step;
    area = step->area == NULL ? &empty_area : step->area;
    effects = step->effects == NULL ? &empty_effects : step->effects;
    if (network->walk_actions != NULL || network->inventory_actions == NULL ||
        network->inventory_actions->selection == NULL ||
        (step->pool != NULL && step->pool != resources->pools->characters) ||
        (configuration->queue->maps != NULL && configuration->queue->maps != resources->pools->world.maps) ||
        (area->maps != NULL && area->maps != resources->pools->world.maps) ||
        (area->encounters != NULL && area->encounters != resources->data->maps->encounters) ||
        (effects->recalculate == NULL && network->inventory_actions->selection->calculation == NULL) ||
        (network->riding == NULL && (effects->riding_extra_cost == NULL || effects->dismount == NULL)) ||
        (area->random == NULL && resources->pools->item_factory.random == NULL) ||
        (area->encounter == NULL && network->battle_encounter == NULL)) return 0;
    walk = calloc(1, sizeof(*walk));
    if (walk == NULL) return 0;
    if (!cg_login_network_bind_npc_walk(&walk->npc, network, resources->pools->characters,
                                          resources->data, step->walk)) {
        free(walk);
        return 0;
    }
    walk->network = network;
    walk->pools = resources->pools;
    walk->actions = *configuration;
    walk->queue = *configuration->queue;
    walk->base_step = *step;
    walk->step = *step;
    walk->base_effects = *effects;
    walk->effects = *effects;
    walk->messages = resources->data->localized_messages;
    walk->effects.area_override_expired = walk_area_expired;
    walk->effects.recalculate = walk_recalculate;
    walk->effects.appearance_updated = walk_appearance;
    walk->effects.riding_extra_cost = effects->riding_extra_cost == NULL ? NULL : walk_riding_cost;
    walk->effects.dismount = effects->dismount == NULL ? NULL : walk_dismount;
    walk->effects.context = walk;
    walk->base_area = *area;
    walk->area = *area;
    walk->area.maps = resources->pools->world.maps;
    walk->area.encounters = resources->data->maps->encounters;
    walk->area.random = walk_area_random;
    walk->area.connection = walk_connection;
    walk->area.area_updated = walk_area_updated;
    walk->area.context = walk;
    if (area->encounter != NULL) {
        walk->area.encounter = walk_encounter;
        walk->area.encounter_context = walk;
    }
    walk->step.pool = resources->pools->characters;
    walk->step.walk = &walk->npc.walk;
    walk->step.effects = &walk->effects;
    walk->step.area = &walk->area;
    walk->step.map_cell = walk_cell;
    walk->step.entered = walk_entered;
    walk->step.projected = walk_projected;
    walk->step.departed = walk_departed;
    walk->step.context = walk;
    walk->queue.maps = resources->pools->world.maps;
    walk->queue.maximum_items = network->inventory_actions->selection->maximum_items;
    walk->queue.player_step = &walk->step;
    walk->actions.queue = &walk->queue;
    resources->walk = walk;
    network->walk_actions = &walk->actions;
    return 1;
}

int cg_game_resources_bind_riding(cg_game_resources *resources, const cg_game_service_context *service,
                                     const cg_login_riding_context *configuration)
{
    cg_game_riding_resources *riding;
    const cg_login_inventory_action_context *actions;
    int32_t value;

    if (resources == NULL || service == NULL || configuration == NULL || resources->riding != NULL ||
        resources->pools == NULL || resources->data == NULL || resources->data->skills == NULL ||
        resources->data->ride_pets == NULL || !resources->network_initialized ||
        service->network != &resources->network || service->characters != resources->pools->characters ||
        service->data != resources->data || resources->network.riding != NULL) return 0;
    actions = resources->network.inventory_actions;
    if (actions == NULL || actions->selection == NULL || actions->selection->calculation == NULL ||
        actions->selection->loyalty == NULL || actions->state == NULL || actions->state->status == NULL ||
        actions->state->skills == NULL || actions->state->skill_display == NULL) return 0;
    riding = calloc(1, sizeof(*riding));
    if (riding == NULL) return 0;
    riding->configuration = *configuration;
    if (configuration->skill != NULL) riding->skill = *configuration->skill;
    if (riding->skill.mount != NULL) riding->mount = *riding->skill.mount;
    if (riding->skill.dismount != NULL) riding->dismount = *riding->skill.dismount;
    if (riding->skill.calculation == NULL) riding->skill.calculation = actions->selection->calculation;
    if (riding->mount.rides == NULL) riding->mount.rides = resources->data->ride_pets;
    if (riding->mount.techs == NULL) riding->mount.techs = resources->data->skills->techs;
    if (riding->mount.options == NULL) riding->mount.options = riding->skill.calculation->riding_options;
    riding->skill.mount = &riding->mount;
    riding->skill.dismount = &riding->dismount;
    riding->configuration.skill = &riding->skill;
    if (riding->configuration.status == NULL) riding->configuration.status = actions->state->status;
    if (riding->configuration.loyalty == NULL) riding->configuration.loyalty = actions->selection->loyalty;
    if (riding->configuration.skill_experience == NULL) {
        riding->configuration.skill_experience = resources->data->skills->experience;
    }
    if (riding->configuration.skills == NULL) riding->configuration.skills = actions->state->skills;
    if (riding->configuration.skill_display == NULL) riding->configuration.skill_display = actions->state->skill_display;
    if (resources->primary != NULL) {
        value = cg_primary_config_integer(resources->primary, "fevermax", 6);
        riding->configuration.maximum_fever_hours = value < 1 ? 1 : value;
    }
    resources->riding = riding;
    resources->network.riding = &riding->configuration;
    return 1;
}

int cg_game_resources_bind_skills(cg_game_resources *resources, const cg_game_service_context *service,
                                     const cg_character_skill_execution_context *configuration)
{
    cg_character_skill_execution_context *skills;
    const cg_skill_catalog *catalog;

    if (resources == NULL || service == NULL || configuration == NULL || resources->skills != NULL ||
        resources->pools == NULL || resources->data == NULL || resources->data->skills == NULL ||
        !resources->network_initialized || service->network != &resources->network ||
        service->characters != resources->pools->characters || service->data != resources->data ||
        resources->network.skill_execution != NULL) return 0;
    catalog = resources->data->skills;
    if (catalog->skills == NULL || catalog->jobs == NULL || catalog->techs == NULL ||
        (configuration->skills != NULL && configuration->skills != catalog->skills) ||
        (configuration->jobs != NULL && configuration->jobs != catalog->jobs) ||
        (configuration->techs != NULL && configuration->techs != catalog->techs)) return 0;
    skills = malloc(sizeof(*skills));
    if (skills == NULL) return 0;
    *skills = *configuration;
    skills->skills = catalog->skills;
    skills->jobs = catalog->jobs;
    skills->techs = catalog->techs;
    if (skills->riding == NULL && resources->riding != NULL) skills->riding = &resources->riding->skill;
    resources->skills = skills;
    resources->network.skill_execution = skills;
    return 1;
}

static uint32_t battle_unregistered_type_mask(void *context, int type)
{
    (void)context;
    (void)type;
    /* Native extended-type masks are empty without Lua registration. */
    return 0;
}

int cg_game_resources_create_enemies(cg_game_resources *resources, size_t count,
                                        const cg_battle_enemy_generation_context *configuration,
                                        uint32_t (*type_mask)(void *context, int type), void *context)
{
    cg_battle_enemy_generation_context generation;
    cg_character_pet_source_context source;
    const cg_enemy_catalog *enemies;
    int32_t walk_interval = 0;

    if (resources == NULL || resources->pools == NULL || resources->primary == NULL || resources->setup == NULL ||
        resources->data == NULL || resources->data->enemies == NULL || configuration == NULL ||
        configuration->source == NULL || resources->battle != NULL ||
        resources->network.battle_runtime != NULL || resources->network.battle_encounter != NULL) return 0;
    enemies = resources->data->enemies;
    source = *configuration->source;
    if (enemies->enemies == NULL || enemies->bases == NULL ||
        (source.enemies != NULL && source.enemies != enemies->enemies) ||
        (source.bases != NULL && source.bases != enemies->bases)) return 0;
    source.enemies = enemies->enemies;
    source.bases = enemies->bases;
    source.maximum_drop = cg_primary_config_integer(resources->primary, "petdropbpmax", 200);
    source.maximum_allocation = cg_primary_config_integer(resources->primary, "maxallocpoint", 63);
    if (source.maximum_allocation < 0) source.maximum_allocation = 63;
    generation = *configuration;
    generation.source = &source;
    cg_setup_config_integer(resources->setup, "walkinterval", &walk_interval);
    generation.default_90 = 0;
    generation.default_a8 = walk_interval;
    return cg_game_pools_create_enemies(resources->pools, count, &generation,
        type_mask == NULL ? battle_unregistered_type_mask : type_mask, context);
}

static int battle_connection(cg_game_resources *resources, int number)
{
    const cg_character_runtime *owner = cg_character_pool_get(resources->pools->characters, number);

    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    for (size_t i = 0; i < resources->network.count; ++i) {
        const cg_login_connection *connection = &resources->network.connections[i];

        if (connection->socket_fd >= 0 && connection->session.active &&
            connection->character_pool == resources->pools->characters &&
            connection->character_number == number && connection->world_character == &owner->state &&
            connection->loaded_character == owner->source) return (int)i;
    }
    return -1;
}

static int battle_encounter_connected(void *context, int number)
{
    cg_game_battle_party_resources *party = context;

    if (party->base_success.connected != NULL)
        return party->base_success.connected(party->base_success.context, number);
    return battle_connection(party->battle->resources, number) >= 0;
}

static int battle_resource_notify(cg_game_resources *resources, int number, int category, uint32_t resource)
{
    int slot = battle_connection(resources, number);

    if (slot < 0) return 1;
    return cg_login_network_battle_resource(&resources->network, slot, category, resource) ? 1 : -1;
}

static int battle_encounter_notify(void *context, int number, int category, uint32_t resource)
{
    cg_game_battle_party_resources *party = context;

    if (party->base_success.notify != NULL)
        return party->base_success.notify(party->base_success.context, number, category, resource);
    return battle_resource_notify(party->battle->resources, number, category, resource);
}

static int battle_failure_notify(void *context, int number, int category, uint32_t resource)
{
    cg_game_battle_party_resources *party = context;

    if (party->base_failure.notify != NULL)
        return party->base_failure.notify(party->base_failure.context, number, category, resource);
    return battle_resource_notify(party->battle->resources, number, category, resource);
}

static int battle_encounter_refresh(void *context, int number)
{
    cg_game_battle_party_resources *party = context;

    if (party->base_success.refresh_image != NULL)
        return party->base_success.refresh_image(party->base_success.context, number);
    return cg_character_pool_refresh_image(party->battle->resources->pools->characters, number, NULL) ? 1 : -1;
}

static int battle_encounter_clear_effect(void *context, int number)
{
    cg_game_battle_party_resources *party = context;
    cg_game_resources *resources = party->battle->resources;

    if (party->base_success.clear_effect != NULL)
        return party->base_success.clear_effect(party->base_success.context, number);
    return cg_login_network_character_action_event(&resources->network, resources->pools->characters,
        number, 0, 0) ? 1 : -1;
}

static int battle_encounter_entered(void *context, int number, int battle)
{
    cg_game_battle_party_resources *party = context;
    cg_game_resources *resources = party->battle->resources;
    const cg_battle_runtime *runtime;
    const cg_character_runtime *owner;
    int event;

    if (party->base_success.entered != NULL)
        return party->base_success.entered(party->base_success.context, number, battle);
    if (battle < 0 || (size_t)battle >= resources->pools->battle_count) return -1;
    runtime = &resources->pools->battles[battle];
    owner = cg_character_pool_get(resources->pools->characters, number);
    if (!runtime->active || runtime->number != battle || owner == NULL || owner->work_69c != battle) return -1;
    event = runtime->type == 3 ? 42 : runtime->type == 2 ? 44 : 40;
    return cg_login_network_character_parameter(&resources->network, resources->pools->characters,
        number, event, 1, battle) ? 1 : -1;
}

static int battle_encounter_bind_items(void *context, cg_battle_entry_context *entry)
{
    cg_game_battle_party_resources *party = context;

    if (party->base_success.bind_items != NULL)
        return party->base_success.bind_items(party->base_success.context, entry);
    return cg_battle_network_bind_encounter_items(&party->battle->network, entry);
}

static int battle_party_flush(void *context, int number)
{
    cg_game_battle_party_resources *party = context;
    cg_game_resources *resources = party->battle->resources;
    const cg_character_runtime *owner;

    if (party->base.flush != NULL) return party->base.flush(party->base.context, number);
    owner = cg_character_pool_get(resources->pools->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (owner->work_4148 != 0) return 1;
    for (size_t i = 0; i < resources->network.count; ++i) {
        const cg_login_connection *connection = &resources->network.connections[i];

        if (connection->socket_fd < 0 || !connection->session.active ||
            connection->character_pool != resources->pools->characters ||
            connection->character_number != number || connection->world_character != &owner->state) continue;
        return cg_login_network_flush_motions(&resources->network, (int)i) &&
            cg_login_network_flush_removals(&resources->network, (int)i) ? 1 : -1;
    }
    return 1;
}

static int battle_party_recalculate(void *context, int number)
{
    cg_game_battle_party_resources *party = context;
    cg_game_resources *resources = party->battle->resources;
    const cg_login_selection_context *selection;
    cg_character_pet_slot *pet;
    cg_character_runtime *owner;
    int slot;

    if (party->base.recalculate != NULL) return party->base.recalculate(party->base.context, number);
    selection = resources->network.inventory_actions->selection;
    pet = cg_character_pool_pet_by_number(resources->pools->characters, number);
    owner = cg_character_pool_pet_owner(resources->pools->characters, number);
    if (pet == NULL || owner == NULL) return -1;
    for (slot = 0; slot < 5; ++slot) {
        if (cg_character_pool_pet(resources->pools->characters, owner->number, 0, slot) == pet)
            return cg_character_pool_recalculate_pet(resources->pools->characters, owner->number, slot,
                selection->calculation->stats, selection->calculation->suits, selection->calculation->limits,
                selection->loyalty, selection->calculation->riding_options) ? 1 : -1;
    }
    return -1;
}

static int battle_start_recalculate(void *context, int number)
{
    cg_game_battle_resources *battle = context;
    cg_game_resources *resources = battle->resources;

    if (battle->base_start.recalculate != NULL)
        return battle->base_start.recalculate(battle->base_start.context, number);
    return cg_character_pool_recalculate_login(resources->pools->characters, number,
        resources->network.inventory_actions->selection->calculation);
}

static int battle_start_map_updated(void *context, int number)
{
    cg_game_battle_resources *battle = context;

    if (battle->base_start.map_updated != NULL)
        return battle->base_start.map_updated(battle->base_start.context, number);
    return cg_login_network_character_refresh(&battle->resources->network,
        battle->resources->pools->characters, number);
}

static int battle_start_busy(void *context, int number)
{
    cg_game_battle_resources *battle = context;
    cg_game_resources *resources = battle->resources;
    char packet[1048];
    size_t length;

    if (battle->base_start.busy != NULL)
        return battle->base_start.busy(battle->base_start.context, number);
    if (!cg_world_protocol_zd(cg_localized_message_get(resources->data->localized_messages, 650),
        packet, sizeof(packet), &length)) return -1;
    for (size_t i = 0; i < resources->network.count; ++i) {
        const cg_login_connection *connection = &resources->network.connections[i];

        if (connection->socket_fd < 0 || !connection->session.active ||
            connection->character_pool != resources->pools->characters ||
            connection->character_number != number) continue;
        cg_login_network_emit(&resources->network, (int)i, packet, length);
        break;
    }
    return 1;
}

static int battle_command_input(void *context, int number, cg_battle_network_command_input *out)
{
    cg_game_battle_resources *battle = context;

    if (out == NULL || number < 0 || (size_t)number >= battle->runtime.count || battle->inputs == NULL) return 0;
    *out = battle->inputs[number];
    return 1;
}

typedef struct {
    void *target[6];
    void *data[6];
    size_t bytes[6];
} cg_game_battle_binding_snapshot;

static void battle_release_binding_snapshot(cg_game_battle_binding_snapshot *snapshot, int restore)
{
    for (size_t i = 0; i < 6; ++i) {
        if (snapshot->data[i] != NULL) {
            if (restore) memcpy(snapshot->target[i], snapshot->data[i], snapshot->bytes[i]);
            free(snapshot->data[i]);
            snapshot->data[i] = NULL;
        }
    }
}

static int battle_save_binding(cg_game_battle_resources *battle, cg_game_battle_binding_snapshot *snapshot)
{
    const size_t sizes[6] = {
        sizeof(*battle->parties), sizeof(*battle->initializations), sizeof(*battle->positions),
        sizeof(*battle->cycles), sizeof(*battle->levels), sizeof(*battle->finalizations)
    };

    snapshot->target[0] = battle->parties;
    snapshot->target[1] = battle->initializations;
    snapshot->target[2] = battle->positions;
    snapshot->target[3] = battle->cycles;
    snapshot->target[4] = battle->levels;
    snapshot->target[5] = battle->finalizations;
    for (size_t i = 0; i < 6; ++i) {
        if (snapshot->target[i] == NULL) continue;
        if (battle->runtime.count > SIZE_MAX / sizes[i]) goto fail;
        snapshot->bytes[i] = battle->runtime.count * sizes[i];
        snapshot->data[i] = malloc(snapshot->bytes[i]);
        if (snapshot->data[i] == NULL) goto fail;
        memcpy(snapshot->data[i], snapshot->target[i], snapshot->bytes[i]);
    }
    return 1;

fail:
    battle_release_binding_snapshot(snapshot, 0);
    return 0;
}

static int battle_magic_normal_notification(cg_game_battle_party_resources *party, int character, int phase)
{
    cg_battle_network_context network = party->battle->network;
    cg_battle_normal_death_notifications notifications = {0};

    network.death_snapshot = &party->magic_snapshot;
    if (!cg_battle_network_bind_normal_death(&network, &notifications)) return 0;
    if (phase == 0) return notifications.soul_lost(notifications.context, character);
    if (phase == 1) return notifications.recalculate(notifications.context, character);
    return notifications.snapshot(notifications.context, character);
}

static int battle_magic_soul_lost(void *context, int character)
{
    return battle_magic_normal_notification(context, character, 0);
}

static int battle_magic_recalculate(void *context, int character)
{
    return battle_magic_normal_notification(context, character, 1);
}

static int battle_magic_snapshot(void *context, int character)
{
    return battle_magic_normal_notification(context, character, 2);
}

static int battle_magic_fly_move(void *context, int character, const int32_t destination[4])
{
    cg_battle_network_context *network = context;

    return cg_login_network_character_warp(network->network, network->characters, character, destination);
}

static int battle_magic_barrier(void *context, int attacker, int defender)
{
    cg_game_battle_party_resources *party = context;
    cg_battle_barrier_context barrier = {0};

    barrier.sides = party->magic_start.battle->barriers;
    barrier.characters = party->magic_start.targets->characters;
    barrier.actors = party->magic_start.skills->actors;
    barrier.techs = party->magic_start.skills->techs;
    return cg_battle_barrier_check(&barrier, attacker, defender);
}

static int battle_magic_guard(void *context, int defender, int32_t *rate)
{
    cg_game_battle_party_resources *party = context;
    const cg_battle_skill_context *skills = party->magic_start.skills;
    cg_battle_actor_speed_context guard = {0};

    guard.techs = skills->techs;
    guard.suits = skills->suits;
    guard.random = skills->random;
    guard.random_context = skills->random_context;
    return cg_battle_actor_guard_rate(skills->actors, defender, &guard, rate);
}

static int battle_magic_dummy(void *context, int defender, int32_t damage, int type)
{
    cg_game_battle_party_resources *party = context;
    cg_battle_dummy_context dummy = party->magic_dummy;
    uint32_t now = party->battle->resources->network.current_time;

    dummy.current_time = now <= INT32_MAX ? (int32_t)now : -1 - (int32_t)(UINT32_MAX - now);
    return cg_battle_hit_dummy_doll(&dummy, defender, damage, type);
}

static void battle_equipment_hint_text(cg_battle_equipment_threshold_context *hint,
                                          const cg_localized_messages *messages, int suffix)
{
    if (hint->actor_format == NULL) hint->actor_format = cg_localized_message_get(messages, 660);
    if (hint->item_format == NULL) hint->item_format = cg_localized_message_get(messages, 661);
    if (hint->separator == NULL) hint->separator = cg_localized_message_get(messages, 659);
    if (hint->suffix == NULL) hint->suffix = cg_localized_message_get(messages, suffix);
}

static int battle_bind_physical(cg_game_battle_resources *battle, cg_game_battle_party_resources *party)
{
    cg_battle_physical_hit_execution_context *hits[2] = {&party->physical_hit, &party->physical_secondary_hit};
    cg_battle_physical_counter_execution_context *counter = &party->physical_counter;
    size_t i;

    if (party->dispatch.physical == NULL) return 1;
    for (i = 0; i < 2; ++i) {
        if (hits[i]->calculation != NULL && hits[i]->message == NULL && hits[i]->context == NULL &&
            !cg_battle_network_bind_physical_hit(&battle->network, hits[i])) return 0;
    }
    if (counter->calculation != NULL && counter->message_prepare == NULL && counter->broadcast == NULL &&
        counter->context == NULL && !cg_battle_network_bind_counter(&battle->network, counter)) return 0;
    return 1;
}

static int battle_bind_support(cg_game_battle_resources *battle, cg_game_battle_party_resources *party)
{
    cg_game_battle_support_resources *support = &party->support;
    const cg_battle_dispatch_context *dispatch = &party->dispatch;

    if (dispatch->support == NULL) return 1;
    if (support->command.other_fp == NULL && support->command.blocked == NULL && support->command.context == NULL &&
        !cg_battle_network_bind_support(&battle->network, &support->command)) return 0;
    {
        cg_battle_status_application_context *applications[2] = {
            &support->status_application, &support->random_application
        };
        size_t i;

        for (i = 0; i < 2; ++i) {
            cg_battle_status_application_context *application = applications[i];

            if (application->skills != NULL && application->message == NULL && application->context == NULL &&
                application->select_sealed == NULL && application->sealed_updated == NULL &&
                !cg_battle_network_bind_status_application(&battle->network, application)) return 0;
        }
    }
    if (dispatch->substitute != NULL && support->substitute.recalculate == NULL &&
        support->substitute.context == NULL &&
        !cg_battle_network_bind_substitute(&battle->network, &support->substitute)) return 0;
    if (dispatch->erosion != NULL && support->erosion.message == NULL && support->erosion.context == NULL &&
        !cg_battle_network_bind_erosion(&battle->network, &support->erosion_binding, &support->erosion)) return 0;
    if (dispatch->cure != NULL && support->cure.message == NULL && support->cure.context == NULL &&
        !cg_battle_network_bind_cure(&battle->network, &support->cure)) return 0;
    if (dispatch->reverse != NULL && support->reverse.message == NULL && support->reverse.context == NULL &&
        !cg_battle_network_bind_reverse(&battle->network, &support->reverse)) return 0;
    if (dispatch->forced_death != NULL && support->forced_death.message == NULL && support->forced_death.context == NULL &&
        !cg_battle_network_bind_forced_death(&battle->network, &support->forced_death)) return 0;
    if (dispatch->random_effect != NULL && support->random_effect.sacrifice != NULL &&
        support->random_sacrifice.score_updated == NULL && support->random_sacrifice.context == NULL &&
        !cg_battle_network_bind_random_sacrifice(&battle->network, &support->random_sacrifice)) return 0;
    if (dispatch->revive != NULL) {
        if (support->revive.command == NULL || support->revive.command->output != dispatch->output ||
            support->revive.positions == NULL) return 0;
        if (support->revive.revived == NULL && support->revive.soul_restored == NULL && support->revive.context == NULL &&
            !cg_battle_network_bind_revive(&battle->network, &support->revive_binding,
                dispatch->output, &support->revive)) return 0;
        if (support->revive.revived == NULL || support->revive.soul_restored == NULL) return 0;
    }
    if (dispatch->random_effect != NULL && support->random_effect.revive != NULL &&
        support->random_effect.revive != dispatch->revive) {
        cg_battle_revive_context *revive = &support->random_revive;

        if (revive->command == NULL || revive->command != support->random_effect.command ||
            revive->command->output != dispatch->output) return 0;
        if (revive->revived == NULL && revive->soul_restored == NULL && revive->context == NULL &&
            !cg_battle_network_bind_revive(&battle->network, &support->random_revive_binding,
                dispatch->output, revive)) return 0;
        if (revive->revived == NULL || revive->soul_restored == NULL) return 0;
    }
    return 1;
}

static int battle_item_category(void *context, int type)
{
    (void)context;
    return cg_character_item_category(type, -1);
}

static int battle_bind_exit(cg_game_battle_resources *battle, cg_battle_exit_context *exit)
{
    const cg_character_pet_mount_context *mount = exit->mount;
    const cg_character_pet_dismount_context *dismount = exit->dismount;

    if (exit->context != NULL || exit->equipment_updated != NULL || exit->skill_updated != NULL ||
        exit->recalculate != NULL || exit->resume_fever != NULL || exit->pet_recalculate != NULL ||
        exit->pet_changed != NULL || exit->pet_status != NULL || exit->player_primary != NULL ||
        exit->player_secondary != NULL || exit->equipment_slots != NULL || exit->client_flags != NULL ||
        exit->position != NULL)
        return exit->equipment_updated != NULL && exit->skill_updated != NULL && exit->recalculate != NULL &&
            exit->pet_recalculate != NULL && exit->pet_changed != NULL && exit->pet_status != NULL &&
            exit->player_primary != NULL && exit->player_secondary != NULL && exit->equipment_slots != NULL &&
            exit->position != NULL;
    if (exit->calculation != NULL && exit->calculation != battle->network.calculation) return 0;
    if (!cg_battle_network_bind_exit_notifications(&battle->network, exit)) return 0;
    if (mount != NULL) exit->mount = mount;
    if (dismount != NULL) exit->dismount = dismount;
    return 1;
}

int cg_game_resources_bind_battle_commands(cg_game_resources *resources,
                                             const cg_battle_network_context *configuration,
                                             const cg_battle_network_command_input *inputs)
{
    cg_game_battle_resources *battle;
    cg_battle_network_context network = {0};
    cg_battle_network_command_input *copied;
    cg_game_battle_binding_snapshot snapshot = {0};

    if (resources == NULL || resources->battle == NULL || resources->pools == NULL ||
        resources->data == NULL || !resources->network_initialized ||
        resources->network.battle_runtime != &resources->battle->runtime ||
        resources->network.battle_command != NULL || resources->network.battle_withdraw != NULL ||
        resources->network.battle_command_context != NULL) return 0;
    battle = resources->battle;
    if (battle->inputs != NULL || battle->runtime.count > SIZE_MAX / sizeof(*copied) ||
        battle->runtime.count > SIZE_MAX / sizeof(*battle->commands)) return 0;
    if (inputs == NULL && (resources->skills == NULL || resources->skills->skills == NULL ||
        resources->skills->techs == NULL || resources->network.inventory_actions == NULL ||
        resources->network.inventory_actions->selection == NULL ||
        resources->network.inventory_actions->selection->maximum_items < 0)) return 0;
    if (configuration != NULL) network = *configuration;
    else {
        int32_t enabled;

        if (cg_setup_config_integer(resources->setup, "battledebugmsg", &enabled))
            network.messages_enabled = enabled != 0;
    }
    if ((network.network != NULL && network.network != &resources->network) ||
        (network.characters != NULL && network.characters != resources->pools->characters) ||
        (network.battles != NULL && network.battles != battle->runtime.battles) ||
        (network.battle_count != 0 && network.battle_count != battle->runtime.count) ||
        network.command_input != NULL) return 0;
    for (size_t i = 0; inputs != NULL && i < battle->runtime.count; ++i) {
        const cg_battle_network_command_input *input = &inputs[i];

        if (input->submit == NULL || input->submit->roster != &battle->runtime.battles[i].roster ||
            input->submit->characters != battle->runtime.characters || input->submit->actors != battle->runtime.actors ||
            input->submit->techs == NULL || input->submit->skills == NULL || input->submit->maximum_items < 0 ||
            (input->submit->techs->count != 0 && input->submit->techs->entries == NULL) ||
            (input->submit->skills->count != 0 && input->submit->skills->entries == NULL) ||
            input->attack == NULL || input->attack->submit != input->submit ||
            (input->skills != NULL && input->skills->submit != NULL && input->skills->submit != input->submit) ||
            (input->withdraw != NULL && input->withdraw->exit != NULL &&
                (input->withdraw->exit->items != resources->pools->items || input->withdraw->exit->death == NULL ||
                 input->withdraw->exit->death->battle != &battle->runtime.battles[i] ||
                 input->withdraw->exit->death->characters != battle->runtime.characters))) return 0;
    }
    copied = calloc(battle->runtime.count, sizeof(*copied));
    if (copied == NULL) return 0;
    if (!battle_save_binding(battle, &snapshot)) {
        free(copied);
        return 0;
    }
    if (inputs != NULL) memcpy(copied, inputs, battle->runtime.count * sizeof(*copied));
    network.network = &resources->network;
    network.characters = resources->pools->characters;
    network.battles = battle->runtime.battles;
    network.battle_count = battle->runtime.count;
    if (network.enemies == NULL) network.enemies = &resources->pools->battle_enemies;
    if (network.messages == NULL) network.messages = resources->data->localized_messages;
    if (network.experience_gained_message == NULL)
        network.experience_gained_message = cg_localized_message_get(network.messages, 654);
    if (network.level_up_message == NULL)
        network.level_up_message = cg_localized_message_get(network.messages, 655);
    if (network.encounter_item_inactive_message == NULL)
        network.encounter_item_inactive_message = cg_localized_message_get(network.messages, 754);
    if (network.skill_experience_locked_message == NULL)
        network.skill_experience_locked_message = cg_localized_message_get(network.messages, 699);
    if (network.maximum_fever_hours < 1) {
        int32_t maximum = cg_primary_config_integer(resources->primary, "fevermax", 6);

        network.maximum_fever_hours = maximum < 1 ? 1 : maximum;
    }
    if (network.inventory == NULL && resources->network.inventory_actions != NULL &&
        resources->network.inventory_actions->state != NULL)
        network.inventory = resources->network.inventory_actions->state->inventory;
    if (resources->network.inventory_actions != NULL && resources->network.inventory_actions->state != NULL) {
        const cg_login_entry_state_context *state = resources->network.inventory_actions->state;

        if (network.status == NULL) network.status = state->status;
        if (network.skill_view == NULL) network.skill_view = state->skills;
        if (network.skill_display == NULL) network.skill_display = state->skill_display;
    }
    if (resources->riding != NULL) {
        if (network.mount == NULL) network.mount = resources->riding->skill.mount;
        if (network.dismount == NULL) network.dismount = resources->riding->skill.dismount;
    }
    if (resources->network.inventory_actions != NULL && resources->network.inventory_actions->selection != NULL) {
        const cg_login_selection_context *selection = resources->network.inventory_actions->selection;

        if (network.calculation == NULL) network.calculation = selection->calculation;
        if (network.loyalty == NULL) network.loyalty = selection->loyalty;
    }
    battle->network = network;
    battle->inputs = copied;
    battle->commands = calloc(battle->runtime.count, sizeof(*battle->commands));
    if (battle->commands == NULL) goto fail;
    for (size_t i = 0; i < battle->runtime.count; ++i) {
        cg_game_battle_command_resources *command = &battle->commands[i];
        const cg_battle_command_cycle_context *cycle;
        cg_battle_entry_context entry = *battle->encounters[i].party->entry;

        if (inputs == NULL) {
            command->submit.actors = battle->runtime.actors;
            command->submit.characters = battle->runtime.characters;
            command->submit.roster = &battle->runtime.battles[i].roster;
            command->submit.techs = resources->skills->techs;
            command->submit.skills = resources->skills->skills;
            command->submit.maximum_items = resources->network.inventory_actions->selection->maximum_items;
            command->submit.disable_on_cheat = resources->network.anitcheatingflg != 0;
            command->attack.submit = &command->submit;
            copied[i].submit = &command->submit;
            copied[i].attack = &command->attack;
        }
        if (!battle_bind_physical(battle, &battle->parties[i]) ||
            !battle_bind_support(battle, &battle->parties[i])) goto fail;
        if (battle->parties[i].dispatch.magic != NULL) {
            cg_game_battle_party_resources *party = &battle->parties[i];

            if (party->magic_protection_default) {
                if (battle->network.inventory == NULL) goto fail;
                party->magic_protection.maximum_items = battle->network.inventory->maximum_items;
            }
            if (party->magic_protection.maximum_items < 0) goto fail;
            if (party->magic_protection.messages == NULL) party->magic_protection.messages = battle->network.messages;
            if (party->magic_protection_consumption.used == NULL && party->magic_protection_consumption.updated == NULL &&
                party->magic_protection_consumption.released == NULL && party->magic_protection_consumption.context == NULL &&
                !cg_battle_network_bind_protection_items(&battle->network, &party->magic_protection,
                    &party->magic_protection_consumption)) goto fail;
            if (party->magic_protection_consumption.updated == NULL) goto fail;
            if (party->magic_wear_hints.messages == NULL) party->magic_wear_hints.messages = battle->network.messages;
            if (party->magic_wear_hints.first_item_format == NULL)
                party->magic_wear_hints.first_item_format = cg_localized_message_get(party->magic_wear_hints.messages, 661);
            if (party->magic_wear_hints.separator == NULL)
                party->magic_wear_hints.separator = cg_localized_message_get(party->magic_wear_hints.messages, 659);
            if (party->magic_wear_hints.suffix == NULL)
                party->magic_wear_hints.suffix = cg_localized_message_get(party->magic_wear_hints.messages, 742);
            battle_equipment_hint_text(&party->magic_half, battle->network.messages, 741);
            battle_equipment_hint_text(&party->magic_low, battle->network.messages, 662);
            if (party->magic_broken.actor_format == NULL)
                party->magic_broken.actor_format = cg_localized_message_get(battle->network.messages, 660);
            if (party->magic_broken.item_format == NULL)
                party->magic_broken.item_format = cg_localized_message_get(battle->network.messages, 661);
            if (party->magic_broken.separator == NULL)
                party->magic_broken.separator = cg_localized_message_get(battle->network.messages, 659);
            if (party->magic_broken.suffix == NULL)
                party->magic_broken.suffix = cg_localized_message_get(battle->network.messages, 663);
            if (party->magic_types.category == NULL) party->magic_types.category = battle_item_category;
            if (party->magic_types.type_mask == NULL) party->magic_types.type_mask = battle_unregistered_type_mask;
            if (party->magic_break_types.characters != NULL) {
                if (party->magic_break_types.category == NULL) party->magic_break_types.category = battle_item_category;
                if (party->magic_break_types.type_mask == NULL) party->magic_break_types.type_mask = battle_unregistered_type_mask;
            }
            if (party->magic_break_snapshot_default) {
                const cg_login_inventory_action_context *actions = resources->network.inventory_actions;

                if (actions == NULL || actions->selection == NULL) goto fail;
                party->magic_break_snapshot.head_mode = actions->selection->head_mode;
                party->magic_break_snapshot.head_gear = actions->selection->head_gear;
            }
            if (party->magic_removal.released == NULL && party->magic_removal.updated == NULL &&
                party->magic_removal.recalculate == NULL && party->magic_removal.player_primary == NULL &&
                party->magic_removal.player_secondary == NULL && party->magic_removal.pet_changed == NULL &&
                party->magic_removal.pet_status == NULL && party->magic_removal.context == NULL &&
                !cg_battle_network_bind_equipment_removal(&battle->network, party->magic_start.skills,
                    &party->magic_removal)) goto fail;
            if (party->magic_removal.updated == NULL || party->magic_removal.recalculate == NULL ||
                party->magic_removal.player_primary == NULL || party->magic_removal.player_secondary == NULL ||
                party->magic_removal.pet_changed == NULL || party->magic_removal.pet_status == NULL) goto fail;
            if (party->magic_gates.barrier == NULL && party->magic_gates.guard_rate == NULL &&
                party->magic_gates.dummy_doll == NULL && party->magic_gates.context == NULL) {
                if (battle->network.inventory == NULL || battle->network.inventory->maximum_items < 0) goto fail;
                party->magic_dummy.characters = party->magic_start.skills->actors->characters;
                party->magic_dummy.roster = &party->magic_start.battle->roster;
                party->magic_dummy.access = party->magic_start.targets->characters;
                party->magic_dummy.maximum_items = battle->network.inventory->maximum_items;
                if (!cg_battle_network_bind_dummy_items(&battle->network, &party->magic_dummy,
                    &party->magic_dummy_consumption)) goto fail;
                party->magic_gates.barrier = battle_magic_barrier;
                party->magic_gates.guard_rate = battle_magic_guard;
                party->magic_gates.dummy_doll = battle_magic_dummy;
                party->magic_gates.context = party;
            }
            if (party->magic_gates.barrier == NULL || party->magic_gates.guard_rate == NULL ||
                party->magic_gates.dummy_doll == NULL) goto fail;
            if (party->magic_injury.message_format == NULL)
                party->magic_injury.message_format = cg_localized_message_get(battle->network.messages, 664);
            if (party->magic_start.blocked_format == NULL)
                party->magic_start.blocked_format = cg_localized_message_get(battle->network.messages, 740);
            if (party->magic_messages_default) party->magic_messages.enabled = battle->network.messages_enabled;
            if (party->magic_messages.fly_format == NULL)
                party->magic_messages.fly_format = cg_localized_message_get(battle->network.messages, 696);
            if (party->magic_resolution.fly != NULL && party->magic_fly.player_format == NULL)
                party->magic_fly.player_format = cg_localized_message_get(battle->network.messages, 695);
            if (party->magic_fly.party == NULL) {
                if (!cg_login_network_bind_party_leave(&resources->network, resources->pools->characters,
                    &party->magic_fly_party_binding, &party->magic_fly_party)) goto fail;
                party->magic_fly.party = &party->magic_fly_party;
            }
            if (party->magic_resolution.fly != NULL && party->magic_fly.move == NULL &&
                party->magic_fly.map_updated == NULL && party->magic_fly.context == NULL) {
                party->magic_fly.move = battle_magic_fly_move;
                party->magic_fly.map_updated = cg_battle_network_map_updated;
                party->magic_fly.context = &battle->network;
            }
            if (party->magic_resolution.fly != NULL && party->magic_fly.points == NULL) {
                if (resources->data->login_points == NULL) goto fail;
                party->magic_fly.points = resources->data->login_points;
            }
            if (party->magic_resolution.messages != NULL && party->magic_messages.emit == NULL &&
                party->magic_messages.text == NULL && party->magic_messages.context == NULL) {
                int enabled = party->magic_messages.enabled;

                if (!cg_battle_network_bind_messages(&battle->network, party->magic_messages.fly_format,
                    &party->magic_messages)) goto fail;
                party->magic_messages.enabled = enabled;
            }
            if (party->magic_settlement.duel_updated == NULL && party->magic_settlement.duel_context == NULL &&
                !cg_battle_network_bind_settlement(&battle->network, &party->magic_settlement)) goto fail;
            if (party->magic_notifications.appearance == NULL && party->magic_notifications.pet_changed == NULL &&
                party->magic_notifications.context == NULL &&
                !cg_battle_network_bind_magic_death(&battle->network, &party->magic_notifications)) goto fail;
            if (party->magic_normal_notifications.soul_lost == NULL &&
                party->magic_normal_notifications.recalculate == NULL &&
                party->magic_normal_notifications.snapshot == NULL && party->magic_normal_notifications.context == NULL) {
                cg_battle_network_context network = battle->network;
                cg_battle_normal_death_notifications notifications = {0};

                if (network.death_snapshot != NULL) party->magic_snapshot = *network.death_snapshot;
                else {
                    const cg_login_inventory_action_context *actions = resources->network.inventory_actions;

                    if (actions == NULL || actions->selection == NULL) goto fail;
                    party->magic_snapshot.head_mode = actions->selection->head_mode;
                    party->magic_snapshot.head_gear = actions->selection->head_gear;
                }
                party->magic_snapshot.roster = &party->magic_start.battle->roster;
                party->magic_snapshot.characters = party->magic_start.targets->characters;
                party->magic_snapshot.output = party->magic_start.output;
                party->magic_snapshot.enemies = party->magic_calculation.enemies;
                network.death_snapshot = &party->magic_snapshot;
                if (!cg_battle_network_bind_normal_death(&network, &notifications)) goto fail;
                party->magic_normal_notifications.soul_lost = battle_magic_soul_lost;
                party->magic_normal_notifications.recalculate = battle_magic_recalculate;
                party->magic_normal_notifications.snapshot = battle_magic_snapshot;
                party->magic_normal_notifications.context = party;
            }
            if (party->magic_resolution.exit != NULL && !battle_bind_exit(battle, &party->magic_exit)) goto fail;
        }
        if (battle->parties[i].dispatch.heal != NULL && battle->parties[i].heal.percent_message == NULL &&
            battle->parties[i].heal.percent_context == NULL &&
            !cg_battle_network_bind_percent(&battle->network, &battle->parties[i].heal)) goto fail;
        if (battle->parties[i].dispatch.heal != NULL && battle->parties[i].heal.blocked_format == NULL)
            battle->parties[i].heal.blocked_format = cg_localized_message_get(battle->network.messages, 740);
        if (!battle_bind_exit(battle, &battle->parties[i].exit) ||
            !battle_bind_exit(battle, &battle->parties[i].failure_exit)) goto fail;
        if (battle->parties[i].finish_actor.duel_updated == NULL &&
            battle->parties[i].finish_actor.context == NULL &&
            !cg_battle_network_bind_finish_actor(&battle->network, &battle->parties[i].finish_actor)) goto fail;
        if (battle->finishes[i].rewards != NULL && battle->parties[i].rewards.fever == NULL) {
            if (battle->parties[i].rewards.context != NULL) goto fail;
            battle->parties[i].rewards.fever = cg_battle_network_check_fever;
            battle->parties[i].rewards.context = &battle->network;
        }
        if (battle->parties[i].finish_actor.grant != NULL) {
            cg_game_battle_party_resources *party = &battle->parties[i];
            cg_battle_reward_grant_context *grant = &party->grant;
            cg_battle_reward_player_context *player = &party->reward_player;
            cg_battle_reward_pet_context *pet = &party->reward_pet;
            cg_battle_reward_tail_context *tail = &party->reward_tail;

            if (tail->passive == NULL || tail->experience == NULL || tail->experience->skills == NULL ||
                tail->experience->skills->actors == NULL ||
                tail->experience->skills->actors->characters != resources->pools->characters) goto fail;
            if (tail->loot == NULL || tail->loot->loot == NULL || tail->loot->display == NULL ||
                tail->loot->awarded == NULL) goto fail;
            if (party->credit.characters != NULL && party->credit.debug == NULL &&
                !cg_battle_network_bind_reward_credit(&battle->network, &party->credit)) goto fail;
            if (player->message == NULL && player->points_updated == NULL && player->recalculate == NULL &&
                player->primary == NULL && player->secondary == NULL && player->map_updated == NULL &&
                player->context == NULL && !cg_battle_network_bind_reward_player(&battle->network, player)) goto fail;
            if (pet->message == NULL && pet->points_updated == NULL && pet->recalculate == NULL &&
                pet->changed == NULL && pet->details == NULL && pet->context == NULL) {
                if (pet->skills == NULL) pet->skills = party->finish_actor.death->skills;
                if (!cg_battle_network_bind_reward_pet(&battle->network, pet)) goto fail;
            }
            if (tail->deliver == NULL && tail->inventory == NULL && tail->context == NULL &&
                !cg_battle_network_bind_reward_tail(&battle->network, tail)) goto fail;
            if (grant->level_updated == NULL && grant->skill_updated == NULL && grant->inventory == NULL &&
                grant->context == NULL && !cg_battle_network_bind_reward_grant(&battle->network, grant)) goto fail;
            if (grant->level_updated == NULL || grant->skill_updated == NULL || grant->inventory == NULL ||
                player->credit == NULL || player->growth == NULL || player->points_updated == NULL ||
                player->recalculate == NULL || player->primary == NULL || player->secondary == NULL ||
                player->map_updated == NULL || (player->messages_enabled && player->message == NULL) ||
                pet->credit == NULL || pet->growth == NULL || pet->loyalty == NULL || pet->skills == NULL ||
                pet->skills->actors == NULL || pet->skills->actors->characters != resources->pools->characters ||
                pet->points_updated == NULL || pet->recalculate == NULL || pet->changed == NULL ||
                pet->details == NULL || (pet->messages_enabled && pet->message == NULL) ||
                tail->deliver == NULL || tail->inventory == NULL ||
                tail->loot->loot->battle != party->finish_actor.death->battle ||
                tail->loot->loot->characters != party->finish_actor.death->characters ||
                tail->loot->loot->items != resources->pools->items) goto fail;
        }
        if (battle->finalizations != NULL && battle->finalizations[i].deliver == NULL &&
            !cg_battle_network_bind_turn_result(&battle->network, &battle->finalizations[i])) goto fail;
        if (battle->levels != NULL && battle->levels[i].emit == NULL &&
            !cg_battle_network_bind_level_averages(&battle->network, &battle->parties[i].levels,
                &battle->levels[i])) goto fail;
        if (battle->waves != NULL) {
            cg_battle_entry_context *wave_entry = &battle->parties[i].wave_entry;

            if (wave_entry->encounter_item_context == NULL && wave_entry->encounter_item_updated == NULL &&
                wave_entry->encounter_item_inactive == NULL && wave_entry->encounter_item_used == NULL &&
                !cg_battle_network_bind_encounter_items(&battle->network, wave_entry)) goto fail;
        }
        if (battle->initializations != NULL) {
            cg_battle_initialization_context *initialization = &battle->initializations[i];
            cg_battle_position_context *position = &battle->positions[i];

            if (initialization->position != NULL && initialization->locked == NULL && initialization->message_context == NULL &&
                position->message == NULL && position->context == NULL &&
                !cg_battle_network_bind_initialization(&battle->network, initialization, position)) goto fail;
        }
        if (battle->cycles != NULL) {
            cg_battle_command_cycle_context *owned_cycle = &battle->cycles[i];
            cg_game_battle_party_resources *party = &battle->parties[i];

            if (owned_cycle->effects == NULL &&
                !cg_battle_runtime_bind_command_effects(&battle->runtime, owned_cycle, &party->effects)) goto fail;
            if (owned_cycle->request == NULL && owned_cycle->scene_packet == NULL && owned_cycle->watcher == NULL &&
                owned_cycle->timeout_notice == NULL && owned_cycle->timed_out == NULL && owned_cycle->context == NULL &&
                party->player.pet_details == NULL && party->player.context == NULL &&
                party->command_finish.ready == NULL && party->command_finish.ready_context == NULL &&
                party->command_finish.recalculate == NULL && party->command_finish.recalculate_context == NULL &&
                !cg_battle_network_bind_commands(&battle->network, owned_cycle, &party->player,
                    &party->command_finish)) goto fail;
            if (owned_cycle->request == NULL || owned_cycle->scene_packet == NULL || owned_cycle->watcher == NULL ||
                owned_cycle->effects == NULL || party->player.pet_details == NULL ||
                party->command_finish.ready == NULL || party->command_finish.recalculate == NULL ||
                (battle->runtime.timed_out == NULL && owned_cycle->timed_out == NULL)) goto fail;
        }
        if (battle->parties[i].base_success.bind_items == NULL && entry.encounter_item_context == NULL &&
            entry.encounter_item_updated == NULL && entry.encounter_item_inactive == NULL &&
            entry.encounter_item_used == NULL &&
            !cg_battle_network_bind_encounter_items(&battle->network, &entry)) goto fail;
        if (copied[i].skills != NULL) command->skills = *copied[i].skills;
        command->submit = *copied[i].submit;
        if (command->submit.type_mask == NULL) command->submit.type_mask = battle_unregistered_type_mask;
        if (command->submit.item_category == NULL) command->submit.item_category = battle_item_category;
        command->attack = *copied[i].attack;
        if (command->skills.execution == NULL) {
            if (resources->skills == NULL) goto fail;
            command->execution = *resources->skills;
        } else command->execution = *command->skills.execution;
        if (command->skills.execution == NULL || command->execution.invoke == NULL ||
            command->execution.invoke == cg_battle_submit_execute_skill) {
            if (command->execution.invoke == cg_battle_submit_execute_skill &&
                command->execution.context == copied[i].submit) command->execution.context = NULL;
            if (!cg_battle_submit_bind_skill_execution(&command->execution, &command->submit)) goto fail;
        }
        if (command->submit.work_result == NULL &&
            !cg_battle_network_bind_submit(&battle->network, &command->submit)) goto fail;
        if (command->submit.disable == NULL) {
            if (command->submit.disable_context != NULL && command->submit.disable_context != &battle->network)
                goto fail;
            command->submit.disable = cg_battle_network_disable_account;
            command->submit.disable_context = &battle->network;
        }
        command->attack.submit = &command->submit;
        copied[i].submit = &command->submit;
        copied[i].attack = &command->attack;
        command->skills.execution = &command->execution;
        command->skills.submit = copied[i].submit;
        if (command->skills.skills == NULL) command->skills.skills = battle->runtime.finishes[i].exit->death->skills;
        if (command->skills.skills == NULL || command->skills.skills->actors != copied[i].submit->actors ||
            command->skills.skills->skills != copied[i].submit->skills ||
            command->skills.skills->techs != copied[i].submit->techs ||
            command->skills.execution->skills != copied[i].submit->skills ||
            command->skills.execution->techs != copied[i].submit->techs) goto fail;
        copied[i].skills = &command->skills;
        if (command->attack.targets == NULL && battle->runtime.executions != NULL)
            command->attack.targets = battle->runtime.executions[i].turn->step->open->begin->action->targets;
        if (command->attack.targets == NULL && battle->cycles != NULL) {
            command->targets.roster = copied[i].submit->roster;
            command->targets.characters = copied[i].submit->characters;
            command->targets.actors = copied[i].submit->actors;
            command->targets.techs = copied[i].submit->techs;
            command->targets.random = resources->pools->item_factory.random;
            command->targets.random_context = resources->pools->item_factory.random_context;
            command->targets.weapons = battle->cycles[i].scene->weapons;
            command->attack.targets = &command->targets;
        } else if (command->attack.targets != NULL) {
            command->targets = *command->attack.targets;
            command->attack.targets = &command->targets;
        }
        if (command->attack.targets == NULL || command->attack.targets->roster != copied[i].submit->roster ||
            command->attack.targets->characters != copied[i].submit->characters ||
            command->attack.targets->actors != copied[i].submit->actors || command->targets.techs == NULL ||
            command->targets.random == NULL ||
            (command->targets.techs->count != 0 && command->targets.techs->entries == NULL) ||
            (command->targets.ranged == NULL && (command->targets.weapons == NULL ||
                command->targets.weapons->battle != &battle->runtime.battles[i] ||
                command->targets.weapons->characters != copied[i].submit->characters ||
                command->targets.weapons->actors != copied[i].submit->actors))) goto fail;
        if (command->attack.replacement == NULL) {
            int32_t maximum;

            if (resources->primary == NULL || command->attack.context != NULL ||
                command->skills.skills->suits == NULL || command->skills.skills->random == NULL) goto fail;
            maximum = cg_primary_config_integer(resources->primary, "maxtechlevel", 11);
            command->suits.skills = command->skills.skills;
            command->suits.maximum_grade = maximum < 0 ? 11 : maximum > 30 ? 30 : maximum;
            command->suits.handler = cg_battle_submit_skill_handler;
            command->suits.context = (void *)copied[i].submit;
            if (!cg_battle_submit_bind_attack_suits(&command->attack, &command->suits)) goto fail;
        }
        copied[i].attack = &command->attack;
        if (copied[i].withdraw != NULL) command->withdraw = *copied[i].withdraw;
        if (command->withdraw.exit == battle->parties[i].base_exit)
            command->withdraw.exit = &battle->parties[i].exit;
        else if (command->withdraw.exit == battle->parties[i].base_failure.exit)
            command->withdraw.exit = &battle->parties[i].failure_exit;
        if (command->withdraw.exit == NULL) command->withdraw.exit = battle->runtime.finishes[i].exit;
        if (command->withdraw.party == NULL) command->withdraw.party = battle->runtime.party;
        if (command->withdraw.text == NULL) {
            if (command->withdraw.context != NULL) goto fail;
            command->withdraw.text = cg_battle_network_text;
            command->withdraw.context = &battle->network;
        }
        if (command->withdraw.party == NULL && command->withdraw.leave_party == NULL) {
            if (command->withdraw.context != &battle->network) goto fail;
            command->withdraw.leave_party = cg_battle_network_leave_party;
        }
        if (command->withdraw.message == NULL)
            command->withdraw.message = cg_localized_message_get(battle->network.messages, 680);
        copied[i].withdraw = &command->withdraw;
        if (copied[i].join != NULL) command->join = *copied[i].join;
        else if (battle->runtime.command_cycles == NULL) continue;
        if (command->join.entry == NULL || command->join.entry == battle->parties[i].base.entry)
            command->join.entry = battle->encounters[i].party->entry;
        if (command->join.entry->battle != &battle->runtime.battles[i] ||
            command->join.entry->characters != battle->runtime.characters ||
            command->join.entry->actors != battle->runtime.actors) goto fail;
        if (command->join.recalculate == NULL || command->join.notify == NULL) {
            if (command->join.recalculate != NULL || command->join.notify != NULL ||
                command->join.context != NULL || battle->runtime.command_cycles == NULL) goto fail;
            cycle = &battle->runtime.command_cycles[i];
            if (cycle->player == NULL || !cg_battle_network_bind_join(&battle->network, &command->binding,
                cycle->player->skills, &command->join)) goto fail;
        }
        copied[i].join = &command->join;
    }
    battle->command_input.network = &battle->network;
    battle->command_input.configure = battle_command_input;
    battle->command_input.context = battle;
    if (!cg_battle_network_bind_runtime(&battle->command_input, &battle->runtime)) goto fail;
    battle_release_binding_snapshot(&snapshot, 0);
    return 1;

fail:
    battle_release_binding_snapshot(&snapshot, 1);
    free(battle->commands);
    free(battle->inputs);
    battle->commands = NULL;
    battle->inputs = NULL;
    battle->network = (cg_battle_network_context){0};
    battle->command_input = (cg_battle_network_command_input_context){0};
    return 0;
}

int cg_game_resources_bind_battle_return(cg_game_resources *resources,
                                           const cg_battle_return_context *configuration)
{
    cg_game_battle_resources *battle;
    cg_battle_network_context saved;
    const cg_login_inventory_action_context *actions;
    int32_t maximum;

    if (resources == NULL || resources->battle == NULL || resources->data == NULL ||
        resources->data->title_names == NULL || resources->data->title_rules == NULL ||
        resources->primary == NULL || resources->network.battle_return != NULL ||
        resources->network.battle_return_context != NULL) return 0;
    battle = resources->battle;
    if (battle->inputs == NULL || battle->network.command_input != &battle->command_input) return 0;
    for (size_t i = 0; i < battle->runtime.count; ++i) {
        const cg_battle_join_context *join = battle->inputs[i].join;

        if (join == NULL || join->entry == NULL || join->entry->battle != &battle->runtime.battles[i] ||
            join->entry->characters != battle->runtime.characters || join->entry->actors != battle->runtime.actors)
            return 0;
    }
    saved = battle->network;
    if (battle->network.titles == NULL) battle->network.titles = resources->data->title_names;
    if (battle->network.title_rules == NULL) battle->network.title_rules = resources->data->title_rules;
    actions = resources->network.inventory_actions;
    if (battle->network.status == NULL && actions != NULL && actions->state != NULL)
        battle->network.status = actions->state->status;
    if (battle->network.status == NULL) {
        battle->network = saved;
        return 0;
    }
    maximum = cg_primary_config_integer(resources->primary, "fevermax", 6);
    battle->network.maximum_fever_hours = maximum < 1 ? 1 : maximum;
    if (configuration != NULL) battle->returning = *configuration;
    if (battle->returning.characters == NULL) battle->returning.characters = resources->pools->characters;
    if (battle->returning.join_failed_message == NULL)
        battle->returning.join_failed_message = cg_localized_message_get(battle->network.messages, 669);
    if (!cg_battle_network_bind_return(&battle->network, &battle->returning)) {
        battle->network = saved;
        battle->returning = (cg_battle_return_context){0};
        return 0;
    }
    return 1;
}

int cg_game_resources_bind_battle(cg_game_resources *resources, const cg_game_service_context *service,
                                     const cg_battle_runtime_context *runtime,
                                     const cg_battle_encounter_create_context *creation)
{
    cg_game_battle_resources *battle;
    cg_game_pools *pools;
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    int pooled_enemies;
    size_t i;

    if (resources == NULL || service == NULL || runtime == NULL || creation == NULL ||
        resources->battle != NULL || resources->pools == NULL || !resources->network_initialized ||
        service->network != &resources->network || service->characters != resources->pools->characters ||
        service->data != resources->data || resources->network.battle_runtime != NULL ||
        resources->network.battle_encounter != NULL ||
        creation->encounters == NULL || runtime->finishes == NULL) return 0;
    pools = resources->pools;
    if (pools->battles == NULL || pools->battle_count == 0 ||
        (runtime->battles != NULL && runtime->battles != pools->battles) ||
        (runtime->count != 0 && runtime->count != pools->battle_count) ||
        (creation->battles != NULL && creation->battles != pools->battles) ||
        (creation->count != 0 && creation->count != pools->battle_count) ||
        (creation->cursor != NULL && creation->cursor != &pools->battle_cursor) ||
        creation->pooled != (pools->battle_items != NULL) ||
        (creation->start != NULL && creation->start->characters != NULL &&
            creation->start->characters != pools->characters) ||
        (runtime->characters != NULL && runtime->characters->characters != pools->characters) ||
        (runtime->actors != NULL && runtime->actors->characters != pools->characters)) return 0;
    characters = runtime->characters != NULL ? runtime->characters : &pools->battle_characters;
    actors = runtime->actors != NULL ? runtime->actors : &pools->battle_actors;
    pooled_enemies = characters == &pools->battle_characters || actors == &pools->battle_actors;
    if ((creation->start == NULL || creation->start->recalculate == NULL) &&
        (resources->network.inventory_actions == NULL || resources->network.inventory_actions->selection == NULL ||
         resources->network.inventory_actions->selection->calculation == NULL)) return 0;
    if (pooled_enemies && (pools->battle_enemies.entries == NULL ||
        pools->battle_enemies.shared_characters != pools->characters ||
        pools->battle_characters.context != &pools->battle_enemies ||
        pools->battle_actors.context != &pools->battle_enemies)) return 0;
    for (i = 0; i < pools->battle_count; ++i) {
        const cg_battle_normal_encounter_context *encounter = &creation->encounters[i];
        const cg_battle_finish_context *finish = &runtime->finishes[i];

        if (encounter->party == NULL || encounter->party->entry == NULL ||
            encounter->party->entry->battle != &pools->battles[i] ||
            encounter->party->entry->characters == NULL ||
            encounter->party->entry->characters->characters != pools->characters ||
            encounter->enemies == NULL || encounter->enemies->entry != encounter->party->entry ||
            encounter->success == NULL || encounter->success->presentation == NULL ||
            encounter->success->presentation->battle != &pools->battles[i] ||
            encounter->success->presentation->characters != pools->characters ||
            encounter->failure == NULL || encounter->failure->battles != pools->battles ||
            encounter->failure->battle_count != pools->battle_count ||
            encounter->failure->pooled_items != creation->pooled ||
            encounter->failure->exit == NULL || encounter->failure->exit->death == NULL ||
            encounter->failure->exit->items != pools->items ||
            encounter->failure->exit->death->battle != &pools->battles[i] ||
            encounter->failure->exit->death->characters == NULL ||
            encounter->failure->exit->death->characters->characters != pools->characters ||
            encounter->failure->exit->death->skills == NULL ||
            encounter->failure->exit->death->skills->actors != actors ||
            encounter->failure->maximum_items < 0 || encounter->failure->maximum_items > 28 ||
            finish->battles != pools->battles || finish->count != pools->battle_count ||
            finish->pooled != creation->pooled || finish->actors == NULL ||
            finish->actors->death == NULL || finish->actors->death->battle != &pools->battles[i] ||
            finish->actors->death->characters != characters || finish->exit == NULL ||
            finish->actors->death->skills == NULL || finish->actors->death->skills->actors != actors ||
            finish->maximum_items < 0 || finish->maximum_items > 28 ||
            finish->exit->items != pools->items ||
            finish->exit->death != finish->actors->death) return 0;
        if ((finish->rewards != NULL && finish->rewards->death != finish->actors->death) ||
            (finish->loot != NULL && (finish->loot->battle != &pools->battles[i] ||
                finish->loot->characters != characters || finish->loot->items != pools->items ||
                finish->loot->pooled != finish->pooled || finish->loot->maximum_items != finish->maximum_items))) return 0;
        if (finish->actors->grant != NULL) {
            const cg_battle_reward_grant_context *grant = finish->actors->grant;

            if (grant->player == NULL ||
                (grant->player->credit != NULL && grant->player->credit->characters != pools->characters) ||
                grant->pet == NULL ||
                (grant->pet->credit != NULL && grant->pet->credit->characters != pools->characters) ||
                grant->tail == NULL || grant->tail->death != finish->actors->death) return 0;
        }
        if (encounter->party->recalculate == NULL && (resources->network.inventory_actions == NULL ||
            resources->network.inventory_actions->selection == NULL ||
            resources->network.inventory_actions->selection->calculation == NULL ||
            resources->network.inventory_actions->selection->loyalty == NULL)) return 0;
        if (pooled_enemies && (encounter->enemies->generation == NULL ||
            encounter->enemies->generation->store != &pools->battle_enemies ||
            encounter->success->presentation->enemies != &pools->battle_enemies ||
            encounter->failure->enemies != &pools->battle_enemies ||
            finish->actors->enemies != &pools->battle_enemies)) return 0;
        if (runtime->initializations != NULL &&
            (runtime->initializations[i].battle != &pools->battles[i] ||
             runtime->initializations[i].characters != characters ||
             (runtime->initializations[i].position != NULL &&
                (runtime->initializations[i].position->roster != &pools->battles[i].roster ||
                 runtime->initializations[i].position->characters != characters)))) return 0;
        if (runtime->level_average_contexts != NULL) {
            const cg_battle_level_average_context *average = &runtime->level_average_contexts[i];

            if (average->battle != &pools->battles[i] || average->ai == NULL ||
                average->ai->battle != &pools->battles[i] || average->ai->characters != characters ||
                average->ai->actors != actors) return 0;
        }
        if (runtime->next_waves != NULL) {
            const cg_battle_next_wave_context *wave = &runtime->next_waves[i];

            if (wave->entry == NULL || wave->entry->battle != &pools->battles[i] ||
                wave->entry->characters != characters || wave->entry->actors != actors ||
                wave->generation == NULL || wave->generation->generation == NULL) return 0;
            if (pooled_enemies && wave->generation->store != &pools->battle_enemies) return 0;
        }
        if (runtime->command_cycles != NULL) {
            const cg_battle_command_cycle_context *cycle = &runtime->command_cycles[i];

            if (cycle->battles != pools->battles || cycle->battle_count != pools->battle_count ||
                cycle->scene == NULL || cycle->scene->battle != &pools->battles[i] ||
                cycle->player == NULL || cycle->finish == NULL ||
                cycle->scene->weapons == NULL || cycle->scene->weapons->characters != characters ||
                cycle->scene->weapons->actors != actors || cycle->maximum_items < 0 ||
                cycle->player->battle != &pools->battles[i] || cycle->player->skills == NULL ||
                cycle->player->skills->weapons != cycle->scene->weapons ||
                cycle->finish->characters != characters || cycle->finish->actors != actors ||
                cycle->finish->enemies != cycle->scene->enemies) return 0;
        }
    }
    battle = calloc(1, sizeof(*battle));
    if (battle == NULL) return 0;
    battle->resources = resources;
    if (pools->battle_count > SIZE_MAX / sizeof(*battle->encounters) ||
        pools->battle_count > SIZE_MAX / sizeof(*battle->parties) ||
        pools->battle_count > SIZE_MAX / sizeof(*battle->finishes)) {
        free_battle(battle);
        return 0;
    }
    battle->encounters = calloc(pools->battle_count, sizeof(*battle->encounters));
    battle->parties = calloc(pools->battle_count, sizeof(*battle->parties));
    battle->finishes = calloc(pools->battle_count, sizeof(*battle->finishes));
    if (battle->encounters == NULL || battle->parties == NULL || battle->finishes == NULL) {
        free_battle(battle);
        return 0;
    }
    for (i = 0; i < pools->battle_count; ++i) {
        cg_game_battle_party_resources *party = &battle->parties[i];

        battle->finishes[i] = runtime->finishes[i];
        if (runtime->finishes[i].rewards != NULL) {
            party->rewards = *runtime->finishes[i].rewards;
            if (party->rewards.party_rates == NULL) {
                if (!cg_primary_config_party_experience_rates(resources->primary, party->party_rates)) {
                    free_battle(battle);
                    return 0;
                }
                party->rewards.party_rates = party->party_rates;
            }
            if (party->rewards.experience_rate < 1) {
                int32_t rate = cg_primary_config_integer(resources->primary, "baseexprate", 1);

                party->rewards.experience_rate = rate < 1 ? 1 : rate;
            }
            battle->finishes[i].rewards = &party->rewards;
        }
        if (runtime->finishes[i].loot != NULL) {
            party->loot = *runtime->finishes[i].loot;
            battle->finishes[i].loot = &party->loot;
        }
        party->finish_actor = *runtime->finishes[i].actors;
        party->death = *party->finish_actor.death;
        if (party->death.fame == NULL) party->death.fame = &pools->fame;
        party->finish_actor.death = &party->death;
        if (battle->finishes[i].rewards != NULL) party->rewards.death = &party->death;
        battle->finishes[i].actors = &party->finish_actor;
        if (party->finish_actor.grant != NULL) {
            party->grant = *party->finish_actor.grant;
            party->reward_player = *party->grant.player;
            party->reward_pet = *party->grant.pet;
            if (party->reward_player.credit == NULL || party->reward_pet.credit == NULL) {
                if (resources->data == NULL) {
                    free_battle(battle);
                    return 0;
                }
                party->credit.characters = pools->characters;
                party->credit.custom_party_rates = resources->data->use_party_experience;
                if (party->credit.custom_party_rates == 1) {
                    for (int member = 1; member <= 5; ++member) {
                        for (int role = 0; role < 2; ++role) {
                            int rate;

                            if (!cg_party_experience_rate(resources->data->party_experience, 1,
                                member, role == 0, &rate)) {
                                free_battle(battle);
                                return 0;
                            }
                            party->credit_rates[(member - 1) * 2 + role] = rate;
                        }
                    }
                    party->credit.party_rates = party->credit_rates;
                }
                if (party->reward_player.credit == NULL) party->reward_player.credit = &party->credit;
                if (party->reward_pet.credit == NULL) party->reward_pet.credit = &party->credit;
            }
            if (party->reward_player.growth == NULL || party->reward_pet.growth == NULL) {
                int32_t value;

                if (resources->data == NULL) {
                    free_battle(battle);
                    return 0;
                }
                party->growth.experience = resources->data->experience;
                party->growth.use_custom = resources->data->use_experience;
                value = cg_primary_config_integer(resources->primary, "maxlevel", 130);
                party->growth.maximum_level = value < 1 ? 1 : value;
                value = cg_primary_config_integer(resources->primary, "charuppoint", 4);
                party->growth.character_points = value < 1 ? 1 : value;
                value = cg_primary_config_integer(resources->primary, "petuppoint", 1);
                party->growth.pet_points = value < 1 ? 1 : value;
                value = cg_primary_config_integer(resources->primary, "maxallocpoint", 63);
                party->growth.maximum_allocation = value < 0 ? 63 : value;
                party->growth.random = pools->item_factory.random;
                party->growth.random_context = pools->item_factory.random_context;
                if (party->reward_player.growth == NULL) party->reward_player.growth = &party->growth;
                if (party->reward_pet.growth == NULL) party->reward_pet.growth = &party->growth;
            }
            party->reward_tail = *party->grant.tail;
            party->reward_tail.death = &party->death;
            if (party->reward_tail.passive == NULL && resources->data != NULL && resources->data->skills != NULL)
                party->reward_tail.passive = resources->data->skills->passive;
            if (party->reward_tail.experience == NULL && runtime->executions != NULL)
                party->reward_tail.experience = runtime->executions[i].experience;
            if (party->reward_tail.loot != NULL) {
                party->reward_loot = *party->reward_tail.loot;
                if (party->reward_loot.display != NULL) party->loot_display = *party->reward_loot.display;
                party->reward_loot.display = &party->loot_display;
                if (runtime->finishes[i].loot != NULL && party->reward_loot.loot == runtime->finishes[i].loot)
                    party->reward_loot.loot = &party->loot;
                party->reward_tail.loot = &party->reward_loot;
            }
            party->grant.player = &party->reward_player;
            party->grant.pet = &party->reward_pet;
            party->grant.tail = &party->reward_tail;
            party->finish_actor.grant = &party->grant;
        }
        party->base_exit = runtime->finishes[i].exit;
        party->exit = *party->base_exit;
        party->exit.death = &party->death;
        battle->finishes[i].exit = &party->exit;
        if (battle->finishes[i].speed_check == NULL) {
            battle->finishes[i].speed_check = cg_battle_network_finish_speed;
            battle->finishes[i].context = &battle->network;
        }
        battle->encounters[i] = creation->encounters[i];
        party->battle = battle;
        party->base = *creation->encounters[i].party;
        party->configuration = party->base;
        party->entry = *party->base.entry;
        party->configuration.entry = &party->entry;
        party->enemies = *creation->encounters[i].enemies;
        party->enemies.entry = &party->entry;
        battle->encounters[i].enemies = &party->enemies;
        party->configuration.flush = battle_party_flush;
        party->configuration.recalculate = battle_party_recalculate;
        party->configuration.context = party;
        battle->encounters[i].party = &party->configuration;
        party->base_success = *creation->encounters[i].success;
        party->success = party->base_success;
        party->success.connected = battle_encounter_connected;
        party->success.notify = battle_encounter_notify;
        party->success.refresh_image = battle_encounter_refresh;
        party->success.clear_effect = battle_encounter_clear_effect;
        party->success.entered = battle_encounter_entered;
        party->success.bind_items = battle_encounter_bind_items;
        party->success.context = party;
        battle->encounters[i].success = &party->success;
        party->base_failure = *creation->encounters[i].failure;
        party->failure = party->base_failure;
        party->failure_exit = *party->base_failure.exit;
        if (party->failure_exit.death == runtime->finishes[i].actors->death)
            party->failure_exit.death = &party->death;
        else {
            party->failure_death = *party->failure_exit.death;
            if (party->failure_death.fame == NULL) party->failure_death.fame = &pools->fame;
            party->failure_exit.death = &party->failure_death;
        }
        party->failure.exit = &party->failure_exit;
        party->failure.notify = battle_failure_notify;
        party->failure.context = party;
        battle->encounters[i].failure = &party->failure;
    }
    if (runtime->level_average_contexts != NULL) {
        if (pools->battle_count > SIZE_MAX / sizeof(*battle->levels)) {
            free_battle(battle);
            return 0;
        }
        battle->levels = malloc(pools->battle_count * sizeof(*battle->levels));
        if (battle->levels == NULL) {
            free_battle(battle);
            return 0;
        }
        memcpy(battle->levels, runtime->level_average_contexts, pools->battle_count * sizeof(*battle->levels));
    }
    if (runtime->next_waves != NULL) {
        if (pools->battle_count > SIZE_MAX / sizeof(*battle->waves)) {
            free_battle(battle);
            return 0;
        }
        battle->waves = calloc(pools->battle_count, sizeof(*battle->waves));
        if (battle->waves == NULL) {
            free_battle(battle);
            return 0;
        }
        for (i = 0; i < pools->battle_count; ++i) {
            battle->waves[i] = runtime->next_waves[i];
            battle->parties[i].wave_entry = *runtime->next_waves[i].entry;
            battle->waves[i].entry = &battle->parties[i].wave_entry;
        }
    }
    if (runtime->command_cycles != NULL) {
        if (pools->battle_count > SIZE_MAX / sizeof(*battle->cycles)) {
            free_battle(battle);
            return 0;
        }
        battle->cycles = calloc(pools->battle_count, sizeof(*battle->cycles));
        if (battle->cycles == NULL) {
            free_battle(battle);
            return 0;
        }
        for (i = 0; i < pools->battle_count; ++i) {
            cg_game_battle_party_resources *party = &battle->parties[i];

            battle->cycles[i] = runtime->command_cycles[i];
            party->scene = *runtime->command_cycles[i].scene;
            party->player = *runtime->command_cycles[i].player;
            party->command_finish = *runtime->command_cycles[i].finish;
            battle->cycles[i].scene = &party->scene;
            battle->cycles[i].player = &party->player;
            battle->cycles[i].finish = &party->command_finish;
        }
    }
    if (runtime->initializations != NULL) {
        if (pools->battle_count > SIZE_MAX / sizeof(*battle->initializations) ||
            pools->battle_count > SIZE_MAX / sizeof(*battle->positions)) {
            free_battle(battle);
            return 0;
        }
        battle->initializations = calloc(pools->battle_count, sizeof(*battle->initializations));
        battle->positions = calloc(pools->battle_count, sizeof(*battle->positions));
        if (battle->initializations == NULL || battle->positions == NULL) {
            free_battle(battle);
            return 0;
        }
        for (i = 0; i < pools->battle_count; ++i) {
            battle->initializations[i] = runtime->initializations[i];
            if (battle->initializations[i].random == NULL) {
                if (battle->initializations[i].random_context != NULL || pools->item_factory.random == NULL) {
                    free_battle(battle);
                    return 0;
                }
                battle->initializations[i].random = pools->item_factory.random;
                battle->initializations[i].random_context = pools->item_factory.random_context;
            }
            if (runtime->initializations[i].position != NULL) {
                battle->positions[i] = *runtime->initializations[i].position;
                battle->initializations[i].position = &battle->positions[i];
            }
        }
    }
    if (runtime->executions != NULL) {
        if (pools->battle_count > SIZE_MAX / sizeof(*battle->executions) ||
            pools->battle_count > SIZE_MAX / sizeof(*battle->turns) ||
            pools->battle_count > SIZE_MAX / sizeof(*battle->finalizations)) {
            free_battle(battle);
            return 0;
        }
        battle->executions = calloc(pools->battle_count, sizeof(*battle->executions));
        battle->turns = calloc(pools->battle_count, sizeof(*battle->turns));
        battle->finalizations = calloc(pools->battle_count, sizeof(*battle->finalizations));
        if (battle->executions == NULL || battle->turns == NULL || battle->finalizations == NULL) {
            free_battle(battle);
            return 0;
        }
        for (i = 0; i < pools->battle_count; ++i) {
            const cg_battle_dispatch_execution_context *execution = &runtime->executions[i];

            if (execution->order == NULL || execution->result == NULL ||
                execution->turn == NULL || execution->turn->collection == NULL || execution->turn->step == NULL ||
                execution->turn->step->dispatch == NULL ||
                execution->turn->step->dispatch->battle != &pools->battles[i] ||
                execution->turn->step->dispatch->characters != characters ||
                execution->turn->step->dispatch->actors != actors ||
                execution->turn->step->open == NULL || execution->turn->step->open->begin == NULL ||
                execution->turn->step->open->begin->action == NULL ||
                execution->turn->step->open->begin->action->battle != &pools->battles[i] ||
                execution->turn->step->open->begin->action->targets == NULL ||
                execution->turn->step->open->begin->action->targets->characters != characters ||
                execution->turn->step->open->begin->action->targets->actors != actors ||
                execution->turn->step->dispatch->output != execution->turn->step->open->begin->action->output ||
                execution->turn->step->dispatch->action_factor == NULL ||
                execution->turn->step->dispatch->action_factor != execution->turn->step->open->begin->action_factor ||
                execution->turn->step->dispatch->charge_actor == NULL ||
                execution->turn->step->dispatch->close_action == NULL ||
                (execution->turn->step->dispatch->physical != NULL &&
                    (execution->turn->step->dispatch->physical->groups == NULL ||
                     execution->turn->step->dispatch->physical->groups->started !=
                        execution->turn->step->dispatch->close_action)) ||
                execution->turn->step->finish == NULL || execution->fever == NULL ||
                execution->turn->step->hit_counts == NULL ||
                execution->turn->step->finish->hit_counts != execution->turn->step->hit_counts ||
                execution->turn->step->finish->position_counts == NULL ||
                execution->turn->step->finish->position_counts == execution->turn->step->hit_counts ||
                execution->turn->step->close == NULL || execution->turn->step->close->workspace == NULL ||
                execution->turn->step->finish->fever != execution->fever ||
                execution->turn->step->finish->action != execution->turn->step->open->begin->action ||
                execution->fever->action != execution->turn->step->finish->action ||
                execution->turn->step->finish->action->experience != execution->experience ||
                execution->turn->finalize == NULL ||
                execution->turn->finalize->end == NULL || execution->turn->finalize->end->treatment == NULL ||
                execution->turn->finalize->end->treatment->fever != execution->fever ||
                execution->turn->finalize->end->riding != execution->turn->step->finish->riding ||
                execution->turn->finalize->end->position_counts != execution->turn->step->finish->position_counts ||
                execution->turn->finalize->ai == NULL ||
                execution->turn->finalize->ai->battle != &pools->battles[i] ||
                execution->turn->finalize->ai->characters != characters ||
                execution->turn->finalize->talk == NULL ||
                execution->turn->finalize->talk->output != execution->turn->step->finish->action->output ||
                execution->turn->finalize->flush == NULL ||
                execution->turn->finalize->flush != execution->turn->step->open->flush ||
                execution->turn->finalize->flush_context != execution->turn->step->open->context ||
                execution->turn->finalize->flush != execution->turn->step->finish->flush ||
                execution->turn->finalize->flush_context != execution->turn->step->finish->context ||
                execution->turn->finalize->flush != execution->turn->step->close->flush ||
                execution->turn->finalize->flush_context != execution->turn->step->close->context ||
                execution->time_mirror != NULL ||
                (execution->turn->finalize->runtime != NULL && execution->turn->finalize->runtime != runtime)) {
                free_battle(battle);
                return 0;
            }
            battle->executions[i] = *execution;
            battle->executions[i].time_mirror = &runtime->executions[i].current_time;
            battle->turns[i] = *execution->turn;
            battle->parties[i].step = *execution->turn->step;
            battle->parties[i].dispatch = *execution->turn->step->dispatch;
            if (!battle_copy_physical(&battle->parties[i], execution->turn->step->dispatch) ||
                !battle_copy_support(&battle->parties[i], execution->turn->step->dispatch, pools, &runtime->finishes[i],
                    execution->turn->step->open->begin->action) ||
                !battle_copy_heal(&battle->parties[i], execution->turn->step->dispatch, pools,
                    execution->turn->step->open->begin->action) ||
                !battle_copy_magic(&battle->parties[i], execution->turn->step->dispatch, pools, &runtime->finishes[i],
                    execution->turn->step->open->begin->action)) {
                free_battle(battle);
                return 0;
            }
            if (battle->parties[i].dispatch.support != NULL) {
                cg_game_battle_party_resources *party = &battle->parties[i];
                cg_game_battle_support_resources *support = &party->support;

                if (support->targets.ranged == NULL && support->targets.weapons == NULL)
                    support->targets.weapons = execution->turn->finalize->ai;
                if (party->dispatch.erosion != NULL && support->erosion.hit_counts == NULL)
                    support->erosion.hit_counts = execution->turn->step->hit_counts;
                if (party->dispatch.banish != NULL) {
                    if (support->banish.hit_counts == NULL) support->banish.hit_counts = execution->turn->step->hit_counts;
                    if (support->banish.ai == NULL) support->banish.ai = execution->turn->finalize->ai;
                    if (support->banish.talk == NULL) support->banish.talk = execution->turn->finalize->talk;
                }
                if ((party->dispatch.erosion != NULL && support->erosion.hit_counts != execution->turn->step->hit_counts) ||
                    (party->dispatch.banish != NULL && support->banish.hit_counts != execution->turn->step->hit_counts)) {
                    free_battle(battle);
                    return 0;
                }
            }
            if (battle->parties[i].dispatch.magic != NULL) {
                cg_game_battle_party_resources *party = &battle->parties[i];
                cg_battle_magic_execution_context *magic = &party->magic;

                if (party->dispatch.physical != NULL) {
                    const cg_battle_magic_execution_context *original = execution->turn->step->dispatch->magic;
                    cg_battle_physical_resolution_context *resolutions[2] = {
                        &party->physical_resolution, &party->physical_secondary_resolution
                    };
                    size_t j;

                    for (j = 0; j < 2; ++j) {
                        if (original->death != NULL && resolutions[j]->death == original->death)
                            resolutions[j]->death = &party->magic_resolution;
                        if (original->notifications != NULL && resolutions[j]->notifications == original->notifications)
                            resolutions[j]->notifications = &party->magic_notifications;
                    }
                    if (original->death != NULL && party->physical_counter.death == original->death)
                        party->physical_counter.death = &party->magic_resolution;
                    if (original->notifications != NULL && party->physical_counter.notifications == original->notifications)
                        party->physical_counter.notifications = &party->magic_notifications;
                }
                if (party->dispatch.support != NULL) {
                    const cg_battle_magic_execution_context *original = execution->turn->step->dispatch->magic;
                    cg_game_battle_support_resources *support = &party->support;
                    cg_battle_sacrifice_context *sacrifices[3] = {
                        &support->sacrifice, &support->random_death, &support->random_damage_death
                    };
                    size_t j;

                    if (original->death != NULL && support->forced_death.death == original->death)
                        support->forced_death.death = &party->magic_resolution;
                    if (original->notifications != NULL && support->forced_death.notifications == original->notifications)
                        support->forced_death.notifications = &party->magic_notifications;
                    if (original->death != NULL && support->instant.death == original->death)
                        support->instant.death = &party->magic_resolution;
                    if (original->notifications != NULL && support->instant.notifications == original->notifications)
                        support->instant.notifications = &party->magic_notifications;
                    if (original->death != NULL) {
                        if (party->dispatch.banish != NULL && support->banish.fly == NULL)
                            support->banish.fly = party->magic_resolution.fly;
                        if (original->death->fly != NULL && support->banish.fly == original->death->fly)
                            support->banish.fly = party->magic_resolution.fly;
                        if (original->death->exit != NULL && support->banish.exit == original->death->exit)
                            support->banish.exit = party->magic_resolution.exit;
                        if (original->death->exit != NULL && support->random_effect.exit == original->death->exit)
                            support->random_effect.exit = party->magic_resolution.exit;
                    }
                    if (original->equipment != NULL) {
                        const cg_battle_magic_equipment_context *equipment = original->equipment;
                        cg_battle_sacrifice_damage_context *damages[3] = {
                            &support->sacrifice_damage, &support->direct_damage, &support->random_damage
                        };

                        if (party->dispatch.erosion != NULL && support->erosion.equipment == NULL)
                            support->erosion.equipment = party->magic_equipment.aftermath;
                        if (equipment->aftermath != NULL && support->erosion.equipment == equipment->aftermath)
                            support->erosion.equipment = party->magic_equipment.aftermath;
                        for (j = 0; j < 3; ++j) {
                            if (damages[j]->wear == NULL) damages[j]->wear = party->magic_equipment.wear;
                            if (damages[j]->floors == NULL) damages[j]->floors = party->magic_equipment.floors;
                            if (damages[j]->hints == NULL) damages[j]->hints = party->magic_equipment.hints;
                            if (damages[j]->protection == NULL) damages[j]->protection = party->magic_equipment.protection;
                            if (damages[j]->types == NULL) damages[j]->types = party->magic_equipment.flags;
                            if (damages[j]->aftermath == NULL) damages[j]->aftermath = party->magic_equipment.aftermath;
                            if (equipment->wear != NULL && damages[j]->wear == equipment->wear)
                                damages[j]->wear = party->magic_equipment.wear;
                            if (equipment->floors != NULL && damages[j]->floors == equipment->floors)
                                damages[j]->floors = party->magic_equipment.floors;
                            if (equipment->hints != NULL && damages[j]->hints == equipment->hints)
                                damages[j]->hints = party->magic_equipment.hints;
                            if (equipment->protection != NULL && damages[j]->protection == equipment->protection)
                                damages[j]->protection = party->magic_equipment.protection;
                            if (equipment->flags != NULL && damages[j]->types == equipment->flags)
                                damages[j]->types = party->magic_equipment.flags;
                            if (equipment->aftermath != NULL && damages[j]->aftermath == equipment->aftermath)
                                damages[j]->aftermath = party->magic_equipment.aftermath;
                        }
                    }
                    for (j = 0; j < 3; ++j) {
                        if (original->death != NULL && sacrifices[j]->death == original->death)
                            sacrifices[j]->death = &party->magic_resolution;
                        if (original->notifications != NULL && sacrifices[j]->notifications == original->notifications)
                            sacrifices[j]->notifications = &party->magic_notifications;
                    }
                }
                if (party->magic_resolution.ai == NULL) party->magic_resolution.ai = execution->turn->finalize->ai;
                if (party->magic_resolution.talk == NULL) party->magic_resolution.talk = execution->turn->finalize->talk;
                if (party->magic_calculation.ai == NULL) party->magic_calculation.ai = party->magic_resolution.ai;
                if (party->magic_targets.ranged == NULL && party->magic_targets.weapons == NULL)
                    party->magic_targets.weapons = party->magic_calculation.ai;
                if (party->magic_calculation.position_values == NULL)
                    party->magic_calculation.position_values = execution->turn->step->hit_counts;
                if (party->magic_calculation.position_values != execution->turn->step->hit_counts) {
                    free_battle(battle);
                    return 0;
                }
                if (party->magic_calculation.tribes != NULL)
                    party->magic_tribes = *party->magic_calculation.tribes;
                else party->magic_tribes.characters = pools->characters;
                if (party->magic_tribes.bases == NULL && resources->data->enemies != NULL)
                    party->magic_tribes.bases = resources->data->enemies->bases;
                if (party->magic_tribes.jobs == NULL && resources->data->skills != NULL)
                    party->magic_tribes.jobs = resources->data->skills->jobs;
                if (party->magic_tribes.characters != pools->characters || party->magic_tribes.bases == NULL ||
                    party->magic_tribes.jobs == NULL ||
                    (party->magic_tribes.count != 0 && party->magic_tribes.extended == NULL)) {
                    free_battle(battle);
                    return 0;
                }
                party->magic_calculation.tribes = &party->magic_tribes;
                if (party->magic_resolution.ai->battle != party->magic_start.battle ||
                    party->magic_resolution.ai->characters != characters || party->magic_resolution.ai->actors != actors ||
                    party->magic_resolution.talk->output != party->magic_start.output ||
                    party->magic_calculation.ai->battle != party->magic_start.battle ||
                    party->magic_calculation.ai->characters != characters || party->magic_calculation.ai->actors != actors) {
                    free_battle(battle);
                    return 0;
                }
                if (magic->experience == NULL) magic->experience = execution->experience;
                if (magic->experience != execution->experience ||
                    (magic->experience != NULL && magic->experience->skills != battle->parties[i].magic_start.skills)) {
                    free_battle(battle);
                    return 0;
                }
            }
            if (battle->parties[i].dispatch.physical != NULL) {
                cg_game_battle_party_resources *party = &battle->parties[i];
                const cg_battle_physical_actor_context *actors = party->physical_preparation.calculation->actors;

                if (party->physical.experience == NULL) party->physical.experience = execution->experience;
                if (actors == NULL || (party->physical.experience != NULL &&
                    party->physical.experience->skills != actors->skills)) {
                    free_battle(battle);
                    return 0;
                }
            }
            if (battle->parties[i].dispatch.heal != NULL) {
                cg_battle_heal_execution_context *heal = &battle->parties[i].heal;

                if (heal->targets == &battle->parties[i].heal_targets &&
                    battle->parties[i].heal_targets.ranged == NULL && battle->parties[i].heal_targets.weapons == NULL)
                    battle->parties[i].heal_targets.weapons = execution->turn->finalize->ai;

                if (heal->experience == NULL) heal->experience = execution->experience;
                if (heal->experience != execution->experience ||
                    (heal->experience != NULL && heal->experience->skills != heal->skills)) {
                    free_battle(battle);
                    return 0;
                }
            }
            if (battle->parties[i].dispatch.support != NULL) {
                cg_battle_support_context *support = &battle->parties[i].support.command;

                if (support->experience == NULL) support->experience = execution->experience;
                if (support->experience != execution->experience ||
                    (support->experience != NULL && support->experience->skills != support->skills)) {
                    free_battle(battle);
                    return 0;
                }
            }
            battle->parties[i].open = *execution->turn->step->open;
            battle->parties[i].begin = *execution->turn->step->open->begin;
            battle->parties[i].action_finish = *execution->turn->step->finish;
            battle->parties[i].close = *execution->turn->step->close;
            battle->parties[i].open.begin = &battle->parties[i].begin;
            battle->parties[i].step.open = &battle->parties[i].open;
            battle->parties[i].step.finish = &battle->parties[i].action_finish;
            battle->parties[i].step.close = &battle->parties[i].close;
            battle->parties[i].step.dispatch = &battle->parties[i].dispatch;
            battle->turns[i].step = &battle->parties[i].step;
            battle->finalizations[i] = *execution->turn->finalize;
            battle->finalizations[i].runtime = &battle->runtime;
            battle->turns[i].finalize = &battle->finalizations[i];
            battle->executions[i].turn = &battle->turns[i];
        }
    }
    battle->runtime = *runtime;
    battle->runtime.enemy_pool = &pools->enemy_access;
    battle->runtime.finishes = battle->finishes;
    if (battle->levels != NULL) battle->runtime.level_average_contexts = battle->levels;
    if (battle->waves != NULL) battle->runtime.next_waves = battle->waves;
    if (battle->cycles != NULL) battle->runtime.command_cycles = battle->cycles;
    if (battle->initializations != NULL) battle->runtime.initializations = battle->initializations;
    if (battle->executions != NULL) battle->runtime.executions = battle->executions;
    battle->runtime.battles = pools->battles;
    battle->runtime.count = pools->battle_count;
    if (battle->runtime.characters == NULL) battle->runtime.characters = &pools->battle_characters;
    if (battle->runtime.actors == NULL) battle->runtime.actors = &pools->battle_actors;
    if (battle->runtime.enemy_ai == NULL && battle->runtime.enemy_commands == NULL) {
        if (resources->data == NULL || resources->data->enemies == NULL || resources->data->skills == NULL ||
            resources->data->enemies->bases == NULL || resources->data->enemies->ai == NULL ||
            resources->data->skills->techs == NULL || resources->data->skills->skills == NULL ||
            pools->battle_enemies.entries == NULL || pools->item_factory.random == NULL ||
            characters != &pools->battle_characters || actors != &pools->battle_actors ||
            pools->battle_ai.context != &pools->battle_enemies) {
            free_battle(battle);
            return 0;
        }
        battle->enemy_commands.actors = pools->battle_ai;
        battle->enemy_commands.actors.bases = resources->data->enemies->bases;
        battle->enemy_commands.tactics = resources->data->enemies->ai;
        battle->enemy_commands.techs = resources->data->skills->techs;
        battle->enemy_commands.skills = resources->data->skills->skills;
        battle->enemy_commands.random = pools->item_factory.random;
        battle->enemy_commands.random_context = pools->item_factory.random_context;
        battle->runtime.enemy_ai = &battle->enemy_commands;
    }
    if (!cg_battle_runtime_poll_ready(&battle->runtime)) {
        free_battle(battle);
        return 0;
    }
    battle->creation = *creation;
    battle->creation.encounters = battle->encounters;
    battle->creation.battles = pools->battles;
    battle->creation.count = pools->battle_count;
    battle->creation.cursor = &pools->battle_cursor;
    if (creation->start != NULL) battle->base_start = *creation->start;
    battle->start = battle->base_start;
    battle->start.characters = pools->characters;
    battle->start.recalculate = battle_start_recalculate;
    battle->start.map_updated = battle_start_map_updated;
    battle->start.busy = battle_start_busy;
    battle->start.context = battle;
    battle->creation.start = &battle->start;
    resources->battle = battle;
    resources->network.battle_runtime = &battle->runtime;
    resources->network.battle_encounter = &battle->creation;
    return 1;
}
