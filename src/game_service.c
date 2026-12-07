#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "game_service.h"
#include "battle_runtime.h"
#include "battle_exit.h"
#include "network_socket.h"

#include <stdlib.h>
#include <unistd.h>
#include <time.h>

struct cg_game_service {
    cg_login_network *network;
    cg_login_workers *workers;
    cg_dungeon_workers *dungeon_workers;
    int listener;
    int no_delay;
    int draining;
    cg_character_pool *characters;
    const cg_game_data *data;
    size_t npc_cursor;
    uint32_t npc_generation_time[2];
    cg_game_service_context context;
    cg_game_dungeon_context dungeons;
    int dungeon_clock_initialized;
    int dungeon_second;
    int dungeon_minute;
    int owns_upstream;
};

int cg_game_service_configure(cg_game_service_context *context, const cg_setup_config *config)
{
    int32_t value;

    if (context == NULL || config == NULL) return 0;
    context->setup = config;
    if (cg_setup_config_integer(config, "port", &value)) context->port = (uint16_t)value;
    if (cg_setup_config_integer(config, "reuseaddr", &value)) context->reuse_address = value;
    if (cg_setup_config_integer(config, "nodelay", &value)) context->no_delay = value;
    if (context->network != NULL) {
        if (cg_setup_config_integer(config, "allowerrornum", &value)) context->network->error_limit = value;
        if (cg_setup_config_integer(config, "saacreadnum", &value)) context->network->saac_read_count = value;
        if (cg_setup_config_integer(config, "fctime", &value)) context->network->fctime = value;
        if (cg_setup_config_integer(config, "fccount", &value)) context->network->fccount = (uint32_t)value;
        if (cg_setup_config_integer(config, "fcwait", &value)) context->network->fcwait = value;
        if (cg_setup_config_integer(config, "unfairuserdown", &value)) context->network->unfair_user_down = value;
        context->network->checksys_log_path = cg_setup_config_string(config, "checksyslogfile");
        if (cg_setup_config_integer(config, "nocompress", &value)) context->network->no_compress = value;
        if (cg_setup_config_integer(config, "macrouserdown", &value)) context->network->macro_user_down = value;
        if (cg_setup_config_integer(config, "mailcharge", &value)) context->network->profile_search_cost = value;
        if (cg_setup_config_integer(config, "guildnum", &value)) context->network->guild_limit = value;
        if (context->network->house_contract_directory == NULL) {
            context->network->house_contract_directory = "house";
        }
        if (cg_setup_config_integer(config, "housetime", &value)) {
            context->network->house_contract_duration = value;
        }
    }
    return 1;
}

int cg_game_service_bind_inventory(cg_game_service_context *context, cg_game_pools *pools,
                                    const cg_setup_config *config, const cg_primary_config *primary,
                                    cg_login_selection_context *selection,
                                    cg_login_inventory_action_context *actions)
{
    const cg_game_data *data;
    int32_t value;
    uint32_t gold_limit;
    int pages;

    if (context == NULL || pools == NULL || config == NULL || primary == NULL ||
        selection == NULL || actions == NULL || context->network == NULL ||
        context->data == NULL || context->data->maps == NULL || context->data->items == NULL ||
        context->data->skills == NULL || context->data->profile == NULL ||
        context->data->about == NULL || pools->characters == NULL ||
        pools->items == NULL || pools->item_factory.random == NULL ||
        pools->item_factory.templates != context->data->items->templates ||
        !cg_character_pool_uses_objects(pools->characters, pools->objects) ||
        pools->world.objects != pools->objects ||
        pools->world.maps != context->data->maps->maps ||
        (context->characters != NULL && context->characters != pools->characters) ||
        context->network->npc_world_pool != NULL ||
        (context->network->npc_box_loot != NULL && context->network->npc_box_loot != &pools->box_loot) ||
        (context->network->npc_dungeons != NULL && context->network->npc_dungeons != pools->dungeons) ||
        (context->network->npc_dungeon_count != 0 &&
         context->network->npc_dungeon_count != pools->dungeon_count) ||
        (context->network->profile_categories != NULL &&
         context->network->profile_categories != context->data->profile) ||
        (context->network->about_categories != NULL &&
         context->network->about_categories != context->data->about) ||
        (context->network->world != NULL && context->network->world != &pools->world) ||
        (context->network->inventory_actions != NULL && context->network->inventory_actions != actions)) return 0;
    data = context->data;
    value = cg_primary_config_integer(primary, "usechannel", 1);
    context->network->use_channel = value < 0 ? 1 : value;
    value = cg_primary_config_integer(primary, "anitcheatingflg", 1);
    context->network->anitcheatingflg = value < 0 ? 1 : value;
    value = cg_primary_config_integer(primary, "highspeedblock", 1);
    context->network->highspeedblock = value < 0 ? 1 : value;
    value = cg_primary_config_integer(primary, "highspeedmovenum", 20);
    context->network->highspeedmovenum = value < 0 ? 20 : value;
    context->network->npc_mine_repeat_limit = cg_primary_config_integer(primary, "dungeonclrcheck", 1);
    value = cg_primary_config_integer(primary, "maxgoldhave", 1);
    if (value < 1) value = 1;
    gold_limit = (uint32_t)value * UINT32_C(10000);
    context->network->npc_gold_limit = gold_limit <= INT32_MAX ?
        (int32_t)gold_limit : -1 - (int32_t)(UINT32_MAX - gold_limit);
    value = cg_primary_config_integer(primary, "maxpoolgoldhave", 100);
    if (value < 1) value = 1;
    context->network->bank_gold_limit = value > INT32_MAX / 10000 ? INT32_MAX : value * 10000;
    value = cg_primary_config_integer(primary, "maxskillnum", 15);
    selection->skill_limit = value < 0 ? 15 : value > 30 ? 30 : value;
    value = cg_primary_config_integer(primary, "maxtechlevel", 11);
    selection->tech_limit = value < 0 ? 11 : value > 30 ? 30 : value;
    value = cg_primary_config_integer(primary, "extbagpage", 0);
    pages = value < 0 ? 0 : value > 4 ? 4 : value;
    selection->maximum_items = 28 + pages * 20;
    pools->box_loot.maximum_items = selection->maximum_items;
    pools->box_loot.maximum_gold = context->network->npc_gold_limit;
    actions->extra_pages = pages;
    value = cg_primary_config_integer(primary, "bankpage", 1);
    selection->bank_pages = value < 1 ? 1 : value > 9 ? 9 : value;
    if (cg_setup_config_integer(config, "betaserver", &value)) selection->beta_server = value;
    selection->skill_experience = data->skills->experience;
    selection->techs = data->skills->techs;
    context->network->selection_head_covers = &selection->head_covers;
    selection->head_covers = data->head_covers;
    selection->head_gear = data->head_gear;
    selection->debuggers = data->debuggers;
    selection->item_factory = &pools->item_factory;
    if (selection->calculation == NULL) selection->calculation = &pools->calculation;
    if (selection->loyalty == NULL) selection->loyalty = &pools->loyalty;
    if (selection->position == NULL) selection->position = &pools->position;
    actions->selection = selection;
    actions->title_rules = data->title_rules;
    context->characters = pools->characters;
    context->primary = primary;
    context->network->world = &pools->world;
    context->network->profile_categories = data->profile;
    context->network->about_categories = data->about;
    context->network->inventory_actions = actions;
    context->network->npc_box_loot = &pools->box_loot;
    context->network->npc_dungeons = pools->dungeons;
    context->network->npc_dungeon_count = pools->dungeon_count;
    return cg_game_service_configure(context, config);
}

int cg_game_service_bind_entry_state(const cg_game_service_context *context,
                                        cg_game_entry_state_binding *binding,
                                        cg_login_inventory_action_context *actions,
                                        const cg_login_entry_state_context *configuration)
{
    cg_game_entry_state_binding pending;
    const cg_game_data *data;
    int32_t value;

    if (context == NULL || binding == NULL || actions == NULL || configuration == NULL ||
        context->network == NULL || context->network->inventory_actions != actions ||
        actions->selection == NULL || actions->selection->maximum_items < 1 ||
        context->data == NULL || context->data->skills == NULL || context->data->maps == NULL ||
        context->data->skills->skills == NULL || context->data->skills->jobs == NULL ||
        context->data->skills->techs == NULL || context->data->messages == NULL ||
        context->data->maps->encounters == NULL || context->data->title_names == NULL ||
        configuration->status == NULL) return 0;
    data = context->data;
    pending.state = *configuration;
    pending.status = *configuration->status;
    pending.skills = configuration->skills == NULL ?
                     (cg_character_skill_view_context){0} : *configuration->skills;
    pending.skill_display = configuration->skill_display == NULL ?
                           (cg_character_skill_display_context){0} : *configuration->skill_display;
    pending.inventory = configuration->inventory == NULL ?
                        (cg_login_inventory_context){0} : *configuration->inventory;
    pending.pet_skills = configuration->pet_skills == NULL ?
                         (cg_login_pet_skill_context){0} : *configuration->pet_skills;
    pending.effects = pending.inventory.effects == NULL ?
                      (cg_character_item_effects_context){0} : *pending.inventory.effects;
    if (pending.effects.messages == NULL) pending.effects.messages = data->localized_messages;
    if (pending.effects.descriptions == NULL) pending.effects.descriptions = data->messages;
    if (pending.effects.limits == NULL) pending.effects.limits = data->item_limits;
    if (pending.effects.enemies == NULL && data->enemies != NULL) pending.effects.enemies = data->enemies->bases;
    if (pending.effects.suits == NULL) pending.effects.suits = data->suits;
    pending.status.experience = data->experience;
    pending.status.use_custom_experience = data->use_experience;
    pending.skills.skills = data->skills->skills;
    pending.skills.jobs = data->skills->jobs;
    pending.skills.techs = data->skills->techs;
    pending.skills.messages = data->messages;
    pending.skills.tech_limit = actions->selection->tech_limit;
    if (context->primary != NULL) {
        value = cg_primary_config_integer(context->primary, "maxlevel", 130);
        pending.status.maximum_level = value < 1 ? 1 : value;
    }
    pending.skill_display.suits = data->suits;
    if (pending.skill_display.cost_format == NULL) {
        pending.skill_display.cost_format = cg_localized_message_get(data->localized_messages, 547);
    }
    if (pending.skill_display.replacement_format == NULL) {
        pending.skill_display.replacement_format = cg_localized_message_get(data->localized_messages, 548);
    }
    if (pending.skill_display.name_marker == NULL) {
        pending.skill_display.name_marker = cg_localized_message_get(data->localized_messages, 994);
    }
    pending.inventory.maximum_items = actions->selection->maximum_items;
    pending.inventory.limits = data->item_limits;
    pending.inventory.jobs = data->skills->jobs;
    pending.pet_skills.skills = data->skills->skills;
    pending.pet_skills.jobs = data->skills->jobs;
    pending.pet_skills.techs = data->skills->techs;
    pending.pet_skills.messages = data->messages;
    if (pending.pet_skills.options == NULL && actions->selection->calculation != NULL) {
        pending.pet_skills.options = actions->selection->calculation->riding_options;
    }
    pending.state.skill_experience = data->skills->experience;
    pending.state.titles = data->title_names;
    pending.state.encounters = data->maps->encounters;
    *binding = pending;
    binding->state.status = &binding->status;
    binding->state.skills = &binding->skills;
    binding->state.skill_display = &binding->skill_display;
    binding->state.inventory = &binding->inventory;
    binding->state.pet_skills = &binding->pet_skills;
    binding->inventory.effects = &binding->effects;
    actions->state = &binding->state;
    return 1;
}

static int configure_entry(void *context, int slot, const cg_login_job *job, cg_login_entry_context *out)
{
    cg_game_entry_binding *binding = context;
    cg_login_network *network = binding->network;
    int32_t value;

    if (job == NULL || out == NULL || binding->configuration->tail == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != job->serial) return 0;
    *out = *binding->configuration;
    out->pool = binding->characters;
    out->selection = network->inventory_actions->selection;
    out->state = network->inventory_actions->state;
    out->title_rules = binding->title_rules;
    out->time = network->current_time;
    out->runtime_value = 0x100;
    binding->tail = *out->tail;
    if (binding->tail.effects == NULL && binding->data->maps != NULL) {
        binding->tail.effects = binding->data->maps->effects;
    }
    if (binding->tail.messages == NULL) binding->tail.messages = binding->data->localized_messages;
    if (binding->tail.daily == NULL && binding->primary != NULL) {
        if (!cg_primary_config_daily(binding->primary, &binding->daily)) return 0;
        binding->tail.daily = &binding->daily;
    }
    out->tail = &binding->tail;
    if (binding->setup != NULL) {
        if (cg_setup_config_integer(binding->setup, "servernumber", &value)) out->server = value;
        if (cg_setup_config_integer(binding->setup, "adjusttime", &value)) out->server_value = value;
        if (cg_setup_config_integer(binding->setup, "albumversion", &value)) binding->tail.ilz_value = value;
        if (cg_setup_config_integer(binding->setup, "mouselist", &value)) binding->tail.tq_values[0] = value;
        if (cg_setup_config_integer(binding->setup, "mousecount", &value)) binding->tail.tq_values[1] = value;
    }
    out->current_time = (uint32_t)network->current_time;
    return 1;
}

int cg_game_service_bind_entry(const cg_game_service_context *context, cg_game_pools *pools,
                                  cg_game_entry_binding *binding,
                                  const cg_login_entry_context *configuration)
{
    cg_login_network *network;

    if (context == NULL || pools == NULL || binding == NULL || configuration == NULL ||
        context->network == NULL || context->data == NULL || context->characters != pools->characters ||
        configuration->tail == NULL || (configuration->pool != NULL && configuration->pool != pools->characters)) return 0;
    network = context->network;
    if (network->connections == NULL || network->queue == NULL || network->inventory_actions == NULL ||
        network->inventory_actions->selection == NULL || network->inventory_actions->state == NULL ||
        network->world == NULL || network->profile_categories == NULL || network->about_categories == NULL ||
        network->inventory_actions->state->status == NULL ||
        network->inventory_actions->state->skills == NULL ||
        network->inventory_actions->state->skill_display == NULL ||
        network->inventory_actions->state->titles == NULL ||
        network->inventory_actions->state->encounters == NULL ||
        network->inventory_actions->state->pet_skills == NULL ||
        network->inventory_actions->state->inventory == NULL ||
        network->inventory_actions->state->inventory->maximum_items < 1 ||
        (network->inventory_actions->state->inventory->display == NULL &&
         (network->inventory_actions->state->inventory->effects == NULL ||
          network->inventory_actions->state->inventory->jobs == NULL)) ||
        (network->entry_context != NULL &&
         (network->entry_context != configure_entry || network->entry_context_data != binding)) ||
        (configuration->selection != NULL && configuration->selection != network->inventory_actions->selection) ||
        (configuration->state != NULL && configuration->state != network->inventory_actions->state) ||
        (configuration->title_rules != NULL && configuration->title_rules != context->data->title_rules)) return 0;
    binding->network = network;
    binding->characters = pools->characters;
    binding->configuration = configuration;
    binding->title_rules = context->data->title_rules;
    binding->setup = context->setup;
    binding->data = context->data;
    binding->primary = context->primary;
    return cg_login_network_bind_entry(network, configure_entry, binding);
}

static int configure_logout(void *context, const cg_character_runtime *character,
                                uint32_t current_time, cg_character_logout_context *out)
{
    cg_game_logout_binding *binding = context;
    int32_t value;

    (void)current_time;
    if (character == NULL || out == NULL ||
        cg_character_pool_get(binding->characters, character->number) != character) return 0;
    *out = *binding->configuration;
    out->position = binding->position;
    if (binding->setup != NULL && cg_setup_config_integer(binding->setup, "timeoutchecktime", &value)) {
        out->retry_window = (uint32_t)value;
    }
    if (binding->primary != NULL) {
        value = cg_primary_config_integer(binding->primary, "fevermax", 6);
        out->fever_hours = value < 1 ? 1 : value;
    }
    return 1;
}

static int cleanup_logout(void *context, const cg_character_runtime *character, uint32_t current_time)
{
    cg_game_logout_binding *binding = context;
    cg_login_network *network = binding->network;

    if (character == NULL || network == NULL || network->connections == NULL ||
        cg_character_pool_get(binding->characters, character->number) != character) return 0;
    for (size_t i = 0; i < network->count; ++i) {
        const cg_login_connection *connection = network->connections + i;

        if (connection->character_pool != binding->characters || connection->character_number != character->number) continue;
        if (cg_login_network_logout_battle(network, (int)i) < 0) return 0;
        if (cg_login_network_logout_dismount(network, (int)i) < 0) return 0;
        return binding->cleanup == NULL ||
            binding->cleanup(binding->cleanup_context, character, current_time);
    }
    return 0;
}

int cg_game_service_bind_logout(const cg_game_service_context *context, cg_game_pools *pools,
                                   cg_game_logout_binding *binding,
                                   const cg_character_logout_context *configuration,
                                   int (*cleanup)(void *, const cg_character_runtime *, uint32_t),
                                   void *cleanup_context)
{
    cg_login_network *network;
    const cg_character_login_position_context *position;

    if (context == NULL || pools == NULL || binding == NULL || configuration == NULL ||
        context->network == NULL || context->characters != pools->characters) return 0;
    network = context->network;
    if (network->connections == NULL ||
        (network->logout_binding != NULL && network->logout_binding != &binding->network_binding) ||
        (network->prepare_logout != NULL && network->logout_binding == NULL)) return 0;
    position = network->inventory_actions == NULL || network->inventory_actions->selection == NULL ||
               network->inventory_actions->selection->position == NULL ? &pools->position :
               network->inventory_actions->selection->position;
    if (configuration->position != NULL && configuration->position != position) return 0;
    binding->characters = pools->characters;
    binding->position = position;
    binding->network = network;
    binding->configuration = configuration;
    binding->cleanup = cleanup;
    binding->setup = context->setup;
    binding->primary = context->primary;
    binding->cleanup_context = cleanup_context;
    binding->network_binding.configure = configure_logout;
    binding->network_binding.cleanup = cleanup_logout;
    binding->network_binding.context = binding;
    return cg_login_network_bind_logout(network, &binding->network_binding);
}

int cg_game_service_bind_generation(const cg_game_service_context *context, cg_game_pools *pools,
                                       cg_dungeon_generation_job *job,
                                       cg_login_dungeon_npc_context *npcs)
{
    cg_dungeon_generation_job pending;

    if (context == NULL || pools == NULL || job == NULL || npcs == NULL ||
        context->network == NULL || context->data == NULL || context->data->maps == NULL ||
        context->characters != pools->characters || context->network->world == NULL ||
        context->network->world->maps != pools->world.maps ||
        context->network->world->objects != pools->objects) return 0;
    pending = *job;
    if (!cg_game_pools_bind_generation(pools, context->data->maps, &pending) ||
        !cg_login_network_bind_dungeon_npcs(npcs, context->network, pools->characters,
                                             context->data, &pending)) return 0;
    *job = pending;
    return 1;
}

int cg_game_service_bind_generation_pair(const cg_game_service_context *context, cg_game_pools *pools,
                                            cg_dungeon_generation_job jobs[2],
                                            cg_login_dungeon_npc_context npcs[2])
{
    cg_dungeon_generation_job pending[2];
    cg_login_dungeon_npc_context prepared[2] = {0};
    unsigned i;

    if (jobs == NULL || npcs == NULL || jobs[0].workspace == NULL || jobs[1].workspace == NULL ||
        jobs[0].workspace == jobs[1].workspace || jobs[0].hooks == NULL || jobs[1].hooks == NULL ||
        jobs[0].hooks->specials == NULL || jobs[1].hooks->specials == NULL ||
        jobs[0].hooks->specials == jobs[1].hooks->specials ||
        jobs[0].workspace->context.random == NULL || jobs[1].workspace->context.random == NULL ||
        jobs[0].workspace->context.shuffle_random == NULL || jobs[1].workspace->context.shuffle_random == NULL ||
        jobs[0].workspace->context.random == jobs[1].workspace->context.random ||
        jobs[0].workspace->context.shuffle_random == jobs[1].workspace->context.shuffle_random ||
        jobs[0].workspace->rooms == NULL || jobs[1].workspace->rooms == NULL ||
        jobs[0].workspace->links == NULL || jobs[1].workspace->links == NULL ||
        jobs[0].workspace->visited == NULL || jobs[1].workspace->visited == NULL ||
        jobs[0].workspace->rooms == jobs[1].workspace->rooms ||
        jobs[0].workspace->links == jobs[1].workspace->links ||
        jobs[0].workspace->visited == jobs[1].workspace->visited) return 0;
    for (i = 0; i < 2; ++i) {
        if (jobs[i].hooks == &npcs[0].hooks || jobs[i].hooks == &npcs[1].hooks) return 0;
        pending[i] = jobs[i];
        if (!cg_game_service_bind_generation(context, pools, pending + i, prepared + i)) return 0;
    }
    for (i = 0; i < 2; ++i) {
        npcs[i] = prepared[i];
        npcs[i].hooks.fixed_hooks = &npcs[i].fixed_hooks;
        npcs[i].hooks.template_hooks = &npcs[i].template_hooks;
        if (npcs[i].base_hooks.ready == NULL) npcs[i].hooks.condition_item = &npcs[i].condition_item;
        pending[i].hooks = &npcs[i].hooks;
        pending[i].user = npcs + i;
        jobs[i] = pending[i];
    }
    return 1;
}

typedef struct {
    cg_login_dungeon_npc_context *npcs;
    int (*cleanup)(void *context, const cg_dungeon_runtime_entry *entry);
    void *context;
    const cg_dungeon_lifecycle_hooks *hooks;
    void *user;
    cg_item_box_runtime *boxes;
    int evacuated;
} dungeon_cleanup_binding;

static void warn_dungeon(void *context, const cg_dungeon_runtime_entry *entry)
{
    dungeon_cleanup_binding *binding = context;

    if (binding->hooks->warning != NULL) binding->hooks->warning(binding->user, entry);
    else cg_login_network_warn_dungeon(binding->npcs, entry);
}

static void evacuate_dungeon(void *context, const cg_dungeon_runtime_entry *entry)
{
    dungeon_cleanup_binding *binding = context;

    binding->evacuated = 1;
    if (binding->hooks->evacuate != NULL) binding->hooks->evacuate(binding->user, entry);
    else binding->evacuated = cg_login_network_cleanup_dungeon_items(binding->npcs, entry, binding->boxes) &&
        cg_login_network_evacuate_dungeon_players(binding->npcs, entry) &&
        cg_login_network_cleanup_dungeon_pets(binding->npcs, entry);
}

static int cleanup_dungeon(void *context, const cg_dungeon_runtime_entry *entry)
{
    dungeon_cleanup_binding *binding = context;

    if (!binding->evacuated) return 0;
    if (binding->cleanup != NULL && !binding->cleanup(binding->context, entry)) return 0;
    return cg_login_network_cleanup_dungeon_npcs(binding->npcs, entry);
}

static int close_gm_dungeon(void *context, int config, int sequence)
{
    cg_game_service *service = context;
    cg_game_dungeon_context *d = &service->dungeons;
    cg_game_pools *pools = d->pools;
    dungeon_cleanup_binding binding = {0};
    cg_dungeon_lifecycle_hooks hooks = d->lifecycle;
    binding.npcs = d->npcs;
    binding.hooks = &d->lifecycle;
    binding.user = d->user;
    binding.boxes = &pools->boxes;
    binding.cleanup = hooks.cleanup;
    binding.context = hooks.cleanup_context;
    hooks.evacuate = evacuate_dungeon;
    hooks.cleanup = cleanup_dungeon;
    hooks.cleanup_context = &binding;
    return cg_map_data_close_dungeon(service->data->maps, pools->dungeon_slots, pools->dungeon_count,
        &pools->boxes, pools->dungeons, pools->dungeon_count, config, sequence, &hooks, &binding) == CG_MAP_OK;
}

cg_map_result cg_game_service_tick_dungeons(const cg_game_service_context *context, cg_game_pools *pools,
                                             cg_login_dungeon_npc_context *npcs,
                                             const cg_dungeon_lifecycle_hooks *hooks, void *user,
                                             int32_t now, size_t *released)
{
    cg_dungeon_lifecycle_hooks prepared;
    dungeon_cleanup_binding binding;

    if (context == NULL || pools == NULL || npcs == NULL || hooks == NULL || released == NULL ||
        context->data == NULL || context->data->maps == NULL || context->network == NULL ||
        context->characters != pools->characters || npcs->network != context->network ||
        npcs->pool != pools->characters || npcs->data != context->data ||
        context->network->world == NULL || context->network->world->maps != pools->world.maps ||
        context->network->world->objects != pools->objects) return CG_MAP_INVALID_ARGUMENT;
    prepared = *hooks;
    binding.npcs = npcs;
    binding.cleanup = hooks->cleanup;
    binding.context = hooks->cleanup_context;
    binding.hooks = hooks;
    binding.user = user;
    binding.boxes = &pools->boxes;
    binding.evacuated = 0;
    prepared.warning = warn_dungeon;
    prepared.evacuate = evacuate_dungeon;
    prepared.cleanup = cleanup_dungeon;
    prepared.cleanup_context = &binding;
    return cg_map_data_tick_dungeons(context->data->maps, pools->dungeon_slots, pools->dungeon_count,
        &pools->boxes, pools->dungeons, pools->dungeon_count, now, &prepared, &binding, released);
}

static int start_upstream(cg_login_network *network, const cg_setup_config *config)
{
    const char *host = cg_setup_config_string(config, "acserv");
    const char *name = cg_setup_config_string(config, "gameservname");
    const char *password = cg_setup_config_string(config, "acpasswd");
    int32_t port;
    int32_t number;

    if (host == NULL || name == NULL || password == NULL ||
        !cg_setup_config_integer(config, "acservport", &port) ||
        !cg_setup_config_integer(config, "servernumber", &number)) return 0;
    return cg_login_network_start_upstream(network, host, (uint16_t)port, name, password, number);
}

static void stop_owned_upstream(cg_game_service *service)
{
    cg_login_network *network = service->network;

    if (!service->owns_upstream) return;
    if (network->upstream_slot >= 0) cg_login_network_detach(network, (size_t)network->upstream_slot);
    cg_login_upstream_stop(network->upstream);
    network->upstream = NULL;
    service->owns_upstream = 0;
}

int cg_game_service_start(const cg_game_service_context *context, size_t *spawned,
                            cg_game_service **out)
{
    cg_game_service *service;
    cg_game_dungeon_context dungeons = {0};

    if (spawned == NULL || out == NULL) return 0;
    *spawned = 0;
    *out = NULL;
    if (context == NULL || context->network == NULL || context->characters == NULL ||
        context->data == NULL || context->workers == NULL || context->worker_count == 0 ||
        context->network->connections == NULL || context->network->count == 0 ||
        context->network->queue == NULL || context->network->queue->jobs == NULL ||
        context->network->entry_context == NULL || context->network->prepare_logout == NULL ||
        context->network->inventory_actions == NULL) return 0;
    for (size_t i = 0; i < context->worker_count; ++i) {
        if (context->workers[i].database == NULL) return 0;
        for (size_t j = 0; j < i; ++j) {
            if (context->workers[i].database == context->workers[j].database) return 0;
        }
    }
    if ((context->network->pet_actions == NULL || context->network->pet_actions->verify_position == NULL) &&
        (context->network->walk_actions == NULL || context->network->walk_actions->queue == NULL)) return 0;
    if ((context->network->chat == NULL || context->network->chat->random == NULL) &&
        (context->network->item_activation == NULL || context->network->item_activation->random == NULL)) return 0;
    if ((context->network->battle_runtime == NULL) != (context->network->battle_encounter == NULL)) return 0;
    if (context->network->battle_runtime != NULL &&
        (!cg_battle_runtime_poll_ready(context->network->battle_runtime) ||
         context->network->battle_command == NULL || context->network->battle_withdraw == NULL ||
         context->network->battle_return == NULL ||
         context->network->battle_runtime->battles != context->network->battle_encounter->battles ||
         context->network->battle_runtime->count != context->network->battle_encounter->count)) return 0;
    if (context->dungeons != NULL) {
        dungeons = *context->dungeons;
        if (dungeons.pools == NULL || dungeons.npcs == NULL) return 0;
        if (dungeons.queue == NULL) {
            if (dungeons.queue_count != 0) return 0;
            dungeons.queue = dungeons.pools->dungeon_queue;
            dungeons.queue_count = dungeons.pools->dungeon_queue_count;
        }
        if (dungeons.queue == dungeons.pools->dungeon_queue) {
            if (!dungeons.pools->dungeon_queue_mutex_initialized ||
                (dungeons.queue_mutex != NULL && dungeons.queue_mutex != &dungeons.pools->dungeon_queue_mutex)) return 0;
            dungeons.queue_mutex = &dungeons.pools->dungeon_queue_mutex;
            if (!dungeons.pools->dungeon_queue_changed_initialized ||
                (dungeons.queue_changed != NULL && dungeons.queue_changed != &dungeons.pools->dungeon_queue_changed)) return 0;
            dungeons.queue_changed = &dungeons.pools->dungeon_queue_changed;
        }
        if (dungeons.queue == NULL || dungeons.queue_count == 0 ||
            (dungeons.queue_changed != NULL && dungeons.queue_mutex == NULL) ||
            (dungeons.queue == dungeons.pools->dungeon_queue &&
             dungeons.queue_count != dungeons.pools->dungeon_queue_count) ||
            dungeons.pools->characters != context->characters ||
            dungeons.npcs->network != context->network || dungeons.npcs->pool != context->characters ||
            dungeons.npcs->data != context->data) return 0;
        if (dungeons.jobs != NULL) {
            if (dungeons.queue != dungeons.pools->dungeon_queue || context->data->maps == NULL) return 0;
            for (unsigned i = 0; i < 2; ++i) {
                const cg_dungeon_generation_job *job = dungeons.jobs + i;
                const cg_login_dungeon_npc_context *npcs = dungeons.npcs + i;

                if (job->data != context->data->maps || job->slots != dungeons.pools->dungeon_slots ||
                    job->slot_count != dungeons.pools->dungeon_count ||
                    job->entries != dungeons.pools->dungeons || job->count != dungeons.pools->dungeon_count ||
                    job->boxes != &dungeons.pools->boxes || job->counter != &dungeons.pools->dungeon_counter ||
                    job->hooks != &npcs->hooks || job->user != npcs || job->workspace != npcs->workspace ||
                    npcs->hooks.specials != npcs->specials || npcs->network != context->network ||
                    npcs->pool != context->characters || npcs->data != context->data) return 0;
            }
        }
    }
    for (size_t i = 0; i < context->network->count; ++i) {
        const cg_login_connection *connection = context->network->connections + i;

        if ((int)i == context->network->upstream_slot) continue;
        if (connection->socket_fd >= 0 || connection->session.active || connection->unlock_pending) return 0;
    }
    if (!cg_login_queue_idle(context->network->queue)) return 0;
    service = calloc(1, sizeof(*service));
    if (service == NULL) return 0;
    service->network = context->network;
    service->characters = context->characters;
    service->data = context->data;
    service->context = *context;
    if (context->dungeons != NULL) {
        service->dungeons = dungeons;
        service->context.dungeons = &service->dungeons;
    }
    service->listener = -1;
    if (context->setup != NULL && context->network->upstream == NULL && context->network->upstream_slot < 0) {
        if (!start_upstream(context->network, context->setup)) goto fail;
        service->owns_upstream = 1;
    }
    service->no_delay = context->no_delay;
    service->listener = cg_network_listen(context->port, context->reuse_address);
    if (service->listener < 0) goto fail;
    if (!cg_login_network_spawn_game_npcs(context->network, context->characters, context->data, spawned)) goto fail;
    if (dungeons.jobs != NULL &&
        !cg_dungeon_workers_start(dungeons.jobs, dungeons.queue, dungeons.queue_count,
            dungeons.pools->dungeon_queue_cursors, dungeons.pools->dungeon_current_config_ids,
            dungeons.queue_mutex, dungeons.queue_changed, &service->dungeon_workers)) goto fail;
    if (!cg_login_workers_start(context->workers, context->worker_count, context->network->queue,
                                context->idle_milliseconds, &service->workers)) goto fail;
    if (context->dungeons != NULL) {
        context->network->close_gm_dungeon = close_gm_dungeon;
        context->network->gm_dungeon_context = service;
    }
    context->network->dungeon_workers = service->dungeon_workers;
    *out = service;
    return 1;

fail:
    if (service->listener >= 0) close(service->listener);
    service->listener = -1;
    service->draining = 1;
    if (!cg_dungeon_workers_stop(&service->dungeon_workers)) {
        *out = service;
        return 0;
    }
    if (!cg_login_workers_join(&service->workers)) {
        *out = service;
        return 0;
    }
    stop_owned_upstream(service);
    free(service);
    return 0;
}

static int step_dungeons(cg_game_service *service)
{
    const cg_game_dungeon_context *dungeons = service->context.dungeons;
    cg_dungeon_runtime_table runtime;
    struct tm local_time;
    time_t now;
    size_t enqueued;
    size_t released;
    cg_map_result scheduled;

    if (dungeons == NULL) return 1;
    now = (time_t)service->network->current_time;
    if (localtime_r(&now, &local_time) == NULL) return 0;
    if (service->dungeon_clock_initialized && service->dungeon_second == local_time.tm_sec &&
        service->dungeon_minute == local_time.tm_min) return 1;
    service->dungeon_clock_initialized = 1;
    service->dungeon_second = local_time.tm_sec;
    service->dungeon_minute = local_time.tm_min;
    runtime.entries = dungeons->pools->dungeons;
    runtime.count = dungeons->pools->dungeon_count;
    if (dungeons->queue_mutex != NULL && pthread_mutex_lock(dungeons->queue_mutex) != 0) return 0;
    scheduled = cg_map_data_schedule(service->data->maps, &local_time, &runtime,
                                       dungeons->queue, dungeons->queue_count, &enqueued);
    if (scheduled == CG_MAP_OK && enqueued != 0 && dungeons->queue_changed != NULL) {
        pthread_cond_broadcast(dungeons->queue_changed);
    }
    if (dungeons->queue_mutex != NULL) pthread_mutex_unlock(dungeons->queue_mutex);
    if (scheduled != CG_MAP_OK) return 0;
    if (service->network->dungeon_expire_count != 0) {
        if (!cg_map_registry_lock(dungeons->pools->world.maps)) return 0;
        for (size_t i = 0; i < service->network->dungeon_expire_count; ++i) {
            for (size_t j = 0; j < dungeons->pools->dungeon_count; ++j) {
                cg_dungeon_runtime_entry *entry = &dungeons->pools->dungeons[j];
                if (entry->active && entry->second == service->network->dungeon_expire_sequences[i]) {
                    entry->fields[0] = 1;
                    break;
                }
            }
        }
        service->network->dungeon_expire_count = 0;
        cg_map_registry_unlock(dungeons->pools->world.maps);
    }
    return cg_game_service_tick_dungeons(&service->context, dungeons->pools, dungeons->npcs,
        &dungeons->lifecycle, dungeons->user, service->network->current_time, &released) == CG_MAP_OK;
}

static int service_step(cg_game_service *service)
{
    int result;
    uint32_t now[2];
    uint32_t elapsed;

    if (service == NULL || service->draining) return 0;
    for (size_t i = 0; i < service->network->count; ++i) {
        if (cg_login_network_accept(service->network, service->listener, service->no_delay) < 0) break;
    }
    result = cg_login_network_step(service->network);
    if (!result) return 0;
    now[0] = (uint32_t)service->network->current_time;
    now[1] = (uint32_t)service->network->current_microseconds;
    elapsed = (now[0] - service->npc_generation_time[0]) * UINT32_C(1000000) +
              now[1] - service->npc_generation_time[1];
    if (elapsed >= UINT32_C(1000000)) {
        size_t spawned;

        service->npc_generation_time[0] = now[0];
        service->npc_generation_time[1] = now[1];
        if (!cg_login_network_step_npc_generation(service->network, service->characters, service->data,
                                                    &service->npc_cursor, &spawned)) return 0;
    }
    return step_dungeons(service) ? result : 0;
}

int cg_game_service_step(cg_game_service *service)
{
    cg_map_registry *maps;
    int result;

    if (service == NULL || service->draining) return 0;
    if (service->dungeon_workers != NULL && cg_dungeon_workers_status(service->dungeon_workers) != 1) return 0;
    maps = service->data->maps->maps;
    if (!cg_map_registry_lock(maps)) return 0;
    if (!cg_encounter_file_lock(service->data->maps->encounters)) {
        cg_map_registry_unlock(maps);
        return 0;
    }
    result = service_step(service);
    cg_encounter_file_unlock(service->data->maps->encounters);
    cg_map_registry_unlock(maps);
    return result;
}

int cg_game_service_close(cg_game_service **service)
{
    cg_game_service *running;
    int result;

    if (service == NULL) return -1;
    running = *service;
    if (running == NULL) return 1;
    if (!running->draining) {
        close(running->listener);
        running->listener = -1;
        running->draining = 1;
    }
    running->network->close_gm_dungeon = NULL;
    running->network->dungeon_expire_count = 0;
    running->network->gm_dungeon_context = NULL;
    running->network->dungeon_workers = NULL;
    if (!cg_dungeon_workers_stop(&running->dungeon_workers)) return -1;
    result = cg_login_network_drain(running->network);
    if (result != 1) return result;
    if (!cg_login_workers_join(&running->workers)) return -1;
    if (running->context.setup != NULL) {
        const char *npc_path = cg_setup_config_string(running->context.setup, "dungeonnpcfile");
        const char *encounter_path = cg_setup_config_string(running->context.setup, "dungeonencountfile");
        const char *tech_area_path = cg_setup_config_string(running->context.setup, "tech_areafile");
        int saved = 1;

        if (npc_path != NULL && (running->data->maps == NULL ||
            cg_npc_save_dungeons(npc_path, running->data->maps->npcs) != CG_MAP_OK)) saved = 0;
        if (encounter_path != NULL && (running->data->maps == NULL ||
            cg_encounter_file_save_dungeons(encounter_path, running->data->maps->encounters) != CG_MAP_OK)) saved = 0;
        if (tech_area_path != NULL && (running->data->maps == NULL ||
            cg_tech_area_save_dungeons(tech_area_path, running->data->maps->tech_areas) != CG_MAP_OK)) saved = 0;
        if (!saved) return -1;
    }
    stop_owned_upstream(running);
    free(running);
    *service = NULL;
    return 1;
}
