#include "primary_config.h"

#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    const char *fallback;
    size_t offset;
} primary_path;

static const primary_path data_paths[] = {
    {"explistfile", "data/explist.txt", offsetof(cg_game_data_paths, experience)},
    {"loginpointfile", "data/loginPoints.yml", offsetof(cg_game_data_paths, login_points)},
    {"passivefile", "data/passive.yml", offsetof(cg_game_data_paths, skills) + offsetof(cg_skill_catalog_paths, passive)},
    {"itemmaterialextfile", "data/itemmaterial.yml", offsetof(cg_game_data_paths, items) + offsetof(cg_item_catalog_paths, mappings)},
    {"skillgroupfile", "data/skillgroup.yml", offsetof(cg_game_data_paths, skills) + offsetof(cg_skill_catalog_paths, groups)},
    {"petstylefile", "data/petStyle.yml", offsetof(cg_game_data_paths, enemies) + offsetof(cg_enemy_catalog_paths, styles)},
    {"enemyexplistfile", "data/enemyexplist.txt", offsetof(cg_game_data_paths, enemy_experience)},
    {"partyexplistfile", "data/partyexplist.txt", offsetof(cg_game_data_paths, party_experience)},
    {"headcoverlistfile", "data/headcover.txt", offsetof(cg_game_data_paths, head_covers)},
    {"itemlimitfile", "data/itemlimit.txt", offsetof(cg_game_data_paths, item_limits)},
    {"suitfile", "data/suitset.txt", offsetof(cg_game_data_paths, suits)}
};

#define PRIMARY_PATH_COUNT (sizeof(data_paths) / sizeof(*data_paths))

struct cg_primary_config {
    unsigned char *bytes;
    size_t length;
    char paths[PRIMARY_PATH_COUNT][64];
};

static int same_name(const char *left, const char *right)
{
    while (*left != '\0' && *right != '\0') {
        unsigned char a = (unsigned char)*left++;
        unsigned char b = (unsigned char)*right++;

        if (a >= 'A' && a <= 'Z') a += 'a' - 'A';
        if (b >= 'A' && b <= 'Z') b += 'a' - 'A';
        if (a != b) return 0;
    }
    return *left == *right;
}

static char *trim(char *text)
{
    size_t length;

    while (isspace((unsigned char)*text)) ++text;
    length = strlen(text);
    while (length != 0 && isspace((unsigned char)text[length - 1])) --length;
    text[length] = '\0';
    return text;
}

static int read_value(const cg_primary_config *config, const char *name,
                        char *out, size_t capacity, const char *fallback)
{
    size_t cursor = 0;

    if (config->bytes == NULL) {
        *out = '\0';
        return 0;
    }
    while (cursor < config->length) {
        size_t start = cursor;
        size_t end;
        size_t comment;
        size_t first;
        size_t trailing = 0;
        int single = 0;
        int quoted = 0;
        char line[1024];
        char *key;
        char *value;

        while (cursor < config->length && config->bytes[cursor] != '\0' &&
               config->bytes[cursor] != '\r' && config->bytes[cursor] != '\n') ++cursor;
        end = cursor;
        if (cursor < config->length) {
            unsigned char separator = config->bytes[cursor++];

            if (cursor < config->length &&
                ((separator == '\r' && config->bytes[cursor] == '\n') ||
                 (separator == '\n' && config->bytes[cursor] == '\r'))) ++cursor;
        }
        comment = end;
        first = end;
        for (size_t i = start; i < end; ++i) {
            unsigned char byte = config->bytes[i];

            if (byte == '\'') {
                if (!quoted) single = !single;
            } else if (byte == '"') {
                if (!single) quoted = !quoted;
            } else if (byte == '#' || byte == ';') {
                if (!single && !quoted && comment == end) comment = i - trailing;
            } else if (isspace(byte)) {
                ++trailing;
            } else {
                trailing = 0;
                if (comment == end && first == end) first = i;
            }
        }
        if (first == end || trailing > comment - start) continue;
        start = first;
        end = comment - trailing;
        if (end <= start || end - start >= sizeof(line)) continue;
        memcpy(line, config->bytes + start, end - start);
        line[end - start] = '\0';
        if (line[0] == '[' && line[end - start - 1] == ']') break;
        value = strchr(line, '=');
        if (value == NULL) continue;
        *value++ = '\0';
        key = trim(line);
        value = trim(value);
        if (!same_name(key, name)) continue;
        if (*value != '\0') {
            size_t length = strlen(value);

            if (length >= capacity) length = capacity - 1;
            memcpy(out, value, length);
            out[length] = '\0';
            return 1;
        }
        break;
    }
    if (fallback == NULL) fallback = "";
    {
        size_t length = strlen(fallback);

        if (length >= capacity) length = capacity - 1;
        memcpy(out, fallback, length);
        out[length] = '\0';
    }
    return 0;
}

int cg_primary_config_string(const cg_primary_config *config, const char *name,
                                char *out, size_t capacity, const char *fallback)
{
    int found;
    size_t length;

    if (config == NULL || name == NULL || out == NULL || capacity == 0) return 0;
    found = read_value(config, name, out, capacity, fallback);
    length = strlen(out);
    if (found && length != 0 && (out[0] == '\'' || out[0] == '"') &&
        out[length - 1] == out[0]) {
        out[length - 1] = '\0';
        memmove(out, out + 1, length - 1);
    }
    return found;
}

int32_t cg_primary_config_integer(const cg_primary_config *config, const char *name,
                                    int32_t fallback)
{
    char value[64];
    long long number;

    if (config == NULL || name == NULL || !read_value(config, name, value, sizeof(value), NULL)) return fallback;
    number = strtoll(value, NULL, 0);
    if (number > INT32_MAX) return INT32_MAX;
    if (number < INT32_MIN) return INT32_MIN;
    return (int32_t)number;
}

int cg_primary_config_magic(const cg_primary_config *config, cg_battle_magic_context *out, int32_t *maximum_level)
{
    char text[64];
    int32_t level;

    if (config == NULL || out == NULL || maximum_level == NULL) return 0;
    level = cg_primary_config_integer(config, "maxtechlevel", 11);
    if (level < 0) level = 11;
    if (level > 30) level = 30;
    out->critical_enabled = cg_primary_config_integer(config, "magiccrit", 0);
    out->critical_rate_scale = cg_primary_config_integer(config, "magiccritrate", 100);
    cg_primary_config_string(config, "magiccritdmgrate", text, sizeof(text), "1.25");
    out->critical_damage_rate = (float)strtod(text, NULL);
    out->damage.element_rate = cg_primary_config_integer(config, "magicattrrate", 35);
    out->damage.element_limit = cg_primary_config_integer(config, "magicmaxsumattr", 0);
    *maximum_level = level;
    return 1;
}

int cg_primary_config_magic_attack(const cg_primary_config *config, cg_battle_magic_attack_rates *out,
                                      cg_battle_damage_context *relation)
{
    static const char *names[4] = {
        "magicmaxmagicpowerrate", "magicmaxmagicadmrate", "magicmaxmagicpowerratepet", "magicmaxmagicadmratepet"
    };
    static const char *fallbacks[4] = {"0.8", "0.4", "0.8", "0.2"};
    cg_battle_magic_attack_rates pending;
    float *values[4] = {&pending.player_spirit_limit, &pending.player_bonus_limit,
        &pending.other_spirit_limit, &pending.riding_bonus_limit};
    char text[64];
    size_t i;

    if (config == NULL || out == NULL || relation == NULL) return 0;
    pending.player_spirit_base = cg_primary_config_integer(config, "magicbasedesired", 123);
    pending.player_spirit_step = cg_primary_config_integer(config, "magicdesiredperlv", 20);
    pending.other_spirit_base = cg_primary_config_integer(config, "magicbasedesiredpet", 123);
    pending.other_spirit_step = cg_primary_config_integer(config, "magicdesiredperlvpet", 20);
    pending.bonus_base = cg_primary_config_integer(config, "magicbaseadm", 10);
    pending.bonus_step = cg_primary_config_integer(config, "magicadmperlv", 30);
    for (i = 0; i < 4; ++i) {
        cg_primary_config_string(config, names[i], text, sizeof(text), fallbacks[i]);
        *values[i] = (float)strtod(text, NULL);
    }
    relation->element_rate = cg_primary_config_integer(config, "attackattrrate", 30);
    relation->element_limit = cg_primary_config_integer(config, "attackmaxsumattr", 0);
    *out = pending;
    return 1;
}

int cg_primary_config_daily(const cg_primary_config *config, cg_character_login_daily_context *out)
{
    cg_character_login_daily_context pending;
    int32_t value;

    if (config == NULL || out == NULL) return 0;
    value = cg_primary_config_integer(config, "fevermax", 6);
    pending.maximum_fever_hours = value < 1 ? 1 : value;
    value = cg_primary_config_integer(config, "feveroneday", 1);
    pending.daily_fever_hours = value < 1 ? 1 : value;
    value = cg_primary_config_integer(config, "fameoneday", 800);
    pending.daily_fame_value = value < 0 ? 800 : value;
    value = cg_primary_config_integer(config, "famemaxday", 6);
    pending.maximum_fame_days = value < 0 ? 6 : value;
    *out = pending;
    return 1;
}

int cg_primary_config_fame(const cg_primary_config *config, cg_battle_fame_context *out)
{
    cg_battle_fame_context pending = {0};
    int32_t value;

    if (config == NULL || out == NULL) return 0;
    value = cg_primary_config_integer(config, "maxfame", 200999);
    pending.maximum = value < 0 ? 200999 : value;
    value = cg_primary_config_integer(config, "minfame", -2000);
    pending.minimum = value < -9999999 ? -2000 : value;
    if (pending.minimum > pending.maximum) return 0;
    *out = pending;
    return 1;
}

int cg_primary_config_pet_loyalty(const cg_primary_config *config, cg_character_pet_loyalty_context *out)
{
    cg_character_pet_loyalty_context pending = {0};
    char text[64];
    int32_t value;

    if (config == NULL || out == NULL ||
        !cg_primary_config_string(config, "trainjobrate", text, sizeof(text), "1")) return 0;
    pending.job_rate = (float)strtod(text, NULL);
    pending.skill_rate = cg_primary_config_integer(config, "trainrate", 10);
    value = cg_primary_config_integer(config, "defaultloyalty", 60);
    pending.default_limit = value > 100 ? 100 : value;
    value = cg_primary_config_integer(config, "usepettrainmax", 0);
    pending.override_level = value < 0 ? 0 : value;
    value = cg_primary_config_integer(config, "maxloyalty", 100);
    pending.override_value = value < 0 ? 100 : value > 100 ? 100 : value;
    *out = pending;
    return 1;
}

void cg_primary_config_free(cg_primary_config *config)
{
    if (config == NULL) return;
    free(config->bytes);
    free(config);
}

static int lottery_values(const cg_primary_config *config, const char *name,
                            const char *fallback, int32_t *out, size_t count)
{
    char text[4096];
    char *cursor = text;
    size_t commas = 0;

    cg_primary_config_string(config, name, text, sizeof(text), fallback);
    for (const char *p = text; *p != '\0'; ++p) {
        if (*p == ',') ++commas;
    }
    for (size_t i = 0; i < count; ++i) {
        char *end;
        long long number;

        if (i != 0 && i > commas) {
            out[i] = out[i - 1];
            continue;
        }
        while (*cursor == ',') ++cursor;
        if (*cursor == '\0') return 0;
        end = strchr(cursor, ',');
        if (end != NULL) *end = '\0';
        number = strtoll(cursor, NULL, 10);
        if (number > INT32_MAX) number = INT32_MAX;
        if (number < INT32_MIN) number = INT32_MIN;
        out[i] = (int32_t)number;
        cursor = end == NULL ? cursor + strlen(cursor) : end + 1;
    }
    return 1;
}

int cg_primary_config_party_experience_rates(const cg_primary_config *config, int32_t out[5])
{
    int32_t pending[5];

    if (config == NULL || out == NULL ||
        !lottery_values(config, "partyexprate", "100,125,141,188,235", pending, 5)) return 0;
    memcpy(out, pending, sizeof(pending));
    return 1;
}

int cg_primary_config_lottery(const cg_primary_config *config, cg_character_lottery_weights *out)
{
    cg_character_lottery_weights pending;

    if (config == NULL || out == NULL ||
        !lottery_values(config, "lotterygoldrate", "20000,2600,1200,600,16,2", pending.gold, 6) ||
        !lottery_values(config, "lotterypetrate", "4800,2400,64,8", pending.pet, 4) ||
        !lottery_values(config, "lotteryitemrate", "20000,2600,640,64,16,2", pending.item, 6)) return 0;
    *out = pending;
    return 1;
}

int cg_primary_config_suit_limits(const cg_primary_config *config, cg_character_suit_limits *out)
{
    static const char *const details[10] = {
        "equipmax_critical", "equipmax_counter", "equipmax_hitrate", "equipmax_avoid",
        "equipmax_poison", "equipmax_sleep", "equipmax_stone", "equipmax_drunk",
        "equipmax_confusion", "equipmax_amnesia"
    };
    static const char *const extra[5] = {
        "equipmax_stamina", "equipmax_dex", "equipmax_intelligence", "equipmax_adm", "equipmax_rss"
    };
    cg_character_suit_limits pending;

    if (config == NULL || out == NULL) return 0;
    pending.luck = cg_primary_config_integer(config, "equipmax_luck", 5);
    pending.work_840[0] = cg_primary_config_integer(config, "equipmax_charm", 100);
    pending.work_840[1] = cg_primary_config_integer(config, "equipmax_charisma", 100);
    for (size_t i = 0; i < 10; ++i) {
        pending.details[i] = cg_primary_config_integer(config, details[i], 100);
    }
    for (size_t i = 0; i < 5; ++i) {
        pending.work_850[i] = cg_primary_config_integer(config, extra[i], i < 3 ? 100 : 500);
    }
    *out = pending;
    return 1;
}

int cg_primary_config_stats(const cg_primary_config *config, cg_character_stat_tables *out)
{
    static const char *const names[15] = {
        "charvitrate",
        "charstrrate",
        "charagirate",
        "chardefrate",
        "charmagrate",
        "petvitrate",
        "petstrrate",
        "petagirate",
        "petdefrate",
        "petmagrate",
        "enemyvitrate",
        "enemystrrate",
        "enemyagirate",
        "enemydefrate",
        "enemymagrate"
    };
    static const char *const defaults[15] = {
        "8,1,0.1,0.1,0.1,-0.3,0.8",
        "2,2,2,0.2,0.2,-0.1,-0.1",
        "3,2,0.2,0.2,2,-0.1,0.2",
        "3,2,0.2,2,0.2,0.2,-0.1",
        "1,10,0.1,0.1,0.1,0.8,-0.3",
        "8,1,0.2,0.2,0.1,-0.3,0.8",
        "2,2,2.7,0.3,0.2,-0.1,-0.1",
        "3,2,0.3,0.3,2,-0.1,0.2",
        "3,2,0.3,3,0.2,0.2,-0.1",
        "1,10,0.2,0.2,0.1,0.8,-0.3",
        "8,1,0.1,0.1,0.1,-0.3,0.8",
        "2,2,2,0.2,0.2,-0.1,-0.1",
        "3,2,0.2,0.2,2,-0.1,0.2",
        "3,2,0.2,2,0.2,0.2,-0.1",
        "1,10,0.1,0.1,0.1,0.8,-0.3"
    };
    cg_character_stat_tables pending;
    cg_character_stat_coefficients *groups[3] = {&pending.player, &pending.pet, &pending.enemy};

    if (config == NULL || out == NULL) return 0;
    for (size_t row = 0; row < 15; ++row) {
        char text[4096];
        char *cursor = text;
        size_t commas = 0;
        float *values = groups[row / 5]->values[row % 5];

        cg_primary_config_string(config, names[row], text, sizeof(text), defaults[row]);
        for (const char *p = text; *p != '\0'; ++p) {
            if (*p == ',') ++commas;
        }
        for (size_t i = 0; i < 7; ++i) {
            char *end;

            if (i != 0 && i > commas) {
                values[i] = values[i - 1];
                continue;
            }
            while (*cursor == ',') ++cursor;
            if (*cursor == '\0') return 0;
            end = strchr(cursor, ',');
            if (end != NULL) *end = '\0';
            values[i] = (float)strtod(cursor, NULL);
            cursor = end == NULL ? cursor + strlen(cursor) : end + 1;
        }
    }
    *out = pending;
    return 1;
}

cg_map_result cg_primary_config_load(const char *path, cg_primary_config **out)
{
    FILE *file;
    long length;
    cg_primary_config *config;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    *out = NULL;
    config = calloc(1, sizeof(*config));
    if (config == NULL) return CG_MAP_NO_MEMORY;
    file = fopen(path, "rb");
    if (file == NULL) {
        *out = config;
        return CG_MAP_OK;
    }
    if (fseek(file, 0, SEEK_END) != 0 || (length = ftell(file)) < 0 ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        cg_primary_config_free(config);
        return CG_MAP_IO_ERROR;
    }
    config->bytes = malloc(length == 0 ? 1 : (size_t)length);
    if (config->bytes == NULL) {
        fclose(file);
        cg_primary_config_free(config);
        return CG_MAP_NO_MEMORY;
    }
    config->length = fread(config->bytes, 1, (size_t)length, file);
    if (ferror(file)) {
        fclose(file);
        cg_primary_config_free(config);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    for (size_t i = 0; i < PRIMARY_PATH_COUNT; ++i) {
        cg_primary_config_string(config, data_paths[i].name, config->paths[i],
                                    sizeof(config->paths[i]), data_paths[i].fallback);
    }
    *out = config;
    return CG_MAP_OK;
}

int cg_primary_config_apply_data(const cg_primary_config *config,
                                    cg_game_data_paths *paths, cg_game_data_limits *limits)
{
    int32_t value;

    if (config == NULL || paths == NULL || limits == NULL) return 0;
    for (size_t i = 0; i < PRIMARY_PATH_COUNT; ++i) {
        const char *path = config->paths[i];

        memcpy((unsigned char *)paths + data_paths[i].offset, &path, sizeof(path));
    }
    paths->npc_event_directory = "data/npc";
    paths->head_gear = "data/headgear.yml";
    value = cg_primary_config_integer(config, "useexplist", 0);
    limits->use_experience = value < 0 ? 0 : value;
    value = cg_primary_config_integer(config, "useenemyexplist", 0);
    limits->use_enemy_experience = value < 0 ? 0 : value;
    value = cg_primary_config_integer(config, "usepartyexplist", 0);
    limits->use_party_experience = value < 0 ? 0 : value;
    value = cg_primary_config_integer(config, "useheadcoverlist", 0);
    limits->use_head_covers = value < 0 ? 0 : value;
    value = cg_primary_config_integer(config, "maxskilllevel", 10);
    if (value < 0) value = 10;
    if (value > 30) value = 30;
    limits->skill_levels = (size_t)value;
    value = cg_primary_config_integer(config, "maxrebirthlevel", 6);
    if (value < 0) value = 6;
    if (value > 30) value = 30;
    limits->rebirth_levels = (size_t)value;
    limits->battle_rebirth_levels = (size_t)value;
    return 1;
}
