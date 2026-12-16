#define _POSIX_C_SOURCE 200809L

#include "setup_config.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    const char *name;
    unsigned capacity;
    unsigned width;
} setup_field;

static const setup_field fields[] = {
    {"debuglevel", 0, 1},
    {"usememoryunit", 0, 4},
    {"usememoryunitnum", 0, 4},
    {"acserv", 32, 0},
    {"acservport", 0, 2},
    {"mlserv", 32, 0},
    {"mlservport", 0, 2},
    {"acpasswd", 32, 0},
    {"gameservname", 32, 0},
    {"port", 0, 2},
    {"servernumber", 0, 4},
    {"adjusttime", 0, 4},
    {"shipadjust", 0, 4},
    {"reuseaddr", 0, 4},
    {"nodelay", 0, 4},
    {"saacwritenum", 0, 4},
    {"saacreadnum", 0, 4},
    {"fdnum", 0, 2},
    {"dummynum", 0, 2},
    {"petnum", 0, 4},
    {"othercharnum", 0, 4},
    {"dbservname", 32, 0},
    {"dbusername", 32, 0},
    {"dbpassword", 32, 0},
    {"dbdatabasename", 32, 0},
    {"dbcharset", 32, 0},
    {"dbport", 0, 4},
    {"dbengine", 0, 4},
    {"dbquenum", 0, 4},
    {"authquenum", 0, 4},
    {"objnum", 0, 4},
    {"itemnum", 0, 4},
    {"battlenum", 0, 4},
    {"autodungeonnum", 0, 4},
    {"housenum", 0, 4},
    {"mapjobnum", 0, 4},
    {"boltaclistnum", 0, 4},
    {"boltacnum", 0, 4},
    {"itemboxentrynum", 0, 4},
    {"topdir", 64, 0},
    {"mapdir", 64, 0},
    {"materialmapdir", 64, 0},
    {"autodungeonmapdir", 64, 0},
    {"housemapdir", 64, 0},
    {"houseroomfile", 64, 0},
    {"tech_areafile", 64, 0},
    {"maptilefile", 64, 0},
    {"battlemapfile", 64, 0},
    {"maplogfile", 64, 0},
    {"itemfile", 64, 0},
    {"itemrecipefile", 64, 0},
    {"itemmaterialfile", 64, 0},
    {"titlenamefile", 64, 0},
    {"titleconfigfile", 64, 0},
    {"encountfile", 64, 0},
    {"enemyfile", 64, 0},
    {"enemybasefile", 64, 0},
    {"groupfile", 64, 0},
    {"magicfile", 64, 0},
    {"itematomfile", 64, 0},
    {"effectfile", 64, 0},
    {"quizfile", 64, 0},
    {"jobsfile", 64, 0},
    {"jobs_ancestryfile", 64, 0},
    {"skillfile", 64, 0},
    {"skillexpfile", 64, 0},
    {"skilllvfile", 64, 0},
    {"techfile", 64, 0},
    {"techareafile", 64, 0},
    {"rebirthfile", 64, 0},
    {"battlerebirthfile", 64, 0},
    {"ridepetfile", 64, 0},
    {"debuggerfile", 64, 0},
    {"maketimefile", 64, 0},
    {"msgtxtfile", 64, 0},
    {"badmsgtxtfile", 64, 0},
    {"itemautofile", 64, 0},
    {"shipfile", 64, 0},
    {"harborfile", 64, 0},
    {"morphfile", 64, 0},
    {"morphpuk2file", 64, 0},
    {"kiribanfile", 64, 0},
    {"guisefile", 64, 0},
    {"rssfile", 64, 0},
    {"fishfile", 64, 0},
    {"lsgenlogfilename", 64, 0},
    {"storedir", 64, 0},
    {"npcfile", 64, 0},
    {"warpfile", 64, 0},
    {"borderfile", 64, 0},
    {"dungeonconffile", 64, 0},
    {"dungeonnpcfile", 64, 0},
    {"dungeonencountfile", 64, 0},
    {"makeseqfile", 64, 0},
    {"activedungeonfile", 64, 0},
    {"itemboxfile", 64, 0},
    {"tobossnpcfile", 64, 0},
    {"petmailimpossiblefile", 64, 0},
    {"petmailmistakefile", 64, 0},
    {"enemyaifile", 64, 0},
    {"enemymsgfile", 64, 0},
    {"logdir", 64, 0},
    {"logconfname", 64, 0},
    {"mapjobfile", 64, 0},
    {"chatmagicpasswd", 64, 0},
    {"chatmagiccdkeycheck", 0, 4},
    {"filesearchnum", 0, 4},
    {"npccreatenum", 0, 4},
    {"encountmemorynum", 0, 4},
    {"techareamemorynum", 0, 4},
    {"netiointerval", 0, 4},
    {"walkinterval", 0, 4},
    {"CAinterval", 0, 4},
    {"CDinterval", 0, 4},
    {"CharSaveinterval", 0, 4},
    {"Onelooptime", 0, 4},
    {"Petdeletetime", 0, 4},
    {"Itemdeletetime", 0, 4},
    {"getskillpopulationtime", 0, 4},
    {"addressbookoffmesgnum", 0, 4},
    {"protocolreadfrequency", 0, 4},
    {"allowerrornum", 0, 4},
    {"loghour", 0, 4},
    {"battledebugmsg", 0, 4},
    {"nologinrankdown", 0, 4},
    {"endofgmsvfile", 64, 0},
    {"albumversion", 0, 4},
    {"fctime", 0, 4},
    {"fccount", 0, 4},
    {"fcwait", 0, 4},
    {"unfairuserdown", 0, 4},
    {"isaocheck", 0, 4},
    {"isaotrialcheck", 0, 4},
    {"golddeletetime", 0, 4},
    {"checksyslogfile", 64, 0},
    {"extraipaddress", 22, 0},
    {"timeoutsafetime", 0, 4},
    {"timeoutchecktime", 0, 4},
    {"housecontractserver", 0, 4},
    {"macrouserdown", 0, 4},
    {"mouselist", 0, 4},
    {"mousecount", 0, 4},
    {"housetime", 0, 4},
    {"nocompress", 0, 4},
    {"betaserver", 0, 4},
    {"geneboxratefile", 64, 0},
    {"guildnum", 0, 4},
    {"guildSaveInterval", 0, 4},
    {"guildlogfile", 64, 0},
    {"guildmonsterfile", 64, 0},
    {"guildmonsterrankfile", 64, 0},
    {"guildmonsteritemfile", 64, 0},
    {"guildmonsterfavoritefile", 64, 0},
    {"guildmonstertextfile", 64, 0},
    {"guildmonsterlogfile", 64, 0},
    {"breedingRoomSaveInterval", 0, 4},
    {"daychargetouse", 0, 4},
    {"paymoneytoonce", 0, 4},
    {"beforemoney", 0, 4},
    {"beforehandgivemoney", 0, 4},
    {"guildItemBoxSaveInterval", 0, 4},
    {"profilelist", 64, 0},
    {"aboutlist", 64, 0},
    {"profileversion", 0, 4},
    {"aboutversion", 0, 4},
    {"mailcharge", 0, 4},
    {"version_conf", 64, 0},
    {"register_enable", 32, 0},
    {"register_interval", 32, 0},
    {"register_limit", 32, 0},
    {"register_trial", 32, 0},
};

enum { SETUP_FIELD_COUNT = sizeof(fields) / sizeof(*fields) };

typedef struct {
    int present;
    int32_t number;
    char text[64];
} setup_value;

struct cg_setup_config {
    char *path;
    setup_value values[SETUP_FIELD_COUNT];
};

typedef struct {
    const char *name;
    size_t offset;
} setup_path_binding;

static const char *const joined_fields[] = {
    "mapdir",
    "materialmapdir",
    "maptilefile",
    "battlemapfile",
    "itemfile",
    "itemrecipefile",
    "itemmaterialfile",
    "effectfile",
    "quizfile",
    "jobsfile",
    "jobs_ancestryfile",
    "skillfile",
    "skillexpfile",
    "skilllvfile",
    "techfile",
    "techareafile",
    "debuggerfile",
    "maketimefile",
    "titlenamefile",
    "lsgenlogfilename",
    "storedir",
    "petmailimpossiblefile",
    "petmailmistakefile",
    "enemyaifile",
    "enemymsgfile",
    "shipfile",
    "harborfile",
    "morphfile",
    "kiribanfile",
    "guisefile",
    "rssfile",
    "fishfile",
};

static const setup_path_binding game_paths[] = {
    {"msgtxtfile", offsetof(cg_game_data_paths, messages)},
    {"badmsgtxtfile", offsetof(cg_game_data_paths, bad_messages)},
    {"houseroomfile", offsetof(cg_game_data_paths, house_rooms)},
    {"titlenamefile", offsetof(cg_game_data_paths, title_names)},
    {"titleconfigfile", offsetof(cg_game_data_paths, title_rules)},
    {"morphfile", offsetof(cg_game_data_paths, morph)},
    {"morphpuk2file", offsetof(cg_game_data_paths, morph_puk2)},
    {"guisefile", offsetof(cg_game_data_paths, guise)},
    {"rssfile", offsetof(cg_game_data_paths, rss)},
    {"shipfile", offsetof(cg_game_data_paths, ships)},
    {"harborfile", offsetof(cg_game_data_paths, harbors)},
    {"tobossnpcfile", offsetof(cg_game_data_paths, boss_npcs)},
    {"petmailimpossiblefile", offsetof(cg_game_data_paths, petmail_impossible)},
    {"petmailmistakefile", offsetof(cg_game_data_paths, petmail_mistake)},
    {"geneboxratefile", offsetof(cg_game_data_paths, gene_box_rates)},
    {"rebirthfile", offsetof(cg_game_data_paths, rebirth)},
    {"battlerebirthfile", offsetof(cg_game_data_paths, battle_rebirth)},
    {"guildmonsterfile", offsetof(cg_game_data_paths, guild_monsters)},
    {"guildmonsterrankfile", offsetof(cg_game_data_paths, guild_monster_ranks)},
    {"guildmonsteritemfile", offsetof(cg_game_data_paths, guild_monster_items)},
    {"guildmonsterfavoritefile", offsetof(cg_game_data_paths, guild_monster_favorites)},
    {"guildmonstertextfile", offsetof(cg_game_data_paths, guild_monster_text)},
    {"profilelist", offsetof(cg_game_data_paths, profile)},
    {"aboutlist", offsetof(cg_game_data_paths, about)},
    {"debuggerfile", offsetof(cg_game_data_paths, debuggers)},
    {"ridepetfile", offsetof(cg_game_data_paths, ride_pets)},
    {"jobsfile", offsetof(cg_game_data_paths, skills) + offsetof(cg_skill_catalog_paths, jobs)},
    {"jobs_ancestryfile", offsetof(cg_game_data_paths, skills) + offsetof(cg_skill_catalog_paths, ancestry)},
    {"skillfile", offsetof(cg_game_data_paths, skills) + offsetof(cg_skill_catalog_paths, skills)},
    {"skillexpfile", offsetof(cg_game_data_paths, skills) + offsetof(cg_skill_catalog_paths, experience)},
    {"skilllvfile", offsetof(cg_game_data_paths, skills) + offsetof(cg_skill_catalog_paths, job_values)},
    {"techfile", offsetof(cg_game_data_paths, skills) + offsetof(cg_skill_catalog_paths, techs)},
    {"itemfile", offsetof(cg_game_data_paths, items) + offsetof(cg_item_catalog_paths, templates)},
    {"itemrecipefile", offsetof(cg_game_data_paths, items) + offsetof(cg_item_catalog_paths, recipes)},
    {"itemmaterialfile", offsetof(cg_game_data_paths, items) + offsetof(cg_item_catalog_paths, materials)},
    {"itemautofile", offsetof(cg_game_data_paths, items) + offsetof(cg_item_catalog_paths, auto_items)},
    {"enemybasefile", offsetof(cg_game_data_paths, enemies) + offsetof(cg_enemy_catalog_paths, bases)},
    {"enemyfile", offsetof(cg_game_data_paths, enemies) + offsetof(cg_enemy_catalog_paths, enemies)},
    {"groupfile", offsetof(cg_game_data_paths, enemies) + offsetof(cg_enemy_catalog_paths, groups)},
    {"enemyaifile", offsetof(cg_game_data_paths, enemies) + offsetof(cg_enemy_catalog_paths, ai)},
    {"enemymsgfile", offsetof(cg_game_data_paths, enemies) + offsetof(cg_enemy_catalog_paths, talks)},
    {"maptilefile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, tiles)},
    {"dungeonconffile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, dungeon_configs)},
    {"mapdir", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, main_directory)},
    {"materialmapdir", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, material_directory)},
    {"encountfile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, encounters)},
    {"techareafile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, tech_areas)},
    {"tech_areafile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, stored_tech_areas)},
    {"borderfile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, borders)},
    {"warpfile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, warps)},
    {"maketimefile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, dungeon_times)},
    {"effectfile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, effects)},
    {"npcfile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, npcs)},
    {"dungeonnpcfile", offsetof(cg_game_data_paths, maps) + offsetof(cg_map_data_paths, stored_npcs)},
};

static size_t field_index(const char *name)
{
    if (name == NULL) return SETUP_FIELD_COUNT;
    for (size_t i = 0; i < SETUP_FIELD_COUNT; ++i) {
        const unsigned char *left = (const unsigned char *)name;
        const unsigned char *right = (const unsigned char *)fields[i].name;

        while (*left != '\0' && *right != '\0') {
            unsigned first = *left++;
            unsigned second = *right++;

            if (first >= 'A' && first <= 'Z') first += 'a' - 'A';
            if (second >= 'A' && second <= 'Z') second += 'a' - 'A';
            if (first != second) break;
            if (*left == '\0' && *right == '\0') return i;
        }
    }
    return SETUP_FIELD_COUNT;
}

static int32_t number_value(const char *text, unsigned width)
{
    long long value;

    /* Both tokens store one in the native reader. */
    if (strcmp(text, "ON") == 0 || strcmp(text, "OFF") == 0) value = 1;
    else value = strtoll(text, NULL, 10);
    if (value > INT32_MAX) value = INT32_MAX;
    if (value < INT32_MIN) value = INT32_MIN;
    if (width == 1) return (uint8_t)value;
    if (width == 2) return (uint16_t)value;
    return (int32_t)value;
}

static void copy_value(char *output, size_t capacity, const char *text)
{
    size_t length = strlen(text);

    if (length >= capacity) {
        length = 0;
        while (text[length] != '\0') {
            size_t width = (unsigned char)text[length] >= 0x80 && text[length + 1] != '\0' ? 2 : 1;

            if (length + width >= capacity) break;
            length += width;
        }
    }
    memcpy(output, text, length);
    output[length] = '\0';
}

static void join_paths(cg_setup_config *config)
{
    const char *root = cg_setup_config_string(config, "topdir");

    if (root == NULL) root = "";
    for (size_t i = 0; i < sizeof(joined_fields) / sizeof(*joined_fields); ++i) {
        size_t index = field_index(joined_fields[i]);
        char path[256];

        if (index == SETUP_FIELD_COUNT || !config->values[index].present) continue;
        snprintf(path, sizeof(path), "%s/%s", root, config->values[index].text);
        copy_value(config->values[index].text, fields[index].capacity, path);
    }
}

void cg_setup_config_free(cg_setup_config *config)
{
    if (config == NULL) return;
    free(config->path);
    free(config);
}

cg_map_result cg_setup_config_load(const char *path, cg_setup_config **out)
{
    char hostname[128];
    char line[256];
    char *selected = NULL;
    size_t path_length;
    FILE *file = NULL;
    cg_setup_config *config;

    if (path == NULL || *path == '\0' || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    path_length = strlen(path);
    if (path_length > SIZE_MAX - sizeof(hostname) - 1) return CG_MAP_NO_MEMORY;
    if (gethostname(hostname, sizeof(hostname)) == 0) {
        char *dot;

        hostname[sizeof(hostname) - 1] = '\0';
        dot = strchr(hostname, '.');
        if (dot != NULL) *dot = '\0';
        selected = malloc(path_length + sizeof(hostname) + 1);
        if (selected == NULL) return CG_MAP_NO_MEMORY;
        snprintf(selected, path_length + sizeof(hostname) + 1, "%s.%s", path, hostname);
        file = fopen(selected, "rb");
        if (file == NULL) {
            free(selected);
            selected = NULL;
        }
    }
    if (file == NULL) {
        file = fopen(path, "rb");
        if (file == NULL) return CG_MAP_IO_ERROR;
        selected = malloc(path_length + 1);
        if (selected != NULL) memcpy(selected, path, path_length + 1);
    }
    config = calloc(1, sizeof(*config));
    if (config == NULL || selected == NULL) {
        fclose(file);
        free(selected);
        free(config);
        return CG_MAP_NO_MEMORY;
    }
    config->path = selected;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *read = line;
        char *write = line;
        char *value;
        char *end;
        size_t index;

        while (*read != '\0' && *read != '\r' && *read != '\n') {
            char byte = *read++;

            if (byte != ' ' && byte != '\t') *write++ = byte;
        }
        *write = '\0';
        if (*line == '\0' || *line == '#') continue;
        value = strchr(line, '=');
        if (value == NULL) continue;
        *value++ = '\0';
        index = field_index(line);
        if (index == SETUP_FIELD_COUNT) continue;
        end = strchr(value, '=');
        if (end != NULL) *end = '\0';
        if (fields[index].capacity != 0) {
            copy_value(config->values[index].text, fields[index].capacity, value);
        } else {
            config->values[index].number = number_value(value, fields[index].width);
        }
        config->values[index].present = 1;
    }
    if (ferror(file)) {
        fclose(file);
        cg_setup_config_free(config);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    join_paths(config);
    *out = config;
    return CG_MAP_OK;
}

cg_map_result cg_setup_config_load_startup(const char *path, uint8_t debug_level,
                                            cg_setup_config **out)
{
    cg_setup_config *config;
    cg_map_result result;
    size_t index = field_index("debuglevel");

    if (out == NULL) return CG_MAP_INVALID_ARGUMENT;
    result = cg_setup_config_load(path, &config);
    if (result != CG_MAP_OK) return result;
    if (config->values[index].number < debug_level) config->values[index].number = debug_level;
    config->values[index].present = 1;
    *out = config;
    return CG_MAP_OK;
}

const char *cg_setup_config_path(const cg_setup_config *config)
{
    return config == NULL ? NULL : config->path;
}

const char *cg_setup_config_string(const cg_setup_config *config, const char *name)
{
    size_t index = field_index(name);

    if (config == NULL || index == SETUP_FIELD_COUNT || !config->values[index].present ||
        fields[index].capacity == 0) return NULL;
    return config->values[index].text;
}

int cg_setup_config_integer(const cg_setup_config *config, const char *name, int32_t *out)
{
    size_t index = field_index(name);

    if (config == NULL || out == NULL || index == SETUP_FIELD_COUNT ||
        !config->values[index].present || fields[index].width == 0) return 0;
    *out = config->values[index].number;
    return 1;
}

int cg_setup_config_apply_data(const cg_setup_config *config, cg_game_data_paths *paths,
                                cg_game_data_limits *limits)
{
    cg_game_data_paths pending_paths;
    cg_game_data_limits pending_limits;
    int32_t value;

    if (config == NULL || paths == NULL || limits == NULL) return 0;
    pending_paths = *paths;
    pending_limits = *limits;
    for (size_t i = 0; i < sizeof(game_paths) / sizeof(*game_paths); ++i) {
        const char *path = cg_setup_config_string(config, game_paths[i].name);

        if (path != NULL) memcpy((unsigned char *)&pending_paths + game_paths[i].offset, &path, sizeof(path));
    }
    if (cg_setup_config_integer(config, "fdnum", &value)) pending_limits.fdnum = (uint16_t)value;
    if (cg_setup_config_integer(config, "npccreatenum", &value)) {
        if (value < 0) return 0;
        pending_limits.npc_reserve = (size_t)value;
    }
    if (cg_setup_config_integer(config, "techareamemorynum", &value)) {
        if (value < 0) return 0;
        pending_limits.tech_area_reserve = (size_t)value;
    }
    if (cg_setup_config_integer(config, "housenum", &value)) {
        if (value < 0) return 0;
        pending_limits.house_capacity = (size_t)value;
    }
    if (cg_setup_config_integer(config, "profileversion", &value)) pending_limits.profile_version = value;
    if (cg_setup_config_integer(config, "aboutversion", &value)) pending_limits.about_version = value;
    *paths = pending_paths;
    *limits = pending_limits;
    return 1;
}
