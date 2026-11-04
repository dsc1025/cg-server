#ifndef CG_CHARACTER_LIST_H
#define CG_CHARACTER_LIST_H

#include <stddef.h>

typedef struct {
    const char *name;
    int data_place;
    int face_image;
    int level;
    int vital;
    int strength;
    int toughness;
    int quickness;
    int magic;
    int earth;
    int water;
    int fire;
    int wind;
    int login_count;
    int registration;
    const char *job_name;
    int renewal;
    int base_image;
    int guild_title;
} cg_character_list_entry;

int cg_character_list_format(const cg_character_list_entry *entry,
                                char *output, size_t capacity);
int cg_character_list_build(const cg_character_list_entry *entries, size_t count,
                            char *output, size_t capacity);
int cg_character_list_from_columns(const char *const *columns, size_t count,
                                    const char *job_name, int guild_available,
                                    cg_character_list_entry *entry);

#endif
