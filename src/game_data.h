#ifndef CG_GAME_DATA_H
#define CG_GAME_DATA_H

#include "skill_catalog.h"
#include "item_catalog.h"
#include "enemy_catalog.h"
#include "map_data.h"
#include "title_config.h"
#include "suit_data.h"
#include "morph_table.h"
#include "rss_table.h"
#include "ship_data.h"
#include "boss_npc_data.h"
#include "petmail_data.h"
#include "gene_box_rate.h"
#include "experience_data.h"
#include "rebirth_data.h"
#include "battle_damage.h"
#include "guild_monster_data.h"
#include "profile_data.h"
#include "head_cover.h"
#include "debugger_data.h"
#include "login_points.h"
#include "ride_pet.h"
#include "item_limit.h"
#include "localized_messages.h"
#include "protocol_compression.h"

typedef struct {
    const char *messages;
    const char *bad_messages;
    const char *house_rooms;
    const char *title_names;
    const char *title_rules;
    const char *suits;
    const char *morph;
    const char *morph_puk2;
    const char *guise;
    const char *rss;
    const char *ships;
    const char *harbors;
    const char *boss_npcs;
    const char *petmail_impossible;
    const char *petmail_mistake;
    const char *gene_box_rates;
    const char *experience;
    const char *enemy_experience;
    const char *party_experience;
    const char *rebirth;
    const char *battle_rebirth;
    const char *guild_monsters;
    const char *guild_monster_ranks;
    const char *guild_monster_items;
    const char *guild_monster_favorites;
    const char *guild_monster_text;
    const char *profile;
    const char *about;
    const char *head_covers;
    const char *head_gear;
    const char *debuggers;
    const char *login_points;
    const char *login_points_encoding;
    const char *ride_pets;
    const char *item_limits;
    const char *localized_messages;
    const char *localized_messages_encoding;
    const char *compression_dictionary;
    cg_skill_catalog_paths skills;
    cg_item_catalog_paths items;
    cg_enemy_catalog_paths enemies;
    cg_map_data_paths maps;
    const char *npc_event_directory;
} cg_game_data_paths;

typedef struct {
    size_t skill_levels;
    size_t tech_area_reserve;
    size_t npc_reserve;
    size_t house_capacity;
    uint16_t fdnum;
    size_t rebirth_levels;
    size_t battle_rebirth_levels;
    int profile_version;
    int about_version;
    int use_head_covers;
    int use_experience;
    int use_enemy_experience;
    int use_party_experience;
} cg_game_data_limits;

typedef struct {
    cg_message_file *messages;
    cg_message_file *bad_messages;
    cg_localized_messages *localized_messages;
    cg_protocol_compression *compression;
    cg_skill_catalog *skills;
    cg_item_catalog *items;
    cg_enemy_catalog *enemies;
    cg_map_data *maps;
    cg_house_rooms *house_rooms;
    cg_title_names *title_names;
    cg_title_rules *title_rules;
    cg_suit_table *suits;
    cg_morph_table *morph;
    cg_morph_table *morph_puk2;
    cg_morph_table *guise;
    cg_rss_table *rss;
    cg_ship_table *ships;
    cg_harbor_table *harbors;
    cg_boss_npc_table *boss_npcs;
    cg_petmail_table *petmail_impossible;
    cg_petmail_table *petmail_mistake;
    cg_gene_box_rate_table *gene_box_rates;
    cg_experience_table *experience;
    cg_experience_table *enemy_experience;
    int use_experience;
    int use_enemy_experience;
    int use_party_experience;
    cg_party_experience_table *party_experience;
    cg_rebirth_table *rebirth;
    cg_battle_rebirth_table *battle_rebirth;
    int32_t battle_treatment_rows[30][20];
    cg_battle_element_treatments battle_treatments;
    cg_guild_monster_table *guild_monsters;
    cg_guild_monster_rank_table *guild_monster_ranks;
    cg_guild_monster_item_table *guild_monster_items;
    cg_guild_monster_favorite_table *guild_monster_favorites;
    cg_guild_monster_text_table *guild_monster_text;
    cg_profile_table *profile;
    cg_profile_table *about;
    cg_head_cover_table *head_covers;
    cg_head_gear_table *head_gear;
    int use_head_covers;
    cg_debugger_table *debuggers;
    cg_login_point_table *login_points;
    cg_ride_pet_table *ride_pets;
    cg_item_limit_table *item_limits;
    size_t house_capacity;
    size_t house_count;
    char *npc_event_directory;
} cg_game_data;

cg_map_result cg_game_data_load(const cg_game_data_paths *paths,
                                 const cg_game_data_limits *limits,
                                 cg_encounter_dungeon_lookup lookup, void *context,
                                 cg_game_data **out);
void cg_game_data_free(cg_game_data *data);
/* Transfers messages on success only; NULL loads the configured startup messages. */
cg_map_result cg_game_data_load_startup(const cg_game_data_paths *paths,
                                         const cg_game_data_limits *limits,
                                         cg_encounter_dungeon_lookup lookup, void *context,
                                         cg_localized_messages *messages, cg_game_data **out);

#endif
