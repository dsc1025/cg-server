#include "game_data.h"

#include <stdlib.h>
#include <string.h>

cg_map_result cg_game_data_load_startup(const cg_game_data_paths *paths,
                                 const cg_game_data_limits *limits,
                                 cg_encounter_dungeon_lookup lookup, void *context,
                                 cg_localized_messages *messages, cg_game_data **out)
{
    cg_game_data *data;
    cg_map_result result;

    if (paths == NULL || limits == NULL || out == NULL || paths->messages == NULL ||
        paths->bad_messages == NULL || paths->house_rooms == NULL ||
        paths->title_names == NULL || paths->title_rules == NULL || paths->suits == NULL ||
        paths->morph == NULL || paths->morph_puk2 == NULL || paths->guise == NULL ||
        paths->rss == NULL || paths->ships == NULL || paths->harbors == NULL ||
        paths->boss_npcs == NULL || paths->petmail_impossible == NULL ||
        paths->petmail_mistake == NULL || paths->gene_box_rates == NULL ||
        paths->rebirth == NULL || paths->battle_rebirth == NULL ||
        paths->profile == NULL || paths->about == NULL || paths->debuggers == NULL ||
        paths->login_points == NULL || paths->ride_pets == NULL ||
        (limits->use_head_covers == 1 &&
         (paths->head_covers == NULL || paths->head_gear == NULL)) ||
        (limits->use_experience == 1 && paths->experience == NULL) ||
        (limits->use_party_experience == 1 &&
         (paths->enemy_experience == NULL || paths->party_experience == NULL))) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    data = calloc(1, sizeof(*data));
    if (data == NULL) return CG_MAP_NO_MEMORY;
    if (paths->npc_event_directory != NULL && *paths->npc_event_directory != '\0') {
        size_t length = strlen(paths->npc_event_directory) + 1;

        data->npc_event_directory = malloc(length);
        if (data->npc_event_directory == NULL) {
            result = CG_MAP_NO_MEMORY;
            goto fail;
        }
        memcpy(data->npc_event_directory, paths->npc_event_directory, length);
    }
    data->localized_messages = messages;
    result = messages != NULL ? CG_MAP_OK : cg_localized_messages_load_startup(paths->localized_messages,
                                        paths->localized_messages_encoding, &data->localized_messages);
    if (result != CG_MAP_OK) goto fail;
    if (!cg_protocol_compression_load(paths->compression_dictionary, &data->compression)) {
        result = CG_MAP_NO_MEMORY;
        goto fail;
    }
    result = cg_message_file_load(paths->messages, &data->messages);
    if (result != CG_MAP_OK) goto fail;
    result = cg_bad_message_file_load(paths->bad_messages, &data->bad_messages);
    if (result != CG_MAP_OK) goto fail;
    result = cg_skill_catalog_load(&paths->skills, limits->skill_levels, &data->skills);
    if (result != CG_MAP_OK) goto fail;
    result = cg_item_catalog_load(&paths->items, data->skills->skills, &data->items);
    if (result != CG_MAP_OK) goto fail;
    result = cg_enemy_catalog_load(&paths->enemies, &data->enemies);
    if (result != CG_MAP_OK) goto fail;
    result = cg_title_names_load(paths->title_names, &data->title_names);
    if (result != CG_MAP_OK) goto fail;
    result = cg_title_rules_load(paths->title_rules, &data->title_rules);
    if (result != CG_MAP_OK) goto fail;
    (void)cg_suit_load(paths->suits, data->items->templates, &data->suits);
    if (data->suits == NULL) {
        data->suits = calloc(1, sizeof(*data->suits));
        if (data->suits == NULL) {
            result = CG_MAP_NO_MEMORY;
            goto fail;
        }
    }
    result = cg_morph_table_load(paths->morph, &data->morph);
    if (result != CG_MAP_OK) goto fail;
    result = cg_morph_puk2_load(paths->morph_puk2, &data->morph_puk2);
    if (result != CG_MAP_OK) goto fail;
    result = cg_guise_load(paths->guise, &data->guise);
    if (result != CG_MAP_OK) goto fail;
    result = cg_rss_load(paths->rss, &data->rss);
    if (result != CG_MAP_OK) goto fail;
    result = cg_ship_load(paths->ships, &data->ships);
    if (result != CG_MAP_OK) goto fail;
    result = cg_harbor_load(paths->harbors, &data->harbors);
    if (result != CG_MAP_OK) goto fail;
    result = cg_boss_npc_load(paths->boss_npcs, &data->boss_npcs);
    if (result != CG_MAP_OK) goto fail;
    result = cg_petmail_data_load(paths->petmail_impossible, &data->petmail_impossible);
    if (result != CG_MAP_OK) goto fail;
    result = cg_petmail_data_load(paths->petmail_mistake, &data->petmail_mistake);
    if (result != CG_MAP_OK) goto fail;
    result = cg_gene_box_rate_load(paths->gene_box_rates, &data->gene_box_rates);
    if (result != CG_MAP_OK) goto fail;
    data->use_experience = limits->use_experience;
    data->use_enemy_experience = limits->use_enemy_experience;
    data->use_party_experience = limits->use_party_experience;
    if (data->use_experience == 1) {
        result = cg_experience_load(paths->experience, &data->experience);
        if (result != CG_MAP_OK) data->use_experience = 0;
    }
    /* Native startup loads both tables under the party experience switch. */
    if (data->use_party_experience == 1) {
        result = cg_experience_load(paths->enemy_experience, &data->enemy_experience);
        if (result != CG_MAP_OK) data->use_party_experience = 0;
        if (data->use_party_experience == 1) {
            result = cg_party_experience_load(paths->party_experience, &data->party_experience);
            if (result != CG_MAP_OK) data->use_party_experience = 0;
        }
    }
    result = cg_rebirth_load(paths->rebirth, limits->rebirth_levels, &data->rebirth);
    if (result != CG_MAP_OK) goto fail;
    result = cg_battle_rebirth_load(paths->battle_rebirth, limits->battle_rebirth_levels,
                                     &data->battle_rebirth);
    if (result != CG_MAP_OK) goto fail;
    if (!cg_battle_element_treatments_from_rebirth(data->battle_rebirth, data->battle_treatment_rows,
            sizeof(data->battle_treatment_rows) / sizeof(data->battle_treatment_rows[0]),
            &data->battle_treatments)) {
        result = CG_MAP_INVALID_ARGUMENT;
        goto fail;
    }
    result = cg_guild_monster_load(paths->guild_monsters, &data->guild_monsters);
    if (result == CG_MAP_OK) {
        result = cg_guild_monster_rank_load(paths->guild_monster_ranks, &data->guild_monster_ranks);
    }
    if (result == CG_MAP_OK) {
        result = cg_guild_monster_item_load(paths->guild_monster_items, &data->guild_monster_items);
    }
    if (result == CG_MAP_OK) {
        result = cg_guild_monster_favorite_load(paths->guild_monster_favorites,
                                                 &data->guild_monster_favorites);
    }
    if (result == CG_MAP_OK) {
        (void)cg_guild_monster_text_load(paths->guild_monster_text, &data->guild_monster_text);
    }
    result = cg_profile_load(paths->profile, limits->profile_version, &data->profile);
    if (result != CG_MAP_OK) goto fail;
    result = cg_about_load(paths->about, limits->about_version, &data->about);
    if (result != CG_MAP_OK) goto fail;
    if (limits->use_head_covers == 1) {
        result = cg_head_cover_load(paths->head_covers, &data->head_covers);
        if (result == CG_MAP_OK) result = cg_head_gear_load(paths->head_gear, &data->head_gear);
        if (result == CG_MAP_OK) {
            data->use_head_covers = 1;
        } else {
            cg_head_gear_free(data->head_gear);
            cg_head_cover_free(data->head_covers);
            data->head_gear = NULL;
            data->head_covers = NULL;
        }
    }
    result = cg_debugger_load(paths->debuggers, &data->debuggers);
    if (result != CG_MAP_OK) goto fail;
    result = cg_login_points_load(paths->login_points, paths->login_points_encoding,
                                    &data->login_points);
    if (result != CG_MAP_OK) goto fail;
    result = cg_ride_pet_load(paths->ride_pets, &data->ride_pets);
    if (result != CG_MAP_OK) goto fail;
    if (paths->item_limits != NULL) {
        (void)cg_item_limit_load(paths->item_limits, &data->item_limits);
    }
    result = cg_map_data_load(&paths->maps, limits->tech_area_reserve, limits->npc_reserve,
                                lookup, context, &data->maps);
    if (result != CG_MAP_OK) goto fail;
    result = cg_house_rooms_load(paths->house_rooms, &data->house_rooms);
    if (result != CG_MAP_OK) goto fail;
    result = cg_map_data_create_houses(data->maps, data->house_rooms, limits->fdnum,
                                         limits->house_capacity, data->messages,
                                         &data->house_capacity, &data->house_count);
    if (result != CG_MAP_OK) goto fail;
    *out = data;
    return CG_MAP_OK;

fail:
    if (messages != NULL) data->localized_messages = NULL;
    cg_game_data_free(data);
    return result;
}

cg_map_result cg_game_data_load(const cg_game_data_paths *paths,
                                 const cg_game_data_limits *limits,
                                 cg_encounter_dungeon_lookup lookup, void *context,
                                 cg_game_data **out)
{
    return cg_game_data_load_startup(paths, limits, lookup, context, NULL, out);
}

void cg_game_data_free(cg_game_data *data)
{
    if (data == NULL) return;
    cg_map_data_free(data->maps);
    cg_house_rooms_free(data->house_rooms);
    cg_item_limit_free(data->item_limits);
    cg_ride_pet_free(data->ride_pets);
    cg_login_points_free(data->login_points);
    cg_debugger_free(data->debuggers);
    cg_head_gear_free(data->head_gear);
    cg_head_cover_free(data->head_covers);
    cg_profile_free(data->about);
    cg_profile_free(data->profile);
    cg_guild_monster_text_free(data->guild_monster_text);
    cg_guild_monster_favorite_free(data->guild_monster_favorites);
    cg_guild_monster_item_free(data->guild_monster_items);
    cg_guild_monster_rank_free(data->guild_monster_ranks);
    cg_guild_monster_free(data->guild_monsters);
    cg_battle_rebirth_free(data->battle_rebirth);
    cg_rebirth_free(data->rebirth);
    cg_party_experience_free(data->party_experience);
    cg_experience_free(data->enemy_experience);
    cg_experience_free(data->experience);
    cg_gene_box_rate_free(data->gene_box_rates);
    cg_petmail_data_free(data->petmail_mistake);
    cg_petmail_data_free(data->petmail_impossible);
    cg_boss_npc_free(data->boss_npcs);
    cg_harbor_free(data->harbors);
    cg_ship_free(data->ships);
    cg_rss_free(data->rss);
    cg_morph_table_free(data->guise);
    cg_morph_table_free(data->morph_puk2);
    cg_morph_table_free(data->morph);
    cg_suit_free(data->suits);
    cg_title_rules_free(data->title_rules);
    cg_title_names_free(data->title_names);
    cg_enemy_catalog_free(data->enemies);
    cg_item_catalog_free(data->items);
    cg_skill_catalog_free(data->skills);
    cg_message_file_free(data->bad_messages);
    cg_message_file_free(data->messages);
    cg_localized_messages_free(data->localized_messages);
    cg_protocol_compression_free(data->compression);
    free(data->npc_event_directory);
    free(data);
}
