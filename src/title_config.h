#ifndef CG_TITLE_CONFIG_H
#define CG_TITLE_CONFIG_H

#include "title_name.h"

typedef struct {
    int types[20];
    int arguments[20][20];
    int operators[20];
    int title_id;
    int event_flags[2];
} cg_title_rule;

typedef struct {
    cg_title_rule *entries;
    size_t count;
} cg_title_rules;

cg_map_result cg_title_rules_load(const char *path, cg_title_rules **out);
size_t cg_title_rules_missing_names(const cg_title_rules *rules, const cg_title_names *names);
void cg_title_rules_free(cg_title_rules *rules);

#endif
