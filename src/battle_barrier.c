#include "battle_barrier.h"

#include <stdio.h>
#include <string.h>

int cg_battle_barrier_check(void *context, int attacker, int defender)
{
    cg_battle_barrier_context *access = context;
    cg_battle_character_view source;
    cg_battle_character_view target;
    cg_battle_actor_state actor;
    cg_battle_barrier *barrier;
    const cg_tech_record *tech;
    const char *marker;
    int index;
    int mode;
    int skill;

    if (access == NULL || access->sides == NULL || access->characters == NULL ||
        access->actors == NULL || access->techs == NULL ||
        (access->techs->count != 0 && access->techs->entries == NULL)) return -1;
    if (cg_battle_character_read(access->characters, attacker, &source) != 1 || source.kind == 2 ||
        cg_battle_character_read(access->characters, defender, &target) != 1 ||
        cg_battle_actor_read(access->actors, defender, &actor) != 1 ||
        actor.side < 0 || actor.side > 1) return 0;
    barrier = access->sides + actor.side;
    if (barrier->tech == 0) return 0;
    if (barrier->duration < 1) {
        barrier->tech = 0;
        return 0;
    }
    index = cg_tech_find_index(access->techs, barrier->tech);
    if (index < 0) return 0;
    tech = access->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
    marker = strstr((const char *)tech->text[2], "AR:");
    if (marker == NULL) return 0;
    if (sscanf(marker + 3, "%d", &mode) != 1) return -1;
    switch (mode) {
    case 0:
        if (cg_battle_actor_read(access->actors, attacker, &actor) != 1) return 0;
        index = cg_tech_find_index(access->techs, actor.tech[0]);
        skill = index < 0 ? -1 : access->techs->entries[index].fields[2];
        return skill == 4 || (skill >= 23 && skill <= 30) || skill == 95 || skill == 1011;
    case 1:
        return source.kind != 1 || source.type_state == 0;
    case 2:
        return source.kind != 3 || source.rider < 0;
    case 3:
        return source.kind != 70;
    default:
        return 0;
    }
}
