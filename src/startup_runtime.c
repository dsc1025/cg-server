#define _POSIX_C_SOURCE 200809L

#include "startup_runtime.h"
#include "startup_options.h"
#include "startup_battle.h"
#include "character_identity.h"
#include "guild_sqlite.h"

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    cg_game_resources *resources;
    struct {
        cg_ship_route route;
        cg_ship_runtime state;
    } *ships;
    cg_game_service_context service;
    cg_game_service *running;
    cg_startup_battle *battle;
    pthread_mutex_t random_mutex;
    int random_mutex_initialized;
    cg_dungeon_random random;
    cg_dungeon_random pet_shuffle;
    cg_dungeon_mt_random selection_random;
    cg_dungeon_mt_random identity_random;
    cg_character_identity identity;
    cg_login_selection_context selection;
    cg_login_inventory_action_context inventory;
    cg_character_inventory_move_context movement;
    cg_game_session_context sessions;
    cg_login_character_status_context status;
    cg_login_growth_context growth;
    cg_login_pet_action_context pet_actions;
    cg_character_pet_state_context pet_states;
    cg_character_pet_drop_context pet_drop;
    cg_character_gold_drop_context gold_drop;
    cg_character_gold_watch_context gold_watch;
    cg_character_pet_watch_expiry_context pet_watch;
    cg_login_pet_watch_binding pet_watch_binding;
    cg_character_pet_watch_reaction_context pet_watch_reaction;
    cg_character_pet_walk_step_context pet_walk;
    cg_login_item_watch_binding item_watch_binding;
    cg_character_item_watch_context item_watch;
    cg_login_item_expiry_binding item_expiry_binding;
    cg_character_item_expiry_context item_expiry;
    cg_character_pet_pickup_context pet_pickup;
    cg_character_gold_pickup_context gold_pickup;
    cg_character_item_pickup_context item_pickup;
    cg_character_pickup_context pickup;
    cg_character_key_use_context keys;
    cg_character_box_open_context boxes;
    cg_character_item_drop_position_context item_drop_position;
    cg_character_item_ground_context item_ground;
    cg_character_item_drop_context item_drop;
    cg_login_character_action_context character_actions;
    cg_login_entry_tail_context entry_tail;
    cg_character_creation_options creation;
    cg_character_item_activation_context item_activation;
    int32_t incense_floors[100];
    cg_character_item_target_context item_targets;
    cg_login_item_use_binding item_use_binding;
    cg_character_item_use_context item_use;
    cg_character_item_consumption_context item_consumption;
    cg_dungeon_runtime_table item_dungeons;
    cg_character_skill_execution_context skills;
    cg_character_item_work_prepare_context mark_prepare;
    cg_character_item_work_execution_context mark;
    cg_character_judge_prepare_context judge_prepare;
    cg_character_item_work_prepare_context repair_prepare;
    cg_character_judge_execution_context judge;
    cg_character_item_work_execution_context repair;
    cg_character_work_pet_context work_pet;
    cg_character_recipe_experience_context work_experience;
    cg_character_gather_selection_context gather_selection;
    cg_character_gather_settlement_context gather_settlement;
    cg_character_gather_execution_context gather;
    cg_character_cooking_equipment_context cooking;
    cg_character_recipe_consumption_context recipe_consumption;
    cg_character_recipe_finish_context recipe_finish;
    cg_character_recipe_material_context recipe_material;
    cg_character_recipe_pet_context recipe_pet;
    cg_character_recipe_prepare_context recipe_prepare;
    cg_character_recipe_production_context recipe_production;
    cg_character_recipe_completion_context recipe_completion;
    cg_character_recipe_execution_context recipe;
    cg_battle_network_context notifications;
    cg_character_pet_source_context pet_source;
    cg_character_pet_creation_context pet_creation;
    cg_guild_registry guilds;
    cg_character_login_gate_context login_gate;
    int32_t loop_milliseconds;
    int32_t next_box_time;
    int box_generation_failed;
    const char *binding_stage;
} startup_runtime;

static volatile sig_atomic_t stop_requested;

static void request_stop(int signal_number)
{
    (void)signal_number;
    stop_requested = 1;
}

static int clock_value(void *context, int id, int64_t *value)
{
    struct timespec now;

    (void)context;
    if (value == NULL || (id != 0 && id != 1) ||
        clock_gettime(id == 0 ? CLOCK_REALTIME : CLOCK_MONOTONIC, &now) != 0 ||
        now.tv_sec < 0 || (uint64_t)now.tv_sec > (uint64_t)INT64_MAX / UINT64_C(1000000000)) return 0;
    *value = (int64_t)now.tv_sec * INT64_C(1000000000) + now.tv_nsec;
    return 1;
}

static int random_range(void *context, int minimum, int maximum)
{
    startup_runtime *runtime = context;
    int value = minimum;

    pthread_mutex_lock(&runtime->random_mutex);
    cg_dungeon_random_range(&runtime->random, minimum, maximum, &value);
    pthread_mutex_unlock(&runtime->random_mutex);
    return value;
}

static uint32_t random_full(void *context)
{
    startup_runtime *runtime = context;
    uint32_t value = 0;

    pthread_mutex_lock(&runtime->random_mutex);
    cg_dungeon_mt_next(&runtime->selection_random, &value);
    pthread_mutex_unlock(&runtime->random_mutex);
    return value;
}

static int identity_value(void *context, char output[64])
{
    startup_runtime *runtime = context;
    int result;

    pthread_mutex_lock(&runtime->random_mutex);
    result = cg_character_identity_generate(&runtime->identity, output);
    pthread_mutex_unlock(&runtime->random_mutex);
    return result;
}

static int initialize_random(startup_runtime *runtime)
{
    int64_t epoch;
    int64_t monotonic;
    uint32_t seed;

    if (!clock_value(NULL, 0, &epoch) || !clock_value(NULL, 1, &monotonic) ||
        pthread_mutex_init(&runtime->random_mutex, NULL) != 0) return 0;
    runtime->random_mutex_initialized = 1;
    seed = (uint32_t)epoch ^ (uint32_t)((uint64_t)epoch >> 32) ^ (uint32_t)monotonic ^ (uint32_t)getpid();
    if (!cg_dungeon_random_seed(&runtime->random, seed % UINT32_C(2147483646) + 1) ||
        !cg_dungeon_random_seed(&runtime->pet_shuffle, (seed + 1u) % UINT32_C(2147483646) + 1)) return 0;
    cg_dungeon_mt_seed(&runtime->selection_random, seed);
    cg_dungeon_mt_seed(&runtime->identity_random, seed + 1u);
    return cg_character_identity_init(&runtime->identity, &runtime->identity_random, clock_value, NULL);
}

static void sleep_milliseconds(int32_t milliseconds, int interruptible)
{
    struct timespec delay;

    if (milliseconds <= 0) return;
    delay.tv_sec = milliseconds / 1000;
    delay.tv_nsec = (long)(milliseconds % 1000) * 1000000L;
    while (nanosleep(&delay, &delay) != 0 && errno == EINTR) {
        if (interruptible && stop_requested) break;
    }
}

static void pet_growth_audit(void *context, const cg_character_runtime *owner,
                                const cg_character_pet_slot *pet, const char *message)
{
    (void)context;
    fprintf(stdout, "Pet growth: character=%d pet=%d action=%s\n",
        owner->number, pet->number, message);
}

static void work_recalculate(void *context, cg_character_runtime *owner)
{
    startup_runtime *runtime = context;

    if (cg_battle_network_recalculate(&runtime->notifications, owner->number) == 1 &&
        owner->state.integers[0] == 1) {
        cg_character_pool_prepare_head_covers(runtime->resources->pools->characters, owner->number,
            runtime->selection.head_covers, runtime->selection.head_gear, runtime->selection.head_mode);
    }
}

static void work_inventory_updated(void *context, cg_character_runtime *owner, int slot)
{
    startup_runtime *runtime = context;

    cg_battle_network_equipment_updated(&runtime->notifications, owner->number, slot);
}

static void work_owner_updated(void *context, cg_character_runtime *owner, uint32_t mask)
{
    startup_runtime *runtime = context;

    cg_battle_network_player_primary(&runtime->notifications, owner->number, mask);
}

static void work_party_updated(void *context, cg_character_runtime *owner)
{
    startup_runtime *runtime = context;

    cg_login_network_character_party(&runtime->resources->network, owner);
}

static void work_fever_updated(void *context, cg_character_runtime *owner)
{
    startup_runtime *runtime = context;

    cg_battle_network_fever_updated(&runtime->notifications, owner->number, owner->fever_deadline != 0);
}

static void mark_rejected(void *context, cg_character_runtime *owner, cg_character_judge_rejection reason)
{
    startup_runtime *runtime = context;
    int message;

    switch (reason) {
    case CG_CHARACTER_ITEM_WORK_OTHER_OWNER: message = 768; break;
    case CG_CHARACTER_ITEM_WORK_UNIDENTIFIED: message = 769; break;
    case CG_CHARACTER_ITEM_WORK_STACKABLE: message = 770; break;
    case CG_CHARACTER_JUDGE_NO_MP: message = 775; break;
    case CG_CHARACTER_JUDGE_NO_FEVER:
        cg_battle_network_check_fever(&runtime->notifications, owner->number);
        return;
    default: return;
    }
    cg_battle_network_text(&runtime->notifications, owner->number,
        cg_localized_message_get(runtime->resources->data->localized_messages, message));
}

static void work_parameters_updated(void *context, cg_character_runtime *owner)
{
    startup_runtime *runtime = context;

    cg_battle_network_player_secondary(&runtime->notifications, owner->number, UINT32_C(0x800));
}

static void work_skill_levels_updated(void *context, cg_character_runtime *owner, int slot)
{
    startup_runtime *runtime = context;

    cg_battle_network_skill_updated(&runtime->notifications, owner->number, slot);
}

static void work_skill_updated(void *context, cg_character_runtime *owner, int slot)
{
    startup_runtime *runtime = context;

    cg_battle_network_skill_summary(&runtime->notifications, owner->number, slot,
        runtime->resources->data->skills->experience);
}

static void work_check_titles(void *context, cg_character_runtime *owner)
{
    startup_runtime *runtime = context;

    cg_battle_network_return_titles(&runtime->notifications, owner->number);
}

static void work_injured(void *context, cg_character_runtime *owner)
{
    startup_runtime *runtime = context;

    cg_login_network_character_injury(&runtime->resources->network, owner);
}

static void work_injury_updated(void *context, cg_character_runtime *owner)
{
    work_owner_updated(context, owner, UINT32_MAX);
}

static void work_bonuses_notified(void *context, cg_character_runtime *owner, const int32_t bonuses[3])
{
    uint32_t mask = (bonuses[0] != 0 ? UINT32_C(0x400) : 0) |
                    (bonuses[1] != 0 ? UINT32_C(0x800) : 0) |
                    (bonuses[2] != 0 ? UINT32_C(0x1000) : 0);

    if (mask != 0) work_owner_updated(context, owner, mask);
}

static void work_skill_audited(void *context, cg_character_runtime *owner, int skill_id,
                                int32_t before, int32_t after, int32_t amount)
{
    (void)context;
    fprintf(stdout, "Work skill: character=%d skill=%d before=%d after=%d amount=%d\n",
        owner->number, skill_id, (int)before, (int)after, (int)amount);
}

static void work_exhausted(void *context, cg_character_runtime *owner, const cg_character_item *item)
{
    (void)context;
    fprintf(stdout, "Work item exhausted: character=%d template=%d\n", owner->number, item->fields[0]);
}

static void work_pet_updated(void *context, cg_character_runtime *owner, int slot, uint32_t mask)
{
    startup_runtime *runtime = context;

    cg_battle_network_pet_changed(&runtime->notifications, owner->number, slot, mask);
}

static void item_work_rejected(void *context, cg_character_runtime *owner, cg_character_judge_rejection reason)
{
    startup_runtime *runtime = context;
    int message;

    switch (reason) {
    case CG_CHARACTER_JUDGE_IDENTIFIED: message = 767; break;
    case CG_CHARACTER_ITEM_WORK_UNIDENTIFIED: message = 771; break;
    case CG_CHARACTER_ITEM_WORK_UNREPAIRABLE: message = 772; break;
    case CG_CHARACTER_ITEM_WORK_WRONG_TYPE: message = 773; break;
    case CG_CHARACTER_ITEM_WORK_FULL_DURABILITY: message = 774; break;
    case CG_CHARACTER_GATHER_NO_SPACE: message = 1273; break;
    default:
        mark_rejected(context, owner, reason);
        return;
    }
    cg_battle_network_text(&runtime->notifications, owner->number,
        cg_localized_message_get(runtime->resources->data->localized_messages, message));
}

static void gather_created(void *context, cg_character_runtime *owner, int item_id)
{
    (void)context;
    fprintf(stdout, "Gather item: character=%d template=%d\n", owner->number, item_id);
}

static void gather_protection_used(void *context, cg_character_runtime *owner,
                                    const cg_character_item *item, int broken)
{
    (void)context;
    fprintf(stdout, "Gather protection: character=%d template=%d broken=%d\n",
        owner->number, item->fields[0], broken);
}

static void gather_restored(void *context, cg_character_runtime *owner,
                                const cg_character_item *item, int32_t amount)
{
    work_owner_updated(context, owner, UINT32_C(8));
    fprintf(stdout, "Gather MP: character=%d template=%d amount=%d\n",
        owner->number, item->fields[0], (int)amount);
}

static void recipe_item_audited(void *context, cg_character_runtime *owner, const cg_character_item *item)
{
    (void)context;
    fprintf(stdout, "Production item: character=%d template=%d\n", owner->number, item->fields[0]);
}

static void recipe_material_recorded(void *context, cg_character_runtime *owner,
                                        const cg_character_item *item, int32_t quantity)
{
    (void)context;
    fprintf(stdout, "Production material: character=%d template=%d quantity=%d\n",
        owner->number, item->fields[0], (int)quantity);
}

static void recipe_no_space(void *context, cg_character_runtime *owner)
{
    startup_runtime *runtime = context;

    cg_battle_network_text(&runtime->notifications, owner->number,
        cg_localized_message_get(runtime->resources->data->localized_messages, 509));
}

static void bind_recipe(startup_runtime *runtime)
{
    cg_game_resources *resources = runtime->resources;

    runtime->cooking.audited = recipe_item_audited;
    runtime->cooking.exhausted = work_exhausted;
    runtime->cooking.updated = work_inventory_updated;
    runtime->cooking.context = runtime;
    runtime->recipe_consumption.recorded = recipe_material_recorded;
    runtime->recipe_consumption.destroyed = recipe_item_audited;
    runtime->recipe_consumption.updated = work_inventory_updated;
    runtime->recipe_consumption.context = runtime;
    runtime->recipe_finish.consumption = &runtime->recipe_consumption;
    runtime->recipe_finish.extra_audited = recipe_item_audited;
    runtime->recipe_finish.created = recipe_item_audited;
    runtime->recipe_finish.context = runtime;
    runtime->recipe_material.materials = resources->data->items->materials;
    runtime->recipe_material.mappings = &resources->data->items->mappings;
    runtime->recipe_material.random = random_range;
    runtime->recipe_material.random_context = runtime;
    runtime->recipe_pet.calculation = &resources->pools->calculation;
    runtime->recipe_pet.rebirth = resources->data->rebirth;
    runtime->recipe_pet.cooking = &runtime->cooking;
    runtime->recipe_pet.maximum_items = runtime->selection.maximum_items;
    runtime->recipe_pet.level_limit_enabled = runtime->work_pet.level_limit_enabled;
    runtime->recipe_pet.random = random_range;
    runtime->recipe_pet.random_context = runtime;
    runtime->recipe_pet.exhausted = work_exhausted;
    runtime->recipe_pet.inventory_updated = work_inventory_updated;
    runtime->recipe_pet.pet_updated = work_pet_updated;
    runtime->recipe_pet.context = runtime;
    runtime->recipe_prepare.recipes = resources->data->items->recipes;
    runtime->recipe_prepare.templates = resources->data->items->templates;
    runtime->recipe_prepare.skills = resources->data->skills->skills;
    runtime->recipe_prepare.jobs = resources->data->skills->jobs;
    runtime->recipe_prepare.techs = resources->data->skills->techs;
    runtime->recipe_prepare.rebirth = resources->data->rebirth;
    runtime->recipe_prepare.cooking = &runtime->cooking;
    runtime->recipe_prepare.maximum_items = runtime->selection.maximum_items;
    runtime->recipe_prepare.maximum_level = runtime->judge_prepare.maximum_level;
    runtime->recipe_prepare.fever_hours = runtime->mark_prepare.fever_hours;
    runtime->recipe_prepare.random = random_range;
    runtime->recipe_prepare.random_context = runtime;
    runtime->recipe_prepare.fever_updated = work_fever_updated;
    runtime->recipe_prepare.no_space = recipe_no_space;
    runtime->recipe_prepare.speed_check_enabled = runtime->judge_prepare.speed_check_enabled;
    runtime->recipe_prepare.speed_block = runtime->judge_prepare.speed_block;
    runtime->recipe_prepare.context = runtime;
    runtime->recipe_production.factory = &resources->pools->item_factory;
    runtime->recipe_production.material = &runtime->recipe_material;
    runtime->recipe_production.pet = &runtime->recipe_pet;
    runtime->recipe_production.finish = &runtime->recipe_finish;
    runtime->recipe_production.skills = resources->data->skills->skills;
    runtime->recipe_production.jobs = resources->data->skills->jobs;
    runtime->recipe_production.experience = resources->data->skills->experience;
    runtime->recipe_production.gain = &runtime->work_experience;
    runtime->recipe_production.maximum_fame = resources->pools->fame.maximum;
    runtime->recipe_production.fever_hours = runtime->mark_prepare.fever_hours;
    runtime->recipe_production.fever_updated = work_fever_updated;
    runtime->recipe_production.fever_context = runtime;
    runtime->recipe_production.recalculate = work_recalculate;
    runtime->recipe_production.owner_updated = work_owner_updated;
    runtime->recipe_production.parameters_updated = work_parameters_updated;
    runtime->recipe_production.skill_levels_updated = work_skill_levels_updated;
    runtime->recipe_production.skill_updated = work_skill_updated;
    runtime->recipe_production.context = runtime;
    runtime->recipe_completion.skills = resources->data->skills->skills;
    runtime->recipe_completion.rebirth = resources->data->rebirth;
    runtime->recipe_completion.fever_hours = runtime->mark_prepare.fever_hours;
    runtime->recipe_completion.injury_threshold = cg_primary_config_integer(resources->primary, "mergeinjuryrate", 100);
    runtime->recipe_completion.random = random_range;
    runtime->recipe_completion.random_context = runtime;
    runtime->recipe_completion.check_titles = work_check_titles;
    runtime->recipe_completion.recalculate = work_recalculate;
    runtime->recipe_completion.fever_updated = work_fever_updated;
    runtime->recipe_completion.parameters_updated = work_parameters_updated;
    runtime->recipe_completion.injured = work_injured;
    runtime->recipe_completion.injury_updated = work_injury_updated;
    runtime->recipe_completion.owner_updated = work_owner_updated;
    runtime->recipe_completion.party_updated = work_party_updated;
    runtime->recipe_completion.bonuses_notified = work_bonuses_notified;
    runtime->recipe_completion.context = runtime;
    runtime->recipe.prepare = &runtime->recipe_prepare;
    runtime->recipe.production = &runtime->recipe_production;
    runtime->recipe.completion = &runtime->recipe_completion;
    runtime->skills.recipe = &runtime->recipe;
}

static int bind_skills(startup_runtime *runtime)
{
    cg_game_resources *resources = runtime->resources;

    runtime->mark_prepare.skills = resources->data->skills->skills;
    runtime->mark_prepare.jobs = resources->data->skills->jobs;
    runtime->mark_prepare.techs = resources->data->skills->techs;
    runtime->mark_prepare.rebirth = resources->data->rebirth;
    runtime->mark_prepare.fever_hours = cg_primary_config_integer(resources->primary, "fevermax", 6);
    if (runtime->mark_prepare.fever_hours < 1) runtime->mark_prepare.fever_hours = 1;
    runtime->mark_prepare.random = random_range;
    runtime->mark_prepare.random_context = runtime;
    runtime->mark_prepare.fever_updated = work_fever_updated;
    runtime->mark_prepare.rejected = mark_rejected;
    runtime->mark_prepare.context = runtime;
    runtime->mark.prepare = &runtime->mark_prepare;
    runtime->mark.recalculate = work_recalculate;
    runtime->mark.inventory_updated = work_inventory_updated;
    runtime->mark.owner_updated = work_owner_updated;
    runtime->mark.party_updated = work_party_updated;
    runtime->mark.context = runtime;
    runtime->skills.mark = &runtime->mark;
    runtime->judge_prepare = runtime->mark_prepare;
    runtime->judge_prepare.maximum_level = cg_primary_config_integer(resources->primary, "maxcraftskilllevel", 11);
    if (runtime->judge_prepare.maximum_level < 0) runtime->judge_prepare.maximum_level = 11;
    if (runtime->judge_prepare.maximum_level > 30) runtime->judge_prepare.maximum_level = 30;
    runtime->judge_prepare.rejected = item_work_rejected;
    runtime->judge_prepare.enforce_level = cg_primary_config_integer(resources->primary, "judgeitemlvcheck", 1) != 0;
    runtime->judge_prepare.speed_check_enabled = cg_primary_config_integer(resources->primary, "anitcheatingflg", 1) != 0;
    runtime->judge_prepare.speed_block = cg_primary_config_integer(resources->primary, "highspeedblock", 1);
    runtime->repair_prepare = runtime->judge_prepare;
    runtime->repair_prepare.enforce_level = cg_primary_config_integer(resources->primary, "repairitemlvcheck", 1) != 0;
    runtime->work_pet.calculation = &resources->pools->calculation;
    runtime->work_pet.level_limit_enabled = cg_primary_config_integer(resources->primary, "usepettrainmax", 0);
    runtime->work_pet.random = random_range;
    runtime->work_pet.random_context = runtime;
    runtime->work_pet.exhausted = work_exhausted;
    runtime->work_pet.inventory_updated = work_inventory_updated;
    runtime->work_pet.pet_updated = work_pet_updated;
    runtime->work_pet.context = runtime;
    runtime->work_experience.base = cg_primary_config_integer(resources->primary, "productskillexprate", 1);
    /* Sample database command 8 is a no-op; population factors normalize to one. */
    runtime->work_experience.scale = 1;
    runtime->work_experience.divisor = 1;
    runtime->judge = runtime->mark;
    runtime->judge.prepare = &runtime->judge_prepare;
    runtime->judge.experience = resources->data->skills->experience;
    runtime->judge.gain = &runtime->work_experience;
    runtime->judge.recipes = resources->data->items->recipes;
    runtime->judge.templates = resources->data->items->templates;
    runtime->judge.pet = &runtime->work_pet;
    runtime->judge.maximum_fame = resources->pools->fame.maximum;
    runtime->judge.check_titles = work_check_titles;
    runtime->judge.parameters_updated = work_parameters_updated;
    runtime->judge.skill_levels_updated = work_skill_levels_updated;
    runtime->judge.skill_updated = work_skill_updated;
    runtime->judge.skill_audited = work_skill_audited;
    runtime->judge.injured = work_injured;
    runtime->judge.injury_updated = work_injury_updated;
    runtime->judge.bonuses_notified = work_bonuses_notified;
    runtime->repair = runtime->judge;
    runtime->repair.prepare = &runtime->repair_prepare;
    runtime->skills.judge = &runtime->judge;
    runtime->skills.repair = &runtime->repair;
    runtime->gather_selection.areas = resources->data->maps->tech_areas;
    runtime->gather_selection.templates = resources->data->items->templates;
    runtime->gather_selection.maximum_items = runtime->selection.maximum_items;
    runtime->gather_selection.random = random_range;
    runtime->gather_selection.random_context = runtime;
    runtime->gather_settlement.maximum_items = runtime->selection.maximum_items;
    runtime->gather_settlement.injury_threshold = cg_primary_config_integer(resources->primary, "gatherinjuryrate", 200);
    runtime->gather_settlement.random = random_range;
    runtime->gather_settlement.random_context = runtime;
    runtime->gather_settlement.protection_used = gather_protection_used;
    runtime->gather_settlement.protection_broken = work_exhausted;
    runtime->gather_settlement.inventory_updated = work_inventory_updated;
    runtime->gather_settlement.recalculate = work_recalculate;
    runtime->gather_settlement.owner_updated = work_owner_updated;
    runtime->gather_settlement.parameters_updated = work_parameters_updated;
    runtime->gather_settlement.injured = work_injured;
    runtime->gather_settlement.injury_updated = work_injury_updated;
    runtime->gather_settlement.restored = gather_restored;
    runtime->gather_settlement.context = runtime;
    runtime->gather.work = &runtime->judge;
    runtime->gather.selection = &runtime->gather_selection;
    runtime->gather.factory = &resources->pools->item_factory;
    runtime->gather.settlement = &runtime->gather_settlement;
    runtime->gather.speed_check_enabled = cg_primary_config_integer(resources->primary, "anitcheatingflg", 1) != 0;
    runtime->gather.created = gather_created;
    runtime->gather.context = runtime;
    runtime->skills.gather = &runtime->gather;
    bind_recipe(runtime);
    return cg_game_resources_bind_skills(resources, &runtime->service, &runtime->skills);
}

static int pet_state_character_kind(void *context, int number)
{
    startup_runtime *runtime = context;
    cg_character_pool *pool = runtime->resources->pools->characters;
    cg_character_runtime *character = cg_character_pool_get(pool, number);
    const cg_character_pet_slot *pet;

    if (character != NULL) return character->state.integers[0];
    pet = cg_character_pool_pet_by_number(pool, number);
    return pet == NULL ? 0 : pet->pet.fields[0];
}

static void item_drop_unequip(void *context, cg_character_runtime *owner, int slot)
{
    startup_runtime *runtime = context;
    cg_character_inventory_entry *item = cg_character_pool_inventory_item(
        runtime->resources->pools->characters, owner->number, 0, slot);

    if (item != NULL && runtime->movement.detach != NULL)
        runtime->movement.detach(runtime->movement.context, &item->item);
}

static int item_drop_recalculate(void *context, cg_character_runtime *owner)
{
    int32_t image = owner->state.integers[1];
    int32_t effects[3];

    memcpy(effects, owner->head_effects, sizeof(effects));
    work_recalculate(context, owner);
    return image != owner->state.integers[1] || memcmp(effects, owner->head_effects, sizeof(effects)) != 0;
}

static void ground_gold_expired(void *context, const cg_map_object *object)
{
    (void)context;
    fprintf(stdout, "Ground gold expired: object=%d\n", object->number);
}

static void ground_pet_expired(void *context, const cg_character_pet_slot *pet)
{
    (void)context;
    fprintf(stdout, "Ground pet expired: number=%d\n", pet->number);
}

static void ground_item_expired(void *context, const cg_character_item *item, const cg_map_object *object)
{
    (void)context;
    fprintf(stdout, "Ground item expired: object=%d template=%d\n", object->number, item->fields[0]);
}

static void ground_box_expired(void *context, int group, int floor)
{
    startup_runtime *runtime = context;
    cg_game_resources *resources = runtime->resources;

    cg_item_box_runtime_remove_floor(&resources->pools->boxes, resources->data->maps->maps,
        resources->data->maps->dungeon_configs, group, floor);
}

static int bind_item_watch(startup_runtime *runtime)
{
    cg_game_resources *resources = runtime->resources;
    int32_t delete_time = 0;

    cg_setup_config_integer(resources->setup, "Itemdeletetime", &delete_time);
    runtime->item_watch_binding.network = &resources->network;
    runtime->item_watch_binding.messages = resources->data->localized_messages;
    runtime->item_watch_binding.configuration.delete_time = (uint32_t)delete_time;
    runtime->item_watch_binding.configuration.scan_characters = resources->network.count;
    runtime->item_watch_binding.configuration.maximum_items = runtime->selection.maximum_items;
    runtime->item_watch_binding.configuration.expired = ground_item_expired;
    runtime->item_watch_binding.configuration.house_key_expired = ground_box_expired;
    runtime->item_watch_binding.configuration.context = runtime;
    if (!cg_login_network_prepare_item_watch(&runtime->item_watch_binding, &runtime->item_watch)) return 0;
    resources->network.item_watch = &runtime->item_watch;
    return 1;
}

static void pickup_pet_recalculate(void *context, cg_character_runtime *owner, int slot)
{
    startup_runtime *runtime = context;

    cg_battle_network_pet_recalculate(&runtime->notifications, owner->number, slot);
}

static int bind_sessions(startup_runtime *runtime)
{
    cg_game_resources *resources = runtime->resources;
    const cg_primary_config *primary = resources->primary;
    cg_login_riding_context riding = {0};

    runtime->movement.jobs = resources->data->skills->jobs;
    runtime->movement.level_limit = cg_primary_config_integer(primary, "maxlevel", 130);
    runtime->inventory.movement = &runtime->movement;
    if (!cg_game_resources_bind_service(resources, &runtime->service,
                                          &runtime->selection, &runtime->inventory)) return 0;
    runtime->sessions.state.status = &runtime->status;
    runtime->sessions.entry.tail = &runtime->entry_tail;
    if (!cg_game_resources_bind_sessions(resources, &runtime->service, &runtime->inventory, &runtime->sessions) ||
        !cg_game_resources_bind_riding(resources, &runtime->service, &riding)) return 0;
    runtime->growth.status = resources->network.inventory_actions->state->status;
    runtime->growth.calculation = &resources->pools->calculation;
    runtime->growth.loyalty = &resources->pools->loyalty;
    runtime->growth.pet_audit = pet_growth_audit;
    resources->network.growth = &runtime->growth;
    runtime->pet_states.maps = resources->data->maps->maps;
    runtime->pet_states.tiles = resources->data->maps->tiles;
    runtime->pet_states.character_kind = pet_state_character_kind;
    runtime->pet_states.context = runtime;
    runtime->pet_actions.states = &runtime->pet_states;
    runtime->pet_drop.maps = resources->data->maps->maps;
    runtime->pet_drop.tiles = resources->data->maps->tiles;
    runtime->pet_drop.rooms = resources->data->house_rooms;
    runtime->pet_actions.drop = &runtime->pet_drop;
    runtime->gold_drop.maps = resources->data->maps->maps;
    runtime->gold_drop.tiles = resources->data->maps->tiles;
    runtime->gold_drop.limit_units = cg_primary_config_integer(primary, "maxgoldhave", 1);
    if (runtime->gold_drop.limit_units < 1) runtime->gold_drop.limit_units = 1;
    runtime->pet_actions.gold_drop = &runtime->gold_drop;
    cg_setup_config_integer(resources->setup, "golddeletetime", &runtime->gold_watch.delete_time);
    runtime->gold_watch.expired = ground_gold_expired;
    runtime->gold_watch.context = &resources->network;
    resources->network.gold_watch = &runtime->gold_watch;
    cg_setup_config_integer(resources->setup, "Petdeletetime", &runtime->pet_watch.delete_time);
    runtime->pet_watch.expired = ground_pet_expired;
    resources->network.pet_watch_expiry = &runtime->pet_watch;
    runtime->item_drop_position.maps = resources->data->maps->maps;
    runtime->item_drop_position.tiles = resources->data->maps->tiles;
    runtime->item_drop_position.rooms = resources->data->house_rooms;
    runtime->item_drop.position = &runtime->item_drop_position;
    runtime->item_drop.ground = &runtime->item_ground;
    runtime->item_drop.unequip = item_drop_unequip;
    runtime->item_drop.recalculate = item_drop_recalculate;
    runtime->item_drop.context = runtime;
    runtime->item_drop.messages = resources->data->localized_messages;
    runtime->item_drop.random = random_range;
    runtime->item_drop.random_context = runtime;
    runtime->pet_actions.item_drop = &runtime->item_drop;
    runtime->pet_pickup.maximum_level_difference = cg_primary_config_integer(primary, "petpickchecklv", 5);
    runtime->pet_pickup.recalculate = pickup_pet_recalculate;
    runtime->pet_pickup.context = runtime;
    runtime->gold_pickup.limit_units = runtime->gold_drop.limit_units;
    runtime->item_pickup.maximum_items = runtime->selection.maximum_items;
    runtime->item_pickup.recalculate = work_recalculate;
    runtime->item_pickup.context = runtime;
    runtime->pickup.pet = &runtime->pet_pickup;
    runtime->pickup.gold = &runtime->gold_pickup;
    runtime->pickup.item = &runtime->item_pickup;
    runtime->pet_actions.pickup_actions = &runtime->pickup;
    runtime->pet_actions.status = runtime->inventory.state->status;
    runtime->pet_actions.skills = runtime->inventory.state->pet_skills;
    runtime->pet_actions.inventory = runtime->inventory.state->inventory;
    runtime->pet_actions.messages = resources->data->localized_messages;
    resources->network.pet_actions = &runtime->pet_actions;
    runtime->character_actions.morphs = resources->data->morph_puk2;
    resources->network.character_actions = &runtime->character_actions;
    runtime->creation.item_limit = cg_primary_config_integer(primary, "defaultbagsize", 28);
    cg_setup_config_integer(resources->setup, "walkinterval", &runtime->creation.walk_interval);
    runtime->creation.power = cg_primary_config_integer(primary, "initsta", 50);
    runtime->creation.dex = cg_primary_config_integer(primary, "initdex", 50);
    runtime->creation.intelligence = cg_primary_config_integer(primary, "initint", 50);
    runtime->creation.charm = cg_primary_config_integer(primary, "initcharm", 60);
    runtime->creation.fame = cg_primary_config_integer(primary, "initfame", 1000);
    runtime->creation.debuggers = resources->data->debuggers;
    return cg_login_network_bind_creation(&resources->network, &runtime->creation, &resources->pools->item_factory) &&
        bind_item_watch(runtime);
}

static int generate_box(void *context, int initial_fill)
{
    startup_runtime *runtime = context;
    cg_game_resources *resources = runtime->resources;
    cg_game_pools *pools = resources->pools;
    cg_item_box_pending pending;
    cg_character_inventory_entry *item;
    cg_character_item_ground_context ground = {0};
    int prepared;
    int number;
    int object;

    if (runtime->box_generation_failed) return 0;
    if (pthread_mutex_lock(&runtime->random_mutex) != 0) {
        runtime->box_generation_failed = 1;
        return 0;
    }
    prepared = cg_item_box_prepare(&pools->boxes, resources->data->maps->maps,
        resources->data->maps->tiles, resources->data->maps->dungeon_configs,
        initial_fill, &runtime->random, &runtime->selection_random, &pending);
    pthread_mutex_unlock(&runtime->random_mutex);
    if (prepared != 1) {
        if (prepared < 0) runtime->box_generation_failed = 1;
        return 0;
    }
    number = cg_item_pool_generate(pools->items, &pools->item_factory, pending.spec.item_id,
                                      (uint32_t)resources->network.current_time);
    if (number < 0) return 0;
    item = cg_item_pool_get(pools->items, number);
    item->item.strings[6][0] = '\0';
    item->item.fields[72] = pending.spec.level;
    if (random_range(runtime, 0, 1) == 1) {
        uint32_t level = (uint32_t)item->item.fields[1] + 1u;

        item->item.fields[1] = level <= INT32_MAX ? (int32_t)level :
                                  -1 - (int32_t)(UINT32_MAX - level);
    }
    object = cg_character_pool_place_item(pools->characters, number, 1, (int)pending.map->id,
        pending.x, pending.y, (uint32_t)resources->network.current_time, &ground);
    if (object < 0) {
        cg_item_pool_release(pools->items, number);
        return 0;
    }
    if (!cg_item_box_runtime_placed(&pools->boxes, pending.index)) {
        cg_map_objects_remove(pools->objects, object);
        cg_item_pool_release(pools->items, number);
        runtime->box_generation_failed = 1;
        return 0;
    }
    if (!cg_login_network_ground_item_created(&resources->network, pools->characters,
                                                cg_map_objects_get(pools->objects, object))) {
        runtime->box_generation_failed = 1;
    }
    return 1;
}

static int step_boxes(startup_runtime *runtime)
{
    cg_game_resources *resources = runtime->resources;
    cg_map_registry *maps = resources->data->maps->maps;
    uint32_t seconds = (uint32_t)resources->network.current_time;
    int32_t now = seconds <= INT32_MAX ? (int32_t)seconds :
                     -1 - (int32_t)(UINT32_MAX - seconds);
    int result;

    if (!cg_map_registry_lock(maps)) return 0;
    result = cg_item_box_tick(&resources->pools->boxes, resources->data->gene_box_rates,
                                 now, &runtime->next_box_time, generate_box, runtime);
    cg_map_registry_unlock(maps);
    return result >= 0 && !runtime->box_generation_failed;
}

static int bind_pet_watch(startup_runtime *runtime)
{
    cg_game_resources *resources = runtime->resources;
    const cg_login_walk_action_context *walk = resources->network.walk_actions;

    if (walk == NULL || walk->queue == NULL || walk->queue->player_step == NULL ||
        walk->queue->player_step->walk == NULL) return 0;
    runtime->pet_walk.pool = resources->pools->characters;
    runtime->pet_walk.walk = walk->queue->player_step->walk;
    runtime->pet_watch_reaction.random = random_range;
    runtime->pet_watch_reaction.context = runtime;
    runtime->pet_watch_binding.network = &resources->network;
    runtime->pet_watch_binding.configuration = runtime->pet_watch;
    runtime->pet_watch_binding.configuration.reaction = &runtime->pet_watch_reaction;
    runtime->pet_watch_binding.walk = &runtime->pet_walk;
    return cg_login_network_prepare_pet_watch(&runtime->pet_watch_binding, &runtime->pet_watch);
}

static void inventory_expiry_audit(void *context, const cg_character_runtime *owner,
                                    const cg_character_item *item, const char *message)
{
    (void)context;
    fprintf(stdout, "Inventory item expired: character=%d template=%d action=%s\n",
        owner->number, item->fields[0], message);
}

static const cg_ship_runtime *ship_state(void *context, int id)
{
    startup_runtime *runtime = context;
    const cg_ship_table *table = runtime->resources->data->ships;
    const cg_ship *ship = cg_ship_find(table, id);

    if (ship == NULL) return NULL;
    size_t index = (size_t)(ship - table->entries);
    return runtime->ships[index].route.count ? &runtime->ships[index].state : NULL;
}

static const cg_ship_route *ship_route(void *context, int id)
{
    startup_runtime *runtime = context;
    const cg_ship_table *table = runtime->resources->data->ships;
    const cg_ship *ship = cg_ship_find(table, id);

    return ship == NULL ? NULL : &runtime->ships[ship - table->entries].route;
}

static int bind_ships(startup_runtime *runtime)
{
    const cg_ship_table *table = runtime->resources->data->ships;
    cg_world_map_service *world = &runtime->resources->pools->world;

    if (table == NULL || table->count == 0) return 1;
    runtime->ships = calloc(table->count, sizeof(*runtime->ships));
    if (runtime->ships == NULL) return 0;
    for (size_t i = 0; i < table->count; ++i) {
        cg_ship_route_init(&table->entries[i], &runtime->ships[i].route);
        cg_ship_runtime_start(&table->entries[i], &runtime->ships[i].state);
    }
    world->ship_context = runtime;
    world->ship_runtime = ship_state;
    world->ship_route = ship_route;
    return 1;
}

static int bind_world(startup_runtime *runtime)
{
    cg_game_resources *resources = runtime->resources;
    cg_game_pools *pools = resources->pools;
    cg_character_walk_step_context step = {0};
    cg_character_walk_queue_context queue = {0};
    cg_login_walk_action_context walk = {0};
    cg_game_generation_context generation = {0};

    runtime->item_expiry_binding.network = &resources->network;
    runtime->item_expiry_binding.inventory = runtime->inventory.state->inventory;
    runtime->item_expiry_binding.messages = resources->data->localized_messages;
    runtime->item_expiry_binding.audit = inventory_expiry_audit;
    if (!cg_login_network_prepare_item_expiry(&runtime->item_expiry_binding, &runtime->item_expiry)) return 0;
    queue.context = &resources->network;
    queue.projected = cg_login_network_character_projected;
    queue.correct_position = cg_login_network_character_position;
    queue.item_expiry = &runtime->item_expiry;
    queue.player_step = &step;
    walk.queue = &queue;
    if (!cg_game_resources_bind_walk(resources, &runtime->service, &walk)) return 0;
    if (pools->dungeon_count == 0 && pools->dungeon_queue_count == 0) return 1;
    generation.capacity = 1019;
    generation.base_name = (const unsigned char *)"";
    for (unsigned i = 0; i < 2; ++i) {
        generation.floor_seeds[i] = random_full(runtime) % UINT32_C(2147483646) + 1;
        generation.shuffle_seeds[i] = random_full(runtime);
    }
    return cg_game_resources_bind_generation(resources, &runtime->service, &generation);
}

static cg_character_runtime *item_pet_owner(void *context, const cg_character_runtime *pet)
{
    startup_runtime *runtime = context;

    return cg_character_pool_pet_owner(runtime->resources->pools->characters, pet->number);
}

static int item_image_unregistered(void *context, int32_t image)
{
    (void)context;
    (void)image;
    /* The native extra image registry is empty without extension registration. */
    return 0;
}

static void item_recalculate(void *context, const cg_character_item_target *target)
{
    startup_runtime *runtime = context;
    cg_character_pool *pool = runtime->resources->pools->characters;

    if (target->character != NULL) work_recalculate(context, target->character);
    else if (target->pet != NULL) {
        for (int slot = 0; slot < 5; ++slot) {
            if (cg_character_pool_pet(pool, target->pet->owner_number, 0, slot) == target->pet) {
                cg_battle_network_pet_recalculate(&runtime->notifications, target->pet->owner_number, slot);
                break;
            }
        }
    }
}

static void item_use_audit(void *context, const cg_character_runtime *owner,
                            const cg_character_item *item, const char *message)
{
    (void)context;
    fprintf(stdout, "Item use: character=%d template=%d action=%s\n", owner->number, item->fields[0], message);
}

static int bind_item_use(startup_runtime *runtime)
{
    cg_login_network *network = &runtime->resources->network;

    runtime->item_targets.pet_owner = item_pet_owner;
    runtime->item_targets.npc_image_enabled = item_image_unregistered;
    runtime->item_targets.context = runtime;
    network->target_actions = &runtime->item_targets;
    runtime->item_use_binding.network = network;
    runtime->item_use_binding.messages = runtime->resources->data->localized_messages;
    runtime->item_use_binding.growth = &runtime->growth;
    runtime->item_use_binding.recalculate = item_recalculate;
    runtime->item_use_binding.party_updated = work_party_updated;
    runtime->item_use_binding.context = runtime;
    runtime->item_use_binding.inventory = runtime->inventory.state->inventory;
    runtime->item_use_binding.random = random_range;
    runtime->item_use_binding.random_context = runtime;
    runtime->item_use_binding.audit = item_use_audit;
    return cg_login_network_bind_item_use(&runtime->item_use_binding, &runtime->item_use, &runtime->item_consumption);
}

static void item_encounter(void *context, cg_character_runtime *leader, int kind)
{
    startup_runtime *runtime = context;
    cg_login_network *network = &runtime->resources->network;
    cg_battle_encounter_create_context creation;
    cg_battle_encounter_request request = {0};
    int battle = -1;

    if (network->battle_encounter == NULL) return;
    creation = *network->battle_encounter;
    creation.current_time = network->current_time <= INT32_MAX ? (int32_t)network->current_time :
                                -1 - (int32_t)(UINT32_MAX - network->current_time);
    creation.current_microseconds = network->current_microseconds;
    request.kind = kind;
    (void)cg_battle_encounter_create(leader->number, &request, &creation, &battle);
}

static int bind_incense(startup_runtime *runtime)
{
    char text[4096];
    char *field = text;
    size_t count = 0;

    runtime->item_activation.incense_mode = cg_primary_config_integer(runtime->resources->primary, "tohelosopt", 1);
    runtime->item_activation.incense_floors = runtime->incense_floors;
    if (runtime->item_activation.incense_mode == 0) return 1;
    cg_primary_config_string(runtime->resources->primary, "tohelosmap", text, sizeof(text), "100,300");
    if (*field != '\0') {
        for (;;) {
            char *next = strchr(field, ',');

            if (next != NULL) *next++ = '\0';
            if (*field == '\0' || count == sizeof(runtime->incense_floors) / sizeof(*runtime->incense_floors)) return 0;
            runtime->incense_floors[count++] = atoi(field);
            if (next == NULL) break;
            field = next;
        }
    }
    runtime->item_activation.incense_floor_count = count;
    return 1;
}

static int bind_game(startup_runtime *runtime)
{
    cg_game_resources *resources = runtime->resources;
    cg_game_pools *pools = resources->pools;
    cg_battle_enemy_generation_context enemies = {0};

    cg_character_login_daily_context daily;
    if (!cg_primary_config_daily(resources->primary, &daily)) return 0;
    resources->network.gm_item_catalog = resources->data->items;
    resources->network.gm_debuggers = resources->data->debuggers;
    resources->network.gm_guild_monster_favorites = resources->data->guild_monster_favorites;
    resources->network.fame_get_limit = (int64_t)daily.daily_fame_value * daily.maximum_fame_days;
    resources->network.extra_ip = cg_setup_config_string(resources->setup, "extraipaddress");
    resources->network.macro_messages = resources->data->localized_messages;
    resources->network.guilds = &runtime->guilds;
    runtime->binding_stage = "session bindings";
    if (!bind_sessions(runtime)) return 0;
    runtime->binding_stage = "skill bindings";
    if (!bind_skills(runtime)) return 0;
    runtime->binding_stage = "item activation bindings";
    runtime->pet_source.enemies = resources->data->enemies->enemies;
    runtime->pet_source.bases = resources->data->enemies->bases;
    runtime->pet_source.stats = &pools->stats;
    runtime->pet_source.maximum_drop = cg_primary_config_integer(resources->primary, "petdropbpmax", 200);
    runtime->pet_source.maximum_allocation = cg_primary_config_integer(resources->primary, "maxallocpoint", 63);
    runtime->pet_source.shuffle = &runtime->pet_shuffle;
    runtime->pet_source.random = random_range;
    runtime->pet_source.random_context = runtime;
    runtime->pet_source.identity = identity_value;
    runtime->pet_source.identity_context = runtime;
    runtime->pet_creation.experience = resources->data->experience;
    runtime->pet_creation.use_custom_experience = resources->data->use_experience;
    runtime->pet_creation.maximum_level = cg_primary_config_integer(resources->primary, "maxlevel", 130);
    runtime->pet_creation.skill_limit = 10;
    runtime->pet_creation.walk_interval = runtime->creation.walk_interval;
    runtime->pet_creation.random = random_range;
    runtime->pet_creation.random_context = runtime;
    resources->network.npc_pet_generation = &runtime->pet_source;
    resources->network.npc_pet_creation = &runtime->pet_creation;
    runtime->item_activation.maximum_items = runtime->selection.maximum_items;
    runtime->item_activation.maximum_fever_hours = runtime->mark_prepare.fever_hours;
    runtime->item_activation.maximum_skill_level = cg_primary_config_integer(resources->primary, "maxskilllevel", 10);
    if (runtime->item_activation.maximum_skill_level < 0) runtime->item_activation.maximum_skill_level = 10;
    if (runtime->item_activation.maximum_skill_level > 30) runtime->item_activation.maximum_skill_level = 30;
    runtime->item_activation.maximum_fame = pools->fame.maximum;
    runtime->item_activation.skill_experience = &runtime->judge;
    runtime->item_activation.factory = &pools->item_factory;
    runtime->boxes.loot = &pools->box_loot;
    runtime->boxes.encounter = item_encounter;
    runtime->boxes.context = runtime;
    runtime->boxes.runtime = &pools->boxes;
    runtime->boxes.maps = resources->data->maps->maps;
    runtime->boxes.configs = resources->data->maps->dungeon_configs;
    runtime->keys.boxes = &runtime->boxes;
    runtime->item_activation.keys = &runtime->keys;
    runtime->item_activation.encounter = item_encounter;
    runtime->item_activation.context = runtime;
    runtime->item_dungeons.entries = pools->dungeons;
    runtime->item_dungeons.count = pools->dungeon_count;
    runtime->item_activation.map_dungeons = &runtime->item_dungeons;
    runtime->item_activation.lottery_fast[0] = cg_primary_config_integer(resources->primary, "lotterygoldfastmode", 0);
    runtime->item_activation.lottery_fast[1] = cg_primary_config_integer(resources->primary, "lotterypetfastmode", 0);
    runtime->item_activation.lottery_fast[2] = cg_primary_config_integer(resources->primary, "lotteryitemfastmode", 0);
    runtime->item_activation.random = random_range;
    runtime->item_activation.random_context = runtime;
    if (!bind_incense(runtime)) return 0;
    resources->network.item_activation = &runtime->item_activation;
    runtime->login_gate.points = resources->data->login_points;
    runtime->login_gate.random = random_range;
    runtime->login_gate.random_context = runtime;
    resources->network.login_gate = &runtime->login_gate;
    enemies.source = &runtime->pet_source;
    runtime->binding_stage = "battle pools";
    if (!cg_game_pools_create_battles(pools, resources->setup, 1)) return 0;
    runtime->binding_stage = "enemy bindings";
    if (!cg_game_resources_create_enemies(resources, 0, &enemies, NULL, NULL)) return 0;
    runtime->binding_stage = "battle runtime bindings";
    if (!cg_startup_battle_create(resources, &runtime->service, &runtime->battle)) return 0;
    runtime->notifications.network = &resources->network;
    runtime->notifications.characters = pools->characters;
    runtime->notifications.enemies = &pools->battle_enemies;
    runtime->notifications.battles = pools->battles;
    runtime->notifications.battle_count = pools->battle_count;
    runtime->notifications.messages = resources->data->localized_messages;
    runtime->notifications.status = runtime->inventory.state->status;
    runtime->notifications.inventory = runtime->inventory.state->inventory;
    runtime->notifications.skill_view = runtime->inventory.state->skills;
    runtime->notifications.skill_display = runtime->inventory.state->skill_display;
    runtime->notifications.titles = resources->data->title_names;
    runtime->notifications.title_rules = resources->data->title_rules;
    runtime->notifications.calculation = &pools->calculation;
    runtime->notifications.loyalty = &pools->loyalty;
    runtime->notifications.maximum_fever_hours = runtime->mark_prepare.fever_hours;
    runtime->binding_stage = "item use bindings";
    if (!bind_item_use(runtime)) return 0;
    runtime->binding_stage = "world bindings";
    if (!bind_world(runtime)) return 0;
    runtime->binding_stage = "pet watch and walk bindings";
    if (!bind_pet_watch(runtime)) return 0;
    runtime->binding_stage = "battle command and return bindings";
    return cg_startup_battle_bind_world(runtime->battle);
}

static void usage(const cg_startup_options *options)
{
    fprintf(stdout, "Usage: %s [d:f:e:h]\n"
                    "          [-d debuglevel]        default value is 0\n"
                    "          [-f configfilename]    default value is setup.cf\n"
                    "          [-e outputfilename]    export msg.yml to outputfilename\n", options->program_name);
}

int cg_startup_run(int argc, char *const argv[])
{
    static const int signals[] = {SIGINT, SIGTERM, SIGPIPE};
    struct sigaction previous[3];
    struct sigaction handler = {0};
    size_t installed = 0;
    startup_runtime *runtime = NULL;
    cg_localized_messages *messages = NULL;
    cg_primary_config *primary = NULL;
    cg_setup_config *setup = NULL;
    cg_startup_options options = {0};
    cg_game_resources_context context = {0};
    cg_startup_action action;
    const char *stage = "startup messages";
    int32_t database_queue;
    int32_t authentication_queue;
    int32_t ip_limit;
    int result = EXIT_FAILURE;
    int close_reported = 0;
    size_t spawned;

    stop_requested = 0;
    if (cg_localized_messages_load_startup("msg.yml", "CP936", &messages) != CG_MAP_OK) goto done;
    stage = "primary configuration";
    if (cg_primary_config_load("cgmsv.cf", &primary) != CG_MAP_OK) goto done;
    action = cg_startup_options_parse(argc, argv, &options);
    if (action == CG_STARTUP_USAGE) {
        usage(&options);
        stage = NULL;
        result = EXIT_SUCCESS;
        goto done;
    }
    if (action == CG_STARTUP_EXPORT_MESSAGES) {
        stage = "message export";
        if (cg_localized_messages_export_defaults(options.export_path) == CG_MAP_OK) {
            result = EXIT_SUCCESS;
            stage = NULL;
        }
        goto done;
    }
    stage = "startup arguments";
    if (action != CG_STARTUP_SERVE) {
        if (action == CG_STARTUP_INVALID_DEBUG) fputs("Specify digit number\n", stderr);
        goto done;
    }
    stage = "setup configuration";
    if (cg_setup_config_load_startup(options.setup_path, options.debug_level, &setup) != CG_MAP_OK ||
        !cg_setup_config_integer(setup, "dbquenum", &database_queue) || database_queue <= 0 ||
        !cg_setup_config_integer(setup, "authquenum", &authentication_queue) || authentication_queue <= 0 ||
        (size_t)database_queue > SIZE_MAX - (size_t)authentication_queue) goto done;
    stage = "startup storage";
    runtime = calloc(1, sizeof(*runtime));
    if (runtime == NULL || !initialize_random(runtime)) goto done;
    handler.sa_handler = request_stop;
    if (sigemptyset(&handler.sa_mask) != 0) goto done;
    for (installed = 0; installed < sizeof(signals) / sizeof(*signals); ++installed) {
        handler.sa_handler = signals[installed] == SIGPIPE ? SIG_IGN : request_stop;
        if (sigaction(signals[installed], &handler, &previous[installed]) != 0) goto done;
    }
    context.paths.compression_dictionary = "dict_s2c.txt";
    context.paths.login_points_encoding = "UTF-8";
    context.paths.skills.passive_encoding = "UTF-8";
    context.paths.enemies.styles_encoding = "CP936";
    context.buffer_capacity = 0x8000;
    context.queue_capacity = (size_t)database_queue + (size_t)authentication_queue;
    context.random = random_range;
    context.random_context = runtime;
    context.selection_random = random_full;
    context.selection_random_context = runtime;
    stage = "game data and pools";
    if (!cg_game_resources_create_loaded(&context, primary, setup, messages, &runtime->resources)) goto done;
    primary = NULL;
    setup = NULL;
    messages = NULL;
    runtime->loop_milliseconds = cg_primary_config_integer(runtime->resources->primary, "sleepms", 10);
    if (runtime->loop_milliseconds > 100) runtime->loop_milliseconds = 100;
    runtime->service.idle_milliseconds = runtime->loop_milliseconds > 0 ?
                                            (unsigned)runtime->loop_milliseconds : 0;
    stage = "MySQL worker connections";
    ip_limit = cg_primary_config_integer(runtime->resources->primary, "loginnum", 5);
    if (!cg_game_resources_open_mysql_workers(runtime->resources, 4, NULL, ip_limit)) goto done;
    stage = "guild registry";
    if (!cg_guild_sqlite_load_registry(runtime->resources->workers[0].database, &runtime->guilds,
                                      runtime->resources->data->guild_monsters)) goto done;
    int32_t guild_server;
    stage = "guild dissolution reviews";
    if (!cg_setup_config_integer(runtime->resources->setup, "servernumber", &guild_server) ||
        !cg_guild_sqlite_load_reviews(runtime->resources->workers[0].database, guild_server,
                                      &runtime->resources->network.guild_reviews)) goto done;
    stage = "ship schedules";
    if (!bind_ships(runtime)) goto done;
    stage = "game bindings";
    if (!bind_game(runtime)) {
        stage = runtime->binding_stage;
        goto done;
    }
    if (stop_requested) {
        stage = NULL;
        result = EXIT_SUCCESS;
        goto done;
    }
    stage = "service start";
    if (!cg_game_service_start(&runtime->service, &spawned, &runtime->running)) goto done;
    fprintf(stdout, "Listening on port %u; created %zu NPCs.\n", (unsigned)runtime->service.port, spawned);
    fflush(stdout);
    stage = "service step";
    while (!stop_requested) {
        if (runtime->ships != NULL) {
            time_t now = time(NULL);

            if (now == (time_t)-1) goto done;
            uint32_t seconds = (uint32_t)now + (uint32_t)runtime->resources->network.game_time_offset;
            int32_t game_time = seconds <= INT32_MAX ? (int32_t)seconds : -1 - (int32_t)(UINT32_MAX - seconds);
            for (size_t i = 0; i < runtime->resources->data->ships->count; ++i) {
                if (runtime->ships[i].route.count != 0)
                    cg_ship_advance(&runtime->ships[i].route, &runtime->ships[i].state, game_time);
            }
        }
        if (!cg_game_service_step(runtime->running)) goto done;
        stage = "ground box generation";
        if (!step_boxes(runtime)) goto done;
        stage = "pet watch and walk step";
        if (!runtime->pet_watch_binding.success) goto done;
        stage = "inventory expiry notifications";
        if (!runtime->item_expiry_binding.success) goto done;
        stage = "ground item watch notifications";
        if (!runtime->item_watch_binding.success) goto done;
        cg_startup_battle_collect(runtime->battle);
        sleep_milliseconds(runtime->loop_milliseconds, 1);
        stage = "service step";
    }
    stage = NULL;
    result = EXIT_SUCCESS;

done:
    if (stage != NULL) fprintf(stderr, "Failed: %s.\n", stage);
    if (runtime != NULL) {
        while (runtime->running != NULL) {
            int closed = cg_game_service_close(&runtime->running);

            if (closed == 1) break;
            if (closed < 0) {
                result = EXIT_FAILURE;
                if (!close_reported) {
                    fputs("Shutdown failed; retaining resources and retrying pending saves/cleanup.\n", stderr);
                    close_reported = 1;
                }
            }
            sleep_milliseconds(closed < 0 ? 1000 : 10, 0);
        }
        cg_game_resources_free(runtime->resources);
        cg_startup_battle_free(runtime->battle);
        cg_guild_registry_clear(&runtime->guilds);
        if (runtime->random_mutex_initialized) pthread_mutex_destroy(&runtime->random_mutex);
        free(runtime->ships);
        free(runtime);
    }
    while (installed != 0) {
        --installed;
        sigaction(signals[installed], &previous[installed], NULL);
    }
    cg_setup_config_free(setup);
    cg_primary_config_free(primary);
    cg_localized_messages_free(messages);
    return result;
}
