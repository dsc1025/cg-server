#ifndef CG_ENCOUNTER_FILE_H
#define CG_ENCOUNTER_FILE_H

#include "map_registry.h"

#include <pthread.h>

typedef struct {
    int fields[36];
} cg_encounter_record;

typedef struct cg_encounter_file {
    cg_encounter_record *entries;
    size_t count;
    unsigned char *active;
    size_t base_count;
    int fixed_capacity;
    pthread_mutex_t *mutex;
} cg_encounter_file;

typedef int (*cg_encounter_dungeon_lookup)(void *context, int first, int second);

cg_map_result cg_encounter_file_load(const char *path, cg_encounter_file **out);
cg_map_result cg_encounter_file_load_with_dungeons(const char *path, cg_encounter_file **out,
                                                   cg_encounter_dungeon_lookup lookup,
                                                   void *context);
cg_map_result cg_encounter_file_save_dungeons(const char *path,
                                               const cg_encounter_file *encounters);
/* Stop all users before freeing. Lock map registry before encounters when both are needed. */
void cg_encounter_file_free(cg_encounter_file *encounters);
int cg_encounter_file_lock(const cg_encounter_file *encounters);
void cg_encounter_file_unlock(const cg_encounter_file *encounters);
/* Reserve before sharing record pointers; subsequent clones reuse inactive slots. */
cg_map_result cg_encounter_file_reserve(cg_encounter_file *encounters, size_t capacity);
cg_map_result cg_encounter_file_reserve_paths(cg_encounter_file *encounters, const char *base_path,
                                                const char *stored_path, size_t reserve);
cg_map_result cg_encounter_file_bind_map(const cg_encounter_file *encounters,
                                         unsigned int group, cg_map_file *map);
int cg_encounter_file_find_id(const cg_encounter_file *encounters, int id, size_t *index);
int cg_encounter_file_clone_dungeon(cg_encounter_file *encounters, size_t source,
                                     int id, int sequence, int floor, int value1, int value2,
                                     int width, int height, size_t *index);
int cg_encounter_file_set_dungeon_floor(cg_encounter_file *encounters, size_t index,
                                        int floor, int width, int height);
int cg_encounter_file_release_dungeon(cg_encounter_file *encounters, size_t index);
cg_map_result cg_encounter_file_release_sequence(cg_encounter_file *encounters,
                                                  int id, int sequence, size_t *released);
/* Borrowed record: hold map then encounter locks across lookup/use if entries may change. */
const cg_encounter_record *cg_encounter_file_find_at(const cg_encounter_file *encounters,
                                                     const cg_map_registry *registry,
                                                     unsigned int group, int floor,
                                                     int x, int y);

#endif
