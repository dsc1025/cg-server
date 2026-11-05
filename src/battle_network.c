#include "battle_network.h"
#include "login_protocol.h"
#include "world_protocol.h"
#include "protocol_fields.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

static int valid_context(const cg_battle_network_context *context)
{
    return context != NULL && context->network != NULL && context->characters != NULL &&
            context->network->count <= INT_MAX &&
            (context->network->count == 0 || context->network->connections != NULL) &&
            (context->battle_count == 0 || context->battles != NULL);
}

int cg_battle_network_receive_command(void *opaque, int slot, int character, const char *command)
{
    cg_battle_network_command_input_context *access = opaque;
    cg_battle_network_context *network;
    cg_battle_network_command_input input = {0};
    cg_login_connection *connection;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_runtime *battle;
    uint32_t mask;
    int number;
    int status;

    if (access == NULL || !valid_context(access->network) || command == NULL || slot < 0) return 0;
    network = access->network;
    if ((size_t)slot >= network->network->count) return 0;
    connection = &network->network->connections[slot];
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    owner = cg_character_pool_get(network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 || connection->character_pool != network->characters ||
        connection->character_number != character || connection->loaded_character != owner->source ||
        connection->world_character != &owner->state) return 1;
    number = owner->work_69c;
    if (number < 0 || (size_t)number >= network->battle_count) return 1;
    battle = &network->battles[number];
    if (!battle->active || battle->number != number ||
        cg_battle_roster_slot(&battle->roster, character,
            &(cg_battle_character_access){.characters = network->characters}) < 0) return 1;
    if ((owner->other_flags & UINT32_C(0x80)) != 0) {
        connection->work_c19c = (int32_t)(((uint32_t)connection->work_c19c + 1u) & 1u);
        if (connection->work_c19c == 0 || (owner->other_flags & UINT32_C(0x100)) != 0) return 1;
        owner->other_flags |= UINT32_C(0x100);
        owner->work_698 = 3;
        owner->work_6a4 = 0;
        owner->work_6b0 = 0;
        pet = cg_character_pool_pet(network->characters, character, 0, owner->state.integers[64]);
        if (pet != NULL) {
            pet->work_698 = 3;
            pet->work_6a4 = 0;
            pet->work_6b0 = 0;
        }
        return 1;
    }
    if (access->configure == NULL || access->configure(access->context, number, &input) != 1 ||
        input.submit == NULL || input.submit->actors == NULL || input.submit->characters == NULL ||
        input.submit->actors->characters != network->characters ||
        input.submit->characters->characters != network->characters || input.submit->roster != &battle->roster) return 0;
    if (strncmp(command, "S|", 2) == 0 || strncmp(command, "W|", 2) == 0) {
        if (input.skills == NULL || input.skills->submit != input.submit) return 0;
        status = cg_battle_submit_skill_input((void *)input.skills, character, command);
        if (command[0] == 'W' && status == 0) return 1;
    } else if (strncmp(command, "H|", 2) == 0) {
        if (input.attack == NULL || input.attack->submit != input.submit) return 0;
        status = cg_battle_submit_attack(character, command, input.attack);
    } else if (command[0] == 'U') {
        if (input.withdraw == NULL || input.withdraw->exit == NULL || input.withdraw->exit->death == NULL ||
            input.withdraw->exit->death->battle != battle ||
            input.withdraw->exit->death->characters != input.submit->characters) return 0;
        status = cg_battle_exit_withdraw(character, input.withdraw);
    } else {
        status = cg_battle_submit_simple(character, command, input.submit);
        if (status == -2) status = 1;
    }
    if (status < 0) return 0;
    if (!cg_battle_turn_ready_mask(&battle->roster, input.submit->characters, &mask)) return 0;
    return cg_battle_network_command_ready(network, number, mask);
}

int cg_battle_network_receive_withdraw(void *opaque, int slot, int character)
{
    cg_battle_network_command_input_context *access = opaque;
    cg_battle_network_context *network;
    cg_battle_network_command_input input = {0};
    cg_login_connection *connection;
    cg_character_runtime *owner;
    cg_battle_runtime *battle;
    int number;

    if (access == NULL || !valid_context(access->network) || slot < 0) return 0;
    network = access->network;
    if ((size_t)slot >= network->network->count) return 0;
    connection = &network->network->connections[slot];
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    owner = cg_character_pool_get(network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 || connection->character_pool != network->characters ||
        connection->character_number != character || connection->loaded_character != owner->source ||
        connection->world_character != &owner->state) return 1;
    number = owner->work_69c;
    if (number < 0 || (size_t)number >= network->battle_count) return 1;
    battle = &network->battles[number];
    if (!battle->active || battle->number != number ||
        cg_battle_roster_slot(&battle->roster, character,
            &(cg_battle_character_access){.characters = network->characters}) < 0) return 1;
    if (access->configure == NULL || access->configure(access->context, number, &input) != 1 ||
        input.withdraw == NULL || input.withdraw->exit == NULL || input.withdraw->exit->death == NULL ||
        input.withdraw->exit->death->battle != battle || input.withdraw->exit->death->characters == NULL ||
        input.withdraw->exit->death->characters->characters != network->characters) return 0;
    return cg_battle_exit_withdraw(character, input.withdraw) >= 0;
}

int cg_battle_network_leave_party(void *context, int character)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return -1;
    return cg_login_network_character_leave_party(access->network, access->characters, character, 0);
}

int cg_battle_network_bind_command_input(cg_battle_network_command_input_context *context)
{
    cg_login_network *network;

    if (context == NULL || !valid_context(context->network) || context->configure == NULL ||
        (context->network->command_input != NULL && context->network->command_input != context)) return 0;
    network = context->network->network;
    if ((network->battle_command != NULL && network->battle_command != cg_battle_network_receive_command) ||
        (network->battle_withdraw != NULL && network->battle_withdraw != cg_battle_network_receive_withdraw) ||
        (network->battle_command_context != NULL && network->battle_command_context != context)) return 0;
    network->battle_command = cg_battle_network_receive_command;
    network->battle_withdraw = cg_battle_network_receive_withdraw;
    network->battle_command_context = context;
    context->network->command_input = context;
    return 1;
}

int cg_battle_network_bind_runtime(cg_battle_network_command_input_context *context,
                                    const cg_battle_runtime_context *runtime)
{
    cg_battle_network_context *battle;

    if (context == NULL || !valid_context(context->network) || !cg_battle_runtime_poll_ready(runtime)) return 0;
    battle = context->network;
    if (runtime->battles != battle->battles || runtime->count != battle->battle_count ||
        runtime->characters->characters != battle->characters || runtime->actors->characters != battle->characters ||
        (battle->network->battle_runtime != NULL && battle->network->battle_runtime != runtime)) return 0;
    if (!cg_battle_network_bind_command_input(context)) return 0;
    battle->network->battle_runtime = runtime;
    return 1;
}

int cg_battle_network_bind_walk_encounter(cg_battle_network_context *context,
                                           const cg_battle_encounter_create_context *creation)
{
    if (!valid_context(context) || creation == NULL || creation->battles != context->battles ||
        creation->count == 0 || creation->count != context->battle_count || creation->count > INT_MAX ||
        creation->cursor == NULL || creation->encounters == NULL || creation->start == NULL ||
        creation->start->characters != context->characters ||
        (context->network->battle_encounter != NULL && context->network->battle_encounter != creation)) return 0;
    context->network->battle_encounter = creation;
    return 1;
}

static int return_command(void *context, int character)
{
    cg_battle_return_context *returning = context;
    cg_battle_network_context *access;
    const cg_battle_runtime_context *runtime;

    if (returning == NULL) return 0;
    access = returning->context;
    if (!valid_context(access)) return 0;
    runtime = access->network->battle_runtime;
    for (size_t i = 0; i < access->battle_count; ++i) {
        for (int side = 0; side < 2; ++side) {
            for (int slot = 0; slot < 10; ++slot) {
                const cg_battle_exit_progress *pending = &access->battles[i].exits[side][slot];
                const cg_battle_exit_context *exit;
                cg_battle_exit_result result;
                int status;

                if (pending->stage == 0 || pending->character != character) continue;
                if (runtime == NULL || runtime->battles != access->battles ||
                    runtime->count != access->battle_count || runtime->finishes == NULL) return 0;
                exit = runtime->finishes[i].exit;
                if (exit == NULL || exit->death == NULL || exit->death->battle != &access->battles[i] ||
                    exit->death->characters == NULL || exit->death->characters->characters != access->characters)
                    return 0;
                status = pending->complete ? cg_battle_exit_complete(character, exit, &result) :
                    cg_battle_exit_detach(character, exit, &result);
                if (status != 1) return 0;
            }
        }
    }
    return cg_battle_exit_return(character, context) >= 0;
}

static int return_join(void *opaque, int character, int leader_number)
{
    cg_battle_network_context *context = opaque;
    const cg_battle_network_command_input_context *access;
    cg_battle_network_command_input input = {0};
    cg_character_runtime *leader;
    int number;

    if (!valid_context(context)) return -1;
    leader = cg_character_pool_get(context->characters, leader_number);
    if (leader == NULL) return 7;
    number = leader->work_69c;
    if (number < 0 || (size_t)number >= context->battle_count) return 7;
    access = context->command_input;
    if (access == NULL || access->network != context || access->configure == NULL ||
        access->configure(access->context, number, &input) != 1 || input.join == NULL ||
        input.join->entry == NULL || input.join->entry->characters == NULL ||
        input.join->entry->characters->characters != context->characters ||
        input.join->entry->battle != &context->battles[number]) return -1;
    return cg_battle_entry_join(character, leader_number, input.join);
}

static int return_effect(void *opaque, int character, int event, int value)
{
    cg_battle_network_context *context = opaque;

    if (!valid_context(context)) return 0;
    return cg_login_network_character_parameter(context->network, context->characters, character, event, 1, value);
}

static int return_injury(void *opaque, int character)
{
    cg_battle_network_context *context = opaque;
    cg_character_runtime *owner;

    if (!valid_context(context)) return 0;
    owner = cg_character_pool_get(context->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    cg_login_network_character_injury(context->network, owner);
    return 1;
}

static int return_display_injury(void *opaque, int character, int pet_slot)
{
    cg_battle_network_context *context = opaque;
    cg_character_runtime *owner;

    if (!valid_context(context)) return 0;
    owner = cg_character_pool_get(context->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    cg_login_network_display_pet_injury(context->network, owner, pet_slot);
    return 1;
}

static int return_map(void *opaque, int character)
{
    cg_battle_network_context *context = opaque;

    if (!valid_context(context)) return 0;
    return cg_login_network_battle_return_map(context->network, context->characters, character);
}

static int return_party(void *opaque, int character)
{
    cg_battle_network_context *context = opaque;

    if (!valid_context(context)) return 0;
    return cg_login_network_send_party_roster(context->network, context->characters, character);
}

int cg_battle_network_bind_return(cg_battle_network_context *context, cg_battle_return_context *returning)
{
    cg_login_network *network;

    if (!valid_context(context) || context->titles == NULL || context->title_rules == NULL ||
        returning == NULL || returning->characters != context->characters ||
        (returning->context != NULL && returning->context != context) ||
        (returning->titles != NULL && returning->titles != cg_battle_network_return_titles) ||
        (returning->map != NULL && returning->map != return_map) ||
        (returning->join != NULL && returning->join != return_join) ||
        (returning->effect != NULL && returning->effect != return_effect) ||
        (returning->injury != NULL && returning->injury != return_injury) ||
        (returning->display_injury != NULL && returning->display_injury != return_display_injury) ||
        (returning->party != NULL && returning->party != return_party) ||
        (returning->fever != NULL && returning->fever != cg_battle_network_return_fever) ||
        (returning->text != NULL && returning->text != cg_battle_network_text)) return 0;
    network = context->network;
    if ((network->battle_return != NULL && network->battle_return != return_command) ||
        (network->battle_return_context != NULL && network->battle_return_context != returning)) return 0;
    returning->titles = cg_battle_network_return_titles;
    returning->map = return_map;
    returning->join = return_join;
    returning->effect = return_effect;
    returning->injury = return_injury;
    returning->display_injury = return_display_injury;
    returning->party = return_party;
    returning->fever = cg_battle_network_return_fever;
    returning->text = cg_battle_network_text;
    returning->context = context;
    network->battle_return = return_command;
    network->battle_return_context = returning;
    return 1;
}

int cg_battle_network_text(void *context, int character, const char *message)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_login_connection *connection;
    char *packet;
    size_t capacity;
    size_t length;
    size_t slot;
    int status;

    if (!valid_context(access) || message == NULL) return -1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (owner->work_4148 != 0) return 0;
    for (slot = 0; slot < access->network->count; ++slot) {
        connection = &access->network->connections[slot];
        if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1 ||
            connection->character_pool != access->characters || connection->character_number != character ||
            connection->loaded_character != owner->source || connection->world_character != &owner->state) continue;
        length = strlen(message);
        if (length > (SIZE_MAX - 8) / 2) return -1;
        capacity = length * 2 + 8;
        packet = malloc(capacity);
        if (packet == NULL) return -1;
        status = cg_world_protocol_zd(message, packet, capacity, &length) &&
                    cg_login_network_emit(access->network, (int)slot, packet, length);
        free(packet);
        return status ? 1 : -1;
    }
    return 0;
}

int cg_battle_network_guard_message(void *context, int battle, int character, int position)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    char copied[33];
    char text[512];

    if (!valid_context(access) || battle < 0 || (size_t)battle >= access->battle_count) return -1;
    if (!access->messages_enabled) return 1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet != NULL) name = pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(access->enemies, character);
            if (enemy == NULL) return -1;
            name = enemy->state.name;
        }
    }
    memcpy(copied, name, 32);
    copied[32] = '\0';
    if (snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x279), copied, position) < 0)
        return -1;
    return cg_battle_network_broadcast(access, battle, text);
}

int cg_battle_network_bind_guard(cg_battle_network_context *context, cg_battle_dispatch_context *dispatch)
{
    if (!valid_context(context) || dispatch == NULL || dispatch->battle == NULL || dispatch->characters == NULL ||
        dispatch->actors == NULL || dispatch->characters->characters != context->characters ||
        dispatch->actors->characters != context->characters || dispatch->battle->number < 0 ||
        (size_t)dispatch->battle->number >= context->battle_count ||
        dispatch->battle != &context->battles[dispatch->battle->number] ||
        (dispatch->guard_context != NULL && dispatch->guard_context != context)) return 0;
    dispatch->guard_message = cg_battle_network_guard_message;
    dispatch->guard_context = context;
    return 1;
}

int cg_battle_network_bind_substitute(cg_battle_network_context *context,
                                          cg_battle_substitute_context *substitute)
{
    const cg_battle_support_context *command;

    if (!valid_context(context) || context->calculation == NULL || context->calculation->stats == NULL ||
        substitute == NULL || substitute->command == NULL ||
        (substitute->context != NULL && substitute->context != context)) return 0;
    command = substitute->command;
    if (command->battle == NULL || command->battle->number < 0 ||
        (size_t)command->battle->number >= context->battle_count ||
        command->battle != &context->battles[command->battle->number] || command->skills == NULL ||
        command->skills->actors == NULL || command->skills->actors->characters != context->characters ||
        command->targets == NULL || command->targets->characters == NULL ||
        command->targets->characters->characters != context->characters) return 0;
    substitute->recalculate = cg_battle_network_recalculate;
    substitute->context = context;
    return 1;
}

static int erosion_message(void *context, int character)
{
    cg_battle_network_erosion_context *access = context;
    cg_character_runtime *owner;
    char name[sizeof(owner->state.name) + 1];
    char message[512];
    char fragment[256];

    if (access == NULL || !valid_context(access->network) || access->erosion == NULL ||
        access->erosion->command == NULL || access->erosion->command->output == NULL) return 0;
    owner = cg_character_pool_get(access->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    memcpy(name, owner->state.name, sizeof(owner->state.name));
    name[sizeof(owner->state.name)] = '\0';
    if (snprintf(message, sizeof(message), cg_localized_message_get(access->network->messages, 0x2f7),
        name) < 0 || snprintf(fragment, sizeof(fragment), "CHT|14|%X|3|0|%s", 4u, message) < 0)
        return 0;
    return cg_battle_output_append_text(access->erosion->command->output, fragment) >= 0;
}

int cg_battle_network_bind_erosion(cg_battle_network_context *context,
                                      cg_battle_network_erosion_context *storage,
                                      cg_battle_erosion_context *erosion)
{
    const cg_battle_support_context *command;

    if (!valid_context(context) || storage == NULL || erosion == NULL || erosion->command == NULL ||
        erosion->hit_counts == NULL || context->calculation == NULL ||
        (erosion->calculation != NULL && erosion->calculation != context->calculation) ||
        (erosion->context != NULL && erosion->context != storage) ||
        (storage->network != NULL && storage->network != context) ||
        (storage->erosion != NULL && storage->erosion != erosion)) return 0;
    command = erosion->command;
    if (command->battle == NULL || command->battle->number < 0 ||
        (size_t)command->battle->number >= context->battle_count ||
        command->battle != &context->battles[command->battle->number] || command->skills == NULL ||
        command->skills->actors == NULL || command->skills->actors->characters != context->characters ||
        command->targets == NULL || command->targets->characters == NULL ||
        command->targets->characters->characters != context->characters || command->output == NULL) return 0;
    storage->network = context;
    storage->erosion = erosion;
    erosion->message = erosion_message;
    erosion->context = storage;
    erosion->calculation = context->calculation;
    return 1;
}

int cg_battle_network_bind_mount(cg_battle_network_context *context, cg_battle_riding_mount_context *mount)
{
    const cg_battle_entry_context *entry;

    if (!valid_context(context) || context->mount == NULL || context->mount->recalculate == NULL ||
        mount == NULL || mount->entry == NULL || mount->skills == NULL || mount->output == NULL ||
        mount->skills->techs != context->mount->techs ||
        (mount->mount != NULL && mount->mount != context->mount)) return 0;
    entry = mount->entry;
    if (entry->battle == NULL || entry->battle->number < 0 ||
        (size_t)entry->battle->number >= context->battle_count ||
        entry->battle != &context->battles[entry->battle->number] || entry->characters == NULL ||
        entry->characters->characters != context->characters || entry->actors == NULL ||
        entry->actors->characters != context->characters || mount->skills->actors != entry->actors) return 0;
    mount->mount = context->mount;
    return 1;
}

int cg_battle_network_bind_riding_cleanup(cg_battle_network_context *context,
                                              cg_battle_riding_cleanup_context *riding)
{
    const cg_battle_entry_context *entry;

    if (!valid_context(context) || context->dismount == NULL || context->calculation == NULL ||
        context->calculation->stats == NULL || riding == NULL || riding->entry == NULL || riding->output == NULL ||
        (riding->context != NULL && riding->context != context)) return 0;
    entry = riding->entry;
    if (entry->battle == NULL || entry->battle->number < 0 ||
        (size_t)entry->battle->number >= context->battle_count ||
        entry->battle != &context->battles[entry->battle->number] || entry->characters == NULL ||
        entry->characters->characters != context->characters || entry->actors == NULL ||
        entry->actors->characters != context->characters) return 0;
    riding->calculation = context->calculation;
    riding->dismount = context->dismount;
    riding->recalculate = cg_battle_network_recalculate;
    riding->context = context;
    return 1;
}

static int position_message(void *context, int character)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    char text[512];
    int battle;

    if (!valid_context(access)) return -1;
    if (!access->messages_enabled) return 1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL) {
        battle = owner->work_69c;
    } else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet != NULL) {
            battle = pet->work_69c;
        } else {
            enemy = cg_battle_enemy_get(access->enemies, character);
            if (enemy == NULL) return -1;
            battle = enemy->actor.battle;
        }
    }
    if (battle < 0 || (size_t)battle >= access->battle_count) return -1;
    if (snprintf(text, sizeof(text), "%s", cg_localized_message_get(access->messages, 0x291)) < 0) return -1;
    return cg_battle_network_broadcast(access, battle, text);
}

int cg_battle_network_bind_position(cg_battle_network_context *context, cg_battle_position_context *position)
{
    if (!valid_context(context) || position == NULL || position->characters == NULL ||
        position->characters->characters != context->characters ||
        (position->context != NULL && position->context != context)) return 0;
    position->message = position_message;
    position->context = context;
    return 1;
}

static int initial_experience_locked(void *context, int character)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return 0;
    return cg_battle_network_text(access, character,
        access->skill_experience_locked_message == NULL ? "" : access->skill_experience_locked_message) >= 0;
}

int cg_battle_network_bind_initialization(cg_battle_network_context *context,
                                             cg_battle_initialization_context *initialization,
                                             cg_battle_position_context *position)
{
    if (!valid_context(context) || initialization == NULL || initialization->battle == NULL ||
        initialization->characters == NULL || initialization->characters->characters != context->characters ||
        initialization->position != position || position == NULL ||
        position->roster != &initialization->battle->roster || position->characters != initialization->characters ||
        initialization->battle->number < 0 || (size_t)initialization->battle->number >= context->battle_count ||
        initialization->battle != &context->battles[initialization->battle->number] ||
        (initialization->message_context != NULL && initialization->message_context != context) ||
        !cg_battle_network_bind_position(context, position)) return 0;
    initialization->messages_enabled = context->messages_enabled;
    initialization->locked = initial_experience_locked;
    initialization->message_context = context;
    return 1;
}

static int character_slot(cg_battle_network_context *context, int character)
{
    cg_character_runtime *owner;
    cg_login_connection *connection;
    size_t slot;

    if (!valid_context(context)) return -2;
    owner = cg_character_pool_get(context->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -2;
    for (slot = 0; slot < context->network->count; ++slot) {
        connection = &context->network->connections[slot];
        if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1 ||
            connection->character_pool != context->characters || connection->character_number != character ||
            connection->loaded_character != owner->source || connection->world_character != &owner->state) continue;
        return (int)slot;
    }
    return -1;
}

static int emit_character_packet(cg_battle_network_context *context, int character, const char *packet, size_t length)
{
    int slot = character_slot(context, character);

    if (slot < 0) return slot == -1;
    return cg_login_network_emit(context->network, slot, packet, length);
}

void cg_battle_network_disable_account(void *opaque, int character)
{
    cg_battle_network_context *context = opaque;
    cg_character_runtime *owner;
    int slot;

    if (!valid_context(context)) return;
    owner = cg_character_pool_get(context->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 || owner->work_4148 != 0) return;
    slot = character_slot(context, character);
    if (slot < 0) return;
    context->network->connections[slot].session.closing = 1;
    if (owner->state.cdkey[0] != '\0' && context->network->disable_account != NULL)
        context->network->disable_account(context->network->disable_account_context, owner->state.cdkey);
}

typedef struct {
    cg_character_pool *characters;
    int character;
} return_title_binding;

static const cg_character_inventory_entry *return_title_item(void *opaque, size_t slot)
{
    return_title_binding *binding = opaque;

    if (slot > INT_MAX) return NULL;
    return cg_character_pool_inventory_item(binding->characters, binding->character, 0, (int)slot);
}

int cg_battle_network_return_titles(void *opaque, int character)
{
    cg_battle_network_context *context = opaque;
    cg_character_runtime *owner;
    cg_character_title_context titles = {0};
    return_title_binding binding;
    int changes[2];
    int slot;
    int i;

    if (!valid_context(context) || context->titles == NULL || context->title_rules == NULL) return 0;
    owner = cg_character_pool_get(context->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    binding.characters = context->characters;
    binding.character = character;
    titles.state = &owner->state;
    titles.status = &owner->status;
    titles.details = &owner->details;
    titles.inventory = owner->inventory;
    titles.inventory_count = owner->inventory_count;
    titles.item = return_title_item;
    titles.item_context = &binding;
    if (!cg_character_titles_update(owner->titles, context->titles, context->title_rules,
        1, &titles, &changes[1], &changes[0])) return 0;
    for (i = 0; i < 2; ++i) {
        char message[64];
        int written;

        if (changes[i] <= 0) continue;
        written = snprintf(message, sizeof(message), cg_localized_message_get(context->messages, 1341 + i),
            changes[i], cg_localized_message_get(context->messages, changes[i] > 9 ? 1348 : 1347));
        if (written < 0 || (size_t)written >= sizeof(message) ||
            cg_battle_network_text(context, character, message) < 0) return 0;
    }
    if (changes[0] <= 0 && changes[1] <= 0) return 1;
    slot = character_slot(context, character);
    if (slot < 0) return slot == -1;
    return cg_login_network_send_titles(context->network, slot, context->network->connections[slot].session.serial,
        context->titles) && cg_battle_network_player_primary(context, character, UINT32_C(0x10000000));
}

int cg_battle_network_work_result(void *opaque, int character, int32_t success, int32_t type, const char *details)
{
    cg_battle_network_context *context = opaque;
    char *packet;
    size_t capacity;
    size_t length;
    int status;

    if (!valid_context(context) || details == NULL) return 0;
    length = strlen(details);
    if (length > (SIZE_MAX - 128) / 2) return 0;
    capacity = length * 2 + 128;
    packet = malloc(capacity);
    if (packet == NULL) return 0;
    status = cg_world_protocol_work_result(success, type, details, packet, capacity, &length) &&
        emit_character_packet(context, character, packet, length);
    free(packet);
    return status;
}

int cg_battle_network_bind_submit(cg_battle_network_context *context, cg_battle_submit_context *submit)
{
    if (!valid_context(context) || submit == NULL || submit->actors == NULL || submit->characters == NULL ||
        submit->actors->characters != context->characters || submit->characters->characters != context->characters ||
        (submit->work_result != NULL && submit->work_result != cg_battle_network_work_result) ||
        (submit->work_result_context != NULL && submit->work_result_context != context) ||
        (submit->disable == NULL && submit->disable_context != NULL && submit->disable_context != context)) return 0;
    submit->work_result = cg_battle_network_work_result;
    submit->work_result_context = context;
    if (submit->disable == NULL) {
        submit->disable = cg_battle_network_disable_account;
        submit->disable_context = context;
    }
    return 1;
}

static const char *duel_menu_localized(void *context, int message)
{
    cg_battle_network_context *access = context;

    return cg_localized_message_get(access->messages, message);
}

static int valid_duel_request(const cg_battle_network_duel_request_context *context)
{
    return context != NULL && valid_context(context->network) && context->duel != NULL &&
        context->duel->creation != NULL && context->duel->creation->start != NULL &&
        context->duel->creation->start->characters == context->network->characters &&
        context->duel->creation->battles == context->network->battles &&
        context->duel->creation->count == context->network->battle_count && context->watch != NULL &&
        context->watch->creation != NULL && context->watch->creation->start != NULL &&
        context->watch->creation->start->characters == context->network->characters &&
        context->watch->creation->battles == context->network->battles &&
        context->watch->creation->count == context->network->battle_count;
}

static int duel_companion_watch(const cg_battle_network_duel_request_context *context, cg_character_runtime *owner)
{
    cg_character_runtime *companion = cg_character_pool_get(context->network->characters, owner->work_5378);
    int battle;

    if (companion == NULL) return 1;
    return cg_battle_watch_create(companion->number, owner->work_698, owner->work_69c, context->watch, &battle) < 0 ? -1 : 1;
}

int cg_battle_network_duel_request(const cg_battle_network_duel_request_context *context,
                                      int character, int *battle_number)
{
    cg_character_runtime *owner;
    cg_character_runtime *target;
    const char *prefix;
    const char *message;
    char text[1025];
    char fragment[256];
    char packet[2304];
    size_t count;
    size_t index;
    size_t used;
    size_t length;
    int found;
    int status;

    if (!valid_duel_request(context) || battle_number == NULL) return -1;
    *battle_number = -1;
    owner = cg_character_pool_get(context->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    status = character_slot(context->network, character);
    if (status < 0) return status == -1 ? 1 : -1;
    status = cg_character_pool_duel_candidates(context->network->characters, character, &count, &found);
    if (status < 0) return -1;
    if (count == 1) {
        target = cg_character_pool_get(context->network->characters, owner->duel_targets[0]);
        if (target != NULL && target->work_82c == 2)
            target = cg_character_pool_get(context->network->characters, target->party_members[0]);
        if (target != NULL && cg_battle_duel_create(character, target->number, context->duel, battle_number) == 0)
            return duel_companion_watch(context, owner);
        message = context->direct_failed_message;
    } else if (count == 0) message = found ? context->no_eligible_message : context->empty_message;
    else {
        prefix = context->prefix == NULL ? "" : context->prefix;
        used = strlen(prefix);
        if (used > 1024) return -1;
        memcpy(text, prefix, used + 1);
        for (index = 0; index < count; ++index) {
            target = cg_character_pool_get(context->network->characters, owner->duel_targets[index]);
            if (target == NULL || memchr(target->state.name, '\0', sizeof(target->state.name)) == NULL) return -1;
            if (snprintf(fragment, sizeof(fragment), "%s [%s]\n", target->state.name,
                cg_localized_message_get(context->network->messages, target->work_82c != 0 ? 0x536 : 0x537)) < 0)
                return -1;
            length = strlen(fragment);
            if (length > 1024 - used) break;
            memcpy(text + used, fragment, length + 1);
            used += length;
        }
        if (!cg_world_protocol_window(2, 2, 2, -1, text, packet, sizeof(packet), &length)) return -1;
        return emit_character_packet(context->network, character, packet, length) == 1 ? 1 : -1;
    }
    if (cg_battle_network_mode(context->network, character, 0, 0) != 1 ||
        cg_battle_network_text(context->network, character, message == NULL ? "" : message) < 0) return -1;
    return 1;
}

int cg_battle_network_duel_select(const cg_battle_network_duel_request_context *context,
                                     int character, int button, const char *selection, int *battle_number)
{
    cg_character_runtime *owner;
    int target;
    int status;

    if (!valid_duel_request(context) || battle_number == NULL) return -1;
    *battle_number = -1;
    owner = cg_character_pool_get(context->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    status = character_slot(context->network, character);
    if (status < 0) return status == -1 ? 1 : -1;
    if (button != 2 && owner->work_82c != 2) {
        if (selection == NULL) return -1;
        status = cg_character_pool_duel_selection(context->network->characters, character, atoi(selection), &target);
        if (status < 0) return -1;
        if (status == 1 && cg_battle_duel_create(character, target, context->duel, battle_number) == 0)
            return duel_companion_watch(context, owner);
        if (cg_battle_network_text(context->network, character,
            context->selection_failed_message == NULL ? "" : context->selection_failed_message) < 0) return -1;
    }
    return cg_battle_network_mode(context->network, character, 0, 0) == 1 ? 1 : -1;
}

static int watch_menu_window(cg_battle_network_duel_menu_context *context, int character,
                                const cg_battle_duel_menu *menu, int sequence)
{
    char text[1025];
    char packet[2304];
    const char *prefix;
    size_t used;
    size_t length;
    size_t index;

    prefix = context->prefix == NULL ? "" : context->prefix;
    used = strlen(prefix);
    if (used > 1024) return -1;
    memcpy(text, prefix, used + 1);
    for (index = 0; index < menu->count && menu->entries[index].label[0] != '\0'; ++index) {
        length = strlen(menu->entries[index].label);
        if (length + 1 > 1024 - used) break;
        memcpy(text + used, menu->entries[index].label, length);
        used += length;
        text[used++] = '\n';
        text[used] = '\0';
    }
    if (!cg_world_protocol_window(2, 2, sequence, -1, text, packet, sizeof(packet), &length)) return -1;
    return emit_character_packet(context->network, character, packet, length) == 1 ? 1 : -1;
}

int cg_battle_network_duel_menu(cg_battle_network_duel_menu_context *context, int character)
{
    cg_battle_duel_menu menu;
    cg_character_runtime *owner;
    size_t index;

    if (context == NULL || !valid_context(context->network) ||
        context->scan.characters != context->network->characters ||
        context->scan.battles != context->network->battles ||
        context->scan.battle_count != context->network->battle_count) return -1;
    owner = cg_character_pool_get(context->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        cg_battle_entry_duel_menu_scan(&context->scan, &menu) != 1) return -1;
    for (index = 0; index < menu.count; ++index) owner->work_5198[index] = menu.entries[index].leader;
    if (menu.count == 0) {
        if (!menu.found_player && cg_battle_network_text(context->network, character,
            context->empty_message == NULL ? "" : context->empty_message) < 0) return -1;
        owner->work_8ac = 1;
        return cg_battle_network_mode(context->network, character, 0, 0) == 1 ? 1 : -1;
    }
    return watch_menu_window(context, character, &menu, 0x171);
}

int cg_battle_network_duel_menu_toggle(cg_battle_network_duel_menu_context *context, int character)
{
    cg_character_runtime *owner;
    char packet[4144];
    size_t length;
    int message;
    int slot;

    if (context == NULL || !valid_context(context->network)) return -1;
    owner = cg_character_pool_get(context->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (owner->work_8ac == 0) {
        owner->work_8ac = 1;
        message = 0x71b;
    } else {
        owner->work_8ac = 0;
        message = 0x71c;
    }
    slot = character_slot(context->network, character);
    if (slot == -2) return -1;
    if (slot >= 0 && owner->work_4148 == 0 &&
        (!cg_world_protocol_chat_message(-1, NULL,
            cg_localized_message_get(context->network->messages, message), NULL, 0, 0,
            packet, sizeof(packet), &length) ||
         !cg_login_network_emit(context->network->network, slot, packet, length))) return -1;
    return message == 0x71b ? cg_battle_network_duel_menu(context, character) : 1;
}

int cg_battle_network_nearby_watch(cg_battle_network_duel_menu_context *context, int character,
                                      const cg_battle_watch_create_context *watch, int *battle_number)
{
    cg_battle_duel_menu menu;
    cg_character_runtime *owner;
    cg_character_runtime *target;
    size_t index;
    int status;

    if (context == NULL || !valid_context(context->network) || battle_number == NULL || watch == NULL ||
        watch->creation == NULL || watch->creation->start == NULL ||
        watch->creation->start->characters != context->network->characters ||
        watch->creation->battles != context->network->battles ||
        watch->creation->count != context->network->battle_count ||
        context->scan.characters != context->network->characters) return -1;
    *battle_number = -1;
    status = character_slot(context->network, character);
    if (status < 0) return status == -1 ? 1 : -1;
    owner = cg_character_pool_get(context->network->characters, character);
    if (owner == NULL) return -1;
    for (index = 0; index < 7; ++index) owner->work_5198[index] = -1;
    if (cg_battle_entry_watch_candidates(character, &context->scan, &menu) != 1) return -1;
    for (index = 0; index < menu.count; ++index) owner->work_5198[index] = menu.entries[index].leader;
    if (menu.count == 1) {
        target = cg_character_pool_get(context->network->characters, menu.entries[0].leader);
        if (target == NULL) return -1;
        return cg_battle_watch_create(character, target->work_698, target->work_69c, watch, battle_number) < 0 ? -1 : 1;
    }
    if (menu.count != 0) return watch_menu_window(context, character, &menu, 5);
    if (!menu.found_player && cg_battle_network_text(context->network, character,
        context->empty_message == NULL ? "" : context->empty_message) < 0) return -1;
    return cg_battle_network_mode(context->network, character, 0, 0) == 1 ? 1 : -1;
}

static int watch_menu_close(const cg_character_runtime *owner, const cg_character_runtime *target)
{
    uint32_t raw;
    int32_t distance;
    int axis;

    if (owner->state.integers[3] != target->state.integers[3] ||
        owner->state.integers[4] != target->state.integers[4]) return 0;
    for (axis = 5; axis <= 6; ++axis) {
        raw = (uint32_t)owner->state.integers[axis] - (uint32_t)target->state.integers[axis];
        if (raw > INT32_MAX) raw = 0u - raw;
        distance = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        if (distance > 1) return 0;
    }
    return 1;
}

static int watch_menu_select(cg_battle_network_duel_menu_context *context, int character, int sequence,
                                 int button, const char *selection,
                                 const cg_battle_watch_create_context *watch, int *battle_number)
{
    cg_character_runtime *owner;
    cg_character_runtime *leader;
    int slot;
    int selected;
    int status;

    if (context == NULL || !valid_context(context->network) || battle_number == NULL) return -1;
    *battle_number = -1;
    owner = cg_character_pool_get(context->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    slot = character_slot(context->network, character);
    if (slot < 0) return slot == -1 ? 1 : -1;
    if (button != 2) {
        if (selection == NULL) return -1;
        selected = atoi(selection);
        leader = selected < 1 || selected > 7 ? NULL :
            cg_character_pool_get(context->network->characters, owner->work_5198[selected - 1]);
        if (leader != NULL && leader->work_698 != 0 && (sequence != 5 || watch_menu_close(owner, leader))) {
            if (watch == NULL || watch->creation == NULL || watch->creation->start == NULL ||
                watch->creation->start->characters != context->network->characters ||
                watch->creation->battles != context->network->battles ||
                watch->creation->count != context->network->battle_count) return -1;
            status = cg_battle_watch_create(character, leader->work_698, leader->work_69c, watch, battle_number);
            if (status == 0) return 1;
            if (cg_battle_network_text(context->network, character,
                context->watch_failed_message == NULL ? "" : context->watch_failed_message) < 0) return -1;
        }
    }
    return cg_battle_network_mode(context->network, character, 0, 0) == 1 ? 1 : -1;
}

int cg_battle_network_duel_menu_select(cg_battle_network_duel_menu_context *context, int character,
                                          int button, const char *selection,
                                          const cg_battle_watch_create_context *watch, int *battle_number)
{
    return watch_menu_select(context, character, 0x171, button, selection, watch, battle_number);
}

static int watch_window(void *context, int character, int sequence, int button, const char *selection)
{
    cg_battle_network_watch_window_context *access = context;
    int battle;

    if (access == NULL) return -1;
    if (sequence == 2) return access->duel == NULL ? 1 :
        cg_battle_network_duel_select(access->duel, character, button, selection, &battle);
    return watch_menu_select(access->menu, character, sequence, button, selection, access->watch, &battle);
}

static int duel_request(void *context, int character)
{
    cg_battle_network_watch_window_context *access = context;
    int battle;

    if (access == NULL) return -1;
    return cg_battle_network_duel_request(access->duel, character, &battle);
}

static int nearby_watch(void *context, int character)
{
    cg_battle_network_watch_window_context *access = context;
    cg_character_runtime *owner;
    size_t index;
    int battle;

    if (access == NULL || access->menu == NULL || !valid_context(access->menu->network) ||
        (access->floor_count != 0 && access->allowed_floors == NULL)) return -1;
    owner = cg_character_pool_get(access->menu->network->characters, character);
    if (owner == NULL) return -1;
    if (access->restricted != 0) {
        if (owner->state.integers[3] != 0) return 1;
        for (index = 0; index < access->floor_count; ++index)
            if (access->allowed_floors[index] == owner->state.integers[4]) break;
        if (index == access->floor_count) return 1;
    }
    return cg_battle_network_nearby_watch(access->menu, character, access->watch, &battle);
}

static int watch_command(void *context, int character, const char *command, int privileged)
{
    cg_battle_network_watch_window_context *access = context;
    cg_character_runtime *owner;

    (void)privileged;
    if (command == NULL) return 0;
    if (strcmp(command, "ringwatch") != 0 && strcmp(command, "battlewatch") != 0) return -1;
    if (access == NULL || access->menu == NULL || !valid_context(access->menu->network)) return 0;
    if (strcmp(command, "ringwatch") == 0)
        return cg_battle_network_duel_menu_toggle(access->menu, character) == 1;
    owner = cg_character_pool_get(access->menu->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (owner->work_4148 != 0) return 1;
    return nearby_watch(context, character) == 1;
}

int cg_battle_network_bind_watch_window(cg_battle_network_watch_window_context *storage,
                                            cg_battle_network_duel_menu_context *menu,
                                            const cg_battle_watch_create_context *watch)
{
    if (storage == NULL || menu == NULL || !valid_context(menu->network) || watch == NULL ||
        (storage->floor_count != 0 && storage->allowed_floors == NULL) ||
        (storage->duel != NULL && (!valid_duel_request(storage->duel) || storage->duel->network != menu->network)) ||
        watch->creation == NULL || watch->creation->start == NULL ||
        watch->creation->start->characters != menu->network->characters ||
        watch->creation->battles != menu->network->battles || watch->creation->count != menu->network->battle_count ||
        (menu->network->network->watch_window_context != NULL &&
            menu->network->network->watch_window_context != storage)) return 0;
    storage->menu = menu;
    storage->watch = watch;
    menu->network->network->watch_window = watch_window;
    menu->network->network->nearby_watch = nearby_watch;
    menu->network->network->duel_request = storage->duel == NULL ? NULL : duel_request;
    menu->network->network->watch_command = watch_command;
    menu->network->network->watch_window_context = storage;
    return 1;
}

int cg_battle_network_refresh_duel_menus(void *context)
{
    cg_battle_network_duel_menu_context *access = context;
    cg_character_runtime *owner;
    size_t index;

    if (access == NULL || !valid_context(access->network) || access->character_count > INT_MAX) return -1;
    for (index = 0; index < access->character_count; ++index) {
        owner = cg_character_pool_get(access->network->characters, (int)index);
        if (owner == NULL || owner->state.integers[0] != 1 || owner->work_8ac == 0 || owner->work_698 != 0) continue;
        if (cg_battle_network_duel_menu(access, owner->number) != 1) return -1;
    }
    return 1;
}

int cg_battle_network_bind_duel_menus(cg_battle_network_context *context,
                                         cg_battle_network_duel_menu_context *storage,
                                         cg_battle_duel_create_context *duel)
{
    if (!valid_context(context) || storage == NULL || duel == NULL || storage->scan.objects == NULL ||
        storage->character_count > INT_MAX || (storage->network != NULL && storage->network != context) ||
        (storage->scan.characters != NULL && storage->scan.characters != context->characters) ||
        (storage->scan.battles != NULL && storage->scan.battles != context->battles) ||
        (storage->scan.battle_count != 0 && storage->scan.battle_count != context->battle_count) ||
        (duel->context != NULL && duel->context != storage)) return 0;
    storage->network = context;
    storage->scan.characters = context->characters;
    storage->scan.battles = context->battles;
    storage->scan.battle_count = context->battle_count;
    storage->scan.localized = duel_menu_localized;
    storage->scan.context = context;
    duel->refresh_watchers = cg_battle_network_refresh_duel_menus;
    duel->context = storage;
    return 1;
}

int cg_battle_network_turn_result(void *context, int character, const char *text)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    char *packet;
    size_t capacity;
    size_t length;
    int slot;
    int status;

    if (!valid_context(access) || text == NULL) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 1;
    slot = character_slot(access, character);
    if (slot < 0) return slot == -1;
    length = strlen(text);
    if (length > (SIZE_MAX - 8) / 2) return 0;
    capacity = length * 2 + 8;
    packet = malloc(capacity);
    if (packet == NULL) return 0;
    memcpy(packet, "rU ", 3);
    status = cg_protocol_string_encode(text, packet + 3, capacity - 3);
    if (status) {
        length = strlen(packet);
        memcpy(packet + length, " \n", 3);
        status = cg_login_network_emit(access->network, slot, packet, length + 2);
    }
    free(packet);
    return status;
}

int cg_battle_network_scene(void *context, int character, const char *text)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    char *packet;
    size_t capacity;
    size_t length;
    int slot;
    int status;

    if (!valid_context(access) || text == NULL) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 1;
    slot = character_slot(access, character);
    if (slot < 0) return slot == -1;
    length = strlen(text);
    if (length > (SIZE_MAX - 10) / 2) return 0;
    capacity = length * 2 + 10;
    packet = malloc(capacity);
    if (packet == NULL) return 0;
    memcpy(packet, "LYIm ", 5);
    status = cg_protocol_string_encode(text, packet + 5, capacity - 5);
    if (status) {
        length = strlen(packet);
        memcpy(packet + length, " \n", 3);
        status = cg_login_network_emit(access->network, slot, packet, length + 2);
    }
    free(packet);
    return status;
}

int cg_battle_network_encounter_chat(cg_battle_network_context *context, int leader, int32_t object,
                                        const char *name, const char *text, int32_t color, int32_t mode)
{
    cg_character_runtime *owner;
    int members[5];
    char packet[8192];
    size_t length;
    int count;
    int i;
    int sent = 1;

    if (!valid_context(context) || name == NULL || text == NULL) return 0;
    owner = cg_character_pool_get(context->characters, leader);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    count = cg_character_pool_party_members(context->characters, leader, members);
    if (count < 0 || !cg_world_protocol_chat_message(object, name, text, NULL, color, mode,
            packet, sizeof(packet), &length)) return 0;
    for (i = 0; i < count; ++i) {
        owner = cg_character_pool_get(context->characters, members[i]);
        if (owner == NULL || owner->state.integers[0] != 1) continue;
        if (!emit_character_packet(context, owner->number, packet, length)) sent = 0;
    }
    return sent;
}

static int encounter_message(void *context, int position, const char *text, int color, int mode)
{
    cg_battle_network_encounter_context *access = context;
    const cg_battle_level_average_context *levels;
    cg_battle_enemy *enemy;
    int number;

    if (access == NULL || access->levels == NULL || !valid_context(access->network)) return 0;
    levels = access->levels;
    if (levels->battle == NULL || levels->ai == NULL || levels->ai->characters == NULL) return 0;
    number = cg_battle_roster_character(&levels->battle->roster, position, levels->ai->characters);
    enemy = cg_battle_enemy_get(access->network->enemies, number);
    if (enemy == NULL || enemy->state.integers[0] != 2 ||
        memchr(enemy->state.name, '\0', sizeof(enemy->state.name)) == NULL) return 0;
    return cg_battle_network_encounter_chat(access->network, levels->battle->initiator,
        enemy->map_object, enemy->state.name, text, color, mode);
}

int cg_battle_network_bind_level_averages(cg_battle_network_context *context,
                                             cg_battle_network_encounter_context *storage,
                                             cg_battle_level_average_context *levels)
{
    if (!valid_context(context) || storage == NULL || levels == NULL || levels->battle == NULL ||
        levels->ai == NULL || levels->ai->battle != levels->battle || levels->ai->characters == NULL ||
        levels->ai->characters->characters != context->characters || levels->ai->actors == NULL ||
        levels->ai->actors->characters != context->characters || levels->battle->number < 0 ||
        (size_t)levels->battle->number >= context->battle_count ||
        levels->battle != &context->battles[levels->battle->number] ||
        (storage->network != NULL && storage->network != context) ||
        (storage->levels != NULL && storage->levels != levels) ||
        (levels->context != NULL && levels->context != storage) ||
        (levels->emit != NULL && levels->emit != encounter_message)) return 0;
    storage->network = context;
    storage->levels = levels;
    levels->emit = encounter_message;
    levels->context = storage;
    return 1;
}

int cg_battle_network_watcher_commands(cg_battle_network_context *context, int watcher, const char *scene)
{
    cg_character_runtime *owner;
    cg_battle_runtime *battle;
    uint32_t flags = 0;
    char text[64];
    int result = 1;
    int slot;

    if (!valid_context(context) || scene == NULL || watcher < 0 || (size_t)watcher >= context->battle_count)
        return 0;
    battle = &context->battles[watcher];
    for (slot = 0; slot < 10; ++slot) {
        owner = cg_character_pool_get(context->characters, battle->roster.entries[0][slot].character);
        if (owner == NULL || owner->state.integers[0] != 1) continue;
        flags |= UINT32_C(0x1c);
        if (owner->work_698 == 8) flags = UINT32_C(0x5c);
        if (snprintf(text, sizeof(text), "P|%X|%X|%X", 0x14u, (unsigned)flags, 0u) < 0 ||
            !cg_battle_network_scene(context, owner->number, text)) result = 0;
        if (!cg_battle_network_scene(context, owner->number, scene)) result = 0;
    }
    battle->phase = 7;
    return result;
}

int cg_battle_network_command_ready(void *context, int battle, uint32_t mask)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_battle_runtime *current;
    char text[64];
    size_t visited = 0;
    int side;
    int slot;
    int next;

    if (!valid_context(access) || battle < 0 || (size_t)battle >= access->battle_count) return 0;
    current = &access->battles[battle];
    if (snprintf(text, sizeof(text), "A|%X|%X|", (unsigned)mask, (unsigned)current->round) < 0) return 0;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            owner = cg_character_pool_get(access->characters, current->roster.entries[side][slot].character);
            if (owner == NULL || owner->state.integers[0] != 1 || owner->work_698 == 5) continue;
            cg_battle_network_scene(access, owner->number, text);
        }
    }
    next = current->watcher;
    while (next >= 0) {
        if ((size_t)next >= access->battle_count || ++visited > access->battle_count) return 0;
        current = &access->battles[next];
        for (slot = 0; slot < 10; ++slot) {
            owner = cg_character_pool_get(access->characters, current->roster.entries[0][slot].character);
            if (owner == NULL || owner->state.integers[0] != 1) continue;
            cg_battle_network_scene(access, owner->number, text);
        }
        next = current->watcher;
    }
    return 1;
}

static int command_watcher(void *context, int battle, const char *scene)
{
    return cg_battle_network_watcher_commands(context, battle, scene);
}

static void command_timed_out(void *context, int character)
{
    cg_battle_network_context *access = context;

    cg_battle_network_text(access, character,
        access->timeout_character_message == NULL ?
            cg_localized_message_get(access->messages, 646) : access->timeout_character_message);
    cg_battle_network_scene(access, character, "BU");
}

int cg_battle_network_bind_commands(cg_battle_network_context *context, cg_battle_command_cycle_context *cycle,
                                       cg_battle_command_player_context *player, cg_battle_command_finish_context *finish)
{
    const cg_battle_ai_context *weapons;
    cg_battle_runtime *battle;

    if (!valid_context(context) || cycle == NULL || player == NULL || finish == NULL || cycle->scene == NULL ||
        cycle->scene->battle == NULL || cycle->scene->weapons == NULL || cycle->effects == NULL ||
        cycle->player != player || cycle->finish != finish || player->skills == NULL ||
        context->calculation == NULL || context->calculation->stats == NULL || context->loyalty == NULL ||
        (cycle->context != NULL && cycle->context != context) ||
        (player->context != NULL && player->context != context) ||
        (finish->ready_context != NULL && finish->ready_context != context) ||
        (finish->recalculate_context != NULL && finish->recalculate_context != context)) return 0;
    weapons = cycle->scene->weapons;
    battle = cycle->scene->battle;
    if (battle->number < 0 || (size_t)battle->number >= context->battle_count ||
        battle != &context->battles[battle->number] || cycle->battles != context->battles ||
        cycle->battle_count != context->battle_count || weapons->battle != battle ||
        weapons->characters == NULL || weapons->characters->characters != context->characters ||
        weapons->actors == NULL || weapons->actors->characters != context->characters ||
        player->skills->weapons != weapons || player->skills->equipment == NULL ||
        player->skills->equipment->characters != context->characters ||
        player->skills->calculation != context->calculation || player->battle != battle ||
        cycle->scene->enemies != context->enemies || finish->enemies != context->enemies ||
        finish->characters != weapons->characters || finish->actors != weapons->actors) return 0;
    cycle->request = cg_battle_network_scene;
    cycle->scene_packet = cg_battle_network_scene;
    cycle->watcher = command_watcher;
    cycle->timeout_notice = cg_battle_network_timeout_notice;
    cycle->timed_out = command_timed_out;
    cycle->context = context;
    player->pet_details = cg_battle_network_pet_status;
    player->context = context;
    finish->ready = cg_battle_network_command_ready;
    finish->ready_context = context;
    finish->recalculate = cg_battle_network_recalculate;
    finish->recalculate_context = context;
    return 1;
}

int cg_battle_network_bind_turn_result(cg_battle_network_context *context,
                                         cg_battle_dispatch_finalize_context *finalize)
{
    const cg_battle_action_context *action;

    if (!valid_context(context) || finalize == NULL || finalize->end == NULL ||
        finalize->end->treatment == NULL || finalize->end->treatment->fever == NULL ||
        finalize->runtime == NULL || finalize->runtime->battles != context->battles ||
        finalize->runtime->count != context->battle_count ||
        (finalize->deliver_context != NULL && finalize->deliver_context != context)) return 0;
    action = finalize->end->treatment->fever->action;
    if (action == NULL || action->targets == NULL || action->targets->characters == NULL ||
        action->targets->characters->characters != context->characters ||
        finalize->runtime->characters != action->targets->characters) return 0;
    finalize->deliver = cg_battle_network_scene;
    finalize->deliver_context = context;
    return 1;
}

int cg_battle_network_exit_flags(void *context, int character, uint8_t flags)
{
    char packet[64];
    size_t length;

    if (!cg_world_protocol_entry_flags(flags, packet, sizeof(packet), &length)) return 0;
    return emit_character_packet(context, character, packet, length);
}

int cg_battle_network_exit_position(void *context, int character, int32_t x, int32_t y, int32_t direction)
{
    char packet[128];
    size_t length;

    if (!cg_world_protocol_position(x, y, direction, packet, sizeof(packet), &length)) return 0;
    return emit_character_packet(context, character, packet, length);
}

static int32_t signed_mask(uint32_t flags)
{
    return flags <= INT32_MAX ? (int32_t)flags : -1 - (int32_t)(UINT32_MAX - flags);
}

int cg_battle_network_mode(void *context, int character, int category, uint32_t resource)
{
    cg_battle_network_context *access = context;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    return cg_login_network_battle_resource(access->network, slot, category, resource);
}

int cg_battle_network_connected(void *context, int character)
{
    int slot = character_slot(context, character);

    return slot >= 0 ? 1 : slot == -1 ? 0 : -1;
}

int cg_battle_network_entry_flush(void *context, int character)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner->work_4148 != 0) return 1;
    return cg_login_network_flush_motions(access->network, slot) &&
        cg_login_network_flush_removals(access->network, slot);
}

static void encounter_item_updated(void *context, int character, int slot)
{
    cg_battle_network_equipment_slots(context, character, &slot, 1);
}

static void encounter_item_inactive(void *context, int character)
{
    cg_battle_network_context *access = context;
    const char *message = access->encounter_item_inactive_message;
    char packet[4144];
    size_t length;
    int slot = character_slot(access, character);

    if (slot >= 0 && cg_world_protocol_chat_message(-1, NULL, message == NULL ? "" : message,
            NULL, 0, 0, packet, sizeof(packet), &length))
        cg_login_network_emit(access->network, slot, packet, length);
}

static void encounter_item_used(void *context, int initiator, int enemy, int party)
{
    cg_battle_network_context *access = context;
    cg_battle_enemy *target = cg_battle_enemy_get(access->enemies, enemy);
    int members[5];
    char name[33];
    char text[256];
    int length;
    int count;
    int i;

    if (target == NULL) return;
    memcpy(name, target->state.name, sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x2f3),
                        name);
    if (length < 0) return;
    if (!party) {
        cg_battle_network_text(access, initiator, text);
        return;
    }
    count = cg_character_pool_party_members(access->characters, initiator, members);
    for (i = 0; i < count; ++i) cg_battle_network_text(access, members[i], text);
}

int cg_battle_network_bind_encounter_items(cg_battle_network_context *context, cg_battle_entry_context *entry)
{
    if (!valid_context(context) || context->enemies == NULL || context->inventory == NULL ||
        entry == NULL || entry->characters == NULL || entry->characters->characters != context->characters ||
        (entry->encounter_item_context != NULL && entry->encounter_item_context != context) ||
        (entry->encounter_item_updated != NULL && entry->encounter_item_updated != encounter_item_updated) ||
        (entry->encounter_item_used != NULL && entry->encounter_item_used != encounter_item_used)) return 0;
    entry->encounter_item_updated = encounter_item_updated;
    if (entry->encounter_item_inactive == NULL) entry->encounter_item_inactive = encounter_item_inactive;
    entry->encounter_item_used = encounter_item_used;
    entry->encounter_item_context = context;
    return 1;
}

static int bind_encounter_items(void *context, cg_battle_entry_context *entry)
{
    return cg_battle_network_bind_encounter_items(context, entry);
}

int cg_battle_network_bind_party_entry(cg_battle_network_context *context,
                                          cg_battle_party_entry_context *party)
{
    const cg_battle_entry_context *entry;

    if (!valid_context(context) || context->calculation == NULL || context->calculation->stats == NULL ||
        context->calculation->suits == NULL || context->calculation->limits == NULL || context->loyalty == NULL ||
        party == NULL || party->entry == NULL ||
        (party->context != NULL && party->context != context)) return 0;
    entry = party->entry;
    if (entry->characters == NULL || entry->characters->characters != context->characters ||
        entry->battle == NULL || entry->battle->number < 0 ||
        (size_t)entry->battle->number >= context->battle_count ||
        entry->battle != &context->battles[entry->battle->number]) return 0;
    party->flush = cg_battle_network_entry_flush;
    party->recalculate = cg_battle_network_recalculate;
    party->context = context;
    return 1;
}

static int join_recalculate(void *context, int character)
{
    cg_battle_network_join_context *access = context;

    return access == NULL ? 0 : cg_battle_network_recalculate(access->network, character);
}

static int join_notify(void *context, int character, int status)
{
    cg_battle_network_join_context *access = context;
    cg_character_runtime *owner;
    cg_battle_runtime *battle;
    uint32_t mask;
    char text[256];
    int position;
    int written;

    if (access == NULL || !valid_context(access->network) || access->entry == NULL ||
        access->entry->battle == NULL || access->entry->characters == NULL) return 0;
    battle = access->entry->battle;
    owner = cg_character_pool_get(access->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (status != 0) {
        if (cg_battle_network_text(access->network, character,
            cg_localized_message_get(access->network->messages, 0x29d)) < 0) return 0;
        return cg_battle_network_mode(access->network, character, 0, battle->resource);
    }
    if (access->network->messages_enabled) {
        if (memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL) return 0;
        written = snprintf(text, sizeof(text), cg_localized_message_get(access->network->messages, 0x29c),
            owner->state.name);
        if (written < 0 || (size_t)written >= sizeof(text) ||
            cg_battle_network_broadcast(access->network, battle->number, text) != 1) return 0;
    }
    if (cg_battle_network_mode(access->network, character, battle->type, battle->resource) != 1 ||
        cg_battle_equipment_join_skill_mask(character, access->skills, &mask) != 1) return 0;
    position = cg_battle_roster_slot(&battle->roster, character, access->entry->characters);
    written = snprintf(text, sizeof(text), "P|%X|%X|%X", (unsigned)position, 0x40u, (unsigned)mask);
    return written >= 0 && (size_t)written < sizeof(text) &&
        cg_battle_network_scene(access->network, character, text) == 1;
}

int cg_battle_network_bind_join(cg_battle_network_context *context,
                                    cg_battle_network_join_context *storage,
                                    const cg_battle_command_skill_context *skills,
                                    cg_battle_join_context *join)
{
    const cg_battle_entry_context *entry;

    if (!valid_context(context) || storage == NULL || skills == NULL || skills->weapons == NULL ||
        skills->equipment == NULL || skills->equipment->characters != context->characters ||
        context->calculation == NULL || context->calculation->stats == NULL ||
        context->calculation->suits == NULL || context->calculation->limits == NULL || context->loyalty == NULL ||
        join == NULL || join->entry == NULL ||
        (join->context != NULL && join->context != storage)) return 0;
    entry = join->entry;
    if (entry->characters == NULL || entry->characters->characters != context->characters ||
        entry->battle == NULL || entry->battle != skills->weapons->battle ||
        skills->weapons->characters != entry->characters || entry->battle->number < 0 ||
        (size_t)entry->battle->number >= context->battle_count ||
        entry->battle != &context->battles[entry->battle->number]) return 0;
    storage->network = context;
    storage->entry = entry;
    storage->skills = skills;
    join->recalculate = join_recalculate;
    join->notify = join_notify;
    join->context = storage;
    return 1;
}

int cg_battle_network_finish_speed(void *context, int number)
{
    cg_battle_network_context *access = context;
    cg_battle_runtime *battle;
    cg_character_runtime *owner;
    cg_login_connection *connection;
    struct timeval now;
    volatile double elapsed;
    volatile double rounds;
    int32_t seconds;
    int32_t microseconds;
    int32_t round;
    int slot;
    int i;

    if (!valid_context(access) || number < 0 || (size_t)number >= access->battle_count) return 0;
    if (access->network->anitcheatingflg == 0) return 1;
    battle = &access->battles[number];
    for (i = 0; i < 5; ++i) {
        owner = cg_character_pool_get(access->characters, battle->roster.entries[0][i].character);
        if (owner == NULL) continue;
        slot = character_slot(access, owner->number);
        if (slot < 0 || battle->work_1e58 != 0) continue;
        if (gettimeofday(&now, NULL) != 0) {
            now.tv_sec = access->network->current_time;
            now.tv_usec = access->network->current_microseconds;
        }
        seconds = signed_mask((uint32_t)now.tv_sec - (uint32_t)battle->created_time);
        microseconds = signed_mask((uint32_t)now.tv_usec - (uint32_t)battle->created_microseconds);
        round = signed_mask((uint32_t)battle->round - 1u);
        rounds = (double)round * 3.9;
        elapsed = (double)microseconds / 1000000.0;
        elapsed = elapsed + (double)seconds;
        elapsed = elapsed - rounds;
        if (elapsed > 3.9) continue;
        connection = &access->network->connections[slot];
        connection->battle_fast_count = signed_mask((uint32_t)connection->battle_fast_count + 1u);
        if ((connection->battle_fast_count > 3 || elapsed <= 3.5) && access->network->highspeedblock == 1) {
            connection->session.closing = 1;
            if (owner->work_4148 == 0 && owner->state.cdkey[0] != '\0' && access->network->disable_account != NULL)
                access->network->disable_account(access->network->disable_account_context, owner->state.cdkey);
        }
    }
    return 1;
}

int cg_battle_network_bind_finish(cg_battle_network_context *context, cg_battle_finish_context *finish)
{
    if (!valid_context(context) || finish == NULL || finish->battles != context->battles ||
        finish->count != context->battle_count || finish->actors == NULL || finish->actors->death == NULL ||
        finish->actors->death->characters == NULL ||
        finish->actors->death->characters->characters != context->characters ||
        finish->actors->enemies != context->enemies ||
        (finish->context != NULL && finish->context != context)) return 0;
    finish->speed_check = cg_battle_network_finish_speed;
    finish->context = context;
    return 1;
}

static int encounter_busy(void *context, int character)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return 0;
    return cg_battle_network_text(access, character,
        access->encounter_busy_message == NULL ? "" : access->encounter_busy_message) >= 0;
}

int cg_battle_network_bind_encounter_start(cg_battle_network_context *context,
                                              cg_battle_encounter_start_context *start)
{
    if (!valid_context(context) || context->calculation == NULL || context->calculation->stats == NULL ||
        start == NULL || start->characters != context->characters ||
        (start->context != NULL && start->context != context)) return 0;
    start->recalculate = cg_battle_network_recalculate;
    start->map_updated = cg_battle_network_map_updated;
    start->busy = encounter_busy;
    start->context = context;
    return 1;
}

int cg_battle_network_bind_encounter_success(cg_battle_network_context *context,
                                                cg_battle_encounter_success_context *success)
{
    cg_battle_encounter_presentation_context *presentation;
    cg_battle_runtime *battle;

    if (!valid_context(context) || success == NULL || success->presentation == NULL ||
        (success->context != NULL && success->context != context)) return 0;
    presentation = success->presentation;
    battle = presentation->battle;
    if (battle == NULL || battle->number < 0 || (size_t)battle->number >= context->battle_count ||
        battle != &context->battles[battle->number] || presentation->characters != context->characters ||
        presentation->enemies != context->enemies) return 0;
    success->connected = cg_battle_network_connected;
    success->notify = cg_battle_network_mode;
    success->refresh_image = cg_battle_network_appearance;
    success->clear_effect = cg_battle_network_clear_effect;
    success->entered = cg_battle_network_entered;
    success->context = context;
    if (context->enemies != NULL && context->inventory != NULL)
        success->bind_items = bind_encounter_items;
    return 1;
}

int cg_battle_network_clear_effect(void *context, int character)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return 0;
    return cg_login_network_character_action_event(access->network, access->characters, character, 0, 0);
}

int cg_battle_network_entered(void *context, int character, int battle)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return 0;
    return cg_login_network_character_parameter(access->network, access->characters, character, 40, 1, battle);
}

static int watch_entered(void *context, int character, int battle)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return 0;
    return cg_login_network_character_parameter(access->network, access->characters, character, 42, 1, battle);
}

int cg_battle_network_bind_watch_success(cg_battle_network_context *context,
                                            cg_battle_encounter_success_context *success)
{
    if (!cg_battle_network_bind_encounter_success(context, success)) return 0;
    success->entered = watch_entered;
    return 1;
}

static int duel_entered(void *context, int character, int battle)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return 0;
    return cg_login_network_character_parameter(access->network, access->characters, character, 44, 1, battle);
}

int cg_battle_network_bind_duel_success(cg_battle_network_context *context,
                                           cg_battle_encounter_success_context *success)
{
    if (!cg_battle_network_bind_encounter_success(context, success)) return 0;
    success->entered = duel_entered;
    return 1;
}

int cg_battle_network_watch_ready(void *context, int character, int observed)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    char message[256];
    int written;

    if (!valid_context(access) || observed < 0 || (size_t)observed >= access->battle_count) return -1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL) return -1;
    if (access->messages_enabled) {
        written = snprintf(message, sizeof(message), cg_localized_message_get(access->messages, 0x2a5),
                               owner->state.name);
        if (written < 0 || (size_t)written >= sizeof(message) ||
            cg_battle_network_broadcast(access, observed, message) != 1) return -1;
    }
    return cg_battle_network_scene(access, character, "P|14|40|0|0") == 1 ? 1 : -1;
}

static int watch_failed(void *context, int character)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return -1;
    if (cg_battle_network_text(access, character, cg_localized_message_get(access->messages, 0x2a6)) < 0 ||
        cg_battle_network_mode(access, character, 0, 0) != 1) return -1;
    return 1;
}

int cg_battle_network_bind_watch_create(cg_battle_network_context *context,
                                           cg_battle_watch_create_context *watch)
{
    if (!valid_context(context) || watch == NULL || watch->creation == NULL ||
        watch->creation->battles != context->battles || watch->creation->count != context->battle_count ||
        watch->creation->start == NULL || watch->creation->start->characters != context->characters ||
        (watch->context != NULL && watch->context != context)) return 0;
    watch->failed = watch_failed;
    watch->ready = cg_battle_network_watch_ready;
    watch->context = context;
    return 1;
}

int cg_battle_network_player_primary(void *context, int character, uint32_t flags)
{
    cg_battle_network_context *access = context;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    return cg_login_network_send_status_mask(access->network, slot, signed_mask(flags), access->status);
}

int cg_battle_network_player_secondary(void *context, int character, uint32_t flags)
{
    cg_battle_network_context *access = context;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    return cg_login_network_send_detail_mask(access->network, slot, signed_mask(flags));
}

int cg_battle_network_player_points(void *context, int character)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    char packet[64];
    size_t length;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner->work_4148 != 0) return 1;
    return cg_world_protocol_kg(owner->state.integers[42], packet, sizeof(packet), &length) &&
        cg_login_network_emit(access->network, slot, packet, length);
}

int cg_battle_network_map_updated(void *context, int character)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return 0;
    return cg_login_network_character_refresh(access->network, access->characters, character);
}

int cg_battle_network_level_updated(void *context, int character)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return 0;
    return cg_login_network_level_updated(access->network, access->characters, character);
}

int cg_battle_network_bind_reward_grant(cg_battle_network_context *context,
                                            cg_battle_reward_grant_context *grant)
{
    if (!valid_context(context) || context->skill_view == NULL || context->skill_display == NULL ||
        context->inventory == NULL || grant == NULL || grant->player == NULL || grant->player->credit == NULL ||
        grant->player->credit->characters != context->characters || grant->pet == NULL || grant->pet->credit == NULL ||
        grant->pet->credit->characters != context->characters || grant->tail == NULL || grant->tail->death == NULL ||
        grant->tail->death->characters == NULL || grant->tail->death->characters->characters != context->characters ||
        (grant->context != NULL && grant->context != context)) return 0;
    grant->level_updated = cg_battle_network_level_updated;
    grant->skill_updated = cg_battle_network_skill_updated;
    grant->inventory = cg_battle_network_equipment_slots;
    grant->context = context;
    return 1;
}

int cg_battle_network_reward_message(void *context, int character, int level_up, int32_t value)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    const char *format;
    char message[1024];
    int written;

    if (!valid_context(access)) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL) return 0;
    if (!access->messages_enabled || (owner->state.data_flags & UINT32_C(2)) == 0) return 1;
    format = level_up ? access->level_up_message : access->experience_gained_message;
    written = snprintf(message, sizeof(message), format == NULL ? "" : format, owner->state.name, (int)value);
    if (written < 0 || (size_t)written >= sizeof(message)) return 0;
    return cg_battle_network_text(access, character, message) >= 0;
}

int cg_battle_network_bind_reward_player(cg_battle_network_context *context,
                                             cg_battle_reward_player_context *player)
{
    if (!valid_context(context) || context->calculation == NULL || context->status == NULL ||
        player == NULL || player->credit == NULL || player->credit->characters != context->characters ||
        (player->context != NULL && player->context != context)) return 0;
    player->messages_enabled = context->messages_enabled;
    player->message = cg_battle_network_reward_message;
    player->points_updated = cg_battle_network_player_points;
    player->recalculate = cg_battle_network_recalculate;
    player->primary = cg_battle_network_player_primary;
    player->secondary = cg_battle_network_player_secondary;
    player->map_updated = cg_battle_network_map_updated;
    player->context = context;
    return 1;
}

int cg_battle_network_pet_changed(void *context, int character, int pet_slot, uint32_t flags)
{
    cg_battle_network_context *access = context;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    if (access->status == NULL) return 0;
    return cg_login_network_send_pet_status(access->network, slot, access->network->connections[slot].session.serial,
                pet_slot, signed_mask(flags), access->status->experience,
                access->status->use_custom_experience, access->status->maximum_level);
}

int cg_battle_network_pet_status(void *context, int character, int pet_slot)
{
    cg_battle_network_context *access = context;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    return cg_login_network_send_pet_details(access->network, slot, access->network->connections[slot].session.serial,
                                                pet_slot, -1);
}

int cg_battle_network_reward_result(void *context, int character, const char *text)
{
    cg_battle_network_context *access = context;
    char *packet;
    size_t capacity;
    size_t length;
    int slot;
    int status;

    if (text == NULL) return 0;
    slot = character_slot(access, character);
    if (slot < 0) return slot == -1;
    length = strlen(text);
    if (length > (SIZE_MAX - 8) / 2) return 0;
    capacity = length * 2 + 8;
    packet = malloc(capacity);
    if (packet == NULL) return 0;
    memcpy(packet, "Gn ", 3);
    status = cg_protocol_string_encode(text, packet + 3, capacity - 3);
    if (status) {
        length = strlen(packet);
        memcpy(packet + length, " \n", 3);
        status = cg_login_network_emit(access->network, slot, packet, length + 2);
    }
    free(packet);
    return status;
}

int cg_battle_network_bind_reward_tail(cg_battle_network_context *context,
                                           cg_battle_reward_tail_context *tail)
{
    cg_battle_runtime *battle;

    if (!valid_context(context) || context->inventory == NULL || tail == NULL || tail->death == NULL ||
        tail->death->characters == NULL || tail->death->characters->characters != context->characters ||
        tail->loot == NULL || tail->loot->loot == NULL ||
        tail->loot->loot->characters != tail->death->characters ||
        tail->loot->loot->battle != tail->death->battle ||
        (tail->context != NULL && tail->context != context)) return 0;
    battle = tail->death->battle;
    if (battle == NULL || battle->number < 0 || (size_t)battle->number >= context->battle_count ||
        battle != &context->battles[battle->number]) return 0;
    tail->deliver = cg_battle_network_reward_result;
    tail->inventory = cg_battle_network_equipment_slots;
    tail->context = context;
    return 1;
}

int cg_battle_network_pet_points(void *context, int character, int pet_slot)
{
    cg_battle_network_context *access = context;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    return cg_login_network_send_pet_points(access->network, slot, access->network->connections[slot].session.serial,
                                               pet_slot, 1);
}

int cg_battle_network_pet_reward_message(void *context, int character, int pet_slot, int level_up, int32_t value)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    const char *name;
    const char *format;
    char message[1024];
    int written;

    if (!valid_context(access)) return 0;
    owner = cg_character_pool_get(access->characters, character);
    pet = cg_character_pool_pet(access->characters, character, 0, pet_slot);
    if (owner == NULL || owner->state.integers[0] != 1 || pet == NULL) return 0;
    if (!access->messages_enabled || (owner->state.data_flags & UINT32_C(2)) == 0) return 1;
    name = pet->pet.strings[1][0] != '\0' ? pet->pet.strings[1] : pet->pet.strings[0];
    if (memchr(name, '\0', sizeof(pet->pet.strings[0])) == NULL) return 0;
    format = level_up ? access->level_up_message : access->experience_gained_message;
    written = snprintf(message, sizeof(message), format == NULL ? "" : format, name, (int)value);
    if (written < 0 || (size_t)written >= sizeof(message)) return 0;
    return cg_battle_network_text(access, character, message) >= 0;
}

int cg_battle_network_bind_reward_pet(cg_battle_network_context *context,
                                          cg_battle_reward_pet_context *pet)
{
    if (!valid_context(context) || context->calculation == NULL || context->calculation->stats == NULL ||
        context->status == NULL || context->loyalty == NULL || pet == NULL || pet->credit == NULL ||
        pet->credit->characters != context->characters || pet->skills == NULL || pet->skills->actors == NULL ||
        pet->skills->actors->characters != context->characters ||
        (pet->loyalty != NULL && pet->loyalty != context->loyalty) ||
        (pet->context != NULL && pet->context != context)) return 0;
    pet->loyalty = context->loyalty;
    pet->messages_enabled = context->messages_enabled;
    pet->message = cg_battle_network_pet_reward_message;
    pet->points_updated = cg_battle_network_pet_points;
    pet->recalculate = cg_battle_network_pet_recalculate;
    pet->changed = cg_battle_network_pet_changed;
    pet->details = cg_battle_network_pet_status;
    pet->context = context;
    return 1;
}

int cg_battle_network_equipment_slots(void *context, int character, const int *slots, size_t count)
{
    cg_battle_network_context *access = context;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    return cg_login_network_send_inventory(access->network, slot, access->network->connections[slot].session.serial,
                                            slots, count, access->inventory);
}

int cg_battle_network_equipment_updated(void *context, int character, int item_slot)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_pet_slot *current;
    int slot;
    int i;

    if (!valid_context(access)) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1)
        return cg_battle_network_equipment_slots(context, character, &item_slot, 1);
    pet = cg_character_pool_pet_by_number(access->characters, character);
    if (pet == NULL || pet->pet.fields[0] != 3) return 0;
    slot = character_slot(access, pet->owner_number);
    if (slot < 0) return slot == -1;
    for (i = 0; i < 5; ++i) {
        current = cg_character_pool_pet(access->characters, pet->owner_number, 0, i);
        if (current == NULL || current->number != character) continue;
        return cg_login_network_send_pet_inventory(access->network, slot,
                    access->network->connections[slot].session.serial, i, item_slot, access->inventory);
    }
    return 0;
}

int cg_battle_network_bind_steal(cg_battle_network_context *context,
                                cg_battle_steal_notifications *notifications)
{
    if (!valid_context(context) || notifications == NULL || notifications->chat == NULL ||
        (notifications->context != NULL && notifications->context != context)) return 0;
    notifications->item_updated = cg_battle_network_equipment_updated;
    notifications->context = context;
    return 1;
}

int cg_battle_network_bind_extort(cg_battle_network_context *context, cg_battle_extort_context *extort)
{
    const cg_battle_steal_start_context *start;
    size_t i;

    if (!valid_context(context) || extort == NULL || extort->start == NULL) return 0;
    start = extort->start;
    if (start->loot == NULL || start->loot->characters == NULL || start->loot->battle == NULL ||
        start->loot->characters->characters != context->characters || start->enemies != context->enemies ||
        start->chat == NULL) return 0;
    for (i = 0; i < context->battle_count; ++i) {
        if (start->loot->battle == context->battles + i) break;
    }
    if (i == context->battle_count) return 0;
    if (extort->success == NULL) extort->success = cg_localized_message_get(context->messages, 0x2ef);
    if (extort->missed == NULL) extort->missed = cg_localized_message_get(context->messages, 0x2f0);
    if (extort->blocked == NULL) extort->blocked = cg_localized_message_get(context->messages, 0x2ec);
    if (extort->already == NULL) extort->already = cg_localized_message_get(context->messages, 0x2ed);
    return 1;
}

int cg_battle_network_support_blocked(void *context, int character, cg_battle_output *output)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    char copied[33];

    if (!valid_context(access) || output == NULL) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet != NULL) name = pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(access->enemies, character);
            if (enemy == NULL) return 0;
            name = enemy->state.name;
        }
    }
    memcpy(copied, name, 32);
    copied[32] = '\0';
    return cg_battle_output_append(output, cg_localized_message_get(access->messages, 0x2e4), copied) < 0 ? 0 : 1;
}

static int support_fp(void *context, int character, int32_t *fp)
{
    cg_battle_network_context *access = context;

    return valid_context(access) && cg_battle_enemy_fp_read(access->enemies, character, fp);
}

int cg_battle_network_bind_support(cg_battle_network_context *context, cg_battle_support_context *support)
{
    size_t i;

    if (!valid_context(context) || support == NULL || support->battle == NULL || support->skills == NULL ||
        support->skills->actors == NULL || support->skills->actors->characters != context->characters ||
        support->targets == NULL || support->targets->characters == NULL ||
        support->targets->characters->characters != context->characters || support->output == NULL ||
        (support->context != NULL && support->context != context)) return 0;
    for (i = 0; i < context->battle_count; ++i) {
        if (support->battle == context->battles + i) break;
    }
    if (i == context->battle_count) return 0;
    support->other_fp = support_fp;
    support->blocked = cg_battle_network_support_blocked;
    support->context = context;
    return 1;
}

int cg_battle_network_cure_message(void *context, int battle, int caster, int target,
                                    const cg_battle_cure_result *result)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    char names[2][33];
    char text[256];
    int numbers[2];
    int message;
    int length;
    int i;

    if (!valid_context(access) || result == NULL || battle < 0 || (size_t)battle >= access->battle_count) return 0;
    if (!access->messages_enabled) return 1;
    numbers[0] = caster;
    numbers[1] = target;
    for (i = 0; i < 2; ++i) {
        owner = cg_character_pool_get(access->characters, numbers[i]);
        if (owner != NULL) name = owner->state.name;
        else {
            pet = cg_character_pool_pet_by_number(access->characters, numbers[i]);
            if (pet != NULL) name = pet->pet.strings[0];
            else {
                enemy = cg_battle_enemy_get(access->enemies, numbers[i]);
                if (enemy == NULL) return 0;
                name = enemy->state.name;
            }
        }
        memcpy(names[i], name, 32);
        names[i][32] = '\0';
    }
    message = result->cleared ? 0x2ce :
                result->succeeded && result->flags != UINT32_C(0x10000000) ? 0x2cd : 0x2cf;
    if (result->cleared)
        length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, message), names[0], names[1]);
    else length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, message), names[1]);
    if (length < 0 || (size_t)length >= sizeof(text)) return 0;
    return cg_battle_network_broadcast(access, battle, text) == 1;
}

int cg_battle_network_bind_cure(cg_battle_network_context *context, cg_battle_cure_context *cure)
{
    size_t i;

    if (!valid_context(context) || cure == NULL || cure->command == NULL ||
        cure->command->battle == NULL || cure->command->skills == NULL || cure->command->skills->actors == NULL ||
        cure->command->skills->actors->characters != context->characters || cure->command->targets == NULL ||
        cure->command->targets->characters == NULL ||
        cure->command->targets->characters->characters != context->characters ||
        (cure->context != NULL && cure->context != context)) return 0;
    for (i = 0; i < context->battle_count; ++i) {
        if (cure->command->battle == context->battles + i) break;
    }
    if (i == context->battle_count) return 0;
    cure->message = cg_battle_network_cure_message;
    cure->context = context;
    return 1;
}

int cg_battle_network_reverse_message(void *context, int battle, int character, int enabled)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    char copied[33];
    char text[256];
    int length;

    if (!valid_context(access) || battle < 0 || (size_t)battle >= access->battle_count ||
        (enabled != 0 && enabled != 1)) return 0;
    if (!access->messages_enabled) return 1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet != NULL) name = pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(access->enemies, character);
            if (enemy == NULL) return 0;
            name = enemy->state.name;
        }
    }
    memcpy(copied, name, 32);
    copied[32] = '\0';
    length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, enabled ? 0x2d1 : 0x2d2), copied);
    if (length < 0 || (size_t)length >= sizeof(text)) return 0;
    return cg_battle_network_broadcast(access, battle, text) == 1;
}

int cg_battle_network_bind_reverse(cg_battle_network_context *context, cg_battle_reverse_context *reverse)
{
    size_t i;

    if (!valid_context(context) || reverse == NULL || reverse->command == NULL ||
        reverse->command->battle == NULL || reverse->command->skills == NULL || reverse->command->skills->actors == NULL ||
        reverse->command->skills->actors->characters != context->characters || reverse->command->targets == NULL ||
        reverse->command->targets->characters == NULL ||
        reverse->command->targets->characters->characters != context->characters ||
        (reverse->context != NULL && reverse->context != context)) return 0;
    for (i = 0; i < context->battle_count; ++i) {
        if (reverse->command->battle == context->battles + i) break;
    }
    if (i == context->battle_count) return 0;
    reverse->message = cg_battle_network_reverse_message;
    reverse->context = context;
    return 1;
}

int cg_battle_network_forced_death_message(void *context, int battle, int target, int32_t rate, int succeeded)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    char copied[33];
    char text[256];
    int length;

    if (!valid_context(access) || battle < 0 || (size_t)battle >= access->battle_count ||
        (succeeded != 0 && succeeded != 1)) return 0;
    if (!access->messages_enabled) return 1;
    owner = cg_character_pool_get(access->characters, target);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, target);
        if (pet != NULL) name = pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(access->enemies, target);
            if (enemy == NULL) return 0;
            name = enemy->state.name;
        }
    }
    memcpy(copied, name, 32);
    copied[32] = '\0';
    length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, succeeded ? 0x2dc : 0x2dd),
                        copied, (int)rate);
    if (length < 0 || (size_t)length >= sizeof(text)) return 0;
    return cg_battle_network_broadcast(access, battle, text) == 1;
}

int cg_battle_network_bind_forced_death(cg_battle_network_context *context, cg_battle_forced_death_context *forced)
{
    size_t i;

    if (!valid_context(context) || forced == NULL || forced->command == NULL || forced->command->battle == NULL ||
        forced->command->skills == NULL || forced->command->skills->actors == NULL ||
        forced->command->skills->actors->characters != context->characters || forced->command->targets == NULL ||
        forced->command->targets->characters == NULL ||
        forced->command->targets->characters->characters != context->characters || forced->death == NULL ||
        forced->death->settlement == NULL || forced->death->settlement->enemies != context->enemies ||
        (forced->context != NULL && forced->context != context)) return 0;
    for (i = 0; i < context->battle_count; ++i) {
        if (forced->command->battle == context->battles + i) break;
    }
    if (i == context->battle_count) return 0;
    forced->message = cg_battle_network_forced_death_message;
    forced->context = context;
    return 1;
}

int cg_battle_network_percent_message(void *context, int battle, int character, int32_t amount)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    char copied[33];
    char text[256];
    int length;

    if (!valid_context(access) || battle < 0 || (size_t)battle >= access->battle_count) return 0;
    if (!access->messages_enabled) return 1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet != NULL) name = pet->pet.strings[1][0] == '\0' ? pet->pet.strings[0] : pet->pet.strings[1];
        else {
            enemy = cg_battle_enemy_get(access->enemies, character);
            if (enemy == NULL) return 0;
            name = enemy->state.name;
        }
    }
    memcpy(copied, name, 32);
    copied[32] = '\0';
    length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x2cb), copied, (int)amount);
    if (length < 0 || (size_t)length >= sizeof(text)) return 0;
    return cg_battle_network_broadcast(access, battle, text) == 1;
}

int cg_battle_network_bind_percent(cg_battle_network_context *context, cg_battle_heal_execution_context *heal)
{
    size_t i;

    if (!valid_context(context) || heal == NULL || heal->battle == NULL || heal->skills == NULL ||
        heal->skills->actors == NULL || heal->skills->actors->characters != context->characters ||
        heal->access == NULL || heal->access->characters != context->characters ||
        heal->targets == NULL || heal->targets->characters == NULL ||
        heal->targets->characters->characters != context->characters ||
        (heal->percent_context != NULL && heal->percent_context != context)) return 0;
    for (i = 0; i < context->battle_count; ++i) {
        if (heal->battle == context->battles + i) break;
    }
    if (i == context->battle_count) return 0;
    heal->percent_message = cg_battle_network_percent_message;
    heal->percent_context = context;
    return 1;
}

static int revived_message(void *context, int battle, int character)
{
    cg_battle_network_revive_context *storage = context;
    cg_battle_network_context *access;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    char copied[33];
    char text[256];
    int length;

    if (storage == NULL || !valid_context(storage->network)) return 0;
    access = storage->network;
    if (!access->messages_enabled) return 1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet != NULL) name = pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(access->enemies, character);
            if (enemy == NULL) return 0;
            name = enemy->state.name;
        }
    }
    memcpy(copied, name, 32);
    copied[32] = '\0';
    length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x2d0), copied);
    if (length < 0 || (size_t)length >= sizeof(text)) return 0;
    cg_battle_network_broadcast(access, battle, text);
    return 1;
}

static int revived_soul(void *context, int character)
{
    cg_battle_network_revive_context *storage = context;
    cg_battle_output *output;
    cg_character_runtime *owner;
    char name[33];
    char text[256];

    if (storage == NULL || !valid_context(storage->network) || storage->chat == NULL) return 0;
    output = storage->chat->deferred != NULL ? storage->chat->deferred : storage->chat;
    owner = cg_character_pool_get(storage->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    memcpy(name, owner->state.name, 32);
    name[32] = '\0';
    if (snprintf(text, sizeof(text), cg_localized_message_get(storage->network->messages, 0x2e3), name) < 0)
        return 0;
    return cg_battle_output_append_text(output, "CHT|14|4|3|0|") >= 0 &&
           cg_battle_output_append_text(output, text) >= 0;
}

int cg_battle_network_bind_revive(cg_battle_network_context *context,
                                    cg_battle_network_revive_context *storage, cg_battle_output *chat,
                                    cg_battle_revive_context *revive)
{
    size_t i;

    if (!valid_context(context) || storage == NULL || chat == NULL || revive == NULL || revive->command == NULL ||
        revive->command->battle == NULL || revive->command->skills == NULL || revive->command->skills->actors == NULL ||
        revive->command->skills->actors->characters != context->characters || revive->command->targets == NULL ||
        revive->command->targets->characters == NULL ||
        revive->command->targets->characters->characters != context->characters || revive->enemies != context->enemies ||
        (revive->context != NULL && revive->context != storage)) return 0;
    for (i = 0; i < context->battle_count; ++i) {
        if (revive->command->battle == context->battles + i) break;
    }
    if (i == context->battle_count) return 0;
    storage->network = context;
    storage->chat = chat;
    revive->revived = revived_message;
    revive->soul_restored = revived_soul;
    revive->context = storage;
    return 1;
}

int cg_battle_network_bind_gold(cg_battle_network_context *context,
                                cg_battle_gold_hit_notifications *notifications)
{
    if (!valid_context(context) || context->status == NULL || notifications == NULL ||
        notifications->chat == NULL || (notifications->context != NULL && notifications->context != context))
        return 0;
    if (notifications->lost == NULL) notifications->lost = cg_localized_message_get(context->messages, 0x2df);
    if (notifications->unchanged == NULL) notifications->unchanged = cg_localized_message_get(context->messages, 0x2e1);
    notifications->updated = cg_battle_network_player_primary;
    notifications->context = context;
    return 1;
}

int cg_battle_network_experience_hit(cg_battle_network_context *context, int battle,
                                    const cg_battle_experience_hit_result *result, cg_battle_output *chat)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *source;
    char name[33];
    char message[512];
    char fragment[256];

    if (!valid_context(context) || result == NULL || chat == NULL) return -1;
    owner = cg_character_pool_get(context->characters, result->target);
    if (owner != NULL && owner->state.integers[0] == 1) source = owner->state.name;
    else {
        owner = NULL;
        pet = cg_character_pool_pet_by_number(context->characters, result->target);
        if (pet != NULL && pet->pet.fields[0] == 3) source = pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(context->enemies, result->target);
            if (enemy == NULL) return -1;
            source = enemy->state.name;
        }
    }
    memcpy(name, source, 32);
    name[32] = '\0';
    if (context->messages_enabled) {
        if (snprintf(message, sizeof(message), cg_localized_message_get(context->messages, 0x2e0),
                        name, result->amount) < 0 ||
            cg_battle_network_broadcast(context, battle, message) != 1) return -1;
    }
    if (snprintf(message, sizeof(message), cg_localized_message_get(context->messages,
                    result->amount > 0 ? 0x2e0 : 0x2e1), name, result->amount) < 0 ||
        snprintf(fragment, sizeof(fragment), "CHT|14|%X|3|0|%s", 4u, message) < 0) return -1;
    if (result->amount > 0 && owner != NULL &&
        cg_battle_network_player_primary(context, result->target, UINT32_C(0x2000)) != 1) return -1;
    return cg_battle_output_append_text(chat->deferred != NULL ? chat->deferred : chat, fragment) < 0 ? -1 : 1;
}

static int experience_hit(void *context, int battle, const cg_battle_experience_hit_result *result)
{
    cg_battle_network_context *access = context;

    if (access == NULL) return -1;
    return cg_battle_network_experience_hit(access, battle, result, access->experience_chat);
}

int cg_battle_network_bind_experience(cg_battle_network_context *context,
                                    cg_battle_experience_execution_context *execution, cg_battle_output *chat)
{
    const cg_battle_physical_actor_context *actors;

    if (!valid_context(context) || execution == NULL || execution->calculation == NULL || chat == NULL ||
        (execution->context != NULL && execution->context != context)) return 0;
    actors = execution->calculation->actors;
    if (actors == NULL || actors->skills == NULL || actors->skills->actors == NULL ||
        actors->skills->actors->characters != context->characters || actors->enemies != context->enemies)
        return 0;
    context->experience_chat = chat;
    execution->notify = experience_hit;
    execution->context = context;
    return 1;
}

static void riding_recalculate(void *context, cg_character_runtime *owner)
{
    cg_battle_network_riding_experience_context *access = context;

    if (access != NULL && owner != NULL) cg_battle_network_recalculate(access->network, owner->number);
}

static void riding_primary(void *context, cg_character_runtime *owner, uint32_t flags)
{
    cg_battle_network_riding_experience_context *access = context;

    if (access != NULL && owner != NULL) cg_battle_network_player_primary(access->network, owner->number, flags);
}

static void riding_parameters(void *context, cg_character_runtime *owner)
{
    cg_battle_network_riding_experience_context *access = context;

    if (access != NULL && owner != NULL)
        cg_battle_network_player_secondary(access->network, owner->number, UINT32_C(0x800));
}

static void riding_skill_levels(void *context, cg_character_runtime *owner, int slot)
{
    cg_battle_network_riding_experience_context *access = context;

    if (access != NULL && owner != NULL) cg_battle_network_skill_updated(access->network, owner->number, slot);
}

static void riding_skill_summary(void *context, cg_character_runtime *owner, int slot)
{
    cg_battle_network_riding_experience_context *access = context;

    if (access != NULL && access->updates != NULL && owner != NULL)
        cg_battle_network_skill_summary(access->network, owner->number, slot, access->updates->experience);
}

int cg_battle_network_skill_summary(void *context, int character, int slot, const cg_skill_exp_table *experience)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_world_skill_summary summary;
    char packet[1024];
    size_t length;

    if (!valid_context(access) || access->skill_view == NULL || experience == NULL || slot < 0) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 || (size_t)slot >= owner->skill_count ||
        owner->skills == NULL || !cg_character_skill_summary_view(&owner->state, &owner->skills[slot],
            access->skill_view->skills, access->skill_view->jobs, experience, &summary)) return 0;
    summary.slot = slot;
    return cg_world_protocol_skill_summary(&summary, 1, packet, sizeof(packet), &length) &&
        emit_character_packet(access, character, packet, length);
}

static int skill_experience_recipe(void *context, cg_character_runtime *owner, int id)
{
    cg_battle_network_skill_experience_context *access = context;

    return access->extended_recipe != NULL && access->extended_recipe(access->recipe_context, owner, id) == 1;
}

static int skill_experience_techs(void *context, cg_character_runtime *owner, int slot)
{
    cg_battle_network_skill_experience_context *access = context;

    cg_battle_network_skill_updated(access->network, owner->number, slot);
    return 1;
}

static int skill_experience_updated(void *context, cg_character_runtime *owner, int slot, int level_changed)
{
    cg_battle_network_skill_experience_context *access = context;
    const cg_battle_skill_context *skills;

    if (access == NULL || access->experience == NULL || owner == NULL) return 0;
    cg_battle_network_skill_summary(access->network, owner->number, slot, access->experience->experience);
    if (!level_changed) return 1;
    skills = access->experience->skills;
    if (!cg_character_pool_refresh_skill_techs(access->network->characters, owner->number,
            skills->skills, skills->jobs, skills->techs, skill_experience_recipe, skill_experience_techs, access)) return 0;
    cg_battle_network_skill_updated(access->network, owner->number, slot);
    return 1;
}

int cg_battle_network_bind_skill_experience(cg_battle_network_context *context,
                                               cg_battle_network_skill_experience_context *storage,
                                               cg_battle_skill_experience_context *experience)
{
    if (!valid_context(context) || storage == NULL || experience == NULL || experience->skills == NULL ||
        experience->experience == NULL || experience->skills->actors == NULL || context->skill_view == NULL ||
        context->skill_display == NULL || experience->skills->actors->characters != context->characters ||
        experience->skills->skills != context->skill_view->skills ||
        experience->skills->jobs != context->skill_view->jobs || experience->skills->techs != context->skill_view->techs ||
        (storage->network != NULL && storage->network != context) ||
        (storage->experience != NULL && storage->experience != experience) ||
        (experience->notify_context != NULL && experience->notify_context != storage) ||
        (experience->notify_updated != NULL && experience->notify_updated != skill_experience_updated)) return 0;
    storage->network = context;
    storage->experience = experience;
    experience->notify_updated = skill_experience_updated;
    experience->notify_context = storage;
    if (experience->passive_gained == NULL && experience->passive_context == NULL)
        cg_battle_network_bind_passive_experience(context, experience);
    return 1;
}

int cg_battle_network_bind_riding_experience(cg_battle_network_context *context,
                                               cg_battle_network_riding_experience_context *storage,
                                               cg_character_judge_execution_context *updates)
{
    if (!valid_context(context) || storage == NULL || updates == NULL || updates->prepare == NULL ||
        updates->experience == NULL || context->calculation == NULL || context->status == NULL ||
        context->skill_view == NULL || context->skill_display == NULL ||
        updates->prepare->skills != context->skill_view->skills || updates->prepare->jobs != context->skill_view->jobs ||
        (updates->context != NULL && updates->context != storage) ||
        (storage->network != NULL && storage->network != context) ||
        (storage->updates != NULL && storage->updates != updates)) return 0;
    storage->network = context;
    storage->updates = updates;
    updates->recalculate = riding_recalculate;
    updates->owner_updated = riding_primary;
    updates->parameters_updated = riding_parameters;
    updates->skill_levels_updated = riding_skill_levels;
    updates->skill_updated = riding_skill_summary;
    updates->context = storage;
    return 1;
}

int cg_battle_network_skill_updated(void *context, int character, int skill_slot)
{
    cg_battle_network_context *access = context;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    return cg_login_network_send_skill(access->network, slot, access->network->connections[slot].session.serial,
                                        skill_slot, access->skill_view, access->skill_display);
}

int cg_battle_network_pet_recalculate(void *context, int character, int pet_slot)
{
    cg_battle_network_context *access = context;
    const cg_character_login_calculation_context *calculation;

    if (!valid_context(access) || access->calculation == NULL || access->loyalty == NULL) return 0;
    calculation = access->calculation;
    return cg_character_pool_recalculate_pet(access->characters, character, pet_slot, calculation->stats,
                calculation->suits, calculation->limits, access->loyalty, calculation->riding_options);
}

int cg_battle_network_recalculate(void *context, int character)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_pet_slot *current;
    cg_battle_enemy *enemy;
    int slot;

    if (!valid_context(access) || access->calculation == NULL) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1)
        return cg_character_pool_recalculate_login(access->characters, character, access->calculation);
    pet = cg_character_pool_pet_by_number(access->characters, character);
    if (pet == NULL || pet->pet.fields[0] != 3) {
        enemy = cg_battle_enemy_get(access->enemies, character);
        return enemy == NULL ? 0 : cg_battle_enemy_recalculate(enemy, access->calculation->stats);
    }
    for (slot = 0; slot < 5; ++slot) {
        current = cg_character_pool_pet(access->characters, pet->owner_number, 0, slot);
        if (current == NULL || current->number != character) continue;
        return cg_battle_network_pet_recalculate(context, pet->owner_number, slot);
    }
    return 0;
}

static int equipment_primary(void *context, int character, int flags)
{
    return cg_battle_network_player_primary(context, character, (uint32_t)flags);
}

static int equipment_secondary(void *context, int character, int flags)
{
    return cg_battle_network_player_secondary(context, character, (uint32_t)flags);
}

int cg_battle_network_bind_equipment_removal(cg_battle_network_context *context,
                                                const cg_battle_skill_context *skills,
                                                cg_battle_equipment_removal_context *removal)
{
    cg_item_pool *items;

    if (!valid_context(context) || skills == NULL || skills->actors == NULL || removal == NULL ||
        skills->actors->characters != context->characters || context->calculation == NULL ||
        context->calculation->stats == NULL || context->status == NULL || context->inventory == NULL ||
        (removal->context != NULL && removal->context != context) ||
        (removal->skills != NULL && removal->skills != skills)) return 0;
    items = cg_character_pool_items(context->characters);
    if (items == NULL || (removal->items != NULL && removal->items != items) ||
        (removal->enemies != NULL && removal->enemies != context->enemies)) return 0;
    removal->skills = skills;
    removal->updated = cg_battle_network_equipment_updated;
    removal->recalculate = cg_battle_network_recalculate;
    removal->player_primary = equipment_primary;
    removal->player_secondary = equipment_secondary;
    removal->pet_changed = cg_battle_network_pet_changed;
    removal->pet_status = cg_battle_network_pet_status;
    removal->enemies = context->enemies;
    removal->items = items;
    removal->context = context;
    return 1;
}

static int soul_lost(void *context, int character)
{
    static const char prefix[] = "CHT|14|4|3|60|";
    cg_battle_network_context *access = context;
    cg_battle_output *output;
    cg_character_runtime *owner;
    char name[33];
    char message[256];
    int length;

    if (!valid_context(access) || access->death_snapshot == NULL || access->death_snapshot->output == NULL) return 0;
    output = access->death_snapshot->output;
    if (output->deferred != NULL) output = output->deferred;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    memcpy(name, owner->state.name, 32);
    name[32] = '\0';
    memcpy(message, prefix, sizeof(prefix) - 1);
    length = snprintf(message + sizeof(prefix) - 1, sizeof(message) - sizeof(prefix) + 1,
                      cg_localized_message_get(access->messages, 0x2e2), name);
    if (length < 0) return 0;
    return cg_battle_output_append_text(output, message) >= 0;
}

static int death_snapshot(void *context, int character)
{
    cg_battle_network_context *access = context;
    cg_battle_equipment_snapshot_context snapshot;

    if (!valid_context(access) || access->death_snapshot == NULL) return 0;
    snapshot = *access->death_snapshot;
    if (snapshot.output != NULL && snapshot.output->deferred != NULL) snapshot.output = snapshot.output->deferred;
    return cg_battle_equipment_death_snapshot(character, &snapshot) == 1;
}

int cg_battle_network_bind_normal_death(cg_battle_network_context *context,
                                        cg_battle_normal_death_notifications *notifications)
{
    if (!valid_context(context) || notifications == NULL || context->death_snapshot == NULL ||
        context->death_snapshot->characters == NULL || context->death_snapshot->roster == NULL ||
        context->death_snapshot->characters->characters != context->characters ||
        context->death_snapshot->output == NULL || context->calculation == NULL ||
        (notifications->context != NULL && notifications->context != context)) return 0;
    notifications->soul_lost = soul_lost;
    notifications->recalculate = cg_battle_network_recalculate;
    notifications->snapshot = death_snapshot;
    notifications->context = context;
    return 1;
}

int cg_battle_network_appearance(void *context, int character)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return 0;
    if (access->appearance_types != NULL) {
        if (access->appearance_types->characters != access->characters ||
            access->appearance_types->enemies != access->enemies) return 0;
        return cg_battle_equipment_refresh_image(character, access->appearance_types);
    }
    return cg_character_pool_refresh_image(access->characters, character, NULL);
}

int cg_battle_network_bind_magic_death(cg_battle_network_context *context,
                                        cg_battle_magic_death_notifications *notifications)
{
    if (!valid_context(context) || notifications == NULL || context->status == NULL ||
        (notifications->context != NULL && notifications->context != context)) return 0;
    notifications->appearance = cg_battle_network_appearance;
    notifications->pet_changed = cg_battle_network_pet_changed;
    notifications->context = context;
    return 1;
}

static int fever_packet(cg_battle_network_context *context, cg_character_runtime *owner, int active)
{
    char packet[64];
    size_t length;

    if (owner->work_4148 != 0 || owner->work_698 != 0) return 1;
    if (!cg_world_protocol_fever(owner->state.integers[257], active, packet, sizeof(packet), &length)) return 0;
    return emit_character_packet(context, owner->number, packet, length);
}

int cg_battle_network_fever_updated(void *context, int character, int active)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;

    if (!valid_context(access)) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    return fever_packet(access, owner, active);
}

int cg_battle_network_check_fever(void *context, int character)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    int32_t previous;
    int active;

    if (!valid_context(access)) return -1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    previous = owner->fever_deadline;
    if (!cg_character_login_fever(&owner->state, (uint32_t)access->network->current_time,
        access->maximum_fever_hours, 0, &owner->fever_deadline, &active)) return -1;
    if (previous != 0 && owner->fever_deadline == 0 && !fever_packet(access, owner, 0)) return -1;
    return active;
}

int cg_battle_network_return_fever(void *opaque, int character)
{
    cg_battle_network_context *context = opaque;
    cg_character_runtime *owner;
    int slot;
    int active;

    if (!valid_context(context)) return 0;
    owner = cg_character_pool_get(context->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (owner->work_4148 != 0 || owner->work_698 != 0) return 1;
    slot = character_slot(context, character);
    if (slot < 0) return slot == -1;
    active = cg_battle_network_check_fever(context, character);
    return active >= 0 && fever_packet(context, owner, active);
}

int cg_battle_network_bind_rewards(cg_battle_network_context *context, cg_battle_reward_context *rewards)
{
    cg_battle_runtime *battle;

    if (!valid_context(context) || rewards == NULL || rewards->death == NULL ||
        rewards->death->characters == NULL || rewards->death->characters->characters != context->characters ||
        (rewards->context != NULL && rewards->context != context)) return 0;
    battle = rewards->death->battle;
    if (battle == NULL || battle->number < 0 || (size_t)battle->number >= context->battle_count ||
        battle != &context->battles[battle->number]) return 0;
    rewards->fever = cg_battle_network_check_fever;
    rewards->context = context;
    return 1;
}

int cg_battle_network_reward_debug(void *context, int owner, int character, int32_t original, int32_t credited)
{
    cg_battle_network_context *access = context;
    cg_character_pet_slot *pet;
    const char *name;
    char message[256];
    int written;

    if (!valid_context(access)) return 0;
    if (owner == character) {
        written = snprintf(message, sizeof(message), cg_localized_message_get(access->messages, 0x767),
                            (int)original, (int)credited);
    } else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet == NULL || pet->pet.fields[0] != 3) return 0;
        name = pet->pet.strings[1][0] != '\0' ? pet->pet.strings[1] : pet->pet.strings[0];
        if (memchr(name, '\0', sizeof(pet->pet.strings[0])) == NULL) return 0;
        written = snprintf(message, sizeof(message), cg_localized_message_get(access->messages, 0x768),
                            name, (int)original, (int)credited);
    }
    if (written < 0 || (size_t)written >= sizeof(message)) return 0;
    return cg_battle_network_text(access, owner, message) >= 0;
}

int cg_battle_network_bind_reward_credit(cg_battle_network_context *context,
                                             cg_battle_reward_credit_context *credit)
{
    if (!valid_context(context) || credit == NULL || credit->characters != context->characters ||
        (credit->context != NULL && credit->context != context)) return 0;
    credit->debug = cg_battle_network_reward_debug;
    credit->context = context;
    return 1;
}

static int action_fever_expired(void *context, int character)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;

    if (!valid_context(access)) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 1;
    return fever_packet(access, owner, 0);
}

int cg_battle_network_bind_action_fever(cg_battle_network_context *context, cg_battle_action_fever_context *fever)
{
    if (!valid_context(context) || fever == NULL || fever->action == NULL || fever->action->targets == NULL ||
        fever->action->targets->characters == NULL || fever->action->targets->actors == NULL ||
        fever->action->targets->characters->characters != context->characters ||
        fever->action->targets->actors->characters != context->characters || fever->enemies != context->enemies ||
        (fever->context != NULL && fever->context != context)) return 0;
    fever->current_time = (uint32_t)context->network->current_time;
    fever->maximum_hours = context->maximum_fever_hours;
    fever->expired = action_fever_expired;
    fever->context = context;
    return 1;
}

int cg_battle_network_bind_action_treatment(cg_battle_network_context *context,
                                             cg_battle_action_treatment_context *treatment)
{
    const cg_battle_action_fever_context *fever;

    if (!valid_context(context) || treatment == NULL || treatment->fever == NULL ||
        (treatment->context != NULL && treatment->context != context)) return 0;
    fever = treatment->fever;
    if (fever->action == NULL || fever->action->targets == NULL ||
        fever->action->targets->characters == NULL || fever->action->targets->actors == NULL ||
        fever->action->targets->characters->characters != context->characters ||
        fever->action->targets->actors->characters != context->characters || fever->enemies != context->enemies) return 0;
    treatment->appearance = cg_battle_network_appearance;
    treatment->context = context;
    return 1;
}

int cg_battle_network_bind_duel_entry(cg_battle_network_context *context, int battle_type,
                                        cg_battle_duel_entry_context *entry)
{
    cg_battle_duel_entry_context pending = {0};

    if (!valid_context(context) || context->status == NULL || entry == NULL) return 0;
    pending.battle_type = battle_type;
    pending.current_time = (uint32_t)context->network->current_time;
    pending.maximum_fever_hours = context->maximum_fever_hours;
    pending.fever_updated = cg_battle_network_fever_updated;
    pending.player_updated = cg_battle_network_player_primary;
    pending.pet_updated = cg_battle_network_pet_changed;
    pending.context = context;
    *entry = pending;
    return 1;
}

int cg_battle_network_resume_fever(void *context, int character)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    int32_t previous;
    int active;

    if (!valid_context(access)) return 0;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    previous = owner->fever_deadline;
    if (!cg_character_login_fever(&owner->state, (uint32_t)access->network->current_time,
                                    access->maximum_fever_hours, 0, &owner->fever_deadline, &active)) return 0;
    if (previous != 0 && owner->fever_deadline == 0 && !fever_packet(access, owner, 0)) return 0;
    if (active || owner->state.integers[257] <= 0) return 1;
    if (!cg_character_login_fever(&owner->state, (uint32_t)access->network->current_time,
                                    access->maximum_fever_hours, 1, &owner->fever_deadline, &active)) return 0;
    return !active || fever_packet(access, owner, 1);
}

int cg_battle_network_bind_exit_notifications(cg_battle_network_context *context, cg_battle_exit_context *exit)
{
    if (!valid_context(context) || context->status == NULL || context->inventory == NULL ||
        context->skill_view == NULL || context->skill_display == NULL || context->calculation == NULL ||
        context->loyalty == NULL || exit == NULL || exit->death == NULL ||
        exit->death->characters == NULL || exit->death->characters->characters != context->characters ||
        (exit->context != NULL && exit->context != context)) return 0;
    exit->player_primary = cg_battle_network_player_primary;
    exit->player_secondary = cg_battle_network_player_secondary;
    exit->pet_changed = cg_battle_network_pet_changed;
    exit->pet_status = cg_battle_network_pet_status;
    exit->client_flags = cg_battle_network_exit_flags;
    exit->position = cg_battle_network_exit_position;
    exit->equipment_updated = cg_battle_network_equipment_updated;
    exit->equipment_slots = cg_battle_network_equipment_slots;
    exit->skill_updated = cg_battle_network_skill_updated;
    exit->recalculate = cg_battle_network_recalculate;
    exit->pet_recalculate = cg_battle_network_pet_recalculate;
    exit->resume_fever = cg_battle_network_resume_fever;
    exit->calculation = context->calculation;
    exit->mount = context->mount;
    exit->dismount = context->dismount;
    exit->context = context;
    return 1;
}

int cg_battle_network_broadcast(cg_battle_network_context *context, int battle, const char *message)
{
    cg_character_runtime *owner;
    int number;
    int side;
    int slot;

    if (!valid_context(context) || message == NULL || battle < 0 || (size_t)battle >= context->battle_count)
        return -1;
    if (!context->messages_enabled) return 1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            number = context->battles[battle].roster.entries[side][slot].character;
            owner = cg_character_pool_get(context->characters, number);
            if (owner == NULL || owner->state.integers[0] != 1 || (owner->state.data_flags & 2u) == 0) continue;
            cg_battle_network_text(context, number, message);
        }
    }
    return 1;
}

void cg_battle_network_timeout_notice(void *context, int battle)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access) || !access->messages_enabled) return;
    cg_battle_network_broadcast(access, battle,
        access->timeout_battle_message == NULL ?
            cg_localized_message_get(access->messages, 645) : access->timeout_battle_message);
}

static int counter_name_stat(cg_battle_network_context *context, int number, int stat, int32_t *value, char out[33])
{
    cg_character_runtime *owner = cg_character_pool_get(context->characters, number);
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;

    if (owner != NULL) {
        name = owner->state.name;
        *value = owner->status.values[stat];
    }
    else {
        pet = cg_character_pool_pet_by_number(context->characters, number);
        if (pet != NULL) {
            name = pet->pet.strings[1][0] != '\0' ? pet->pet.strings[1] : pet->pet.strings[0];
            *value = pet->status.values[stat];
        }
        else {
            enemy = cg_battle_enemy_get(context->enemies, number);
            if (enemy == NULL) return 0;
            name = enemy->state.name;
            *value = enemy->status.values[stat];
        }
    }
    memcpy(out, name, 32);
    out[32] = '\0';
    return 1;
}

int cg_battle_network_physical_message(void *context, int battle, const cg_battle_physical_hit_result *hit)
{
    cg_battle_network_context *access = context;
    const cg_battle_hit_actor *victim;
    const cg_battle_hit_actor *source;
    char source_name[33];
    char victim_name[33];
    char text[512];
    int32_t attack;
    int32_t defense;
    int message;
    int length;

    if (!valid_context(access) || hit == NULL || hit->hit_result < 0 || battle < 0 ||
        (size_t)battle >= access->battle_count || hit->resolution.outcome < 0 ||
        hit->resolution.outcome > 4) return -1;
    if (!access->messages_enabled || hit->resolution.outcome == 4) return 1;
    victim = hit->resolution.victim;
    if (victim == &hit->attacker) source = &hit->defender;
    else if (victim == &hit->defender) source = &hit->attacker;
    else return -1;
    if (!counter_name_stat(access, source->number, 2, &attack, source_name) ||
        !counter_name_stat(access, victim->number, 3, &defense, victim_name)) return -1;
    message = hit->resolution.outcome == 3 ? 0x282 : hit->resolution.outcome == 1 ? 0x281 : 0x280;
    length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, message),
                        source_name, victim_name, (int)hit->damage, (int)attack, (int)defense,
                        (int)hit->dodge_rate);
    if (length < 0 || (size_t)length >= sizeof(text)) return -1;
    return cg_battle_network_broadcast(access, battle, text);
}

int cg_battle_network_gold_message(void *context, int battle, const cg_battle_gold_execution_result *hit)
{
    cg_battle_physical_hit_result message = {0};
    const cg_battle_strike_actor *victim;

    if (hit == NULL || !hit->performed || !hit->finished) return -1;
    victim = hit->calculated.strike.defender;
    if (victim != &hit->calculated.original.actor && victim != &hit->calculated.covered.actor) return -1;
    message.attacker.number = hit->calculated.attacker.actor.number;
    message.defender.number = victim->number;
    message.damage = hit->classification.display_amount;
    message.dodge_rate = hit->calculated.strike.dodge_rate;
    message.resolution.outcome = hit->calculated.strike.outcome;
    message.resolution.victim = &message.defender;
    return cg_battle_network_physical_message(context, battle, &message);
}

static int escape_item_used(void *context, int character, const cg_character_item *item)
{
    cg_battle_network_context *access = context;
    char name[33];
    char text[256];

    if (!valid_context(access) || item == NULL) return -1;
    memcpy(name, item->strings[1], 32);
    name[32] = '\0';
    if (snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x160), name) < 0) return -1;
    return cg_battle_network_text(access, character, text) < 0 ? -1 : 1;
}

static int escape_skill_message(void *context, int character, const cg_battle_escape_skill_result *skill)
{
    cg_battle_network_escape_context *access = context;
    cg_character_runtime *owner;
    char text[512];

    if (access == NULL || !valid_context(access->network) || access->output == NULL || skill == NULL) return -1;
    owner = cg_character_pool_get(access->network->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if ((owner->other_flags & 1u) == 0) return 1;
    if (cg_battle_output_append(access->output, "CHT|14|%X|3|0|", 4u) < 0) return -1;
    if (snprintf(text, sizeof(text), cg_localized_message_get(access->network->messages, 0x161),
                    skill->grade, skill->rate) < 0) return -1;
    return cg_battle_output_append_text(access->output, text) < 0 ? -1 : 1;
}

int cg_battle_network_bind_escape_decision(cg_battle_network_context *context,
                                            cg_battle_network_escape_context *storage,
                                            cg_battle_escape_decision_context *decision)
{
    if (!valid_context(context) || storage == NULL || decision == NULL || decision->actors == NULL ||
        decision->actors->skills == NULL || decision->actors->skills->actors == NULL ||
        decision->actors->skills->actors->characters != context->characters || decision->output == NULL ||
        (decision->context != NULL && decision->context != storage)) return 0;
    storage->network = context;
    storage->output = decision->output;
    decision->skill_message = escape_skill_message;
    decision->context = storage;
    return 1;
}

static int escape_result_message(void *context, int battle, int character, int success, int32_t rate)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *display_name;
    char name[33];
    char text[512];

    if (!valid_context(access) || battle < 0 || (size_t)battle >= access->battle_count) return -1;
    if (!access->messages_enabled) return 1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1) display_name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet != NULL && pet->pet.fields[0] == 3)
            display_name = pet->pet.strings[1][0] != '\0' ? pet->pet.strings[1] : pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(access->enemies, character);
            if (enemy == NULL) return -1;
            display_name = enemy->state.name;
        }
    }
    memcpy(name, display_name, 32);
    name[32] = '\0';
    if (snprintf(text, sizeof(text), cg_localized_message_get(access->messages, success ? 0x27a : 0x27b),
                    name, rate) < 0) return -1;
    return cg_battle_network_broadcast(access, battle, text);
}

static int escape_experience_gained(void *context, cg_character_runtime *owner,
                                    int32_t battle_total, int32_t skill_total)
{
    cg_battle_network_context *access = context;
    const char *format;
    char name[33];
    char text[256];

    if (!valid_context(access) || owner == NULL || owner->state.integers[0] != 1) return -1;
    if (!access->messages_enabled || (owner->state.data_flags & 2u) == 0) return 1;
    memcpy(name, owner->state.name, 32);
    name[32] = '\0';
    format = access->escape_experience_format == NULL ? "" : access->escape_experience_format;
    if (snprintf(text, sizeof(text), format, name, battle_total, skill_total) < 0) return -1;
    return cg_battle_network_text(access, owner->number, text) < 0 ? -1 : 1;
}

int cg_battle_network_bind_escape_experience(cg_battle_network_context *context,
                                            cg_battle_skill_experience_context *experience)
{
    if (!valid_context(context) || experience == NULL || experience->skills == NULL ||
        experience->skills->actors == NULL || experience->skills->actors->characters != context->characters ||
        (experience->escape_context != NULL && experience->escape_context != context)) return 0;
    experience->escape_gained = escape_experience_gained;
    experience->escape_context = context;
    return 1;
}

static int passive_experience_gained(void *context, cg_character_runtime *owner,
                                     int32_t battle_total, int32_t skill_total)
{
    cg_battle_network_context *access = context;
    const char *format;
    char name[33];
    char text[256];
    int written;

    if (!valid_context(access) || owner == NULL || owner->state.integers[0] != 1) return -1;
    if (!access->messages_enabled || (owner->state.data_flags & UINT32_C(2)) == 0) return 1;
    memcpy(name, owner->state.name, 32);
    name[32] = '\0';
    format = access->passive_experience_format == NULL ? "" : access->passive_experience_format;
    written = snprintf(text, sizeof(text), format, name, (int)battle_total, (int)skill_total);
    if (written < 0 || (size_t)written >= sizeof(text)) return -1;
    return cg_battle_network_text(access, owner->number, text) < 0 ? -1 : 1;
}

int cg_battle_network_bind_passive_experience(cg_battle_network_context *context,
                                             cg_battle_skill_experience_context *experience)
{
    if (!valid_context(context) || experience == NULL || experience->skills == NULL ||
        experience->skills->actors == NULL || experience->skills->actors->characters != context->characters ||
        (experience->passive_context != NULL && experience->passive_context != context)) return 0;
    experience->passive_gained = passive_experience_gained;
    experience->passive_context = context;
    return 1;
}

static int escape_score_updated(void *context, const cg_battle_duel_update *score)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    char packet[64];
    char update[384];
    size_t length;
    int slot;
    int sent;

    if (!valid_context(access) || score == NULL) return -1;
    owner = cg_character_pool_get(access->characters, score->character);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        !cg_world_protocol_duel_score(score->change, score->total, packet, sizeof(packet), &length)) return -1;
    slot = character_slot(access, owner->number);
    if (slot < -1) return -1;
    sent = slot == -1 || cg_login_network_emit(access->network, slot, packet, length);
    if (access->duel_persist != NULL) {
        int saved = access->duel_persist(access->duel_context, owner);

        return sent == 1 && saved == 1 ? 1 : -1;
    }
    if (slot >= 0 && access->network->upstream_emit != NULL &&
        memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) != NULL &&
        memchr(owner->state.name, '\0', sizeof(owner->state.name)) != NULL &&
        cg_login_protocol_duel_update(owner->state.cdkey, owner->state.integers[49], owner->state.integers[245],
            owner->state.integers[8], owner->state.name, access->network->connections[slot].session.serial,
            owner->map_object, update, sizeof(update), &length)) {
        access->network->upstream_emit(access->network->upstream_context, access->network->upstream_slot,
                                       update, length);
    }
    return 1;
}

int cg_battle_network_bind_settlement(cg_battle_network_context *context,
                                       cg_battle_settlement_context *settlement)
{
    if (!valid_context(context) || settlement == NULL || settlement->death == NULL ||
        settlement->death->characters == NULL ||
        settlement->death->characters->characters != context->characters ||
        settlement->enemies != context->enemies ||
        (settlement->duel_context != NULL && settlement->duel_context != context)) return 0;
    settlement->duel_updated = escape_score_updated;
    settlement->duel_context = context;
    return 1;
}

int cg_battle_network_bind_finish_actor(cg_battle_network_context *context,
                                           cg_battle_finish_actor_context *actor)
{
    cg_battle_runtime *battle;

    if (!valid_context(context) || actor == NULL || actor->death == NULL ||
        actor->death->characters == NULL || actor->death->characters->characters != context->characters ||
        actor->enemies != context->enemies || (actor->context != NULL && actor->context != context)) return 0;
    battle = actor->death->battle;
    if (battle == NULL || battle->number < 0 || (size_t)battle->number >= context->battle_count ||
        battle != &context->battles[battle->number]) return 0;
    actor->duel_updated = escape_score_updated;
    actor->context = context;
    return 1;
}

int cg_battle_network_bind_random_sacrifice(cg_battle_network_context *context,
                                              cg_battle_random_sacrifice_context *sacrifice)
{
    const cg_battle_sacrifice_context *access;

    if (!valid_context(context) || sacrifice == NULL || sacrifice->damage == NULL ||
        sacrifice->damage->sacrifice == NULL ||
        (sacrifice->context != NULL && sacrifice->context != context)) return 0;
    access = sacrifice->damage->sacrifice;
    if (access->command == NULL || access->command->skills == NULL || access->command->skills->actors == NULL ||
        access->command->skills->actors->characters != context->characters || access->death == NULL ||
        access->death->settlement == NULL || access->death->settlement->enemies != context->enemies) return 0;
    sacrifice->score_updated = escape_score_updated;
    sacrifice->context = context;
    return 1;
}

int cg_battle_network_bind_escape_execution(cg_battle_network_context *context,
                                            cg_battle_escape_execution_context *execution)
{
    if (!valid_context(context) || execution == NULL || execution->decision == NULL ||
        execution->decision->actors == NULL || execution->decision->actors->skills == NULL ||
        execution->decision->actors->skills->actors == NULL ||
        execution->decision->actors->skills->actors->characters != context->characters ||
        (execution->context != NULL && execution->context != context)) return 0;
    execution->message = escape_result_message;
    execution->score_updated = escape_score_updated;
    execution->context = context;
    return 1;
}

int cg_battle_network_bind_escape_item(cg_battle_network_context *context,
                                        cg_battle_escape_item_context *item)
{
    if (!valid_context(context) || item == NULL || item->characters != context->characters ||
        (item->context != NULL && item->context != context)) return 0;
    item->used = escape_item_used;
    item->updated = cg_battle_network_equipment_updated;
    item->context = context;
    return 1;
}

static int capture_created(void *context, int character, int slot, int target)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    char owner_name[33];
    char target_name[33];
    char text[256];

    if (!valid_context(access)) return -1;
    owner = cg_character_pool_get(access->characters, character);
    pet = cg_character_pool_pet(access->characters, character, 0, slot);
    enemy = cg_battle_enemy_get(access->enemies, target);
    if (owner == NULL || pet == NULL || enemy == NULL || owner->work_69c < 0 ||
        (size_t)owner->work_69c >= access->battle_count) return -1;
    if (access->messages_enabled) {
        memcpy(owner_name, owner->state.name, 32);
        owner_name[32] = '\0';
        memcpy(target_name, enemy->state.name, 32);
        target_name[32] = '\0';
        if (snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x79e),
                        owner_name, target_name) < 0) return -1;
        cg_battle_network_broadcast(access, owner->work_69c, text);
    }
    if (access->capture_audit != NULL) access->capture_audit(access->capture_context, owner, pet);
    return 1;
}

static int capture_creation_failed(void *context, int character)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    char name[33];
    char text[256];

    if (!valid_context(access)) return -1;
    if (!access->messages_enabled) return 1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->work_69c < 0 || (size_t)owner->work_69c >= access->battle_count) return -1;
    memcpy(name, owner->state.name, 32);
    name[32] = '\0';
    if (snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x2db), name) < 0) return -1;
    cg_battle_network_broadcast(access, owner->work_69c, text);
    return 1;
}

static int capture_pet_skills(void *context, int character, int pet_slot)
{
    cg_battle_network_context *access = context;
    int slot = character_slot(access, character);

    if (slot < 0) return slot == -1;
    return cg_login_network_send_pet_skills(access->network, slot, access->network->connections[slot].session.serial,
                                            pet_slot, access->capture_pet_skills);
}

int cg_battle_network_bind_capture(cg_battle_network_context *context,
                                    cg_battle_capture_execution_context *capture)
{
    if (!valid_context(context) || context->status == NULL || context->capture_pet_skills == NULL ||
        capture == NULL || capture->characters == NULL ||
        capture->characters->characters != context->characters || capture->enemies != context->enemies ||
        (capture->context != NULL && capture->context != context)) return 0;
    capture->created = capture_created;
    capture->creation_failed = capture_creation_failed;
    capture->pet_changed = cg_battle_network_pet_changed;
    capture->pet_status = cg_battle_network_pet_status;
    capture->pet_skills = capture_pet_skills;
    capture->context = context;
    return 1;
}

static void capture_item_updated(void *context, cg_character_runtime *owner, int slot, int32_t current_time)
{
    (void)current_time;
    if (owner != NULL) cg_battle_network_equipment_updated(context, owner->number, slot);
}

static void capture_item_deleted(void *context, const cg_character_runtime *owner, int32_t item_id)
{
    cg_battle_network_context *access = context;

    if (valid_context(access) && access->item_deleted != NULL)
        access->item_deleted(access->item_deleted_context, owner, item_id);
}

static void projectile_item_used(void *context, const cg_character_runtime *owner, const cg_character_item *item)
{
    capture_item_deleted(context, owner, item->fields[9] > 1 ? item->fields[0] : -1);
}

static void dummy_item_used(void *context, const cg_character_runtime *owner, const cg_character_item *item)
{
    cg_battle_network_context *access = context;
    char name[33];
    char text[256];

    if (!valid_context(access) || owner == NULL || item == NULL) return;
    memcpy(name, item->strings[1], 32);
    name[32] = '\0';
    if (snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x15f), name) >= 0)
        (void)cg_battle_network_text(access, owner->number, text);
}

int cg_battle_network_bind_dummy_items(cg_battle_network_context *context,
                                      cg_battle_dummy_context *dummy,
                                      cg_character_item_consumption_context *storage)
{
    if (!valid_context(context) || dummy == NULL || storage == NULL ||
        dummy->characters != context->characters || cg_character_pool_items(context->characters) == NULL) return 0;
    memset(storage, 0, sizeof(*storage));
    storage->used = dummy_item_used;
    storage->updated = capture_item_updated;
    storage->context = context;
    dummy->consumption = storage;
    return 1;
}

int cg_battle_network_bind_protection_items(cg_battle_network_context *context,
                                               cg_battle_equipment_protection_context *protection,
                                               cg_character_item_consumption_context *storage)
{
    if (!valid_context(context) || protection == NULL || storage == NULL || context->inventory == NULL ||
        protection->characters != context->characters || protection->output == NULL || protection->maximum_items < 0 ||
        cg_character_pool_items(context->characters) == NULL) return 0;
    memset(storage, 0, sizeof(*storage));
    storage->updated = capture_item_updated;
    storage->context = context;
    protection->consumption = storage;
    return 1;
}

int cg_battle_network_bind_projectile_items(cg_battle_network_context *context,
                                            cg_battle_item_command_context *item,
                                            cg_character_item_consumption_context *storage)
{
    if (!valid_context(context) || item == NULL || storage == NULL || item->actors == NULL ||
        item->actors->characters != context->characters ||
        cg_character_pool_items(context->characters) == NULL) return 0;
    memset(storage, 0, sizeof(*storage));
    storage->used = projectile_item_used;
    storage->updated = capture_item_updated;
    storage->context = context;
    item->projectile_consumption = storage;
    return 1;
}

int cg_battle_network_bind_capture_items(cg_battle_network_context *context,
                                        cg_battle_capture_context *capture,
                                        cg_character_item_consumption_context *storage)
{
    if (!valid_context(context) || capture == NULL || storage == NULL ||
        cg_character_pool_items(context->characters) == NULL) return 0;
    memset(storage, 0, sizeof(*storage));
    storage->updated = capture_item_updated;
    storage->context = context;
    capture->consumption = storage;
    capture->card_deleted = capture_item_deleted;
    capture->card_deleted_context = context;
    return 1;
}

static int equipment_change_message(void *context, int battle, int character)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    char name[33];
    char text[1024];

    if (!valid_context(access) || battle < 0 || (size_t)battle >= access->battle_count) return -1;
    if (!access->messages_enabled) return 1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    memcpy(name, owner->state.name, 32);
    name[32] = '\0';
    if (snprintf(text, sizeof(text), cg_localized_message_get(access->messages, 0x2b6), name) < 0) return -1;
    return cg_battle_network_broadcast(access, battle, text);
}

int cg_battle_network_bind_equipment_change(cg_battle_network_context *context,
                                            cg_battle_equipment_change_context *change)
{
    if (!valid_context(context) || change == NULL || change->characters != context->characters ||
        (change->context != NULL && change->context != context)) return 0;
    change->message = equipment_change_message;
    change->updated = cg_battle_network_equipment_updated;
    change->context = context;
    return 1;
}

int cg_battle_network_bind_gold_hit(cg_battle_network_context *context, cg_battle_gold_finish_context *hit)
{
    const cg_battle_physical_actor_context *actors;
    int battle;

    if (!valid_context(context) || hit == NULL || hit->hit == NULL || hit->hit->calculation == NULL ||
        (hit->context != NULL && hit->context != context)) return 0;
    actors = hit->hit->calculation->actors;
    if (actors == NULL || actors->battle == NULL || actors->skills == NULL || actors->skills->actors == NULL ||
        actors->skills->actors->characters != context->characters || actors->enemies != context->enemies) return 0;
    battle = actors->battle->number;
    if (battle < 0 || (size_t)battle >= context->battle_count || &context->battles[battle] != actors->battle) return 0;
    hit->message = cg_battle_network_gold_message;
    hit->context = context;
    return 1;
}

int cg_battle_network_bind_physical_hit(cg_battle_network_context *context,
                                        cg_battle_physical_hit_execution_context *hit)
{
    const cg_battle_physical_actor_context *actors;
    int battle;

    if (!valid_context(context) || hit == NULL || hit->calculation == NULL ||
        (hit->context != NULL && hit->context != context)) return 0;
    actors = hit->calculation->actors;
    if (actors == NULL || actors->battle == NULL || actors->skills == NULL || actors->skills->actors == NULL ||
        actors->skills->actors->characters != context->characters || actors->enemies != context->enemies) return 0;
    battle = actors->battle->number;
    if (battle < 0 || (size_t)battle >= context->battle_count || &context->battles[battle] != actors->battle) return 0;
    hit->message = cg_battle_network_physical_message;
    hit->context = context;
    return 1;
}

static int counter_message(void *context, const cg_battle_physical_counter_trigger_result *trigger,
                            const cg_battle_physical_hit_result *hit, char *text, size_t capacity)
{
    cg_battle_network_context *access = context;
    const cg_battle_hit_actor *victim;
    const char *format;
    char source_name[33];
    char victim_name[33];
    int32_t rate;
    int32_t attack;
    int32_t defense;
    int length;

    if (!valid_context(access) || trigger == NULL || hit == NULL || text == NULL || capacity == 0) return 0;
    victim = hit->resolution.victim;
    if ((victim != &hit->attacker && victim != &hit->defender) ||
        !counter_name_stat(access, hit->attacker.number, 2, &attack, source_name) ||
        !counter_name_stat(access, victim->number, 3, &defense, victim_name)) return 0;
    rate = hit->attacker.kind == 1 || trigger->against_steal ? 0 : trigger->rate;
    switch (hit->resolution.outcome) {
    case 3:
        format = access->counter_miss == NULL ? "" : access->counter_miss;
        length = snprintf(text, capacity, format, source_name, (int)rate, victim_name, (int)hit->dodge_rate);
        break;
    case 4:
        format = access->counter_guard == NULL ? "" : access->counter_guard;
        length = snprintf(text, capacity, format, source_name, victim_name);
        break;
    default:
        format = hit->resolution.outcome == 1 ? access->counter_critical : access->counter_normal;
        if (format == NULL) format = "";
        length = snprintf(text, capacity, format, source_name, (int)rate, (int)hit->damage,
                            (int)attack, (int)defense, (int)hit->dodge_rate);
        break;
    }
    return length >= 0 && (size_t)length < capacity;
}

static int counter_broadcast(void *context, int battle, const char *text)
{
    return cg_battle_network_broadcast(context, battle, text);
}

static int combination_start_message(void *context, int battle)
{
    cg_battle_network_context *access = context;

    if (!valid_context(access)) return -1;
    return cg_battle_network_broadcast(access, battle, access->combination_start == NULL ? "" : access->combination_start);
}

static int combination_member_message(void *context, int battle,
                                         const cg_battle_physical_calculation_result *calculated,
                                         const cg_battle_physical_combination_hit_result *hit,
                                         const cg_battle_combination_hit_state *state, uint32_t flags)
{
    cg_battle_network_context *access = context;
    const cg_battle_strike_actor *source;
    const cg_battle_strike_actor *victim;
    const char *format;
    const char *suffix;
    char source_name[33];
    char victim_name[33];
    char text[512];
    int32_t unused;
    int32_t damage;
    size_t used;
    int length;

    (void)flags;
    if (!valid_context(access) || calculated == NULL || hit == NULL || state == NULL ||
        (hit->hit.source != &hit->attacker && hit->hit.source != &hit->defender) ||
        (hit->hit.victim != &hit->attacker && hit->hit.victim != &hit->defender)) return -1;
    source = hit->hit.source == &hit->attacker ? &calculated->attacker.actor : &calculated->original.actor;
    victim = hit->hit.victim == &hit->attacker ? &calculated->attacker.actor : &calculated->original.actor;
    if (!counter_name_stat(access, source->number, 2, &unused, source_name) ||
        !counter_name_stat(access, victim->number, 3, &unused, victim_name)) return -1;
    damage = calculated->strike.damage < 1 ? 1 : calculated->strike.damage;
    if (hit->hit.effect == UINT32_C(0x4000) || hit->hit.effect == UINT32_C(0x8000) ||
        hit->hit.effect == UINT32_C(0x10000000) ||
        (hit->hit.effect == UINT32_C(0x2000) && !hit->attacker.ranged)) damage = hit->hit.amount;
    if (calculated->strike.outcome == 1) {
        format = access->combination_critical == NULL ? "" : access->combination_critical;
        length = snprintf(text, sizeof(text), format, source_name, victim_name,
                            (int)((double)calculated->strike.critical_rate * 0.01), (int)damage,
                            (int)source->damage.attack, (int)victim->damage.defense, 100);
    } else if (calculated->strike.outcome == 3) {
        text[0] = '\0';
        length = 0;
    } else {
        format = access->combination_normal == NULL ? "" : access->combination_normal;
        length = snprintf(text, sizeof(text), format, source_name, victim_name, (int)damage,
                            (int)source->damage.attack, (int)victim->damage.defense, 100);
    }
    if (length < 0 || (size_t)length >= sizeof(text)) return -1;
    used = (size_t)length;
    if (hit->hit.victim->action == 1) {
        length = snprintf(text + used, sizeof(text) - used, "(GUARD)");
        if (length < 0 || (size_t)length >= sizeof(text) - used) return -1;
        used += (size_t)length;
    }
    if (hit->hit.victim->hp < 1 && state->severity != 0) {
        suffix = state->severity == 1 ? "ultimate 1" : "ultimate 2";
        length = snprintf(text + used, sizeof(text) - used, "%s", suffix);
        if (length < 0 || (size_t)length >= sizeof(text) - used) return -1;
    }
    return cg_battle_network_broadcast(access, battle, text);
}

int cg_battle_network_bind_combination(cg_battle_network_context *context,
                                         cg_battle_combination_execution_context *combination)
{
    const cg_battle_physical_actor_context *actors;
    int battle;

    if (!valid_context(context) || combination == NULL || combination->calculation == NULL ||
        (combination->context != NULL && combination->context != context)) return 0;
    actors = combination->calculation->actors;
    if (actors == NULL || actors->skills == NULL || actors->skills->actors == NULL || actors->battle == NULL ||
        actors->skills->actors->characters != context->characters || actors->enemies != context->enemies) return 0;
    battle = actors->battle->number;
    if (battle < 0 || (size_t)battle >= context->battle_count || &context->battles[battle] != actors->battle) return 0;
    combination->messages_enabled = context->messages_enabled;
    combination->start_message = combination_start_message;
    combination->member_message = combination_member_message;
    combination->context = context;
    return 1;
}

int cg_battle_network_bind_counter(cg_battle_network_context *context,
                                    cg_battle_physical_counter_execution_context *counter)
{
    const cg_battle_physical_actor_context *actors;
    int battle;

    if (!valid_context(context) || counter == NULL || counter->calculation == NULL ||
        counter->calculation->actors == NULL ||
        (counter->context != NULL && counter->context != context)) return 0;
    actors = counter->calculation->actors;
    if (actors->skills == NULL || actors->skills->actors == NULL || actors->battle == NULL ||
        actors->skills->actors->characters != context->characters || actors->enemies != context->enemies) return 0;
    battle = actors->battle->number;
    if (battle < 0 || (size_t)battle >= context->battle_count || &context->battles[battle] != actors->battle) return 0;
    counter->messages_enabled = context->messages_enabled;
    counter->message_prepare = counter_message;
    counter->broadcast = counter_broadcast;
    counter->context = context;
    return 1;
}

static void status_message(void *context, int message_id, int character, int position, int32_t duration)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_battle_actor_access actors = {0};
    cg_battle_actor_state state;
    const char *name;
    char copied[33];
    char text[256];
    int length;

    if (!valid_context(access) || !access->messages_enabled) return;
    actors.characters = access->characters;
    actors.read = cg_battle_enemy_actor_read;
    actors.context = access->enemies;
    if (cg_battle_actor_read(&actors, character, &state) != 1) return;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet != NULL) name = pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(access->enemies, character);
            if (enemy == NULL) return;
            name = enemy->state.name;
        }
    }
    memcpy(copied, name, 32);
    copied[32] = '\0';
    length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, message_id),
                        copied, position, (int)duration);
    if (length < 0 || (size_t)length >= sizeof(text)) return;
    cg_battle_network_broadcast(access, state.battle, text);
}

int cg_battle_network_bind_status_application(cg_battle_network_context *context,
                                                cg_battle_status_application_context *application)
{
    if (!valid_context(context) || application == NULL || application->skills == NULL ||
        application->skills->actors == NULL || application->skills->actors->characters != context->characters ||
        (application->context != NULL && application->context != context)) return 0;
    application->messages_enabled = context->messages_enabled;
    application->message = status_message;
    application->context = context;
    return 1;
}

static int death_message(void *context, int battle, int character, int message_id)
{
    cg_battle_network_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const char *name;
    char copied[33];
    char text[256];
    int length;

    if (!valid_context(access)) return -1;
    owner = cg_character_pool_get(access->characters, character);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(access->characters, character);
        if (pet != NULL) name = pet->pet.strings[1][0] != '\0' ? pet->pet.strings[1] : pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(access->enemies, character);
            if (enemy == NULL) return -1;
            name = enemy->state.name;
        }
    }
    memcpy(copied, name, 32);
    copied[32] = '\0';
    length = snprintf(text, sizeof(text), cg_localized_message_get(access->messages, message_id), copied);
    if (length < 0 || (size_t)length >= sizeof(text)) return -1;
    return cg_battle_network_broadcast(access, battle, text);
}

int cg_battle_network_bind_messages(cg_battle_network_context *context, const char *fly_format,
                                        cg_battle_death_messages *messages)
{
    if (!valid_context(context) || messages == NULL) return 0;
    messages->enabled = context->messages_enabled;
    messages->emit = death_message;
    messages->context = context;
    messages->fly_format = fly_format;
    messages->text = cg_battle_network_text;
    return 1;
}
