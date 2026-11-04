#include "battle_talk.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    const cg_battle_talk_actor *actor;
    const cg_battle_talk_context *context;
    int invalid;
} condition_context;

static int condition(void *context, int type, size_t slot)
{
    condition_context *access = context;
    const cg_enemy_ai_self_state *self = &access->actor->self;
    int result;
    double threshold;

    (void)slot;
    if (type < 0 || type > 93) return -1;
    if (type >= 90 && type <= 92) {
        threshold = (double)self->maximum_fp * (type == 90 ? 0.25 : type == 91 ? 0.15 : 0.05);
        return (double)self->fp >= threshold ? 1 : -1;
    }
    result = cg_enemy_ai_test_condition(type == 93 ? 94 : type, self, access->context->state,
                                        access->context->random, access->context->random_context);
    if (result < 0) access->invalid = 1;
    return result > 0 ? 1 : -1;
}

int cg_battle_talk_event(int position, int event, const cg_battle_talk_actor *actor,
                        const cg_battle_talk_context *context)
{
    cg_enemy_talk_message messages[5];
    condition_context access;
    char fragment[1024];
    size_t count;
    size_t i;
    int index;
    int length;

    if (event < 1 || event > 25 || actor == NULL || context == NULL || context->battle == NULL || context->state == NULL ||
        context->talks == NULL || context->messages == NULL || context->random == NULL || context->output == NULL ||
        (context->talks->count != 0 && context->talks->entries == NULL)) return -1;
    if (context->battle->type == 2 || actor->kind != 2 || actor->talk_id < 0 ||
        context->talks->count == 0) return 0;
    if (event >= 5 && (actor->previous_rule == -1 ||
        (event < 25 && actor->previous_rule != (event - 5) / 2))) return 0;
    if (memchr(actor->name, '\0', sizeof(actor->name)) == NULL) return -1;
    index = cg_enemy_talk_find_index(context->talks, actor->talk_id);
    if (index < 0) return 0;
    access.actor = actor;
    access.context = context;
    access.invalid = 0;
    count = cg_enemy_talk_collect(context->talks->entries + index, event, condition, &access,
                                    context->messages, messages);
    if (access.invalid) return -1;
    for (i = 0; i < count; ++i) {
        length = snprintf(fragment, sizeof(fragment), "CHT|%X|%X|%X|%X|%s: %s|", (unsigned)position,
                            (unsigned)messages[i].style_21, (unsigned)messages[i].style_16,
                            event == 25 ? 0u : 0x30u, actor->name, messages[i].text);
        if (length < 0 || (size_t)length >= sizeof(fragment) ||
            cg_battle_output_append_text(context->output, fragment) < 0) return -1;
    }
    return count != 0;
}

int cg_battle_talk_death(int position, const cg_battle_talk_actor *actor,
                        const cg_battle_talk_context *context)
{
    return cg_battle_talk_event(position, 25, actor, context);
}

int cg_battle_talk_encounter(int position, const cg_battle_talk_actor *actor,
                                const cg_battle_talk_context *context,
                                int (*emit)(void *context, int position, const char *text, int color, int mode),
                                void *emit_context)
{
    cg_enemy_talk_message messages[5];
    condition_context access;
    size_t count;
    size_t i;
    int index;
    int mode;
    int status = 0;

    if (actor == NULL || context == NULL || context->battle == NULL || context->state == NULL ||
        context->talks == NULL || context->messages == NULL || context->random == NULL || emit == NULL ||
        (context->talks->count != 0 && context->talks->entries == NULL)) return -1;
    if (context->battle->type == 2 || actor->kind != 2 || actor->talk_id < 0) return 0;
    index = cg_enemy_talk_find_index(context->talks, actor->talk_id);
    if (index < 0) return 0;
    access.actor = actor;
    access.context = context;
    access.invalid = 0;
    count = cg_enemy_talk_collect(&context->talks->entries[index], 26, condition, &access,
        context->messages, messages);
    if (access.invalid) return -1;
    for (i = 0; i < count; ++i) {
        mode = messages[i].style_16;
        if (mode == 3) mode = 0;
        else if (mode == 4) mode = 1;
        else if (mode == 5) mode = 2;
        if (emit(emit_context, position, messages[i].text, messages[i].style_21, mode) != 1) status = -1;
    }
    return status < 0 ? status : count != 0;
}
