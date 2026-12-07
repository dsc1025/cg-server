#include "game_pools.h"

#include <limits.h>
#include <stdlib.h>

static const cg_character_item *display_item(void *context, int number)
{
    cg_game_pools *pools = context;
    const cg_character_inventory_entry *entry = cg_item_pool_get(pools->items, number);

    return entry == NULL ? NULL : &entry->item;
}

void cg_game_pools_free(cg_game_pools *pools)
{
    if (pools == NULL) return;
    cg_character_pool_free(pools->characters);
    cg_item_pool_free(pools->items);
    cg_map_objects_free(pools->objects);
    free(pools->dungeons);
    free(pools->dungeon_slots);
    free(pools->dungeon_queue);
    if (pools->dungeon_queue_changed_initialized) pthread_cond_destroy(&pools->dungeon_queue_changed);
    if (pools->dungeon_queue_mutex_initialized) pthread_mutex_destroy(&pools->dungeon_queue_mutex);
    free(pools->boxes.entries);
    free(pools->battle_items);
    free(pools->battles);
    free(pools->battle_enemies.entries);
    free(pools->battle_enemies.available);
    free(pools);
}

int cg_game_pools_create_battles(cg_game_pools *pools, const cg_setup_config *config, int pooled_items)
{
    cg_battle_runtime *battles;
    int (*items)[CG_BATTLE_POOLED_ITEM_SLOTS] = NULL;
    int32_t count;

    if (pools == NULL || pools->characters == NULL || config == NULL ||
        pools->battles != NULL || pools->battle_items != NULL || pools->battle_count != 0 ||
        (pooled_items != 0 && pooled_items != 1) ||
        !cg_setup_config_integer(config, "battlenum", &count) || count <= 0 ||
        (size_t)count > SIZE_MAX / sizeof(*battles) ||
        (pooled_items && (size_t)count > SIZE_MAX / sizeof(*items))) return 0;
    battles = calloc((size_t)count, sizeof(*battles));
    if (battles == NULL) return 0;
    if (pooled_items) {
        items = malloc((size_t)count * sizeof(*items));
        if (items == NULL) {
            free(battles);
            return 0;
        }
    }
    if (!cg_battle_runtime_initialize_pool(battles, (size_t)count, items)) {
        free(items);
        free(battles);
        return 0;
    }
    pools->battles = battles;
    pools->battle_items = items;
    pools->battle_count = (size_t)count;
    pools->battle_cursor = 0;
    pools->battle_characters.characters = pools->characters;
    pools->battle_actors.characters = pools->characters;
    return 1;
}

int cg_game_pools_create_enemies(cg_game_pools *pools, size_t count,
                                   const cg_battle_enemy_generation_context *generation,
                                   uint32_t (*type_mask)(void *context, int type), void *context)
{
    cg_battle_enemy_store store = {0};
    cg_battle_enemy_generation_access access = {0};
    cg_battle_enemy_generation_context configuration;
    cg_character_pet_source_context source;
    size_t *available;

    if (pools != NULL && pools->characters != NULL) {
        size_t shared_count = cg_character_pool_other_capacity(pools->characters);

        if (shared_count == 0 || (count != 0 && count != shared_count)) return 0;
        count = shared_count;
    }
    if (pools == NULL || pools->characters == NULL || pools->battles == NULL ||
        generation == NULL || generation->source == NULL ||
        (generation->items != NULL && generation->items != pools->items) ||
        type_mask == NULL || count == 0 || count > SIZE_MAX / sizeof(*store.entries) ||
        count > SIZE_MAX / sizeof(*available) || pools->battle_enemies.entries != NULL ||
        pools->battle_enemies.available != NULL || pools->battle_characters.other != NULL ||
        pools->battle_actors.read != NULL || pools->battle_actors.write != NULL) return 0;
    configuration = *generation;
    source = *generation->source;
    if (source.enemies == NULL || source.bases == NULL ||
        (source.maximum_drop > 0 && (source.shuffle == NULL || source.shuffle->state == 0 ||
            source.shuffle->state >= UINT32_C(2147483647))) ||
        (source.identity == NULL && source.identity_generator == NULL)) return 0;
    if (source.stats == NULL) source.stats = &pools->stats;
    if (source.random == NULL) {
        source.random = pools->item_factory.random;
        source.random_context = pools->item_factory.random_context;
    }
    if (source.random == NULL) return 0;
    configuration.items = pools->items;
    if (configuration.factory == NULL) configuration.factory = &pools->item_factory;
    configuration.source = &source;
    store.entries = calloc(count, sizeof(*store.entries));
    available = malloc(count * sizeof(*available));
    if (store.entries == NULL || available == NULL) {
        free(store.entries);
        free(available);
        return 0;
    }
    store.count = count;
    store.type_mask = type_mask;
    store.context = context;
    access.store = &store;
    access.generation = &configuration;
    if (!cg_battle_enemy_bind_pool(&access, pools->characters, available)) {
        free(store.entries);
        free(available);
        return 0;
    }
    pools->battle_enemies = store;
    pools->enemy_source = source;
    pools->enemy_generation = configuration;
    pools->enemy_generation.source = &pools->enemy_source;
    pools->enemy_access = access;
    pools->enemy_access.store = &pools->battle_enemies;
    pools->enemy_access.generation = &pools->enemy_generation;
    pools->enemy_access.context = &pools->battle_enemies;
    if (!cg_battle_enemy_bind(&pools->battle_enemies, &pools->battle_characters,
        &pools->battle_actors, &pools->battle_ai)) {
        free(pools->battle_enemies.entries);
        free(pools->battle_enemies.available);
        pools->battle_enemies = (cg_battle_enemy_store){0};
        pools->enemy_source = (cg_character_pet_source_context){0};
        pools->enemy_generation = (cg_battle_enemy_generation_context){0};
        pools->enemy_access = (cg_battle_enemy_generation_access){0};
        return 0;
    }
    pools->battle_ai.bases = pools->enemy_source.bases;
    return 1;
}

int cg_game_pools_bind_generation(cg_game_pools *pools, cg_map_data *data, cg_dungeon_generation_job *job)
{
    if (pools == NULL || data == NULL || job == NULL || pools->dungeons == NULL ||
        pools->dungeon_slots == NULL || pools->dungeon_count == 0 || pools->world.maps != data->maps ||
        (job->data != NULL && job->data != data) ||
        (job->slots != NULL && job->slots != pools->dungeon_slots) ||
        (job->entries != NULL && job->entries != pools->dungeons) ||
        (job->boxes != NULL && job->boxes != &pools->boxes) ||
        (job->counter != NULL && job->counter != &pools->dungeon_counter) ||
        !cg_map_registry_dungeon_slots_valid(data->maps, pools->dungeon_slots, pools->dungeon_count)) return 0;
    job->data = data;
    job->slots = pools->dungeon_slots;
    job->slot_count = pools->dungeon_count;
    job->entries = pools->dungeons;
    job->count = pools->dungeon_count;
    job->counter = &pools->dungeon_counter;
    job->boxes = &pools->boxes;
    return 1;
}

int cg_game_pools_prepare_dungeons(const cg_setup_config *config, cg_game_pools **out)
{
    cg_game_pools *pools;
    int32_t count;

    if (out == NULL) return 0;
    *out = NULL;
    if (config == NULL || !cg_setup_config_integer(config, "autodungeonnum", &count) ||
        count < 0 || (size_t)count > SIZE_MAX / sizeof(*pools->dungeons)) return 0;
    pools = calloc(1, sizeof(*pools));
    if (pools == NULL) return 0;
    if (count != 0) {
        pools->dungeons = calloc((size_t)count, sizeof(*pools->dungeons));
        if (pools->dungeons == NULL) {
            cg_game_pools_free(pools);
            return 0;
        }
    }
    pools->dungeon_count = (size_t)count;
    pools->dungeon_current_config_ids[0] = -1;
    pools->dungeon_current_config_ids[1] = -1;
    *out = pools;
    return 1;
}

int cg_game_pools_initialize(cg_game_pools *pools, const cg_setup_config *config,
                             const cg_primary_config *primary, const cg_game_data *data,
                             cg_item_template_random random, void *random_context)
{
    int32_t fdnum;
    int32_t dummynum;
    int32_t petnum;
    int32_t othercharnum;
    int32_t objnum;
    int32_t itemnum;
    int32_t servernumber;
    int32_t timeoutsafetime;
    int32_t mapjobnum;
    int32_t itemboxentrynum;
    int32_t encountmemorynum;
    size_t players;

    if (pools == NULL || config == NULL || primary == NULL || random == NULL || data == NULL ||
        data->items == NULL || data->items->templates == NULL || data->skills == NULL ||
        data->maps == NULL || data->maps->maps == NULL || data->maps->tiles == NULL ||
        data->maps->dungeon_configs == NULL || data->login_points == NULL ||
        !cg_setup_config_integer(config, "fdnum", &fdnum) ||
        !cg_setup_config_integer(config, "dummynum", &dummynum) ||
        !cg_setup_config_integer(config, "petnum", &petnum) ||
        !cg_setup_config_integer(config, "othercharnum", &othercharnum) ||
        !cg_setup_config_integer(config, "objnum", &objnum) ||
        !cg_setup_config_integer(config, "itemnum", &itemnum) ||
        !cg_setup_config_integer(config, "servernumber", &servernumber) ||
        !cg_setup_config_integer(config, "timeoutsafetime", &timeoutsafetime) ||
        !cg_setup_config_integer(config, "mapjobnum", &mapjobnum) ||
        !cg_setup_config_integer(config, "itemboxentrynum", &itemboxentrynum) ||
        mapjobnum < 0 || (size_t)mapjobnum > SIZE_MAX / sizeof(*pools->dungeon_queue) ||
        itemboxentrynum < 0 || (size_t)itemboxentrynum > SIZE_MAX / sizeof(*pools->boxes.entries) ||
        fdnum < 0 || dummynum < 0 || petnum <= 0 || othercharnum < 0 || objnum <= 0 || itemnum <= 0) return 0;
    players = (size_t)fdnum + (size_t)dummynum;
    if (players == 0 || players > INT_MAX || (size_t)petnum > (size_t)INT_MAX - players ||
        (size_t)othercharnum > (size_t)INT_MAX - players - (size_t)petnum) return 0;
    if (pools->dungeon_count != 0) {
        pools->dungeon_slots = calloc(pools->dungeon_count, sizeof(*pools->dungeon_slots));
        if (pools->dungeon_slots == NULL ||
            cg_map_registry_reserve_dungeons(data->maps->maps, pools->dungeon_count) != CG_MAP_OK ||
            !cg_map_registry_init_dungeon_slots(data->maps->maps, pools->dungeon_slots, pools->dungeon_count)) return 0;
    }
    if (cg_setup_config_integer(config, "encountmemorynum", &encountmemorynum)) {
        if (encountmemorynum < 0 || cg_encounter_file_reserve_paths(data->maps->encounters,
                cg_setup_config_string(config, "encountfile"),
                cg_setup_config_string(config, "dungeonencountfile"), (size_t)encountmemorynum) != CG_MAP_OK) return 0;
    }
    if (mapjobnum != 0) {
        pools->dungeon_queue = malloc((size_t)mapjobnum * sizeof(*pools->dungeon_queue));
        if (pools->dungeon_queue == NULL) return 0;
        if (pthread_mutex_init(&pools->dungeon_queue_mutex, NULL) != 0) return 0;
        pools->dungeon_queue_mutex_initialized = 1;
        if (pthread_cond_init(&pools->dungeon_queue_changed, NULL) != 0) return 0;
        pools->dungeon_queue_changed_initialized = 1;
        for (size_t i = 0; i < (size_t)mapjobnum; ++i) pools->dungeon_queue[i] = -1;
    }
    pools->dungeon_queue_count = (size_t)mapjobnum;
    if (itemboxentrynum != 0) {
        pools->boxes.entries = calloc((size_t)itemboxentrynum, sizeof(*pools->boxes.entries));
        if (pools->boxes.entries == NULL) return 0;
    }
    pools->boxes.count = (size_t)itemboxentrynum;
    if (!cg_primary_config_suit_limits(primary, &pools->suit_limits) ||
        !cg_primary_config_stats(primary, &pools->stats) ||
        !cg_primary_config_lottery(primary, &pools->lottery) ||
        !cg_primary_config_pet_loyalty(primary, &pools->loyalty) ||
        !cg_primary_config_fame(primary, &pools->fame) ||
        !cg_map_objects_create(data->maps->maps, (size_t)objnum, &pools->objects) ||
        !cg_character_pool_create_partitioned(players, (size_t)petnum, (size_t)othercharnum,
                                                pools->objects, &pools->characters) ||
        !cg_item_pool_create((size_t)itemnum, &pools->items) ||
        !cg_character_pool_bind_item_pool(pools->characters, pools->items) ||
        !cg_character_pool_bind_profile_tables(pools->characters, data->profile, data->about)) return 0;
    if (data->maps->warps != NULL) {
        const cg_map_warps *warps = data->maps->warps;

        for (size_t i = 0; i < warps->count; ++i) {
            const cg_map_warp *warp = warps->entries + i;
            int fields[12] = {4, 0, 0, warp->source_x, warp->source_y, warp->source_floor,
                              0, warp->destination_floor, warp->destination_x, warp->destination_y};

            if (!warp->dynamic) cg_map_objects_add(pools->objects, fields);
        }
    }
    pools->world.maps = data->maps->maps;
    pools->world.objects = pools->objects;
    pools->world.character_event = cg_character_pool_npc_event;
    pools->world.character_context = pools->characters;
    pools->world.object_display = cg_character_pool_object_display;
    pools->display.pool = pools->characters;
    pools->display.appearance.titles = data->title_names;
    pools->display.appearance.head_gear = data->head_gear;
    pools->display.appearance.guild_name = "";
    pools->display.appearance.guild_title = "";
    pools->display.appearance.extra = "";
    pools->display.item = display_item;
    pools->display.context = pools;
    pools->world.object_context = &pools->display;
    pools->item_factory.templates = data->items->templates;
    pools->item_factory.limits = data->item_limits;
    pools->item_factory.random = random;
    pools->item_factory.random_context = random_context;
    pools->item_factory.lottery = &pools->lottery;
    pools->box_loot.catalog = data->items;
    pools->box_loot.factory = &pools->item_factory;
    pools->box_loot.random = random;
    pools->box_loot.random_context = random_context;
    pools->calculation.stats = &pools->stats;
    pools->calculation.jobs = data->skills->jobs;
    pools->calculation.suits = data->suits;
    pools->calculation.skills = data->skills->skills;
    pools->calculation.groups = data->skills->groups;
    pools->calculation.limits = &pools->suit_limits;
    pools->skill_options.suits = data->suits;
    pools->skill_options.random = random;
    pools->skill_options.context = random_context;
    pools->calculation.riding_options = &pools->skill_options;
    pools->loyalty.skills = data->skills->skills;
    pools->loyalty.jobs = data->skills->jobs;
    pools->loyalty.techs = data->skills->techs;
    pools->position.maps = data->maps->maps;
    pools->position.tiles = data->maps->tiles;
    pools->position.dungeons = data->maps->dungeon_configs;
    pools->position.points = data->login_points;
    pools->position.save_timeout = (uint32_t)timeoutsafetime;
    pools->position.server_number = servernumber;
    pools->position.random = random;
    pools->position.random_context = random_context;
    {
        const char *directory = cg_setup_config_string(config, "autodungeonmapdir");
        int saving = cg_primary_config_integer(primary, "savemazemap", 0) != 0;

        if (saving && directory == NULL) return 0;
        if (cg_map_registry_configure_dungeon_storage(data->maps->maps, directory, saving) != CG_MAP_OK) return 0;
    }
    return 1;
}

int cg_game_pools_create(const cg_setup_config *config, const cg_primary_config *primary,
                            const cg_game_data *data, cg_item_template_random random, void *random_context,
                            cg_game_pools **out)
{
    if (!cg_game_pools_prepare_dungeons(config, out)) return 0;
    if (cg_game_pools_initialize(*out, config, primary, data, random, random_context)) return 1;
    cg_game_pools_free(*out);
    *out = NULL;
    return 0;
}
