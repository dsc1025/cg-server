#include "title_config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *condition_names[] = {
    "ITEM",
    "EQUIPITEM",
    "EQUIPEVENT",
    "FAME",
    "FIXFAME",
    "SKILL",
    "VITAL",
    "STR",
    "TGH",
    "QUICK",
    "MAGIC",
    "STAMINA",
    "DEX",
    "INTELLIGENCE",
    "JOB",
    "LUCK",
    "CRITICAL",
    "COUNTER",
    "HITRATE",
    "AVOID",
    "DEADCOUNT",
    "DAMEGECOUNT",
    "KILLPETCOUNT",
    "GOLD",
    "LOGINCOUNT",
    "TALKCOUNT",
    "GETPETCOUNT",
    "SENDMAILCOUNT",
    "MERGEITEMCOUNT",
    "WALKCOUNT",
    "DEADPETCOUNT",
    "RESURRECTPETCOUNT",
    "HEALPETCOUNT",
    "CAPTURECOUNT",
    "DUELPOINT",
    "MAXHP",
    "MAXFORCEPOINT",
    "ATTACK",
    "DEFENCE",
    "AGILITY",
    "MAGICPOWER",
    "RECOVERY",
    "MAXHP",
    "MAXHP",
    "BASEBASEIMAGENUMBER",
    "FIXCRITICAL",
    "FIXCOUNTER",
    "FIXHITRATE",
    "FIXAVOID",
    "ENDFLG",
    "LUA"
};

static int read_rule(FILE *file, char text[1024])
{
    char line[1024];
    int block = 0;
    size_t used = 0;

    text[0] = '\0';
    while (fgets(line, sizeof(line), file) != NULL) {
        size_t input = 0;
        size_t output = 0;
        size_t length;

        if (line[0] == '#' || line[0] == '\n') continue;
        while (line[input] != '\0') {
            unsigned char c = (unsigned char)line[input++];

            if (c == '\\') {
                if (line[input] == '\0') break;
                c = (unsigned char)line[input++];
                line[output++] = c == '\t' ? ' ' : (char)c;
            }
            else if (c != ' ' && c != '\t') line[output++] = (char)c;
        }
        line[output] = '\0';
        if (line[0] == '{') {
            if (block) return -1;
            block = 1;
            continue;
        }
        if (line[0] == '}') return block ? 1 : -1;
        line[strcspn(line, "\r\n")] = '\0';
        if (block && used != 0 && text[used - 1] != ',') {
            if (used == 1023) return -1;
            text[used++] = ',';
        }
        length = strlen(line);
        if (length > 1023 - used) return -1;
        memcpy(text + used, line, length + 1);
        used += length;
        if (!block) return 1;
    }
    return 0;
}

static void copy_field(char *destination, size_t capacity, const char *text, int delimited)
{
    size_t length = strlen(text);
    size_t position = 0;

    if (length < capacity && !delimited) {
        memcpy(destination, text, length + 1);
        return;
    }
    while (position < length && position < capacity - 1) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > capacity - 1 - position) break;
        position += width;
    }
    memcpy(destination, text, position);
    destination[position] = '\0';
}

static int parse_rule(char *text, cg_title_rule *rule)
{
    char *input = text;
    size_t slot = 0;
    size_t i;

    for (i = 0; i < 20; ++i) {
        size_t j;

        rule->types[i] = -1;
        rule->operators[i] = -1;
        for (j = 0; j < 20; ++j) rule->arguments[i][j] = -1;
    }
    rule->title_id = -1;
    rule->event_flags[0] = 0;
    rule->event_flags[1] = 0;
    while (input != NULL) {
        char field[256];
        char value[64];
        char *next = strchr(input, ',');
        char *operator;
        char *arguments;
        size_t type;
        size_t count = 0;
        int operation;

        if (slot == 20) return 0;
        if (next != NULL) *next++ = '\0';
        copy_field(field, sizeof(field), input, next != NULL);
        for (i = 0; field[i] != '\0'; ++i) field[i] = (char)toupper((unsigned char)field[i]);
        if (strncmp(field, "TITLE", 5) == 0) {
            char *equals = strchr(field, '=');
            char *end;

            if (equals == NULL) return 0;
            end = strchr(equals + 1, '=');
            if (end != NULL) *end = '\0';
            copy_field(value, sizeof(value), equals + 1, end != NULL);
            rule->title_id = atoi(value);
            ++slot;
            input = next;
            continue;
        }
        for (type = 0; type < sizeof(condition_names) / sizeof(condition_names[0]); ++type) {
            if (strncmp(field, condition_names[type], strlen(condition_names[type])) == 0) break;
        }
        if (type == sizeof(condition_names) / sizeof(condition_names[0])) return 0;
        rule->types[slot] = (int)type;
        if (type == 2) rule->event_flags[0] = 1;
        if (type == 3 || type == 4) rule->event_flags[1] = 1;
        if (type == 50) {
            rule->event_flags[0] = 1;
            rule->event_flags[1] = 1;
        }
        operator = strpbrk(field, "<=>");
        if (operator == NULL) return 0;
        arguments = operator + 1;
        if (strpbrk(arguments, "<=>") != NULL) {
            if (operator[0] == '<' && operator[1] == '=') operation = 0;
            else if (operator[0] == '>' && operator[1] == '=') operation = 1;
            else if (operator[0] == '<' && operator[1] == '>') operation = 2;
            else return 0;
            ++arguments;
        }
        else {
            operation = *operator == '>' ? 3 : *operator == '<' ? 4 : 5;
        }
        rule->operators[slot] = operation;
        while (arguments != NULL) {
            char *separator = strchr(arguments, '|');

            if (count == 20) return 0;
            if (separator != NULL) *separator++ = '\0';
            copy_field(value, sizeof(value), arguments, separator != NULL);
            rule->arguments[slot][count++] = atoi(value);
            arguments = separator;
        }
        ++slot;
        input = next;
    }
    return rule->title_id != -1;
}

cg_map_result cg_title_rules_load(const char *path, cg_title_rules **out)
{
    char text[1024];
    cg_title_rules *rules;
    size_t capacity = 0;
    FILE *file;
    int status;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    rules = calloc(1, sizeof(*rules));
    if (rules == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while ((status = read_rule(file, text)) != 0) {
        cg_title_rule rule;

        if (status < 0 || !parse_rule(text, &rule)) continue;
        if (rules->count == capacity) {
            cg_title_rule *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(rules->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            rules->entries = entries;
            capacity = next_capacity;
        }
        rules->entries[rules->count++] = rule;
    }
    if (ferror(file)) {
        fclose(file);
        cg_title_rules_free(rules);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = rules;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_title_rules_free(rules);
    return CG_MAP_NO_MEMORY;
}

size_t cg_title_rules_missing_names(const cg_title_rules *rules, const cg_title_names *names)
{
    size_t missing = 0;
    size_t i;

    if (rules == NULL || names == NULL) return 0;
    for (i = 0; i < rules->count; ++i) {
        if (cg_title_names_find_index(names, rules->entries[i].title_id) < 0) ++missing;
    }
    return missing;
}

void cg_title_rules_free(cg_title_rules *rules)
{
    if (rules != NULL) {
        free(rules->entries);
        free(rules);
    }
}

