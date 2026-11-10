#include "tech_data.h"
#include "resource_text.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct {
    const char *name;
    int type;
} handlers[] = {
    {"TECH_None", 0},
    {"TECH_NormalAttack", 4},
    {"TECH_NormalGuard", 1},
    {"TECH_ContinuationAttack", 16},
    {"TECH_CrossCounter", 42},
    {"TECH_Parameter", 17},
    {"TECH_Taunt", 4001},
    {"TECH_SpiracleShot", 18},
    {"TECH_Metamorphosis", 0},
    {"TECH_Heal_Magic", 45},
    {"TECH_Attack_Magic", 46},
    {"TECH_Reflection_Physics", 51},
    {"TECH_Absorb_Physics", 52},
    {"TECH_Ineffective_Physics", 53},
    {"TECH_Reflection_Magic", 55},
    {"TECH_Absorb_Magic", 54},
    {"TECH_Ineffective_Magic", 56},
    {"TECH_BodyGuard", 40},
    {"TECH_Dorain", 47},
    {"TECH_LpRecovery", 57},
    {"TECH_StatusChange", 48},
    {"TECH_MergeItem", 0},
    {"TECH_JudgeItem", 0},
    {"TECH_MarkItem", 0},
    {"TECH_RepairItem", 0},
    {"TECH_StatusRecover", 49},
    {"TECH_NormalAttack", 4},
    {"TECH_NormalGuard", 1},
    {"TECH_Revive", 50},
    {"TECH_Treat_Type", 58},
    {"TECH_Reverse_Type", 59},
    {"TECH_SpecialGuard", 43},
    {"TECH_MagicGuard", 44},
    {"TECH_Mikawashi", 41},
    {"TECH_Consentration", 60},
    {"TECH_Forcecut", 23},
    {"TECH_GuardBreak", 22},
    {"TECH_GuardBreakEx", 4003},
    {"TECH_Steal", 64},
    {"TECH_Allowance", 0},
    {"TECH_MedicalTreatment", 0},
    {"TECH_Death", 73},
    {"TECH_StatusAttack", 74},
    {"TECH_EquipBreakAttack", 75},
    {"TECH_GoldAttack", 76},
    {"TECH_EnergyDrain", 77},
    {"TECH_Bomb", 78},
    {"TECH_Sacrifice", 79},
    {"TECH_BloodAttack", 80},
    {"TECH_Summon", 81},
    {"TECH_Position", 2},
    {"TECH_Lumb", 0},
    {"TECH_Hunting", 0},
    {"TECH_Mining", 0},
    {"TECH_Cutting", 0},
    {"TECH_RandomShot", 24},
    {"TECH_Assassin", 26},
    {"TECH_PanicAttack", 25},
    {"TECH_EarthQuake", 82},
    {"TECH_Dance", 66},
    {"TECH_DefUp", 67},
    {"TECH_DefDown", 68},
    {"TECH_AtkUp", 69},
    {"TECH_AtkDown", 70},
    {"TECH_AglUp", 71},
    {"TECH_AglDown", 72},
    {"TECH_BlastWave", 4000},
    {"TECH_StatusResistance", 8001},
    {"TECH_DeadRun", 8002},
    {"TECH_AppendJewel", 0},
    {"TECH_Ranbu", 27},
    {"TECH_AttackAll", 28},
    {"TECH_DetectEnemy", 29},
    {"TECH_UrgentAllowance", 30},
    {"TECH_UrgentMedic", 31},
    {"TECH_IndirectStatusAttack", 32},
    {"TECH_AxeBomber", 33},
    {"TECH_UltimateAttack", 34},
    {"TECH_PickPocket", 35},
    {"TECH_RcvUp", 36},
    {"TECH_RcvDown", 83},
    {"TECH_Parrying", 37},
    {"TECH_Provocation", 39},
    {"TECH_DelayAttack", 2500},
    {"TECH_Wattack", 2501},
    {"TECH_FullBodyGuard", 2502},
    {"TECH_FirstAttack", 2503},
    {"TECH_Copy", 2505},
    {"TECH_Madmax", 2506},
    {"TECH_MadmaxEx", 4002},
    {"TECH_Acid", 2600},
    {"TECH_MonWind", 2601},
    {"TECH_Barrier", 2601},
    {"TECH_Rider", 2507},
    {"TECH_RiderPet", 2507},
    {"TECH_RiderBreak", 2508},
    {"TECH_MagicMissile", 2509}
};

static void initialize_record(cg_tech_record *record)
{
    size_t i;

    memset(record, 0, sizeof(*record));
    for (i = 0; i < 12; ++i) record->fields[i] = -1;
    for (i = 0; i < 10; ++i) record->parameters[i] = -1;
    record->skill_index = -1;
    record->handler_index = -1;
}

static void copy_text(unsigned char text[256], const char *field)
{
    size_t length = strlen(field);
    size_t position = 0;

    while (position < length && position < 255) {
        size_t width = (unsigned char)field[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > 255 - position) break;
        position += width;
    }
    memcpy(text, field, position);
    text[position] = '\0';
}

static void prepare_record(cg_tech_record *record, const cg_skill_table *skills)
{
    size_t i;

    record->skill_index = cg_skill_find_index(skills, record->fields[2]);
    for (i = 0; i < sizeof(handlers) / sizeof(handlers[0]); ++i) {
        if (strcmp(handlers[i].name, (const char *)record->text[1]) == 0) {
            record->handler_index = (int)i;
            record->handler_type = handlers[i].type;
            break;
        }
    }
    if (record->fields[0] >= 8900 && record->fields[0] <= 8903) {
        const char *field = (const char *)record->text[2];
        const char *second = strchr(field, '|');
        int value = atoi(field);

        record->parameters[0] = value < 0 ? 0 : value;
        record->parameters[1] = 1;
        record->parameters[2] = 1;
        if (second != NULL) {
            value = atoi(second + 1);
            record->parameters[1] = value < 0 ? 0 : value;
            record->parameters[2] = record->parameters[1];
        }
    }
}

cg_map_result cg_tech_load(const char *path, const cg_skill_table *skills,
                           cg_tech_table **out)
{
    char line[256];
    cg_tech_record pending;
    cg_tech_table *table;
    char converted[sizeof(line)];
    size_t capacity = 0;
    size_t line_number = 0;
    cg_map_result result;
    iconv_t converter;
    FILE *file;

    if (path == NULL || skills == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    initialize_record(&pending);
    result = cg_resource_text_open(file, &converter);
    if (result != CG_MAP_OK) goto failed;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        size_t i;

        ++line_number;
        if (line[0] == '#' || line[0] == '\n') continue;
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            fprintf(stderr, "%s:%zu: tech row cannot be converted to CP950\n", path, line_number);
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        field = converter == (iconv_t)-1 ? line : converted;
        field[strcspn(field, "\r\n")] = '\0';
        for (i = 0; i < 15 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (i < 3) copy_text(pending.text[i], field);
            else if (*field != '\0') pending.fields[i - 3] = atoi(field);
            field = next;
        }
        if (i != 15) continue;
        if (table->count == capacity) {
            cg_tech_record *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        prepare_record(&pending, skills);
        table->entries[table->count++] = pending;
        initialize_record(&pending);
    }
    if (ferror(file)) {
        result = CG_MAP_IO_ERROR;
        goto failed;
    }
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    result = CG_MAP_NO_MEMORY;
failed:
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    cg_tech_free(table);
    return result;
}

int cg_tech_find_index(const cg_tech_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) return -1;
    for (i = table->count; i != 0; --i) {
        if (i - 1 <= INT_MAX && table->entries[i - 1].fields[0] == id) return (int)(i - 1);
    }
    return -1;
}

void cg_tech_free(cg_tech_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

