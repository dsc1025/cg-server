#ifndef CG_BATTLE_GUILD_H
#define CG_BATTLE_GUILD_H

#include "battle_runtime.h"
#include "enemy_data.h"

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    cg_guild_registry *guilds;
    const cg_guild_monster_table *definitions;
} cg_battle_guild_context;

/* Native e7000. Called for raw player slots 0..4 after common actor entry.
   Later rounds retain untouched values. Returns 1 prepared, -1 invalid. */
int cg_battle_guild_enter(int number, int side, int slot, const cg_battle_guild_context *context);
/* c34e0 player exit: clears the guild association and resets all four values.
   Raw slots 5..9 use the matching player record 0..4. Returns 1, -1 invalid. */
int cg_battle_guild_leave(cg_battle_runtime *battle, int side, int slot);

int cg_battle_guild_item_charge(cg_battle_runtime *battle, int position,
                                  int (*random)(void *context, int low, int high), void *random_context);

typedef struct {
    int slot;
    /* 0..2 match display_slot - 1; 3 selects the native default guardian. */
    int room;
    cg_guild_guardian *guardian;
} cg_battle_guild_selection;

/* Turn-driver selection before guardian creation; 1 selected, 0 absent, -1 invalid. */
int cg_battle_guild_select(int side, const cg_battle_guild_context *context,
                              uint32_t (*random)(void *context), void *random_context,
                              cg_battle_guild_selection *result);
int cg_battle_guild_place(int side, int number, const cg_battle_guild_selection *selection,
                             const cg_battle_guild_context *context);
int cg_battle_guild_consume(int side, const cg_battle_guild_selection *selection,
                               const cg_battle_guild_context *context);

typedef struct {
    const cg_guild_monster_table *definitions;
    const cg_guild_monster_rank_table *ranks;
    const cg_enemy_table *enemies;
    uint32_t (*random)(void *context);
    void *random_context;
} cg_battle_guild_source_context;

typedef struct {
    int enemy_index;
    int default_index;
    int32_t minimum_level;
    int32_t maximum_level;
    const cg_guild_monster_rank *rank;
} cg_battle_guild_source;

/* f1090 before allocation; the default level draw follows character initialization. */
int cg_battle_guild_resolve_source(const cg_guild_guardian *guardian,
                                     const cg_battle_guild_source_context *context, cg_battle_guild_source *result);

#endif
