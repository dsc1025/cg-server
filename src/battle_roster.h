#ifndef CG_BATTLE_ROSTER_H
#define CG_BATTLE_ROSTER_H

#include "battle_effects.h"
#include "character_pool.h"

typedef struct cg_battle_entry {
    int character;
    /* Native entry integer slots 0x08..0x134; character pointers use runtime numbers. */
    int32_t fields[76];
} cg_battle_entry;

typedef struct {
    cg_battle_entry entries[2][11];
} cg_battle_roster;

typedef struct {
    int kind;
    int rider;
    int mount;
    int mounted;
    int owner;
    int state;
    uint32_t flags;
    int32_t hp;
    int32_t level;
    int type_state;
    int row;
    int32_t luck;
} cg_battle_character_view;

typedef struct {
    cg_character_pool *characters;
    int (*other)(void *context, int number, cg_battle_character_view *out);
    void *context;
} cg_battle_character_access;

int cg_battle_character_read(const cg_battle_character_access *access, int number,
                                cg_battle_character_view *out);
void cg_battle_entry_reset(cg_battle_entry *entry);
/* c34e0 slot-removal phase; releases the three temporary drops and clears
   10c..124, preserving reverse count at 128. Returns 1 processed, -1 invalid. */
int cg_battle_entry_leave(cg_battle_entry *entry, cg_item_pool *items);
void cg_battle_roster_initialize(cg_battle_roster *roster);
void cg_battle_entry_effects(const cg_battle_entry *entry, cg_battle_effects *out);
void cg_battle_entry_set_effects(cg_battle_entry *entry, const cg_battle_effects *effects);
int cg_battle_entry_modifier(cg_battle_entry *entry, int action, int32_t amount, int32_t turns,
                                int self, uint32_t *actor_flags);
/* Slot is 0..9 or the special entry code 50/51, independently of current position. */
int cg_battle_roster_slot(const cg_battle_roster *roster, int character,
                            const cg_battle_character_access *access);
int cg_battle_roster_position(const cg_battle_roster *roster, int character,
                                const cg_battle_character_access *access);
int cg_battle_roster_character(const cg_battle_roster *roster, int position,
                                const cg_battle_character_access *access);
int cg_battle_roster_alive(const cg_battle_roster *roster, int position,
                            const cg_battle_character_access *access);
int cg_battle_roster_count(const cg_battle_roster *roster, int side,
                            const cg_battle_character_access *access);
void cg_battle_roster_clear_action_counts(cg_battle_roster *roster, int side, int character,
                                            const cg_battle_character_access *access);
/* df7c0 effect transfer after riding separation and roster restoration. */
int cg_battle_roster_separate_riding(cg_battle_roster *roster, int rider, int pet,
                                       uint32_t *rider_flags, uint32_t pet_flags,
                                       const cg_battle_character_access *access);
/* 2dc350 successful mount effect phase. front/rear are the native raw row
   slots and may alias rider/pet; their parameter writes retain native order. */
int cg_battle_roster_mount_effects(cg_battle_entry *rider, cg_battle_entry *pet,
                                      cg_battle_entry *front, cg_battle_entry *rear,
                                      uint32_t rider_flags, uint32_t *pet_flags);
/* Native 0x1400cb240 placement stage, after entry checks and before actor initialization. */
int cg_battle_roster_insert(cg_battle_roster *roster, int side, int side_kind, int character,
                            int preferred_slot, const cg_battle_character_access *access, int *slot);
/* Action 81: physical slots and display positions are collected separately on side 1. */
int cg_battle_roster_summon_slots(const cg_battle_roster *roster, const cg_battle_character_access *access,
                                    int slots[10], int positions[10]);
int cg_battle_roster_combination_mark(cg_battle_roster *roster, int position, int severity, int *side);

#endif
