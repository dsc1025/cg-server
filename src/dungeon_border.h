#ifndef CG_DUNGEON_BORDER_H
#define CG_DUNGEON_BORDER_H

#include "map_file.h"
#include "dungeon_mt_random.h"

typedef struct cg_dungeon_border cg_dungeon_border;
typedef int (*cg_dungeon_border_random)(void *context, int minimum, int maximum);

int cg_dungeon_border_mt_random(void *context, int minimum, int maximum);

typedef struct {
    const cg_dungeon_border *border;
    cg_dungeon_border_random random;
    void *random_context;
} cg_dungeon_border_rule_context;

cg_map_result cg_dungeon_border_load(const char *path, cg_dungeon_border **out);
void cg_dungeon_border_free(cg_dungeon_border *border);
int cg_dungeon_border_classes(const cg_dungeon_border *border, uint16_t tile,
                               int classes[4]);
int cg_dungeon_border_corners(const cg_dungeon_border *border, const int neighborhood[9],
                               int corners[4]);
int cg_dungeon_border_pattern(const cg_dungeon_border *border, const int neighborhood[9],
                               int *first, int *second, size_t *pattern);
int cg_dungeon_border_candidates(const cg_dungeon_border *border, int first, int second,
                                  size_t pattern, const int **values, size_t *count);
int cg_dungeon_border_choose(const cg_dungeon_border *border, int first, int second,
                              size_t pattern, int original, cg_dungeon_border_random random,
                              void *context, int *result);
int cg_dungeon_border_override(const cg_dungeon_border *border, int first, int second,
                                int values[4]);
int cg_dungeon_border_special(const cg_dungeon_border *border, const int neighborhood[9],
                               unsigned int *mask);
int cg_dungeon_border_apply_special(const cg_dungeon_border *border, int neighborhood[9],
                                    cg_dungeon_border_random random, void *context, int *result);
int cg_dungeon_border_try_transform(const cg_dungeon_border *border, int neighborhood[9],
                                     cg_dungeon_border_random random, void *context, int *result);
int cg_dungeon_border_rule(void *context, int neighborhood[9], int *result);

#endif
