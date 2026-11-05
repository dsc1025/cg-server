#ifndef CG_NPC_PILOT_H
#define CG_NPC_PILOT_H

#include <stdint.h>

typedef struct {
    int32_t reward_message;
    int32_t request_message;
    int32_t complete_message;
    int32_t exchange_item;
    int32_t reward_item;
} cg_npc_pilot_config;

typedef enum {
    CG_NPC_PILOT_REQUEST,
    CG_NPC_PILOT_COMPLETE,
    CG_NPC_PILOT_NO_SPACE,
    CG_NPC_PILOT_EXCHANGE
} cg_npc_pilot_action;

typedef struct {
    cg_npc_pilot_action action;
    int count;
    int members[5];
    int exchange_slots[5];
} cg_npc_pilot_party_plan;

int cg_npc_pilot_parse(const char *argument, cg_npc_pilot_config *out);

#endif
