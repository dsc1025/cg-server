#ifndef CG_BATTLE_OUTPUT_H
#define CG_BATTLE_OUTPUT_H

#include <stddef.h>
#include <stdint.h>

typedef struct cg_battle_output {
    char *data;
    size_t capacity;
    size_t used;
    struct cg_battle_output *deferred;
} cg_battle_output;

/* Native battle text append: a full buffer drops the entire fragment. */
int cg_battle_output_append(cg_battle_output *output, const char *format, ...);
int cg_battle_output_append_text(cg_battle_output *output, const char *text);
int cg_battle_output_encode_name(const char *name, char escaped[65]);
typedef struct {
    int32_t slot;
    int32_t experience;
    int32_t level_up;
} cg_battle_reward_record;

int cg_battle_output_append_reward_fragment(cg_battle_output *output, const char *text);

/* 2f8b50 final payload: four records, comma separators, then item/skill text.
   Record zero is emitted even for negative experience; later negatives are empty. */
int cg_battle_output_reward(cg_battle_output *output, const cg_battle_reward_record records[4],
                                const char *items, const char *skills);
int cg_battle_output_command_request(cg_battle_output *output, int position, uint32_t flags,
                                        uint32_t player_skills, uint32_t pet_skills,
                                        int32_t work_7fc, int mount_slot);

typedef struct {
    cg_battle_output *source;
    cg_battle_output *transcript;
} cg_battle_output_flush_context;

enum { CG_BATTLE_OUTPUT_TRANSCRIPT_FULL = -3 };

/* 2844e0 accumulation plus the turn driver's successful-flush reset. */
int cg_battle_output_flush(void *context);
/* 2fab60 with the turn driver's first-slot gate; 0 absent, 1 processed, -1 invalid. */
int cg_battle_output_sup(cg_battle_output *output, int *positions, size_t capacity, int *count);

typedef struct {
    const char *name;
    int32_t image;
    int32_t work_8e4;
    int32_t level;
    int32_t hp;
    int32_t maximum_hp;
    int32_t fp;
    int32_t maximum_fp;
    uint32_t flags;
} cg_battle_riding_snapshot;

typedef struct {
    cg_battle_riding_snapshot character;
    int position;
    int32_t weapon_image;
    int32_t extra;
    int32_t head_effects[3];
    int32_t head_categories[2];
} cg_battle_scene_snapshot;

int cg_battle_output_scene_character(cg_battle_output *output, int head_mode,
                                         const cg_battle_scene_snapshot *snapshot);

/* 2d1400 header and character body; name is already escaped, work_8e4 is unused. */
int cg_battle_output_guardian(cg_battle_output *output, int position, int mode, int player_position,
                                 int32_t sound, int32_t background, const cg_battle_riding_snapshot *snapshot);

/* df7c0 after RID|0| and state changes. Pet name is already protocol-escaped. */
int cg_battle_output_riding_separation(cg_battle_output *output, int position, int companion_position,
                                         uint32_t flags, const cg_battle_riding_snapshot *rider,
                                         const cg_battle_riding_snapshot *pet);
/* c7c60 header encoding only, after target/weather/cost resolution. Returns
   1 emitted/skipped/dropped for capacity, -1 invalid. Format 4 emits nothing. */
int cg_battle_output_physical_header(cg_battle_output *output, int position, int format,
                                        int tech, int32_t cost, int32_t weather);

#endif
