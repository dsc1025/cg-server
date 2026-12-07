#include "startup_battle.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cg_battle_entry_context entry;
    cg_battle_party_entry_context party;
    cg_battle_encounter_enemies_context enemies;
    cg_battle_encounter_presentation_context presentation;
    cg_battle_encounter_success_context success;
    cg_battle_encounter_success_context watch_success;
    cg_battle_encounter_success_context duel_success;
    cg_battle_encounter_failure_context failure;
    cg_battle_skill_context skills;
    cg_battle_death_context death;
    cg_battle_exit_context exit;
    cg_battle_finish_actor_context actors;
    cg_battle_reward_player_context player_reward;
    cg_battle_reward_pet_context pet_reward;
    cg_battle_reward_tail_context reward_tail;
    cg_battle_reward_grant_context grant;
    cg_battle_reward_context rewards;
    cg_battle_loot_context loot;
    cg_battle_loot_reward_context loot_reward;
    cg_battle_ai_context weapons;
    cg_battle_enemy_command_context enemy_commands;
    cg_battle_target_context targets;
    cg_battle_status_context status;
    cg_battle_actor_speed_context speed;
    cg_battle_enemy_speed_access enemy_speed;
    cg_battle_turn_context collection;
    cg_battle_turn_order order;
    cg_battle_turn_workspace workspace;
    cg_battle_position_context position;
    cg_battle_equipment_flag_context equipment;
    cg_battle_command_skill_context command_skills;
    cg_battle_command_player_context player;
    cg_battle_command_finish_context command_finish;
    cg_battle_scene_context scene;
    cg_battle_talk_context talk;
    cg_battle_action_context action;
    cg_battle_action_begin_context begin;
    cg_battle_pet_obedience_context obedience;
    cg_battle_action_open_context open;
    cg_battle_action_fever_context fever;
    cg_battle_action_secondary_context secondary;
    cg_battle_action_treatment_context treatment;
    cg_battle_action_end_context end;
    cg_battle_action_finish_context finish;
    cg_battle_action_close_context close;
    cg_battle_clear_side_context clear;
    cg_battle_dispatch_context dispatch;
    cg_battle_escape_item_context escape_item;
    cg_battle_escape_decision_context escape_decision;
    cg_battle_network_escape_context escape_binding;
    cg_battle_escape_execution_context escape;
    cg_battle_escape_execution_result escape_result;
    cg_battle_equipment_change_context equipment_change;
    cg_battle_equipment_change_result equipment_change_result;
    cg_character_item_activation_context item_activation;
    cg_battle_item_command_context item;
    cg_character_item_consumption_context projectile_consumption;
    cg_character_item_consumption_context capture_consumption;
    cg_battle_capture_context capture;
    cg_battle_capture_execution_context capture_execution;
    cg_battle_capture_execution_result capture_result;
    cg_battle_pet_change_result pet_change_result;
    cg_battle_steal_start_context extort_start;
    cg_battle_extort_context extort;
    cg_battle_extort_result extort_result;
    cg_battle_steal_execution_context steal;
    cg_battle_steal_notifications steal_notifications;
    cg_battle_steal_command_result steal_result;
    cg_battle_sabotage_command_context sabotage;
    cg_battle_sabotage_context sabotage_equipment;
    cg_battle_equipment_removal_context sabotage_removal;
    cg_battle_equipment_snapshot_context sabotage_snapshot;
    cg_battle_dispatch_step_context step;
    cg_battle_dispatch_finalize_context finalize;
    cg_battle_dispatch_turn_context turn;
    cg_battle_dispatch_turn_result turn_result;
    cg_battle_skill_experience_context experience;
    cg_battle_network_skill_experience_context experience_binding;
    cg_character_judge_prepare_context riding_prepare;
    cg_character_judge_execution_context riding_experience;
    cg_battle_network_riding_experience_context riding_experience_binding;
    cg_battle_heal_execution_context heal;
    cg_battle_magic_execution_context magic;
    cg_battle_support_context support;
    cg_battle_status_application_context application;
    cg_battle_substitute_context substitute;
    cg_battle_erosion_context erosion;
    cg_battle_banish_context banish;
    cg_battle_status_skill_context status_skill;
    cg_battle_cure_context cure;
    cg_battle_forced_death_context forced_death;
    cg_battle_sacrifice_context sacrifice;
    cg_battle_sacrifice_damage_context sacrifice_damage;
    cg_battle_random_sacrifice_context random_sacrifice;
    cg_battle_revive_context revive;
    cg_battle_reverse_context reverse;
    cg_battle_instant_context instant;
    cg_battle_aid_context aid;
    cg_battle_aid_context surgery;
    cg_battle_summon_context summon;
    cg_battle_enemy_summon_finish_context summon_finish;
    cg_battle_random_effect_context random_effect;
    cg_battle_riding_cleanup_context riding;
    cg_battle_riding_mount_context mount;
    cg_battle_guardian_appearance_context guardian_appearance;
    cg_battle_guild_context guild;
    cg_battle_guild_source_context guild_source;
    cg_battle_dispatch_guardian_context guardians;
    cg_battle_direct_death_context direct_death;
    cg_battle_direct_death_result direct_death_result;
    cg_battle_aid_result aid_result;
    cg_battle_aid_result surgery_result;
    cg_battle_instant_result instant_result;
    cg_battle_chance_result chance_result;
    cg_battle_chance_result mark_result;
    int32_t scratch[12][20];
    int revived_positions[41];
    cg_battle_physical_actor_context physical_actors;
    cg_battle_strike_context strike;
    cg_battle_tribe_context tribes;
    cg_battle_cover_context cover;
    cg_battle_physical_calculation_context physical_calculation;
    cg_battle_equipment_attack_count_context attack_count;
    cg_battle_physical_preparation_context preparation;
    cg_battle_physical_preparation_result prepared;
    cg_battle_physical_header_context header;
    cg_battle_hit_context gates;
    cg_battle_injury_context injury;
    cg_battle_physical_hit_execution_context hit;
    cg_battle_settlement_context settlement;
    cg_battle_death_resolution_context resolution;
    cg_battle_magic_death_notifications death_notifications;
    cg_battle_magic_equipment_context magic_equipment;
    cg_battle_physical_equipment_context physical_equipment;
    cg_battle_physical_resolution_context physical_resolution;
    cg_battle_physical_finish_context physical_finish;
    cg_battle_physical_execution_context physical_execution;
    cg_battle_physical_retry_context retry;
    cg_battle_physical_groups_context groups;
    cg_battle_physical_counter_execution_context counter;
    cg_battle_physical_collateral_execution_context collateral;
    cg_battle_physical_command_tail_context tail;
    cg_battle_dispatch_physical_context physical;
    cg_battle_physical_command_attacks_result physical_result;
    cg_battle_combination_members_context combination_members;
    cg_battle_combination_execution_context combination_execution;
    cg_battle_dispatch_combination_context combination;
    int fame_accepted;
    int started;
    int32_t physical_scratch;
    int32_t dodge_rate;
    int32_t weather_base;
    cg_battle_output output;
    cg_battle_output deferred;
    cg_battle_output transcript;
    cg_battle_output_flush_context flush;
    cg_battle_dispatch_queued_action queued[20];
    int queued_count;
    int updates[20];
    int update_count;
    int secondary_positions[20];
    int secondary_count;
    int modifier_positions[20];
    int modifier_count;
    int32_t hit_counts[20];
    int32_t position_counts[20];
    float action_factor;
    float secondary_factor;
    int weather;
    int animation;
    int charge_actor;
    uint32_t current_time;
} startup_battle_slot;

struct cg_startup_battle {
    cg_game_resources *resources;
    size_t count;
    startup_battle_slot *slots;
    cg_battle_normal_encounter_context *encounters;
    cg_battle_finish_context *finishes;
    cg_battle_initialization_context *initializations;
    cg_battle_command_cycle_context *cycles;
    cg_battle_level_average_context *levels;
    cg_battle_next_wave_context *waves;
    cg_battle_dispatch_execution_context *executions;
    int32_t *skill_divisors;
    float *randomshot_damage;
    size_t randomshot_count;
    int32_t doctors[512];
    size_t doctor_count;
    int32_t nurses[512];
    size_t nurse_count;
    cg_map_duel_policy duel_policy;
    int duel_floors[100];
    cg_battle_equipment_floor_context equipment_floors;
    int32_t equipment_floor_numbers[100];
    int32_t watch_floors[512];
    size_t watch_floor_count;
    cg_battle_network_context network;
    cg_character_party_leave_context party_leave;
    cg_login_party_leave_binding party_leave_binding;
    cg_battle_capture_config capture_config;
    cg_battle_capture_context capture_defaults;
    cg_battle_runtime_context runtime;
    cg_battle_encounter_create_context creation;
    cg_battle_normal_encounter_context *watch_encounters;
    cg_battle_normal_encounter_context *duel_encounters;
    cg_battle_encounter_create_context watch_creation;
    cg_battle_encounter_create_context duel_creation;
    cg_battle_watch_create_context watch;
    cg_battle_duel_create_context duel;
    cg_battle_network_duel_menu_context menu;
    cg_battle_network_duel_request_context duel_request;
    cg_battle_network_watch_window_context watch_window;
    int (*window_callback)(void *, int, int, int, const char *);
    int (*nearby_callback)(void *, int);
    int (*duel_callback)(void *, int);
    int (*watch_callback)(void *, int, const char *, int);
};

static void set_request_time(cg_startup_battle *storage)
{
    uint32_t now = storage->resources->network.current_time;
    int32_t seconds = now <= INT32_MAX ? (int32_t)now : -1 - (int32_t)(UINT32_MAX - now);

    storage->watch_creation.current_time = storage->duel_creation.current_time = seconds;
    storage->watch_creation.current_microseconds = storage->duel_creation.current_microseconds =
        storage->resources->network.current_microseconds;
}

static int request_window(void *context, int character, int sequence, int button, const char *selection)
{
    cg_startup_battle *storage = context;

    set_request_time(storage);
    return storage->window_callback(&storage->watch_window, character, sequence, button, selection);
}

static int request_companion_watch(void *context, int character, int target_state, int battle)
{
    cg_startup_battle *storage = context;
    int watcher;

    set_request_time(storage);
    return cg_battle_watch_create(character, target_state, battle, &storage->watch, &watcher);
}

static int request_nearby(void *context, int character)
{
    cg_startup_battle *storage = context;

    set_request_time(storage);
    return storage->nearby_callback(&storage->watch_window, character);
}

static int request_duel(void *context, int character)
{
    cg_startup_battle *storage = context;

    set_request_time(storage);
    return storage->duel_callback(&storage->watch_window, character);
}

static int request_watch(void *context, int character, const char *command, int privileged)
{
    cg_startup_battle *storage = context;

    set_request_time(storage);
    return storage->watch_callback(&storage->watch_window, character, command, privileged);
}

static int initialize_battle(void *context, int number)
{
    cg_startup_battle *storage = context;
    startup_battle_slot *slot;
    cg_battle_output *outputs[3];
    size_t i;

    if (storage == NULL || number < 0 || (size_t)number >= storage->count) return 0;
    slot = &storage->slots[number];
    outputs[0] = &slot->output;
    outputs[1] = &slot->deferred;
    outputs[2] = &slot->transcript;
    for (i = 0; i < 3; ++i) {
        if (outputs[i]->data == NULL) {
            outputs[i]->data = calloc(0x40000, 1);
            if (outputs[i]->data == NULL) return 0;
            outputs[i]->capacity = 0x40000;
        }
        outputs[i]->used = 0;
        outputs[i]->data[0] = '\0';
    }
    return cg_battle_equipment_initialize(&storage->initializations[number]) == 1;
}

static void loot_awarded(void *context, int number, const cg_character_item *item)
{
    (void)context;
    fprintf(stdout, "Battle item: character=%d template=%d\n", number, item->fields[0]);
}

static void fever_updated(void *context, cg_character_runtime *owner)
{
    cg_battle_network_context *network = context;

    cg_battle_network_fever_updated(network, owner->number, owner->fever_deadline != 0);
}

static void experience_rejected(void *context, cg_character_runtime *owner,
                                    cg_battle_skill_experience_rejection reason)
{
    cg_battle_network_context *network = context;

    int message = reason == CG_BATTLE_SKILL_EXPERIENCE_LOCKED ? 726 :
                  reason == CG_BATTLE_SKILL_EXPERIENCE_MISSING ? 727 : 725;

    cg_battle_network_text(network, owner->number, cg_localized_message_get(network->messages, message));
}

static float config_float(const cg_primary_config *config, const char *name, const char *fallback)
{
    char text[64];

    cg_primary_config_string(config, name, text, sizeof(text), fallback);
    return (float)strtod(text, NULL);
}

static int weapon_flags(void *context, int type, uint32_t *flags)
{
    (void)context;
    (void)type;
    *flags = 0;
    return 1;
}

static int randomshot_config(cg_startup_battle *storage)
{
    char text[4096];
    char *cursor = text;
    size_t commas = 0;

    cg_primary_config_string(storage->resources->primary, "randomshotdamage", text, sizeof(text), "0.45,0.30,0.15,0.05");
    for (const char *p = text; *p != '\0'; ++p) {
        if (*p == ',') ++commas;
    }
    storage->randomshot_count = (uint8_t)commas;
    if (storage->randomshot_count == 0) return 0;
    storage->randomshot_damage = calloc(commas + 1, sizeof(*storage->randomshot_damage));
    if (storage->randomshot_damage == NULL) return 0;
    for (size_t i = 0; i <= commas; ++i) {
        char *end = strchr(cursor, ',');

        if (end != NULL) *end = '\0';
        if (*cursor == '\0') return 0;
        storage->randomshot_damage[i] = (float)strtod(cursor, NULL);
        if (end != NULL) cursor = end + 1;
    }
    return 1;
}

static size_t job_list(const cg_primary_config *config, const char *name, const char *fallback, int32_t out[512])
{
    char text[4096];
    char *cursor = text;
    size_t count = 0;

    cg_primary_config_string(config, name, text, sizeof(text), fallback);
    while (*cursor != '\0' && count < 512) {
        char *next = strchr(cursor, ',');
        long long value;

        if (next != NULL) *next = '\0';
        value = strtoll(cursor, NULL, 10);
        if (value >= 0 && value <= INT32_MAX) out[count++] = (int32_t)value;
        if (next == NULL) break;
        cursor = next + 1;
    }
    return count;
}

static int bind_support(cg_startup_battle *storage, startup_battle_slot *slot)
{
    cg_game_resources *resources = storage->resources;
    cg_game_pools *pools = resources->pools;

    slot->application.skills = &slot->skills;
    slot->application.resistance_flags = (uint32_t)cg_primary_config_integer(resources->primary, "statusresistancemode", 0);
    slot->hit.application = &slot->application;
    if (!cg_battle_network_bind_status_application(&storage->network, &slot->application)) return 0;
    slot->substitute.command = &slot->support;
    slot->erosion.command = &slot->support;
    slot->erosion.hit_counts = slot->hit_counts;
    slot->erosion.calculation = &pools->calculation;
    slot->banish.command = &slot->support;
    slot->banish.exit = &slot->exit;
    slot->banish.ai = &slot->weapons;
    slot->banish.talk = &slot->talk;
    slot->banish.enemies = &pools->battle_enemies;
    slot->banish.maximum_items = 28;
    slot->banish.hit_counts = slot->hit_counts;
    slot->status_skill.command = &slot->support;
    slot->status_skill.enemies = &pools->battle_enemies;
    slot->status_skill.tactics = resources->data->enemies->ai;
    slot->status_skill.application = &slot->application;
    slot->cure.command = &slot->support;
    slot->forced_death.command = &slot->support;
    slot->forced_death.death = &slot->resolution;
    slot->forced_death.notifications = &slot->death_notifications;
    slot->sacrifice.command = &slot->support;
    slot->sacrifice.death = &slot->resolution;
    slot->sacrifice.notifications = &slot->death_notifications;
    slot->sacrifice_damage.sacrifice = &slot->sacrifice;
    slot->random_sacrifice.damage = &slot->sacrifice_damage;
    slot->revive.command = &slot->support;
    slot->revive.enemies = &pools->battle_enemies;
    slot->revive.positions = slot->revived_positions;
    slot->revive.loyalty_job_rate = slot->physical_calculation.loyalty_job_rate;
    slot->reverse.command = &slot->support;
    slot->instant.command = &slot->support;
    slot->instant.death = &slot->resolution;
    slot->instant.notifications = &slot->death_notifications;
    slot->aid.command = &slot->support;
    slot->aid.enemies = &pools->battle_enemies;
    slot->aid.injury = &slot->injury;
    slot->aid.preferred_jobs = storage->nurses;
    slot->aid.preferred_job_count = storage->nurse_count;
    slot->surgery = slot->aid;
    slot->surgery.preferred_jobs = storage->doctors;
    slot->surgery.preferred_job_count = storage->doctor_count;
    slot->summon_finish.items = pools->items;
    slot->summon_finish.output = &slot->output;
    slot->summon_finish.maximum_items = 28;
    slot->summon_finish.updated = cg_battle_network_equipment_updated;
    slot->summon_finish.context = &storage->network;
    slot->summon.command = &slot->support;
    slot->summon.enemies = &pools->battle_enemies;
    slot->summon.definitions = resources->data->enemies->enemies;
    slot->summon.entry = &slot->entry;
    slot->summon.finish = &slot->summon_finish;
    if (!cg_battle_support_bind_summon_generation(&slot->summon, &pools->enemy_access)) return 0;
    slot->random_effect.command = &slot->support;
    slot->random_effect.status = &slot->status_skill;
    slot->random_effect.positions = &slot->position;
    slot->random_effect.exit = &slot->exit;
    slot->random_effect.death = &slot->sacrifice;
    slot->random_effect.revive = &slot->revive;
    slot->random_effect.sacrifice = &slot->random_sacrifice;
    slot->riding.entry = &slot->entry;
    slot->riding.calculation = &pools->calculation;
    slot->riding.dismount = storage->network.dismount;
    slot->riding.output = &slot->output;
    slot->riding.recalculate = cg_battle_network_recalculate;
    slot->riding.context = &storage->network;
    slot->mount.entry = &slot->entry;
    slot->mount.skills = &slot->skills;
    slot->mount.mount = storage->network.mount;
    slot->mount.output = &slot->output;
    slot->finish.riding = &slot->riding;
    slot->end.riding = &slot->riding;
    slot->guardian_appearance.battle = slot->entry.battle;
    slot->guardian_appearance.characters = &pools->battle_characters;
    slot->guardian_appearance.store = &pools->battle_enemies;
    slot->guardian_appearance.definitions = resources->data->guild_monsters;
    slot->guardian_appearance.techs = resources->data->skills->techs;
    slot->guardian_appearance.messages = resources->data->localized_messages;
    slot->guardian_appearance.output = &slot->output;
    slot->direct_death.death = &slot->resolution;
    slot->direct_death.output = &slot->output;
    slot->dispatch.substitute = &slot->substitute;
    slot->dispatch.erosion = &slot->erosion;
    slot->dispatch.banish = &slot->banish;
    slot->dispatch.status_skill = &slot->status_skill;
    slot->dispatch.cure = &slot->cure;
    slot->dispatch.forced_death = &slot->forced_death;
    slot->dispatch.sacrifice = &slot->sacrifice;
    slot->dispatch.sacrifice_damage = &slot->sacrifice_damage;
    slot->dispatch.direct_damage = &slot->sacrifice_damage;
    slot->dispatch.revive = &slot->revive;
    slot->dispatch.reverse = &slot->reverse;
    slot->dispatch.instant = &slot->instant;
    slot->dispatch.aid = &slot->aid;
    slot->dispatch.surgery = &slot->surgery;
    slot->dispatch.summon = &slot->summon;
    slot->dispatch.random_effect = &slot->random_effect;
    slot->dispatch.riding = &slot->riding;
    slot->dispatch.mount = &slot->mount;
    slot->dispatch.clear_side = &slot->clear;
    slot->dispatch.guardian_appearance = &slot->guardian_appearance;
    slot->dispatch.direct_death = &slot->direct_death;
    slot->dispatch.direct_death_result = &slot->direct_death_result;
    slot->dispatch.aid_result = &slot->aid_result;
    slot->dispatch.surgery_result = &slot->surgery_result;
    slot->dispatch.instant_result = &slot->instant_result;
    slot->dispatch.chance_result = &slot->chance_result;
    slot->dispatch.mark_result = &slot->mark_result;
    slot->dispatch.chance_scratch = slot->scratch[0];
    slot->dispatch.instant_scratch = slot->scratch[1];
    slot->dispatch.mark_scratch = slot->scratch[2];
    slot->dispatch.modifier_scratch = slot->scratch[3];
    slot->dispatch.status_option_scratch = slot->scratch[4];
    slot->dispatch.status_resistance_scratch = slot->scratch[5];
    slot->dispatch.field_scratch = slot->scratch[6];
    slot->dispatch.reverse_scratch = slot->scratch[7];
    slot->dispatch.percent_scratch = slot->scratch[8];
    slot->dispatch.mark_enemies = &pools->battle_enemies;
    slot->dispatch.modifier_enemies = &pools->battle_enemies;
    slot->dispatch.percent_enemies = &pools->battle_enemies;
    slot->dispatch.item_targets = &slot->targets;
    return 1;
}

static void bind_physical(cg_startup_battle *storage, startup_battle_slot *slot)
{
    cg_game_resources *resources = storage->resources;
    cg_game_pools *pools = resources->pools;
    const cg_primary_config *primary = resources->primary;
    cg_battle_runtime *battle = slot->entry.battle;

    slot->physical_actors.battle = battle;
    slot->physical_actors.targets = &slot->targets;
    slot->physical_actors.skills = &slot->skills;
    slot->physical_actors.ai = &slot->weapons;
    slot->physical_actors.enemies = &pools->battle_enemies;
    slot->physical_actors.items = pools->items;
    slot->strike.damage.stat_threshold = cg_primary_config_integer(primary, "cap241", 241);
    slot->strike.damage.excess_stat_rate = config_float(primary, "cap241rate", "0.3");
    slot->strike.damage.critical_mode = cg_primary_config_integer(primary, "criticaldmgmode", 0);
    slot->strike.damage.critical_defense_rate = config_float(primary, "criticalrate", "1.5");
    slot->strike.damage.element_rate = cg_primary_config_integer(primary, "attackattrrate", 30);
    slot->strike.damage.element_limit = cg_primary_config_integer(primary, "attackmaxsumattr", 0);
    slot->strike.damage.random = pools->item_factory.random;
    slot->strike.damage.random_context = pools->item_factory.random_context;
    slot->strike.damage.treatments = &resources->data->battle_treatments;
    slot->strike.damage.unarmed_bonus = -1;
    slot->strike.damage.live_unarmed_bonus = &resources->network.rescue_percent;
    slot->strike.damage_factor = slot->strike.secondary_factor = 1.0f;
    slot->strike.treatments = resources->data->battle_treatment_rows;
    slot->strike.treatment_count = 30;
    slot->strike.skills = &slot->skills;
    slot->strike.combo_factors = storage->randomshot_damage;
    slot->strike.combo_factor_count = storage->randomshot_count;
    slot->tribes.characters = pools->characters;
    slot->tribes.bases = resources->data->enemies->bases;
    slot->tribes.jobs = resources->data->skills->jobs;
    slot->cover.battle = battle;
    slot->cover.targets = &slot->targets;
    slot->cover.skills = &slot->skills;
    slot->cover.equipment_flags = cg_battle_cover_equipment_flags;
    slot->cover.context = pools->characters;
    slot->physical_calculation.actors = &slot->physical_actors;
    slot->physical_calculation.strike = &slot->strike;
    slot->physical_calculation.tribes = &slot->tribes;
    slot->physical_calculation.cover = &slot->cover;
    slot->physical_calculation.position_values = slot->hit_counts;
    slot->physical_calculation.damage_factor = &slot->action_factor;
    slot->physical_calculation.secondary_factor = &slot->secondary_factor;
    slot->physical_calculation.weather = &slot->weather;
    slot->physical_calculation.dodge_rate = &slot->dodge_rate;
    slot->physical_calculation.loyalty_job_rate = config_float(primary, "trainjobrate", "1");
    slot->preparation.calculation = &slot->physical_calculation;
    slot->preparation.equipment = &slot->equipment;
    slot->attack_count.random = pools->item_factory.random;
    slot->attack_count.context = pools->item_factory.random_context;
    slot->preparation.attack_count = &slot->attack_count;
    slot->preparation.scratch = &slot->physical_scratch;
    slot->header.actors = &slot->physical_actors;
    slot->header.output = &slot->output;
    slot->header.weather = &slot->weather;
    slot->header.weather_base = &slot->weather_base;
    slot->header.weather_flags = weapon_flags;
    slot->injury.battle = battle;
    slot->injury.characters = &pools->battle_characters;
    slot->injury.random = pools->item_factory.random;
    slot->injury.random_context = pools->item_factory.random_context;
    slot->injury.output = &slot->output;
    slot->injury.message_format = cg_localized_message_get(resources->data->localized_messages, 664);
    slot->injury.other_read = cg_battle_enemy_injury_read;
    slot->injury.other_write = cg_battle_enemy_injury_write;
    slot->injury.context = &pools->battle_enemies;
    slot->hit.calculation = &slot->physical_calculation;
    slot->hit.gates = &slot->gates;
    slot->hit.injury = &slot->injury;
    slot->hit.tactics = resources->data->enemies->ai;
    slot->settlement.death = &slot->death;
    slot->settlement.loot = &slot->loot;
    slot->settlement.enemies = &pools->battle_enemies;
    slot->resolution.settlement = &slot->settlement;
    slot->resolution.ai = &slot->weapons;
    slot->resolution.talk = &slot->talk;
    slot->resolution.exit = &slot->exit;
    slot->physical_resolution.hit = &slot->hit;
    slot->physical_resolution.death = &slot->resolution;
    slot->physical_resolution.notifications = &slot->death_notifications;
    slot->physical_finish.actors = &slot->physical_actors;
    slot->physical_finish.equipment = &slot->physical_equipment;
    slot->physical_finish.output = &slot->output;
    slot->physical_execution.resolution = &slot->physical_resolution;
    slot->physical_execution.finish = &slot->physical_finish;
    slot->retry.attack = &slot->physical_execution;
    slot->retry.fame = &pools->fame;
    slot->retry.fame_accepted = &slot->fame_accepted;
    slot->retry.scratch = &slot->physical_scratch;
    slot->groups.retry = &slot->retry;
    slot->groups.header = &slot->header;
    slot->groups.started = &slot->started;
    slot->counter.calculation = &slot->physical_calculation;
    slot->counter.gates = &slot->gates;
    slot->counter.injury = &slot->injury;
    slot->counter.death = &slot->resolution;
    slot->counter.notifications = &slot->death_notifications;
    slot->counter.equipment = &slot->physical_equipment;
    slot->counter.output = &slot->output;
    slot->counter.damage_factor = &slot->action_factor;
    slot->counter.weather = &slot->weather;
    slot->collateral.resolution = &slot->physical_resolution;
    slot->collateral.output = &slot->output;
    slot->tail.header = &slot->header;
    slot->tail.counter = &slot->counter;
    slot->tail.secondary = &slot->collateral;
    slot->tail.started = &slot->started;
    slot->physical.preparation = &slot->preparation;
    slot->physical.experience = &slot->experience;
    slot->physical.groups = &slot->groups;
    slot->physical.tail = &slot->tail;
    slot->physical.prepared = &slot->prepared;
    slot->physical.workspace = &slot->workspace;
    slot->physical.counter_limit = cg_primary_config_integer(primary, "maxcounter", 10);
    slot->dispatch.physical = &slot->physical;
    slot->dispatch.physical_result = &slot->physical_result;
    slot->combination_members.action = &slot->action;
    slot->combination_members.secondary = slot->finish.secondary;
    slot->combination_members.modifiers = slot->finish.modifiers;
    slot->combination_execution.calculation = &slot->physical_calculation;
    slot->combination_execution.gates = &slot->gates;
    slot->combination_execution.injury = &slot->injury;
    slot->combination_execution.equipment = &slot->physical_equipment;
    slot->combination_execution.death = &slot->resolution;
    slot->combination_execution.notifications = &slot->death_notifications;
    slot->combination_execution.output = &slot->output;
    slot->combination_execution.member_rate = config_float(primary, "comborate", "0.1");
    slot->combination.header = &slot->header;
    slot->combination.members = &slot->combination_members;
    slot->combination.execution = &slot->combination_execution;
    slot->combination.secondary = &slot->secondary;
    slot->combination.fever = &slot->fever;
    slot->combination.workspace = &slot->workspace;
    slot->step.combination = &slot->combination;
    slot->magic.death = &slot->resolution;
    slot->magic.notifications = &slot->death_notifications;
    slot->magic.equipment = &slot->magic_equipment;
    slot->magic_equipment.floors = &storage->equipment_floors;
    slot->magic.gates = &slot->gates;
    slot->death.injury = &slot->injury;
    slot->death.loyalty_job_rate = slot->physical_calculation.loyalty_job_rate;
    slot->speed.threshold = slot->strike.damage.stat_threshold;
    slot->speed.excess_rate = slot->strike.damage.excess_stat_rate;
    slot->fever.damage = &slot->strike.damage;
}

static int bind_slot(cg_startup_battle *storage, size_t index)
{
    cg_game_resources *resources = storage->resources;
    cg_game_pools *pools = resources->pools;
    const cg_game_data *data = resources->data;
    startup_battle_slot *slot = &storage->slots[index];
    cg_battle_runtime *battle = &pools->battles[index];
    cg_battle_character_access *characters = &pools->battle_characters;
    cg_battle_actor_access *actors = &pools->battle_actors;
    cg_enemy_ai_random random = pools->item_factory.random;
    void *random_context = pools->item_factory.random_context;
    int maximum_items = 28;

    slot->skills.actors = actors;
    slot->skills.skills = data->skills->skills;
    slot->skills.jobs = data->skills->jobs;
    slot->skills.techs = data->skills->techs;
    slot->skills.suits = data->suits;
    slot->skills.random = random;
    slot->skills.random_context = random_context;
    slot->death.battle = battle;
    slot->death.characters = characters;
    slot->death.skills = &slot->skills;
    slot->death.fame = &pools->fame;
    slot->exit.death = &slot->death;
    slot->exit.calculation = &pools->calculation;
    slot->exit.items = pools->items;
    slot->entry.battle = battle;
    slot->entry.characters = characters;
    slot->entry.actors = actors;
    slot->party.entry = &slot->entry;
    slot->enemies.entry = &slot->entry;
    slot->enemies.generation = &pools->enemy_access;
    slot->presentation.battle = battle;
    slot->presentation.characters = pools->characters;
    slot->presentation.enemies = &pools->battle_enemies;
    slot->presentation.maps = data->maps->maps;
    slot->presentation.random = random;
    slot->presentation.random_context = random_context;
    slot->presentation.policy = &storage->duel_policy;
    slot->success.presentation = &slot->presentation;
    slot->failure.exit = &slot->exit;
    slot->failure.enemies = &pools->battle_enemies;
    slot->failure.battles = pools->battles;
    slot->failure.battle_count = pools->battle_count;
    slot->failure.maximum_items = maximum_items;
    slot->failure.pooled_items = pools->battle_items != NULL;
    storage->encounters[index].party = &slot->party;
    storage->encounters[index].enemies = &slot->enemies;
    storage->encounters[index].success = &slot->success;
    storage->encounters[index].failure = &slot->failure;
    storage->encounters[index].encounters = data->maps->encounters;
    storage->encounters[index].groups = data->enemies->groups;
    storage->encounters[index].avoidance_option =
        cg_primary_config_integer(resources->primary, "checkTohelosLevel", 1);
    slot->loot.battle = battle;
    slot->loot.characters = characters;
    slot->loot.items = pools->items;
    slot->loot.maximum_items = maximum_items;
    slot->loot.pooled = pools->battle_items != NULL;
    slot->loot.random = random;
    slot->loot.context = random_context;
    slot->loot_reward.loot = &slot->loot;
    slot->loot_reward.awarded = loot_awarded;
    slot->reward_tail.death = &slot->death;
    slot->reward_tail.loot = &slot->loot_reward;
    slot->pet_reward.loyalty = &pools->loyalty;
    slot->pet_reward.skills = &slot->skills;
    slot->grant.player = &slot->player_reward;
    slot->grant.pet = &slot->pet_reward;
    slot->grant.tail = &slot->reward_tail;
    slot->actors.death = &slot->death;
    slot->actors.enemies = &pools->battle_enemies;
    slot->actors.grant = &slot->grant;
    slot->rewards.death = &slot->death;
    storage->finishes[index].battles = pools->battles;
    storage->finishes[index].count = pools->battle_count;
    storage->finishes[index].exit = &slot->exit;
    storage->finishes[index].actors = &slot->actors;
    storage->finishes[index].rewards = &slot->rewards;
    storage->finishes[index].loot = &slot->loot;
    storage->finishes[index].maximum_items = maximum_items;
    storage->finishes[index].pooled = pools->battle_items != NULL;
    slot->weapons = pools->battle_ai;
    slot->weapons.battle = battle;
    slot->weapons.clock = &storage->executions[index].current_time;
    slot->enemy_commands.actors = slot->weapons;
    slot->enemy_commands.tactics = data->enemies->ai;
    slot->enemy_commands.techs = data->skills->techs;
    slot->enemy_commands.skills = data->skills->skills;
    slot->enemy_commands.random = random;
    slot->enemy_commands.random_context = random_context;
    slot->targets.roster = &battle->roster;
    slot->targets.characters = characters;
    slot->targets.actors = actors;
    slot->targets.techs = data->skills->techs;
    slot->targets.random = random;
    slot->targets.random_context = random_context;
    slot->targets.random_u32 = resources->selection_random;
    slot->targets.weapons = &slot->weapons;
    slot->position.roster = &battle->roster;
    slot->position.order = &slot->order;
    slot->position.characters = characters;
    slot->position.position_values = slot->hit_counts;
    slot->position.output = &slot->output;
    slot->equipment.characters = pools->characters;
    slot->equipment.enemies = &pools->battle_enemies;
    slot->equipment.items = pools->items;
    slot->command_skills.equipment = &slot->equipment;
    slot->command_skills.weapons = &slot->weapons;
    slot->command_skills.calculation = &pools->calculation;
    slot->command_skills.rides = data->ride_pets;
    slot->command_skills.skills = data->skills->skills;
    slot->command_skills.jobs = data->skills->jobs;
    slot->command_skills.techs = data->skills->techs;
    slot->scene.battle = battle;
    slot->scene.weapons = &slot->weapons;
    slot->scene.enemies = &pools->battle_enemies;
    slot->scene.head_gear = data->head_gear;
    slot->scene.output = &slot->output;
    slot->player.battle = battle;
    slot->player.skills = &slot->command_skills;
    slot->command_finish.characters = characters;
    slot->command_finish.actors = actors;
    slot->command_finish.enemies = &pools->battle_enemies;
    storage->cycles[index].scene = &slot->scene;
    storage->cycles[index].player = &slot->player;
    storage->cycles[index].finish = &slot->command_finish;
    storage->cycles[index].battles = pools->battles;
    storage->cycles[index].battle_count = pools->battle_count;
    storage->cycles[index].maximum_items = resources->network.inventory_actions->selection->maximum_items;
    storage->initializations[index].battle = battle;
    storage->initializations[index].characters = characters;
    storage->initializations[index].position = &slot->position;
    storage->initializations[index].random = random;
    storage->initializations[index].random_context = random_context;
    slot->talk.battle = battle;
    slot->talk.talks = data->enemies->talks;
    slot->talk.messages = data->messages;
    slot->talk.random = random;
    slot->talk.random_context = random_context;
    slot->talk.output = &slot->output;
    storage->levels[index].battle = battle;
    storage->levels[index].ai = &slot->weapons;
    storage->levels[index].talk = &slot->talk;
    storage->levels[index].ignore_level_one = cg_primary_config_integer(resources->primary, "avglvmode", 0);
    storage->waves[index].entry = &slot->entry;
    storage->waves[index].generation = &pools->enemy_access;
    storage->waves[index].encounters = data->maps->encounters;
    storage->waves[index].groups = data->enemies->groups;
    slot->experience.skills = &slot->skills;
    slot->experience.experience = data->skills->experience;
    slot->experience.divisors = storage->skill_divisors;
    slot->experience.divisor_count = data->skills->skills->count;
    /* Sample database command 8 leaves population factors at their normalized defaults. */
    slot->experience.scale = 1;
    slot->experience.base = cg_primary_config_integer(resources->primary, "battleskillexprate", 1);
    slot->experience.fever_hours = storage->network.maximum_fever_hours;
    slot->experience.fever_updated = fever_updated;
    slot->experience.rejected = experience_rejected;
    slot->experience.context = &storage->network;
    slot->experience.updates = slot->updates;
    slot->experience.update_capacity = 20;
    slot->experience.update_count = &slot->update_count;
    if (!cg_battle_network_bind_skill_experience(&storage->network, &slot->experience_binding, &slot->experience) ||
        !cg_battle_network_bind_escape_experience(&storage->network, &slot->experience)) return 0;
    slot->riding_prepare.skills = data->skills->skills;
    slot->riding_prepare.jobs = data->skills->jobs;
    slot->riding_experience.prepare = &slot->riding_prepare;
    slot->riding_experience.experience = data->skills->experience;
    if (!cg_battle_network_bind_riding_experience(&storage->network,
            &slot->riding_experience_binding, &slot->riding_experience)) return 0;
    slot->action.battle = battle;
    slot->action.targets = &slot->targets;
    slot->action.status = &slot->status;
    slot->action.skills = &slot->skills;
    slot->action.experience = &slot->experience;
    slot->action.output = &slot->output;
    slot->status.random = random;
    slot->status.random_context = random_context;
    slot->status.output = &slot->output;
    slot->status.hp_poison_rate = config_float(resources->primary, "poisondamagerate", "0.2");
    slot->status.fp_poison_rate = config_float(resources->primary, "drunkdamagerate", "0.05");
    slot->status.treatments = data->battle_treatment_rows;
    slot->status.treatment_count = 30;
    slot->begin.action = &slot->action;
    slot->begin.weapons = &slot->weapons;
    slot->begin.action_factor = &slot->action_factor;
    slot->begin.secondary_factor = &slot->secondary_factor;
    slot->begin.weather = &slot->weather;
    slot->begin.animation = &slot->animation;
    slot->obedience.action = &slot->action;
    slot->obedience.exit = &slot->exit;
    slot->open.begin = &slot->begin;
    slot->open.pets = &slot->obedience;
    slot->open.talk = &slot->talk;
    slot->open.enemies = &pools->battle_enemies;
    slot->fever.action = &slot->action;
    slot->fever.enemies = &pools->battle_enemies;
    slot->fever.maximum_hours = slot->experience.fever_hours;
    slot->secondary.action = &slot->action;
    slot->secondary.enemies = &pools->battle_enemies;
    slot->secondary.action_factor = &slot->action_factor;
    slot->secondary.enemy_commands = &slot->enemy_commands;
    slot->secondary.recalculate = cg_battle_network_recalculate;
    slot->secondary.context = &storage->network;
    slot->treatment.fever = &slot->fever;
    slot->end.treatment = &slot->treatment;
    slot->end.position_counts = slot->position_counts;
    slot->finish.action = &slot->action;
    slot->finish.deferred = &slot->deferred;
    slot->finish.updates = (cg_battle_action_position_queue){slot->updates, 20, &slot->update_count};
    slot->finish.secondary = (cg_battle_action_position_queue){slot->secondary_positions, 20, &slot->secondary_count};
    slot->finish.modifiers = (cg_battle_action_position_queue){slot->modifier_positions, 20, &slot->modifier_count};
    slot->finish.fever = &slot->fever;
    slot->finish.hit_counts = slot->hit_counts;
    slot->finish.position_counts = slot->position_counts;
    slot->finish.ai = &slot->weapons;
    slot->finish.talk = &slot->talk;
    slot->finish.guardians = &pools->enemy_access;
    slot->clear.exit = &slot->exit;
    slot->clear.output = &slot->output;
    slot->close.secondary = &slot->secondary;
    slot->close.workspace = &slot->workspace;
    slot->close.clear_side = &slot->clear;
    slot->support.battle = battle;
    slot->support.skills = &slot->skills;
    slot->support.targets = &slot->targets;
    slot->support.output = &slot->output;
    slot->support.experience = &slot->experience;
    slot->heal.battle = battle;
    slot->heal.skills = &slot->skills;
    slot->heal.targets = &slot->targets;
    slot->heal.output = &slot->output;
    slot->heal.experience = &slot->experience;
    slot->heal.loyalty_job_rate = config_float(resources->primary, "trainjobrate", "1");
    slot->magic.experience = &slot->experience;
    slot->dispatch.battle = battle;
    slot->dispatch.characters = characters;
    slot->dispatch.actors = actors;
    slot->dispatch.output = &slot->output;
    slot->dispatch.action_factor = &slot->action_factor;
    slot->dispatch.secondary_factor = &slot->secondary_factor;
    slot->dispatch.charge_actor = &slot->charge_actor;
    slot->dispatch.close_action = &slot->started;
    slot->dispatch.position = &slot->position;
    slot->dispatch.support = &slot->support;
    slot->dispatch.heal = &slot->heal;
    slot->dispatch.magic = &slot->magic;
    slot->step.open = &slot->open;
    slot->step.dispatch = &slot->dispatch;
    slot->step.finish = &slot->finish;
    slot->step.close = &slot->close;
    slot->step.hit_counts = slot->hit_counts;
    slot->step.queued = slot->queued;
    slot->step.queued_capacity = 20;
    slot->step.queued_count = &slot->queued_count;
    slot->speed.techs = data->skills->techs;
    slot->speed.suits = data->suits;
    slot->speed.random = random;
    slot->speed.random_context = random_context;
    slot->enemy_speed.store = &pools->battle_enemies;
    slot->enemy_speed.speed = &slot->speed;
    slot->speed.other = cg_battle_enemy_action_speed;
    slot->speed.context = &slot->enemy_speed;
    slot->collection.characters = characters;
    slot->collection.actors = actors;
    slot->collection.speed = &slot->speed;
    slot->collection.random = random;
    slot->collection.random_context = random_context;
    slot->finalize.end = &slot->end;
    slot->finalize.ai = &slot->weapons;
    slot->finalize.talk = &slot->talk;
    slot->finalize.transcript = &slot->transcript;
    slot->turn.collection = &slot->collection;
    slot->guild.battle = battle;
    slot->guild.characters = characters;
    slot->guild.guilds = resources->network.guilds;
    slot->guild.definitions = data->guild_monsters;
    slot->entry.guild = &slot->guild;
    slot->guild_source.definitions = data->guild_monsters;
    slot->guild_source.ranks = data->guild_monster_ranks;
    slot->guild_source.enemies = data->enemies->enemies;
    slot->guild_source.random = resources->selection_random;
    slot->guild_source.random_context = resources->selection_random_context;
    slot->guardians.guild = &slot->guild;
    slot->guardians.generation = &pools->enemy_access;
    slot->guardians.source = &slot->guild_source;
    slot->guardians.commands = &slot->enemy_commands;
    slot->turn.guardians = &slot->guardians;
    slot->turn.riding_experience = &slot->riding_experience;
    slot->turn.step = &slot->step;
    slot->turn.finalize = &slot->finalize;
    storage->executions[index].turn = &slot->turn;
    storage->executions[index].order = &slot->order;
    storage->executions[index].result = &slot->turn_result;
    storage->executions[index].fever = &slot->fever;
    storage->executions[index].experience = &slot->experience;
    bind_physical(storage, slot);
    slot->escape_item.characters = pools->characters;
    slot->escape_item.maximum_items = 28;
    slot->escape_decision.actors = &slot->physical_actors;
    slot->escape_decision.items = &slot->escape_item;
    slot->escape_decision.output = &slot->output;
    slot->escape.decision = &slot->escape_decision;
    slot->escape.exit = &slot->exit;
    slot->escape.experience = &slot->experience;
    slot->escape.fame = &pools->fame;
    slot->escape.party = &storage->party_leave;
    slot->escape.maximum_enemy_items = 28;
    slot->dispatch.escape = &slot->escape;
    slot->dispatch.escape_result = &slot->escape_result;
    slot->equipment_change.characters = pools->characters;
    slot->equipment_change.maximum_items = 28;
    slot->equipment_change.movement = resources->network.inventory_actions->movement;
    slot->equipment_change.calculation = &pools->calculation;
    slot->equipment_change.loyalty = &pools->loyalty;
    slot->equipment_change.output = &slot->output;
    slot->dispatch.equipment_change = &slot->equipment_change;
    slot->dispatch.equipment_change_result = &slot->equipment_change_result;
    slot->item_activation.maximum_items = 28;
    slot->item_activation.invoke = cg_login_network_invoke_item_handler;
    slot->item_activation.rejected = cg_login_network_reject_item;
    slot->item_activation.context = &resources->network;
    slot->item.battle = battle;
    slot->item.characters = characters;
    slot->item.actors = actors;
    slot->item.activation = &slot->item_activation;
    slot->item.registered = cg_login_network_item_handler_registered;
    slot->item.enemies = &pools->battle_enemies;
    slot->capture = storage->capture_defaults;
    slot->capture.bases = data->enemies->bases;
    slot->capture.skills = data->skills->skills;
    slot->capture.jobs = data->skills->jobs;
    slot->capture.techs = data->skills->techs;
    slot->capture.options = &pools->skill_options;
    slot->capture.creation = resources->network.npc_pet_creation;
    slot->capture.stats = &pools->stats;
    slot->capture.suits = data->suits;
    slot->capture.limits = &pools->suit_limits;
    slot->capture.loyalty = &pools->loyalty;
    slot->capture.random = random;
    slot->capture.random_context = random_context;
    slot->capture_execution.capture = &slot->capture;
    slot->capture_execution.battle = battle;
    slot->capture_execution.characters = characters;
    slot->capture_execution.enemies = &pools->battle_enemies;
    slot->capture_execution.items = pools->items;
    slot->capture_execution.maximum_items = 28;
    slot->capture_execution.output = &slot->output;
    slot->capture_execution.fame = &pools->fame;
    slot->capture_execution.experience = &slot->experience;
    slot->item.capture_execution = &slot->capture_execution;
    slot->item.capture_result = &slot->capture_result;
    slot->dispatch.item = &slot->item;
    slot->dispatch.pet_entry = &slot->entry;
    slot->dispatch.pet_exit = &slot->exit;
    slot->dispatch.pet_change_result = &slot->pet_change_result;
    slot->extort_start.loot = &slot->loot;
    slot->extort_start.targets = &slot->targets;
    slot->extort_start.skills = &slot->skills;
    slot->extort_start.enemies = &pools->battle_enemies;
    slot->extort_start.output = &slot->output;
    slot->extort_start.chat = &slot->deferred;
    slot->extort.start = &slot->extort_start;
    slot->extort.experience = &slot->experience;
    slot->extort.fame = &pools->fame;
    slot->dispatch.extort = &slot->extort;
    slot->dispatch.extort_result = &slot->extort_result;
    slot->steal.start = &slot->extort_start;
    slot->steal.notifications = &slot->steal_notifications;
    slot->steal.experience = &slot->experience;
    slot->steal.fame = &pools->fame;
    slot->steal.damage_factor = &slot->action_factor;
    slot->steal.weather = &slot->weather;
    slot->steal_notifications.chat = &slot->deferred;
    slot->steal_notifications.success = cg_localized_message_get(data->localized_messages, 746);
    slot->steal_notifications.missed = cg_localized_message_get(data->localized_messages, 747);
    slot->steal_notifications.full = cg_localized_message_get(data->localized_messages, 750);
    slot->steal_notifications.no_item = cg_localized_message_get(data->localized_messages, 749);
    slot->dispatch.steal = &slot->steal;
    slot->dispatch.steal_result = &slot->steal_result;
    slot->sabotage.command = &slot->support;
    slot->sabotage.equipment = &slot->sabotage_equipment;
    slot->sabotage.snapshot = &slot->sabotage_snapshot;
    slot->sabotage.counter = cg_battle_physical_counter_callback;
    slot->sabotage.counter_context = &slot->counter;
    slot->sabotage_equipment.movement = resources->network.inventory_actions->movement;
    slot->sabotage_equipment.removal = &slot->sabotage_removal;
    slot->sabotage_snapshot.roster = &battle->roster;
    slot->sabotage_snapshot.characters = characters;
    slot->sabotage_snapshot.enemies = &pools->battle_enemies;
    slot->sabotage_snapshot.output = &slot->output;
    slot->sabotage_snapshot.head_mode = pools->display.appearance.head_mode;
    slot->sabotage_snapshot.head_gear = data->head_gear;
    slot->dispatch.sabotage = &slot->sabotage;
    if (!bind_support(storage, slot) ||
        !cg_battle_network_bind_steal(&storage->network, &slot->steal_notifications) ||
        !cg_battle_physical_bind_steal_counter(&slot->counter, &slot->steal) ||
        !cg_battle_physical_bind_steal_attack(&slot->physical_execution, &slot->steal) ||
        !cg_battle_network_bind_extort(&storage->network, &slot->extort) ||
        !cg_battle_physical_bind_extort_counter(&slot->counter, &slot->extort) ||
        !cg_battle_network_bind_guard(&storage->network, &slot->dispatch) ||
        !cg_battle_network_bind_capture_items(&storage->network, &slot->capture, &slot->capture_consumption) ||
        !cg_battle_network_bind_capture(&storage->network, &slot->capture_execution) ||
        !cg_battle_network_bind_projectile_items(&storage->network, &slot->item, &slot->projectile_consumption) ||
        !cg_battle_network_bind_escape_item(&storage->network, &slot->escape_item) ||
        !cg_battle_network_bind_escape_decision(&storage->network, &slot->escape_binding, &slot->escape_decision) ||
        !cg_battle_network_bind_escape_execution(&storage->network, &slot->escape) ||
        !cg_battle_network_bind_equipment_change(&storage->network, &slot->equipment_change) ||
        !cg_battle_network_bind_action_fever(&storage->network, &slot->fever) ||
        !cg_battle_network_bind_action_treatment(&storage->network, &slot->treatment) ||
        !cg_battle_dispatch_bind_treatment(&slot->dispatch, &slot->treatment, slot->hit_counts) ||
        !cg_battle_network_bind_combination(&storage->network, &slot->combination_execution) ||
        !cg_battle_network_bind_exit_notifications(&storage->network, &slot->exit) ||
        !cg_battle_network_bind_initialization(&storage->network, &storage->initializations[index], &slot->position)) return 0;
    return cg_battle_dispatch_bind_output(&slot->flush, &slot->open, &slot->finish,
        &slot->close, &slot->finalize, &slot->combination_members);
}

void cg_startup_battle_free(cg_startup_battle *storage)
{
    if (storage == NULL) return;
    if (storage->slots != NULL) {
        for (size_t i = 0; i < storage->count; ++i) {
            free(storage->slots[i].output.data);
            free(storage->slots[i].deferred.data);
            free(storage->slots[i].transcript.data);
        }
    }
    free(storage->slots);
    free(storage->encounters);
    free(storage->watch_encounters);
    free(storage->duel_encounters);
    free(storage->finishes);
    free(storage->initializations);
    free(storage->cycles);
    free(storage->levels);
    free(storage->waves);
    free(storage->executions);
    free(storage->skill_divisors);
    free(storage->randomshot_damage);
    free(storage);
}

void cg_startup_battle_collect(cg_startup_battle *storage)
{
    if (storage == NULL) return;
    for (size_t i = 0; i < storage->count; ++i) {
        startup_battle_slot *slot = &storage->slots[i];
        cg_battle_output *outputs[3] = {&slot->output, &slot->deferred, &slot->transcript};

        if (storage->resources->pools->battles[i].active) continue;
        for (size_t j = 0; j < 3; ++j) {
            free(outputs[j]->data);
            outputs[j]->data = NULL;
            outputs[j]->capacity = outputs[j]->used = 0;
        }
    }
}

int cg_startup_battle_create(cg_game_resources *resources, const cg_game_service_context *service,
                                cg_startup_battle **out)
{
    cg_startup_battle *storage;
    const cg_login_entry_state_context *state;
    const cg_skill_table *skills;
    size_t count;

    if (out == NULL) return 0;
    *out = NULL;
    if (resources == NULL || service == NULL || resources->pools == NULL || resources->data == NULL ||
        resources->network.inventory_actions == NULL || resources->network.inventory_actions->state == NULL ||
        resources->pools->battle_count == 0) return 0;
    count = resources->pools->battle_count;
    if (count > SIZE_MAX / sizeof(startup_battle_slot)) return 0;
    storage = calloc(1, sizeof(*storage));
    if (storage == NULL) return 0;
    *out = storage;
    storage->resources = resources;
    storage->count = count;
    if (!cg_battle_capture_configure(resources->primary, &storage->capture_config, &storage->capture_defaults)) return 0;
    if (!randomshot_config(storage)) return 0;
    storage->doctor_count = job_list(resources->primary, "doctorjobs", "440", storage->doctors);
    storage->nurse_count = job_list(resources->primary, "nursejobs", "430", storage->nurses);
    storage->slots = calloc(count, sizeof(*storage->slots));
    storage->encounters = calloc(count, sizeof(*storage->encounters));
    storage->finishes = calloc(count, sizeof(*storage->finishes));
    storage->initializations = calloc(count, sizeof(*storage->initializations));
    storage->cycles = calloc(count, sizeof(*storage->cycles));
    storage->levels = calloc(count, sizeof(*storage->levels));
    storage->waves = calloc(count, sizeof(*storage->waves));
    storage->executions = calloc(count, sizeof(*storage->executions));
    skills = resources->data->skills->skills;
    if (skills->count > SIZE_MAX / sizeof(*storage->skill_divisors)) return 0;
    storage->skill_divisors = calloc(skills->count == 0 ? 1 : skills->count, sizeof(*storage->skill_divisors));
    if (storage->slots == NULL || storage->encounters == NULL || storage->finishes == NULL ||
        storage->initializations == NULL || storage->cycles == NULL || storage->levels == NULL ||
        storage->waves == NULL || storage->executions == NULL || storage->skill_divisors == NULL) return 0;
    state = resources->network.inventory_actions->state;
    storage->network.network = &resources->network;
    storage->network.characters = resources->pools->characters;
    storage->network.enemies = &resources->pools->battle_enemies;
    storage->network.battles = resources->pools->battles;
    storage->network.battle_count = count;
    storage->network.messages = resources->data->localized_messages;
    storage->network.status = state->status;
    storage->network.inventory = state->inventory;
    storage->network.skill_view = state->skills;
    storage->network.skill_display = state->skill_display;
    storage->network.capture_pet_skills = state->pet_skills;
    storage->network.calculation = &resources->pools->calculation;
    storage->network.loyalty = &resources->pools->loyalty;
    storage->network.maximum_fever_hours = cg_primary_config_integer(resources->primary, "fevermax", 6);
    if (storage->network.maximum_fever_hours < 1) storage->network.maximum_fever_hours = 1;
    if (resources->network.riding != NULL && resources->network.riding->skill != NULL) {
        storage->network.mount = resources->network.riding->skill->mount;
        storage->network.dismount = resources->network.riding->skill->dismount;
    }
    {
        int32_t enabled = 0;

        cg_setup_config_integer(resources->setup, "battledebugmsg", &enabled);
        storage->network.messages_enabled = enabled != 0;
    }
    storage->network.passive_experience_format = cg_localized_message_get(storage->network.messages, 724);
    storage->network.escape_experience_format = storage->network.passive_experience_format;
    {
        char floors[4096];
        int option = cg_primary_config_integer(resources->primary, "duelmapopt", 1);

        cg_primary_config_string(resources->primary, "duelmap", floors, sizeof(floors),
            "1401,33221,43131,59545,59553");
        if (cg_map_duel_policy_parse(option, floors, storage->duel_floors, &storage->duel_policy) != CG_MAP_OK) return 0;
        storage->equipment_floors.mode = option;
        storage->equipment_floors.floors = storage->equipment_floor_numbers;
        storage->equipment_floors.count = storage->duel_policy.count;
        for (size_t i = 0; i < storage->duel_policy.count; ++i)
            storage->equipment_floor_numbers[i] = storage->duel_floors[i];
    }
    storage->watch_floor_count = job_list(resources->primary, "battlewatchfloor",
        "1401,33221,43131,59553,59972,59973,59974,59975,59976,59977,59978,59979,59980,59981",
        storage->watch_floors);
    for (size_t i = 0; i < count; ++i) {
        if (!bind_slot(storage, i)) return 0;
    }
    storage->runtime.battles = resources->pools->battles;
    storage->runtime.count = count;
    storage->runtime.characters = &resources->pools->battle_characters;
    storage->runtime.actors = &resources->pools->battle_actors;
    storage->runtime.initialize = initialize_battle;
    storage->runtime.context = storage;
    storage->runtime.finishes = storage->finishes;
    storage->runtime.command_cycles = storage->cycles;
    storage->runtime.level_average_contexts = storage->levels;
    storage->runtime.next_waves = storage->waves;
    storage->runtime.executions = storage->executions;
    storage->creation.pooled = resources->pools->battle_items != NULL;
    storage->creation.encounters = storage->encounters;
    return cg_game_resources_bind_battle(resources, service, &storage->runtime, &storage->creation);
}

static int bind_watch(cg_startup_battle *storage)
{
    cg_game_resources *resources = storage->resources;
    cg_login_network *network = &resources->network;
    const cg_localized_messages *messages = resources->data->localized_messages;
    const cg_battle_encounter_create_context *creation = network->battle_encounter;

    if (creation == NULL || creation->encounters == NULL || storage->count > SIZE_MAX / sizeof(*storage->watch_encounters))
        return 0;
    storage->watch_encounters = calloc(storage->count, sizeof(*storage->watch_encounters));
    storage->duel_encounters = calloc(storage->count, sizeof(*storage->duel_encounters));
    if (storage->watch_encounters == NULL || storage->duel_encounters == NULL) return 0;
    storage->watch_creation = storage->duel_creation = *creation;
    storage->watch_creation.encounters = storage->watch_encounters;
    storage->duel_creation.encounters = storage->duel_encounters;
    for (size_t i = 0; i < storage->count; ++i) {
        startup_battle_slot *slot = &storage->slots[i];

        if (creation->encounters[i].success == NULL) return 0;
        storage->watch_encounters[i] = storage->duel_encounters[i] = creation->encounters[i];
        slot->watch_success = slot->duel_success = *creation->encounters[i].success;
        slot->watch_success.context = slot->duel_success.context = NULL;
        slot->watch_success.entered = slot->duel_success.entered = NULL;
        if (!cg_battle_network_bind_watch_success(&storage->network, &slot->watch_success) ||
            !cg_battle_network_bind_duel_success(&storage->network, &slot->duel_success)) return 0;
        storage->watch_encounters[i].success = &slot->watch_success;
        storage->duel_encounters[i].success = &slot->duel_success;
    }
    storage->watch.creation = &storage->watch_creation;
    storage->duel.creation = &storage->duel_creation;
    storage->duel.maps = resources->data->maps->maps;
    storage->duel.tiles = resources->data->maps->tiles;
    storage->duel.floors = storage->slots[0].physical_equipment.floors;
    storage->duel.random = resources->pools->item_factory.random;
    storage->duel.random_context = resources->pools->item_factory.random_context;
    storage->menu.scan.objects = resources->pools->objects;
    storage->menu.character_count = cg_character_pool_capacity(resources->pools->characters);
    storage->menu.prefix = cg_localized_message_get(messages, 682);
    storage->menu.empty_message = cg_localized_message_get(messages, 1329);
    storage->menu.watch_failed_message = cg_localized_message_get(messages, 678);
    storage->duel_request.network = &storage->network;
    storage->duel_request.duel = &storage->duel;
    storage->duel_request.watch = &storage->watch;
    storage->duel_request.prefix = cg_localized_message_get(messages, 1332);
    storage->duel_request.direct_failed_message = cg_localized_message_get(messages, 1330);
    storage->duel_request.no_eligible_message = cg_localized_message_get(messages, 1331);
    storage->duel_request.empty_message = cg_localized_message_get(messages, 1329);
    storage->duel_request.selection_failed_message = cg_localized_message_get(messages, 1337);
    storage->watch_window.duel = &storage->duel_request;
    storage->watch_window.restricted = cg_primary_config_integer(resources->primary, "battlewatchfloormode", 0);
    if (storage->watch_window.restricted < 0) storage->watch_window.restricted = 0;
    if (storage->watch_window.restricted > 1) storage->watch_window.restricted = 1;
    storage->watch_window.allowed_floors = storage->watch_floors;
    storage->watch_window.floor_count = storage->watch_floor_count;
    if (!cg_battle_network_bind_watch_create(&storage->network, &storage->watch) ||
        !cg_battle_network_bind_duel_menus(&storage->network, &storage->menu, &storage->duel) ||
        !cg_battle_network_bind_watch_window(&storage->watch_window, &storage->menu, &storage->watch)) return 0;
    storage->window_callback = network->watch_window;
    storage->nearby_callback = network->nearby_watch;
    storage->duel_callback = network->duel_request;
    storage->watch_callback = network->watch_command;
    network->watch_window = request_window;
    network->nearby_watch = request_nearby;
    network->companion_watch = request_companion_watch;
    network->duel_request = request_duel;
    network->watch_command = request_watch;
    network->watch_window_context = storage;
    return 1;
}

int cg_startup_battle_bind_world(cg_startup_battle *storage)
{
    cg_game_resources *resources;

    if (storage == NULL) return 0;
    resources = storage->resources;
    if (!cg_game_resources_bind_battle_commands(resources, &storage->network, NULL)) return 0;
    for (size_t i = 0; i < storage->count; ++i) {
        const cg_battle_magic_execution_context *magic =
            resources->network.battle_runtime->executions[i].turn->step->dispatch->magic;
        startup_battle_slot *slot = &storage->slots[i];

        if (magic == NULL || magic->equipment == NULL || magic->gates == NULL ||
            magic->death == NULL || magic->notifications == NULL) return 0;
        if (magic->equipment->aftermath == NULL || magic->equipment->aftermath->broken == NULL ||
            magic->equipment->aftermath->broken->removal == NULL) return 0;
        slot->sabotage_equipment.types = magic->equipment->flags;
        slot->sabotage_equipment.protection = magic->equipment->protection;
        slot->sabotage_removal = *magic->equipment->aftermath->broken->removal;
        slot->sabotage_removal.skills = &slot->skills;
        if (!cg_battle_dispatch_bind_sabotage_counter(&slot->counter, &slot->sabotage)) return 0;
        slot->physical_equipment.wear = magic->equipment->wear;
        slot->physical_equipment.floors = magic->equipment->floors;
        slot->physical_equipment.hints = magic->equipment->hints;
        slot->physical_equipment.protection = magic->equipment->protection;
        slot->physical_equipment.types = magic->equipment->flags;
        slot->physical_equipment.aftermath = magic->equipment->aftermath;
        slot->gates = *magic->gates;
        slot->resolution = *magic->death;
        slot->death_notifications = *magic->notifications;
        slot->sacrifice_damage.wear = magic->equipment->wear;
        slot->sacrifice_damage.floors = magic->equipment->floors;
        slot->sacrifice_damage.hints = magic->equipment->hints;
        slot->sacrifice_damage.protection = magic->equipment->protection;
        slot->sacrifice_damage.types = magic->equipment->flags;
        slot->sacrifice_damage.aftermath = magic->equipment->aftermath;
    }
    return cg_game_resources_bind_battle_return(resources, NULL) && bind_watch(storage) &&
        cg_login_network_bind_party_leave(&resources->network,
            resources->pools->characters, &storage->party_leave_binding, &storage->party_leave);
}
