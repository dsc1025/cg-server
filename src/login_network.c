#include "login_network.h"
#include "battle_runtime.h"
#include "battle_exit.h"
#include "network_socket.h"
#include "protocol_fields.h"
#include "character_growth.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <unistd.h>

static int receive_party(cg_login_network *network, int slot, char *packet, const int32_t current_time[2]);
static int addressbook_presence(cg_login_network *network, int slot, int online);
static int publish_gold_rank(cg_login_network *network, int slot, cg_character_runtime *owner);
static void profile_contact_closed(void *context, cg_character_runtime *recipient,
                                    const cg_character_runtime *departing);
static int apply_addressbook_reply(cg_login_network *network, const char *status,
                                    const char *value, const char *key);
static int apply_guild_reply(cg_login_network *network, const char *status, const char *value, const char *key);
static int apply_guild_getout(cg_login_network *network, cg_guild *guild, char *record);
static int guild_names_notify(cg_login_network *network, cg_guild *guild, int changed);
static int guild_title_notify(cg_login_network *network, cg_guild *guild, int title);
static int guild_parameters_notify(cg_login_network *network, cg_character_runtime *owner, uint32_t mask);
static int initialize_guild_membership(cg_login_network *network, int slot, uint32_t current_time);
static int finish_guild_save(cg_login_network *network, cg_character_runtime *owner);
static int leave_guild_member(cg_login_network *network, cg_guild *guild, int slot, cg_character_runtime *owner);
static int receive_addressbook_exchange(cg_login_network *network, int slot, char *packet,
                                        const int32_t current_time[2]);
static int receive_addressbook_remove(cg_login_network *network, int slot, char *packet);
static int receive_item_stamp(cg_login_network *network, int slot, char *packet);
static int receive_login_gate(cg_login_network *network, int slot, char *packet);
static int receive_chat(cg_login_network *network, int slot, char *packet, const int32_t current_time[2]);
static int receive_profile_detail(cg_login_network *network, int slot, char *packet);
static int receive_profile_categories(cg_login_network *network, int slot, char *packet);
static int receive_profile_update(cg_login_network *network, int slot, char *packet);
static int receive_profile_visibility(cg_login_network *network, int slot, char *packet);
static int receive_profile_contact_remove(cg_login_network *network, int slot, char *packet);
static int receive_profile_mail(cg_login_network *network, int slot, char *packet);
static int receive_guild_metadata(cg_login_network *network, int slot, char *packet);
static int receive_guild_title(cg_login_network *network, int slot, char *packet);
static int receive_guild_dissolution(cg_login_network *network, int slot, char *packet);
static int receive_guild_leave(cg_login_network *network, int slot, char *packet);
static int receive_guild_remove(cg_login_network *network, int slot, char *packet);
static int receive_guild_invite(cg_login_network *network, int slot, char *packet, const int32_t current_time[2]);
static int receive_guild_window(cg_login_network *network, int slot, char *packet, const int32_t current_time[2]);
static int receive_guild_member_title(cg_login_network *network, int slot, char *packet);
static int receive_guild_roster(cg_login_network *network, int slot, char *packet);
static int receive_recipe_list(cg_login_network *network, int slot, char *packet);
static int receive_mail(cg_login_network *network, int slot, char *packet);
static int mail_character_guild(const cg_character_runtime *owner, int32_t *id);
static int mail_recipient(cg_login_network *network, const char *cdkey, int32_t registration);
static int receive_mail_message(cg_login_network *network, const char *sender, int32_t sender_registration,
                                const char *destination, int32_t destination_registration,
                                const char *payload, int32_t flags);
static int receive_pet_mail(cg_login_network *network, int slot, char *packet);
static int tick_pet_mail(cg_login_network *network, const int32_t current_time[2]);
static int receive_stall_purchase(cg_login_network *network, int slot, char *packet);
static int receive_stall_browse(cg_login_network *network, int slot, char *packet);
static int receive_stall_start(cg_login_network *network, int slot, char *packet);
static int receive_stall_end(cg_login_network *network, int slot, const char *packet);
static int receive_party_window(cg_login_network *network, int slot, char *packet, const int32_t current_time[2]);
static int receive_watch_window(cg_login_network *network, int slot, char *packet, const int32_t current_time[2]);
static int receive_watch_start(cg_login_network *network, int slot, char *packet, const int32_t current_time[2]);
static int receive_battle_command(cg_login_network *network, int slot, char *packet);
static int party_network_leave_character(cg_login_network *network, cg_character_pool *pool,
                                            cg_character_runtime *owner, int notify);
static int32_t walk_signed_value(uint32_t value);
static void walk_linked_warp(void *context, cg_character_runtime *character, const int32_t destination[4]);
static int broadcast_entry_object(cg_login_network *network, cg_character_runtime *character);
static int broadcast_object_packet(cg_login_network *network, const cg_map_object *object,
                                    const char *packet, size_t length);

static int watch_ground_item(cg_login_network *network, cg_character_pool *pool,
                                int object_number, int watcher_object)
{
    const cg_map_object *object = cg_map_objects_get(network->world->objects, object_number);
    cg_map_object previous;

    if (object == NULL) return 1;
    previous = *object;
    if (!cg_character_pool_watch_item(pool, object_number, watcher_object,
            (uint32_t)network->current_time, network->item_watch)) return 0;
    if (cg_map_objects_get(network->world->objects, object_number) != NULL) return 1;
    cg_login_network_pet_mail_removed(network, &previous);
    return 1;
}

static int watch_ground_gold(cg_login_network *network, cg_character_pool *pool, int object_number)
{
    const cg_map_object *object = cg_map_objects_get(network->world->objects, object_number);
    cg_map_object previous;

    if (object == NULL) return 1;
    previous = *object;
    if (!cg_character_pool_watch_gold(pool, object_number,
            network->current_time, network->gold_watch)) return 0;
    if (cg_map_objects_get(network->world->objects, object_number) != NULL) return 1;
    cg_login_network_pet_mail_removed(network, &previous);
    return 1;
}

static int watch_ground_pet(cg_login_network *network, cg_character_pool *pool,
                                int object_number, int watcher_object, int event)
{
    const cg_map_object *object = cg_map_objects_get(network->world->objects, object_number);
    cg_map_object previous;

    if (object == NULL) return 1;
    previous = *object;
    if (!cg_character_pool_watch_pet(pool, object_number, watcher_object, event,
            network->current_time, network->pet_watch_expiry)) return 0;
    if (cg_map_objects_get(network->world->objects, object_number) != NULL) return 1;
    cg_login_network_pet_mail_removed(network, &previous);
    return 1;
}

static const cg_character_inventory_entry *title_inventory_item(void *context, size_t slot)
{
    cg_login_connection *connection = context;

    if (slot > INT_MAX) return NULL;
    return cg_character_pool_inventory_item(connection->character_pool, connection->character_number, 0, (int)slot);
}

static void remove_channel_member(cg_login_network *network, int slot)
{
    size_t i;
    size_t channel;

    for (i = 0; i < 500; ++i) {
        if (network->newcomer_channel[i] == slot) network->newcomer_channel[i] = -1;
    }
    for (channel = 0; channel < 5; ++channel) {
        for (i = 0; i < 200; ++i) {
            if (network->profession_channels[channel][i] == slot) {
                network->profession_channels[channel][i] = -1;
            }
        }
    }
}

int cg_login_network_init(cg_login_network *network, size_t count,
                            size_t buffer_capacity, cg_login_queue *queue)
{
    size_t i;

    if (network == NULL || queue == NULL || count == 0 || count > INT_MAX ||
        count > SIZE_MAX / sizeof(*network->connections) || buffer_capacity == 0) return 0;
    memset(network, 0, sizeof(*network));
    network->connections = calloc(count, sizeof(*network->connections));
    if (network->connections == NULL) return 0;
    network->count = count;
    network->buffer_capacity = buffer_capacity;
    network->queue = queue;
    network->upstream_slot = -1;
    network->accept_more = 1;
    network->use_channel = 1;
    network->anitcheatingflg = 1;
    network->highspeedblock = 1;
    network->highspeedmovenum = 20;
    for (i = 0; i < 500; ++i) network->newcomer_channel[i] = -1;
    for (i = 0; i < 5 * 200; ++i) network->profession_channels[i / 200][i % 200] = -1;
    for (i = 0; i < count; ++i) network->connections[i].socket_fd = -1;
    return 1;
}

void cg_login_network_detach(cg_login_network *network, size_t slot)
{
    cg_login_connection *connection;
    cg_character_runtime *character;

    if (network == NULL || slot >= network->count) return;
    remove_channel_member(network, (int)slot);
    if ((int)slot == network->upstream_slot) {
        cg_login_upstream_connected(network->upstream, 0);
        network->upstream_slot = -1;
        network->upstream_emit = NULL;
        network->upstream_context = NULL;
    }
    connection = network->connections + slot;
    if (connection->addressbook_registered != 0) addressbook_presence(network, (int)slot, 0);
    connection->addressbook_registered = 0;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character != NULL) cg_character_pool_release_stall_position(connection->character_pool, character->number);
    if (character != NULL && character->work_82c != 0) {
        party_network_leave_character(network, connection->character_pool, character, 1);
    }
    if (character != NULL && connection->session.phase == 1 && (character->state.data_flags & 4u) != 0) {
        publish_gold_rank(network, (int)slot, character);
    }
    if (character != NULL) cg_character_pool_close_profile(connection->character_pool, character->number,
                                                            profile_contact_closed, network);
    if (character != NULL) finish_guild_save(network, character);
    if (connection->socket_fd >= 0) close(connection->socket_fd);
    cg_protocol_stream_free(&connection->input);
    cg_protocol_stream_free(&connection->output);
    cg_protocol_stream_free(&connection->wire_output);
    if (connection->character_pool != NULL) {
        cg_character_pool_release(connection->character_pool, connection->character_number);
    }
    cg_character_bundle_free(connection->loaded_character);
    cg_character_bundle_free(connection->disconnect_bundle);
    memset(connection, 0, sizeof(*connection));
    connection->socket_fd = -1;
    connection->character_number = -1;
}

void cg_login_network_free(cg_login_network *network)
{
    size_t i;

    if (network == NULL) return;
    cg_login_upstream_stop(network->upstream);
    network->upstream = NULL;
    for (i = 0; i < network->count; ++i) cg_login_network_detach(network, i);
    free(network->connections);
    memset(network, 0, sizeof(*network));
}

int cg_login_network_attach(cg_login_network *network, int socket_fd, const char *ip)
{
    cg_login_connection *connection;
    size_t slot;
    size_t length;

    if (network == NULL || socket_fd < 0 || ip == NULL || network->next_serial > INT32_MAX) return -1;
    length = strlen(ip);
    if (length >= sizeof(connection->ip)) return -1;
    for (slot = 0; slot < network->count; ++slot) {
        if (network->connections[slot].socket_fd < 0 &&
            !network->connections[slot].session.active) break;
    }
    if (slot == network->count) return -1;
    connection = network->connections + slot;
    if (!cg_protocol_stream_init(&connection->input, network->buffer_capacity)) return -1;
    if (!cg_protocol_stream_init(&connection->output, network->buffer_capacity)) {
        cg_protocol_stream_free(&connection->input);
        return -1;
    }
    cg_login_session_init(&connection->session, (int32_t)network->next_serial++);
    connection->motion_size = 0;
    connection->socket_fd = socket_fd;
    connection->removal_size = 0;
    connection->last_receive = (uint32_t)time(NULL);
    connection->character_number = -1;
    memcpy(connection->ip, ip, length + 1);
    return (int)slot;
}

static int flush_connection(cg_login_network *network, cg_login_connection *connection)
{
    cg_protocol_stream *wire = &connection->wire_output;
    const unsigned char *data = connection->output.data;
    unsigned char *frame = NULL;
    size_t length = connection->output.used;
    size_t sent = 0;
    int result;

    if (length != 0) {
        size_t needed;

        if (connection->compression_state == 1 && length >= 64) {
            if (!cg_protocol_compression_encode(network->compression, data, length, &frame, &length)) return -1;
            data = frame;
        }
        if (length > SIZE_MAX - wire->used) {
            free(frame);
            return -1;
        }
        needed = wire->used + length;
        if (needed > wire->capacity) {
            unsigned char *pending = realloc(wire->data, needed);

            if (pending == NULL) {
                free(frame);
                return -1;
            }
            wire->data = pending;
            wire->capacity = needed;
        }
        memcpy(wire->data + wire->used, data, length);
        wire->used = needed;
        connection->output.used = 0;
        free(frame);
    }
    result = cg_network_send(connection->socket_fd, wire->data, wire->used, &sent);
    if (sent != 0) {
        memmove(wire->data, wire->data + sent, wire->used - sent);
        wire->used -= sent;
    }
    return result;
}

int cg_login_network_emit(void *context, int slot, const char *data, size_t length)
{
    cg_login_network *network = context;
    cg_login_connection *connection;

    if (network == NULL || slot < 0 || (size_t)slot >= network->count) return 0;
    connection = network->connections + slot;
    if (connection->socket_fd < 0 || connection->session.closing) return 0;
    if (length > connection->output.capacity ||
        (length > connection->output.capacity - connection->output.used &&
         flush_connection(network, connection) < 0) ||
        !cg_protocol_stream_append(&connection->output, data, length)) {
        connection->session.closing = 1;
        return 0;
    }
    return 1;
}

int cg_login_network_queue_motion(cg_login_network *network, int slot, const char *record, size_t length)
{
    cg_login_connection *connection;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || record == NULL || length == 0) return 0;
    connection = network->connections + slot;
    if (connection->socket_fd < 0 || connection->session.closing ||
        connection->motion_size >= sizeof(connection->motions) ||
        length >= sizeof(connection->motions) - connection->motion_size) return 0;
    memcpy(connection->motions + connection->motion_size, record, length);
    connection->motion_size += length;
    connection->motions[connection->motion_size++] = ',';
    return 1;
}

int cg_login_network_flush_motions(cg_login_network *network, int slot)
{
    cg_login_connection *connection;
    char payload[4096];
    char packet[8200];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count) return 0;
    connection = network->connections + slot;
    if (connection->motion_size == 0) return 1;
    if (connection->motion_size > sizeof(payload)) return 0;
    memcpy(payload, connection->motions, connection->motion_size);
    payload[connection->motion_size - 1] = '\0';
    if (!cg_world_protocol_motion_payload(payload, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, slot, packet, length)) return 0;
    connection->motion_size = 0;
    return 1;
}

int cg_login_network_queue_removal(cg_login_network *network, int slot, int32_t number)
{
    cg_login_connection *connection;
    char record[8];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || number < 0 ||
        !cg_protocol_integer_encode(number, record, sizeof(record))) return 0;
    connection = network->connections + slot;
    length = strlen(record);
    if (connection->socket_fd < 0 || connection->session.closing ||
        connection->removal_size >= sizeof(connection->removals) ||
        length >= sizeof(connection->removals) - connection->removal_size) return 0;
    memcpy(connection->removals + connection->removal_size, record, length);
    connection->removal_size += length;
    connection->removals[connection->removal_size++] = ',';
    return 1;
}

int cg_login_network_flush_removals(cg_login_network *network, int slot)
{
    cg_login_connection *connection;
    char payload[4096];
    char packet[8200];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count) return 0;
    connection = network->connections + slot;
    if (connection->removal_size == 0) return 1;
    if (connection->removal_size > sizeof(payload)) return 0;
    memcpy(payload, connection->removals, connection->removal_size);
    payload[connection->removal_size - 1] = '\0';
    if (!cg_world_protocol_removal_payload(payload, packet, sizeof(packet), &length) ||
        !cg_login_network_flush_motions(network, slot) ||
        !cg_login_network_emit(network, slot, packet, length)) return 0;
    connection->removal_size = 0;
    return 1;
}

typedef struct {
    cg_login_network *network;
    int slot;
    int moving_object;
    int group;
    int floor;
    int success;
} departed_queue;

static int queue_departed_object(void *context, const cg_map_object *object)
{
    departed_queue *queue = context;
    cg_login_network *network = queue->network;
    size_t i;

    cg_login_network_queue_removal(queue->network, queue->slot, object->number);
    if (object->fields[0] == 5 || object->fields[0] == 6) {
        char packet[64];
        size_t length;
        int32_t value;

        if (queue->slot < 0) return 1;
        if (object->fields[0] == 5) {
            value = (object->fields[1] / 1000) * 100 + 4;
        } else {
            const cg_world_map_service *world = network->world;
            const cg_ship_runtime *ship;
            uint32_t bits;

            if (world->ship_runtime == NULL) return 1;
            ship = world->ship_runtime(world->ship_context, object->fields[1]);
            if (ship == NULL) return 1;
            bits = UINT32_C(0) - (uint32_t)ship->current_harbor * UINT32_C(100) - UINT32_C(4);
            value = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
        }

        if (!cg_world_protocol_map_object_effect(value, queue->group, queue->floor,
                object->fields[3], object->fields[4], packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, queue->slot, packet, length)) queue->success = 0;
        return 1;
    }
    if (object->fields[0] != 1) return 1;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;
        const cg_character_runtime *recipient;

        if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1) continue;
        recipient = cg_character_pool_get(connection->character_pool, connection->character_number);
        if (recipient == NULL || recipient->state.integers[0] != 1 ||
            recipient->number != object->fields[1] || recipient->map_object != object->number ||
            recipient->work_698 != 0 || recipient->work_4148 != 0 ||
            recipient->source != connection->loaded_character ||
            connection->world_character != &recipient->state) continue;
        cg_login_network_queue_removal(network, (int)i, queue->moving_object);
        if (!cg_login_network_flush_motions(network, (int)i) ||
            !cg_login_network_flush_removals(network, (int)i)) queue->success = 0;
    }
    return 1;
}

static int queue_departed_at(cg_login_network *network, int slot, int x_step, int y_step,
                                const cg_character_walk_origin *origin)
{
    cg_login_connection *connection;
    const cg_character_runtime *character;
    const cg_map_object *object;
    departed_queue queue;

    if (network == NULL || network->connections == NULL || network->world == NULL ||
        network->world->objects == NULL || slot < 0 || (size_t)slot >= network->count ||
        x_step < -1 || x_step > 1 || y_step < -1 || y_step > 1) return 0;
    connection = network->connections + slot;
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 0;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->state.integers[0] != 1 ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state) return 0;
    if (character->work_698 != 0) return 1;
    object = cg_map_objects_get(network->world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != character->number ||
        object->fields[2] != character->state.integers[3] ||
        object->fields[5] != character->state.integers[4] ||
        object->fields[3] != character->state.integers[5] ||
        object->fields[4] != character->state.integers[6]) return 0;
    queue.network = network;
    queue.slot = character->work_4148 == 0 ? slot : -1;
    queue.moving_object = object->number;
    queue.group = origin == NULL ? object->fields[2] : (int)origin->group;
    queue.floor = origin == NULL ? object->fields[5] : origin->floor;
    queue.success = 1;
    if (!cg_map_objects_visit_departed(network->world->objects, (unsigned)queue.group,
                                            queue.floor, object->fields[3], object->fields[4],
                                            x_step, y_step, queue_departed_object, &queue)) return 0;
    return queue.success;
}

int cg_login_network_queue_departed(cg_login_network *network, int slot, int x_step, int y_step)
{
    return queue_departed_at(network, slot, x_step, y_step, NULL);
}

typedef struct {
    cg_login_network *network;
    cg_character_pool *pool;
    cg_character_runtime *character;
    const cg_map_object *object;
    int slot;
    char own_record[512];
    int complete;
} entered_network_context;

static int queue_character_parameter(cg_login_network *network, int slot,
                                        const cg_character_runtime *character, const cg_map_object *object,
                                        int event, int value)
{
    char record[128];
    size_t length;

    if (slot < 0) return 1;
    if (!cg_world_protocol_parameter_record(object->number, object->fields[3], object->fields[4],
            event, character->state.integers[7], value, record, sizeof(record), &length)) return 0;
    cg_login_network_queue_motion(network, slot, record, length);
    return 1;
}

static int entered_injury_class(int32_t injury)
{
    if (injury == 0) return 0;
    if (injury < 0) return -1;
    if (injury <= 25) return 1;
    if (injury <= 50) return 2;
    if (injury <= 75) return 3;
    return 4;
}

static int queue_entered_injury(cg_login_network *network, cg_character_pool *pool, int slot,
                                cg_character_runtime *character, const cg_map_object *object,
                                cg_character_runtime *flag_owner)
{
    int injury = entered_injury_class(character->state.integers[38]);
    int send = injury != 0;

    if (injury == 0) {
        cg_character_pet_slot *pet = cg_character_pool_pet(pool, character->number, 0, character->work_7d8);

        if (pet != NULL) {
            injury = entered_injury_class(pet->pet.fields[38]);
            send = injury != 0;
            if (injury == 0 && (pet->work_814 & 1u) != 0) {
                pet->work_814 &= ~UINT32_C(1);
                send = 1;
            }
        }
    }
    if (!send && (flag_owner->work_814 & 1u) != 0) send = 1;
    if (!send) return 1;
    flag_owner->work_814 &= ~UINT32_C(1);
    return queue_character_parameter(network, slot, character, object, 45, injury > 0);
}

static int queue_entered_display_injury(cg_login_network *network, cg_character_pool *pool, int slot,
                                        cg_character_runtime *character, const cg_map_object *object,
                                        int incoming)
{
    cg_character_pet_slot *pet = cg_character_pool_pet(pool, character->number, 0, character->display_pet);
    int injury;

    if (pet == NULL) return 1;
    injury = entered_injury_class(pet->pet.fields[38]);
    if (incoming) {
        if (injury == 0 && (pet->work_814 & 1u) == 0) return 1;
        pet->work_814 &= ~UINT32_C(1);
        return queue_character_parameter(network, slot, character, object, 48, injury > 0);
    }
    if (injury == 0) return 1;
    return queue_character_parameter(network, slot, character, object, 48, 1);
}

static int queue_entered_busy(cg_login_network *network, int slot,
                                const cg_character_runtime *character, const cg_map_object *object)
{
    int32_t values[3] = {character->work_69c, character->work_6a0, 1};
    char record[128];
    size_t length;

    if (slot < 0) return 1;
    if (character->work_848 == 1) return queue_character_parameter(network, slot, character, object, 42, 1);
    if (character->work_894 == 1) return queue_character_parameter(network, slot, character, object, 44, 1);
    if (!cg_world_protocol_parameters_record(object->number, object->fields[3], object->fields[4],
            40, character->state.integers[7], values, record, sizeof(record), &length)) return 0;
    cg_login_network_queue_motion(network, slot, record, length);
    return 1;
}

static int queue_entered_action(cg_login_network *network, int slot, const cg_map_object *object,
                                int direction, int event)
{
    char record[128];
    size_t length;

    if (slot < 0) return 1;
    if (!cg_world_protocol_action_record(object->number, object->fields[3], object->fields[4],
            event, direction, record, sizeof(record), &length)) return 0;
    cg_login_network_queue_motion(network, slot, record, length);
    return 1;
}

static int notify_entered_character(void *context, const cg_map_object *object)
{
    entered_network_context *entered = context;
    cg_login_network *network = entered->network;
    char packet[1030];
    size_t length;
    size_t i;
    int success = 1;
    cg_character_runtime *target;

    target = cg_character_pool_get(entered->pool, object->fields[1]);
    if (target == NULL) {
        const cg_character_pet_slot *pet = cg_character_pool_get_pet(entered->pool, object->fields[1]);

        if (pet != NULL && pet->pet.fields[0] == 3 && pet->map_object == object->number &&
            (pet->other_flags & (1u << 6)) == 0 && pet->work_77c != -1) {
            return queue_entered_action(network, entered->slot, object, pet->pet.fields[7], pet->work_77c);
        }
        return 1;
    }
    if (target->map_object != object->number ||
        (target->other_flags & (1u << 6)) != 0) return 1;
    if (target->state.integers[0] == 3) {
        return target->work_77c == -1 ? 1 :
                queue_entered_action(network, entered->slot, object, target->state.integers[7], target->work_77c);
    }
    if (target->state.integers[0] != 1) return 1;
    if (!entered->complete && entered->own_record[0] != '\0' &&
        !cg_world_protocol_object_payload(entered->own_record, packet, sizeof(packet), &length)) return 0;
    for (i = 0; !entered->complete && i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;
        const cg_character_runtime *recipient;

        if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1 ||
            connection->character_pool != entered->pool) continue;
        recipient = cg_character_pool_get(connection->character_pool, connection->character_number);
        if (recipient == NULL || recipient->state.integers[0] != 1 ||
            recipient->number != object->fields[1] || recipient->map_object != object->number ||
            (recipient->other_flags & (1u << 6)) != 0 || recipient->work_4148 != 0 ||
            recipient->source != connection->loaded_character ||
            connection->world_character != &recipient->state) continue;
        if (entered->own_record[0] != '\0' &&
            (!cg_login_network_flush_removals(network, (int)i) ||
             !cg_login_network_emit(network, (int)i, packet, length))) success = 0;
    }
    if (target->work_82c == 1 &&
        !queue_character_parameter(network, entered->slot, target, object, 41, 1)) success = 0;
    if (target->work_698 == 0) {
        for (i = 0; i < network->count; ++i) {
            cg_login_connection *connection = network->connections + i;

            if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
                connection->session.connection_type != 2 || connection->session.phase != 1 ||
                connection->character_pool != entered->pool || connection->character_number != target->number ||
                target->work_4148 != 0 || target->source != connection->loaded_character ||
                connection->world_character != &target->state) continue;
            if (entered->character->work_82c == 1 &&
                !queue_character_parameter(network, (int)i, entered->character, entered->object, 41, 1)) success = 0;
            if (!queue_entered_injury(network, entered->pool, (int)i, entered->character, entered->object, entered->character) ||
                !queue_entered_display_injury(network, entered->pool, (int)i, entered->character, entered->object, 0)) success = 0;
            if (entered->character->work_7ec != 0 &&
                !queue_character_parameter(network, (int)i, entered->character, entered->object,
                                            46, entered->character->work_7ec)) success = 0;
        }
        if (target != entered->character) {
            if (entered->slot < 0) {
                if (entered_injury_class(target->state.integers[38]) == 0) {
                    cg_character_pet_slot *pet = cg_character_pool_pet(entered->pool, target->number, 0, target->work_7d8);

                    if (pet != NULL && entered_injury_class(pet->pet.fields[38]) == 0) {
                        pet->work_814 &= ~UINT32_C(1);
                    }
                }
                return success;
            }
            if (target->work_4154 != 0 &&
                !queue_character_parameter(network, entered->slot, target, object, 200, 1)) success = 0;
            if (target->work_7ec != 0 &&
                !queue_character_parameter(network, entered->slot, target, object, 46, target->work_7ec)) success = 0;
            if (!queue_entered_injury(network, entered->pool, entered->slot, target, object, entered->character) ||
                !queue_entered_display_injury(network, entered->pool, entered->slot, target, object, 1)) success = 0;
        }
    } else {
        if (!queue_entered_busy(network, entered->slot, target, object)) success = 0;
    }
    if (target->work_77c != -1 &&
        !queue_entered_action(network, entered->slot, object, target->state.integers[7], target->work_77c)) success = 0;
    return success;
}

static int emit_entered_objects(void *context, int slot, const char *data, size_t length)
{
    entered_network_context *entered = context;
    cg_login_network *network = entered->network;

    if (entered->slot < 0) return 1;
    if (length >= 4 && memcmp(data, "nsY ", 4) == 0 &&
        !cg_login_network_flush_removals(network, slot)) return 0;
    return cg_login_network_emit(network, slot, data, length);
}

static int send_visible_at(cg_login_network *network, int slot, int x_step, int y_step,
                            const cg_character_walk_origin *origin, int complete)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    const cg_map_object *object;
    entered_network_context entered;
    int visible;

    if (network == NULL || network->connections == NULL || network->world == NULL ||
        network->world->objects == NULL || slot < 0 || (size_t)slot >= network->count ||
        x_step < -1 || x_step > 1 || y_step < -1 || y_step > 1) return 0;
    connection = network->connections + slot;
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 0;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->state.integers[0] != 1 ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state) return 0;
    object = cg_map_objects_get(network->world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != character->number ||
        object->fields[2] != character->state.integers[3] ||
        object->fields[5] != character->state.integers[4] ||
        object->fields[3] != character->state.integers[5] ||
        object->fields[4] != character->state.integers[6]) return 0;
    if (network->world->object_display == NULL) return 0;
    entered.network = network;
    entered.pool = connection->character_pool;
    entered.character = character;
    entered.object = object;
    entered.slot = character->work_4148 == 0 ? slot : -1;
    entered.complete = complete;
    memset(entered.own_record, 0, sizeof(entered.own_record));
    visible = network->world->object_display(network->world->object_context, &character->state,
                                                object, entered.own_record, sizeof(entered.own_record));
    if (visible < 0 || memchr(entered.own_record, '\0', sizeof(entered.own_record)) == NULL) return 0;
    if (visible == 0) entered.own_record[0] = '\0';
    if (complete) return cg_world_map_service_send_visible_objects(network->world, &character->state,
        slot, emit_entered_objects, &entered, notify_entered_character);
    return cg_world_map_service_send_entered_at(network->world, &character->state,
                origin == NULL ? (unsigned)object->fields[2] : origin->group,
                origin == NULL ? object->fields[5] : origin->floor, object->fields[3], object->fields[4],
                x_step, y_step, slot, emit_entered_objects, &entered, notify_entered_character);
}

static int send_entered_at(cg_login_network *network, int slot, int x_step, int y_step,
                            const cg_character_walk_origin *origin)
{
    return send_visible_at(network, slot, x_step, y_step, origin, 0);
}

int cg_login_network_send_entered_objects(cg_login_network *network, int slot, int x_step, int y_step)
{
    return send_entered_at(network, slot, x_step, y_step, NULL);
}

static cg_character_runtime *item_target_character(cg_login_network *network, int slot)
{
    cg_login_connection *connection;
    cg_character_runtime *character;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count) return NULL;
    connection = network->connections + slot;
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return NULL;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    return character != NULL && character->state.integers[0] == 1 &&
            character->source == connection->loaded_character && connection->world_character == &character->state ? character : NULL;
}

static int item_target_record(cg_character_pool *pool, int number, int detailed, int renamed,
                                char *record, size_t capacity, size_t *length)
{
    cg_character_runtime *target = cg_character_pool_get(pool, number);
    const cg_character_pet_slot *pet;
    const char *name;
    int32_t values[6];
    int kind;

    if (target != NULL) {
        if (memchr(target->state.name, '\0', sizeof(target->state.name)) == NULL ||
            memchr(target->state.own_title, '\0', sizeof(target->state.own_title)) == NULL) return 0;
        kind = target->state.integers[0];
        name = renamed && kind == 3 && target->state.own_title[0] != '\0' ? target->state.own_title : target->state.name;
        values[0] = target->state.integers[8];
        values[1] = target->state.integers[38];
        values[2] = target->state.integers[9];
        values[3] = target->status.values[0];
        values[4] = target->state.integers[10];
        values[5] = target->status.values[1];
    } else {
        pet = cg_character_pool_get_pet(pool, number);
        if (pet == NULL || memchr(pet->pet.strings[0], '\0', sizeof(pet->pet.strings[0])) == NULL ||
            memchr(pet->pet.strings[1], '\0', sizeof(pet->pet.strings[1])) == NULL) return 0;
        kind = pet->pet.fields[0];
        name = renamed && pet->pet.strings[1][0] != '\0' ? pet->pet.strings[1] : pet->pet.strings[0];
        values[0] = pet->pet.fields[8];
        values[1] = pet->pet.fields[38];
        values[2] = pet->pet.fields[9];
        values[3] = pet->status.values[0];
        values[4] = pet->pet.fields[10];
        values[5] = pet->status.values[1];
    }
    return detailed ? cg_world_protocol_target_status_record(name, values, record, capacity, length) :
                        cg_world_protocol_target_name_record(name, kind != 1, record, capacity, length);
}

static const char *trade_localized_message(const cg_login_network *network, const char *text, int id)
{
    const cg_login_inventory_context *inventory = network->trade_actions == NULL ? NULL : network->trade_actions->inventory;

    if (text != NULL) return text;
    if (inventory == NULL && network->inventory_actions != NULL && network->inventory_actions->state != NULL) {
        inventory = network->inventory_actions->state->inventory;
    }
    return cg_localized_message_get(inventory == NULL || inventory->effects == NULL ? NULL :
                                        inventory->effects->messages, id);
}

static int send_trade_cancel(cg_login_network *network, int slot, const cg_character_runtime *character)
{
    char packet[4096];
    size_t length;

    if (character->work_4148 == 0 &&
        (!cg_world_protocol_zd(trade_localized_message(network, network->trade_cancel_message, 1385),
                                packet, sizeof(packet), &length) ||
         !cg_login_network_emit(network, slot, packet, length))) return 0;
    return cg_world_protocol_trade_status(0, packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_cancel_trade(cg_login_network *network, int slot)
{
    cg_character_runtime *character = item_target_character(network, slot);
    size_t i;

    if (character == NULL) return 0;
    if (character->trade.partner_fd < 0) return 1;
    for (i = 0; i < network->count && i <= INT_MAX; ++i) {
        cg_login_connection *peer = network->connections + i;
        cg_character_runtime *target;
        int sent;

        if (!peer->session.active || peer->session.closing ||
            peer->socket_fd != character->trade.partner_fd) continue;
        cg_character_trade_reset(&character->trade);
        sent = send_trade_cancel(network, slot, character);
        target = item_target_character(network, (int)i);
        if (target == NULL) return sent;
        target->trade.partner_fd = -1;
        if (!send_trade_cancel(network, (int)i, target)) sent = 0;
        return sent;
    }
    return 1;
}

typedef struct {
    cg_login_network *network;
    const cg_character_trade_commit_context *base;
    cg_character_runtime *owner;
    int slots[2];
    int success;
} trade_commit_binding;

static void trade_commit_text(trade_commit_binding *binding, cg_character_runtime *owner, const char *text)
{
    int slot = binding->slots[owner == binding->owner ? 0 : 1];
    char packet[4096];
    size_t length;

    if (owner->work_4148 != 0) return;
    if (!cg_world_protocol_zd(text == NULL ? "" : text, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, slot, packet, length)) binding->success = 0;
}

static void trade_commit_rejected(void *context, cg_character_runtime *owner, cg_character_runtime *other,
                                    const cg_character_trade_pet_plan *plan)
{
    trade_commit_binding *binding = context;
    const cg_login_trade_context *actions = binding->network->trade_actions;

    if (plan != NULL && plan->rejected_side >= 0 && plan->rejected_side < 2 &&
        plan->rejected_slot >= 0 && plan->rejected_slot < 5) {
        cg_character_runtime *sender = plan->rejected_side == 0 ? owner : other;
        cg_character_runtime *recipient = plan->rejected_side == 0 ? other : owner;
        const cg_character_pet_slot *pet = cg_character_pool_pet(
            binding->network->connections[binding->slots[plan->rejected_side]].character_pool,
            sender->number, 0, plan->rejected_slot);
        const char *name = pet == NULL ? "" :
                            (pet->pet.strings[1][0] == '\0' ? pet->pet.strings[0] : pet->pet.strings[1]);
        char message[245];

        if (pet == NULL || memchr(name, '\0', 32) == NULL ||
            memchr(recipient->state.name, '\0', sizeof(recipient->state.name)) == NULL ||
            snprintf(message, sizeof(message), trade_localized_message(binding->network, actions->pet_level_message, 1389),
                        recipient->state.name, name) < 0) binding->success = 0;
        else {
            trade_commit_text(binding, sender, message);
            trade_commit_text(binding, recipient, message);
        }
    }
    trade_commit_text(binding, owner, trade_localized_message(binding->network, actions->failure_message, 1387));
    trade_commit_text(binding, other, trade_localized_message(binding->network, actions->failure_message, 1387));

    binding->base->rejected(binding->base->context, owner, other, plan);
}

static void trade_commit_gold_audit(void *context, const cg_character_runtime *owner, int32_t before, int32_t after)
{
    trade_commit_binding *binding = context;

    binding->base->gold_audit(binding->base->context, owner, before, after);
}

static void trade_commit_gold_updated(void *context, cg_character_runtime *owner)
{
    trade_commit_binding *binding = context;
    int slot = binding->slots[owner == binding->owner ? 0 : 1];

    if (!cg_login_network_send_status_mask(binding->network, slot, (int32_t)UINT32_C(0x88000000),
                                            binding->network->trade_actions->status)) binding->success = 0;
    binding->base->gold_updated(binding->base->context, owner);
}

static void trade_commit_completed(void *context, cg_character_runtime *owner, cg_character_runtime *other, int success)
{
    trade_commit_binding *binding = context;

    binding->base->completed(binding->base->context, owner, other, success);
}

static int trade_commit_item_number(void *context, const cg_character_runtime *owner, int slot)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_item_context *base = binding->base->items;

    if (base->number != NULL) return base->number(base->context, owner, slot);
    {
        int connection = binding->slots[owner == binding->owner ? 0 : 1];
        cg_character_inventory_entry *item = cg_character_pool_inventory_item(
            binding->network->connections[connection].character_pool, owner->number, 0, slot);

        return item == NULL ? -1 : item->number;
    }
}

static const cg_character_item *trade_commit_item(void *context, int number)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_item_context *base = binding->base->items;

    if (base->item != NULL) return base->item(base->context, number);
    {
        cg_item_pool *pool = cg_character_pool_items(binding->network->connections[binding->slots[0]].character_pool);
        cg_character_inventory_entry *item = cg_item_pool_get(pool, number);

        return item == NULL ? NULL : &item->item;
    }
}

static int trade_commit_item_detach(void *context, cg_character_runtime *owner, int slot, int number)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_item_context *base = binding->base->items;

    if (base->detach != NULL) return base->detach(base->context, owner, slot, number);
    {
        int connection = binding->slots[owner == binding->owner ? 0 : 1];
        cg_character_pool *pool = binding->network->connections[connection].character_pool;
        cg_character_inventory_entry detached;

        return cg_character_pool_detach_inventory(pool, owner->number, slot, &detached) == 1;
    }
}

static int trade_commit_item_attach(void *context, cg_character_runtime *owner, int slot, int number)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_item_context *base = binding->base->items;

    if (base->attach != NULL) return base->attach(base->context, owner, slot, number);
    {
        int connection = binding->slots[owner == binding->owner ? 0 : 1];

        return cg_character_pool_attach_inventory(binding->network->connections[connection].character_pool,
                                                    owner->number, slot, number);
    }
}

static cg_character_pet_slot *trade_commit_pet(void *context, int number)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_pet_context *base = binding->base->pets;

    if (base->pet != NULL) return base->pet(base->context, number);
    return cg_character_pool_pet_by_number(binding->network->connections[binding->slots[0]].character_pool, number);
}

static int trade_commit_pet_detach(void *context, cg_character_runtime *owner, int slot, int number)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_pet_context *base = binding->base->pets;
    cg_character_pet_slot detached;
    int connection = binding->slots[owner == binding->owner ? 0 : 1];

    if (base->detach != NULL) return base->detach(base->context, owner, slot, number);
    return cg_character_pool_detach_pet(binding->network->connections[connection].character_pool,
                                            owner->number, slot, &detached) == 1;
}

static int trade_commit_pet_attach(void *context, cg_character_runtime *owner, int number)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_pet_context *base = binding->base->pets;
    int connection = binding->slots[owner == binding->owner ? 0 : 1];

    if (base->attach != NULL) return base->attach(base->context, owner, number);
    return cg_character_pool_attach_pet(binding->network->connections[connection].character_pool, owner->number, number);
}

static void trade_commit_pet_object_removed(void *context, const cg_map_object *object)
{
    trade_commit_binding *binding = context;

    if (object == NULL) binding->success = 0;
    else cg_login_network_pet_mail_removed(binding->network, object);
}

static int trade_commit_pet_recall(void *context, cg_character_runtime *owner, int slot)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_pet_context *base = binding->base->pets;

    if (base->recall != NULL) return base->recall(base->context, owner, slot);
    {
        int connection = binding->slots[owner == binding->owner ? 0 : 1];
        cg_character_pool *pool = binding->network->connections[connection].character_pool;
        const cg_character_pet_slot *recalled = cg_character_pool_pet(pool, owner->number, 0, slot);
        cg_world_pet_status status = {0};
        char packet[128];
        size_t length;

        if (recalled == NULL || !cg_character_pool_recall_pet(pool, owner->number, slot,
                                            trade_commit_pet_object_removed, NULL, binding)) return 0;
        if (owner->work_4148 == 0) {
            const cg_character_pet_slot *pet = cg_character_pool_pet(pool, owner->number, 0, slot);

            if (pet != NULL) status.numbers[21] = pet->pet.fields[70];
            if (!cg_world_protocol_pet_status(slot, pet == NULL ? NULL : &status, 0x1000000,
                                                packet, sizeof(packet), &length) ||
                !cg_login_network_emit(binding->network, connection, packet, length)) binding->success = 0;
        }
        base->recall_audit(base->context, owner, recalled);
        return 1;
    }
}

static int riding_dismount_ready(const cg_login_network *network)
{
    const cg_character_riding_skill_context *configured;

    if (network == NULL || network->connections == NULL || network->riding == NULL ||
        network->riding->status == NULL || network->riding->skill == NULL) return 0;
    configured = network->riding->skill;
    if (configured->dismount == NULL || configured->mount == NULL) return 0;
    if (configured->dismount->recalculate == NULL &&
        (configured->calculation == NULL || network->riding->loyalty == NULL)) return 0;
    if (configured->dismount->skill_updated == NULL &&
        (configured->calculation == NULL || network->riding->skill_experience == NULL ||
         network->riding->skills == NULL || network->riding->skill_display == NULL)) return 0;
    return 1;
}

static int trade_commit_pet_dismount(void *context, cg_character_runtime *owner)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_pet_context *base = binding->base->pets;

    if (base->dismount != NULL) return base->dismount(base->context, owner);
    if (cg_login_network_dismount(binding->network, owner) < 0) {
        binding->success = 0;
        return owner->work_7d8 == -1;
    }
    return 1;
}

static const cg_login_selection_context *trade_pet_selection(const cg_login_network *network)
{
    const cg_login_selection_context *selection;

    if (network->inventory_actions == NULL || network->inventory_actions->selection == NULL) return NULL;
    selection = network->inventory_actions->selection;
    if (selection->calculation == NULL || selection->calculation->stats == NULL ||
        selection->calculation->suits == NULL || selection->calculation->limits == NULL ||
        selection->loyalty == NULL) return NULL;
    return selection;
}

static int trade_commit_pet_recalculate(void *context, cg_character_pet_slot *pet)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_pet_context *base = binding->base->pets;

    if (base->recalculate != NULL) return base->recalculate(base->context, pet);
    {
        cg_character_pool *pool = binding->network->connections[binding->slots[0]].character_pool;
        const cg_login_selection_context *selection = trade_pet_selection(binding->network);
        cg_character_runtime *owner;
        int slot;

        if (selection == NULL || pet == NULL || cg_character_pool_pet_by_number(pool, pet->number) != pet) return 0;
        owner = cg_character_pool_pet_owner(pool, pet->number);
        if (owner == NULL) return 0;
        for (slot = 0; slot < 5 && cg_character_pool_pet(pool, owner->number, 0, slot) != pet; ++slot) {}
        if (slot == 5 || !cg_character_pool_recalculate_pet(pool, owner->number, slot,
                selection->calculation->stats, selection->calculation->suits, selection->calculation->limits,
                selection->loyalty, selection->calculation->riding_options)) return 0;
        return cg_character_pet_prepare_head_covers(pet, selection->head_covers,
                                                        selection->head_gear, selection->head_mode);
    }
}

static void trade_commit_pet_audit(void *context, const cg_character_runtime *owner,
                                    const cg_character_pet_slot *pet, int received)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_pet_context *base = binding->base->pets;

    base->audit(base->context, owner, pet, received);
}

static int trade_commit_context_valid(cg_login_network *network, cg_character_pool *pool,
                                        const cg_character_trade_commit_context *base)
{
    cg_character_trade_commit_context commit;
    cg_character_trade_item_context items;
    cg_character_trade_pet_context pets;

    if (base == NULL || base->items == NULL || base->pets == NULL) return 0;
    items = *base->items;
    if ((items.number == NULL || items.item == NULL || items.detach == NULL || items.attach == NULL) &&
        cg_character_pool_items(pool) == NULL) return 0;
    items.number = trade_commit_item_number;
    items.item = trade_commit_item;
    items.detach = trade_commit_item_detach;
    items.attach = trade_commit_item_attach;
    pets = *base->pets;
    if ((pets.pet == NULL || pets.detach == NULL || pets.attach == NULL) &&
        cg_character_pool_pet_capacity(pool) == 0) return 0;
    pets.pet = trade_commit_pet;
    pets.detach = trade_commit_pet_detach;
    pets.attach = trade_commit_pet_attach;
    if (pets.recall == NULL && (pets.recall_audit == NULL ||
        network->world == NULL || network->world->objects == NULL)) return 0;
    pets.recall = trade_commit_pet_recall;
    if (pets.dismount == NULL && !riding_dismount_ready(network)) return 0;
    pets.dismount = trade_commit_pet_dismount;
    if (pets.recalculate == NULL && (trade_pet_selection(network) == NULL ||
        cg_character_pool_pet_capacity(pool) == 0)) return 0;
    pets.recalculate = trade_commit_pet_recalculate;
    commit = *base;
    commit.items = &items;
    commit.pets = &pets;
    return cg_character_trade_commit_context_valid(&commit);
}

static void trade_commit_item_audit(void *context, const cg_character_runtime *owner, int number, int received)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_item_context *base = binding->base->items;

    base->audit(base->context, owner, number, received);
}

static void trade_commit_items_updated(void *context, cg_character_runtime *owner,
                                        const int *slots, size_t count, int recalculate)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_item_context *base = binding->base->items;
    int slot = binding->slots[owner == binding->owner ? 0 : 1];
    cg_login_inventory_context inventory = *binding->network->trade_actions->inventory;

    base->updated(base->context, owner, slots, count, recalculate);
    if (recalculate) {
        if (owner->work_4148 == 0 &&
            !cg_login_network_send_status(binding->network, slot, binding->network->connections[slot].session.serial,
                                            0x07ff1c1e, -1, binding->network->trade_actions->status)) binding->success = 0;
        cg_login_network_character_party(binding->network, owner);
    }
    inventory.current_time = (uint32_t)binding->network->current_time;
    if (count != 0 && owner->work_4148 == 0 &&
        !cg_login_network_send_inventory(binding->network, slot, binding->network->connections[slot].session.serial,
                                            slots, count, &inventory)) binding->success = 0;
}

static void trade_commit_pet_battle_updated(void *context, cg_character_runtime *owner, int pet_slot)
{
    trade_commit_binding *binding = context;
    const cg_login_character_status_context *status = binding->network->trade_actions->status;
    const cg_character_trade_pet_context *base = binding->base->pets;
    int slot = binding->slots[owner == binding->owner ? 0 : 1];

    if (!cg_login_network_send_pet_status(binding->network, slot, binding->network->connections[slot].session.serial,
            pet_slot, 0x01000000, status->experience, status->use_custom_experience,
            status->maximum_level)) binding->success = 0;
    base->battle_updated(base->notification_context == NULL ? base->context : base->notification_context, owner, pet_slot);
}

static void trade_commit_pet_appearance_updated(void *context, cg_character_runtime *owner)
{
    trade_commit_binding *binding = context;
    const cg_character_trade_pet_context *base = binding->base->pets;

    if (binding->network->world != NULL && !broadcast_entry_object(binding->network, owner)) binding->success = 0;
    base->appearance_updated(base->notification_context == NULL ? base->context : base->notification_context, owner);
}

static void trade_commit_pets_updated(void *context, cg_character_runtime *owner, const int *slots, size_t count)
{
    trade_commit_binding *binding = context;
    const cg_login_trade_context *actions = binding->network->trade_actions;
    const cg_character_trade_pet_context *base = binding->base->pets;
    int slot = binding->slots[owner == binding->owner ? 0 : 1];
    int32_t serial = binding->network->connections[slot].session.serial;
    size_t i;

    for (i = 0; i < count; ++i) {
        if (!cg_login_network_send_pet_status(binding->network, slot, serial, slots[i], -1,
                actions->status->experience, actions->status->use_custom_experience,
                actions->status->maximum_level)) binding->success = 0;
        if (!cg_login_network_send_pet_details(binding->network, slot, serial, slots[i], -1)) binding->success = 0;
        if (!cg_login_network_send_pet_skills(binding->network, slot, serial, slots[i], actions->pet_skills)) binding->success = 0;
        if (!cg_login_network_send_pet_points(binding->network, slot, serial, slots[i], 1)) binding->success = 0;
    }
    base->updated(base->notification_context == NULL ? base->context : base->notification_context, owner, slots, count);
}

int cg_login_network_confirm_trade(cg_login_network *network, int slot, int32_t command)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    cg_character_pool *pool;
    size_t i;
    char packet[4096];
    size_t length;

    if (command == 0) return cg_login_network_cancel_trade(network, slot);
    if (owner == NULL) return 0;
    if (owner->trade.partner_fd < 0) return 1;
    pool = network->connections[slot].character_pool;
    for (i = 0; i < network->count && i <= INT_MAX; ++i) {
        cg_character_runtime *other;
        int changed;
        int ready;
        int result;
        int sent;
        trade_commit_binding binding;
        cg_character_trade_commit_context commit;
        cg_character_trade_item_context items;
        cg_character_trade_pet_context pets;

        if (!network->connections[i].session.active || network->connections[i].session.closing ||
            network->connections[i].socket_fd != owner->trade.partner_fd) continue;
        other = item_target_character(network, (int)i);
        if (other == NULL || network->connections[i].character_pool != pool) return 1;
        if (!cg_character_pool_trade_reachable(pool, owner->number, other->number)) {
            return send_trade_cancel(network, (int)i, other);
        }
        if (owner->trade.phase == 1 && other->trade.phase == 2 &&
            (network->trade_actions == NULL || network->trade_actions->status == NULL ||
             network->trade_actions->inventory == NULL ||
             network->trade_actions->pet_skills == NULL ||
             !trade_commit_context_valid(network, pool, network->trade_actions->commit))) return 0;
        result = cg_character_pool_confirm_trade(pool, owner->number, other->number,
                    network->connections[slot].socket_fd, network->connections[i].socket_fd, &changed, &ready);
        if (result < 0) return 0;
        if (result == 0) {
            sent = send_trade_cancel(network, (int)i, other);
            return cg_world_protocol_trade_status(0, packet, sizeof(packet), &length) &&
                        cg_login_network_emit(network, slot, packet, length) && sent;
        }
        if (!changed) return 1;
        if (!ready) {
            return cg_world_protocol_trade_status(1, packet, sizeof(packet), &length) &&
                        cg_login_network_emit(network, (int)i, packet, length);
        }
        if (network->trade_actions == NULL || network->trade_actions->commit == NULL) return 0;
        binding.network = network;
        binding.base = network->trade_actions->commit;
        binding.owner = owner;
        binding.slots[0] = slot;
        binding.slots[1] = (int)i;
        binding.success = 1;
        commit = *binding.base;
        items = *binding.base->items;
        items.number = trade_commit_item_number;
        items.item = trade_commit_item;
        items.detach = trade_commit_item_detach;
        items.attach = trade_commit_item_attach;
        items.audit = trade_commit_item_audit;
        items.updated = trade_commit_items_updated;
        items.context = &binding;
        commit.items = &items;
        pets = *binding.base->pets;
        pets.pet = trade_commit_pet;
        pets.detach = trade_commit_pet_detach;
        pets.attach = trade_commit_pet_attach;
        pets.recall = trade_commit_pet_recall;
        pets.dismount = trade_commit_pet_dismount;
        pets.recalculate = trade_commit_pet_recalculate;
        pets.audit = trade_commit_pet_audit;
        pets.context = &binding;
        pets.battle_updated = trade_commit_pet_battle_updated;
        pets.appearance_updated = trade_commit_pet_appearance_updated;
        pets.updated = trade_commit_pets_updated;
        pets.notification_context = &binding;
        commit.pets = &pets;
        commit.rejected = trade_commit_rejected;
        commit.gold_audit = trade_commit_gold_audit;
        commit.gold_updated = trade_commit_gold_updated;
        commit.completed = trade_commit_completed;
        commit.context = &binding;
        result = cg_character_pool_commit_trade(pool, owner->number, other->number, &commit);
        if (result < 0) return 0;
        if (result == 0) {
            sent = send_trade_cancel(network, slot, owner);
            return send_trade_cancel(network, (int)i, other) && sent && binding.success;
        }
        sent = binding.success;
        if (owner->work_4148 == 0 &&
            (!cg_world_protocol_zd(trade_localized_message(network, network->trade_success_message, 1386),
                                    packet, sizeof(packet), &length) ||
             !cg_login_network_emit(network, slot, packet, length))) sent = 0;
        if (!cg_world_protocol_trade_status(2, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, slot, packet, length)) sent = 0;
        if (other->work_4148 == 0 &&
            (!cg_world_protocol_zd(trade_localized_message(network, network->trade_success_message, 1386),
                                    packet, sizeof(packet), &length) ||
             !cg_login_network_emit(network, (int)i, packet, length))) sent = 0;
        if (!cg_world_protocol_trade_status(2, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, (int)i, packet, length)) sent = 0;
        return sent;
    }
    return 1;
}

int cg_login_network_request_trade(cg_login_network *network, int slot, int index)
{
    cg_character_runtime *character = item_target_character(network, slot);
    cg_character_pool *pool;
    cg_character_runtime *target;
    char packet[1024];
    size_t length;
    size_t i;
    int result;

    if (character == NULL) return 0;
    if (index < 0 || index >= 10) return 1;
    pool = network->connections[slot].character_pool;
    target = cg_character_pool_get(pool, character->item_targets[index]);
    if (target == NULL || target->state.integers[0] != 1 ||
        (target->state.data_flags & 0x80u) == 0 || character->work_698 != 0 || target->work_698 != 0) return 1;
    if (target->trade.partner_fd > 0) {
        if (character->work_4148 == 0) {
            char message[256];
            int written;

            if (memchr(target->state.name, '\0', sizeof(target->state.name)) == NULL) return 0;
            written = snprintf(message, sizeof(message), trade_localized_message(network, network->trade_busy_message, 1388), target->state.name);
            if (written < 0) return 0;
            if (!cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
                !cg_login_network_emit(network, slot, packet, length)) return 0;
        }
        return cg_world_protocol_trade_status(0, packet, sizeof(packet), &length) &&
                    cg_login_network_emit(network, slot, packet, length);
    }
    if (!cg_character_pool_trade_reachable(pool, character->number, target->number)) return 1;
    if (target->work_4148 != 0) return 1;
    for (i = 0; i < network->count && i <= INT_MAX; ++i) {
        if (network->connections[i].character_pool != pool || item_target_character(network, (int)i) != target) continue;
        if (memchr(character->state.name, '\0', sizeof(character->state.name)) == NULL) return 0;
        result = cg_character_pool_begin_trade(pool, character->number, target->number,
                            network->connections[slot].socket_fd, network->connections[i].socket_fd);
        if (result < 0) return 0;
        if (result != 1) return 1;
        return cg_world_protocol_trade_request(character->state.name, character->state.integers[8],
                                                packet, sizeof(packet), &length) &&
                    cg_login_network_emit(network, (int)i, packet, length);
    }
    return 1;
}

int cg_login_network_send_trade_targets(cg_login_network *network, int slot)
{
    cg_character_runtime *character = item_target_character(network, slot);
    cg_character_pool *pool;
    const char *names[10];
    char packet[4110];
    size_t count;
    size_t length;
    size_t i;

    if (character == NULL) return 0;
    pool = network->connections[slot].character_pool;
    if (!cg_character_pool_build_trade_targets(pool, character->number, &count)) return 0;
    if (count == 0) {
        if (character->work_4148 != 0) return 1;
        return cg_world_protocol_zd(trade_localized_message(network, network->trade_empty_message, 1384),
                                    packet, sizeof(packet), &length) &&
                    cg_login_network_emit(network, slot, packet, length);
    }
    for (i = 0; i < count; ++i) {
        cg_character_runtime *target = cg_character_pool_get(pool, character->item_targets[i]);

        if (target == NULL || memchr(target->state.name, '\0', sizeof(target->state.name)) == NULL) return 0;
        names[i] = target->state.name;
    }
    return cg_world_protocol_trade_targets(names, count, packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_item_targets(cg_login_network *network, int slot, int mode, int tech_type)
{
    cg_character_runtime *character = item_target_character(network, slot);
    cg_character_pool *pool;
    char payload[2048] = {0};
    char packet[4110];
    size_t base;
    size_t count;
    size_t used = 0;
    size_t i;
    size_t length;

    if (character == NULL) return 0;
    if (character->work_4148 != 0) return 1;
    pool = network->connections[slot].character_pool;
    if (cg_character_pool_build_item_targets(pool, character->number, mode, tech_type,
                                                network->target_actions, &base, &count) != 1) return 0;
    for (i = base; i < count; ++i) {
        if (!item_target_record(pool, character->item_targets[i], 0, 0,
                                payload + used, sizeof(payload) - used, &length)) return 0;
        used += length;
    }
    return cg_world_protocol_target_list(payload, 0, mode, packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_item_target(cg_login_network *network, int slot, int index, int mode)
{
    cg_character_runtime *character = item_target_character(network, slot);
    cg_character_pool *pool;
    char payload[2048] = {0};
    char packet[4110];
    size_t used = 0;
    size_t i;
    size_t length;
    int selected;

    if (character == NULL) return 0;
    if (character->work_4148 != 0) return 1;
    pool = network->connections[slot].character_pool;
    selected = cg_character_pool_select_item_target(pool, character->number, index, network->target_actions);
    if (selected < 0) return 0;
    if (selected && character->item_targets[0] != character->number) {
        for (i = 0; i < 10 && character->item_targets[i] >= 0; ++i) {
            if (i == 0 && character->item_targets[i] == character->number) continue;
            if (!item_target_record(pool, character->item_targets[i], 1, i != 0,
                                    payload + used, sizeof(payload) - used, &length)) return 0;
            used += length;
        }
    }
    return cg_world_protocol_target_list(payload, 1, mode, packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length);
}

void cg_login_network_character_entered(void *context, cg_character_runtime *character,
                                        const cg_character_walk_origin *origin)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL || origin == NULL) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (cg_character_pool_get(connection->character_pool, connection->character_number) == character) {
            send_entered_at(network, (int)i, origin->x_step, origin->y_step, origin);
            return;
        }
    }
}

void cg_login_network_character_departed(void *context, cg_character_runtime *character,
                                        const cg_character_walk_origin *origin)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL || origin == NULL) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (cg_character_pool_get(connection->character_pool, connection->character_number) == character) {
            queue_departed_at(network, (int)i, origin->x_step, origin->y_step, origin);
            if (character->work_4148 == 0) cg_login_network_flush_removals(network, (int)i);
            return;
        }
    }
}

typedef struct {
    cg_login_network *network;
    cg_character_pool *pool;
    cg_map_object source;
    int departing;
} pet_visibility_context;

static int notify_pet_visibility(void *context, const cg_map_object *object)
{
    pet_visibility_context *visibility = context;
    cg_login_network *network = visibility->network;
    size_t i;

    if (object->fields[0] != 1) return 1;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;
        const cg_character_runtime *recipient;

        if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1 ||
            connection->character_pool != visibility->pool || connection->character_number != object->fields[1]) continue;
        recipient = cg_character_pool_get(connection->character_pool, connection->character_number);
        if (recipient == NULL || recipient->state.integers[0] != 1 || recipient->map_object != object->number ||
            recipient->work_4148 != 0 || recipient->source != connection->loaded_character ||
            connection->world_character != &recipient->state) continue;
        if (visibility->departing) {
            if (recipient->work_698 != 0) continue;
            cg_login_network_queue_removal(network, (int)i, visibility->source.number);
            if (!cg_login_network_flush_motions(network, (int)i) ||
                !cg_login_network_flush_removals(network, (int)i)) return 0;
        } else {
            const char *records[1];
            char record[512] = {0};
            char packet[1040];
            size_t length;
            int visible;

            if ((recipient->other_flags & (1u << 6)) != 0) continue;
            visible = network->world->object_display(network->world->object_context, &recipient->state,
                                                        &visibility->source, record, sizeof(record));
            if (visible < 0 || memchr(record, '\0', sizeof(record)) == NULL) return 0;
            if (visible == 0) continue;
            records[0] = record;
            if (!cg_world_protocol_objects(records, 1, packet, sizeof(packet), &length) ||
                !cg_login_network_flush_removals(network, (int)i) ||
                !cg_login_network_emit(network, (int)i, packet, length)) return 0;
        }
    }
    return 1;
}

static void pet_visibility(cg_login_network *network, cg_character_pet_slot *pet,
                            const cg_character_walk_origin *origin, int departing)
{
    pet_visibility_context visibility;
    const cg_map_object *object;
    size_t i;

    if (network == NULL || network->connections == NULL || network->world == NULL ||
        network->world->objects == NULL || (!departing && network->world->object_display == NULL) ||
        pet == NULL || !pet->present || pet->pet.fields[0] != 3 || pet->work_698 != 0 || origin == NULL ||
        origin->x_step < -1 || origin->x_step > 1 || origin->y_step < -1 || origin->y_step > 1) return;
    object = cg_map_objects_get(network->world->objects, pet->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != pet->number ||
        object->fields[2] != pet->pet.fields[3] || object->fields[5] != pet->pet.fields[4] ||
        object->fields[3] != pet->pet.fields[5] || object->fields[4] != pet->pet.fields[6]) return;
    visibility.network = network;
    visibility.source = *object;
    visibility.departing = departing;
    for (i = 0; i < network->count; ++i) {
        visibility.pool = network->connections[i].character_pool;
        if (cg_character_pool_pet_by_number(visibility.pool, pet->number) != pet) continue;
        if (departing) {
            cg_map_objects_visit_departed(network->world->objects, origin->group, origin->floor,
                                            object->fields[3], object->fields[4], origin->x_step, origin->y_step,
                                            notify_pet_visibility, &visibility);
        } else {
            cg_map_objects_visit_entered(network->world->objects, origin->group, origin->floor,
                                            object->fields[3], object->fields[4], origin->x_step, origin->y_step,
                                            notify_pet_visibility, &visibility);
        }
        return;
    }
}

void cg_login_network_pet_entered(void *context, cg_character_pet_slot *pet,
                                    const cg_character_walk_origin *origin)
{
    pet_visibility(context, pet, origin, 0);
}

void cg_login_network_pet_departed(void *context, cg_character_pet_slot *pet,
                                    const cg_character_walk_origin *origin)
{
    pet_visibility(context, pet, origin, 1);
}

static int dispatch_character_event(cg_login_network *network, cg_character_pool *pool,
                                    const cg_character_runtime *character, const cg_map_object *source,
                                    int event, int include_self, const char *record, size_t length)
{
    cg_map_object origin;
    int dx;
    int dy;

    if (record == NULL && network->item_watch == NULL && network->gold_watch == NULL &&
        network->pet_watch_expiry == NULL) return 1;
    if (character == NULL || source == NULL) return 0;
    if ((character->other_flags & (1u << 6)) != 0) return 1;
    origin = *source;
    for (dx = -11; dx <= 11; ++dx) {
        for (dy = -11; dy <= 11; ++dy) {
            int64_t x = (int64_t)origin.fields[3] + dx;
            int64_t y = (int64_t)origin.fields[4] + dy;
            const cg_map_object *object;

            if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX) continue;
            object = cg_map_objects_first(network->world->objects, (unsigned)origin.fields[2],
                                            origin.fields[5], (int)x, (int)y);
            while (object != NULL) {
                size_t next = object->next;

                if (object->fields[0] == 2 && network->item_watch != NULL) {
                    if (!watch_ground_item(network, pool,
                            object->number, origin.number)) return 0;
                } else if (object->fields[0] == 3 && network->gold_watch != NULL) {
                    if (!watch_ground_gold(network, pool, object->number)) return 0;
                } else if (object->fields[0] == 1 && network->pet_watch_expiry != NULL &&
                            cg_character_pool_pet_by_number(pool, object->fields[1]) != NULL) {
                    if (!watch_ground_pet(network, pool, object->number,
                            origin.number, event)) return 0;
                } else if (object->fields[0] == 1 && record != NULL) {
                    size_t i;

                    for (i = 0; i < network->count; ++i) {
                        cg_login_connection *peer = network->connections + i;
                        const cg_character_runtime *recipient;

                        if (peer->socket_fd < 0 || !peer->session.active || peer->session.closing ||
                            peer->session.connection_type != 2 || peer->session.phase != 1 ||
                            peer->character_pool != pool ||
                            peer->character_number != object->fields[1]) continue;
                        recipient = cg_character_pool_get(peer->character_pool, peer->character_number);
                        if (recipient == NULL || recipient->map_object != object->number ||
                            recipient->work_4148 != 0 || recipient->source != peer->loaded_character ||
                            peer->world_character != &recipient->state ||
                            (recipient == character && (include_self & 1) == 0) ||
                            !cg_character_pool_player_event_visible(peer->character_pool,
                                character->number, recipient->number, event)) continue;
                        cg_login_network_queue_motion(network, (int)i, record, length);
                    }
                }
                object = next == SIZE_MAX || next > INT_MAX ? NULL :
                            cg_map_objects_get(network->world->objects, (int)next);
            }
        }
    }
    return 1;
}

static int dispatch_player_event(cg_login_network *network, int slot, const cg_map_object *source,
                                    int event, int include_self, const char *record, size_t length)
{
    return dispatch_character_event(network, network->connections[slot].character_pool,
        item_target_character(network, slot), source, event, include_self, record, length);
}

int cg_login_network_character_parameter(cg_login_network *network, cg_character_pool *pool,
                                            int number, int event, int include_self, int32_t value)
{
    cg_character_runtime *character;
    const cg_map_object *object;
    char record[128];
    size_t length;

    if (network == NULL || (network->count != 0 && network->connections == NULL) || network->world == NULL ||
        network->world->objects == NULL || pool == NULL) return 0;
    character = cg_character_pool_get(pool, number);
    if (character == NULL || character->state.integers[0] != 1) return 0;
    if ((character->other_flags & (1u << 6)) != 0) return 1;
    object = cg_map_objects_get(network->world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != character->number ||
        object->fields[2] != character->state.integers[3] ||
        object->fields[5] != character->state.integers[4] ||
        object->fields[3] != character->state.integers[5] ||
        object->fields[4] != character->state.integers[6]) return 0;
    if (!cg_world_protocol_parameter_record(object->number, object->fields[3], object->fields[4],
        event, character->state.integers[7], value, record, sizeof(record), &length)) return 0;
    return dispatch_character_event(network, pool, character, object, event, include_self, record, length);
}

int cg_login_network_character_action_event(cg_login_network *network, cg_character_pool *pool,
                                               int number, int event, int include_self)
{
    cg_character_runtime *character;
    const cg_map_object *object;
    char record[128];
    size_t length;

    if (network == NULL || (network->count != 0 && network->connections == NULL) || network->world == NULL ||
        network->world->objects == NULL || pool == NULL ||
        (event != 0 && (event < 2 || event > 19) && event != 30 && event != 31 && event != 50 && event != 51)) return 0;
    character = cg_character_pool_get(pool, number);
    if (character == NULL || character->state.integers[0] != 1) return 0;
    if ((character->other_flags & (1u << 6)) != 0) return 1;
    object = cg_map_objects_get(network->world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != number ||
        object->fields[2] != character->state.integers[3] || object->fields[5] != character->state.integers[4] ||
        object->fields[3] != character->state.integers[5] || object->fields[4] != character->state.integers[6]) return 0;
    if (!cg_world_protocol_action_record(object->number, object->fields[3], object->fields[4],
        event, character->state.integers[7], record, sizeof(record), &length)) return 0;
    return dispatch_character_event(network, pool, character, object, event, include_self, record, length);
}

static int broadcast_player_event(cg_login_network *network, int slot, int event,
                                    int include_self, int parameter, int32_t value, const int32_t values[3])
{
    cg_login_connection *connection;
    const cg_character_runtime *character;
    const cg_map_object *object;
    char record[128];
    size_t length;

    if (network == NULL || network->connections == NULL || network->world == NULL ||
        network->world->objects == NULL || slot < 0 || (size_t)slot >= network->count) return 0;
    connection = network->connections + slot;
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 0;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->state.integers[0] != 1 ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state) return 0;
    if ((character->other_flags & (1u << 6)) != 0) return 1;
    object = cg_map_objects_get(network->world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != character->number ||
        object->fields[2] != character->state.integers[3] ||
        object->fields[5] != character->state.integers[4] ||
        object->fields[3] != character->state.integers[5] ||
        object->fields[4] != character->state.integers[6]) return 0;
    if (values != NULL) {
        if (!cg_world_protocol_parameters_record(object->number, object->fields[3], object->fields[4],
                event, character->state.integers[7], values, record, sizeof(record), &length)) return 0;
    } else if (parameter) {
        if (!cg_world_protocol_parameter_record(object->number, object->fields[3], object->fields[4],
                event, character->state.integers[7], value, record, sizeof(record), &length)) return 0;
    } else {
        if (!cg_world_protocol_action_record(object->number, object->fields[3], object->fields[4],
                event, character->state.integers[7], record, sizeof(record), &length)) return 0;
    }
    return dispatch_player_event(network, slot, object, event, include_self, record, length);
}

int cg_login_network_broadcast_walk(cg_login_network *network, int slot, int32_t speed)
{
    return broadcast_player_event(network, slot, 1, 1, 1, speed, NULL);
}

int cg_login_network_broadcast_action(cg_login_network *network, int slot, int event, int include_self)
{
    if (event != 0 && (event < 2 || event > 19) && event != 30 && event != 31 && event != 50 && event != 51) return 0;
    return broadcast_player_event(network, slot, event, include_self, 0, 0, NULL);
}

int cg_login_network_broadcast_parameters(cg_login_network *network, int slot, int event,
                                            int include_self, const int32_t values[3])
{
    if (values == NULL) return 0;
    return broadcast_player_event(network, slot, event, include_self, 1, 0, values);
}

void cg_login_network_character_action(void *context, cg_character_runtime *character, int event, int include_self)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (cg_character_pool_get(connection->character_pool, connection->character_number) == character) {
            cg_login_network_broadcast_action(network, (int)i, event, include_self);
            return;
        }
    }
}

void cg_login_network_character_walk(void *context, cg_character_runtime *character, int32_t speed)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (cg_character_pool_get(connection->character_pool, connection->character_number) == character) {
            cg_login_network_broadcast_walk(network, (int)i, speed);
            return;
        }
    }
}

int cg_login_network_send_party_member(cg_login_network *network, int slot, int32_t serial, int member_slot)
{
    cg_character_runtime *owner;
    const cg_character_runtime *member;
    int32_t values[5];
    char packet[288];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial || (unsigned)member_slot >= 5u) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    member = cg_character_pool_party_member(network->connections[slot].character_pool, owner->number, member_slot);
    if (member == NULL) {
        if (!cg_world_protocol_party_member(member_slot, NULL, NULL, packet, sizeof(packet), &length)) return 0;
    } else {
        if (memchr(member->state.name, '\0', sizeof(member->state.name)) == NULL) return 0;
        values[0] = member->map_object;
        values[1] = member->state.integers[8];
        values[2] = member->status.values[0];
        values[3] = member->state.integers[9];
        values[4] = member->state.integers[10];
        if (!cg_world_protocol_party_member(member_slot, values, member->state.name,
                                            packet, sizeof(packet), &length)) return 0;
    }
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_party_roster(cg_login_network *network, cg_character_pool *pool, int number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int members[5];
    int32_t objects[5];
    int32_t values[5][4];
    int count;
    int i;
    char packet[1400];
    size_t length;
    size_t slot;
    int success = 1;

    if (network == NULL || network->connections == NULL || owner == NULL || owner->state.integers[0] != 1) return 0;
    if (owner->work_82c == 0) return 1;
    count = cg_character_pool_party_members(pool, number, members);
    if (count < 0) return 0;
    for (i = 0; i < count; ++i) {
        const cg_character_runtime *member = cg_character_pool_get(pool, members[i]);

        if (member == NULL) return 0;
        objects[i] = member->map_object;
        values[i][0] = member->state.integers[9];
        values[i][1] = member->status.values[0];
        values[i][2] = member->state.integers[10];
        values[i][3] = member->status.values[1];
    }
    if (!cg_world_protocol_party_roster(objects, (const int32_t (*)[4])values, (size_t)count,
                                        packet, sizeof(packet), &length)) return 0;
    for (i = 0; i < count; ++i) {
        const cg_character_runtime *member = cg_character_pool_get(pool, members[i]);

        if (member == NULL || member->state.integers[0] != 1 || member->work_4148 != 0) continue;
        for (slot = 0; slot < network->count; ++slot) {
            if (network->connections[slot].character_pool == pool && item_target_character(network, (int)slot) == member) {
                if (!cg_login_network_emit(network, (int)slot, packet, length)) success = 0;
                break;
            }
        }
    }
    return success;
}

void cg_login_network_character_party(void *context, cg_character_runtime *character)
{
    cg_login_network *network = context;
    cg_character_pool *pool = NULL;
    cg_character_runtime *leader;
    int32_t values[4];
    char packet[256];
    size_t length;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL ||
        character->state.integers[0] != 1 || character->work_82c == 0) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (cg_character_pool_get(connection->character_pool, connection->character_number) == character) {
            pool = connection->character_pool;
            break;
        }
    }
    if (pool == NULL) return;
    leader = character->work_82c == 1 ? character : cg_character_pool_get(pool, character->party_members[0]);
    if (leader == NULL) return;
    values[0] = character->state.integers[9];
    values[1] = character->status.values[0];
    values[2] = character->state.integers[10];
    values[3] = character->status.values[1];
    if (!cg_world_protocol_party_status(character->map_object, values, packet, sizeof(packet), &length)) return;
    for (i = 0; i < 5; ++i) {
        cg_character_runtime *member = cg_character_pool_get(pool, leader->party_members[i]);
        size_t slot;

        if (member == NULL || member->state.integers[0] != 1 || member->work_4148 != 0) continue;
        for (slot = 0; slot < network->count; ++slot) {
            cg_login_connection *connection = network->connections + slot;

            if (connection->socket_fd >= 0 && connection->character_pool == pool &&
                cg_character_pool_get(pool, connection->character_number) == member &&
                member->source == connection->loaded_character && connection->world_character == &member->state) {
                cg_login_network_emit(network, (int)slot, packet, length);
                break;
            }
        }
    }
}

void cg_login_network_character_injury(void *context, cg_character_runtime *character)
{
    cg_login_network *network = context;
    int injured;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL || character->state.integers[0] != 1) return;
    injured = character->state.integers[38] != 0;

    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (cg_character_pool_get(connection->character_pool, connection->character_number) == character) {
            if (!injured) {
                const cg_character_pet_slot *pet = cg_character_pool_pet(connection->character_pool,
                                                    character->number, 0, character->work_7d8);

                if (pet != NULL) injured = entered_injury_class(pet->pet.fields[38]) != 0;
            }
            broadcast_player_event(network, (int)i, 45, 1, 1, injured, NULL);
            return;
        }
    }
}

void cg_login_network_display_pet_injury(void *context, cg_character_runtime *character, int pet_slot)
{
    cg_login_network *network = context;
    cg_character_pet_slot *pet;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL ||
        character->state.integers[0] != 1 || character->work_4148 != 0 || character->work_82c != 0 ||
        pet_slot == -1 || pet_slot != character->display_pet) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (cg_character_pool_get(connection->character_pool, connection->character_number) == character) {
            pet = cg_character_pool_pet(connection->character_pool, character->number, 0, pet_slot);
            if (pet == NULL) return;
            broadcast_player_event(network, (int)i, 48, 1, 1, pet->pet.fields[38] != 0, NULL);
            return;
        }
    }
}

int cg_login_network_character_connection(void *context, const cg_character_runtime *character, int *type, int *phase)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL || type == NULL || phase == NULL ||
        character->state.integers[0] != 1 || character->work_4148 != 0) return 0;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == character &&
            character->source == connection->loaded_character && connection->world_character == &character->state) {
            *type = connection->session.connection_type;
            *phase = connection->session.phase;
            return 1;
        }
    }
    return 0;
}

void cg_login_network_character_area(void *context, cg_character_runtime *character)
{
    cg_login_network *network = context;
    char packet[128];
    size_t length;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL || character->work_4148 != 0 ||
        !cg_world_protocol_oahi(character->area.values[0], character->area.values[1],
                                packet, sizeof(packet), &length)) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == character &&
            character->source == connection->loaded_character && connection->world_character == &character->state) {
            cg_login_network_emit(network, (int)i, packet, length);
            return;
        }
    }
}

void cg_login_network_character_cell(void *context, cg_character_runtime *character)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || network->connections == NULL || network->world == NULL || character == NULL) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == character &&
            character->source == connection->loaded_character && connection->world_character == &character->state) {
            cg_world_map_service_send_cell(network->world, &character->state, (int)i, cg_login_network_emit, network);
            return;
        }
    }
}

void cg_login_network_character_position(void *context, cg_character_runtime *character)
{
    cg_login_network *network = context;
    char packet[64];
    size_t length;
    size_t i;

    if (network == NULL || network->connections == NULL || character == NULL || character->work_4148 != 0 ||
        !cg_world_protocol_position(character->state.integers[5], character->state.integers[6],
                                    character->state.integers[7], packet, sizeof(packet), &length)) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == character &&
            character->source == connection->loaded_character && connection->world_character == &character->state) {
            cg_login_network_emit(network, (int)i, packet, length);
            return;
        }
    }
}

void cg_login_network_character_projected(void *context, cg_character_runtime *character,
                                            unsigned group, int floor, int x, int y, int target_x, int target_y)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || network->connections == NULL || network->world == NULL ||
        character == NULL || character->work_4148 != 0) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == character &&
            character->source == connection->loaded_character && connection->world_character == &character->state) {
            cg_world_map_service_send_projected(network->world, group, floor, x, y, target_x, target_y,
                                                (int)i, cg_login_network_emit, network);
            return;
        }
    }
}

void cg_login_network_character_step_projected(void *context, cg_character_runtime *character,
                                                const cg_character_walk_origin *origin)
{
    if (character == NULL || origin == NULL) return;
    cg_login_network_character_projected(context, character, origin->group, origin->floor,
                                            origin->x, origin->y, character->state.integers[5], character->state.integers[6]);
}

int cg_login_network_accept(cg_login_network *network, int listener, int no_delay)
{
    char ip[16];
    int socket_fd;
    int slot;

    if (network == NULL || network->connections == NULL) return -1;
    socket_fd = cg_network_accept(listener, no_delay, ip);
    if (socket_fd < 0) return socket_fd;
    if (network->accept_more < 1) {
        close(socket_fd);
        return -1;
    }
    slot = cg_login_network_attach(network, socket_fd, ip);
    if (slot < 0) {
        close(socket_fd);
    } else {
        size_t remaining = network->count - (size_t)slot;
        int extra = network->extra_ip != NULL && strcmp(ip, network->extra_ip) == 0;

        if (remaining <= 4 && !extra) {
            cg_login_network_detach(network, (size_t)slot);
            return -1;
        }
        network->connections[slot].session.busy = remaining == 5 && !extra;
    }
    return slot;
}

static int receive_upstream_result(cg_login_network *network, int slot,
                                    char *const *fields, size_t count)
{
    static const char *const commands[3] = {"DBGetEntryRank", "DBGetEntryByCount", "Message"};
    static const size_t text_fields[3][3] = {{1, 4, 5}, {1, 2, 3}, {1, 3, 5}};
    static const size_t number_fields[3][4] = {{2, 3, 6, 7}, {4, 5, 6, 0}, {2, 4, 6, 8}};
    char *texts[3] = {NULL, NULL, NULL};
    int32_t numbers[4];
    size_t kind;
    size_t i;
    int result = 0;

    for (kind = 0; kind < 3; ++kind) {
        if (strcmp(fields[0], commands[kind]) == 0) break;
    }
    if (kind == 3) return -1;
    for (i = 0; i < 3; ++i) {
        size_t index = text_fields[kind][i];
        const char *text = count > index ? fields[index] : "";
        size_t capacity = strlen(text) + 1;

        texts[i] = malloc(capacity);
        if (texts[i] == NULL || !cg_protocol_string_decode(text, texts[i], capacity)) goto done;
    }
    for (i = 0; i < 4; ++i) {
        size_t index = number_fields[kind][i];

        numbers[i] = cg_protocol_integer_decode(index != 0 && count > index ? fields[index] : NULL);
    }
    if (kind == 0 && network->upstream_rank != NULL) {
        network->upstream_rank(network->upstream_result_context, texts[0], numbers[1], texts[1],
                                numbers[2], numbers[3]);
    } else if (kind == 1 && network->upstream_count != NULL) {
        network->upstream_count(network->upstream_result_context, texts[0], texts[1], texts[2],
                                numbers[0], numbers[1], numbers[2]);
    } else if (kind == 2) {
        int acknowledge = network->upstream_message != NULL ?
                            network->upstream_message(network->upstream_result_context,
                                texts[0], numbers[0], texts[1], numbers[1], texts[2], numbers[2], numbers[3]) :
                            receive_mail_message(network, texts[0], numbers[0], texts[1], numbers[1], texts[2], numbers[2]);

        if (acknowledge) {
            size_t size = strlen(texts[1]);
            size_t length;
            char *packet;

            if (size > (SIZE_MAX - 64) / 2) goto done;
            size = size * 2 + 64;
            packet = malloc(size);
            if (packet == NULL) goto done;
            result = cg_login_protocol_message_ack(texts[1], numbers[1], numbers[3],
                                                    packet, size, &length) &&
                        cg_login_network_emit(network, slot, packet, length);
            free(packet);
            goto done;
        }
    }
    result = 1;

done:
    for (i = 0; i < 3; ++i) free(texts[i]);
    return result;
}

int cg_login_network_upstream_receive(cg_login_network *network, int slot, char *packet)
{
    char **fields;
    char *cdkey;
    size_t length;
    size_t count;
    size_t i;
    cg_login_job job = {0};
    int result;

    if (network == NULL || packet == NULL || slot < 0 || (size_t)slot >= network->count ||
        slot != network->upstream_slot) return 0;
    length = strlen(packet);
    if (length > SIZE_MAX / sizeof(*fields) - 2) return 0;
    fields = malloc((length + 2) * sizeof(*fields));
    cdkey = malloc(length + 1);
    if (fields == NULL || cdkey == NULL) {
        free(fields);
        free(cdkey);
        return 0;
    }
    result = cg_protocol_fields_split_upstream(packet, fields, length + 2, &count);
    if (result && count != 0 && strcmp(fields[0], "ACServerLogin") == 0) {
        char *message = malloc(length + 1);

        result = message != NULL &&
            cg_protocol_string_decode(count > 1 ? fields[1] : "", cdkey, length + 1) &&
            cg_protocol_string_decode(count > 2 ? fields[2] : "", message, length + 1);
        if (result && network->upstream_login != NULL) {
            network->upstream_login(network->upstream_login_context, cdkey, message);
        }
        free(message);
        free(fields);
        free(cdkey);
        return result;
    }
    if (result && count != 0 &&
        (strcmp(fields[0], "DBUpdateEntryString") == 0 ||
         strcmp(fields[0], "DBDeleteEntryString") == 0 ||
         strcmp(fields[0], "DBUpdateEntryInt") == 0 ||
         strcmp(fields[0], "DBDeleteEntryInt") == 0 ||
         strcmp(fields[0], "DBGetEntryInt") == 0 ||
         strcmp(fields[0], "DBGetEntryByRank") == 0)) {
        result = cg_protocol_string_decode(count > 1 ? fields[1] : "", cdkey, length + 1);
        if (result && strcmp(cdkey, "failed") == 0 && network->upstream_database_reply != NULL) {
            network->upstream_database_reply(network->upstream_database_context, fields[0], cdkey);
        }
        free(fields);
        free(cdkey);
        return result;
    }
    if (result && count != 0 && strcmp(fields[0], "DBGetEntryString") == 0) {
        char *values[4] = {NULL, NULL, NULL, NULL};

        for (i = 0; i < 4; ++i) {
            const char *text = count > i + 1 ? fields[i + 1] : "";
            size_t capacity = strlen(text) + 1;

            values[i] = malloc(capacity);
            if (values[i] == NULL || !cg_protocol_string_decode(text, values[i], capacity)) break;
        }
        result = i == 4;
        if (result && strcmp(values[2], "db_addressbook") == 0) {
            result = apply_addressbook_reply(network, values[0], values[1], values[3]);
        } else if (result && strcmp(values[2], "db_guild") == 0) {
            result = apply_guild_reply(network, values[0], values[1], values[3]);
        }
        if (result && network->upstream_entry_string != NULL) {
            network->upstream_entry_string(network->upstream_entry_context,
                                            values[0], values[1], values[2], values[3]);
        }
        for (i = 0; i < 4; ++i) free(values[i]);
        free(fields);
        free(cdkey);
        return result;
    }
    if (result && count != 0) {
        int handled = receive_upstream_result(network, slot, fields, count);

        if (handled >= 0) {
            free(fields);
            free(cdkey);
            return handled;
        }
    }
    if (result && count != 0 && strcmp(fields[0], "Broadcast") == 0) {
        char *kind = malloc(length + 1);
        char request[2112];
        size_t request_length;
        int32_t registration = cg_protocol_integer_decode(count > 2 ? fields[2] : NULL);

        result = kind != NULL &&
            cg_protocol_string_decode(count > 1 ? fields[1] : "", cdkey, length + 1) &&
            cg_protocol_string_decode(count > 3 ? fields[3] : "", kind, length + 1);
        if (result && (strcmp(kind, "online") == 0 || strcmp(kind, "offline") == 0 ||
            strcmp(kind, "param") == 0 || strcmp(kind, "chardelete") == 0 || strcmp(kind, "guild") == 0)) {
            result = cg_login_protocol_broadcast_query(cdkey, registration, strcmp(kind, "guild") == 0,
                                                        request, sizeof(request), &request_length) &&
                        cg_login_network_emit(network, slot, request, request_length);
        }
        free(kind);
        free(fields);
        free(cdkey);
        return result;
    }
    if (!result || count == 0 || strcmp(fields[0], "ACUCheck") != 0 ||
        !cg_protocol_string_decode(count > 1 ? fields[1] : "", cdkey, length + 1)) {
        free(fields);
        free(cdkey);
        return 0;
    }
    free(fields);
    for (i = 0; i < network->count; ++i) {
        const cg_login_session *session = &network->connections[i].session;

        if (session->active == 1 && session->phase != 0 && session->phase != 7 &&
            strcmp(session->cdkey, cdkey) == 0) {
            free(cdkey);
            return 1;
        }
    }
    length = strlen(cdkey);
    if (length >= sizeof(job.cdkey)) {
        free(cdkey);
        return 0;
    }
    memcpy(job.cdkey, cdkey, length + 1);
    free(cdkey);
    job.kind = CG_LOGIN_JOB_UNLOCK;
    job.slot = slot;
    job.serial = network->connections[slot].session.serial;
    return cg_login_queue_submit(network->queue, &job);
}

int cg_login_network_bind_upstream(cg_login_network *network, int slot,
                                    const char *name, const char *password, int number)
{
    char packet[1088];
    size_t length;

    if (network == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].socket_fd < 0 ||
        !cg_login_protocol_server_login(name, password, number, packet, sizeof(packet), &length)) return 0;
    if (!cg_login_network_emit(network, slot, packet, length)) return 0;
    network->upstream_slot = slot;
    network->upstream_emit = cg_login_network_emit;
    network->upstream_context = network;
    network->connections[slot].session.connection_type = 4;
    cg_login_upstream_connected(network->upstream, 1);
    return 1;
}

int cg_login_network_start_upstream(cg_login_network *network, const char *host, uint16_t port,
                                        const char *name, const char *password, int number)
{
    char packet[1088];
    size_t length;

    if (network == NULL || network->connections == NULL || network->upstream != NULL ||
        network->upstream_slot >= 0 || name == NULL || password == NULL ||
        strlen(name) >= sizeof(network->upstream_name) ||
        strlen(password) >= sizeof(network->upstream_password) ||
        !cg_login_protocol_server_login(name, password, number, packet, sizeof(packet), &length)) return 0;
    if (!cg_login_upstream_start(host, port, &network->upstream)) return 0;
    memcpy(network->upstream_name, name, strlen(name) + 1);
    memcpy(network->upstream_password, password, strlen(password) + 1);
    network->upstream_number = number;
    return 1;
}

int cg_login_network_connect_upstream(cg_login_network *network, const char *host, uint16_t port,
                                        const char *name, const char *password, int number)
{
    char ip[16];
    int socket_fd;
    int slot;

    if (network == NULL || network->connections == NULL || network->upstream != NULL ||
        network->upstream_slot >= 0 ||
        name == NULL || password == NULL) return -1;
    socket_fd = cg_network_connect(host, port, ip);
    if (socket_fd < 0) return -1;
    slot = cg_login_network_attach(network, socket_fd, ip);
    if (slot < 0) {
        close(socket_fd);
        return -1;
    }
    if (!cg_login_network_bind_upstream(network, slot, name, password, number)) {
        cg_login_network_detach(network, (size_t)slot);
        return -1;
    }
    return slot;
}

static int create_water_crystal(void *context, uint32_t current_time, cg_character_item *out)
{
    return cg_character_item_create(context, 9200, current_time, out);
}

int cg_login_network_bind_creation(cg_login_network *network,
                                    const cg_character_creation_options *options,
                                    const cg_character_item_factory *factory)
{
    if (network == NULL || network->connections == NULL || options == NULL || factory == NULL ||
        factory->templates == NULL || factory->random == NULL ||
        cg_item_template_find(factory->templates, 9200) == NULL) return 0;
    network->creation_options = options;
    network->create_water_crystal = create_water_crystal;
    network->creation_context = (void *)factory;
    return 1;
}

static int prepare_logout(void *context, const cg_character_runtime *character,
                            uint32_t current_time, cg_character_bundle **out)
{
    cg_login_network *network = context;
    const cg_login_logout_binding *binding;
    cg_character_logout_context parameters = {0};
    size_t i;

    if (network == NULL || network->connections == NULL) return 0;
    binding = network->logout_binding;

    if (binding == NULL || binding->configure == NULL || binding->cleanup == NULL ||
        character == NULL || out == NULL ||
        !binding->configure(binding->context, character, current_time, &parameters) ||
        parameters.position == NULL ||
        !binding->cleanup(binding->context, character, current_time)) return 0;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (cg_character_pool_get(connection->character_pool, connection->character_number) == character) {
            return cg_character_pool_logout_write(connection->character_pool, connection->character_number,
                                                    &parameters, current_time, out);
        }
    }
    return 0;
}

int cg_login_network_bind_logout(cg_login_network *network, const cg_login_logout_binding *binding)
{
    if (network == NULL || network->connections == NULL || binding == NULL ||
        binding->configure == NULL || binding->cleanup == NULL) return 0;
    network->prepare_logout = prepare_logout;
    network->logout_binding = binding;
    network->logout_context = network;
    return 1;
}

int cg_login_network_bind_character(cg_login_network *network, int slot, int32_t serial,
                                    cg_character_pool *pool, int number)
{
    cg_login_connection *connection;
    cg_character_runtime *character;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(pool, number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 2 || connection->loaded_character == NULL ||
        connection->character_pool != NULL || character == NULL ||
        character->source != connection->loaded_character ||
        character->state.integers[49] != connection->session.selection.registration ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0 ||
        cg_character_pool_find_cdkey(pool, character->state.cdkey, number) != NULL) return 0;
    connection->character_pool = pool;
    connection->character_number = number;
    connection->world_character = &character->state;
    return 1;
}

int cg_login_network_prepare_selection(cg_login_network *network, int slot, int32_t serial,
                                        cg_character_pool *pool,
                                        const cg_login_selection_context *context,
                                        uint32_t current_time)
{
    cg_login_connection *connection;
    const cg_character_login_calculation_context *calculation;
    cg_character_login_position_context position;
    cg_character_runtime *character;
    size_t i;
    int number;
    int bank_pages;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || pool == NULL || context == NULL ||
        context->calculation == NULL || context->position == NULL || context->item_factory == NULL ||
        context->item_factory->random == NULL || context->item_factory->lottery == NULL) return 0;
    connection = network->connections + slot;
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 2 || connection->loaded_character == NULL ||
        connection->character_pool != NULL) return 0;
    if (context->beta_server == 1 && connection->session.trial <= 2 &&
        !cg_debugger_contains(context->debuggers, connection->session.cdkey)) return 0;
    calculation = context->calculation;
    position = *context->position;
    position.current_time = current_time;
    number = cg_character_pool_acquire(pool, connection->loaded_character);
    if (number < 0) return 0;
    character = cg_character_pool_get(pool, number);
    if (character == NULL) {
        cg_character_pool_release(pool, number);
        return 0;
    }
    character->state.integers[82] = connection->session.selection.options[0];
    character->trial = connection->session.trial;
    if (connection->session.selection.options[1] != 0) {
        character->state.integers[53] = connection->session.selection.options[1];
    }
    if (!cg_character_pool_load_skills(pool, number, context->skill_limit,
                                        calculation->skills, calculation->jobs,
                                        context->skill_experience, context->techs, context->tech_limit) ||
        !cg_character_pool_load_inventory(pool, number, context->maximum_items) ||
        !cg_character_pool_initialize_inventory(pool, number, 0, context->item_factory) ||
        !cg_character_pool_load_storage2_inventory(pool, number) ||
        !cg_character_pool_load_pets(pool, number, current_time) ||
        !cg_character_pool_recalculate_login(pool, number, calculation) ||
        !cg_character_pool_recalculate_pets(pool, number, calculation->stats, calculation->suits,
                                            calculation->limits, context->loyalty, calculation->riding_options) ||
        !cg_character_pool_prepare_head_covers(pool, number, context->head_covers,
                                                context->head_gear, context->head_mode) ||
        !cg_character_pool_place(pool, number, &position, context->blocked) ||
        !cg_login_network_bind_character(network, slot, serial, pool, number)) {
        cg_character_pool_release(pool, number);
        return 0;
    }
    character = cg_character_pool_get(pool, number);
    for (i = 0; i < 5; ++i) {
        cg_character_login_state pet = {0};
        cg_character_pet_slot *current = cg_character_pool_pet(pool, number, 0, (int)i);

        if (current == NULL) continue;
        memcpy(pet.integers, current->pet.fields, sizeof(current->pet.fields));
        if (!cg_character_login_update_luck(&pet, current_time, context->random, context->random_context)) break;
        current->pet.fields[16] = pet.integers[16];
        current->pet.fields[37] = pet.integers[37];
    }
    if (i != 5 || !cg_character_login_update_luck(&character->state, current_time,
                                                context->random, context->random_context)) {
        connection->character_pool = NULL;
        connection->character_number = -1;
        connection->world_character = NULL;
        cg_character_pool_release(pool, number);
        return 0;
    }
    bank_pages = context->bank_pages;
    if (bank_pages < 1) bank_pages = 1;
    else if (bank_pages > 9) bank_pages = 9;
    character->state.integers[243] = bank_pages * 5;
    character->state.integers[244] = bank_pages * 20;
    if (!cg_character_pool_load_bank_inventory(pool, number, bank_pages * 20) ||
        !cg_character_pool_initialize_inventory(pool, number, 1, context->item_factory) ||
        !cg_character_pool_load_bank_pets(pool, number, bank_pages * 5) ||
        !cg_character_pool_recalculate_bank_pets(pool, number, calculation->stats,
                    calculation->suits, calculation->limits, context->loyalty)) {
        connection->character_pool = NULL;
        connection->character_number = -1;
        connection->world_character = NULL;
        cg_character_pool_release(pool, number);
        return 0;
    }
    if (character->trial >= 8) cg_character_pool_register_profile(pool, number);
    return 1;
}

static int submit_pending_unlock(cg_login_network *network, int slot)
{
    cg_login_connection *connection = network->connections + slot;
    cg_login_job job = {0};

    if (!connection->unlock_pending) return 1;
    job.kind = CG_LOGIN_JOB_UNLOCK;
    job.slot = slot;
    job.serial = connection->session.serial;
    memcpy(job.cdkey, connection->session.cdkey, sizeof(job.cdkey));
    if (!cg_login_queue_submit(network->queue, &job)) return 0;
    connection->unlock_pending = 0;
    return 1;
}

static void enter_selected(void *context, int slot, const cg_login_job *job)
{
    cg_login_network *network = context;
    cg_login_connection *connection = network->connections + slot;
    cg_login_entry_context entry = {0};
    char packet[256];
    size_t length;

    if (network->entry_context(network->entry_context_data, slot, job, &entry) &&
        cg_login_network_enter_selected(network, slot, job->serial, &entry, entry.current_time)) return;
    if (connection->session.phase == 1) {
        connection->session.closing = 1;
        return;
    }
    if (connection->session.phase == 2 && !connection->session.closing) {
        if (cg_login_protocol_select_reply("failed", "Download data ok,but cannot make chara",
                                            packet, sizeof(packet), &length)) {
            cg_login_network_emit(network, slot, packet, length);
        }
        connection->close_after_output = 1;
        connection->session.phase = 5;
    } else {
        connection->session.closing = 1;
    }
    if (connection->character_pool != NULL) {
        cg_character_pool_release(connection->character_pool, connection->character_number);
    }
    connection->character_pool = NULL;
    connection->character_number = -1;
    connection->world_character = NULL;
    cg_character_bundle_free(connection->loaded_character);
    connection->loaded_character = NULL;
    connection->unlock_pending = 1;
    submit_pending_unlock(network, slot);
}

int cg_login_network_bind_entry(cg_login_network *network,
                                int (*configure)(void *context, int slot, const cg_login_job *job,
                                                    cg_login_entry_context *out), void *context)
{
    if (network == NULL || network->connections == NULL || network->queue == NULL || configure == NULL) return 0;
    network->entry_context = configure;
    network->entry_context_data = context;
    network->selection_ready = enter_selected;
    network->selection_context = network;
    return 1;
}

static int expire_entry_items(cg_login_network *network, int slot, int32_t serial,
                                const cg_login_entry_context *context,
                                const cg_login_inventory_context *inventory, uint32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character = cg_character_pool_get(connection->character_pool,
                                                            connection->character_number);
    int32_t now = current_time <= INT32_MAX ? (int32_t)current_time :
                            -1 - (int32_t)(UINT32_MAX - current_time);
    size_t i;

    if (character == NULL || character->inventory == NULL || character->inventory_count > INT_MAX) return 0;
    for (i = 0; i < character->inventory_count; ++i) {
        cg_character_inventory_entry *entry = cg_character_pool_inventory_item(
            connection->character_pool, connection->character_number, 0, (int)i);
        cg_character_inventory_entry detached;
        char message[256] = {0};
        char packet[528];
        size_t length;
        int physical;
        int notified;

        if (entry == NULL || entry->item.fields[68] != 1 || entry->item.fields[69] >= now) continue;
        if (context->expired_item_message != NULL) {
            if (!context->expired_item_message(context->expired_item_context, &entry->item,
                                                message, sizeof(message))) return 0;
        } else if (inventory->effects != NULL) {
            const char *format = cg_localized_message_find(inventory->effects->messages, 557);

            if (format != NULL) {
                if (memchr(entry->item.strings[1], '\0', sizeof(entry->item.strings[1])) == NULL ||
                    snprintf(message, sizeof(message), format, entry->item.strings[1]) < 0) return 0;
            }
        }
        if (memchr(message, '\0', sizeof(message)) == NULL ||
            !cg_world_protocol_zd(message, packet, sizeof(packet), &length)) return 0;
        physical = (int)i;
        notified = character->work_4148 != 0 || cg_login_network_emit(network, slot, packet, length);
        if (cg_character_pool_detach_inventory(connection->character_pool, connection->character_number,
                                                physical, &detached) != 1) return 0;
        if (detached.number > 0 && !cg_character_pool_release_item(connection->character_pool, detached.number)) return 0;
        if (!notified || (character->work_4148 == 0 &&
            !cg_login_network_send_inventory(network, slot, serial, &physical, 1, inventory))) return 0;
    }
    return 1;
}

static int join_channel(int *members, size_t count, int slot)
{
    size_t i;

    for (i = 0; i < count; ++i) {
        if (members[i] == slot) members[i] = -1;
    }
    for (i = 0; i < count; ++i) {
        if (members[i] >= 0) continue;
        members[i] = slot;
        return 1;
    }
    return 0;
}

static int entry_channel_message(cg_login_network *network, int slot,
                                    const cg_character_runtime *character,
                                    const cg_localized_messages *messages, int id)
{
    char packet[1024];
    size_t length;

    if (character->work_4148 != 0) return 1;
    return cg_world_protocol_zd(cg_localized_message_get(messages, id),
                                packet, sizeof(packet), &length) &&
            cg_login_network_emit(network, slot, packet, length);
}

static int initialize_entry_channels(cg_login_network *network, int slot,
                                    const cg_localized_messages *messages,
                                    const cg_title_names *titles, const cg_title_rules *rules)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character = cg_character_pool_get(connection->character_pool,
                                                            connection->character_number);
    int ancestry;
    int channel = 0;

    if (character == NULL) return 0;
    if (network->use_channel != 1) return 1;
    if (character->state.integers[8] < 15) {
        if (join_channel(network->newcomer_channel, 500, slot) &&
            !entry_channel_message(network, slot, character, messages, 801)) return 0;
        character->newcomer_channel = 1;
    }
    ancestry = character->state.integers[52];
    switch (ancestry) {
    case 10: case 20: case 30: case 40: case 50:
    case 120: case 140: case 150: case 160: case 1000:
        channel = 1;
        break;
    case 60: case 70: case 80: case 130:
        channel = 2;
        break;
    case 90: case 100: case 110:
        channel = 3;
        break;
    case 450: case 460: case 470: case 1010:
        channel = 6;
        break;
    default:
        if (ancestry >= 200 && ancestry <= 360) channel = 4;
        else if (ancestry >= 370 && ancestry <= 440) channel = 5;
        break;
    }
    if (channel != 0) {
        if (channel != 6 && join_channel(network->profession_channels[channel - 1], 200, slot) &&
            !entry_channel_message(network, slot, character, messages, 800)) return 0;
        character->profession_channel = channel;
    }
    if (character->state.integers[67] < 3 &&
        (!entry_channel_message(network, slot, character, messages, 465) ||
            !entry_channel_message(network, slot, character, messages, 466))) return 0;
    if (character->state.integers[8] < 30 &&
        ((uint32_t)character->state.integers[89] & UINT32_C(0x100)) != 0) {
        character->state.integers[90] |= INT32_C(0x4000000);
        character->state.integers[89] &= ~INT32_C(0x100);
        if (rules != NULL) {
            cg_character_title_context context;
            int changes[2];
            size_t i;

            context.state = &character->state;
            context.status = &character->status;
            context.details = &character->details;
            context.inventory = character->inventory;
            context.inventory_count = character->inventory_count;
            context.item = title_inventory_item;
            context.item_context = network->connections + slot;
            if (!cg_character_titles_update(character->titles, titles, rules, 0, &context,
                                                changes + 1, changes)) return 0;
            for (i = 0; i < 2; ++i) {
                char text[64];
                char packet[136];
                size_t length;

                if (changes[i] <= 0 || character->work_4148 != 0) continue;
                if (snprintf(text, sizeof(text), cg_localized_message_get(messages, 1341 + (int)i),
                                changes[i], cg_localized_message_get(messages,
                                                changes[i] > 9 ? 1348 : 1347)) < 0 ||
                    !cg_world_protocol_zd(text, packet, sizeof(packet), &length) ||
                    !cg_login_network_emit(network, slot, packet, length)) return 0;
            }
        }
    }
    return 1;
}

int cg_login_network_enter_selected(cg_login_network *network, int slot, int32_t serial,
                                        const cg_login_entry_context *context, uint32_t current_time)
{
    cg_login_entry_state_context state;
    cg_login_inventory_context inventory;
    cg_login_entry_tail_context tail;

    if (context == NULL || context->state == NULL || context->state->inventory == NULL ||
        context->tail == NULL) return 0;
    state = *context->state;
    inventory = *state.inventory;
    inventory.current_time = current_time;
    state.inventory = &inventory;
    tail = *context->tail;
    tail.current_time = current_time;
    if (!cg_login_network_prepare_selection(network, slot, serial, context->pool,
                                                context->selection, current_time)) return 0;
    if (!initialize_entry_channels(network, slot, tail.messages, state.titles, context->title_rules)) return 0;
    return cg_login_network_begin_entry(network, slot, serial, context->time,
                                        context->server, context->server_value,
                                        context->runtime_value, current_time) &&
            initialize_guild_membership(network, slot, current_time) &&
            cg_login_network_send_entry_state(network, slot, serial, &state) &&
            cg_login_network_initialize_addressbook(network, slot, serial) &&
            cg_login_network_send_entry_tail(network, slot, serial, &tail) &&
            expire_entry_items(network, slot, serial, context, &inventory, current_time);
}

static int stage_entry_packet(void *context, int slot, const char *data, size_t length)
{
    (void)slot;
    return cg_protocol_stream_append(context, data, length);
}

int cg_login_network_begin_entry(cg_login_network *network, int slot, int32_t serial,
                                    int32_t time, int32_t server, int32_t server_value,
                                    int32_t runtime_value, uint32_t current_time)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    unsigned char data[2048];
    cg_protocol_stream staged = {data, sizeof(data), 0, 0};
    char packet[128];
    int32_t profile_options[4];
    size_t length;

    if (network == NULL || network->connections == NULL || network->world == NULL ||
        network->profile_categories == NULL || network->about_categories == NULL ||
        slot < 0 || (size_t)slot >= network->count || serial < 0) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 2 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character || character->map_object < 0 ||
        connection->world_character != &character->state || !character->status_valid ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0 ||
        cg_character_pool_find_cdkey(connection->character_pool, character->state.cdkey,
                                        connection->character_number) != NULL) return 0;
    if (!cg_login_protocol_select_reply("successful", "", packet, sizeof(packet), &length) ||
        !cg_protocol_stream_append(&staged, packet, length) ||
        !cg_world_protocol_object(character->map_object, time, server, server_value,
                                    packet, sizeof(packet), &length) ||
        !cg_protocol_stream_append(&staged, packet, length) ||
        !cg_world_map_service_send_header(network->world, &character->state, runtime_value,
                                            slot, stage_entry_packet, &staged)) return 0;
    profile_options[0] = network->profile_categories->version;
    profile_options[1] = network->about_categories->version;
    profile_options[2] = network->profile_search_cost;
    profile_options[3] = character->trial >= 8 ? character->work_4250 : -1;
    if (!cg_world_protocol_profile_options(profile_options, packet, sizeof(packet), &length) ||
        !cg_protocol_stream_append(&staged, packet, length)) return 0;
    character->other_flags &= ~UINT32_C(0x60);
    character->work_918 = runtime_value;
    character->details.fields[12] = 100;
    character->work_a40 = current_time <= INT32_MAX ? (int32_t)current_time :
                            -1 - (int32_t)(UINT32_MAX - current_time);
    if (character->state.integers[46] > 0) {
        uint32_t deadline = (uint32_t)character->state.integers[46] + current_time;

        character->eat_deadline = deadline <= INT32_MAX ? (int32_t)deadline :
                                    -1 - (int32_t)(UINT32_MAX - deadline);
    } else {
        character->state.integers[46] = 0;
        character->eat_deadline = 0;
    }
    connection->session.phase = 1;
    return cg_login_network_emit(network, slot, (const char *)staged.data, staged.used);
}

int cg_login_network_send_status(cg_login_network *network, int slot, int32_t serial,
                                    int32_t status_mask, int32_t detail_mask,
                                    const cg_login_character_status_context *context)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    cg_world_character_status status;
    cg_world_character_details details;
    char status_packet[1032];
    char detail_packet[1032];
    size_t status_length;
    size_t detail_length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || context == NULL) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->status_valid ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (!cg_character_pool_status_view(connection->character_pool, connection->character_number,
            context->experience, context->use_custom_experience, context->maximum_level, &status) ||
        !cg_character_details_view(&character->state, &character->details, &details) ||
        !cg_world_protocol_character_status(&status, status_mask, context->mode,
            status_packet, sizeof(status_packet), &status_length) ||
        !cg_world_protocol_character_details(&details, detail_mask,
            detail_packet, sizeof(detail_packet), &detail_length)) return 0;
    return cg_login_network_emit(network, slot, status_packet, status_length) &&
            cg_login_network_emit(network, slot, detail_packet, detail_length);
}

int cg_login_network_bank_gold(cg_login_network *network, int slot, int32_t object,
                                int deposit, int32_t amount, const cg_login_bank_gold_context *context)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    cg_world_character_status status = {0};
    char packet[128];
    size_t length;
    int result;
    int success = 1;

    if (owner == NULL || context == NULL || context->recalculate == NULL) return -1;
    result = cg_character_bank_gold(&owner->state, deposit, amount, context->carried_limit, context->bank_limit);
    if (result != 1) return result;
    context->recalculate(context->context, owner);
    if (owner->work_4148 != 0) return 1;
    status.numbers[26] = owner->state.integers[54];
    status.extra = owner->state.integers[55];
    if (!cg_world_protocol_character_status(&status, 0x8000000, context->status_mode,
            packet, sizeof(packet), &length) || !cg_login_network_emit(network, slot, packet, length)) success = 0;
    if (network->connections[slot].session.client_kind != 1 &&
        (!cg_world_protocol_bank_gold(object, owner->state.integers[56], packet, sizeof(packet), &length) ||
         !cg_login_network_emit(network, slot, packet, length))) success = 0;
    return success ? 1 : -1;
}

static int bank_carried_item_move(cg_login_network *network, int slot, int source, int destination,
                                    int32_t quantity, uint32_t current_time);

static int bank_window_integer(const char *text, unsigned index, int32_t *out)
{
    const char *field = text;
    const char *end;
    char number[256];
    size_t length;

    while (index != 0) {
        field = strchr(field, '|');
        if (field == NULL) {
            *out = -1;
            return 1;
        }
        ++field;
        --index;
    }
    if (*field == '\0') {
        *out = -1;
        return 1;
    }
    end = strchr(field, '|');
    length = end == NULL ? strlen(field) : (size_t)(end - field);
    if (length >= sizeof(number)) return 0;
    memcpy(number, field, length);
    number[length] = '\0';
    *out = atoi(number);
    return 1;
}

static int32_t bank_window_distance(const cg_character_runtime *owner, const cg_character_runtime *talker)
{
    uint32_t x;
    uint32_t y;
    int32_t horizontal;
    int32_t vertical;

    if (owner->state.integers[3] != talker->state.integers[3] ||
        owner->state.integers[4] != talker->state.integers[4]) return INT32_MAX;
    x = (uint32_t)owner->state.integers[5] - (uint32_t)talker->state.integers[5];
    y = (uint32_t)owner->state.integers[6] - (uint32_t)talker->state.integers[6];
    if (x > INT32_MAX) x = 0u - x;
    if (y > INT32_MAX) y = 0u - y;
    horizontal = x <= INT32_MAX ? (int32_t)x : -1 - (int32_t)(UINT32_MAX - x);
    vertical = y <= INT32_MAX ? (int32_t)y : -1 - (int32_t)(UINT32_MAX - y);
    return horizontal > vertical ? horizontal : vertical;
}

int cg_login_network_bank_window(cg_login_network *network, int slot,
                                    const cg_character_runtime *talker, int32_t sequence, int32_t buttons,
                                    const char *text, uint32_t current_time,
                                    const cg_login_bank_window_context *context)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    int32_t first;
    int32_t second;
    int32_t quantity;

    if (owner == NULL || talker == NULL || text == NULL || context == NULL) return -1;
    if (!talker->active || sequence != 339 || buttons != 0) return 0;
    if (talker->state.integers[0] != 1 && bank_window_distance(owner, talker) >= 3) return 0;
    if (network->connections[slot].session.client_kind == 1) {
        return cg_login_network_bank_batch_request(network, slot, talker->map_object, text, current_time, context);
    }
    if (*text == '\0' || *text == '|') return 0;
    if (*text == 'D' || *text == 'G') {
        if (context->gold == NULL) return -1;
        if (!bank_window_integer(text, 1, &first)) return 0;
        return cg_login_network_bank_gold(network, slot, talker->map_object,
                    *text == 'G', first, context->gold);
    }
    if (*text == 'P') {
        if (context->pets == NULL) return -1;
        if (!bank_window_integer(text, 1, &first) || !bank_window_integer(text, 2, &second)) return 0;
        return cg_login_network_bank_pet_request(network, slot, talker->map_object,
                    first, second, current_time, context->pets);
    }
    if (*text != 'I') return 0;
    if (context->items == NULL) return -1;
    if (!bank_window_integer(text, 1, &first) || !bank_window_integer(text, 2, &second) ||
        !bank_window_integer(text, 3, &quantity)) return 0;
    return cg_login_network_bank_item_request(network, slot, talker->map_object,
                first, second, quantity, current_time, context->items);
}

int cg_login_network_bank_item_request(cg_login_network *network, int slot, int32_t object,
                                        int source, int destination, int32_t quantity, uint32_t current_time,
                                        const cg_login_bank_item_context *context)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    cg_character_bank_item_slots slots;
    cg_login_bank_item_context configuration;
    cg_login_inventory_context inventory;
    int result;

    if (owner == NULL || context == NULL) return -1;
    result = cg_character_bank_resolve_item_slots(source, destination, owner->inventory_page, owner->bank_page, &slots);
    if (result != 1) return result;
    if (!slots.source_bank && !slots.destination_bank) {
        return bank_carried_item_move(network, slot, slots.source, slots.destination, quantity, current_time);
    }
    configuration = *context;
    if (context->inventory != NULL) {
        inventory = *context->inventory;
        inventory.current_time = current_time;
        configuration.inventory = &inventory;
    }
    return cg_login_network_move_bank_item(network, slot, object, slots.source_bank, slots.source,
                slots.destination_bank, slots.destination, quantity, &configuration);
}

typedef struct {
    cg_login_network *network;
    const cg_login_bank_window_context *configuration;
    cg_login_inventory_context inventory;
    int slot;
    int32_t object;
    int success;
} bank_batch_notifications;

static void bank_batch_item_updated(void *context, cg_character_runtime *owner, int slot)
{
    bank_batch_notifications *notifications = context;
    const cg_character_bank_batch_item_context *base = notifications->configuration->batch->items;

    if (owner->work_4148 == 0 && !cg_login_network_send_inventory(notifications->network, notifications->slot,
            notifications->network->connections[notifications->slot].session.serial,
            &slot, 1, &notifications->inventory)) notifications->success = 0;
    if (base->updated != NULL) base->updated(base->context, owner, slot);
}

static void bank_batch_item_unplaced(void *context, const cg_character_inventory_entry *item)
{
    bank_batch_notifications *notifications = context;
    const cg_character_bank_batch_item_context *base = notifications->configuration->batch->items;

    base->unplaced(base->context, item);
}

static void bank_batch_pet_updated(void *context, cg_character_runtime *owner, int pet_slot, int withdrawn)
{
    bank_batch_notifications *notifications = context;
    const cg_login_bank_window_context *configuration = notifications->configuration;
    const cg_login_character_status_context *status = configuration->pets->status;
    const cg_character_bank_batch_pet_context *base = configuration->batch->pets;
    cg_login_network *network = notifications->network;
    int slot = notifications->slot;
    int32_t serial = network->connections[slot].session.serial;

    if (!cg_login_network_send_pet_status(network, slot, serial, pet_slot, -1,
            status->experience, status->use_custom_experience, status->maximum_level)) notifications->success = 0;
    if (!cg_login_network_send_pet_details(network, slot, serial, pet_slot, -1)) notifications->success = 0;
    if (withdrawn && !cg_login_network_send_pet_points(network, slot, serial, pet_slot, 1)) notifications->success = 0;
    if (!cg_login_network_send_pet_skills(network, slot, serial, pet_slot, configuration->pets->skills)) notifications->success = 0;
    if (base != NULL && base->updated != NULL) base->updated(base->context, owner, pet_slot, withdrawn);
}

static void bank_batch_recalculate(void *context, cg_character_runtime *owner)
{
    bank_batch_notifications *notifications = context;
    const cg_character_bank_batch_context *base = notifications->configuration->batch;

    base->recalculate(base->context, owner);
}

static void bank_batch_owner_updated(void *context, cg_character_runtime *owner, uint32_t mask)
{
    bank_batch_notifications *notifications = context;
    const cg_character_bank_batch_context *base = notifications->configuration->batch;

    if (!cg_login_network_send_status_mask(notifications->network, notifications->slot,
            (int32_t)mask, notifications->configuration->pets->status)) notifications->success = 0;
    if (base->owner_updated != NULL) base->owner_updated(base->context, owner, mask);
}

static void bank_batch_completed(void *context, cg_character_runtime *owner)
{
    bank_batch_notifications *notifications = context;
    const cg_character_bank_batch_context *base = notifications->configuration->batch;

    if (!cg_login_network_send_bank_page(notifications->network, notifications->slot,
            notifications->object, notifications->configuration)) notifications->success = 0;
    if (base->completed != NULL) base->completed(base->context, owner);
}

int cg_login_network_bank_batch_request(cg_login_network *network, int slot, int32_t object,
                                        const char *text, uint32_t current_time,
                                        const cg_login_bank_window_context *context)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    cg_character_bank_batch_request request;
    cg_character_bank_batch_context execution;
    cg_character_bank_batch_item_context items;
    cg_character_bank_batch_pet_context pets;
    bank_batch_notifications notifications;
    int result;

    if (owner == NULL || text == NULL || context == NULL) return -1;
    if (strncmp(text, "0|0|0|0|0|0", 11) == 0) return 0;
    if (context->batch == NULL || context->batch->items == NULL || context->batch->recalculate == NULL ||
        context->items == NULL || context->items->inventory == NULL || context->pets == NULL ||
        context->pets->status == NULL || context->pets->skills == NULL || context->pets->skills->techs == NULL) return -1;
    if (!bank_window_integer(text, 0, &request.withdraw_items) ||
        !bank_window_integer(text, 1, &request.deposit_items) ||
        !bank_window_integer(text, 2, &request.withdraw_pets) ||
        !bank_window_integer(text, 3, &request.deposit_pets) ||
        !bank_window_integer(text, 4, &request.withdraw_gold) ||
        !bank_window_integer(text, 5, &request.deposit_gold)) return 0;
    notifications.network = network;
    notifications.configuration = context;
    notifications.inventory = *context->items->inventory;
    notifications.inventory.current_time = current_time;
    notifications.slot = slot;
    notifications.object = object;
    notifications.success = 1;
    items = *context->batch->items;
    items.updated = bank_batch_item_updated;
    items.unplaced = items.unplaced == NULL ? NULL : bank_batch_item_unplaced;
    items.context = &notifications;
    pets.updated = bank_batch_pet_updated;
    pets.context = &notifications;
    execution = *context->batch;
    execution.items = &items;
    execution.pets = &pets;
    execution.recalculate = bank_batch_recalculate;
    execution.owner_updated = bank_batch_owner_updated;
    execution.completed = bank_batch_completed;
    execution.context = &notifications;
    result = cg_character_pool_bank_batch(network->connections[slot].character_pool, owner->number, &request, &execution);
    return result == 1 && !notifications.success ? -1 : result;
}

int cg_login_network_send_bank_page(cg_login_network *network, int slot, int32_t object,
                                    const cg_login_bank_window_context *context)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    cg_world_bank_item item_views[20];
    cg_world_bank_pet pet_views[5];
    cg_world_bank_batch_pet batch_views[5];
    const cg_world_bank_item *items[20] = {0};
    const cg_world_bank_pet *pets[5] = {0};
    const cg_world_bank_batch_pet *batch_pets[5] = {0};
    char *packet;
    size_t length;
    size_t page;
    size_t i;
    int result;

    if (owner == NULL || context == NULL || context->items == NULL || context->pets == NULL ||
        context->pets->skills == NULL || context->pets->skills->techs == NULL || owner->bank_page < 0 ||
        owner->bank_inventory == NULL || owner->bank_pets == NULL) return 0;
    page = (size_t)owner->bank_page;
    if (page >= owner->bank_inventory_count / 20 || page >= owner->bank_pet_count / 5) return 0;
    for (i = 0; i < 20; ++i) {
        const cg_character_inventory_entry *entry = cg_character_pool_inventory_item(
            network->connections[slot].character_pool, owner->number, 1, (int)(page * 20 + i));

        if (entry == NULL) continue;
        if (!cg_character_item_bank_view(&entry->item, context->items->extended_image,
                context->items->image_context, item_views + i)) return 0;
        items[i] = item_views + i;
    }
    for (i = 0; i < 5; ++i) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(network->connections[slot].character_pool,
                                                                    owner->number, 1, (int)(page * 5 + i));

        if (pet == NULL) continue;
        if (network->connections[slot].session.client_kind == 1) {
            if (!cg_character_bank_batch_pet_view(pet, context->pets->skills->techs, batch_views + i)) return 0;
            batch_pets[i] = batch_views + i;
        } else {
            if (!cg_character_bank_pet_view(pet, context->pets->skills->techs, pet_views + i)) return 0;
            pets[i] = pet_views + i;
        }
    }
    packet = malloc(65536);
    if (packet == NULL) return 0;
    if (network->connections[slot].session.client_kind == 1) {
        result = cg_world_protocol_bank_batch_page(object, items, batch_pets,
                    owner->state.integers[56], packet, 65536, &length);
    } else {
        result = cg_world_protocol_bank_page(object, items, pets,
                    owner->state.integers[56], packet, 65536, &length);
    }
    if (result) result = cg_login_network_emit(network, slot, packet, length);
    free(packet);
    return result;
}

int cg_login_network_open_bank(cg_login_network *network, int slot,
                                const cg_character_runtime *talker, const cg_login_bank_window_context *context)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner = item_target_character(network, slot);
    unsigned direction;
    int distance;
    int allowed = 0;

    if (owner == NULL || talker == NULL || context == NULL) return -1;
    if (!talker->active) return 0;
    if (talker->state.integers[0] == 1) allowed = 1;
    else if (owner->state.integers[3] == talker->state.integers[3] &&
                owner->state.integers[4] == talker->state.integers[4]) {
        direction = (uint32_t)owner->state.integers[7] & 7u;
        for (distance = 1; distance <= 2; ++distance) {
            uint32_t x = (uint32_t)owner->state.integers[5] + (uint32_t)(offsets[direction][0] * distance);
            uint32_t y = (uint32_t)owner->state.integers[6] + (uint32_t)(offsets[direction][1] * distance);

            if (x != (uint32_t)talker->state.integers[5] || y != (uint32_t)talker->state.integers[6]) continue;
            if (distance == 1 || (((uint32_t)talker->state.integers[7] & 7u) == ((direction + 4u) & 7u))) allowed = 1;
            break;
        }
    }
    if (!allowed) return 0;
    return cg_login_network_send_bank_page(network, slot, talker->map_object, context) ? 1 : -1;
}

int cg_login_network_send_bank_items(cg_login_network *network, int slot, int32_t object,
                                    const int *slots, size_t count,
                                    int (*extended_image)(void *context, int type, int *image),
                                    void *image_context)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    char (*storage)[256];
    const char **records;
    char *packet;
    size_t packet_capacity;
    size_t length;
    size_t i;
    int result = 0;

    if (owner == NULL || (slots == NULL && count != 0) || owner->bank_inventory == NULL ||
        count > SIZE_MAX / sizeof(*storage) || count > SIZE_MAX / sizeof(*records) ||
        count > (SIZE_MAX - 128) / 512) return 0;
    if (network->connections[slot].session.client_kind == 1) return 1;
    if (count == 0) {
        char empty[128];

        return cg_world_protocol_bank_items(object, NULL, 0, empty, sizeof(empty), &length) &&
                cg_login_network_emit(network, slot, empty, length);
    }
    packet_capacity = count * 512 + 128;
    storage = malloc(count * sizeof(*storage));
    records = malloc(count * sizeof(*records));
    packet = malloc(packet_capacity);
    if (storage == NULL || records == NULL || packet == NULL) goto done;
    for (i = 0; i < count; ++i) {
        cg_world_bank_item view;
        const cg_world_bank_item *value = NULL;
        const cg_character_inventory_entry *entry;

        if (slots[i] < 0) goto done;
        entry = cg_character_pool_inventory_item(network->connections[slot].character_pool, owner->number, 1, slots[i]);
        if (entry != NULL) {
            if (!cg_character_item_bank_view(&entry->item,
                    extended_image, image_context, &view)) goto done;
            value = &view;
        }
        if (!cg_world_protocol_bank_item_record(slots[i], value, storage[i], sizeof(*storage), &length)) goto done;
        records[i] = storage[i];
    }
    if (cg_world_protocol_bank_items(object, records, count, packet, packet_capacity, &length)) {
        result = cg_login_network_emit(network, slot, packet, length);
    }

done:
    free(packet);
    free(records);
    free(storage);
    return result;
}

typedef struct {
    cg_login_network *network;
    int slot;
    int32_t object;
    const cg_login_bank_item_context *configuration;
    int success;
} bank_item_notifications;

int cg_login_network_send_bank_pets(cg_login_network *network, int slot, int32_t object,
                                    const int *slots, size_t count, const cg_tech_table *techs)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    char (*storage)[4096];
    const char **records;
    char *packet;
    size_t packet_capacity;
    size_t length;
    size_t i;
    int result = 0;

    if (owner == NULL || owner->bank_pets == NULL || (slots == NULL && count != 0) ||
        techs == NULL || (techs->count != 0 && techs->entries == NULL) ||
        count > SIZE_MAX / sizeof(*storage) || count > SIZE_MAX / sizeof(*records) ||
        count > (SIZE_MAX - 128) / 8192) return 0;
    if (network->connections[slot].session.client_kind == 1) return 1;
    if (count == 0) {
        char empty[128];

        return cg_world_protocol_bank_pets(object, NULL, 0, empty, sizeof(empty), &length) &&
                cg_login_network_emit(network, slot, empty, length);
    }
    packet_capacity = count * 8192 + 128;
    storage = malloc(count * sizeof(*storage));
    records = malloc(count * sizeof(*records));
    packet = malloc(packet_capacity);
    if (storage == NULL || records == NULL || packet == NULL) goto done;
    for (i = 0; i < count; ++i) {
        cg_world_bank_pet view;
        const cg_world_bank_pet *value = NULL;
        const cg_character_pet_slot *pet;

        if (slots[i] < 0 || (size_t)slots[i] >= owner->bank_pet_count) goto done;
        pet = cg_character_pool_pet(network->connections[slot].character_pool, owner->number, 1, slots[i]);
        if (pet != NULL) {
            if (!cg_character_bank_pet_view(pet, techs, &view)) goto done;
            value = &view;
        }
        if (!cg_world_protocol_bank_pet_record(slots[i], value, storage[i], sizeof(*storage), &length)) goto done;
        records[i] = storage[i];
    }
    if (cg_world_protocol_bank_pets(object, records, count, packet, packet_capacity, &length)) {
        result = cg_login_network_emit(network, slot, packet, length);
    }

done:
    free(packet);
    free(records);
    free(storage);
    return result;
}

static int bank_item_clone(void *context, const cg_character_inventory_entry *source,
                            cg_character_inventory_entry *out)
{
    bank_item_notifications *notifications = context;
    const cg_character_bank_item_context *base = notifications->configuration->movement;

    return base->clone(base->context, source, out);
}

static void bank_item_released(void *context, cg_character_item *item)
{
    bank_item_notifications *notifications = context;
    const cg_character_bank_item_context *base = notifications->configuration->movement;

    base->released(base->context, item);
}

static void bank_item_recalculate(void *context, cg_character_runtime *owner)
{
    bank_item_notifications *notifications = context;
    const cg_character_bank_item_context *base = notifications->configuration->movement;

    base->recalculate(base->context, owner);
}

static void bank_item_owner_updated(void *context, cg_character_runtime *owner, uint32_t mask)
{
    bank_item_notifications *notifications = context;
    const cg_character_bank_item_context *base = notifications->configuration->movement;
    cg_world_character_status status = {0};
    char packet[128];
    size_t length;

    if (owner->work_4148 == 0) {
        status.numbers[26] = owner->state.integers[54];
        status.extra = owner->state.integers[55];
        if (!cg_world_protocol_character_status(&status, (int32_t)mask,
                notifications->configuration->status_mode, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) notifications->success = 0;
    }
    if (base->owner_updated != NULL) base->owner_updated(base->context, owner, mask);
}

static void bank_item_inventory_updated(void *context, cg_character_runtime *owner, int slot)
{
    bank_item_notifications *notifications = context;
    const cg_character_bank_item_context *base = notifications->configuration->movement;

    if (owner->work_4148 == 0 && !cg_login_network_send_inventory(notifications->network,
            notifications->slot, notifications->network->connections[notifications->slot].session.serial,
            &slot, 1, notifications->configuration->inventory)) notifications->success = 0;
    if (base->inventory_updated != NULL) base->inventory_updated(base->context, owner, slot);
}

static void bank_item_bank_updated(void *context, cg_character_runtime *owner, const int *slots, size_t count)
{
    bank_item_notifications *notifications = context;
    const cg_login_bank_item_context *configuration = notifications->configuration;
    const cg_character_bank_item_context *base = configuration->movement;

    if (!cg_login_network_send_bank_items(notifications->network, notifications->slot,
            notifications->object, slots, count, configuration->extended_image,
            configuration->image_context)) notifications->success = 0;
    if (base->bank_updated != NULL) base->bank_updated(base->context, owner, slots, count);
}

int cg_login_network_move_bank_item(cg_login_network *network, int slot, int32_t object,
                                    int source_bank, int source, int destination_bank, int destination,
                                    int32_t quantity, const cg_login_bank_item_context *context)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    cg_character_bank_item_context movement;
    bank_item_notifications notifications;
    int result;

    if (owner == NULL || context == NULL || context->movement == NULL ||
        context->movement->recalculate == NULL ||
        ((!source_bank || !destination_bank) && context->inventory == NULL)) return -1;
    notifications.network = network;
    notifications.slot = slot;
    notifications.object = object;
    notifications.configuration = context;
    notifications.success = 1;
    movement = *context->movement;
    movement.clone = movement.clone == NULL ? NULL : bank_item_clone;
    movement.released = movement.released == NULL ? NULL : bank_item_released;
    movement.recalculate = bank_item_recalculate;
    movement.owner_updated = bank_item_owner_updated;
    movement.inventory_updated = bank_item_inventory_updated;
    movement.bank_updated = bank_item_bank_updated;
    movement.context = &notifications;
    result = cg_character_pool_move_bank_item(network->connections[slot].character_pool, owner->number,
                source_bank, source, destination_bank, destination, quantity, &movement);
    return result == 1 && !notifications.success ? -1 : result;
}

int cg_login_network_send_detail_mask(cg_login_network *network, int slot, int32_t mask)
{
    cg_character_runtime *character = item_target_character(network, slot);
    cg_world_character_details details;
    char packet[1032];
    size_t length;

    if (character == NULL) return 0;
    if (character->work_4148 != 0) return 1;
    if (!cg_character_details_view(&character->state, &character->details, &details) ||
        !cg_world_protocol_character_details(&details, mask, packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_status_mask(cg_login_network *network, int slot, int32_t mask,
                                        const cg_login_character_status_context *context)
{
    cg_character_runtime *character = item_target_character(network, slot);
    cg_login_connection *connection;
    cg_world_character_status status;
    char packet[1032];
    size_t length;

    if (character == NULL || context == NULL) return 0;
    if (character->work_4148 != 0) return 1;
    connection = network->connections + slot;
    if (!character->status_valid ||
        !cg_character_pool_status_view(connection->character_pool, character->number,
            context->experience, context->use_custom_experience, context->maximum_level, &status) ||
        !cg_world_protocol_character_status(&status, mask, context->mode, packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_item_use_status(cg_login_network *network, int slot,
                                            const cg_login_character_status_context *context)
{
    cg_character_runtime *character = item_target_character(network, slot);
    cg_login_connection *connection;
    cg_world_character_status status;
    cg_world_character_details details;
    char packet[1032];
    size_t length;
    int success = 1;

    if (character == NULL || context == NULL) return 0;
    if (character->work_4148 != 0) return 1;
    connection = network->connections + slot;
    if (!character->status_valid ||
        !cg_character_pool_status_view(connection->character_pool, character->number,
            context->experience, context->use_custom_experience, context->maximum_level, &status) ||
        !cg_character_details_view(&character->state, &character->details, &details)) return 0;
    if (!cg_world_protocol_character_details(&details, 0x4000, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, slot, packet, length)) success = 0;
    if (!cg_world_protocol_character_status(&status, -1, context->mode, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, slot, packet, length)) success = 0;
    if (!cg_world_protocol_character_status(&status, 0x20000a, context->mode, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, slot, packet, length)) success = 0;
    if (!cg_world_protocol_character_details(&details, 0x1000, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, slot, packet, length)) success = 0;
    return success;
}

int cg_login_network_send_job(cg_login_network *network, int slot, int32_t serial,
                                const cg_job_table *jobs)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    const cg_job_record *job;
    char packet[144];
    size_t length;
    int index;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || jobs == NULL ||
        (jobs->count != 0 && jobs->entries == NULL)) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    index = cg_job_find_index(jobs, character->state.integers[50]);
    if (index < 0) return 1;
    job = jobs->entries + index;
    if (memchr(job->names[0], '\0', sizeof(job->names[0])) == NULL ||
        !cg_world_protocol_job(job->fields[1], (const char *)job->names[0],
                                packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_titles(cg_login_network *network, int slot, int32_t serial,
                                    const cg_title_names *names)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    cg_world_title titles[48];
    char packet[4104];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (character->work_4148 != 0) return 1;
    if (!cg_character_titles_view(character->titles, names, titles) ||
        !cg_world_protocol_titles(titles, packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_area(cg_login_network *network, int slot, int32_t serial,
                                const cg_encounter_file *encounters)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    char packet[128];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || network->world == NULL) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (!cg_character_area_update(&character->state, network->world->maps, encounters, &character->area) ||
        !cg_world_protocol_oahi(character->area.values[0], character->area.values[1],
                                packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_map_effects(cg_login_network *network, int slot, int32_t serial, uint32_t current_time)
{
    cg_character_runtime *character = item_target_character(network, slot);
    const cg_effect_table *effects;
    time_t timestamp = (time_t)current_time;
    struct tm local_time;
    uint32_t mask = 0;
    char packet[128];
    size_t length;
    size_t i;
    int success = 1;

    if (character == NULL || serial < 0 || network->connections[slot].session.serial != serial) return 0;
    effects = network->map_effects;
    if (effects != NULL && effects->count != 0 && effects->entries == NULL) return 0;
    if (effects != NULL && effects->count != 0) {
        struct tm *converted = localtime(&timestamp);

        if (converted == NULL) return 0;
        local_time = *converted;
    }
    if (character->work_4148 == 0 &&
        (!cg_world_protocol_map_effect(0, 0, packet, sizeof(packet), &length) ||
         !cg_login_network_emit(network, slot, packet, length))) success = 0;
    if (effects != NULL) {
        for (i = 0; i < effects->count; ++i) {
            const cg_effect_record *effect = effects->entries + i;

            if (effect->group != character->state.integers[3] || effect->floor != character->state.integers[4] ||
                !cg_effect_schedule_matches(effect, &local_time, timestamp)) continue;
            if (character->work_4148 == 0 &&
                (!cg_world_protocol_map_effect(walk_signed_value(effect->mask), effect->enabled,
                                                packet, sizeof(packet), &length) ||
                 !cg_login_network_emit(network, slot, packet, length))) success = 0;
            if (effect->enabled == 0) mask &= ~effect->mask;
            else mask |= effect->mask;
        }
    }
    character->map_effect_mask = mask;
    return success;
}

int cg_login_network_send_warp_state(cg_login_network *network, int slot, int32_t serial,
                                        const cg_encounter_file *encounters)
{
    cg_character_runtime *character = item_target_character(network, slot);
    cg_login_connection *connection;
    const cg_map_object *object;
    int success = 1;

    if (character == NULL || serial < 0 || network->world == NULL || network->world->maps == NULL ||
        network->world->objects == NULL || encounters == NULL) return 0;
    connection = network->connections + slot;
    if (connection->session.serial != serial) return 0;
    object = cg_map_objects_get(network->world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != character->number ||
        object->fields[2] != character->state.integers[3] || object->fields[5] != character->state.integers[4] ||
        object->fields[3] != character->state.integers[5] || object->fields[4] != character->state.integers[6]) return 0;
    if (!cg_login_network_send_area(network, slot, serial, encounters)) success = 0;
    if (character->work_4148 == 0 && !cg_login_network_flush_motions(network, slot)) success = 0;
    character->work_918 = walk_signed_value((uint32_t)character->work_918 + 1u);
    if (!cg_world_map_service_send_header(network->world, &character->state, character->work_918,
                                            slot, cg_login_network_emit, network)) success = 0;
    if (character->work_698 == 0 && !cg_login_network_send_objects(network, slot, serial)) success = 0;
    return success;
}

int cg_login_network_send_entry_flags(cg_login_network *network, int slot, int32_t serial)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    char packet[128];
    int32_t flags;
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (!cg_character_login_entry_flags(&character->state, &flags) ||
        !cg_world_protocol_entry_flags(flags, packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_pet_points(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, uint32_t flags)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    const cg_character_pet_slot *pet;
    int32_t points;
    char packet[128];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || pet_slot < 0 || pet_slot >= 5) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->pets_loaded ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    pet = cg_character_pool_pet(connection->character_pool, character->number, 0, pet_slot);
    if (character->work_4148 != 0 || pet == NULL) return 1;
    points = pet->pet.fields[42];
    if (points <= 0 && (flags & 1u) == 0) return 1;
    if (!cg_world_protocol_pet_points(pet_slot, points, packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_pet_status(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, int32_t mask,
                                        const cg_experience_table *experience,
                                        int use_custom, int maximum_level)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    cg_character_pet_slot *pet;
    cg_world_pet_status status;
    const cg_world_pet_status *value = NULL;
    char packet[1048];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || pet_slot < -1 || pet_slot >= 5) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->pets_loaded ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (character->work_4148 != 0) return 1;
    pet = cg_character_pool_pet(connection->character_pool, character->number, 0, pet_slot);
    if (pet != NULL) {
        if (!pet->status_valid || !cg_character_pet_status_view(&pet->pet, &pet->status,
                character->state.cdkey, experience, use_custom, maximum_level, &status)) return 0;
        value = &status;
    }
    if (!cg_world_protocol_pet_status(pet_slot, value, mask, packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_pet_details(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, int32_t mask)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    const cg_character_pet_slot *pet;
    cg_world_pet_details details;
    const cg_world_pet_details *value = NULL;
    char packet[1048];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || pet_slot < 0 || pet_slot >= 5) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character || !character->pets_loaded ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (character->work_4148 != 0) return 1;
    pet = cg_character_pool_pet(connection->character_pool, character->number, 0, pet_slot);
    if (pet != NULL) {
        if (!pet->status_valid || !cg_character_pet_details_view(&pet->pet, pet->status.combat,
                character->pets[pet_slot].sequence, pet->equipment_weight, &details)) return 0;
        value = &details;
    }
    if (!cg_world_protocol_pet_details(pet_slot, value, mask, packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_create_pet(cg_login_network *network, int slot, int32_t serial,
                                    const cg_character_pet_source *source,
                                    const cg_character_pet_creation_context *creation,
                                    const cg_character_stat_tables *stats,
                                    const cg_suit_table *suits,
                                    const cg_character_suit_limits *limits, int *pet_slot)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    int created;
    int synchronized;

    if (pet_slot == NULL) return 0;
    *pet_slot = -1;
    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || creation == NULL) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->pets_loaded ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    created = cg_character_pool_create_pet(connection->character_pool, connection->character_number,
                                            source, creation, stats, suits, limits);
    if (created < 0) return 0;
    *pet_slot = created;
    synchronized = cg_login_network_send_pet_status(network, slot, serial, created, -1,
                        creation->experience, creation->use_custom_experience, creation->maximum_level);
    if (!cg_login_network_send_pet_details(network, slot, serial, created, -1)) synchronized = 0;
    return synchronized ? 1 : -1;
}

int cg_login_network_send_pet_skills(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, const cg_login_pet_skill_context *context)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    const cg_character_pet_slot *pet;
    cg_world_pet_skill skills[10];
    char packet[8216];
    size_t count;
    size_t length;
    size_t i;
    int32_t cost_rate = 1000;
    int selected_suit;
    cg_character_skill_option_context options;
    const cg_character_skill_option_context *current_options = NULL;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || pet_slot < 0 || pet_slot >= 5 ||
        context == NULL) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->pets_loaded ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (character->work_4148 != 0) return 1;
    pet = cg_character_pool_pet(connection->character_pool, character->number, 0, pet_slot);
    if (pet == NULL) return 1;
    if (character->skills == NULL || character->skill_techs == NULL ||
        character->skill_tech_counts == NULL || character->tech_limit == 0 ||
        character->active_suit_count > sizeof(character->active_suits) / sizeof(character->active_suits[0])) return 0;
    if (context->options != NULL) {
        options = *context->options;
        options.active = character->active_suits;
        options.count = character->active_suit_count;
        current_options = &options;
    }
    for (i = 0; i < character->skill_count; ++i) {
        if (character->skills[i].id != 71) continue;
        if (!cg_character_pet_skill_cost_rate(&character->state, context->skills, context->jobs,
                                                context->techs,
                                                character->skill_techs + i * character->tech_limit,
                                                character->skill_tech_counts[i], character->level_limit,
                                                current_options, &cost_rate, &selected_suit)) return 0;
        if (selected_suit >= 0) character->work_a94 = selected_suit;
        break;
    }
    if (!cg_character_pet_skills_view(&pet->pet, context->techs, context->messages,
                                        cost_rate, skills, &count)) return 0;
    if (count == 0) return 1;
    if (!cg_world_protocol_pet_skills(pet_slot, skills, count, packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

static int prepare_inventory_view(const cg_login_inventory_context *context,
                                    const cg_character_login_state *owner,
                                    const cg_character_item *item, int32_t level_limit,
                                    cg_character_item_view_context *view)
{
    if (context->display != NULL) {
        return context->display(context->context, owner, item, view);
    }
    if (context->effects == NULL) return 0;
    view->category = cg_character_item_category(item->fields[3], -1);
    view->effects_context = context->effects;
    if (owner->integers[0] == 1) {
        if (!cg_character_item_use_check(owner, item, context->jobs, view->category,
                                            level_limit, NULL, NULL, &view->use_result)) return 0;
    }
    return 1;
}

static int prepare_inventory_effects(const cg_character_item *item,
                                        cg_character_item_view_context *view, int owner_kind,
                                        cg_character_pool *pool, int number,
                                        const cg_item_limit_table *limits, char output[512])
{
    cg_character_item_effects_context context;
    cg_character_inventory_entry inventory[8] = {0};
    cg_character_runtime *owner;
    size_t count = 0;
    size_t i;
    size_t length;

    if (item->fields[63] == 0 || view->effects != NULL) return 1;
    if (view->effects_context == NULL) return 0;
    owner = cg_character_pool_get(pool, number);
    if (owner != NULL) {
        count = owner->inventory_count < 8 ? owner->inventory_count : 8;
        for (i = 0; i < count; ++i) {
            const cg_character_inventory_entry *entry = cg_character_pool_inventory_item(pool, number, 0, (int)i);

            if (entry != NULL) inventory[i] = *entry;
        }
    }
    context = *view->effects_context;
    context.owner_kind = owner_kind;
    context.inventory = inventory;
    context.inventory_count = count;
    context.limits = limits;
    context.extended_category = (uint32_t)view->category;
    if (!cg_character_item_effects_text(item, &context, output, 512, &length)) return 0;
    view->effects = output;
    return 1;
}

typedef struct {
    cg_login_network *network;
    int slot;
    int recipient;
    char items[32768];
    size_t used;
} trade_offer_binding;

static int trade_offer_flush_items(trade_offer_binding *binding)
{
    char packet[65552];
    size_t length;

    if (binding->used == 0) return 1;
    if (!cg_world_protocol_trade_items(binding->items, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->recipient, packet, length)) return 0;
    binding->used = 0;
    binding->items[0] = '\0';
    return 1;
}

static int trade_offer_items_completed(void *context)
{
    return trade_offer_flush_items(context);
}

static int trade_offer_item(void *context, cg_character_runtime *owner, int slot, int32_t index)
{
    trade_offer_binding *binding = context;
    const cg_login_inventory_context *inventory = binding->network->trade_actions->inventory;
    cg_character_inventory_entry *entry = cg_character_pool_inventory_item(
        binding->network->connections[binding->slot].character_pool, owner->number, 0, slot);
    cg_character_item_view_context view = {0};
    cg_world_inventory_display display;
    char effects[512];
    char record[512];
    size_t length;

    if (entry == NULL ||
        !prepare_inventory_view(inventory, &owner->state, &entry->item, owner->level_limit, &view)) return 0;
    view.cdkey = owner->state.cdkey;
    view.runtime_2ec = entry->runtime_enabled;
    if (!prepare_inventory_effects(&entry->item, &view, owner->state.integers[0],
                                    binding->network->connections[binding->slot].character_pool, owner->number, inventory->limits, effects) ||
        !cg_character_item_display_view(&entry->item, &view, &display)) return 0;
    if (index > 27) {
        uint32_t bits = (uint32_t)index - (uint32_t)owner->inventory_page * 20u;

        index = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    }
    if (!cg_world_protocol_inventory_record(index, &display, record, sizeof(record), &length) ||
        length + 1 >= sizeof(binding->items) - binding->used) return 0;
    memcpy(binding->items + binding->used, record, length);
    binding->used += length;
    binding->items[binding->used++] = '|';
    binding->items[binding->used] = '\0';
    return 1;
}

static int trade_offer_pet(void *context, cg_character_runtime *owner, cg_character_runtime *recipient,
                            int slot, int32_t index, int accepted)
{
    trade_offer_binding *binding = context;
    const cg_login_trade_context *actions = binding->network->trade_actions;
    cg_character_pet_slot *pet = cg_character_pool_pet(binding->network->connections[binding->slot].character_pool,
                                                        owner->number, 0, slot);
    cg_world_trade_pet view;
    char record[32768];
    char packet[65552];
    size_t length;
    size_t i;

    if (pet == NULL || !trade_offer_flush_items(binding)) return 0;
    if (!accepted) {
        const char *name = pet->pet.strings[1][0] == '\0' ? pet->pet.strings[0] : pet->pet.strings[1];

        if (memchr(recipient->state.name, '\0', sizeof(recipient->state.name)) == NULL ||
            memchr(name, '\0', 32) == NULL ||
            snprintf(record, 256, trade_localized_message(binding->network, actions->pet_level_message, 1389),
                        recipient->state.name, name) < 0) return 0;
        if (!cg_world_protocol_zd(record, packet, sizeof(packet), &length)) return 0;
        if (owner->work_4148 == 0 && !cg_login_network_emit(binding->network, binding->slot, packet, length)) return 0;
        return recipient->work_4148 != 0 || cg_login_network_emit(binding->network, binding->recipient, packet, length);
    }
    if (!cg_character_trade_pet_view(pet, &view) ||
        !cg_world_protocol_trade_pet_record(&view, record, sizeof(record), &length) ||
        !cg_world_protocol_trade_pet(index, record, 0, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->recipient, packet, length)) return 0;
    record[0] = '\0';
    for (i = 0; i < 10; ++i) {
        int found = cg_tech_find_index(actions->techs, pet->pet.skills[i]);

        if (found < 0) continue;
        if (memchr(actions->techs->entries[found].text[0], '\0',
                    sizeof(actions->techs->entries[found].text[0])) == NULL ||
            snprintf(record, 256, "%s|", actions->techs->entries[found].text[0]) < 0) return 0;
    }
    return record[0] == '\0' ||
                (cg_world_protocol_trade_pet(index, record, 1, packet, sizeof(packet), &length) &&
                 cg_login_network_emit(binding->network, binding->recipient, packet, length));
}

static int trade_offer_completed(void *context, cg_character_runtime *owner)
{
    trade_offer_binding *binding = context;
    char packet[128];
    size_t length;

    if (!trade_offer_flush_items(binding)) return 0;
    if (owner->trade.gold > 0 &&
        (!cg_world_protocol_trade_gold(owner->trade.gold, packet, sizeof(packet), &length) ||
         !cg_login_network_emit(binding->network, binding->recipient, packet, length))) return 0;
    return cg_world_protocol_trade_offer_end(packet, sizeof(packet), &length) &&
                cg_login_network_emit(binding->network, binding->recipient, packet, length);
}

int cg_login_network_trade_offer(cg_login_network *network, int slot,
                                    const char *items, const char *pets, int32_t gold)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    trade_offer_binding binding = {0};
    cg_character_trade_offer_context context = {
        trade_offer_item, trade_offer_items_completed, trade_offer_pet, trade_offer_completed, &binding
    };
    size_t i;

    if (owner == NULL || items == NULL || pets == NULL || network->trade_actions == NULL ||
        network->trade_actions->inventory == NULL || network->trade_actions->techs == NULL ||
        (network->trade_actions->techs->count != 0 && network->trade_actions->techs->entries == NULL)) return 0;
    binding.network = network;
    binding.slot = slot;
    for (i = 0; i < network->count && i <= INT_MAX; ++i) {
        cg_character_runtime *recipient;
        int result;

        if (network->connections[i].socket_fd < 0 ||
            network->connections[i].socket_fd != owner->trade.partner_fd) continue;
        recipient = item_target_character(network, (int)i);
        if (recipient == NULL || network->connections[i].character_pool != network->connections[slot].character_pool) break;
        binding.recipient = (int)i;
        result = cg_character_pool_prepare_trade_offer(network->connections[slot].character_pool,
                    owner->number, recipient->number, network->connections[slot].socket_fd,
                    network->connections[i].socket_fd);
        if (result != 1) {
            size_t length;
            int sent = send_trade_cancel(network, slot, owner);

            if (!cg_world_protocol_trade_status(0, binding.items, sizeof(binding.items), &length)) return 0;
            return cg_login_network_emit(network, binding.recipient, binding.items, length) && sent;
        }
        result = cg_character_pool_trade_offer(network->connections[slot].character_pool, owner->number,
                    recipient->number, network->connections[slot].socket_fd, network->connections[i].socket_fd,
                    items, pets, gold, &context);
        return result >= 0;
    }
    return send_trade_cancel(network, slot, owner);
}

int cg_login_network_send_pet_inventory(cg_login_network *network, int slot, int32_t serial,
                                        int pet_slot, int item_slot,
                                        const cg_login_inventory_context *context)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    cg_character_pet_slot *pet;
    cg_character_inventory_entry *entry;
    cg_world_inventory_display display;
    const cg_world_inventory_display *value = NULL;
    cg_character_login_state state = {0};
    char effects[512];
    char record[512];
    char packet[1048];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || pet_slot < 0 || pet_slot >= 5 ||
        item_slot < 0 || item_slot >= 5 || context == NULL || context->maximum_items < 1) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character || !character->pets_loaded ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    pet = cg_character_pool_pet(connection->character_pool, character->number, 0, pet_slot);
    if (pet == NULL || item_slot >= pet->pet.fields[32] || item_slot >= context->maximum_items) return 1;
    entry = cg_character_pool_pet_equipment_item(connection->character_pool, character->number, 0, pet_slot, item_slot);
    if (entry != NULL) {
        cg_character_item *item = &entry->item;
        cg_character_item_view_context view = {0};
        int type_flags;

        if (memchr(pet->pet.strings[0], '\0', sizeof(pet->pet.strings[0])) == NULL ||
            memchr(pet->pet.strings[1], '\0', sizeof(pet->pet.strings[1])) == NULL ||
            memchr(pet->pet.strings[2], '\0', sizeof(pet->pet.strings[2])) == NULL) return 0;
        memcpy(state.integers, pet->pet.fields, sizeof(pet->pet.fields));
        memcpy(state.name, pet->pet.strings[0], sizeof(state.name));
        memcpy(state.own_title, pet->pet.strings[1], sizeof(state.own_title));
        memcpy(state.cdkey, pet->pet.strings[2], sizeof(state.cdkey));
        state.data_flags = pet->pet.data_flags;
        if (!cg_character_item_start_timer(item, context->limits, context->current_time) ||
            !prepare_inventory_view(context, &state, item, state.integers[8], &view)) return 0;
        view.cdkey = state.cdkey;
        view.runtime_2ec = entry->runtime_enabled;
        type_flags = context->pet_type_flags == NULL ? cg_character_pet_item_type_flags(item->fields[3]) :
                        context->pet_type_flags(context->context, item->fields[3]);
        if (!cg_character_pet_item_use_check(&state, item, type_flags, &view.use_result)) return 0;
        if (!prepare_inventory_effects(item, &view, state.integers[0], NULL, -1,
                                        context->limits, effects)) return 0;
        if (!cg_character_item_display_view(item, &view, &display)) return 0;
        value = &display;
    }
    if (!cg_world_protocol_inventory_record(item_slot, value, record, sizeof(record), &length) ||
        !cg_world_protocol_pet_inventory(pet_slot, record, packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_skill_summary(cg_login_network *network, int slot, int32_t serial,
                                        const cg_skill_table *skills, const cg_job_table *jobs,
                                        const cg_skill_exp_table *experience)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    cg_world_skill_summary *summaries;
    char packet[8216];
    size_t length;
    size_t i;
    int result;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || skills == NULL || jobs == NULL) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state || character->skills == NULL ||
        character->skill_count > INT_MAX || character->skill_count > SIZE_MAX / sizeof(*summaries) ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (character->skill_count == 0) return 1;
    summaries = calloc(character->skill_count, sizeof(*summaries));
    if (summaries == NULL) return 0;
    for (i = 0; i < character->skill_count; ++i) {
        if (!cg_character_skill_summary_view(&character->state, character->skills + i,
                                                skills, jobs, experience, summaries + i)) {
            free(summaries);
            return 0;
        }
        summaries[i].slot = (int32_t)i;
    }
    result = cg_world_protocol_skill_summary(summaries, character->skill_count,
                                                packet, sizeof(packet), &length);
    free(summaries);
    return result && cg_login_network_emit(network, slot, packet, length);
}

static int send_skill_slots(cg_login_network *network, int slot, int32_t serial, int selected,
                                    const cg_character_skill_view_context *view,
                                    const cg_character_skill_display_context *display)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    cg_character_skill_display_context formatting;
    cg_character_skill_view_context current_view;
    char packet[8216];
    size_t i;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || view == NULL || display == NULL) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state || character->skills == NULL ||
        character->skill_count > INT_MAX ||
        character->active_suit_count > sizeof(character->active_suits) / sizeof(character->active_suits[0]) ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (selected >= 0 && (size_t)selected >= character->skill_count) return 0;
    formatting = *display;
    formatting.client_kind = connection->session.client_kind;
    formatting.active = character->active_suits;
    formatting.count = character->active_suit_count;
    current_view = *view;
    current_view.level_limit = character->level_limit;
    for (i = 0; i < character->skill_count; ++i) {
        cg_world_skill_level *levels;
        size_t count;
        size_t length;
        int result;

        if ((selected >= 0 && i != (size_t)selected) || character->skills[i].id == -1) continue;
        if (!cg_character_skill_levels(&character->state, character->skills + i,
                                        &current_view, &formatting, &levels, &count)) return 0;
        result = cg_world_protocol_skill((int32_t)i, levels, count,
                                            packet, sizeof(packet), &length);
        free(levels);
        if (!result || !cg_login_network_emit(network, slot, packet, length)) return 0;
    }
    return 1;
}

int cg_login_network_send_skills(cg_login_network *network, int slot, int32_t serial,
                                    const cg_character_skill_view_context *view,
                                    const cg_character_skill_display_context *display)
{
    return send_skill_slots(network, slot, serial, -1, view, display);
}

int cg_login_network_send_skill(cg_login_network *network, int slot, int32_t serial, int skill_slot,
                                    const cg_character_skill_view_context *view,
                                    const cg_character_skill_display_context *display)
{
    if (skill_slot < 0) return 0;
    return send_skill_slots(network, slot, serial, skill_slot, view, display);
}

int cg_login_network_send_inventory(cg_login_network *network, int slot, int32_t serial,
                                    const int *slots, size_t count,
                                    const cg_login_inventory_context *context)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    char (*storage)[512];
    const char **records;
    char *packet;
    size_t used = 0;
    size_t length;
    size_t i;
    int result = 0;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || slots == NULL || count == 0 ||
        context == NULL || context->maximum_items < 1 ||
        (context->display == NULL && (context->effects == NULL || context->jobs == NULL)) ||
        count > (size_t)context->maximum_items || count > SIZE_MAX / sizeof(*storage) ||
        count > SIZE_MAX / sizeof(*records)) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state || character->inventory == NULL ||
        character->inventory_page < 0 || character->inventory_page > (INT_MAX - 27) / 20 ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    storage = malloc(count * sizeof(*storage));
    records = malloc(count * sizeof(*records));
    packet = malloc(32776);
    if (storage == NULL || records == NULL || packet == NULL) goto done;
    for (i = 0; i < count; ++i) {
        cg_character_inventory_entry *entry;
        cg_world_inventory_display display;
        const cg_world_inventory_display *value = NULL;
        char effects[512];
        int physical;
        int wire;

        if (!cg_character_inventory_slot(slots[i], character->state.integers[32],
                context->maximum_items, character->inventory_page, &physical)) continue;
        wire = physical;
        entry = cg_character_pool_inventory_item(connection->character_pool, connection->character_number, 0, physical);
        if (entry != NULL) {
            cg_character_item *item = &entry->item;
            cg_character_item_view_context view = {0};

            if (!cg_character_item_start_timer(item, context->limits, context->current_time) ||
                !prepare_inventory_view(context, &character->state, item,
                                            character->level_limit, &view)) goto done;
            view.cdkey = character->state.cdkey;
            view.runtime_2ec = entry->runtime_enabled;
            if (!prepare_inventory_effects(item, &view, character->state.integers[0],
                                            connection->character_pool, character->number,
                                            context->limits, effects)) goto done;
            if (!cg_character_item_display_view(item, &view, &display)) goto done;
            value = &display;
            if (physical > 27) wire -= character->inventory_page * 20;
        } else if (physical > 7) wire -= character->inventory_page * 20;
        if (!cg_world_protocol_inventory_record(wire, value, storage[used], sizeof(*storage), &length)) goto done;
        records[used] = storage[used];
        ++used;
    }
    if (used == 0) result = 1;
    else if (cg_world_protocol_inventory(records, used, packet, 32776, &length)) {
        result = cg_login_network_emit(network, slot, packet, length);
    }

done:
    free(packet);
    free(records);
    free(storage);
    return result;
}

static int item_expiry_connection(const cg_login_item_expiry_binding *binding,
                                    const cg_character_runtime *character)
{
    size_t i;

    for (i = 0; i < binding->network->count; ++i) {
        const cg_login_connection *connection = binding->network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == character &&
            character->source == connection->loaded_character && connection->world_character == &character->state) {
            return (int)i;
        }
    }
    return -1;
}

static void item_expiry_expired(void *context, cg_character_runtime *character, int slot,
                                const cg_character_item *item)
{
    cg_login_item_expiry_binding *binding = context;
    char message[256];
    char packet[1024];
    size_t length;
    int connection;

    (void)slot;
    if (memchr(item->strings[1], '\0', sizeof(item->strings[1])) == NULL) {
        binding->success = 0;
        return;
    }
    if (snprintf(message, sizeof(message), cg_localized_message_get(binding->messages, 557), item->strings[1]) < 0) {
        binding->success = 0;
        return;
    }
    connection = item_expiry_connection(binding, character);
    if (connection >= 0 && character->work_4148 == 0 &&
        (!cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
         !cg_login_network_emit(binding->network, connection, packet, length))) binding->success = 0;
    if (snprintf(message, sizeof(message), cg_localized_message_get(binding->messages, 558), item->fields[9]) < 0) {
        binding->success = 0;
        return;
    }
    binding->audit(binding->context, character, item, message);
}

static void item_expiry_updated(void *context, cg_character_runtime *character, int slot, int32_t current_time)
{
    cg_login_item_expiry_binding *binding = context;
    cg_login_inventory_context inventory = *binding->inventory;
    int connection = item_expiry_connection(binding, character);

    inventory.current_time = (uint32_t)current_time;
    if (connection >= 0 && character->work_4148 == 0 &&
        !cg_login_network_send_inventory(binding->network, connection,
            binding->network->connections[connection].session.serial, &slot, 1, &inventory)) binding->success = 0;
}

static void item_expiry_released(void *context, cg_character_item *item)
{
    cg_login_item_expiry_binding *binding = context;

    binding->released(binding->context, item);
}

int cg_login_network_prepare_item_expiry(cg_login_item_expiry_binding *binding,
                                        cg_character_item_expiry_context *out)
{
    if (binding == NULL || out == NULL || binding->network == NULL ||
        binding->network->connections == NULL || binding->inventory == NULL ||
        binding->audit == NULL) return 0;
    out->expired = item_expiry_expired;
    out->updated = item_expiry_updated;
    out->released = binding->released == NULL ? NULL : item_expiry_released;
    out->context = binding;
    binding->success = 1;
    return 1;
}

static const cg_character_item *item_watch_lookup(void *context, int number)
{
    cg_login_item_watch_binding *binding = context;

    return binding->configuration.item(binding->configuration.context, number);
}

static void item_watch_released(void *context, int number)
{
    cg_login_item_watch_binding *binding = context;

    binding->configuration.released(binding->configuration.context, number);
}

static void item_watch_expired(void *context, const cg_character_item *item, const cg_map_object *object)
{
    cg_login_item_watch_binding *binding = context;

    binding->configuration.expired(binding->configuration.context, item, object);
}

static void item_watch_house_key_expired(void *context, int group, int floor)
{
    cg_login_item_watch_binding *binding = context;

    binding->configuration.house_key_expired(binding->configuration.context, group, floor);
}

static void item_watch_deleted(void *context, const cg_character_item *item,
                                const cg_character_runtime *watcher)
{
    cg_login_item_watch_binding *binding = context;
    const char *name;
    char message[256];
    char packet[1024];
    size_t length;
    size_t i;
    int written;

    if (binding->configuration.deleted_by_watch != NULL) {
        binding->configuration.deleted_by_watch(binding->configuration.context, item, watcher);
        return;
    }
    if (watcher->work_4148 != 0) return;
    name = item->strings[item->fields[63] != 0 ? 1 : 0];
    if (memchr(name, '\0', 32) == NULL) {
        binding->success = 0;
        return;
    }
    written = snprintf(message, sizeof(message), cg_localized_message_get(binding->messages, 1350), name);
    if (written < 0 ||
        !cg_world_protocol_zd(message, packet, sizeof(packet), &length)) {
        binding->success = 0;
        return;
    }
    for (i = 0; i < binding->network->count; ++i) {
        const cg_login_connection *connection = binding->network->connections + i;

        if (connection->socket_fd < 0 ||
            cg_character_pool_get(connection->character_pool, connection->character_number) != watcher ||
            watcher->source != connection->loaded_character || connection->world_character != &watcher->state) continue;
        if (!cg_login_network_emit(binding->network, (int)i, packet, length)) binding->success = 0;
        return;
    }
}

int cg_login_network_prepare_item_watch(cg_login_item_watch_binding *binding,
                                        cg_character_item_watch_context *out)
{
    cg_character_item_watch_context pending;

    if (binding == NULL || out == NULL || out == &binding->configuration ||
        binding->network == NULL || binding->network->connections == NULL ||
        binding->configuration.maximum_items < 0 || binding->configuration.expired == NULL) return 0;
    pending = binding->configuration;
    pending.item = pending.item == NULL ? NULL : item_watch_lookup;
    pending.released = pending.released == NULL ? NULL : item_watch_released;
    pending.expired = item_watch_expired;
    pending.deleted_by_watch = item_watch_deleted;
    pending.house_key_expired = pending.house_key_expired == NULL ? NULL : item_watch_house_key_expired;
    pending.context = binding;
    *out = pending;
    binding->success = 1;
    return 1;
}

static int broadcast_object_packet(cg_login_network *network, const cg_map_object *object,
                                    const char *packet, size_t length)
{
    const cg_world_map_service *world = network->world;
    size_t i;

    if (world == NULL || world->objects == NULL || object == NULL || packet == NULL) return 0;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;
        const cg_character_runtime *recipient;
        const cg_map_object *target;
        int64_t dx;
        int64_t dy;

        if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1) continue;
        recipient = cg_character_pool_get(connection->character_pool, connection->character_number);
        if (recipient == NULL || recipient->state.integers[0] != 1 ||
            recipient->work_698 != 0 || recipient->work_4148 != 0 ||
            recipient->source != connection->loaded_character ||
            connection->world_character != &recipient->state) continue;
        target = cg_map_objects_get(world->objects, recipient->map_object);
        if (target == NULL || target->fields[0] != 1 || target->fields[1] != recipient->number ||
            target->fields[2] != object->fields[2] || target->fields[5] != object->fields[5]) continue;
        dx = (int64_t)target->fields[3] - object->fields[3];
        dy = (int64_t)target->fields[4] - object->fields[4];
        if (dx < -11 || dx > 11 || dy < -11 || dy > 11) continue;
        cg_login_network_emit(network, (int)i, packet, length);
    }
    return 1;
}

static int broadcast_watched_object(cg_login_network *network, cg_character_pool *pool,
                                    const cg_map_object *source, int event, int motion,
                                    const char *packet, size_t length)
{
    cg_map_object origin = *source;
    const cg_character_runtime *character = origin.fields[0] == 1 ?
                                                cg_character_pool_get(pool, origin.fields[1]) : NULL;
    const cg_character_pet_slot *pet = origin.fields[0] == 1 && character == NULL ?
                                                cg_character_pool_pet_by_number(pool, origin.fields[1]) : NULL;
    int dx;
    int dy;

    if ((character != NULL && (character->other_flags & (1u << 6)) != 0) ||
        (pet != NULL && (pet->other_flags & (1u << 6)) != 0)) return 1;
    for (dx = -11; dx <= 11; ++dx) {
        for (dy = -11; dy <= 11; ++dy) {
            int64_t x = (int64_t)origin.fields[3] + dx;
            int64_t y = (int64_t)origin.fields[4] + dy;
            const cg_map_object *object;

            if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX) continue;
            object = cg_map_objects_first(network->world->objects, (unsigned)origin.fields[2],
                                            origin.fields[5], (int)x, (int)y);
            while (object != NULL) {
                size_t next = object->next;

                if (object->fields[0] == 2 && network->item_watch != NULL) {
                    if (!watch_ground_item(network, pool, object->number, origin.number)) return 0;
                } else if (object->fields[0] == 3 && network->gold_watch != NULL) {
                    if (!watch_ground_gold(network, pool, object->number)) return 0;
                } else if (object->fields[0] == 1 && network->pet_watch_expiry != NULL &&
                            cg_character_pool_pet_by_number(pool, object->fields[1]) != NULL) {
                    if (!watch_ground_pet(network, pool, object->number, origin.number, event)) return 0;
                } else if (object->fields[0] == 1 && packet != NULL) {
                    size_t i;

                    for (i = 0; i < network->count; ++i) {
                        cg_login_connection *connection = network->connections + i;
                        const cg_character_runtime *recipient;

                        if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
                            connection->session.connection_type != 2 || connection->session.phase != 1 ||
                            connection->character_pool != pool || connection->character_number != object->fields[1]) continue;
                        recipient = cg_character_pool_get(pool, connection->character_number);
                        if (recipient == NULL || recipient->state.integers[0] != 1 ||
                            recipient->map_object != object->number || (origin.fields[0] == 1 && recipient->work_698 != 0) ||
                            recipient->work_4148 != 0 || recipient->source != connection->loaded_character ||
                            connection->world_character != &recipient->state ||
                            (character != NULL && character->state.integers[0] == 1 &&
                                !cg_character_pool_player_event_visible(pool, character->number, recipient->number, event))) continue;
                        if (motion) cg_login_network_queue_motion(network, (int)i, packet, length);
                        else cg_login_network_emit(network, (int)i, packet, length);
                    }
                }
                object = next == SIZE_MAX || next > INT_MAX ? NULL :
                            cg_map_objects_get(network->world->objects, (int)next);
            }
        }
    }
    return 1;
}

static void broadcast_pet_event(cg_login_network *network, cg_character_pet_slot *pet,
                                    int event, int parameter, int32_t value)
{
    const cg_map_object *object;
    char record[128];
    size_t length;
    size_t i;

    if (network == NULL || network->connections == NULL || network->world == NULL ||
        network->world->objects == NULL || pet == NULL || !pet->present || pet->pet.fields[0] != 3 ||
        (pet->other_flags & (1u << 6)) != 0) return;
    object = cg_map_objects_get(network->world->objects, pet->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != pet->number ||
        object->fields[2] != pet->pet.fields[3] || object->fields[5] != pet->pet.fields[4] ||
        object->fields[3] != pet->pet.fields[5] || object->fields[4] != pet->pet.fields[6]) return;
    if (parameter) {
        if (!cg_world_protocol_parameter_record(object->number, object->fields[3], object->fields[4],
                event, pet->pet.fields[7], value, record, sizeof(record), &length)) return;
    } else if (!cg_world_protocol_action_record(object->number, object->fields[3], object->fields[4],
                event, pet->pet.fields[7], record, sizeof(record), &length)) return;
    for (i = 0; i < network->count; ++i) {
        cg_character_pool *pool = network->connections[i].character_pool;

        if (cg_character_pool_pet_by_number(pool, pet->number) == pet) {
            broadcast_watched_object(network, pool, object, event, 1, record, length);
            return;
        }
    }
}

void cg_login_network_pet_action(void *context, cg_character_pet_slot *pet, int event)
{
    broadcast_pet_event(context, pet, event, 0, 0);
}

void cg_login_network_pet_walk(void *context, cg_character_pet_slot *pet, int32_t speed)
{
    broadcast_pet_event(context, pet, 1, 1, speed);
}

static int pet_watch_random(void *context, int lower, int upper)
{
    cg_login_pet_watch_binding *binding = context;
    const cg_character_pet_watch_reaction_context *base = binding->configuration.reaction;

    return base->random(base->context, lower, upper);
}

static void pet_watch_expired(void *context, const cg_character_pet_slot *pet)
{
    cg_login_pet_watch_binding *binding = context;

    binding->configuration.expired(binding->configuration.context, pet);
}

static void pet_watch_action(void *context, cg_character_pet_slot *pet, int event)
{
    cg_login_pet_watch_binding *binding = context;
    const cg_character_pet_watch_reaction_context *base = binding->configuration.reaction;

    if (base->action != NULL) base->action(base->context, pet, event);
    else cg_login_network_pet_action(binding->network, pet, event);
}

static int32_t pet_watch_blocked_speed(void *context, const cg_character_pet_slot *pet)
{
    cg_login_pet_watch_binding *binding = context;

    return binding->walk->blocked_speed == NULL ? pet->work_7e4 :
                binding->walk->blocked_speed(binding->walk->context, pet);
}

static void pet_watch_special_block(void *context, int number, cg_character_pet_slot *pet)
{
    cg_login_pet_watch_binding *binding = context;

    binding->walk->special_block(binding->walk->context, number, pet);
}

static void pet_watch_entered(void *context, cg_character_pet_slot *pet, const cg_character_walk_origin *origin)
{
    cg_login_pet_watch_binding *binding = context;

    if (binding->walk->entered != NULL) binding->walk->entered(binding->walk->context, pet, origin);
    else cg_login_network_pet_entered(binding->network, pet, origin);
}

static void pet_watch_departed(void *context, cg_character_pet_slot *pet, const cg_character_walk_origin *origin)
{
    cg_login_pet_watch_binding *binding = context;

    if (binding->walk->departed != NULL) binding->walk->departed(binding->walk->context, pet, origin);
    else cg_login_network_pet_departed(binding->network, pet, origin);
}

static void pet_watch_broadcast_walk(void *context, cg_character_pet_slot *pet, int32_t speed)
{
    cg_login_pet_watch_binding *binding = context;

    if (binding->walk->broadcast_walk != NULL) binding->walk->broadcast_walk(binding->walk->context, pet, speed);
    else cg_login_network_pet_walk(binding->network, pet, speed);
}

static void pet_watch_walk(void *context, cg_character_pet_slot *pet, int direction)
{
    cg_login_pet_watch_binding *binding = context;
    const cg_character_pet_watch_reaction_context *base = binding->configuration.reaction;

    if (base->walk != NULL) base->walk(base->context, pet, direction);
    else if (cg_character_pool_pet_walk_step(&binding->prepared_walk, pet, direction) < 0) binding->success = 0;
}

int cg_login_network_prepare_pet_watch(cg_login_pet_watch_binding *binding,
                                        cg_character_pet_watch_expiry_context *out)
{
    cg_character_pet_watch_expiry_context pending;
    const cg_character_pet_watch_reaction_context *base;

    if (binding == NULL || out == NULL || out == &binding->configuration ||
        binding->network == NULL || binding->network->connections == NULL ||
        binding->configuration.expired == NULL) return 0;
    base = binding->configuration.reaction;
    if (base == NULL || base == &binding->reaction || base->random == NULL) return 0;
    if (base->walk == NULL) {
        if (binding->walk == NULL || binding->walk == &binding->prepared_walk ||
            binding->walk->pool == NULL || binding->walk->walk == NULL) return 0;
        binding->prepared_walk = *binding->walk;
        binding->prepared_walk.blocked_speed = pet_watch_blocked_speed;
        binding->prepared_walk.special_block = binding->walk->special_block == NULL ? NULL : pet_watch_special_block;
        binding->prepared_walk.entered = pet_watch_entered;
        binding->prepared_walk.departed = pet_watch_departed;
        binding->prepared_walk.broadcast_walk = pet_watch_broadcast_walk;
        binding->prepared_walk.context = binding;
    }
    binding->reaction = *base;
    binding->reaction.random = pet_watch_random;
    binding->reaction.walk = pet_watch_walk;
    binding->reaction.action = pet_watch_action;
    binding->reaction.context = binding;
    pending = binding->configuration;
    pending.reaction = &binding->reaction;
    pending.expired = pet_watch_expired;
    pending.context = binding;
    *out = pending;
    binding->success = 1;
    return 1;
}

static int broadcast_map_object(cg_login_network *network, const cg_character_login_state *viewer,
                                const cg_map_object *object)
{
    const cg_world_map_service *world = network->world;
    const char *records[1];
    char record[512] = {0};
    char packet[1040];
    size_t length;
    int visible;

    if (world == NULL || world->objects == NULL || world->object_display == NULL || object == NULL) return 0;
    visible = world->object_display(world->object_context, viewer, object, record, sizeof(record));
    if (visible < 0 || memchr(record, '\0', sizeof(record)) == NULL) return 0;
    if (visible != 0) {
        records[0] = record;
        if (!cg_world_protocol_objects(records, 1, packet, sizeof(packet), &length)) return 0;
    } else length = 0;
    if (network->item_watch != NULL || network->gold_watch != NULL || network->pet_watch_expiry != NULL) {
        size_t i;

        for (i = 0; i < network->count; ++i) {
            cg_login_connection *connection = network->connections + i;
            const cg_character_runtime *owner = cg_character_pool_get(connection->character_pool,
                                                                        connection->character_number);

            if (owner != NULL && &owner->state == viewer) {
                return broadcast_watched_object(network, connection->character_pool, object, 0, 0,
                                                    visible == 0 ? NULL : packet, length);
            }
        }
        return 0;
    }
    return visible == 0 ? 1 : broadcast_object_packet(network, object, packet, length);
}

static int broadcast_entry_object(cg_login_network *network, cg_character_runtime *character)
{
    const cg_map_object *object;

    if (network->world == NULL || network->world->objects == NULL) return 0;
    object = cg_map_objects_get(network->world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != character->number) return 0;
    return broadcast_map_object(network, &character->state, object);
}

int cg_login_network_character_refresh(cg_login_network *network, cg_character_pool *pool, int number)
{
    cg_character_runtime *character;
    const cg_map_object *object;
    const char *records[1];
    char record[512] = {0};
    char packet[1040];
    size_t length;
    int visible;

    if (network == NULL || pool == NULL || network->world == NULL || network->world->objects == NULL ||
        network->world->object_display == NULL || (network->count != 0 && network->connections == NULL)) return 0;
    character = cg_character_pool_get(pool, number);
    if (character == NULL || character->state.integers[0] != 1) return 0;
    object = cg_map_objects_get(network->world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != number) return 0;
    visible = network->world->object_display(network->world->object_context, &character->state,
                                               object, record, sizeof(record));
    if (visible < 0 || memchr(record, '\0', sizeof(record)) == NULL) return 0;
    if (visible == 0) return 1;
    records[0] = record;
    if (!cg_world_protocol_objects(records, 1, packet, sizeof(packet), &length)) return 0;
    return broadcast_object_packet(network, object, packet, length);
}

int cg_login_network_battle_return_map(cg_login_network *network, cg_character_pool *pool, int number)
{
    cg_character_runtime *owner;
    const cg_map_file *map;
    char packet[1024];
    const char *name;
    size_t length;
    size_t slot;

    if (network == NULL || network->world == NULL || network->world->maps == NULL ||
        (network->count != 0 && network->connections == NULL)) return 0;
    owner = cg_character_pool_get(pool, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (!cg_login_network_character_refresh(network, pool, number)) return 0;
    for (slot = 0; slot < network->count; ++slot) {
        if (network->connections[slot].character_pool != pool || item_target_character(network, (int)slot) != owner)
            continue;
        if (!send_visible_at(network, (int)slot, 0, 0, NULL, 1)) return 0;
        map = cg_map_registry_find(network->world->maps, (unsigned)owner->state.integers[3], owner->state.integers[4]);
        if (map != NULL && memchr(map->name, '\0', sizeof(map->name)) == NULL) return 0;
        name = map == NULL ? "" : (const char *)map->name;
        return cg_world_protocol_map_name(name, packet, sizeof(packet), &length) &&
            cg_login_network_emit(network, (int)slot, packet, length);
    }
    return 1;
}

int cg_login_network_send_entry_state(cg_login_network *network, int slot, int32_t serial,
                                        const cg_login_entry_state_context *context)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    int *slots;
    size_t count = 0;
    size_t i;
    int pet;
    int result = 0;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || context == NULL || context->status == NULL ||
        context->skills == NULL || context->skill_display == NULL || context->titles == NULL ||
        context->inventory == NULL || context->encounters == NULL || context->pet_skills == NULL) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character || !character->status_valid ||
        connection->world_character != &character->state || character->skills == NULL ||
        character->inventory == NULL || !character->pets_loaded ||
        character->inventory_count > INT_MAX || character->inventory_count > SIZE_MAX / sizeof(*slots) ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    for (pet = 0; pet < 5; ++pet) {
        const cg_character_pet_slot *current = cg_character_pool_pet(connection->character_pool,
                                                                        character->number, 0, pet);

        if (current != NULL && !current->status_valid) return 0;
    }
    slots = malloc((character->inventory_count == 0 ? 1 : character->inventory_count) * sizeof(*slots));
    if (slots == NULL) return 0;
    for (i = 0; i < character->inventory_count; ++i) {
        if (cg_character_pool_inventory_item(connection->character_pool, character->number, 0, (int)i) != NULL) {
            slots[count++] = (int)i;
        }
    }
    if (!cg_login_network_send_status(network, slot, serial, -1, -1, context->status) ||
        !cg_login_network_send_job(network, slot, serial, context->skills->jobs) ||
        !cg_login_network_send_skill_summary(network, slot, serial, context->skills->skills,
                                            context->skills->jobs, context->skill_experience) ||
        !cg_login_network_send_titles(network, slot, serial, context->titles) ||
        !cg_login_network_send_skills(network, slot, serial, context->skills, context->skill_display) ||
        (count != 0 && !cg_login_network_send_inventory(network, slot, serial, slots, count, context->inventory)) ||
        !cg_login_network_send_area(network, slot, serial, context->encounters)) goto done;
    for (pet = 0; pet < 5; ++pet) {
        int item;

        if (cg_character_pool_pet(connection->character_pool, character->number, 0, pet) != NULL) {
            if (!cg_login_network_send_pet_status(network, slot, serial, pet, -1,
                    context->status->experience, context->status->use_custom_experience,
                    context->status->maximum_level) ||
                !cg_login_network_send_pet_details(network, slot, serial, pet, -1) ||
                !cg_login_network_send_pet_skills(network, slot, serial, pet, context->pet_skills)) goto done;
            for (item = 0; item < 5; ++item) {
                if (!cg_login_network_send_pet_inventory(network, slot, serial, pet, item,
                                                            context->inventory)) goto done;
            }
        }
        if (!cg_login_network_send_pet_points(network, slot, serial, pet, 0)) goto done;
    }
    if (!cg_login_network_send_entry_flags(network, slot, serial) ||
        !cg_world_map_service_send_entry_region(network->world, &character->state, slot,
                                                cg_login_network_emit, network)) goto done;
    {
        uint32_t count = (uint32_t)character->state.integers[67] + 1u;

        character->state.integers[67] = count <= INT32_MAX ? (int32_t)count :
                                            -1 - (int32_t)(UINT32_MAX - count);
    }
    if (!broadcast_entry_object(network, character) ||
        !cg_login_network_send_objects(network, slot, serial)) goto done;
    if (character->state.integers[42] > 0 && character->work_4148 == 0) {
        char packet[128];
        size_t length;

        if (!cg_world_protocol_kg(character->state.integers[42], packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, slot, packet, length)) goto done;
    }
    result = 1;

done:
    free(slots);
    return result;
}

int cg_login_network_send_objects(cg_login_network *network, int slot, int32_t serial)
{
    cg_login_connection *connection;
    cg_character_runtime *character;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character || character->map_object < 0 ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (character->work_4148 != 0) return 1;
    return cg_world_map_service_send_objects(network->world, &character->state,
                                                character->map_object, slot,
                                                cg_login_network_emit, network);
}

static void broadcast_display_pet_injury(cg_login_network *network, cg_character_pool *pool,
                                        const cg_character_runtime *character)
{
    const cg_world_map_service *world = network->world;
    const cg_map_object *object;
    const cg_character_pet_slot *pet;
    char packet[128];
    size_t length;
    size_t i;

    if (character->work_4148 != 0 || character->work_82c != 0 ||
        (character->other_flags & (1u << 6)) != 0 || character->display_pet < 0 ||
        character->display_pet >= 5 || !character->pets_loaded || world == NULL || world->objects == NULL) return;
    pet = cg_character_pool_pet(pool, character->number, 0, character->display_pet);
    if (pet == NULL) return;
    object = cg_map_objects_get(world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != character->number ||
        !cg_world_protocol_display_pet_injury(object->number, object->fields[3], object->fields[4],
            character->state.integers[7], pet->pet.fields[38] != 0,
            packet, sizeof(packet), &length)) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;
        const cg_character_runtime *recipient;
        const cg_map_object *target;
        int64_t dx;
        int64_t dy;

        if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1) continue;
        recipient = cg_character_pool_get(connection->character_pool, connection->character_number);
        if (recipient == NULL || recipient->state.integers[0] != 1 ||
            recipient->work_698 != 0 || recipient->work_4148 != 0 ||
            recipient->source != connection->loaded_character ||
            connection->world_character != &recipient->state) continue;
        target = cg_map_objects_get(world->objects, recipient->map_object);
        if (target == NULL || target->fields[0] != 1 || target->fields[1] != recipient->number ||
            target->fields[2] != object->fields[2] || target->fields[5] != object->fields[5]) continue;
        dx = (int64_t)target->fields[3] - object->fields[3];
        dy = (int64_t)target->fields[4] - object->fields[4];
        if (dx < -11 || dx > 11 || dy < -11 || dy > 11) continue;
        cg_login_network_emit(network, (int)i, packet, length);
    }
}

int cg_login_network_send_entry_tail(cg_login_network *network, int slot, int32_t serial,
                                        const cg_login_entry_tail_context *context)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    cg_protocol_stream staged = {0};
    char packet[128];
    char *text_packet;
    const char *lsz_text;
    const char *rankdown_message;
    const char *position_message = NULL;
    const char *guild_time_message = NULL;
    size_t length;
    size_t text_capacity;
    size_t effect_count;
    size_t staged_capacity;
    size_t i;
    uint32_t effect_mask = 0;
    struct tm local_time;
    time_t timestamp;
    int result = 0;

    if (network == NULL || network->connections == NULL || slot < 0 ||
        (size_t)slot >= network->count || serial < 0 || context == NULL) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL || character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    effect_count = context->effects == NULL ? 0 : context->effects->count;
    if (effect_count != 0 && context->effects->entries == NULL) return 0;
    timestamp = (time_t)context->current_time;
    if (effect_count != 0 || context->daily != NULL) {
        struct tm *converted = localtime(&timestamp);

        if (converted == NULL) return 0;
        local_time = *converted;
    }
    lsz_text = context->lsz_text == NULL ? connection->ip : context->lsz_text;
    text_capacity = strlen(lsz_text);
    if (character->login_position_result >= 1 && character->login_position_result <= 4 &&
        character->work_4148 == 0) {
        position_message = context->position_messages[character->login_position_result - 1];
        if (position_message == NULL) {
            position_message = cg_localized_message_get(context->messages,
                                                        1377 + character->login_position_result);
        }
        if (strlen(position_message) > text_capacity) text_capacity = strlen(position_message);
    }
    rankdown_message = context->rankdown_message == NULL ?
                        cg_localized_message_get(context->messages, 787) : context->rankdown_message;
    if (character->state.integers[253] != 0 && character->work_4148 == 0 &&
        strlen(rankdown_message) > text_capacity) text_capacity = strlen(rankdown_message);
    if (character->state.integers[248] != 0 && character->work_4148 == 0) {
        guild_time_message = cg_localized_message_get(context->messages,
                                    network->guild_monster_time_active == 1 ? 1499 : 1500);
        if (strlen(guild_time_message) > text_capacity) text_capacity = strlen(guild_time_message);
    }
    if (text_capacity > (SIZE_MAX - 144) / 6) return 0;
    text_capacity = text_capacity * 2 + 8;
    staged_capacity = text_capacity * 3 + 120;
    if (staged_capacity > SIZE_MAX - 32 ||
        effect_count > (SIZE_MAX - staged_capacity - 32) / 32) return 0;
    staged_capacity += effect_count * 32 + 32;
    text_packet = malloc(text_capacity);
    if (text_packet == NULL) return 0;
    if (!cg_protocol_stream_init(&staged, staged_capacity)) goto done;
    if (position_message != NULL &&
        (!cg_world_protocol_zd(position_message, text_packet, text_capacity, &length) ||
            !cg_protocol_stream_append(&staged, text_packet, length))) goto done;
    if (context->daily != NULL) {
        int days;
        int active;
        int seconds = local_time.tm_hour * 3600 + local_time.tm_min * 60 + local_time.tm_sec;

        if (!cg_character_login_daily(&character->state, context->current_time, seconds,
                                        context->daily, &days) ||
            !cg_character_login_fever(&character->state, context->current_time,
                context->daily->maximum_fever_hours, 0, &character->fever_deadline, &active)) goto done;
        if (character->work_4148 == 0 && character->work_698 == 0 &&
            (!cg_world_protocol_fever(character->state.integers[257], active,
                                        packet, sizeof(packet), &length) ||
                !cg_protocol_stream_append(&staged, packet, length))) goto done;
        if (character->login_position_result == 1 && (character->state.data_flags & (1u << 8)) != 0) {
            if (!active && character->state.integers[257] > 0) {
                if (!cg_character_login_fever(&character->state, context->current_time,
                        context->daily->maximum_fever_hours, 1, &character->fever_deadline, &active)) goto done;
                if (character->work_4148 == 0 && character->work_698 == 0 &&
                    (!cg_world_protocol_fever(character->state.integers[257], active,
                                                packet, sizeof(packet), &length) ||
                        !cg_protocol_stream_append(&staged, packet, length))) goto done;
            }
        } else character->state.data_flags &= ~(1u << 8);
    }
    if (!cg_world_protocol_ov(character->state.integers[247], packet, sizeof(packet), &length) ||
        !cg_protocol_stream_append(&staged, packet, length) ||
        !cg_world_protocol_ilz(context->ilz_value, packet, sizeof(packet), &length) ||
        !cg_protocol_stream_append(&staged, packet, length) ||
        !cg_world_protocol_lsz(lsz_text, text_packet, text_capacity, &length) ||
        !cg_protocol_stream_append(&staged, text_packet, length)) goto done;
    if (character->state.integers[253] != 0 && character->work_4148 == 0 &&
        (!cg_world_protocol_zd(rankdown_message, text_packet, text_capacity, &length) ||
            !cg_protocol_stream_append(&staged, text_packet, length))) goto done;
    if (!cg_world_protocol_tq(context->tq_values[0], context->tq_values[1], packet, sizeof(packet), &length) ||
        !cg_protocol_stream_append(&staged, packet, length)) goto done;
    if (character->work_4148 == 0 &&
        (!cg_world_protocol_map_effect(0, 0, packet, sizeof(packet), &length) ||
            !cg_protocol_stream_append(&staged, packet, length))) goto done;
    for (i = 0; i < effect_count; ++i) {
        const cg_effect_record *effect = context->effects->entries + i;
        int32_t mask;

        if (effect->group != character->state.integers[3] ||
            effect->floor != character->state.integers[4] ||
            !cg_effect_schedule_matches(effect, &local_time, timestamp)) continue;
        mask = effect->mask <= INT32_MAX ? (int32_t)effect->mask :
                    -1 - (int32_t)(UINT32_MAX - effect->mask);
        if (character->work_4148 == 0 &&
            (!cg_world_protocol_map_effect(mask, effect->enabled, packet, sizeof(packet), &length) ||
                !cg_protocol_stream_append(&staged, packet, length))) goto done;
        if (effect->enabled == 0) effect_mask &= ~effect->mask;
        else effect_mask |= effect->mask;
    }
    cg_character_login_update_fame(&character->state, context->current_time);
    result = cg_login_network_emit(network, slot, (const char *)staged.data, staged.used);
    if (result) {
        character->state.integers[253] = 0;
        character->map_effect_mask = effect_mask;
        broadcast_display_pet_injury(network, connection->character_pool, character);
        if (character->state.integers[248] == 0) network->guild_monster_time_active = 1;
        else if (guild_time_message != NULL &&
            (!cg_world_protocol_zd(guild_time_message, text_packet, text_capacity, &length) ||
                !cg_login_network_emit(network, slot, text_packet, length))) result = 0;
        character->login_time = context->current_time;
    }

done:
    cg_protocol_stream_free(&staged);
    free(text_packet);
    return result;
}

static void broadcast_remove_object(cg_login_network *network,
                                    const cg_character_runtime *character)
{
    const cg_world_map_service *world = network->world;
    const cg_map_object *object;
    char packet[32];
    size_t length;
    size_t i;

    if (world == NULL || world->objects == NULL) return;
    object = cg_map_objects_get(world->objects, character->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != character->number ||
        !cg_world_protocol_remove_object(object->number, packet, sizeof(packet), &length)) return;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;
        const cg_character_runtime *recipient;
        const cg_map_object *target;
        int64_t dx;
        int64_t dy;

        if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1) continue;
        recipient = cg_character_pool_get(connection->character_pool, connection->character_number);
        if (recipient == NULL || recipient->state.integers[0] != 1 ||
            recipient->work_698 != 0 || recipient->work_4148 != 0 ||
            recipient->source != connection->loaded_character ||
            connection->world_character != &recipient->state) continue;
        target = cg_map_objects_get(world->objects, recipient->map_object);
        if (target == NULL || target->number == object->number || target->fields[0] != 1 ||
            target->fields[1] != recipient->number || target->fields[2] != object->fields[2] ||
            target->fields[5] != object->fields[5]) continue;
        dx = (int64_t)target->fields[3] - object->fields[3];
        dy = (int64_t)target->fields[4] - object->fields[4];
        if (dx < -18 || dx > 28 || dy < -18 || dy > 28) continue;
        cg_login_network_emit(network, (int)i, packet, length);
    }
}

int cg_login_network_submit_checkpoint(cg_login_network *network, int slot, int32_t serial)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    cg_login_job job = {0};

    if (network == NULL || network->connections == NULL || network->queue == NULL ||
        slot < 0 || (size_t)slot >= network->count || serial < 0) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || character == NULL || character->state.integers[0] != 1 ||
        connection->loaded_character == NULL || character->source != connection->loaded_character ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if ((character->other_flags & 4u) != 0 || character->work_4148 != 0) return 1;
    if (!cg_character_pool_write(connection->character_pool, character->number,
                                    (uint32_t)network->current_time, &job.bundle)) return 0;
    job.kind = CG_LOGIN_JOB_CHECKPOINT;
    job.slot = slot;
    job.serial = serial;
    memcpy(job.cdkey, connection->session.cdkey, sizeof(job.cdkey));
    job.selection.registration = character->state.integers[49];
    if (!cg_login_queue_submit(network->queue, &job)) {
        cg_login_job_clear(&job);
        return 0;
    }
    character->other_flags |= 4u;
    return 1;
}

int cg_login_network_submit_save(cg_login_network *network, int slot, int32_t serial,
                                cg_character_bundle *prepared)
{
    cg_login_connection *connection;
    cg_character_runtime *character;
    const cg_character_snapshot *snapshot;
    cg_login_job job = {0};
    size_t key_length;
    int submitted;

    if (network == NULL || network->queue == NULL || slot < 0 || (size_t)slot >= network->count || serial < 0 ||
        prepared == NULL || prepared->character == NULL || prepared->skills == NULL ||
        prepared->addressbook == NULL || prepared->items == NULL || prepared->pets == NULL) return 0;
    connection = network->connections + slot;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        connection->session.phase != 1 || connection->loaded_character == NULL ||
        prepared == connection->loaded_character || character == NULL ||
        character->source != connection->loaded_character ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    snapshot = prepared->character;
    key_length = strlen(connection->session.cdkey);
    if (snapshot->count != 431 || snapshot->values == NULL || snapshot->lengths == NULL ||
        snapshot->values[265] == NULL || snapshot->values[49] == NULL ||
        snapshot->lengths[265] != key_length ||
        memcmp(snapshot->values[265], connection->session.cdkey, key_length) != 0 ||
        atoi((const char *)snapshot->values[49]) != character->state.integers[49]) return 0;
    if (character->work_82c != 0) {
        cg_login_network_leave_party(network, slot, serial, 1);
        if (character->work_82c != 0) return 0;
    }
    cg_character_pool_release_stall_position(connection->character_pool, character->number);
    job.kind = CG_LOGIN_JOB_SAVE;
    job.slot = slot;
    job.serial = serial;
    memcpy(job.cdkey, connection->session.cdkey, sizeof(job.cdkey));
    job.selection.registration = character->state.integers[49];
    job.bundle = prepared;
    if (connection->addressbook_registered != 0) addressbook_presence(network, slot, 0);
    if ((character->state.data_flags & 4u) != 0) publish_gold_rank(network, slot, character);
    cg_character_pool_close_profile(connection->character_pool, connection->character_number,
                                    profile_contact_closed, network);
    submitted = cg_login_queue_submit(network->queue, &job);
    connection->session.phase = 4;
    connection->addressbook_registered = 0;
    remove_channel_member(network, slot);
    broadcast_remove_object(network, character);
    cg_character_pool_unplace(connection->character_pool, connection->character_number);
    connection->world_character = NULL;
    return submitted;
}

int cg_login_network_submit_create(cg_login_network *network, int slot, int32_t serial,
                                    cg_character_bundle *prepared)
{
    cg_login_connection *connection;
    const cg_character_snapshot *snapshot;
    cg_login_job job = {0};
    size_t key_length;

    if (network == NULL || network->queue == NULL || slot < 0 || (size_t)slot >= network->count || serial < 0 ||
        prepared == NULL || prepared->character == NULL || prepared->skills == NULL ||
        prepared->addressbook == NULL || prepared->items == NULL || prepared->pets == NULL) return 0;
    connection = network->connections + slot;
    if (connection->socket_fd < 0 || !connection->session.active || connection->session.closing ||
        connection->session.serial != serial || connection->session.connection_type != 2 ||
        !connection->session.authorized || connection->session.phase != 0 ||
        connection->loaded_character != NULL || connection->character_pool != NULL) return 0;
    snapshot = prepared->character;
    key_length = strlen(connection->session.cdkey);
    if (snapshot->count != 431 || snapshot->values == NULL || snapshot->lengths == NULL ||
        snapshot->values[48] == NULL || snapshot->values[49] == NULL ||
        snapshot->values[263] == NULL || snapshot->values[265] == NULL ||
        snapshot->lengths[265] != key_length ||
        memcmp(snapshot->values[265], connection->session.cdkey, key_length) != 0) return 0;
    job.kind = CG_LOGIN_JOB_CREATE;
    job.slot = slot;
    job.serial = serial;
    memcpy(job.cdkey, connection->session.cdkey, sizeof(job.cdkey));
    job.bundle = prepared;
    connection->session.phase = 3;
    return cg_login_queue_submit(network->queue, &job);
}

typedef struct {
    cg_login_network *network;
    cg_login_connection *connection;
    cg_character_runtime *character;
    const cg_login_inventory_action_context *actions;
    cg_login_inventory_context inventory;
    int32_t image;
    int32_t head_effects[3];
    int slot;
    int success;
} inventory_notifications;

static void inventory_updated(void *context, int slot)
{
    inventory_notifications *notifications = context;

    if (notifications->character->work_4148 != 0) return;
    if (!cg_login_network_send_inventory(notifications->network, notifications->slot,
            notifications->connection->session.serial, &slot, 1, &notifications->inventory)) {
        notifications->success = 0;
    }
}

static int inventory_appearance_updated(void *context)
{
    inventory_notifications *notifications = context;
    cg_character_runtime *character = notifications->character;
    const cg_login_selection_context *selection = notifications->actions->selection;

    if (!cg_character_pool_prepare_head_covers(notifications->connection->character_pool, character->number,
                selection->head_covers, selection->head_gear, selection->head_mode)) return 0;
    if (notifications->image == character->state.integers[1] &&
        memcmp(notifications->head_effects, character->head_effects, sizeof(character->head_effects)) == 0) return 1;
    return notifications->network->world == NULL || broadcast_entry_object(notifications->network, character);
}

static void inventory_riding_level_changed(void *context, int level)
{
    inventory_notifications *notifications = context;
    cg_character_runtime *character = notifications->character;
    const cg_login_entry_state_context *state = notifications->actions->state;
    cg_character_skill_view_context view = *state->skills;
    cg_character_skill_display_context display = *state->skill_display;
    char packet[8216];
    size_t i;

    if (character->work_4148 != 0) return;
    view.level_limit = character->level_limit;
    view.equipment_limit = level;
    display.active = character->active_suits;
    display.count = character->active_suit_count;
    display.client_kind = notifications->connection->session.client_kind;
    for (i = 0; i < character->skill_count; ++i) {
        cg_world_skill_level *levels;
        size_t count;
        size_t length;
        int result;

        if (character->skills[i].id != 1009) continue;
        if (!cg_character_skill_levels(&character->state, character->skills + i,
                                        &view, &display, &levels, &count)) {
            notifications->success = 0;
            continue;
        }
        result = cg_world_protocol_skill((int32_t)i, levels, count, packet, sizeof(packet), &length);
        free(levels);
        if (!result || !cg_login_network_emit(notifications->network, notifications->slot,
                                                packet, length)) notifications->success = 0;
    }
}

static int inventory_dismount(void *context)
{
    inventory_notifications *notifications = context;
    cg_login_network *network = notifications->network;

    if (riding_dismount_ready(network)) {
        return cg_login_network_dismount(network, notifications->character);
    }
    return cg_character_pool_dismount(notifications->connection->character_pool,
                notifications->character->number, network->pet_actions->dismount);
}

static void inventory_rejected(void *context, int message)
{
    inventory_notifications *notifications = context;
    const cg_localized_messages *messages = notifications->inventory.effects == NULL ? NULL :
                                            notifications->inventory.effects->messages;
    char packet[1024];
    size_t length;

    if (notifications->character->work_4148 != 0) return;
    if (!cg_world_protocol_zd(cg_localized_message_get(messages, message), packet, sizeof(packet), &length) ||
        !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) {
        notifications->success = 0;
    }
}

static void inventory_moved(void *context, int source, int destination)
{
    inventory_notifications *notifications = context;
    cg_character_runtime *character = notifications->character;
    char packet[128];
    size_t length;

    if (character->work_4148 != 0) return;
    if (notifications->actions->extra_pages > 0 && source > 7 && destination > 7 &&
        (source - 8) / 20 != (destination - 8) / 20) {
        if ((source - 8) / 20 == character->inventory_page) {
            inventory_updated(context, source);
            return;
        }
        if ((destination - 8) / 20 == character->inventory_page) {
            inventory_updated(context, destination);
            return;
        }
    }
    if (source > 7) source = (source - 8) % 20 + 8;
    if (destination > 7) destination = (destination - 8) % 20 + 8;
    if (!cg_world_protocol_inventory_move(source, destination, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) {
        notifications->success = 0;
    }
}

static void inventory_equipment_prepared(void *context)
{
    inventory_notifications *notifications = context;
    cg_character_runtime *character = notifications->character;
    const cg_login_entry_state_context *state = notifications->actions->state;
    const cg_character_login_calculation_context *calculation = notifications->actions->selection->calculation;
    int enabled[8] = {0};
    size_t i;

    for (i = 0; i < character->inventory_count && i < 8; ++i) {
        const cg_character_inventory_entry *item = cg_character_pool_inventory_item(
            notifications->connection->character_pool, character->number, 0, (int)i);

        if (item != NULL) enabled[i] = item->runtime_enabled;
    }
    if (!cg_character_pool_rebuild_suits(notifications->connection->character_pool, character->number,
                                        enabled, calculation->suits)) notifications->success = 0;
    if (character->work_4148 == 0 &&
        !cg_login_network_send_skills(notifications->network, notifications->slot,
            notifications->connection->session.serial, state->skills, state->skill_display)) {
        notifications->success = 0;
    }
}

static void inventory_equipment_changed(void *context)
{
    inventory_notifications *notifications = context;
    cg_character_runtime *character = notifications->character;
    const cg_login_entry_state_context *state = notifications->actions->state;
    const cg_localized_messages *messages = notifications->inventory.effects == NULL ? NULL :
                                            notifications->inventory.effects->messages;
    cg_character_title_context title_context;
    int changes[2];
    size_t i;

    if (notifications->actions->title_rules == NULL) return;
    title_context.state = &character->state;
    title_context.status = &character->status;
    title_context.details = &character->details;
    title_context.inventory = character->inventory;
    title_context.inventory_count = character->inventory_count;
    title_context.item = title_inventory_item;
    title_context.item_context = notifications->connection;
    if (!cg_character_titles_update(character->titles, state->titles, notifications->actions->title_rules,
                                    1, &title_context, changes + 1, changes)) {
        notifications->success = 0;
        return;
    }
    if (character->work_4148 != 0) return;
    for (i = 0; i < 2; ++i) {
        char text[64];
        char packet[136];
        size_t length;
        int written;

        if (changes[i] <= 0) continue;
        written = snprintf(text, sizeof(text), cg_localized_message_get(messages, 1341 + (int)i),
                            changes[i], cg_localized_message_get(messages, changes[i] > 9 ? 1348 : 1347));
        if (written < 0 || (size_t)written >= sizeof(text) ||
            !cg_world_protocol_zd(text, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) {
            notifications->success = 0;
        }
    }
    if ((changes[0] > 0 || changes[1] > 0) &&
        !cg_login_network_send_titles(notifications->network, notifications->slot,
                                        notifications->connection->session.serial, state->titles)) {
        notifications->success = 0;
    }
}

static int item_titles_updated(cg_login_network *network, cg_character_runtime *owner, int slot,
                                const cg_login_inventory_context *inventory)
{
    inventory_notifications titles = {0};

    if (network->inventory_actions == NULL || network->inventory_actions->state == NULL) return 1;
    titles.network = network;
    titles.connection = network->connections + slot;
    titles.character = owner;
    titles.actions = network->inventory_actions;
    titles.inventory = *inventory;
    titles.slot = slot;
    titles.success = 1;
    inventory_equipment_changed(&titles);
    return titles.success;
}

static int inventory_physical_slot(int slot, int page)
{
    uint32_t value = (uint32_t)slot + (uint32_t)page * 20u;

    return value <= INT32_MAX ? (int)value : -1 - (int)(UINT32_MAX - value);
}

static int send_sound(cg_login_network *network, int slot, int32_t sound)
{
    char packet[32];
    size_t length;

    return cg_world_protocol_sound(sound, packet, sizeof(packet), &length) &&
            cg_login_network_emit(network, slot, packet, length);
}

void cg_login_network_item_use_rejected(void *context, cg_character_runtime *owner,
                                        const cg_character_item_target *target, cg_character_item_use_rejection reason)
{
    static const int messages[5] = {1047, 1355, 1356, 1357, 1358};
    cg_login_item_use_binding *binding = context;
    char message[256];
    char packet[1024];
    size_t length;
    size_t i;
    int written;

    if (binding == NULL) return;
    if (binding->network == NULL || binding->network->connections == NULL || owner == NULL ||
        target == NULL || (unsigned)reason >= 5) {
        binding->success = 0;
        return;
    }
    if (owner->work_4148 != 0) return;
    if (reason == CG_ITEM_USE_FOOD_ACTIVE && target->character != owner) {
        const char *name = target->character != NULL ? target->character->state.name :
                            target->pet != NULL ? target->pet->pet.strings[0] : NULL;

        if (name == NULL || memchr(name, '\0', 32) == NULL) {
            binding->success = 0;
            return;
        }
        written = snprintf(message, sizeof(message), cg_localized_message_get(binding->messages, 1048), name);
    } else {
        written = snprintf(message, sizeof(message), "%s", cg_localized_message_get(binding->messages, messages[reason]));
    }
    if (written < 0 || !cg_world_protocol_zd(message, packet, sizeof(packet), &length)) {
        binding->success = 0;
        return;
    }
    for (i = 0; i < binding->network->count; ++i) {
        cg_login_connection *connection = binding->network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == owner &&
            owner->source == connection->loaded_character && connection->world_character == &owner->state) {
            if (!cg_login_network_emit(binding->network, (int)i, packet, length)) binding->success = 0;
            return;
        }
    }
}

static const char *item_use_target_name(const cg_character_item_target *target)
{
    if (target->character != NULL) {
        const cg_character_login_state *state = &target->character->state;

        if (memchr(state->name, '\0', sizeof(state->name)) == NULL ||
            memchr(state->own_title, '\0', sizeof(state->own_title)) == NULL) return NULL;
        return state->integers[0] == 3 && state->own_title[0] != '\0' ? state->own_title : state->name;
    }
    if (target->pet == NULL || memchr(target->pet->pet.strings[0], '\0', 32) == NULL ||
        memchr(target->pet->pet.strings[1], '\0', 32) == NULL) return NULL;
    return target->pet->pet.strings[1][0] != '\0' ? target->pet->pet.strings[1] : target->pet->pet.strings[0];
}

static void item_use_message(cg_login_item_use_binding *binding, const cg_character_runtime *recipient,
                                int id, const char *name, const char *target_name, int value)
{
    char message[256];
    char packet[1024];
    size_t length;
    size_t i;
    int written;

    if (recipient->work_4148 != 0) return;
    written = target_name == NULL ?
                snprintf(message, sizeof(message), cg_localized_message_get(binding->messages, id), name, value) :
                snprintf(message, sizeof(message), cg_localized_message_get(binding->messages, id), name, target_name, value);
    if (written < 0 || !cg_world_protocol_zd(message, packet, sizeof(packet), &length)) {
        binding->success = 0;
        return;
    }
    for (i = 0; i < binding->network->count; ++i) {
        cg_login_connection *connection = binding->network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == recipient &&
            recipient->source == connection->loaded_character && connection->world_character == &recipient->state) {
            if (!cg_login_network_emit(binding->network, (int)i, packet, length)) binding->success = 0;
            return;
        }
    }
}

void cg_login_network_item_use_messages(void *context, cg_character_runtime *owner,
                                        const cg_character_item_target *target,
                                        const cg_character_item_field_values *effects, const int32_t actual[7])
{
    static const int positive[7] = {1027, 1028, 1029, 1030, 1070, -1, 1071};
    static const int negative[7] = {1032, 1033, 1034, 1035, 1072, -1, 1073};
    static const int received_positive[7] = {1037, 1038, 1039, 1040, 1074, -1, 1075};
    static const int received_negative[7] = {1042, 1043, 1044, 1045, 1076, -1, 1077};
    cg_login_item_use_binding *binding = context;
    cg_character_runtime *recipient = NULL;
    const char *name;
    size_t i;

    if (binding == NULL) return;
    if (binding->network == NULL || binding->network->connections == NULL || owner == NULL || target == NULL ||
        effects == NULL || actual == NULL || memchr(owner->state.name, '\0', 32) == NULL ||
        (name = item_use_target_name(target)) == NULL) {
        binding->success = 0;
        return;
    }
    if ((effects->mask & (1u << 3)) == 0 && target->character != owner) {
        if (target->character != NULL && target->character->state.integers[0] == 1) {
            recipient = target->character;
        } else if (target->character != NULL && target->character->state.integers[0] == 3) {
            const cg_character_item_target_context *targets = binding->network->item_use != NULL ?
                                                                binding->network->item_use->targets : NULL;

            if (targets == NULL) targets = binding->network->target_actions;
            if (targets == NULL || targets->pet_owner == NULL) binding->success = 0;
            else recipient = targets->pet_owner(targets->context, target->character);
        } else if (target->pet != NULL) {
            for (i = 0; i < binding->network->count && recipient == NULL; ++i) {
                cg_login_connection *connection = binding->network->connections + i;
                if (cg_character_pool_pet_by_number(connection->character_pool, target->pet->number) == target->pet) {
                    recipient = cg_character_pool_pet_owner(connection->character_pool, target->pet->number);
                }
            }
        }
        if (recipient == owner) recipient = NULL;
    }
    for (i = 0; i < 7; ++i) {
        uint32_t bits;
        int value;

        if ((effects->mask & (1u << i)) == 0 || positive[i] < 0) continue;
        bits = effects->values[i] < 0 ? 0u - (uint32_t)actual[i] : (uint32_t)actual[i];
        value = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
        item_use_message(binding, owner, effects->values[i] < 0 ? negative[i] : positive[i], name, NULL, value);
        if (recipient != NULL) item_use_message(binding, recipient,
            effects->values[i] < 0 ? received_negative[i] : received_positive[i], owner->state.name, name, value);
    }
}

static void item_use_player_status(cg_login_item_use_binding *binding, cg_character_runtime *character)
{
    size_t i;

    if (character == NULL || character->state.integers[0] != 1) return;
    for (i = 0; i < binding->network->count; ++i) {
        cg_login_connection *connection = binding->network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == character &&
            character->source == connection->loaded_character && connection->world_character == &character->state) {
            if (!cg_login_network_send_item_use_status(binding->network, (int)i, binding->growth->status)) binding->success = 0;
            return;
        }
    }
}

void cg_login_network_item_use_applied(void *context, cg_character_runtime *owner,
                                        const cg_character_item_target *target,
                                        const cg_character_item_field_values *effects, const int32_t actual[7])
{
    cg_login_item_use_binding *binding = context;
    cg_character_runtime *pet_owner = NULL;
    cg_character_pool *pet_pool = NULL;
    int kind;
    size_t i;

    if (binding == NULL) return;
    if (binding->network == NULL || binding->network->connections == NULL || binding->growth == NULL ||
        binding->growth->status == NULL || binding->recalculate == NULL ||
        owner == NULL || target == NULL || (target->character == NULL && target->pet == NULL) ||
        effects == NULL || actual == NULL) {
        binding->success = 0;
        return;
    }
    binding->recalculate(binding->context, target);
    kind = target->character != NULL ? target->character->state.integers[0] : target->pet->pet.fields[0];
    if (kind == 1 && target->character != owner) {
        item_use_player_status(binding, target->character);
        cg_login_network_character_injury(binding->network, target->character);
        if (target->character->work_82c != 0) {
            if (binding->party_updated != NULL) binding->party_updated(binding->context, target->character);
            else cg_login_network_character_party(binding->network, target->character);
        }
    }
    item_use_player_status(binding, target->character);
    cg_login_network_character_injury(binding->network, owner);
    if (owner->work_82c != 0) {
        if (binding->party_updated != NULL) binding->party_updated(binding->context, owner);
        else cg_login_network_character_party(binding->network, owner);
    }
    if (kind == 3) {
        if (target->character != NULL) {
            const cg_character_item_target_context *targets = binding->network->item_use != NULL ?
                                                                binding->network->item_use->targets : NULL;

            if (targets == NULL) targets = binding->network->target_actions;
            if (targets == NULL || targets->pet_owner == NULL) binding->success = 0;
            else pet_owner = targets->pet_owner(targets->context, target->character);
            for (i = 0; pet_owner != NULL && i < binding->network->count; ++i) {
                cg_login_connection *connection = binding->network->connections + i;

                if (cg_character_pool_get(connection->character_pool, connection->character_number) == pet_owner) {
                    pet_pool = connection->character_pool;
                    break;
                }
            }
        } else {
            for (i = 0; i < binding->network->count && pet_owner == NULL; ++i) {
                cg_login_connection *connection = binding->network->connections + i;
                if (cg_character_pool_pet_by_number(connection->character_pool, target->pet->number) == target->pet) {
                    pet_owner = cg_character_pool_pet_owner(connection->character_pool, target->pet->number);
                    pet_pool = connection->character_pool;
                }
            }
        }
        if (pet_owner != NULL && pet_owner->pets_loaded && pet_pool != NULL) {
            for (i = 0; i < 5; ++i) {
                const cg_character_pet_slot *pet = cg_character_pool_pet(pet_pool, pet_owner->number, 0, (int)i);
                size_t connection_index;

                if (pet == NULL || (target->pet != NULL ? pet != target->pet : pet->number != target->character->number)) continue;
                if (pet_owner->work_4148 == 0) {
                    for (connection_index = 0; connection_index < binding->network->count; ++connection_index) {
                        cg_login_connection *connection = binding->network->connections + connection_index;
                        const cg_login_character_status_context *status = binding->growth->status;

                        if (connection->socket_fd < 0 ||
                            cg_character_pool_get(connection->character_pool, connection->character_number) != pet_owner) continue;
                        if (!cg_login_network_send_pet_status(binding->network, (int)connection_index,
                            connection->session.serial, (int)i, 0x2008028, status->experience,
                            status->use_custom_experience, status->maximum_level)) binding->success = 0;
                        break;
                    }
                }
                if ((int)i == pet_owner->work_7d8) cg_login_network_character_injury(binding->network, pet_owner);
                if ((int)i == pet_owner->display_pet) cg_login_network_display_pet_injury(binding->network, pet_owner, (int)i);
            }
        }
    }
    cg_login_network_item_use_messages(binding, owner, target, effects, actual);
}

static int item_use_loyalty_allowed(void *context, const cg_character_runtime *owner, const cg_character_runtime *pet)
{
    cg_login_item_use_binding *binding = context;

    return binding->loyalty_allowed(binding->context, owner, pet);
}

static void item_use_used(void *context, const cg_character_runtime *owner, const cg_character_item *item)
{
    cg_login_item_use_binding *binding = context;

    binding->audit(binding->context, owner, item, "FieldUse");
}

static void item_use_inventory_updated(void *context, cg_character_runtime *owner, int slot, int32_t current_time)
{
    cg_login_item_use_binding *binding = context;
    cg_login_inventory_context inventory = *binding->inventory;
    size_t i;

    if (owner->work_4148 != 0) return;
    inventory.current_time = (uint32_t)current_time;
    for (i = 0; i < binding->network->count; ++i) {
        cg_login_connection *connection = binding->network->connections + i;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == owner &&
            owner->source == connection->loaded_character && connection->world_character == &owner->state) {
            if (!cg_login_network_send_inventory(binding->network, (int)i,
                    connection->session.serial, &slot, 1, &inventory)) binding->success = 0;
            return;
        }
    }
}

static void item_use_released(void *context, cg_character_item *item)
{
    cg_login_item_use_binding *binding = context;

    binding->released(binding->context, item);
}

int cg_login_network_bind_item_use(cg_login_item_use_binding *binding, cg_character_item_use_context *out,
                                    cg_character_item_consumption_context *consumption)
{
    if (binding == NULL || out == NULL || consumption == NULL || binding->network == NULL ||
        binding->network->connections == NULL || binding->growth == NULL || binding->growth->status == NULL ||
        binding->inventory == NULL || binding->inventory->maximum_items < 1 ||
        (binding->inventory->display == NULL && (binding->inventory->effects == NULL || binding->inventory->jobs == NULL)) ||
        binding->random == NULL || binding->recalculate == NULL ||
        binding->audit == NULL) return 0;
    consumption->used = item_use_used;
    consumption->updated = item_use_inventory_updated;
    consumption->released = binding->released == NULL ? NULL : item_use_released;
    consumption->context = binding;
    out->targets = binding->network->target_actions;
    out->consumption = consumption;
    out->random = binding->random;
    out->random_context = binding->random_context;
    out->loyalty_allowed = binding->loyalty_allowed == NULL ? NULL : item_use_loyalty_allowed;
    out->rejected = cg_login_network_item_use_rejected;
    out->applied = cg_login_network_item_use_applied;
    out->context = binding;
    binding->success = 1;
    binding->network->item_use = out;
    return 1;
}

typedef struct {
    cg_login_network *network;
    const cg_character_walk_effect_context *base;
    cg_character_walk_area_context area;
} walk_riding_binding;

static void walk_battle_encounter(void *context, cg_character_runtime *owner)
{
    const cg_login_network *network = context;
    cg_battle_encounter_create_context creation = *network->battle_encounter;
    const cg_battle_encounter_request request = {0};
    int number;

    creation.current_time = (int32_t)network->current_time;
    creation.current_microseconds = network->current_microseconds;
    cg_battle_encounter_create(owner->number, &request, &creation, &number);
}

static void walk_riding_area_expired(void *context, cg_character_runtime *owner)
{
    walk_riding_binding *binding = context;

    binding->base->area_override_expired(binding->base->context, owner);
}

static void walk_riding_recalculate(void *context, cg_character_runtime *owner)
{
    walk_riding_binding *binding = context;

    binding->base->recalculate(binding->base->context, owner);
}

static void walk_riding_appearance(void *context, cg_character_runtime *owner)
{
    walk_riding_binding *binding = context;

    binding->base->appearance_updated(binding->base->context, owner);
}

static int walk_riding_extra_cost(void *context, cg_character_runtime *owner)
{
    walk_riding_binding *binding = context;

    return binding->base->riding_extra_cost != NULL ?
        binding->base->riding_extra_cost(binding->base->context, owner) :
        cg_login_network_riding_extra_cost(binding->network, owner);
}

static void walk_riding_dismount(void *context, cg_character_runtime *owner)
{
    walk_riding_binding *binding = context;

    if (binding->base->dismount != NULL) binding->base->dismount(binding->base->context, owner);
    else cg_login_network_character_dismount(binding->network, owner);
}

static void bind_walk_riding(cg_login_network *network, cg_character_walk_queue_context *queue,
                                cg_character_walk_step_context *step, cg_character_walk_effect_context *effects,
                                walk_riding_binding *binding)
{
    if (queue->linked_warp == NULL && network->world != NULL && network->world->maps != NULL &&
        network->world->objects != NULL && network->inventory_actions != NULL &&
        network->inventory_actions->state != NULL && network->inventory_actions->state->encounters != NULL &&
        (network->map_effects == NULL || network->map_effects->count == 0 || network->map_effects->entries != NULL)) {
        queue->linked_warp = walk_linked_warp;
        queue->linked_warp_context = network;
    }
    if (queue->player_step == NULL) return;
    *step = *queue->player_step;
    if (network->battle_encounter != NULL && step->area != NULL && step->area->encounter == NULL) {
        binding->area = *step->area;
        binding->area.encounter = walk_battle_encounter;
        binding->area.encounter_context = network;
        step->area = &binding->area;
        queue->player_step = step;
    }
    if (network->riding == NULL || step->effects == NULL) return;
    binding->network = network;
    binding->base = step->effects;
    *effects = *binding->base;
    effects->context = binding;
    effects->area_override_expired = binding->base->area_override_expired == NULL ? NULL : walk_riding_area_expired;
    effects->recalculate = binding->base->recalculate == NULL ? NULL : walk_riding_recalculate;
    effects->appearance_updated = binding->base->appearance_updated == NULL ? NULL : walk_riding_appearance;
    effects->riding_extra_cost = walk_riding_extra_cost;
    effects->dismount = walk_riding_dismount;
    step->effects = effects;
    queue->player_step = step;
}

static int receive_bank_page(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    const cg_login_bank_window_binding *binding = network->bank_windows;
    char **parts;
    size_t size;
    size_t count;
    int32_t page;
    int64_t pages;

    if (strncmp(packet, "rh", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL || binding == NULL || binding->window == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    page = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    pages = ((int64_t)owner->state.integers[244] + 19) / 20;
    if (pages < 1) return 1;
    if (page > pages) page = (int32_t)pages;
    if (page < 1) page = 1;
    owner->bank_page = page - 1;
    return cg_login_network_send_bank_page(network, slot, owner->map_object, binding->window);
}

static int send_character_profile(cg_login_network *network, int slot, const cg_character_runtime *owner,
                                    int id, const cg_character_item_effects_context *effects, int name_only)
{
    const cg_enemy_base *base = NULL;
    const char *description;
    char *packet;
    int32_t fields[15];
    unsigned bit = (unsigned)id - 1u;
    int success = 1;
    size_t capacity;
    size_t length;
    size_t i;

    if (bit >= 959u || ((uint32_t)owner->state.integers[211 + (bit >> 5)] >> (bit & 31u) & 1u) == 0) return 1;
    if (effects != NULL && effects->enemies != NULL && effects->enemies->entries != NULL) {
        for (i = 0; i < effects->enemies->count; ++i) {
            if (effects->enemies->entries[i].fields[32] == id) {
                base = effects->enemies->entries + i;
                break;
            }
        }
    }
    if (base != NULL) {
        if (name_only) {
            char number[8];
            char name[65];
            char response[96];
            int written;

            if (memchr(base->name, '\0', sizeof(base->name)) == NULL ||
                !cg_protocol_integer_encode(id, number, sizeof(number)) ||
                !cg_protocol_string_encode(base->name, name, sizeof(name))) return 0;
            written = snprintf(response, sizeof(response), "Dn %s %s \n", number, name);
            if (written < 0 || (size_t)written >= sizeof(response)) return 0;
            return cg_login_network_emit(network, slot, response, (size_t)written);
        }
        fields[0] = id;
        fields[1] = base->fields[29];
        fields[2] = base->fields[34];
        fields[3] = base->fields[24];
        fields[4] = base->fields[3];
        for (i = 0; i < 5; ++i) {
            int32_t value = base->fields[4 + i];

            fields[5 + i] = value > 50 ? 9 : walk_signed_value((uint32_t)value - 1u) / 5;
        }
        for (i = 0; i < 4; ++i) fields[10 + i] = (int32_t)((double)base->fields[14 + i] * 0.1);
        fields[14] = base->fields[28];
        description = cg_message_file_get(effects->descriptions, base->fields[33]);
        length = strlen(description);
        if (memchr(base->name, '\0', sizeof(base->name)) == NULL || length > (SIZE_MAX - 256) / 2) return 0;
        capacity = length * 2 + 256;
        packet = malloc(capacity);
        if (packet == NULL) return 0;
        if (!cg_world_protocol_profile(fields, description, base->name, packet, capacity, &length) ||
            !cg_login_network_emit(network, slot, packet, length)) success = 0;
        free(packet);
    }
    return success;
}

static int profile_card_confirm(cg_login_network *network, int slot, cg_character_runtime *owner, int32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_character_item_effects_context *effects;
    cg_login_inventory_context inventory;
    cg_character_inventory_entry detached;
    unsigned bit = (unsigned)owner->work_8bc - 1u;
    int id = owner->work_8bc;
    int item_slot;
    int success = 1;
    size_t length;

    if (bit >= 959u) return 1;
    if (actions == NULL || actions->state == NULL || actions->state->inventory == NULL ||
        cg_character_pool_items(connection->character_pool) == NULL) return 0;
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)current_time;
    if (inventory.maximum_items < 0 || (size_t)inventory.maximum_items > owner->inventory_count) return 0;
    for (item_slot = 0; item_slot < inventory.maximum_items; ++item_slot) {
        if (cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, item_slot) == owner->work_8c0 &&
            cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, item_slot) != NULL) break;
    }
    if (item_slot == inventory.maximum_items) return 1;
    if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, item_slot, &detached) != 1 ||
        !cg_character_pool_release_item(connection->character_pool, detached.number)) return 0;
    if (owner->work_4148 == 0 &&
        !cg_login_network_send_inventory(network, slot, connection->session.serial, &item_slot, 1, &inventory)) success = 0;
    owner->state.integers[211 + (bit >> 5)] = walk_signed_value(
                (uint32_t)owner->state.integers[211 + (bit >> 5)] | (UINT32_C(1) << (bit & 31u)));
    effects = inventory.effects;
    if (!send_character_profile(network, slot, owner, id, effects, 0)) success = 0;
    {
        char notification[32];

        if (!cg_world_protocol_profile_registered(id, notification, sizeof(notification), &length) ||
            !cg_login_network_emit(network, slot, notification, length)) success = 0;
    }
    return success;
}

static int receive_profile_query(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_character_item_effects_context *effects;
    char **parts;
    size_t size;
    size_t count;
    int32_t requests;
    int32_t i;
    int result = 1;
    int name_only = strncmp(packet, "LaR", 3) == 0;

    if ((!name_only && strncmp(packet, "kza", 3) != 0) ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (actions == NULL || actions->state == NULL || actions->state->inventory == NULL ||
        actions->state->inventory->effects == NULL) return 0;
    effects = actions->state->inventory->effects;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    if (name_only || network->profile_request_mode != 2) {
        int id = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);

        result = send_character_profile(network, slot, owner, id, effects, name_only);
    } else {
        requests = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
        if (requests > 32) requests = 32;
        for (i = 0; i < requests && (size_t)i + 2 < count; ++i) {
            int id = cg_protocol_integer_decode(parts[i + 2]);

            if (!send_character_profile(network, slot, owner, id, effects, 0)) result = 0;
        }
    }
    free(parts);
    return result;
}

static int receive_profile_window(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *owner;
    int32_t fields[5];
    char **parts;
    char *copy;
    size_t count;
    size_t size;
    size_t i;

    if (strncmp(packet, "xD", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    copy = malloc(size + 1);
    if (parts == NULL || copy == NULL) {
        free(copy);
        free(parts);
        return 0;
    }
    memcpy(copy, packet, size + 1);
    if (!cg_protocol_fields_split(copy, parts, size + 2, &count)) {
        free(copy);
        free(parts);
        return 0;
    }
    for (i = 0; i < 5; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    free(copy);
    free(parts);
    if (fields[2] != 20) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    if (network->pet_actions != NULL && network->pet_actions->verify_position != NULL) {
        network->pet_actions->verify_position(network->pet_actions->position_context, owner, fields[0], fields[1]);
    } else if (network->walk_actions != NULL && network->walk_actions->queue != NULL) {
        cg_character_walk_queue_context queue = *network->walk_actions->queue;
        cg_character_walk_step_context step;
        cg_character_walk_effect_context effects;
        walk_riding_binding riding;

        bind_walk_riding(network, &queue, &step, &effects, &riding);
        queue.current_time[0] = current_time[0];
        queue.current_time[1] = current_time[1];
        if (queue.verify_position != NULL) queue.verify_position(queue.context, owner, fields[0], fields[1]);
        else if (!cg_character_pool_verify_walk(connection->character_pool, owner->number,
                    fields[0], fields[1], &queue)) return 0;
    } else return 0;
    if (owner->work_698 != 0 || (owner->other_flags & 0x40u) != 0 || fields[4] != 1) return 1;
    if (fields[3] >= 0) {
        if (network->world == NULL || network->world->objects == NULL) return 0;
        if (cg_map_objects_get(network->world->objects, fields[3]) != NULL) return 1;
    }
    return profile_card_confirm(network, slot, owner, current_time[0]);
}

static int receive_bank_window(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    const cg_login_bank_window_binding *binding = network->bank_windows;
    cg_character_runtime *owner;
    cg_character_runtime *talker;
    const cg_map_object *object;
    char **parts;
    char *text = NULL;
    int32_t fields[5];
    size_t size;
    size_t count;
    size_t i;
    int result;

    if (strncmp(packet, "xD", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    if (binding == NULL || binding->window == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    for (i = 0; i < 5; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    result = 0;
    if (network->pet_actions != NULL && network->pet_actions->verify_position != NULL) {
        network->pet_actions->verify_position(network->pet_actions->position_context, owner, fields[0], fields[1]);
    } else if (network->walk_actions != NULL && network->walk_actions->queue != NULL) {
        cg_character_walk_queue_context queue = *network->walk_actions->queue;
        cg_character_walk_step_context step;
        cg_character_walk_effect_context effects;
        walk_riding_binding riding;

        bind_walk_riding(network, &queue, &step, &effects, &riding);
        queue.current_time[0] = current_time[0];
        queue.current_time[1] = current_time[1];
        if (queue.verify_position != NULL) queue.verify_position(queue.context, owner, fields[0], fields[1]);
        else if (!cg_character_pool_verify_walk(connection->character_pool, owner->number,
                    fields[0], fields[1], &queue)) goto done;
    } else goto done;
    result = 1;
    if (owner->work_698 != 0 || (owner->other_flags & 0x40u) != 0 || fields[2] != 339) goto done;
    text = malloc(size + 1);
    if (text == NULL || !cg_protocol_string_decode(count > 6 ? parts[6] : "", text, size + 1)) {
        result = 0;
        goto done;
    }
    if (network->world == NULL || network->world->objects == NULL) {
        result = 0;
        goto done;
    }
    object = cg_map_objects_get(network->world->objects, fields[3]);
    if (object == NULL || object->fields[0] != 1) goto done;
    talker = cg_character_pool_get(connection->character_pool, object->fields[1]);
    if (talker == NULL) goto done;
    if (talker->state.integers[0] == 1) talker = owner;
    else if (binding->is_bank_npc == NULL || !binding->is_bank_npc(binding->context, talker)) goto done;
    result = cg_login_network_bank_window(network, slot, talker, fields[2], fields[4], text,
                (uint32_t)current_time[0], binding->window) < 0 ? 0 : 1;

done:
    free(text);
    free(parts);
    return result;
}

typedef struct {
    cg_login_network *network;
    cg_character_runtime *owner;
    const cg_character_item_activation_context *base;
    int slot;
    int32_t serial;
    int32_t current_time;
    int success;
} item_activation_notifications;

static int item_activation_shovel(item_activation_notifications *binding, cg_character_runtime *owner, int slot);

static int item_activation_equip(void *context, cg_character_runtime *owner, int source, int destination)
{
    item_activation_notifications *binding = context;

    if (item_target_character(binding->network, binding->slot) != owner || owner != binding->owner ||
        binding->network->connections[binding->slot].session.serial != binding->serial) return -1;
    if (binding->base != NULL && binding->base->equip != NULL) {
        return binding->base->equip(binding->base->context, owner, source, destination);
    }
    return bank_carried_item_move(binding->network, binding->slot, source, destination, -1, (uint32_t)binding->current_time);
}

static void item_activation_fever(item_activation_notifications *binding, cg_character_runtime *owner, int active)
{
    char packet[128];
    size_t length;

    if (owner->work_4148 != 0 || owner->work_698 != 0) return;
    if (!cg_world_protocol_fever(owner->state.integers[257], active, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->slot, packet, length)) binding->success = 0;
}

static int item_activation_timecard(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    cg_character_inventory_entry *item;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    int32_t maximum_hours;
    int32_t previous = owner->fever_deadline;
    int active;
    int changed;
    char packet[1024];
    size_t length;

    if (actions == NULL || actions->state == NULL || actions->state->inventory == NULL ||
        cg_character_pool_items(connection->character_pool) == NULL) return -1;
    if (binding->base != NULL) maximum_hours = binding->base->maximum_fever_hours;
    else {
        if (network->riding == NULL) return -1;
        maximum_hours = network->riding->maximum_fever_hours;
    }
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
    if (!cg_character_login_fever(&owner->state, (uint32_t)binding->current_time, maximum_hours,
                                    0, &owner->fever_deadline, &active)) return -1;
    if (previous != 0 && owner->fever_deadline == 0) item_activation_fever(binding, owner, 0);
    if (!active) {
        int32_t durability = walk_signed_value((uint32_t)item->item.fields[65] - 1u);

        if (durability < 1) {
            cg_character_inventory_entry detached;
            int item_number = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);

            if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1 ||
                !cg_character_pool_release_item(connection->character_pool, item_number)) return -1;
        } else item->item.fields[65] = durability;
        if (owner->work_4148 == 0 &&
            !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
    }
    if (!cg_world_protocol_zd(cg_localized_message_get(messages, active ? 1067 : 1066), packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, binding->slot, packet, length)) binding->success = 0;
    if (active) {
        if (!cg_character_login_stop_fever(&owner->state, (uint32_t)binding->current_time, maximum_hours,
                                            &owner->fever_deadline, &changed)) return -1;
        if (changed) item_activation_fever(binding, owner, 0);
    } else {
        int32_t remaining = owner->state.integers[257];

        if (!cg_character_login_fever(&owner->state, (uint32_t)binding->current_time, maximum_hours,
                                        1, &owner->fever_deadline, &active)) return -1;
        if (active) item_activation_fever(binding, owner, 1);
        else if (remaining > 0) {
            int32_t limit = walk_signed_value((uint32_t)maximum_hours * 3600u);

            if (remaining > limit) remaining = limit;
            /* An immediately expired new deadline makes the native sender notify twice. */
            if (walk_signed_value((uint32_t)binding->current_time + (uint32_t)remaining) != 0) {
                item_activation_fever(binding, owner, 0);
            }
            item_activation_fever(binding, owner, 0);
        }
    }
    return 1;
}

static int item_activation_reset(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_login_entry_state_context *state;
    cg_character_inventory_entry *item;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    int32_t quantity;
    char packet[1024];
    char payload[256] = "P|";
    size_t length;

    if (actions == NULL || actions->selection == NULL || actions->selection->calculation == NULL ||
        actions->state == NULL || actions->state->status == NULL || actions->state->inventory == NULL ||
        cg_character_pool_items(connection->character_pool) == NULL) return -1;
    state = actions->state;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    if (cg_character_reset_points(&owner->state) != 1 ||
        !cg_character_pool_recalculate_login(connection->character_pool, owner->number, actions->selection->calculation)) return -1;
    if (!cg_login_network_send_status(network, binding->slot, binding->serial, -1, -1, state->status)) binding->success = 0;
    if (!cg_world_protocol_kg(owner->state.integers[42], packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, binding->slot, packet, length)) binding->success = 0;
    quantity = walk_signed_value((uint32_t)item->item.fields[9] - 1u);
    if (quantity < 1) {
        cg_character_inventory_entry detached;
        int item_number = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);

        if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1 ||
            !cg_character_pool_release_item(connection->character_pool, item_number)) return -1;
    } else item->item.fields[9] = quantity;
    inventory = *state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    if (owner->work_4148 == 0 &&
        !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
    messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
    if (!cg_world_protocol_recipe_material(cg_localized_message_get(messages, 543), 0,
                                            payload + 2, sizeof(payload) - 2, &length) || length == 0) {
        binding->success = 0;
        return 1;
    }
    payload[length + 1] = '\0';
    if (!cg_world_protocol_chat(-1, payload, 4, 0, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, binding->slot, packet, length)) binding->success = 0;
    return 1;
}

static int item_activation_skill_experience(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_character_item_work_execution_context *work;
    const cg_character_item_work_prepare_context *prepare;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    cg_character_skill_experience_result experience;
    cg_character_inventory_entry *item;
    const cg_skill_record *definition;
    cg_character_skill *skill;
    int selected;
    int result;
    int index;
    int32_t amount;
    int32_t before;
    int32_t quantity;
    uint32_t mask;
    char message[256];
    char packet[1024];
    size_t length;
    int written;

    if (binding->base == NULL || binding->base->skill_experience == NULL || actions == NULL ||
        actions->state == NULL || actions->state->inventory == NULL ||
        cg_character_pool_items(connection->character_pool) == NULL) return -1;
    work = binding->base->skill_experience;
    prepare = work->prepare;
    if (prepare == NULL || prepare->skills == NULL || prepare->jobs == NULL || work->experience == NULL ||
        work->recalculate == NULL || work->owner_updated == NULL || work->parameters_updated == NULL ||
        work->skill_levels_updated == NULL || work->skill_updated == NULL || work->skill_audited == NULL ||
        work->bonuses_notified == NULL) return -1;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    if (memchr(item->item.strings[3], '\0', sizeof(item->item.strings[3])) == NULL) return -1;
    amount = strlen(item->item.strings[3]) < 2 ? 0 : atoi(item->item.strings[3] + 2);
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
    result = cg_character_skill_item_select(&owner->state, owner->skills, owner->skill_count,
                prepare->skills, prepare->jobs, binding->base->maximum_skill_level,
                prepare->random, prepare->random_context, &selected);
    if (result < 0) return -1;
    if (result == 0) return 1;
    if (result == 2) {
        if (owner->work_4148 == 0 &&
            (!cg_world_protocol_zd(cg_localized_message_get(messages, 1068), packet, sizeof(packet), &length) ||
             !cg_login_network_emit(network, binding->slot, packet, length))) binding->success = 0;
        return 1;
    }
    skill = owner->skills + selected;
    index = cg_skill_find_index(prepare->skills, skill->id);
    if (index < 0) return -1;
    definition = prepare->skills->entries + index;
    if (memchr(definition->name, '\0', sizeof(definition->name)) == NULL) return -1;
    before = skill->experience;
    if (!cg_character_skill_add_experience(&owner->state, skill, prepare->skills, prepare->jobs,
                                            work->experience, amount, &experience)) return -1;
    if (experience.level_changed) {
        work->recalculate(work->context, owner);
        work->owner_updated(work->context, owner, 0x200000);
        work->parameters_updated(work->context, owner);
        work->skill_levels_updated(work->context, owner, selected);
    }
    if (experience.changed) work->skill_updated(work->context, owner, selected);
    work->skill_audited(work->context, owner, skill->id, before, skill->experience, amount);
    if (owner->work_4148 == 0) {
        written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 2088),
                            (const char *)definition->name, (int)amount);
        if (written < 0 || (size_t)written >= sizeof(message) ||
            !cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, binding->slot, packet, length)) binding->success = 0;
        if (experience.level_changed) {
            written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 2089),
                                (const char *)definition->name);
            if (written < 0 || (size_t)written >= sizeof(message) ||
                !cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
                !cg_login_network_emit(network, binding->slot, packet, length)) binding->success = 0;
        }
    }
    mask = (experience.bonuses[0] != 0 ? 0x400u : 0) | (experience.bonuses[1] != 0 ? 0x800u : 0) |
                (experience.bonuses[2] != 0 ? 0x1000u : 0);
    work->owner_updated(work->context, owner, mask);
    work->bonuses_notified(work->context, owner, experience.bonuses);
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return -1;
    quantity = walk_signed_value((uint32_t)item->item.fields[9] - 1u);
    if (quantity < 1) {
        cg_character_inventory_entry detached;
        int item_number = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);

        if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1) return -1;
        if (owner->work_4148 == 0 &&
            !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
        if (!cg_character_pool_release_item(connection->character_pool, item_number)) return -1;
    } else {
        item->item.fields[9] = quantity;
        if (owner->work_4148 == 0 &&
            !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
    }
    return 1;
}

static int item_activation_fame(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    cg_character_inventory_entry *item;
    int32_t amount;
    int32_t quantity;
    char message[128];
    char packet[1024];
    size_t length;
    int written;

    if (binding->base == NULL || binding->base->random == NULL || actions == NULL ||
        actions->state == NULL || actions->state->inventory == NULL ||
        cg_character_pool_items(connection->character_pool) == NULL) return -1;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    if (!cg_character_item_add_fame(&item->item, &owner->state, binding->base->maximum_fame,
                                    binding->base->random, binding->base->random_context, &amount)) return -1;
    quantity = walk_signed_value((uint32_t)item->item.fields[9] - 1u);
    if (quantity < 1) {
        cg_character_inventory_entry detached;
        int item_number = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);

        if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1 ||
            !cg_character_pool_release_item(connection->character_pool, item_number)) return -1;
    } else item->item.fields[9] = quantity;
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    if (owner->work_4148 == 0) {
        if (!cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
        messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
        written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 544), (int)amount);
        if (written < 0 ||
            !cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, binding->slot, packet, length)) binding->success = 0;
    }
    return 1;
}

static void item_activation_notice(item_activation_notifications *binding, const char *message)
{
    char payload[514] = "P|";
    char packet[1100];
    size_t length;

    if (!cg_world_protocol_recipe_material(message, 0, payload + 2, sizeof(payload) - 2, &length) || length == 0) {
        binding->success = 0;
        return;
    }
    payload[length + 1] = '\0';
    if (!cg_world_protocol_chat(-1, payload, 4, 0, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->slot, packet, length)) binding->success = 0;
}

static int item_activation_attributes(item_activation_notifications *binding, cg_character_runtime *owner,
                                        int slot, int pet_mode)
{
    static const int message_ids[5] = {1054, 1052, 1056, 1058, 1060};
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_login_selection_context *selection;
    const cg_login_entry_state_context *state;
    cg_character_inventory_entry *item;
    cg_character_pet_slot *pet = NULL;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    int parsed[5];
    int32_t changes[5];
    int result;
    int pet_slot = -1;
    char message[256];
    int written;
    int i;

    if (actions == NULL || actions->selection == NULL || actions->selection->calculation == NULL ||
        actions->state == NULL || actions->state->inventory == NULL || actions->state->status == NULL ||
        cg_character_pool_items(connection->character_pool) == NULL) return -1;
    selection = actions->selection;
    state = actions->state;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    if (memchr(item->item.strings[3], '\0', sizeof(item->item.strings[3])) == NULL) return -1;
    if (sscanf(item->item.strings[3], "%d,%d,%d,%d,%d", parsed, parsed + 1, parsed + 2, parsed + 3, parsed + 4) != 5) return 1;
    for (i = 0; i < 5; ++i) changes[i] = parsed[i];
    inventory = *state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
    if (pet_mode) {
        for (pet_slot = 0; pet_slot < 5; ++pet_slot) {
            pet = cg_character_pool_pet(connection->character_pool, owner->number, 0, pet_slot);
            if (pet != NULL && pet->pet.fields[70] == 2) break;
        }
        if (pet_slot == 5) {
            item_activation_notice(binding, cg_localized_message_get(messages, 2090));
            return 1;
        }
        if (selection->loyalty == NULL || memchr(pet->pet.strings[0], '\0', sizeof(pet->pet.strings[0])) == NULL) return -1;
    }
    result = cg_character_adjust_attributes(pet_mode ? pet->pet.fields + 11 : owner->state.integers + 11, changes);
    if (result < 0) return -1;
    if (result != 1) {
        item_activation_notice(binding, cg_localized_message_get(messages, result == 2 ? 1050 : 1051));
        return 1;
    }
    if (pet_mode) {
        const cg_character_login_calculation_context *calculation = selection->calculation;

        if (!cg_login_network_send_pet_points(network, binding->slot, binding->serial, pet_slot, 1)) binding->success = 0;
        if (!cg_character_pool_recalculate_pet(connection->character_pool, owner->number, pet_slot,
                calculation->stats, calculation->suits, calculation->limits, selection->loyalty, calculation->riding_options)) return -1;
        if (!cg_login_network_send_pet_status(network, binding->slot, binding->serial, pet_slot, -1,
                state->status->experience, state->status->use_custom_experience, state->status->maximum_level)) binding->success = 0;
        if (!cg_login_network_send_pet_details(network, binding->slot, binding->serial, pet_slot, -1)) binding->success = 0;
    } else {
        if (!cg_character_pool_recalculate_login(connection->character_pool, owner->number, selection->calculation)) return -1;
        if (!cg_login_network_send_status(network, binding->slot, binding->serial, -1, -1, state->status)) binding->success = 0;
    }
    {
        cg_character_inventory_entry detached;
        int item_number = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);

        if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1 ||
            !cg_character_pool_release_item(connection->character_pool, item_number)) return -1;
    }
    if (owner->work_4148 == 0 &&
        !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
    if (pet_mode) {
        written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 2091), pet->pet.strings[0]);
        if (written < 0 || (size_t)written >= sizeof(message)) binding->success = 0;
        else item_activation_notice(binding, message);
    }
    for (i = 0; i < 5; ++i) {
        int32_t amount = changes[i];
        int id = message_ids[i];

        if (amount == 0) continue;
        if (amount < 0) {
            amount = walk_signed_value(0u - (uint32_t)amount);
            ++id;
        }
        written = snprintf(message, sizeof(message), cg_localized_message_get(messages, id), (int)amount);
        if (written < 0 || (size_t)written >= sizeof(message)) binding->success = 0;
        else item_activation_notice(binding, message);
    }
    return 1;
}

static int item_activation_consume_quantity(item_activation_notifications *binding, cg_character_runtime *owner,
                                            int slot, const cg_login_inventory_context *inventory)
{
    cg_login_connection *connection = binding->network->connections + binding->slot;
    cg_character_inventory_entry *item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    int32_t quantity;

    if (item == NULL) return 0;
    quantity = walk_signed_value((uint32_t)item->item.fields[9] - 1u);
    if (quantity < 1) {
        cg_character_inventory_entry detached;
        int item_number = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);

        if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1 ||
            !cg_character_pool_release_item(connection->character_pool, item_number)) return 0;
    } else item->item.fields[9] = quantity;
    if (owner->work_4148 == 0 &&
        !cg_login_network_send_inventory(binding->network, binding->slot, binding->serial, &slot, 1, inventory)) binding->success = 0;
    return 1;
}

static int item_activation_image(item_activation_notifications *binding, cg_character_runtime *owner,
                                    int slot, int metamorphosis)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    cg_character_inventory_entry *item;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    int image = 0x18a24;
    char name[32];
    char message[64];
    int written;

    if (actions == NULL || actions->selection == NULL || actions->selection->calculation == NULL ||
        actions->state == NULL || actions->state->inventory == NULL ||
        cg_character_pool_items(connection->character_pool) == NULL) return -1;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    if (metamorphosis) {
        if (memchr(item->item.strings[3], '\0', sizeof(item->item.strings[3])) == NULL) return -1;
        if (sscanf(item->item.strings[3], "%d:%31s", &image, name) != 2) return 1;
    }
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    if (metamorphosis && !item_activation_consume_quantity(binding, owner, slot, &inventory)) return -1;
    owner->state.integers[1] = image;
    owner->state.integers[2] = image;
    if (!cg_character_pool_recalculate_login(connection->character_pool, owner->number, actions->selection->calculation)) return -1;
    if (!broadcast_entry_object(network, owner)) binding->success = 0;
    if (!metamorphosis && !item_activation_consume_quantity(binding, owner, slot, &inventory)) return -1;
    if (metamorphosis) {
        messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
        written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 1354), name);
        if (written < 0) binding->success = 0;
        else item_activation_notice(binding, message);
    }
    return 1;
}

static int item_activation_lottery(item_activation_notifications *binding, cg_character_runtime *owner,
                                    int slot, int kind)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    cg_character_inventory_entry *item;
    cg_character_lottery_reveal reveal;
    char message[1024];
    int written;

    if (binding->base == NULL || binding->base->factory == NULL || actions == NULL ||
        actions->state == NULL || actions->state->inventory == NULL || (unsigned)kind >= 3u ||
        cg_character_pool_items(connection->character_pool) == NULL) return -1;
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    if (kind == 1 && item->item.fields[70] != 6 &&
        ((uint32_t)item->item.fields[70] >= 4u || binding->base->random == NULL)) return -1;
    for (;;) {
        if (!cg_character_item_reveal_lottery(&item->item, kind, messages, &reveal)) return -1;
        if (reveal.already_complete) {
            cg_character_inventory_entry detached;
            int item_number = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);

            if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1) return -1;
            if (owner->work_4148 == 0 &&
                !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
            if (!cg_character_pool_release_item(connection->character_pool, item_number)) return -1;
            return 1;
        }
        if (reveal.revealed == 6 && reveal.prize != 6) {
            cg_character_inventory_entry detached;
            cg_character_inventory_entry *prize;
            int item_number = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);
            int id;
            int generated;

            if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1 ||
                !cg_character_pool_release_item(connection->character_pool, item_number)) return -1;
            if (kind == 1) {
                int choice = binding->base->random(binding->base->random_context, 0, 3);

                if ((unsigned)choice >= 4u) return -1;
                id = 0x4c7f + reveal.prize * 4 + choice;
            } else id = (kind == 0 ? 0x4c79 : 0x4c8f) + reveal.prize;
            generated = cg_item_pool_generate(cg_character_pool_items(connection->character_pool),
                                                binding->base->factory, id, (uint32_t)binding->current_time);
            prize = cg_item_pool_get(cg_character_pool_items(connection->character_pool), generated);
            if (prize != NULL) {
                if (!cg_character_pool_attach_inventory(connection->character_pool, owner->number, slot, generated)) return -1;
                if (!cg_character_item_lottery_prize(&prize->item, &reveal, messages)) binding->success = 0;
            }
            if (owner->work_4148 == 0 &&
                !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
            written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 982), reveal.prize + 1);
            if (written < 0) binding->success = 0;
            else item_activation_notice(binding, message);
            return 1;
        }
        if (reveal.revealed == 6 || binding->base->lottery_fast[kind] == 0) break;
    }
    if (owner->work_4148 == 0 &&
        !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
    return 1;
}

static int item_activation_exchange(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    int target;
    int original;
    int generated;
    int result;
    char message[128];
    char packet[512];
    size_t length;
    int written;

    if (binding->base == NULL || binding->base->random == NULL || binding->base->factory == NULL ||
        actions == NULL || actions->state == NULL || actions->state->inventory == NULL ||
        cg_character_pool_items(connection->character_pool) == NULL) return -1;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    result = cg_character_item_exchange_target(&item->item, binding->base->random, binding->base->random_context, &target);
    if (result < 0) return -1;
    if (result == 0) return 1;
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    original = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);
    if (binding->base->audited != NULL) binding->base->audited(binding->base->context, owner, &item->item, "Use&Delete");
    if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1 ||
        !cg_character_pool_release_item(connection->character_pool, original)) return -1;
    if (owner->work_4148 == 0 &&
        !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
    generated = cg_item_pool_generate(cg_character_pool_items(connection->character_pool),
                                        binding->base->factory, target, (uint32_t)binding->current_time);
    item = cg_item_pool_get(cg_character_pool_items(connection->character_pool), generated);
    if (item == NULL) return 1;
    if (!cg_character_pool_attach_inventory(connection->character_pool, owner->number, slot, generated)) return -1;
    if (owner->work_4148 == 0) {
        const char *name = cg_character_item_display_name(&item->item);

        if (!cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
        if (name == NULL || memchr(name, '\0', 32) == NULL) return -1;
        messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
        written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 1049), name);
        if (written < 0 ||
            !cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, binding->slot, packet, length)) binding->success = 0;
    }
    return 1;
}

typedef struct warp_follow_path {
    int number;
    const struct warp_follow_path *previous;
} warp_follow_path;

static void item_activation_warp_chain(void *context, cg_character_runtime *member, const int32_t destination[4],
                                        const warp_follow_path *previous)
{
    item_activation_notifications *binding = context;
    cg_login_network *network = binding->network;
    cg_character_pool *pool = network->connections[binding->slot].character_pool;
    const cg_encounter_file *encounters = network->inventory_actions->state->encounters;
    cg_character_area_state area;
    size_t slot;
    int members[5];
    int count;
    int i;
    int same_map = 1;
    warp_follow_path path = {member->number, previous};
    const warp_follow_path *visited;

    for (visited = previous; visited != NULL; visited = visited->previous) {
        if (visited->number == member->number) {
            binding->success = 0;
            return;
        }
    }

    if (cg_character_pool_get(pool, member->number) != member) {
        binding->success = 0;
        return;
    }
    broadcast_remove_object(network, member);
    if (!cg_character_pool_relocate(pool, member->number, destination)) {
        binding->success = 0;
        return;
    }
    for (slot = 0; slot < network->count && item_target_character(network, (int)slot) != member; ++slot) {}
    if (member->state.integers[0] == 1) {
        if (slot < network->count) {
            if (!cg_login_network_send_warp_state(network, (int)slot, network->connections[slot].session.serial,
                                                    encounters)) binding->success = 0;
        } else {
            area = member->area;
            if (!cg_character_area_update(&member->state, network->world->maps, encounters, &area)) binding->success = 0;
            else {
                member->area.values[0] = area.values[0];
                member->area.values[1] = area.values[1];
            }
            member->work_918 = walk_signed_value((uint32_t)member->work_918 + 1u);
        }
    }
    if (!broadcast_entry_object(network, member)) binding->success = 0;
    if (slot < network->count) {
        if (!broadcast_player_event(network, (int)slot, 51, 1, 1, 0, NULL)) binding->success = 0;
        if (member->work_82c == 1 &&
            !broadcast_player_event(network, (int)slot, 41, 1, 1, 1, NULL)) binding->success = 0;
        if (!cg_world_map_service_send_entry_region(network->world, &member->state, (int)slot,
                                                        cg_login_network_emit, network)) binding->success = 0;
    }
    if (member->state.integers[0] == 1) {
        member->work_78c[0] = '\0';
        if (member->work_82c != 2) member->other_flags |= UINT32_C(0x10);
        if (slot < network->count) {
            if (!cg_login_network_send_map_effects(network, (int)slot,
                    network->connections[slot].session.serial, (uint32_t)binding->current_time)) binding->success = 0;
        } else {
            time_t timestamp = (time_t)(uint32_t)binding->current_time;
            struct tm *local_time = localtime(&timestamp);

            if (local_time == NULL) binding->success = 0;
            else member->map_effect_mask = cg_effect_map_mask(network->map_effects, member->state.integers[3],
                                                                member->state.integers[4], local_time, timestamp);
        }
    }
    count = cg_character_pool_party_members(pool, member->number, members);
    if (count < 0) {
        binding->success = 0;
        return;
    }
    for (i = 0; i < count; ++i) {
        const cg_character_runtime *other = cg_character_pool_get(pool, members[i]);

        if (other != NULL && (other->state.integers[3] != member->state.integers[3] ||
                                other->state.integers[4] != member->state.integers[4])) same_map = 0;
    }
    if (same_map && !cg_login_network_send_party_roster(network, pool, member->number)) binding->success = 0;
    if (member->state.integers[0] == 1 && member->work_5378 >= 0) {
        cg_character_runtime *linked = cg_character_pool_get(pool, member->work_5378);
        int32_t linked_destination[4];

        if (linked == member) {
            binding->success = 0;
            return;
        }
        if (linked != NULL) {
            memcpy(linked_destination, member->state.integers + 3, sizeof(linked_destination));
            item_activation_warp_chain(binding, linked, linked_destination, &path);
        }
    }
}

static void item_activation_warp_move(void *context, cg_character_runtime *member, const int32_t destination[4])
{
    item_activation_warp_chain(context, member, destination, NULL);
}

static void walk_linked_warp(void *context, cg_character_runtime *character, const int32_t destination[4])
{
    cg_login_network *network = context;
    size_t slot;

    for (slot = 0; slot < network->count; ++slot) {
        cg_login_connection *connection = network->connections + slot;

        if (connection->socket_fd >= 0 &&
            cg_character_pool_get(connection->character_pool, character->number) == character) {
            item_activation_notifications binding = {network, character, network->item_activation, (int)slot,
                                                        connection->session.serial, network->current_time, 1};

            item_activation_warp_move(&binding, character, destination);
            return;
        }
    }
}

static int item_activation_warp(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_character_item_warp_context *warp;
    cg_character_item_warp_context defaults;
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    cg_login_inventory_context inventory;
    const cg_map_file *map;
    int32_t destination[4];
    int members[5];
    int count;
    int i;
    int parsed;
    int stat_effect;
    int32_t quantity;

    if (actions == NULL || actions->state == NULL || actions->state->inventory == NULL ||
        cg_character_pool_items(connection->character_pool) == NULL) return -1;
    if (binding->base != NULL && binding->base->warp != NULL) warp = binding->base->warp;
    else {
        if (network->world == NULL || network->world->maps == NULL || network->world->objects == NULL ||
            actions->selection == NULL || actions->selection->position == NULL || actions->state->encounters == NULL) return -1;
        if (network->map_effects != NULL && network->map_effects->count != 0 && network->map_effects->entries == NULL) return -1;
        defaults.maps = network->world->maps;
        defaults.tiles = actions->selection->position->tiles;
        defaults.move = item_activation_warp_move;
        defaults.context = binding;
        warp = &defaults;
    }
    if (warp->maps == NULL || warp->tiles == NULL || warp->move == NULL) return -1;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    parsed = cg_character_item_warp_destination(&item->item, destination);
    if (parsed < 0) return -1;
    if (parsed == 0) return 1;
    map = cg_map_registry_find(warp->maps, (unsigned)destination[0], destination[1]);
    if (map == NULL || !cg_map_cell_walkable(map, warp->tiles, destination[2], destination[3], -1)) return 1;
    count = cg_character_pool_party_members(connection->character_pool, owner->number, members);
    if (count < 0) return -1;
    quantity = walk_signed_value((uint32_t)item->item.fields[9] - 1u);
    stat_effect = item->item.fields[16];
    if (quantity < 1 && stat_effect != 0 &&
        (actions->selection == NULL || actions->selection->calculation == NULL || actions->state->status == NULL)) return -1;
    for (i = 0; i < count; ++i) {
        cg_character_runtime *member = cg_character_pool_get(connection->character_pool, members[i]);

        if (member == NULL) continue;
        warp->move(warp->context, member, destination);
        if (i == 0) memcpy(destination, member->state.integers + 3, sizeof(destination));
    }
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return -1;
    quantity = walk_signed_value((uint32_t)item->item.fields[9] - 1u);
    stat_effect = item->item.fields[16];
    if (quantity < 1 && stat_effect != 0 &&
        (actions->selection == NULL || actions->selection->calculation == NULL || actions->state->status == NULL)) return -1;
    if (quantity < 1) {
        if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1 ||
            !cg_character_pool_release_item(connection->character_pool, detached.number)) return -1;
    } else item->item.fields[9] = quantity;
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    if (owner->work_4148 == 0 &&
        !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
    if (quantity < 1 && stat_effect != 0) {
        if (!cg_character_pool_recalculate_login(connection->character_pool, owner->number, actions->selection->calculation)) return -1;
        if (!cg_login_network_send_status_mask(network, binding->slot, 0x7ff1c1e, actions->state->status)) binding->success = 0;
        if (!cg_login_network_send_detail_mask(network, binding->slot, -1)) binding->success = 0;
    }
    return 1;
}

static int item_activation_profile_card(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_character_item_effects_context *effects;
    const cg_character_inventory_entry *item;
    const cg_enemy_base *base = NULL;
    int id;
    unsigned bit;
    size_t i;
    char text[1024];
    char packet[2200];
    size_t length;
    int written;

    if (actions == NULL || actions->state == NULL || actions->state->inventory == NULL ||
        actions->state->inventory->effects == NULL) return -1;
    effects = actions->state->inventory->effects;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    if (memchr(item->item.strings[3], '\0', sizeof(item->item.strings[3])) == NULL) return -1;
    id = atoi(item->item.strings[3]);
    bit = (unsigned)id - 1u;
    if (bit >= 959u) return 1;
    if (((uint32_t)owner->state.integers[211 + (bit >> 5)] >> (bit & 31u) & 1u) != 0) {
        if (owner->work_4148 == 0 &&
            (!cg_world_protocol_zd(cg_localized_message_get(effects->messages, 1352), packet, sizeof(packet), &length) ||
             !cg_login_network_emit(network, binding->slot, packet, length))) binding->success = 0;
        return 1;
    }
    if (effects->enemies == NULL || (effects->enemies->count != 0 && effects->enemies->entries == NULL)) return -1;
    for (i = 0; i < effects->enemies->count; ++i) {
        if (effects->enemies->entries[i].fields[32] == id) {
            base = effects->enemies->entries + i;
            break;
        }
    }
    if (base == NULL) return 1;
    if (memchr(base->name, '\0', sizeof(base->name)) == NULL) return -1;
    written = snprintf(text, sizeof(text), cg_localized_message_get(effects->messages, 1351), id, base->name);
    if (written < 0 || (size_t)written >= sizeof(text)) return -1;
    owner->work_8bc = id;
    owner->work_8c0 = cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, slot);
    if (!cg_world_protocol_window(0, 3, 20, -1, text, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, binding->slot, packet, length)) binding->success = 0;
    return 1;
}

static int item_activation_master_key(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    cg_item_pool *items = cg_character_pool_items(connection->character_pool);
    cg_character_inventory_entry *item;
    cg_character_inventory_entry *key;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    int maximum_items;
    int limit;
    int destination;
    int generated;
    int message = 1023;
    int64_t start;
    char packet[1024];
    size_t length;

    if (items == NULL || actions == NULL || actions->state == NULL || actions->state->inventory == NULL) return -1;
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    if (item->item.fields[70] > 0) {
        maximum_items = binding->base == NULL ? inventory.maximum_items : binding->base->maximum_items;
        limit = owner->state.integers[32] < maximum_items ? owner->state.integers[32] : maximum_items;
        start = (int64_t)owner->inventory_page * 20 + 8;
        if (maximum_items < 1 || owner->inventory_page < 0 || start > INT_MAX ||
            (limit > 0 && (size_t)limit > owner->inventory_count)) return -1;
        for (destination = (int)start; destination < limit &&
                cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, destination) >= 0;
                ++destination) {}
        if (destination >= limit) {
            for (destination = 8; destination < limit &&
                    cg_character_pool_inventory_number(connection->character_pool, owner->number, 0, destination) >= 0;
                    ++destination) {}
        }
        message = 1022;
        if (destination < limit) {
            if (binding->base == NULL || binding->base->factory == NULL ||
                memchr(item->item.strings[3], '\0', sizeof(item->item.strings[3])) == NULL) return -1;
            generated = cg_item_pool_generate(items, binding->base->factory, 0x4aaf, (uint32_t)binding->current_time);
            key = cg_item_pool_get(items, generated);
            message = 1024;
            if (key != NULL) {
                memcpy(key->item.strings[3], item->item.strings[3], sizeof(key->item.strings[3]));
                if (!cg_item_pool_set_object(items, generated, -1) ||
                    !cg_character_pool_attach_inventory(connection->character_pool, owner->number, destination, generated)) {
                    cg_character_pool_release_item(connection->character_pool, generated);
                    return -1;
                }
                if (owner->work_4148 == 0 &&
                    !cg_login_network_send_inventory(network, binding->slot, binding->serial,
                                                        &destination, 1, &inventory)) binding->success = 0;
                message = 1025;
                if (owner->work_4148 == 0 &&
                    (!cg_world_protocol_zd(cg_localized_message_get(messages, message), packet, sizeof(packet), &length) ||
                     !cg_login_network_emit(network, binding->slot, packet, length))) binding->success = 0;
                --item->item.fields[70];
                return 1;
            }
        }
    }
    if (owner->work_4148 == 0 &&
        (!cg_world_protocol_zd(cg_localized_message_get(messages, message), packet, sizeof(packet), &length) ||
         !cg_login_network_emit(network, binding->slot, packet, length))) binding->success = 0;
    return 1;
}

static void item_activation_incense_message(item_activation_notifications *binding,
                                            cg_character_runtime *recipient, const char *message)
{
    char packet[1024];
    size_t length;
    size_t i;

    if (recipient->work_4148 != 0) return;
    if (!cg_world_protocol_zd(message, packet, sizeof(packet), &length)) {
        binding->success = 0;
        return;
    }
    for (i = 0; i < binding->network->count; ++i) {
        if (item_target_character(binding->network, (int)i) == recipient) {
            if (!cg_login_network_emit(binding->network, (int)i, packet, length)) binding->success = 0;
            return;
        }
    }
}

static int item_activation_incense(item_activation_notifications *binding, cg_character_runtime *owner,
                                    int slot, int inverse, int cash)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    cg_character_runtime *recipient = owner;
    cg_character_inventory_entry *item;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    cg_character_area_state area;
    const char *name;
    int32_t steps;
    int32_t rate;
    int roll;
    char message[256];
    char packet[128];
    size_t length;
    size_t i;
    int written;

    if (binding->base == NULL || binding->base->random == NULL || actions == NULL || actions->state == NULL ||
        actions->state->inventory == NULL || actions->state->encounters == NULL || network->world == NULL ||
        network->world->maps == NULL || cg_character_pool_items(connection->character_pool) == NULL ||
        (!cash && binding->base->incense_mode != 0 && binding->base->incense_floor_count != 0 && binding->base->incense_floors == NULL)) return -1;
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
    if (!cash && binding->base->incense_mode != 0) {
        int matched = 0;

        for (i = 0; i < binding->base->incense_floor_count; ++i) {
            if (owner->state.integers[4] == binding->base->incense_floors[i]) {
                matched = 1;
                break;
            }
        }
        if ((binding->base->incense_mode > 0) != matched) {
            item_activation_incense_message(binding, owner, cg_localized_message_get(messages, 534));
            return 1;
        }
    }
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL || item->item.fields[45] != (inverse ? 8 : 7)) return 1;
    steps = item->item.fields[46];
    rate = item->item.fields[47];
    if (owner->work_82c == 2) {
        recipient = cg_character_pool_get(connection->character_pool, owner->party_members[0]);
        if (recipient == NULL) return 1;
    }
    name = cg_character_item_display_name(&item->item);
    if (name == NULL || memchr(name, '\0', 32) == NULL ||
        memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL ||
        memchr(recipient->state.name, '\0', sizeof(recipient->state.name)) == NULL) return -1;
    if (owner != recipient) {
        written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 533),
                            owner->state.name, recipient->state.name, name);
    } else written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 532), name);
    if (written < 0 || (size_t)written >= sizeof(message)) return -1;
    item_activation_incense_message(binding, owner, message);
    if (recipient != owner) item_activation_incense_message(binding, recipient, message);
    roll = binding->base->random(binding->base->random_context, 0, 20);
    recipient->area.override_89c = inverse ? 0 : rate;
    recipient->area.override_8a0 = inverse ? rate : 0;
    recipient->area.override_8a4 = walk_signed_value((uint32_t)steps - ((uint32_t)roll - 10u));
    if ((recipient->other_flags & 1u) != 0) {
        written = snprintf(message, sizeof(message), inverse ? "Tohelos Count =%d Tohelos CutRate =%d" :
                            "Tohelos Count =%d Tohelos EscapeRate =%d", (int)recipient->area.override_8a4, (int)rate);
        if (written < 0 || (size_t)written >= sizeof(message)) binding->success = 0;
        else item_activation_incense_message(binding, recipient, message);
    }
    if (!cash && !item_activation_consume_quantity(binding, owner, slot, &inventory)) return -1;
    area = recipient->area;
    if (!cg_character_area_update(&recipient->state, network->world->maps, actions->state->encounters, &area)) return -1;
    if (area.values[0] != recipient->area.values[0] || area.values[1] != recipient->area.values[1]) {
        recipient->area.values[0] = area.values[0];
        recipient->area.values[1] = area.values[1];
        if (!cg_world_protocol_oahi(area.values[0], area.values[1], packet, sizeof(packet), &length)) return -1;
        for (i = 0; i < network->count; ++i) {
            if (item_target_character(network, (int)i) == recipient) {
                if (!cg_login_network_emit(network, (int)i, packet, length)) binding->success = 0;
                break;
            }
        }
    }
    if (cash && !item_activation_consume_quantity(binding, owner, slot, &inventory)) return -1;
    return 1;
}

typedef struct {
    cg_login_network *network;
    int success;
} periodic_item_notifications;

static int periodic_item_connection(periodic_item_notifications *binding, const cg_character_runtime *owner)
{
    size_t i;

    for (i = 0; i < binding->network->count; ++i) {
        if (item_target_character(binding->network, (int)i) == owner) return (int)i;
    }
    return -1;
}

static void periodic_item_message(void *context, cg_character_runtime *owner, const char *message)
{
    periodic_item_notifications *binding = context;
    char packet[1024];
    size_t length;
    int slot = periodic_item_connection(binding, owner);

    if (slot < 0 || owner->work_4148 != 0) return;
    if (!cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, slot, packet, length)) binding->success = 0;
}

static void periodic_item_recalculate(void *context, cg_character_runtime *owner)
{
    periodic_item_notifications *binding = context;
    int slot = periodic_item_connection(binding, owner);

    if (slot < 0 || !cg_character_pool_recalculate_login(binding->network->connections[slot].character_pool,
            owner->number, binding->network->inventory_actions->selection->calculation)) binding->success = 0;
}

static void periodic_item_owner_updated(void *context, cg_character_runtime *owner)
{
    periodic_item_notifications *binding = context;
    int slot = periodic_item_connection(binding, owner);

    if (slot >= 0 && !cg_login_network_send_status_mask(binding->network, slot, 0x7ff1c1e,
            binding->network->inventory_actions->state->status)) binding->success = 0;
}

static void periodic_item_details_updated(void *context, cg_character_runtime *owner)
{
    periodic_item_notifications *binding = context;
    int slot = periodic_item_connection(binding, owner);

    if (slot >= 0 && !cg_login_network_send_detail_mask(binding->network, slot, -1)) binding->success = 0;
}

static void periodic_item_party_updated(void *context, cg_character_runtime *owner)
{
    periodic_item_notifications *binding = context;

    cg_login_network_character_party(binding->network, owner);
}

static void periodic_item_prepared(void *context, cg_character_runtime *owner, int item_slot, cg_character_item *item)
{
    periodic_item_notifications *binding = context;
    int slot = periodic_item_connection(binding, owner);
    cg_character_pool *pool;
    cg_character_inventory_entry *entry;
    cg_item_pool *items;

    if (slot < 0) {
        binding->success = 0;
        return;
    }
    pool = binding->network->connections[slot].character_pool;
    items = cg_character_pool_items(pool);
    entry = cg_character_pool_inventory_item(pool, owner->number, 0, item_slot);
    if (entry == NULL || &entry->item != item ||
        !cg_item_pool_set_object(items, entry->number, -1) ||
        !cg_item_pool_set_owner(items, entry->number, owner->number)) binding->success = 0;
}

static void periodic_item_updated(void *context, cg_character_runtime *owner, int item_slot, int32_t current_time)
{
    periodic_item_notifications *binding = context;
    cg_login_inventory_context inventory = *binding->network->inventory_actions->state->inventory;
    int slot = periodic_item_connection(binding, owner);

    inventory.current_time = (uint32_t)current_time;
    if (slot >= 0 && owner->work_4148 == 0 &&
        !cg_login_network_send_inventory(binding->network, slot, binding->network->connections[slot].session.serial,
                                            &item_slot, 1, &inventory)) binding->success = 0;
}

static void periodic_item_exhausted(void *context, cg_character_runtime *owner, const cg_character_item *item)
{
    periodic_item_notifications *binding = context;
    const cg_character_item_effects_context *effects = binding->network->inventory_actions->state->inventory->effects;
    const cg_localized_messages *messages = effects == NULL ? NULL : effects->messages;
    int slot = periodic_item_connection(binding, owner);
    const char *name = cg_character_item_display_name(item);
    char message[256];
    int written;
    item_activation_notifications notification = {0};

    if (slot < 0 || owner->work_4148 != 0) return;
    if (name == NULL) {
        binding->success = 0;
        return;
    }
    written = snprintf(message, sizeof(message), cg_localized_message_get(messages, 1363), name);
    if (written < 0) {
        binding->success = 0;
        return;
    }
    notification.network = binding->network;
    notification.slot = slot;
    notification.success = 1;
    item_activation_notice(&notification, message);
    if (!notification.success) binding->success = 0;
}

static int prepare_periodic_item(periodic_item_notifications *binding, cg_character_periodic_item_context *out)
{
    const cg_login_inventory_action_context *actions = binding->network->inventory_actions;
    const cg_localized_messages *messages;

    if (actions == NULL || actions->selection == NULL || actions->selection->calculation == NULL ||
        actions->state == NULL || actions->state->status == NULL || actions->state->inventory == NULL) return 0;
    messages = actions->state->inventory->effects == NULL ? NULL : actions->state->inventory->effects->messages;
    memset(out, 0, sizeof(*out));
    out->already_enabled = cg_localized_message_get(messages, 1360);
    out->another_enabled = cg_localized_message_get(messages, 1361);
    out->enabled = cg_localized_message_get(messages, 1362);
    out->message = periodic_item_message;
    out->recalculate = periodic_item_recalculate;
    out->owner_updated = periodic_item_owner_updated;
    out->details_updated = periodic_item_details_updated;
    out->party_updated = periodic_item_party_updated;
    out->prepared = periodic_item_prepared;
    out->updated = periodic_item_updated;
    out->exhausted = periodic_item_exhausted;
    out->context = binding;
    binding->success = 1;
    return 1;
}

static int item_activation_periodic(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    const cg_character_walk_queue_context *queue;
    periodic_item_notifications defaults = {network, 1};
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_localized_messages *messages = NULL;
    cg_character_periodic_item_context periodic;
    int result;

    if (network->walk_actions == NULL || network->walk_actions->queue == NULL) return -1;
    queue = network->walk_actions->queue;
    if (queue->periodic_item != NULL) periodic = *queue->periodic_item;
    else if (cg_character_pool_items(network->connections[binding->slot].character_pool) == NULL ||
                !prepare_periodic_item(&defaults, &periodic)) return -1;
    if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
        actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
    if (periodic.already_enabled == NULL) periodic.already_enabled = cg_localized_message_get(messages, 1360);
    if (periodic.another_enabled == NULL) periodic.another_enabled = cg_localized_message_get(messages, 1361);
    if (periodic.enabled == NULL) periodic.enabled = cg_localized_message_get(messages, 1362);
    result = cg_character_pool_enable_periodic_item(network->connections[binding->slot].character_pool,
                                                    owner->number, slot, &periodic);
    if (!defaults.success) binding->success = 0;
    return result < 0 ? -1 : 1;
}

static int item_activation_map(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    cg_login_inventory_context inventory;
    const cg_localized_messages *messages;
    const cg_dungeon_runtime_entry *target;
    const char *name;
    size_t index;
    char text[256];
    int result;
    int message;
    int written;

    if (binding->base == NULL || binding->base->map_dungeons == NULL || actions == NULL ||
        actions->selection == NULL || actions->selection->position == NULL || actions->state == NULL ||
        actions->state->inventory == NULL || cg_character_pool_items(connection->character_pool) == NULL) return -1;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    messages = inventory.effects == NULL ? NULL : inventory.effects->messages;
    result = cg_character_item_map_target(&item->item, binding->base->map_dungeons,
                                            actions->selection->position->server_number,
                                            binding->base->random, binding->base->random_context, &index);
    if (result < 0) return -1;
    if (result == 0 || result == 2) {
        item_activation_incense_message(binding, owner, cg_localized_message_get(messages, result == 0 ? 1017 : 1016));
        return 1;
    }
    if (result == 3) {
        item_activation_incense_message(binding, owner, cg_localized_message_get(messages, 1002));
        name = cg_character_item_display_name(&item->item);
        if (name == NULL) return -1;
        written = snprintf(text, sizeof(text), cg_localized_message_get(messages, 1350), name);
        if (written < 0 || (size_t)written >= sizeof(text)) return -1;
        item_activation_incense_message(binding, owner, text);
        if (binding->base->audited != NULL) binding->base->audited(binding->base->context, owner, &item->item, "Use&Delete");
        if (cg_character_pool_detach_inventory(connection->character_pool, owner->number, slot, &detached) != 1) return -1;
        if (owner->work_4148 == 0 &&
            !cg_login_network_send_inventory(network, binding->slot, binding->serial, &slot, 1, &inventory)) binding->success = 0;
        if (!cg_character_pool_release_item(connection->character_pool, detached.number)) return -1;
        return 1;
    }
    target = binding->base->map_dungeons->entries + index;
    message = cg_character_item_map_hint(&owner->state, target);
    if (message == 0) return -1;
    if (message == 1014) {
        written = snprintf(text, sizeof(text), cg_localized_message_get(messages, message), target->fields[3], target->fields[4]);
        if (written < 0 || (size_t)written >= sizeof(text)) return -1;
        item_activation_incense_message(binding, owner, text);
    } else item_activation_incense_message(binding, owner, cg_localized_message_get(messages, message));
    return 1;
}

static const cg_localized_messages *key_messages(item_activation_notifications *binding)
{
    const cg_login_inventory_context *inventory = binding->network->inventory_actions->state->inventory;

    return inventory->effects == NULL ? NULL : inventory->effects->messages;
}

static void key_send_inventory(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_inventory_context inventory = *binding->network->inventory_actions->state->inventory;
    size_t i;

    if (owner->work_4148 != 0) return;
    inventory.current_time = (uint32_t)binding->current_time;
    for (i = 0; i < binding->network->count; ++i) {
        if (item_target_character(binding->network, (int)i) == owner) {
            if (!cg_login_network_send_inventory(binding->network, (int)i,
                    binding->network->connections[i].session.serial, &slot, 1, &inventory)) binding->success = 0;
            return;
        }
    }
}

static void key_inventory_updated(void *context, cg_character_runtime *owner, int slot)
{
    item_activation_notifications *binding = context;
    const cg_character_key_use_context *keys = binding->base->keys;

    key_send_inventory(binding, owner, slot);
    if (keys->inventory_updated != NULL) keys->inventory_updated(keys->context, owner, slot);
}

static void key_loot_inventory_updated(void *context, cg_character_runtime *owner, int slot)
{
    item_activation_notifications *binding = context;
    const cg_character_box_loot_context *loot = binding->base->keys->boxes->loot;

    key_send_inventory(binding, owner, slot);
    if (loot->inventory_updated != NULL) loot->inventory_updated(loot->context, owner, slot);
}

static void key_rejected(void *context, cg_character_runtime *owner, int message_id)
{
    item_activation_notifications *binding = context;
    const cg_character_key_use_context *keys = binding->base->keys;

    if (keys->rejected != NULL) keys->rejected(keys->context, owner, message_id);
    else item_activation_incense_message(binding, owner, cg_localized_message_get(key_messages(binding), message_id));
}

static int key_npc_box(void *context, const cg_character_runtime *npc, int32_t values[3])
{
    item_activation_notifications *binding = context;
    const cg_character_key_use_context *keys = binding->base->keys;

    return keys->npc_box(keys->context, npc, values);
}

static void key_npc_open(void *context, cg_character_runtime *npc, cg_character_runtime *owner)
{
    item_activation_notifications *binding = context;
    const cg_character_key_use_context *keys = binding->base->keys;

    keys->npc_open(keys->context, npc, owner);
}

static void key_box_opened(void *context, cg_character_runtime *owner, int encounter)
{
    item_activation_notifications *binding = context;
    const cg_character_box_open_context *boxes = binding->base->keys->boxes;
    cg_character_pool *pool = binding->network->connections[binding->slot].character_pool;
    int members[5];
    int count;
    int i;

    if (boxes->opened != NULL) {
        boxes->opened(boxes->context, owner, encounter);
        return;
    }
    count = cg_character_pool_party_members(pool, owner->number, members);
    if (count < 1) {
        binding->success = 0;
        return;
    }
    for (i = 0; i < count; ++i) {
        cg_character_runtime *member = cg_character_pool_get(pool, members[i]);

        if (member != NULL) item_activation_incense_message(binding, member,
                                cg_localized_message_get(key_messages(binding), encounter ? 842 : 838));
    }
}

static void key_box_encounter(void *context, cg_character_runtime *leader, int kind)
{
    item_activation_notifications *binding = context;
    const cg_character_box_open_context *boxes = binding->base->keys->boxes;

    boxes->encounter(boxes->context, leader, kind);
}

static void key_box_released(void *context, int group, int floor)
{
    item_activation_notifications *binding = context;
    const cg_character_box_open_context *boxes = binding->base->keys->boxes;

    boxes->released(boxes->context, group, floor);
}

static void key_box_removed(void *context, const cg_map_object *object)
{
    item_activation_notifications *binding = context;
    const cg_character_box_open_context *boxes = binding->base->keys->boxes;

    if (boxes->object_removed != NULL) boxes->object_removed(boxes->context, object);
    else cg_login_network_pet_mail_removed(binding->network, object);
}

static void key_item_awarded(void *context, cg_character_runtime *owner, const cg_character_item *item)
{
    item_activation_notifications *binding = context;
    const cg_character_box_loot_context *loot = binding->base->keys->boxes->loot;
    const char *name;
    char message[256];
    int written;

    if (loot->item_awarded != NULL) {
        loot->item_awarded(loot->context, owner, item);
        return;
    }
    if (binding->base->audited != NULL) binding->base->audited(binding->base->context, owner, item, "GetBossBox");
    name = cg_character_item_display_name(item);
    if (name == NULL || memchr(name, '\0', 32) == NULL) {
        binding->success = 0;
        return;
    }
    written = snprintf(message, sizeof(message), cg_localized_message_get(key_messages(binding), 506), name);
    if (written < 0 || (size_t)written >= sizeof(message)) binding->success = 0;
    else item_activation_incense_message(binding, owner, message);
}

static void key_gold_awarded(void *context, cg_character_runtime *owner, int32_t amount)
{
    item_activation_notifications *binding = context;
    const cg_character_box_loot_context *loot = binding->base->keys->boxes->loot;
    char message[256];
    int written;

    if (loot->gold_awarded != NULL) {
        loot->gold_awarded(loot->context, owner, amount);
        return;
    }
    written = snprintf(message, sizeof(message), cg_localized_message_get(key_messages(binding), 839), (int)amount);
    if (written < 0 || (size_t)written >= sizeof(message)) binding->success = 0;
    else item_activation_incense_message(binding, owner, message);
}

static void key_owner_updated(void *context, cg_character_runtime *owner, uint32_t mask)
{
    item_activation_notifications *binding = context;
    const cg_character_box_loot_context *loot = binding->base->keys->boxes->loot;
    size_t i;

    if (loot->owner_updated != NULL) {
        loot->owner_updated(loot->context, owner, mask);
        return;
    }
    if (owner->work_4148 != 0) return;
    for (i = 0; i < binding->network->count; ++i) {
        if (item_target_character(binding->network, (int)i) == owner) {
            if (!cg_login_network_send_status(binding->network, (int)i,
                    binding->network->connections[i].session.serial, mask, -1,
                    binding->network->inventory_actions->state->status)) binding->success = 0;
            return;
        }
    }
}

static int prepare_item_boxes(item_activation_notifications *binding,
                                cg_character_box_open_context *boxes, cg_character_box_loot_context *loot)
{
    const cg_login_inventory_action_context *actions = binding->network->inventory_actions;
    const cg_character_key_use_context *base;

    if (binding->base == NULL || binding->base->keys == NULL || actions == NULL || actions->state == NULL ||
        actions->state->inventory == NULL || actions->state->status == NULL) return -1;
    base = binding->base->keys;
    if (base->boxes == NULL || base->boxes->loot == NULL || base->boxes->encounter == NULL) return -1;
    *boxes = *base->boxes;
    *loot = *base->boxes->loot;
    if (loot->factory == NULL) loot->factory = binding->base->factory;
    if (loot->random == NULL) {
        loot->random = binding->base->random;
        loot->random_context = binding->base->random_context;
    }
    if (loot->catalog == NULL || loot->factory == NULL || loot->random == NULL || loot->maximum_items < 0) return -1;
    loot->current_time = (uint32_t)binding->current_time;
    loot->inventory_updated = key_loot_inventory_updated;
    loot->item_awarded = key_item_awarded;
    loot->gold_awarded = key_gold_awarded;
    loot->owner_updated = key_owner_updated;
    loot->context = binding;
    boxes->loot = loot;
    boxes->opened = key_box_opened;
    boxes->encounter = key_box_encounter;
    if (boxes->maps == NULL && binding->network->world != NULL) boxes->maps = binding->network->world->maps;
    if (boxes->released == NULL && (boxes->runtime == NULL || boxes->maps == NULL || boxes->configs == NULL ||
            (boxes->configs->count != 0 && boxes->configs->entries == NULL))) return -1;
    if (boxes->released != NULL) boxes->released = key_box_released;
    boxes->object_removed = key_box_removed;
    boxes->context = binding;
    return 1;
}

static int item_activation_key(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    const cg_character_key_use_context *base;
    cg_character_key_use_context keys;
    cg_character_box_open_context boxes;
    cg_character_box_loot_context loot;

    if (prepare_item_boxes(binding, &boxes, &loot) != 1) return -1;
    base = binding->base->keys;
    keys = *base;
    keys.boxes = &boxes;
    keys.inventory_updated = key_inventory_updated;
    keys.rejected = key_rejected;
    keys.npc_box = base->npc_box == NULL ? NULL : key_npc_box;
    keys.npc_open = base->npc_open == NULL ? NULL : key_npc_open;
    keys.context = binding;
    return cg_character_pool_use_key(binding->network->connections[binding->slot].character_pool,
                                        owner->number, slot, &keys);
}

static int item_activation_mystery(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    const cg_character_inventory_entry *item;
    cg_character_pool *pool = binding->network->connections[binding->slot].character_pool;

    if (binding->base == NULL || binding->base->mystery == NULL) return -1;
    owner->work_8b4 = 0;
    item = cg_character_pool_inventory_item(pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    if (memchr(item->item.strings[3], '\0', sizeof(item->item.strings[3])) == NULL) return -1;
    binding->base->mystery(binding->base->context, owner, item->item.strings[3]);
    owner->work_8b4 = slot;
    owner->work_920 = walk_signed_value((uint32_t)slot | UINT32_C(0x10000000));
    return 1;
}

static int item_activation_invoke(void *context, cg_character_runtime *owner, int target, int slot,
                                    const char *handler, int mode)
{
    item_activation_notifications *binding = context;
    cg_login_network *network = binding->network;
    cg_login_connection *connection = network->connections + binding->slot;
    const cg_character_inventory_entry *item;
    const char *text;

    if (item_target_character(network, binding->slot) != owner || owner != binding->owner ||
        connection->session.serial != binding->serial) return -1;
    if (binding->base != NULL && binding->base->invoke != NULL) {
        return binding->base->invoke(binding->base->context, owner, target, slot, handler, mode);
    }
    if (strcmp(handler, "ITEM_useSeal") == 0 || strcmp(handler, "IuSl") == 0 ||
        strcmp(handler, "ITEM_useMagicAttack") == 0 || strcmp(handler, "IuMA") == 0 ||
        strcmp(handler, "ITEM_useBomb") == 0 || strcmp(handler, "IuBb") == 0 ||
        strcmp(handler, "ITEM_guildmon") == 0 || strcmp(handler, "IuGM") == 0) {
        return (uint32_t)owner->work_698 < 2u ? 1 : -1;
    }
    if (strcmp(handler, "IuBA") == 0) {
        if (binding->base == NULL || binding->base->encounter == NULL) return -1;
        return cg_character_pool_use_bomb_attack(connection->character_pool, owner->number, slot,
                                                    binding->base->encounter, binding->base->context);
    }
    if (strcmp(handler, "ITEM_useMystery") == 0 || strcmp(handler, "IuMs") == 0) {
        return item_activation_mystery(binding, owner, slot);
    }
    if (strcmp(handler, "ITEMBOX_usefunc") == 0 || strcmp(handler, "IBuf") == 0) return 1;
    if (strcmp(handler, "ITEMBOX_useKey") == 0 || strcmp(handler, "IBuK") == 0) {
        return item_activation_key(binding, owner, slot);
    }
    if (strcmp(handler, "ITEM_useMap") == 0 || strcmp(handler, "IuMp") == 0) {
        return item_activation_map(binding, owner, slot);
    }
    if (strcmp(handler, "ITEM_useShovel") == 0 || strcmp(handler, "IuSh") == 0) {
        return item_activation_shovel(binding, owner, slot);
    }
    if (strcmp(handler, "UseShowWindow") == 0 || strcmp(handler, "USWn") == 0) {
        cg_character_inventory_entry *display = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);

        return display == NULL || cg_character_item_show_window(&display->item, &owner->state) ? 1 : -1;
    }
    if (strcmp(handler, "ITEM_useWarp") == 0 || strcmp(handler, "IuWr") == 0) {
        return item_activation_warp(binding, owner, slot);
    }
    if (strcmp(handler, "ITEM_useProfileCard") == 0 || strcmp(handler, "IuPC") == 0) {
        return item_activation_profile_card(binding, owner, slot);
    }
    if (strcmp(handler, "ITEM_useMasterKey") == 0 || strcmp(handler, "IuMK") == 0) {
        return item_activation_master_key(binding, owner, slot);
    }
    if (strcmp(handler, "IuPE") == 0) return item_activation_periodic(binding, owner, slot);
    if (strcmp(handler, "ITEM_useTohelos") == 0 || strcmp(handler, "IuTh") == 0) {
        return item_activation_incense(binding, owner, slot, 0, 0);
    }
    if (strcmp(handler, "ITEM_useInverseTohelos") == 0 || strcmp(handler, "IuIT") == 0) {
        return item_activation_incense(binding, owner, slot, 1, 0);
    }
    if (strcmp(handler, "ITEM_useCashTohelos") == 0) return item_activation_incense(binding, owner, slot, 0, 1);
    if (strcmp(handler, "ITEM_useCashInTohelos") == 0) return item_activation_incense(binding, owner, slot, 1, 1);
    if (strcmp(handler, "ChangeItem") == 0 || strcmp(handler, "ChIt") == 0) {
        return item_activation_exchange(binding, owner, slot);
    }
    if (strcmp(handler, "ITEM_useLotteryGold") == 0 || strcmp(handler, "IuLG") == 0) {
        return item_activation_lottery(binding, owner, slot, 0);
    }
    if (strcmp(handler, "ITEM_useLotteryPet") == 0 || strcmp(handler, "IuLP") == 0) {
        return item_activation_lottery(binding, owner, slot, 1);
    }
    if (strcmp(handler, "ITEM_useLotteryItem") == 0 || strcmp(handler, "IuLI") == 0) {
        return item_activation_lottery(binding, owner, slot, 2);
    }
    if (strcmp(handler, "ITEM_useChangeImage") == 0) return item_activation_image(binding, owner, slot, 0);
    if (strcmp(handler, "ITEM_useMetamorphosis") == 0 || strcmp(handler, "IuCM") == 0) {
        return item_activation_image(binding, owner, slot, 1);
    }
    if (strcmp(handler, "ITEM_useChangeStatus") == 0 || strcmp(handler, "IuCS") == 0) {
        return item_activation_attributes(binding, owner, slot, 0);
    }
    if (strcmp(handler, "ITEM_useChangePetStatus") == 0 || strcmp(handler, "IuCP") == 0) {
        return item_activation_attributes(binding, owner, slot, 1);
    }
    if (strcmp(handler, "ITEM_useFame") == 0 || strcmp(handler, "IuFA") == 0) {
        return item_activation_fame(binding, owner, slot);
    }
    if (strcmp(handler, "ITEM_useSkillExpUp") == 0 || strcmp(handler, "IuSE") == 0) {
        return item_activation_skill_experience(binding, owner, slot);
    }
    if (strcmp(handler, "ITEM_useTimecard") == 0 || strcmp(handler, "IuFT") == 0) {
        return item_activation_timecard(binding, owner, slot);
    }
    if (strcmp(handler, "ITEM_useResetStatus") == 0 || strcmp(handler, "IuCA") == 0) {
        return item_activation_reset(binding, owner, slot);
    }
    if (strcmp(handler, "ITEM_useRecovery") != 0 && strcmp(handler, "IuRc") != 0) return 0;
    item = cg_character_pool_inventory_item(connection->character_pool, owner->number, 0, slot);
    if (item == NULL) return 1;
    text = item->item.strings[3];
    if (memchr(text, '\0', sizeof(item->item.strings[3])) == NULL) return -1;
    if (strstr(text, "LP") != NULL) return cg_login_network_send_item_targets(network, binding->slot, 1, -1) ? 1 : -1;
    if (strstr(text, "FP") == NULL && strstr(text, "CM") != NULL) {
        if (network->item_use == NULL) return -1;
        return cg_character_pool_use_field_item_direct(connection->character_pool, owner->number, slot,
                                                        target, binding->current_time, network->item_use) ? 1 : -1;
    }
    if (strstr(text, "FP") != NULL || strstr(text, "LO") != NULL ||
        strstr(text, "IJ") != NULL || strstr(text, "SS") != NULL) {
        return cg_login_network_send_item_targets(network, binding->slot, 2, -1) ? 1 : -1;
    }
    return 1;
}

static void item_activation_rejected(void *context, cg_character_runtime *owner,
                                        cg_character_item_activation_rejection reason)
{
    item_activation_notifications *binding = context;
    const cg_login_inventory_action_context *actions = binding->network->inventory_actions;
    const cg_localized_messages *messages = NULL;
    char packet[1024];
    size_t length;

    if (item_target_character(binding->network, binding->slot) != owner || owner != binding->owner ||
        binding->network->connections[binding->slot].session.serial != binding->serial) {
        binding->success = 0;
        return;
    }
    if (binding->base != NULL && binding->base->rejected != NULL) {
        binding->base->rejected(binding->base->context, owner, reason);
        return;
    }
    if (owner->work_4148 != 0) return;
    if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
        actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
    if (!cg_world_protocol_zd(cg_localized_message_get(messages,
                                reason == CG_CHARACTER_ITEM_ACTIVATION_UNIDENTIFIED ? 524 : 523),
                                packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->slot, packet, length)) binding->success = 0;
}

static void item_activation_titles(void *context, cg_character_runtime *owner)
{
    item_activation_notifications *binding = context;
    const cg_login_inventory_action_context *actions = binding->network->inventory_actions;
    cg_login_inventory_context inventory;

    if (item_target_character(binding->network, binding->slot) != owner || owner != binding->owner ||
        binding->network->connections[binding->slot].session.serial != binding->serial) {
        binding->success = 0;
        return;
    }
    if (binding->base != NULL && binding->base->check_titles != NULL) {
        binding->base->check_titles(binding->base->context, owner);
        return;
    }
    if (actions == NULL || actions->state == NULL || actions->state->inventory == NULL) {
        binding->success = 0;
        return;
    }
    inventory = *actions->state->inventory;
    inventory.current_time = (uint32_t)binding->current_time;
    if (!item_titles_updated(binding->network, owner, binding->slot, &inventory)) binding->success = 0;
}

static int receive_item_activation(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *owner;
    cg_character_item_activation_context activation = {0};
    item_activation_notifications notifications = {network, NULL, network->item_activation, slot, connection->session.serial, current_time[0], 1};
    cg_character_pool *pool = connection->character_pool;
    int32_t fields[4];
    char **parts;
    size_t size;
    size_t count;
    size_t i;
    int target = -1;
    int mode = -1;
    int physical;

    if (strncmp(packet, "Ak", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    if (owner->work_698 != 0 || (owner->other_flags & 0x40u) != 0) return 1;
    if (network->item_activation != NULL) activation = *network->item_activation;
    else {
        if (network->inventory_actions == NULL || network->inventory_actions->state == NULL ||
            network->inventory_actions->state->inventory == NULL) return 0;
        activation.maximum_items = network->inventory_actions->state->inventory->maximum_items;
    }
    notifications.owner = owner;
    activation.equip = item_activation_equip;
    activation.invoke = item_activation_invoke;
    activation.rejected = item_activation_rejected;
    activation.check_titles = item_activation_titles;
    activation.context = &notifications;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    for (i = 0; i < 4; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    free(parts);
    physical = fields[2] > 7 ? inventory_physical_slot(fields[2], owner->inventory_page) : fields[2];
    if (network->pet_actions != NULL && network->pet_actions->verify_position != NULL) {
        network->pet_actions->verify_position(network->pet_actions->position_context, owner, fields[0], fields[1]);
    } else if (network->walk_actions != NULL && network->walk_actions->queue != NULL) {
        cg_character_walk_queue_context queue = *network->walk_actions->queue;
        cg_character_walk_step_context step;
        cg_character_walk_effect_context effects;
        walk_riding_binding binding;

        bind_walk_riding(network, &queue, &step, &effects, &binding);
        queue.current_time[0] = current_time[0];
        queue.current_time[1] = current_time[1];
        if (queue.verify_position != NULL) queue.verify_position(queue.context, owner, fields[0], fields[1]);
        else if (!cg_character_pool_verify_walk(pool, owner->number, fields[0], fields[1], &queue)) return 0;
    } else return 0;
    if (fields[3] == 0) target = owner->number;
    else if ((uint32_t)fields[3] - 1u < 5u) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(pool, owner->number, 0, fields[3] - 1);

        if (pet == NULL) return 1;
        target = pet->number;
    } else if ((uint32_t)fields[3] - 6u < 5u) {
        cg_character_runtime *leader = owner->work_82c == 1 ? owner : cg_character_pool_get(pool, owner->party_members[0]);
        cg_character_runtime *member;

        if (leader == NULL) return 1;
        member = cg_character_pool_get(pool, leader->party_members[fields[3] - 6]);
        if (member == NULL) return 1;
        target = member->number;
    } else if ((uint32_t)fields[3] - 11u < 27u) mode = fields[3] - 11;
    else return 1;
    return cg_character_pool_activate_item(pool, owner->number, target, physical, mode, &activation) >= 0 && notifications.success;
}

static int receive_item_use(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    cg_character_item_use_context use;
    char **parts;
    int32_t fields[4];
    size_t size;
    size_t count;
    size_t i;
    int physical;

    if (strncmp(packet, "iVfo", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = item_target_character(network, slot);
    if (character == NULL) return 0;
    if (character->work_698 != 0) return 1;
    if (network->item_use == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    for (i = 0; i < 4; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    free(parts);
    if (network->pet_actions != NULL && network->pet_actions->verify_position != NULL) {
        network->pet_actions->verify_position(network->pet_actions->position_context, character, fields[0], fields[1]);
    } else if (network->walk_actions != NULL && network->walk_actions->queue != NULL) {
        cg_character_walk_queue_context queue = *network->walk_actions->queue;
        cg_character_walk_step_context step;
        cg_character_walk_effect_context effects;
        walk_riding_binding binding;

        bind_walk_riding(network, &queue, &step, &effects, &binding);

        queue.current_time[0] = current_time[0];
        queue.current_time[1] = current_time[1];
        if (queue.verify_position != NULL) {
            queue.verify_position(queue.context, character, fields[0], fields[1]);
        } else if (!cg_character_pool_verify_walk(connection->character_pool, character->number,
                                                    fields[0], fields[1], &queue)) return 0;
    } else {
        return 0;
    }
    physical = fields[2] > 7 ? inventory_physical_slot(fields[2], character->inventory_page) : fields[2];
    use = *network->item_use;
    if (use.targets == NULL) use.targets = network->target_actions;
    return cg_character_pool_use_field_item(connection->character_pool, character->number, physical,
                                            fields[3], current_time[0], &use);
}

typedef struct {
    cg_login_network *network;
    cg_character_runtime *owner;
    const cg_login_riding_context *configuration;
    int slot;
    int success;
} riding_notifications;

static void riding_effect(void *context, const cg_character_runtime *owner, int type,
                            const int32_t *values, size_t count)
{
    riding_notifications *notifications = context;

    (void)owner;
    if (count == 3) {
        if (!cg_login_network_broadcast_parameters(notifications->network,
                notifications->slot, type, 1, values)) notifications->success = 0;
    } else if (count == 1 && values != NULL) {
        if (!broadcast_player_event(notifications->network, notifications->slot,
                type, 1, 1, values[0], NULL)) notifications->success = 0;
    } else notifications->success = 0;
}

static void riding_owner_updated(void *context, uint32_t mask)
{
    riding_notifications *notifications = context;

    if (!cg_login_network_send_detail_mask(notifications->network, notifications->slot,
            (int32_t)mask)) notifications->success = 0;
}

static void riding_skill_owner_updated(void *context, cg_character_runtime *owner, uint32_t mask)
{
    riding_notifications *notifications = context;

    (void)owner;
    if (!cg_login_network_send_status_mask(notifications->network, notifications->slot,
            (int32_t)mask, notifications->configuration->status)) notifications->success = 0;
}

static void riding_pet_updated(void *context, int slot, uint32_t mask)
{
    riding_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;
    const cg_login_character_status_context *status = notifications->configuration->status;

    if (notifications->owner->work_4148 != 0) return;
    if (!cg_login_network_send_pet_status(notifications->network, notifications->slot,
            connection->session.serial, slot, (int32_t)mask, status->experience,
            status->use_custom_experience, status->maximum_level)) notifications->success = 0;
}

static void riding_injury_updated(void *context, cg_character_runtime *owner)
{
    riding_notifications *notifications = context;

    cg_login_network_character_injury(notifications->network, owner);
}

static void riding_party_updated(void *context, cg_character_runtime *owner)
{
    riding_notifications *notifications = context;

    cg_login_network_character_party(notifications->network, owner);
}

static void riding_appearance_updated(void *context, cg_character_runtime *owner)
{
    riding_notifications *notifications = context;

    if (!broadcast_entry_object(notifications->network, owner)) notifications->success = 0;
}

static void riding_recalculate(riding_notifications *notifications, cg_character_runtime *owner, int slot)
{
    cg_login_connection *connection = notifications->network->connections + notifications->slot;
    const cg_character_login_calculation_context *calculation = notifications->configuration->skill->calculation;
    const cg_character_skill_option_context *options;
    int result;

    if (calculation == NULL || cg_character_pool_get(connection->character_pool, owner->number) != owner) {
        notifications->success = 0;
        return;
    }
    options = calculation->riding_options;
    if (options == NULL) options = notifications->configuration->skill->mount->options;
    if (slot < 0) result = cg_character_pool_recalculate_login(connection->character_pool, owner->number, calculation);
    else result = cg_character_pool_recalculate_pet(connection->character_pool, owner->number, slot,
                    calculation->stats, calculation->suits, calculation->limits,
                    notifications->configuration->loyalty, options);
    if (!result) notifications->success = 0;
}

static void riding_mount_recalculate(void *context, cg_character_runtime *owner, int slot)
{
    riding_notifications *notifications = context;
    const cg_character_pet_mount_context *mount = notifications->configuration->skill->mount;

    if (mount->recalculate != NULL) mount->recalculate(mount->context, owner, slot);
    else riding_recalculate(notifications, owner, slot);
}

static void riding_dismount_recalculate(void *context, cg_character_runtime *owner, int slot)
{
    riding_notifications *notifications = context;
    const cg_character_pet_dismount_context *dismount = notifications->configuration->skill->dismount;

    if (dismount->recalculate != NULL) dismount->recalculate(dismount->context, owner, slot);
    else riding_recalculate(notifications, owner, slot);
}

static void riding_skill_updated(void *context, cg_character_runtime *owner, int slot, int32_t level)
{
    riding_notifications *notifications = context;
    const cg_character_pet_dismount_context *dismount = notifications->configuration->skill->dismount;
    const cg_login_riding_context *configuration = notifications->configuration;
    const cg_character_login_calculation_context *calculation = configuration->skill->calculation;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;
    cg_character_skill_experience_result changes;
    cg_world_skill_summary summary;
    char packet[8216];
    size_t length;

    if (dismount->skill_updated != NULL) {
        dismount->skill_updated(dismount->context, owner, slot, level);
        return;
    }
    if (calculation == NULL || configuration->skill_experience == NULL || slot < 0 ||
        (size_t)slot >= owner->skill_count || owner->skills == NULL ||
        !cg_character_skill_add_experience(&owner->state, owner->skills + slot, calculation->skills,
            calculation->jobs, configuration->skill_experience, level, &changes)) {
        notifications->success = 0;
        return;
    }
    if (changes.level_changed) {
        cg_world_skill_level *levels;
        cg_character_skill_view_context view = *configuration->skills;
        cg_character_skill_display_context display = *configuration->skill_display;
        size_t count;
        int result;
        int equipment;

        riding_recalculate(notifications, owner, -1);
        if (owner->skill_techs == NULL || owner->skill_tech_counts == NULL || owner->tech_limit > INT_MAX ||
            !cg_character_skill_techs(owner->skills + slot, calculation->skills, calculation->jobs,
                configuration->skills->techs, owner->state.integers[50], (int)owner->tech_limit,
                owner->skill_techs + (size_t)slot * owner->tech_limit, owner->tech_limit,
                owner->skill_tech_counts + slot)) notifications->success = 0;
        if (owner->work_4148 == 0) {
            if (!cg_login_network_send_status_mask(notifications->network, notifications->slot,
                    0x200000, configuration->status)) notifications->success = 0;
            if (!cg_login_network_send_detail_mask(notifications->network, notifications->slot, 0x800)) notifications->success = 0;
            view.level_limit = owner->level_limit;
            if (!cg_character_pool_riding_level(connection->character_pool, owner->number, calculation, &equipment)) {
                notifications->success = 0;
            } else {
                view.equipment_limit = equipment;
                display.active = owner->active_suits;
                display.count = owner->active_suit_count;
                display.client_kind = connection->session.client_kind;
                if (!cg_character_skill_levels(&owner->state, owner->skills + slot, &view, &display, &levels, &count)) {
                    notifications->success = 0;
                } else {
                    result = cg_world_protocol_skill(slot, levels, count, packet, sizeof(packet), &length);
                    free(levels);
                    if (!result || !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) notifications->success = 0;
                }
            }
        }
    }
    if (changes.refresh && owner->work_4148 == 0) {
        if (!cg_character_skill_summary_view(&owner->state, owner->skills + slot, calculation->skills,
                calculation->jobs, configuration->skill_experience, &summary)) notifications->success = 0;
        else {
            summary.slot = slot;
            if (!cg_world_protocol_skill_summary(&summary, 1, packet, sizeof(packet), &length) ||
                !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) notifications->success = 0;
        }
    }
}

static int riding_cost(void *context, cg_character_runtime *owner, int tech_id, int32_t *amount)
{
    riding_notifications *notifications = context;
    const cg_character_riding_skill_context *skill = notifications->configuration->skill;

    return skill->cost(skill->context, owner, tech_id, amount);
}

static void riding_rejected(void *context, cg_character_runtime *owner, cg_character_riding_rejection reason)
{
    riding_notifications *notifications = context;
    const cg_character_riding_skill_context *skill = notifications->configuration->skill;
    const char *message;
    char *packet;
    size_t size;
    size_t length;

    if (skill->rejected != NULL) {
        skill->rejected(skill->context, owner, reason);
        return;
    }
    if ((unsigned)reason >= 4u || owner->work_4148 != 0) return;
    message = notifications->configuration->rejection_messages[reason];
    if (message == NULL) message = "";
    size = strlen(message);
    if (size > (SIZE_MAX - 32) / 2) {
        notifications->success = 0;
        return;
    }
    size = size * 2 + 32;
    packet = malloc(size);
    if (packet == NULL) {
        notifications->success = 0;
        return;
    }
    if (!cg_world_protocol_zd(message, packet, size, &length) ||
        !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) notifications->success = 0;
    free(packet);
}

int cg_login_network_riding_extra_cost(void *context, cg_character_runtime *character)
{
    cg_login_network *network = context;
    int32_t previous;
    int active;
    char packet[128];
    size_t length;
    size_t slot;

    if (network == NULL || network->connections == NULL || network->riding == NULL || character == NULL) return 0;
    previous = character->fever_deadline;
    if (!cg_character_login_fever(&character->state, (uint32_t)network->current_time,
            network->riding->maximum_fever_hours, 0, &character->fever_deadline, &active)) return 0;
    if (active || previous == 0 || character->work_4148 != 0) return active;
    if (!cg_world_protocol_fever(character->state.integers[257], 0, packet, sizeof(packet), &length)) return 0;
    for (slot = 0; slot < network->count; ++slot) {
        if (item_target_character(network, (int)slot) == character) {
            cg_login_network_emit(network, (int)slot, packet, length);
            break;
        }
    }
    return 0;
}

int cg_login_network_dismount(void *context, cg_character_runtime *character)
{
    cg_login_network *network = context;
    const cg_character_riding_skill_context *configured;
    cg_character_pet_dismount_context dismount;
    riding_notifications notifications;
    size_t slot;

    if (character == NULL || !riding_dismount_ready(network)) return -1;
    configured = network->riding->skill;
    for (slot = 0; slot < network->count; ++slot) {
        cg_login_connection *connection = network->connections + slot;

        if (connection->socket_fd < 0 || item_target_character(network, (int)slot) != character) continue;
        notifications.network = network;
        notifications.owner = character;
        notifications.configuration = network->riding;
        notifications.slot = (int)slot;
        notifications.success = 1;
        dismount = *configured->dismount;
        dismount.context = &notifications;
        dismount.effect = riding_effect;
        dismount.owner_updated = riding_owner_updated;
        dismount.pet_updated = riding_pet_updated;
        dismount.recalculate = riding_dismount_recalculate;
        dismount.skill_updated = riding_skill_updated;
        if (cg_character_pool_dismount(connection->character_pool, character->number, &dismount) < 0 ||
            !notifications.success) return -1;
        return 1;
    }
    return -1;
}

void cg_login_network_character_dismount(void *context, cg_character_runtime *character)
{
    cg_login_network_dismount(context, character);
}

typedef struct {
    cg_login_network *network;
    cg_character_runtime *owner;
    int slot;
    int32_t serial;
    int success;
    int32_t current_time[2];
    int speed_block;
} recipe_result_binding;

static int recipe_result(void *context, cg_character_runtime *owner,
                            int32_t success, int32_t type, const char *details)
{
    recipe_result_binding *binding = context;

    if (owner != binding->owner || !cg_login_network_send_work_result(binding->network, binding->slot,
                                                                        binding->serial, success, type, details)) {
        binding->success = 0;
        return 0;
    }
    return 1;
}

static int recipe_too_fast(void *context, cg_character_runtime *owner)
{
    recipe_result_binding *binding = context;
    cg_login_connection *connection = binding->network->connections + binding->slot;
    cg_login_session *session = &connection->session;
    volatile double fraction;
    volatile double elapsed;
    int32_t minimum;

    if (owner != binding->owner || item_target_character(binding->network, binding->slot) != owner ||
        session->serial != binding->serial) return -1;
    if (owner->work_4148 != 0) return 0;
    fraction = (double)walk_signed_value((uint32_t)binding->current_time[1] - session->client_timing_microseconds) / 1000000.0;
    elapsed = fraction + (double)walk_signed_value((uint32_t)binding->current_time[0] - session->client_timing_seconds);
    minimum = walk_signed_value((uint32_t)session->client_timing_value - 3u);
    if (elapsed >= (double)minimum && session->client_timing_value != 0 && elapsed > 5.0) return 0;
    ++connection->errors;
    session->client_timing_value = 0;
    session->client_timing_seconds = 0;
    session->client_timing_microseconds = 0;
    connection->close_after_output = 1;
    if (binding->speed_block == 1) {
        if (owner->state.cdkey[0] != '\0' && binding->network->disable_account != NULL) {
            binding->network->disable_account(binding->network->disable_account_context, owner->state.cdkey);
        }
    }
    return 1;
}

static int gather_too_fast(void *context, cg_character_runtime *owner)
{
    recipe_result_binding *binding = context;
    cg_login_connection *connection = binding->network->connections + binding->slot;
    cg_login_session *session = &connection->session;
    volatile double fraction;
    volatile double elapsed;

    if (owner != binding->owner || item_target_character(binding->network, binding->slot) != owner ||
        session->serial != binding->serial) return -1;
    fraction = (double)walk_signed_value((uint32_t)binding->current_time[1] - session->gather_microseconds) / 1000000.0;
    elapsed = fraction + (double)walk_signed_value((uint32_t)binding->current_time[0] - session->gather_seconds);
    if (elapsed > 3.0) {
        session->gather_seconds = (uint32_t)binding->current_time[0];
        session->gather_microseconds = (uint32_t)binding->current_time[1];
        return 0;
    }
    ++connection->errors;
    connection->close_after_output = 1;
    if (binding->speed_block == 1 && owner->state.cdkey[0] != '\0' && binding->network->disable_account != NULL) {
        binding->network->disable_account(binding->network->disable_account_context, owner->state.cdkey);
    }
    return 1;
}

static int receive_client_timing(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_session *session = &network->connections[slot].session;
    char *value;
    char *end;
    char saved;
    int32_t duration;

    if (strncmp(packet, "IPy", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    value = packet + 3;
    if (*value == ' ' || *value == '\x17') ++value;
    end = value + strcspn(value, " \x17\r\n");
    saved = *end;
    *end = '\0';
    duration = cg_protocol_integer_decode(value);
    *end = saved;
    session->client_timing_value = duration < 0 ? 0 : duration;
    session->client_timing_seconds = (uint32_t)current_time[0];
    session->client_timing_microseconds = (uint32_t)current_time[1];
    return 1;
}

static int receive_skill(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    cg_character_skill_execution_context execution;
    cg_character_recipe_execution_context recipe;
    cg_character_recipe_prepare_context recipe_prepare;
    cg_character_recipe_production_context recipe_production;
    cg_character_recipe_completion_context recipe_completion;
    cg_character_judge_execution_context judge;
    cg_character_judge_prepare_context judge_prepare;
    cg_character_item_work_execution_context repair;
    cg_character_item_work_prepare_context repair_prepare;
    cg_character_item_work_execution_context mark;
    cg_character_item_work_prepare_context mark_prepare;
    cg_character_gather_execution_context gather;
    cg_character_item_work_execution_context gather_work;
    cg_character_item_work_prepare_context gather_prepare;
    recipe_result_binding gather_notifications = {network, NULL, slot, connection->session.serial, 1};
    recipe_result_binding mark_notifications = {network, NULL, slot, connection->session.serial, 1};
    recipe_result_binding repair_notifications = {network, NULL, slot, connection->session.serial, 1};
    recipe_result_binding recipe_notifications = {network, NULL, slot, connection->session.serial, 1};
    recipe_result_binding judge_notifications = {network, NULL, slot, connection->session.serial, 1};
    cg_character_suit_skill_context suits;
    cg_character_riding_skill_context riding;
    cg_character_pet_mount_context mount;
    cg_character_pet_dismount_context dismount;
    riding_notifications notifications = {network, NULL, network->riding, slot, 1};
    char **parts;
    char *argument;
    size_t size;
    size_t count;
    int skill_slot;
    int tech_slot;
    int target;
    int result;

    if (strncmp(packet, "sM", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = item_target_character(network, slot);
    if (character == NULL || network->skill_execution == NULL) return 0;
    execution = *network->skill_execution;
    if (execution.recipe != NULL) {
        if (execution.recipe->prepare == NULL || execution.recipe->production == NULL ||
            execution.recipe->completion == NULL) return 0;
        recipe = *execution.recipe;
        recipe_prepare = *recipe.prepare;
        recipe_production = *recipe.production;
        recipe_completion = *recipe.completion;
        recipe_notifications.owner = character;
        recipe_notifications.current_time[0] = current_time[0];
        recipe_notifications.current_time[1] = current_time[1];
        recipe_notifications.speed_block = recipe_prepare.speed_block;
        if (recipe_prepare.too_fast == NULL) {
            recipe_prepare.too_fast = recipe_too_fast;
            recipe_prepare.speed_context = &recipe_notifications;
        }
        recipe_prepare.current_time = (uint32_t)network->current_time;
        recipe_production.current_time = (uint32_t)network->current_time;
        recipe_completion.current_time = (uint32_t)network->current_time;
        recipe_completion.result = recipe_result;
        recipe_completion.result_context = &recipe_notifications;
        recipe.prepare = &recipe_prepare;
        recipe.production = &recipe_production;
        recipe.completion = &recipe_completion;
        execution.recipe = &recipe;
    }
    if (execution.judge != NULL) {
        if (execution.judge->prepare == NULL) return 0;
        judge = *execution.judge;
        judge_prepare = *judge.prepare;
        judge_notifications.owner = character;
        judge_notifications.current_time[0] = current_time[0];
        judge_notifications.current_time[1] = current_time[1];
        judge_notifications.speed_block = judge_prepare.speed_block;
        judge_prepare.current_time = (uint32_t)current_time[0];
        if (judge_prepare.too_fast == NULL) {
            judge_prepare.too_fast = recipe_too_fast;
            judge_prepare.speed_context = &judge_notifications;
        }
        judge.prepare = &judge_prepare;
        judge.result = recipe_result;
        judge.result_context = &judge_notifications;
        execution.judge = &judge;
    }
    if (execution.repair != NULL) {
        if (execution.repair->prepare == NULL) return 0;
        repair = *execution.repair;
        repair_prepare = *repair.prepare;
        repair_notifications.owner = character;
        repair_notifications.current_time[0] = current_time[0];
        repair_notifications.current_time[1] = current_time[1];
        repair_notifications.speed_block = repair_prepare.speed_block;
        repair_prepare.current_time = (uint32_t)current_time[0];
        if (repair_prepare.too_fast == NULL) {
            repair_prepare.too_fast = recipe_too_fast;
            repair_prepare.speed_context = &repair_notifications;
        }
        repair.prepare = &repair_prepare;
        repair.result = recipe_result;
        repair.result_context = &repair_notifications;
        execution.repair = &repair;
    }
    if (execution.mark != NULL) {
        if (execution.mark->prepare == NULL) return 0;
        mark = *execution.mark;
        mark_prepare = *mark.prepare;
        mark_notifications.owner = character;
        mark_prepare.current_time = (uint32_t)current_time[0];
        mark.prepare = &mark_prepare;
        mark.result = recipe_result;
        mark.result_context = &mark_notifications;
        execution.mark = &mark;
    }
    if (execution.gather != NULL) {
        if (execution.gather->work == NULL || execution.gather->work->prepare == NULL) return 0;
        gather = *execution.gather;
        gather_work = *gather.work;
        gather_prepare = *gather_work.prepare;
        gather_notifications.owner = character;
        gather_notifications.current_time[0] = current_time[0];
        gather_notifications.current_time[1] = current_time[1];
        gather_notifications.speed_block = gather_prepare.speed_block;
        gather_prepare.current_time = (uint32_t)current_time[0];
        if (gather.too_fast == NULL) {
            gather.too_fast = gather_too_fast;
            gather.speed_context = &gather_notifications;
        }
        gather_work.prepare = &gather_prepare;
        gather_work.result = recipe_result;
        gather_work.result_context = &gather_notifications;
        gather.work = &gather_work;
        execution.gather = &gather;
    }
    if (network->riding != NULL) {
        const cg_character_riding_skill_context *configured = network->riding->skill;

        if (configured == NULL || network->riding->status == NULL || configured->mount == NULL ||
            configured->dismount == NULL) return 0;
        if ((configured->mount->recalculate == NULL || configured->dismount->recalculate == NULL) &&
            (configured->calculation == NULL || network->riding->loyalty == NULL)) return 0;
        if (configured->dismount->skill_updated == NULL &&
            (configured->calculation == NULL || network->riding->skill_experience == NULL ||
             network->riding->skills == NULL || network->riding->skill_display == NULL)) return 0;
        notifications.owner = character;
        mount = *configured->mount;
        dismount = *configured->dismount;
        riding = *configured;
        mount.context = &notifications;
        mount.effect = riding_effect;
        mount.injury_updated = riding_injury_updated;
        mount.owner_updated = riding_owner_updated;
        mount.pet_updated = riding_pet_updated;
        mount.appearance_updated = riding_appearance_updated;
        mount.recalculate = riding_mount_recalculate;
        dismount.context = &notifications;
        dismount.effect = riding_effect;
        dismount.owner_updated = riding_owner_updated;
        dismount.pet_updated = riding_pet_updated;
        dismount.recalculate = riding_dismount_recalculate;
        dismount.skill_updated = riding_skill_updated;
        riding.context = &notifications;
        riding.mount = &mount;
        riding.dismount = &dismount;
        riding.cost = configured->cost == NULL ? NULL : riding_cost;
        riding.rejected = riding_rejected;
        riding.owner_updated = riding_skill_owner_updated;
        riding.party_updated = riding_party_updated;
        execution.riding = &riding;
        if (execution.suits != NULL) {
            suits = *execution.suits;
            suits.riding = &riding;
            execution.suits = &suits;
        }
    }
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    argument = malloc(size + 1);
    if (parts == NULL || argument == NULL) {
        free(parts);
        free(argument);
        return 0;
    }
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        free(argument);
        return 0;
    }
    skill_slot = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    tech_slot = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    target = cg_protocol_integer_decode(count > 3 ? parts[3] : NULL);
    result = cg_protocol_string_decode(count > 4 ? parts[4] : "", argument, size + 1);
    if (result) result = cg_character_pool_execute_skill(connection->character_pool, character->number,
                            skill_slot, tech_slot, target, argument, &execution) >= 0;
    free(parts);
    free(argument);
    return result && notifications.success && recipe_notifications.success &&
                judge_notifications.success && repair_notifications.success && mark_notifications.success &&
                gather_notifications.success;
}

static int receive_client_flags(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    char **parts;
    char response[64];
    size_t size;
    size_t count;
    size_t length;
    int32_t flags;

    if (strncmp(packet, "dcMv", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = item_target_character(network, slot);
    if (character == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    flags = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    return cg_character_login_set_client_flags(&character->state, (uint32_t)flags) &&
                cg_world_protocol_entry_flags(flags, response, sizeof(response), &length) &&
                cg_login_network_emit(network, slot, response, length);
}

static int receive_trade_targets(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    int invite = strncmp(packet, "QeuC", 4) == 0;
    int offer = strncmp(packet, "aiAb", 4) == 0;
    int cancel = strncmp(packet, "suI", 3) == 0;
    int confirm = strncmp(packet, "OU", 2) == 0;
    size_t prefix = confirm ? 2 : invite || offer ? 4 : 3;
    char **parts;
    size_t size;
    size_t count;
    int32_t index;

    if ((!invite && !offer && !cancel && !confirm && strncmp(packet, "ixH", 3) != 0) ||
        (packet[prefix] != '\0' && packet[prefix] != ' ' && packet[prefix] != '\x17' &&
         packet[prefix] != '\r' && packet[prefix] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    if (cancel) return cg_login_network_cancel_trade(network, slot);
    if (!invite && !offer && !confirm) return cg_login_network_send_trade_targets(network, slot);
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    if (offer) {
        char *items = malloc(size + 1);
        char *pets = malloc(size + 1);
        int result = items != NULL && pets != NULL &&
                        cg_protocol_string_decode(count > 1 ? parts[1] : "", items, size + 1) &&
                        cg_protocol_string_decode(count > 2 ? parts[2] : "", pets, size + 1);

        if (result) result = cg_login_network_trade_offer(network, slot, items, pets,
                                        cg_protocol_integer_decode(count > 3 ? parts[3] : NULL));
        free(items);
        free(pets);
        free(parts);
        return result;
    }
    index = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    if (confirm) return cg_login_network_confirm_trade(network, slot, index);
    return cg_login_network_request_trade(network, slot, index);
}

static int receive_item_targets(cg_login_network *network, int slot, char *packet)
{
    static const char *commands[] = {"iET", "McVa", "as", "mjCv"};
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    char **parts;
    size_t size;
    size_t count;
    int32_t argument;
    int command;
    int type = -1;

    for (command = 0; command < 4; ++command) {
        size_t length = strlen(commands[command]);

        if (strncmp(packet, commands[command], length) == 0 &&
            (packet[length] == '\0' || packet[length] == ' ' || packet[length] == '\x17' ||
             packet[length] == '\r' || packet[length] == '\n')) break;
    }
    if (command == 4) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = item_target_character(network, slot);
    if (character == NULL) return 0;
    if (character->work_4148 != 0) return 1;
    if (command == 2) return cg_login_network_send_item_targets(network, slot, 1, -1);
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    argument = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    if (command == 0) {
        if (argument >= 0 && (size_t)argument < character->skill_count && character->skills != NULL) {
            int id = character->skills[argument].id;

            if (id >= 0) {
                int index;

                if (network->target_skills == NULL) return 0;
                index = cg_skill_find_index(network->target_skills, id);
                if (index >= 0) type = network->target_skills->entries[index].fields[0];
            }
        }
        return cg_login_network_send_item_targets(network, slot, 0, type);
    }
    return cg_login_network_send_item_target(network, slot, argument, command == 1 ? 0 : 1);
}

typedef struct {
    cg_login_network *network;
    cg_character_pool *pool;
    cg_character_runtime *owner;
    const cg_login_inventory_action_context *actions;
    cg_item_pet_equipment_context base;
    cg_login_inventory_context inventory;
    int slot;
    int success;
} pet_equipment_notifications;

static int pet_equipment_slot(pet_equipment_notifications *notifications, int number)
{
    int slot;

    for (slot = 0; slot < 5; ++slot) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(
            notifications->network->connections[notifications->slot].character_pool,
            notifications->owner->number, 0, slot);

        if (pet != NULL && pet->number == number) return slot;
    }
    return -1;
}

static int pet_equipment_type_flags(void *context, int type)
{
    pet_equipment_notifications *notifications = context;

    return notifications->base.type_flags(notifications->base.context, type);
}

static int pet_equipment_attach(void *context, int owner, int item)
{
    pet_equipment_notifications *notifications = context;

    return notifications->base.attach(notifications->base.context, owner, item);
}

static void pet_equipment_detach(void *context, int owner, int item)
{
    pet_equipment_notifications *notifications = context;

    notifications->base.detach(notifications->base.context, owner, item);
}

static void pet_equipment_rejected(void *context, int no_space)
{
    pet_equipment_notifications *notifications = context;
    const cg_localized_messages *messages;
    char packet[1024];
    size_t length;

    if (notifications->base.rejected != NULL) {
        notifications->base.rejected(notifications->base.context, no_space);
        return;
    }
    if (notifications->owner->work_4148 != 0) return;
    messages = notifications->network->pet_actions == NULL ? NULL : notifications->network->pet_actions->messages;
    if (!cg_world_protocol_zd(cg_localized_message_get(messages, no_space ? 509 : 516),
                                packet, sizeof(packet), &length) ||
        !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) notifications->success = 0;
}

static void pet_equipment_recalculate(void *context, int number)
{
    pet_equipment_notifications *notifications = context;
    const cg_login_selection_context *selection;
    int pet_slot;

    if (notifications->base.recalculate != NULL) {
        notifications->base.recalculate(notifications->base.context, number);
        return;
    }
    selection = notifications->actions->selection;
    pet_slot = pet_equipment_slot(notifications, number);
    if (pet_slot < 0 || !cg_character_pool_recalculate_pet(notifications->pool, notifications->owner->number,
            pet_slot, selection->calculation->stats, selection->calculation->suits,
            selection->calculation->limits, selection->loyalty, selection->calculation->riding_options) ||
        !cg_character_pet_prepare_head_covers(cg_character_pool_pet(notifications->pool,
                notifications->owner->number, 0, pet_slot),
                selection->head_covers, selection->head_gear, selection->head_mode)) {
        notifications->success = 0;
    }
}

static void pet_equipment_updated(void *context, int number, int item_slot)
{
    pet_equipment_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;
    int pet_slot;

    if (notifications->base.updated != NULL) {
        notifications->base.updated(notifications->base.context, number, item_slot);
        return;
    }
    if (notifications->owner->work_4148 != 0) return;
    if (number == notifications->owner->number) {
        if (!cg_login_network_send_inventory(notifications->network, notifications->slot,
                connection->session.serial, &item_slot, 1, &notifications->inventory)) notifications->success = 0;
        return;
    }
    pet_slot = pet_equipment_slot(notifications, number);
    if (pet_slot < 0 || !cg_login_network_send_pet_inventory(notifications->network, notifications->slot,
            connection->session.serial, pet_slot, item_slot, &notifications->inventory)) notifications->success = 0;
}

static void pet_equipment_pet_updated(void *context, int pet_slot)
{
    pet_equipment_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;
    const cg_login_entry_state_context *state;

    if (notifications->base.pet_updated != NULL) {
        notifications->base.pet_updated(notifications->base.context, pet_slot);
        return;
    }
    if (notifications->owner->work_4148 != 0) return;
    state = notifications->actions->state;
    if (!cg_login_network_send_pet_status(notifications->network, notifications->slot,
            connection->session.serial, pet_slot, -1, state->status->experience,
            state->status->use_custom_experience, state->status->maximum_level)) notifications->success = 0;
    if (!cg_login_network_send_pet_details(notifications->network, notifications->slot,
            connection->session.serial, pet_slot, -1)) notifications->success = 0;
}

static int prepare_pet_equipment_notifications(pet_equipment_notifications *notifications,
                                                cg_item_pet_equipment_context *movement,
                                                uint32_t current_time)
{
    const cg_login_inventory_action_context *actions = notifications->network->inventory_actions;

    if (movement->recalculate == NULL && (actions == NULL || actions->selection == NULL ||
        actions->selection->calculation == NULL || actions->selection->loyalty == NULL)) return 0;
    if (movement->updated == NULL && (actions == NULL || actions->state == NULL ||
        actions->state->inventory == NULL || actions->state->inventory->maximum_items < 1)) return 0;
    if (movement->pet_updated == NULL && (actions == NULL || actions->state == NULL ||
        actions->state->status == NULL)) return 0;
    notifications->actions = actions;
    notifications->base = *movement;
    notifications->success = 1;
    if (movement->updated == NULL) {
        notifications->inventory = *actions->state->inventory;
        notifications->inventory.current_time = current_time;
    }
    movement->type_flags = movement->type_flags == NULL ? NULL : pet_equipment_type_flags;
    movement->attach = movement->attach == NULL ? NULL : pet_equipment_attach;
    movement->detach = movement->detach == NULL ? NULL : pet_equipment_detach;
    movement->rejected = pet_equipment_rejected;
    movement->recalculate = pet_equipment_recalculate;
    movement->updated = pet_equipment_updated;
    movement->pet_updated = pet_equipment_pet_updated;
    movement->context = notifications;
    return 1;
}

static int receive_pet_equipment(cg_login_network *network, int slot, char *packet, uint32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    const cg_login_pet_equipment_binding *binding = network->pet_equipment;
    cg_character_runtime *character;
    cg_item_pool *items = NULL;
    cg_item_equipment_owner owners[6] = {0};
    cg_item_pet_equipment_context movement = {0};
    pet_equipment_notifications notifications = {0};
    char **parts;
    int32_t fields[4];
    size_t size;
    size_t count;
    size_t i;
    int changed;

    if (strncmp(packet, "Cpa", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) {
        connection->session.closing = 1;
        return 1;
    }
    if (binding == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    for (i = 0; i < 4; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    free(parts);
    if (fields[0] == 0 && fields[1] > 7) fields[1] = inventory_physical_slot(fields[1], character->inventory_page);
    if (fields[2] == 0 && fields[3] > 7) fields[3] = inventory_physical_slot(fields[3], character->inventory_page);
    for (i = 0; i < 6; ++i) owners[i].number = -1;
    if (binding->configure != NULL) {
        if (!binding->configure(binding->context, character, current_time, &items, owners, &movement)) return 0;
    } else {
        movement = binding->movement;
        if (!cg_character_pool_pet_equipment_storage(connection->character_pool, character->number,
                                                        &items, owners)) return 0;
    }
    if (items == NULL || movement.maximum_items < 1) return 0;
    notifications.network = network;
    notifications.pool = connection->character_pool;
    notifications.owner = character;
    notifications.slot = slot;
    if (!prepare_pet_equipment_notifications(&notifications, &movement, current_time)) return 0;
    changed = cg_item_pool_move_pet_equipment(items, owners, fields[0], fields[1], fields[2], fields[3], &movement);
    if (changed < 0) connection->session.closing = 1;
    return notifications.success;
}

static int receive_inventory(cg_login_network *network, int slot, char *packet, uint32_t current_time)
{
    static const char *commands[] = {"yi", "SWITM", "SWITMP", "SWITMP2", "SWITMM"};
    cg_login_connection *connection = network->connections + slot;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_login_selection_context *selection;
    const cg_login_entry_state_context *state;
    cg_character_runtime *character;
    cg_character_inventory_move_context movement = {0};
    cg_character_inventory_move_result result;
    inventory_notifications notifications;
    int32_t fields[4];
    char **parts;
    size_t size;
    size_t count;
    size_t i;
    int command;
    int source;
    int destination;
    int source_page;
    int destination_page;
    int changed;
    int32_t quantity = -1;

    for (command = 0; command < 5; ++command) {
        size_t length = strlen(commands[command]);

        if (strncmp(packet, commands[command], length) == 0 &&
            (packet[length] == '\0' || packet[length] == ' ' || packet[length] == '\x17' ||
             packet[length] == '\r' || packet[length] == '\n')) break;
    }
    if (command == 5) return -1;
    if (command == 4) return 1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (command == 0 && character->work_698 != 0) return 1;
    if (actions == NULL || actions->selection == NULL || actions->state == NULL ||
        actions->extra_pages < 0 || actions->extra_pages > 4 || character->inventory == NULL) return 0;
    selection = actions->selection;
    state = actions->state;
    if (selection->calculation == NULL || state->inventory == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    for (i = 0; i < 4; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    free(parts);
    notifications.network = network;
    notifications.connection = connection;
    notifications.character = character;
    notifications.actions = actions;
    notifications.inventory = *state->inventory;
    notifications.inventory.current_time = current_time;
    notifications.slot = slot;
    notifications.success = 1;
    notifications.image = character->state.integers[1];
    memcpy(notifications.head_effects, character->head_effects, sizeof(notifications.head_effects));
    if (command == 1) {
        int slots[20];
        int page = fields[0];

        if (page > actions->extra_pages) page = actions->extra_pages;
        if (page < 0) page = 0;
        if (page == character->inventory_page) return 1;
        character->inventory_page = page;
        for (i = 0; i < 20; ++i) slots[i] = page * 20 + 8 + (int)i;
        return character->work_4148 != 0 || cg_login_network_send_inventory(network, slot,
                    connection->session.serial, slots, 20, &notifications.inventory);
    }
    if (state->status == NULL || state->skills == NULL || state->skill_display == NULL ||
        selection->loyalty == NULL || !character->pets_loaded) return 0;
    if (command == 0) {
        source = fields[0];
        destination = fields[1];
        quantity = fields[2];
        if (source > 7) source = inventory_physical_slot(source, character->inventory_page);
        if (destination > 7) destination = inventory_physical_slot(destination, character->inventory_page);
    } else {
        source_page = command == 2 ? character->inventory_page : fields[0];
        source = command == 2 ? fields[0] : fields[1];
        destination_page = command == 2 ? fields[1] : fields[2];
        destination = command == 2 ? fields[2] : fields[3];
        if (source_page < 0 || source_page > actions->extra_pages || source < 0) return 1;
        if (destination_page > actions->extra_pages) destination_page = actions->extra_pages;
        if (destination_page < 0) destination_page = 0;
        if (destination < 0) {
            for (destination = 8; destination < 28; ++destination) {
                int physical = inventory_physical_slot(destination, destination_page);

                if ((size_t)physical < character->inventory_count &&
                    cg_character_pool_inventory_number(connection->character_pool, character->number, 0, physical) < 0) break;
            }
            if (destination == 28) return 1;
        }
        if (source > 7) source = inventory_physical_slot(source, source_page);
        destination = inventory_physical_slot(destination, destination_page);
    }
    if (actions->movement != NULL) movement = *actions->movement;
    movement.moved = inventory_moved;
    movement.updated = inventory_updated;
    movement.equipment_prepared = inventory_equipment_prepared;
    movement.equipment_changed = inventory_equipment_changed;
    movement.rejected = inventory_rejected;
    movement.riding_level_changed = inventory_riding_level_changed;
    movement.appearance_updated = inventory_appearance_updated;
    movement.dismount = riding_dismount_ready(network) ||
                        (network->pet_actions != NULL && network->pet_actions->dismount != NULL) ?
                            inventory_dismount : NULL;
    movement.notification_context = &notifications;
    changed = cg_character_pool_move_inventory(connection->character_pool, connection->character_number,
                source, destination, quantity, &movement, selection->calculation, selection->loyalty, &result);
    if (changed < 0) return 0;
    if (changed > 0 && command != 0) {
        int slots[2] = {source, destination};

        if (character->work_4148 == 0 && !cg_login_network_send_inventory(network, slot,
                connection->session.serial, slots, 2, &notifications.inventory)) notifications.success = 0;
    }
    if (changed > 0 && (result.operations & 3u) != 0 && character->work_4148 == 0) {
        int pet;

        if (!cg_login_network_send_status(network, slot, connection->session.serial,
                                            0x7bf1ffe, -1, state->status)) return 0;
        if (character->work_698 == 0) {
            for (pet = 0; pet < 5; ++pet) {
                if (cg_character_pool_pet(connection->character_pool, character->number, 0, pet) == NULL) continue;
                if (!cg_login_network_send_pet_status(network, slot, connection->session.serial, pet, -1,
                        state->status->experience, state->status->use_custom_experience,
                        state->status->maximum_level)) return 0;
            }
        }
    }
    return notifications.success;
}

static int bank_carried_item_move(cg_login_network *network, int slot, int source, int destination,
                                    int32_t quantity, uint32_t current_time)
{
    cg_character_runtime *character = item_target_character(network, slot);
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_login_selection_context *selection;
    const cg_login_entry_state_context *state;
    cg_character_inventory_move_context movement = {0};
    cg_character_inventory_move_result result;
    inventory_notifications notifications;
    cg_login_connection *connection = network->connections + slot;
    int changed;
    int pet;

    if (character == NULL || actions == NULL || actions->selection == NULL || actions->state == NULL) return -1;
    if (character->work_698 != 0) return 0;
    selection = actions->selection;
    state = actions->state;
    if (selection->calculation == NULL || selection->loyalty == NULL || state->inventory == NULL ||
        state->status == NULL || state->skills == NULL || state->skill_display == NULL || !character->pets_loaded) return -1;
    notifications.network = network;
    notifications.connection = connection;
    notifications.character = character;
    notifications.actions = actions;
    notifications.inventory = *state->inventory;
    notifications.inventory.current_time = current_time;
    notifications.slot = slot;
    notifications.success = 1;
    notifications.image = character->state.integers[1];
    memcpy(notifications.head_effects, character->head_effects, sizeof(notifications.head_effects));
    if (actions->movement != NULL) movement = *actions->movement;
    movement.moved = inventory_moved;
    movement.updated = inventory_updated;
    movement.equipment_prepared = inventory_equipment_prepared;
    movement.equipment_changed = inventory_equipment_changed;
    movement.rejected = inventory_rejected;
    movement.riding_level_changed = inventory_riding_level_changed;
    movement.appearance_updated = inventory_appearance_updated;
    movement.dismount = riding_dismount_ready(network) ||
                        (network->pet_actions != NULL && network->pet_actions->dismount != NULL) ?
                            inventory_dismount : NULL;
    movement.notification_context = &notifications;
    changed = cg_character_pool_move_inventory(connection->character_pool, character->number,
                source, destination, quantity, &movement, selection->calculation, selection->loyalty, &result);
    if (changed <= 0) return changed;
    if ((result.operations & 3u) != 0 && character->work_4148 == 0) {
        if (!cg_login_network_send_status(network, slot, connection->session.serial,
                0x7bf1ffe, -1, state->status)) return -1;
        if (character->work_698 == 0) {
            for (pet = 0; pet < 5; ++pet) {
                if (cg_character_pool_pet(connection->character_pool, character->number, 0, pet) == NULL) continue;
                if (!cg_login_network_send_pet_status(network, slot, connection->session.serial, pet, -1,
                        state->status->experience, state->status->use_custom_experience,
                        state->status->maximum_level)) return -1;
            }
        }
    }
    return notifications.success ? 1 : -1;
}

typedef struct {
    cg_login_network *network;
    cg_character_runtime *character;
    const cg_character_pet_state_context *base;
    int slot;
    int success;
} pet_state_notifications;

static void pet_state_reference_removed(void *context, int pet_slot)
{
    pet_state_notifications *notifications = context;
    cg_login_network *network = notifications->network;
    int slot = notifications->slot;
    int32_t serial = network->connections[slot].session.serial;

    if (!cg_login_network_send_pet_status(network, slot, serial, pet_slot, -1, NULL, 0, 0)) notifications->success = 0;
    if (!cg_login_network_send_pet_details(network, slot, serial, pet_slot, -1)) notifications->success = 0;
}

static void pet_state_updated(void *context, int pet_slot)
{
    pet_state_notifications *notifications = context;
    const cg_character_pet_slot *pet;
    cg_world_pet_status status = {0};
    char packet[128];
    size_t length;

    pet = cg_character_pool_pet(
        notifications->network->connections[notifications->slot].character_pool,
        notifications->character->number, 0, pet_slot);

    status.numbers[21] = pet == NULL ? 0 : pet->pet.fields[70];
    if (notifications->character->work_4148 == 0 &&
        (!cg_world_protocol_pet_status(pet_slot, &status, 0x1000000, packet, sizeof(packet), &length) ||
         !cg_login_network_emit(notifications->network, notifications->slot, packet, length))) notifications->success = 0;
    if (notifications->base->pet_updated != NULL) {
        notifications->base->pet_updated(notifications->base->notification_context, pet_slot);
    }
}

static void pet_state_owner_updated(void *context)
{
    pet_state_notifications *notifications = context;

    if (notifications->network->world != NULL &&
        !broadcast_entry_object(notifications->network, notifications->character)) notifications->success = 0;
    if (notifications->base->owner_updated != NULL) {
        notifications->base->owner_updated(notifications->base->notification_context);
    }
}

static void pet_state_object_added(void *context, const cg_map_object *object)
{
    pet_state_notifications *notifications = context;

    if (notifications->base->object_added != NULL) {
        notifications->base->object_added(notifications->base->notification_context, object);
    } else if (!broadcast_map_object(notifications->network, &notifications->character->state, object)) {
        notifications->success = 0;
    }
}

static void pet_state_object_removed(void *context, const cg_map_object *object)
{
    pet_state_notifications *notifications = context;

    if (notifications->base->object_removed != NULL) {
        notifications->base->object_removed(notifications->base->notification_context, object);
    } else if (object == NULL) {
        notifications->success = 0;
    } else {
        cg_login_network_pet_mail_removed(notifications->network, object);
    }
}

static void pet_state_display_updated(void *context, int pet_slot)
{
    pet_state_notifications *notifications = context;

    if (notifications->base->display_updated != NULL) {
        notifications->base->display_updated(notifications->base->notification_context, pet_slot);
    } else {
        broadcast_display_pet_injury(notifications->network,
            notifications->network->connections[notifications->slot].character_pool, notifications->character);
    }
}

static int receive_pet_states(cg_login_network *network, int slot, char *packet, uint32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    const cg_character_pet_state_context *base;
    cg_character_pet_state_context current;
    cg_character_pet_state_plan plan;
    pet_state_notifications notifications = {0};
    char **parts;
    int32_t states[5];
    int detached;
    size_t size;
    size_t count;
    size_t i;

    if (strncmp(packet, "LKQy", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->pets_loaded ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (character->work_698 != 0) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    for (i = 0; i < 5; ++i) states[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    free(parts);
    notifications.network = network;
    notifications.character = character;
    notifications.slot = slot;
    notifications.success = 1;
    detached = cg_character_pool_reconcile_pet_owners(connection->character_pool, character->number,
                                                        pet_state_reference_removed, &notifications);
    if (detached < 0) return 0;
    if (detached != 0) return notifications.success;
    if (cg_character_pool_prepare_pet_states(connection->character_pool, character->number, states, &plan) != 1) return 1;
    if (network->pet_actions == NULL || network->pet_actions->states == NULL) return 0;
    base = network->pet_actions->states;
    for (i = 0; i < 5; ++i) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(connection->character_pool,
                                                                    character->number, 0, (int)i);

        if (pet == NULL) continue;
        if (plan.states[i] == 3 && pet->pet.fields[70] != 3 && base->object_added == NULL &&
            (network->world == NULL || network->world->objects == NULL ||
             network->world->object_display == NULL)) return 0;
        if (pet->pet.fields[70] == 3 && plan.states[i] != 3 && base->object_removed == NULL &&
            (network->world == NULL || network->world->objects == NULL)) return 0;
        if (plan.states[i] == 3 && pet->pet.fields[70] != 3 &&
            (base->maps == NULL || (base->pet_number == NULL && pet->number < 0))) return 0;
    }
    if (plan.display_slot >= 0 && plan.display_slot != character->display_pet &&
        character->work_82c == 0 && character->work_4148 == 0 && base->display_updated == NULL &&
        (character->other_flags & (1u << 6)) == 0 &&
        (network->world == NULL || network->world->objects == NULL)) return 0;
    notifications.network = network;
    notifications.character = character;
    notifications.base = base;
    notifications.slot = slot;
    notifications.success = 1;
    current = *base;
    current.current_time = current_time;
    current.pet_updated = pet_state_updated;
    current.owner_updated = pet_state_owner_updated;
    current.object_added = pet_state_object_added;
    current.object_removed = pet_state_object_removed;
    current.display_updated = pet_state_display_updated;
    current.notification_context = &notifications;
    cg_character_pool_set_pet_states(connection->character_pool, connection->character_number, states, &current);
    return notifications.success;
}

typedef struct {
    cg_login_network *network;
    int slot;
    int32_t serial;
    cg_login_inventory_context inventory;
    int success;
} pet_swap_notifications;

static void pet_swap_updated(void *context, int pet_slot)
{
    pet_swap_notifications *notifications = context;
    cg_login_network *network = notifications->network;
    const cg_login_pet_action_context *actions = network->pet_actions;
    int slot = notifications->slot;
    int32_t serial = notifications->serial;
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character = cg_character_pool_get(connection->character_pool,
                                                            connection->character_number);
    int item;

    if (!cg_login_network_send_pet_status(network, slot, serial, pet_slot, -1,
            actions->status->experience, actions->status->use_custom_experience,
            actions->status->maximum_level)) notifications->success = 0;
    if (!cg_login_network_send_pet_details(network, slot, serial, pet_slot, -1)) notifications->success = 0;
    if (!cg_login_network_send_pet_skills(network, slot, serial, pet_slot, actions->skills)) notifications->success = 0;
    if (!cg_login_network_send_pet_points(network, slot, serial, pet_slot, 1)) notifications->success = 0;
    if (character->work_4148 == 0 && cg_character_pool_pet(connection->character_pool,
            character->number, 0, pet_slot) != NULL) {
        for (item = 0; item < 5; ++item) {
            if (!cg_login_network_send_pet_inventory(network, slot, serial, pet_slot, item,
                                                        &notifications->inventory)) notifications->success = 0;
        }
    }
}

typedef struct {
    cg_login_network *network;
    cg_character_runtime *owner;
    const cg_login_bank_pet_context *configuration;
    cg_login_inventory_context inventory;
    int slot;
    int32_t object;
    int carried_swap;
    int success;
} bank_pet_notifications;

static int bank_pet_dismount(void *context, cg_character_runtime *owner)
{
    bank_pet_notifications *notifications = context;
    const cg_character_bank_pet_context *base = notifications->configuration->movement;

    if (base->dismount != NULL) return base->dismount(base->context, owner);
    if (notifications->network->pet_actions != NULL && notifications->network->pet_actions->dismount != NULL) {
        return cg_character_pool_dismount(notifications->network->connections[notifications->slot].character_pool,
                    owner->number, notifications->network->pet_actions->dismount);
    }
    return cg_login_network_dismount(notifications->network, owner);
}

static void bank_pet_appearance_updated(void *context, cg_character_runtime *owner)
{
    bank_pet_notifications *notifications = context;
    const cg_character_bank_pet_context *base = notifications->configuration->movement;

    if (notifications->network->world != NULL && !broadcast_entry_object(notifications->network, owner)) notifications->success = 0;
    if (base->appearance_updated != NULL) base->appearance_updated(base->context, owner);
}

static void bank_pet_object_removed(void *context, const cg_map_object *object)
{
    bank_pet_notifications *notifications = context;
    const cg_character_bank_pet_context *base = notifications->configuration->movement;

    if (base->object_removed != NULL) base->object_removed(base->context, object);
    else if (object == NULL) notifications->success = 0;
    else cg_login_network_pet_mail_removed(notifications->network, object);
}

static void bank_pet_field_updated(void *context, int pet_slot)
{
    bank_pet_notifications *notifications = context;
    const cg_character_bank_pet_context *base = notifications->configuration->movement;
    const cg_login_character_status_context *status = notifications->configuration->status;
    int32_t serial = notifications->network->connections[notifications->slot].session.serial;

    if (!cg_login_network_send_pet_status(notifications->network, notifications->slot, serial,
            pet_slot, 0x1000000, status->experience, status->use_custom_experience,
            status->maximum_level)) notifications->success = 0;
    if (base->field_updated != NULL) base->field_updated(base->context, pet_slot);
}

static void bank_pet_recalculate(void *context, cg_character_runtime *owner)
{
    bank_pet_notifications *notifications = context;
    const cg_character_bank_pet_context *base = notifications->configuration->movement;

    base->recalculate(base->context, owner);
}

static void bank_pet_owner_updated(void *context, cg_character_runtime *owner, uint32_t mask)
{
    bank_pet_notifications *notifications = context;
    const cg_character_bank_pet_context *base = notifications->configuration->movement;

    if (!cg_login_network_send_status_mask(notifications->network, notifications->slot,
            (int32_t)mask, notifications->configuration->status)) notifications->success = 0;
    if (base->owner_updated != NULL) base->owner_updated(base->context, owner, mask);
}

static void bank_pet_carried_updated(void *context, int pet_slot)
{
    bank_pet_notifications *notifications = context;
    const cg_login_bank_pet_context *configuration = notifications->configuration;
    const cg_character_bank_pet_context *base = configuration->movement;
    cg_login_network *network = notifications->network;
    int slot = notifications->slot;
    int32_t serial = network->connections[slot].session.serial;
    int item;

    if (!cg_login_network_send_pet_status(network, slot, serial, pet_slot, -1,
            configuration->status->experience, configuration->status->use_custom_experience,
            configuration->status->maximum_level)) notifications->success = 0;
    if (!cg_login_network_send_pet_details(network, slot, serial, pet_slot, -1)) notifications->success = 0;
    if (notifications->carried_swap &&
        !cg_login_network_send_pet_skills(network, slot, serial, pet_slot, configuration->skills)) notifications->success = 0;
    if (!cg_login_network_send_pet_points(network, slot, serial, pet_slot, 1)) notifications->success = 0;
    if (!notifications->carried_swap &&
        !cg_login_network_send_pet_skills(network, slot, serial, pet_slot, configuration->skills)) notifications->success = 0;
    if (notifications->owner->work_4148 == 0 && cg_character_pool_pet(network->connections[slot].character_pool,
            notifications->owner->number, 0, pet_slot) != NULL) {
        for (item = 0; item < 5; ++item) {
            if (!cg_login_network_send_pet_inventory(network, slot, serial, pet_slot, item,
                    &notifications->inventory)) notifications->success = 0;
        }
    }
    if (base->pet_updated != NULL) base->pet_updated(base->context, notifications->owner, pet_slot);
}

static void bank_pet_updated(void *context, cg_character_runtime *owner, int pet_slot)
{
    (void)owner;
    bank_pet_carried_updated(context, pet_slot);
}

static void bank_pet_bank_updated(void *context, cg_character_runtime *owner, const int *slots, size_t count)
{
    bank_pet_notifications *notifications = context;
    const cg_login_bank_pet_context *configuration = notifications->configuration;
    const cg_character_bank_pet_context *base = configuration->movement;

    if (!cg_login_network_send_bank_pets(notifications->network, notifications->slot,
            notifications->object, slots, count, configuration->skills->techs)) notifications->success = 0;
    if (base->bank_updated != NULL) base->bank_updated(base->context, owner, slots, count);
}

int cg_login_network_bank_pet_request(cg_login_network *network, int slot, int32_t object,
                                        int source, int destination, uint32_t current_time,
                                        const cg_login_bank_pet_context *context)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    cg_character_bank_pet_context movement;
    bank_pet_notifications notifications;
    int source_bank;
    int destination_bank;
    int result;
    int64_t offset;

    if (owner == NULL || context == NULL || context->movement == NULL || context->status == NULL ||
        context->skills == NULL || context->skills->techs == NULL || context->inventory == NULL ||
        context->movement->recalculate == NULL) return -1;
    if (source < 0 || destination < 0 || owner->bank_page < 0) return 0;
    source_bank = source >= 100;
    destination_bank = destination >= 100;
    offset = (int64_t)owner->bank_page * 5;
    if ((source_bank && offset + source - 100 > INT_MAX) ||
        (destination_bank && offset + destination - 100 > INT_MAX)) return 0;
    if (source_bank) source = (int)(offset + source - 100);
    if (destination_bank) destination = (int)(offset + destination - 100);
    notifications.network = network;
    notifications.owner = owner;
    notifications.configuration = context;
    notifications.inventory = *context->inventory;
    notifications.inventory.current_time = current_time;
    notifications.slot = slot;
    notifications.object = object;
    notifications.carried_swap = !source_bank && !destination_bank;
    notifications.success = 1;
    if (!source_bank && !destination_bank) {
        result = cg_character_pool_swap_pets(network->connections[slot].character_pool, owner->number,
                    source, destination, bank_pet_carried_updated, &notifications);
        return result == 1 && !notifications.success ? -1 : result;
    }
    if (owner->state.integers[54] < 0) {
        const cg_localized_messages *messages = context->inventory->effects == NULL ? NULL :
                                                    context->inventory->effects->messages;
        char packet[4144];
        size_t length;

        if (cg_character_pool_pet(network->connections[slot].character_pool, owner->number,
                source_bank, source) == NULL || destination < 0 ||
            (destination_bank ? (size_t)destination >= owner->bank_pet_count : destination >= 5)) return 0;
        return cg_world_protocol_bank_pet_error(owner->map_object, cg_localized_message_get(messages, 1503),
                    packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length) ? 1 : -1;
    }
    movement = *context->movement;
    movement.dismount = bank_pet_dismount;
    movement.appearance_updated = bank_pet_appearance_updated;
    movement.object_removed = bank_pet_object_removed;
    movement.field_updated = bank_pet_field_updated;
    movement.recalculate = bank_pet_recalculate;
    movement.owner_updated = bank_pet_owner_updated;
    movement.pet_updated = bank_pet_updated;
    movement.bank_updated = bank_pet_bank_updated;
    movement.context = &notifications;
    result = cg_character_pool_move_bank_pet(network->connections[slot].character_pool, owner->number,
                source_bank, source, destination_bank, destination, &movement);
    return result == 1 && !notifications.success ? -1 : result;
}

static int receive_pet_swap(cg_login_network *network, int slot, char *packet, uint32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    const cg_login_pet_action_context *actions = network->pet_actions;
    pet_swap_notifications notifications = {0};
    char **parts;
    size_t size;
    size_t count;
    int32_t source;
    int32_t destination;
    int changed;

    if (strncmp(packet, "Ukuy", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->pets_loaded ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (character->work_698 != 0) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    source = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    destination = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    free(parts);
    if ((uint32_t)source >= 5u || (uint32_t)destination >= 5u ||
        cg_character_pool_pet(connection->character_pool, character->number, 0, source) == NULL) return 1;
    if (actions == NULL || actions->status == NULL || actions->skills == NULL || actions->inventory == NULL) return 0;
    notifications.network = network;
    notifications.slot = slot;
    notifications.serial = connection->session.serial;
    notifications.inventory = *actions->inventory;
    notifications.inventory.current_time = current_time;
    notifications.success = 1;
    changed = cg_character_pool_swap_pets(connection->character_pool, connection->character_number,
                                            source, destination, pet_swap_updated, &notifications);
    return changed < 0 ? 0 : notifications.success;
}

typedef struct {
    cg_login_network *network;
    cg_character_runtime *character;
    const cg_character_pet_drop_context *base;
    int slot;
    int success;
} pet_drop_notifications;

static const cg_character_item *pet_drop_item(void *context, int number)
{
    pet_drop_notifications *notifications = context;

    return notifications->base->item(notifications->base->context, number);
}

static int pet_drop_dismount(void *context, cg_character_runtime *owner)
{
    pet_drop_notifications *notifications = context;
    cg_login_network *network = notifications->network;
    cg_login_connection *connection = network->connections + notifications->slot;

    if (notifications->base->dismount != NULL) {
        return notifications->base->dismount(notifications->base->context, owner);
    }
    if (network->pet_actions->dismount == NULL && network->riding != NULL) {
        return cg_login_network_dismount(network, owner);
    }
    return cg_character_pool_dismount(connection->character_pool, owner->number,
                                        network->pet_actions->dismount);
}

static void pet_drop_updated(void *context, int pet_slot, uint32_t mask)
{
    pet_drop_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;

    if (!cg_login_network_send_pet_status(notifications->network, notifications->slot,
            connection->session.serial, pet_slot, mask == UINT32_MAX ? -1 : (int32_t)mask,
            NULL, 0, 0)) notifications->success = 0;
    if (notifications->base->pet_updated != NULL) {
        notifications->base->pet_updated(notifications->base->context, pet_slot, mask);
    }
}

static void pet_drop_skills_updated(void *context, int pet_slot)
{
    pet_drop_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;

    if (!cg_login_network_send_pet_details(notifications->network, notifications->slot,
            connection->session.serial, pet_slot, -1)) notifications->success = 0;
    if (notifications->base->skills_updated != NULL) {
        notifications->base->skills_updated(notifications->base->context, pet_slot);
    }
}

static void pet_drop_object_updated(void *context, const cg_map_object *object)
{
    pet_drop_notifications *notifications = context;

    if (notifications->base->object_updated != NULL) {
        notifications->base->object_updated(notifications->base->context, object);
    } else if (!broadcast_map_object(notifications->network, &notifications->character->state, object)) {
        notifications->success = 0;
    }
}

static void pet_drop_completed(void *context, const cg_character_pet_slot *pet)
{
    pet_drop_notifications *notifications = context;

    if (notifications->character->work_4148 == 0 &&
        (pet->pet.fields[3] != 0 || pet->pet.fields[4] != 888)) {
        const cg_map_file *map = cg_map_registry_find(notifications->base->maps,
                                    (unsigned)pet->pet.fields[3], pet->pet.fields[4]);
        const char *name = pet->pet.strings[1][0] == '\0' ? pet->pet.strings[0] : pet->pet.strings[1];
        char map_name[128];
        char message[256];
        char packet[600];
        size_t length;
        int written;

        if (map == NULL || memchr(map->name, '\0', sizeof(map->name)) == NULL ||
            memchr(name, '\0', 32) == NULL) {
            notifications->success = 0;
        } else {
            length = strcspn((const char *)map->name, "|");
            memcpy(map_name, map->name, length);
            map_name[length] = '\0';
            written = snprintf(message, sizeof(message),
                                cg_localized_message_get(notifications->network->pet_actions->messages, 536),
                                name, map_name, pet->pet.fields[5], pet->pet.fields[6]);
            if (written < 0 || !cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
                !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) notifications->success = 0;
        }
    }
    if (notifications->base->dropped != NULL) {
        notifications->base->dropped(notifications->base->context, pet);
    }
}

static void pet_drop_owner_updated(void *context)
{
    pet_drop_notifications *notifications = context;

    if (notifications->base->owner_updated != NULL) {
        notifications->base->owner_updated(notifications->base->context);
    } else if (!broadcast_entry_object(notifications->network, notifications->character)) {
        notifications->success = 0;
    }
}

static int receive_pet_drop(cg_login_network *network, int slot, char *packet, uint32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    const cg_login_pet_action_context *actions = network->pet_actions;
    cg_character_pet_drop_context current;
    pet_drop_notifications notifications = {0};
    char **parts;
    size_t size;
    size_t count;
    int32_t x;
    int32_t y;
    int32_t pet_slot;
    int result;

    if (strncmp(packet, "FvWm", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->pets_loaded ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    x = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    y = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    pet_slot = cg_protocol_integer_decode(count > 3 ? parts[3] : NULL);
    free(parts);
    if (actions == NULL || actions->verify_position == NULL || actions->drop == NULL) return 0;
    actions->verify_position(actions->position_context, character, x, y);
    if (character->work_698 != 0 ||
        cg_character_pool_pet(connection->character_pool, character->number, 0, pet_slot) == NULL) return 1;
    result = cg_character_pool_pet_drop_allowed(connection->character_pool, character->number,
                                                pet_slot, actions->drop->maps, actions->drop->rooms);
    if (result < 0) return 0;
    if (result == 0) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(connection->character_pool,
                                                                    character->number, 0, pet_slot);
        char response[2048];
        size_t length;

        if (character->work_4148 != 0) return 1;
        return cg_world_protocol_zd(cg_localized_message_get(actions->messages,
                    pet->pet.fields[70] == 3 ? 1508 : 530), response, sizeof(response), &length) &&
                cg_login_network_emit(network, slot, response, length);
    }
    if ((actions->drop->object_updated == NULL ||
         (character->display_pet == pet_slot && actions->drop->owner_updated == NULL)) &&
        (network->world == NULL || network->world->objects == NULL ||
         network->world->object_display == NULL)) return 0;
    notifications.network = network;
    notifications.character = character;
    notifications.base = actions->drop;
    notifications.slot = slot;
    notifications.success = 1;
    current = *actions->drop;
    current.current_time = current_time;
    if (current.item != NULL) current.item = pet_drop_item;
    if (current.dismount != NULL || actions->dismount != NULL || network->riding != NULL) current.dismount = pet_drop_dismount;
    current.pet_updated = pet_drop_updated;
    current.skills_updated = pet_drop_skills_updated;
    current.object_updated = pet_drop_object_updated;
    current.dropped = pet_drop_completed;
    current.owner_updated = pet_drop_owner_updated;
    current.context = &notifications;
    result = cg_character_pool_drop_pet(connection->character_pool, connection->character_number, pet_slot, &current);
    if (result < 0) return 0;
    return notifications.success;
}

typedef struct {
    cg_login_network *network;
    const cg_character_item_drop_context *base;
    cg_login_inventory_context inventory;
    int slot;
    int32_t serial;
    int success;
} item_drop_notifications;

static void item_drop_object_updated(void *context, const cg_map_object *object)
{
    item_drop_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;
    const cg_character_item_ground_context *ground = notifications->base->ground;

    if (ground->object_updated != NULL) {
        ground->object_updated(ground->notification_context, object);
    } else if (!broadcast_map_object(notifications->network, connection->world_character, object)) {
        notifications->success = 0;
    }
}

static void item_drop_appearance_updated(void *context, cg_character_runtime *owner)
{
    item_drop_notifications *notifications = context;

    if (notifications->base->appearance_updated != NULL) {
        notifications->base->appearance_updated(notifications->base->notification_context, owner);
    } else if (!broadcast_entry_object(notifications->network, owner)) notifications->success = 0;
}

static void item_drop_owner_updated(void *context, cg_character_runtime *owner)
{
    item_drop_notifications *notifications = context;

    if (!item_titles_updated(notifications->network, owner, notifications->slot, &notifications->inventory)) {
        notifications->success = 0;
    }
    if (owner->work_4148 == 0 && !cg_login_network_send_status(notifications->network, notifications->slot,
            notifications->serial, 0x7ff1c1e, -1, notifications->network->pet_actions->status)) notifications->success = 0;
    cg_login_network_character_party(notifications->network, owner);
    if (notifications->base->owner_updated != NULL) {
        notifications->base->owner_updated(notifications->base->notification_context, owner);
    }
}

static void item_drop_inventory_updated(void *context, cg_character_runtime *owner, int slot)
{
    item_drop_notifications *notifications = context;

    if (owner->work_4148 == 0 && !cg_login_network_send_inventory(notifications->network, notifications->slot,
            notifications->serial, &slot, 1, &notifications->inventory)) notifications->success = 0;
    if (notifications->base->inventory_updated != NULL) {
        notifications->base->inventory_updated(notifications->base->notification_context, owner, slot);
    }
}

static int item_drop_dismount(void *context, cg_character_runtime *owner)
{
    item_drop_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;

    if (notifications->base->dismount != NULL) {
        return notifications->base->dismount(notifications->base->notification_context, owner);
    }
    if (notifications->network->pet_actions->dismount == NULL && notifications->network->riding != NULL) {
        return cg_login_network_dismount(notifications->network, owner);
    }
    return cg_character_pool_dismount(connection->character_pool, owner->number,
                                        notifications->network->pet_actions->dismount);
}

static int ground_observers_updated(cg_login_network *network, int slot,
                                    cg_character_runtime *owner, int event)
{
    const cg_map_object *object;

    if (network->world == NULL || network->world->objects == NULL) return 0;
    object = cg_map_objects_get(network->world->objects, owner->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != owner->number) return 0;
    return dispatch_player_event(network, slot, object, event, 1, NULL, 0);
}

static void item_drop_effect(void *context, cg_character_runtime *owner, const int32_t values[2])
{
    item_drop_notifications *notifications = context;

    if (notifications->base->effect != NULL) {
        notifications->base->effect(notifications->base->notification_context, owner, values);
    } else if (!ground_observers_updated(notifications->network, notifications->slot, owner, 0x35)) {
        notifications->success = 0;
    }
}

static void item_drop_rejected(void *context, cg_character_runtime *owner, int reason)
{
    item_drop_notifications *notifications = context;

    if (notifications->base->rejected != NULL) {
        notifications->base->rejected(notifications->base->notification_context, owner, reason);
    } else if (!entry_channel_message(notifications->network, notifications->slot, owner,
                    notifications->network->pet_actions->messages, reason == -3 ? 529 : 527)) {
        notifications->success = 0;
    }
}

static void item_drop_deleting(void *context, cg_character_runtime *owner, const cg_character_item *item)
{
    item_drop_notifications *notifications = context;
    const char *name;
    char text[256];
    char packet[1024];
    int written;
    size_t length;

    if (notifications->base->deleting != NULL) {
        notifications->base->deleting(notifications->base->notification_context, owner, item);
        return;
    }
    if (owner->work_4148 != 0) return;
    name = cg_character_item_display_name(item);
    if (name == NULL) {
        notifications->success = 0;
        return;
    }
    written = snprintf(text, sizeof(text),
                cg_localized_message_get(notifications->network->pet_actions->messages, 1350), name);
    if (written < 0 || (size_t)written >= sizeof(text) ||
        !cg_world_protocol_zd(text, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(notifications->network, notifications->slot, packet, length)) notifications->success = 0;
}

static void item_drop_completed(void *context, cg_character_runtime *owner, int slot, int number, int deleted)
{
    item_drop_notifications *notifications = context;

    if (notifications->base->completed != NULL) {
        notifications->base->completed(notifications->base->notification_context, owner, slot, number, deleted);
    } else if (!send_sound(notifications->network, notifications->slot, 3)) {
        notifications->success = 0;
    }
}

static int shovel_map_name(const cg_map_file *map, char output[128])
{
    size_t length;

    if (map == NULL || memchr(map->name, '\0', sizeof(map->name)) == NULL) return 0;
    length = strcspn((const char *)map->name, "|");
    if (length >= 128) return 0;
    memcpy(output, map->name, length);
    output[length] = '\0';
    return 1;
}

typedef struct {
    item_drop_notifications drop;
    int32_t position[4];
} shovel_drop_notifications;

static void shovel_drop_rejected(void *context, cg_character_runtime *owner, int reason)
{
    shovel_drop_notifications *notifications = context;
    item_drop_notifications *drop = &notifications->drop;

    if (drop->base->rejected != NULL) drop->base->rejected(drop->base->notification_context, owner, reason);
    else if (!entry_channel_message(drop->network, drop->slot, owner, drop->network->pet_actions->messages,
                                    reason == -3 ? 529 : 540)) drop->success = 0;
}

static void shovel_drop_completed(void *context, cg_character_runtime *owner, int slot, int number, int deleted)
{
    shovel_drop_notifications *notifications = context;
    item_drop_notifications *drop = &notifications->drop;
    cg_character_pool *pool = drop->network->connections[drop->slot].character_pool;
    const cg_character_inventory_entry *entry = cg_item_pool_get(cg_character_pool_items(pool), number);
    const cg_character_item_activation_context *activation = drop->network->item_activation;
    const cg_map_file *map = cg_map_registry_find(drop->network->world->maps,
                                    (unsigned)notifications->position[0], notifications->position[1]);
    const char *name;
    char map_name[128];
    char text[512];
    char packet[1100];
    size_t length;
    int written;

    if (drop->base->completed != NULL) {
        drop->base->completed(drop->base->notification_context, owner, slot, number, deleted);
        return;
    }
    if (deleted) return;
    if (!send_sound(drop->network, drop->slot, 3)) drop->success = 0;
    name = entry == NULL ? NULL : ((uint32_t)entry->item.fields[4] & 1u) != 0 && entry->item.strings[2][0] != '\0' ?
                                    entry->item.strings[2] : cg_character_item_display_name(&entry->item);
    if (name == NULL || memchr(name, '\0', 32) == NULL || !shovel_map_name(map, map_name)) {
        drop->success = 0;
        return;
    }
    written = snprintf(text, sizeof(text), cg_localized_message_get(drop->network->pet_actions->messages, 1274),
                        name, map_name, notifications->position[2], notifications->position[3]);
    if (written < 0 || (size_t)written >= sizeof(text) ||
        (owner->work_4148 == 0 && (!cg_world_protocol_zd(text, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(drop->network, drop->slot, packet, length)))) drop->success = 0;
    if (activation != NULL && activation->audited != NULL) {
        activation->audited(activation->context, owner, &entry->item, "ShovelDrop");
    }
}

static int receive_shovel_window(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_character_runtime *owner;
    cg_character_runtime *talker;
    cg_login_connection *connection = network->connections + slot;
    const cg_login_pet_action_context *actions = network->pet_actions;
    const cg_map_object *object;
    char **parts;
    char *copy;
    char *reply;
    int32_t fields[5];
    size_t size;
    size_t count;
    size_t i;
    int result = 1;
    cg_character_item_drop_context drop;
    shovel_drop_notifications notifications = {0};

    if (strncmp(packet, "xD", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    copy = malloc(size + 1);
    reply = malloc(size + 1);
    if (parts == NULL || copy == NULL || reply == NULL) {
        free(parts);
        free(copy);
        free(reply);
        return 0;
    }
    memcpy(copy, packet, size + 1);
    if (!cg_protocol_fields_split(copy, parts, size + 2, &count)) {
        result = 0;
        goto done;
    }
    for (i = 0; i < 5; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    if (fields[2] != 370) {
        result = -1;
        goto done;
    }
    owner = item_target_character(network, slot);
    if (owner == NULL) goto done;
    if (actions != NULL && actions->verify_position != NULL) {
        actions->verify_position(actions->position_context, owner, fields[0], fields[1]);
    } else if (network->walk_actions != NULL && network->walk_actions->queue != NULL) {
        cg_character_walk_queue_context queue = *network->walk_actions->queue;
        cg_character_walk_step_context step;
        cg_character_walk_effect_context effects;
        walk_riding_binding riding;

        bind_walk_riding(network, &queue, &step, &effects, &riding);
        queue.current_time[0] = current_time[0];
        queue.current_time[1] = current_time[1];
        if (queue.verify_position != NULL) queue.verify_position(queue.context, owner, fields[0], fields[1]);
        else if (!cg_character_pool_verify_walk(connection->character_pool, owner->number,
                    fields[0], fields[1], &queue)) {
            result = 0;
            goto done;
        }
    } else {
        result = 0;
        goto done;
    }
    if (owner->work_698 != 0 || (owner->other_flags & 0x40u) != 0) goto done;
    if (network->world == NULL || network->world->objects == NULL || network->world->maps == NULL ||
        actions == NULL || actions->item_drop == NULL || actions->inventory == NULL) {
        result = 0;
        goto done;
    }
    object = cg_map_objects_get(network->world->objects, fields[3]);
    if (object == NULL || object->fields[0] != 1) goto done;
    talker = cg_character_pool_get(connection->character_pool, object->fields[1]);
    if (talker == NULL || talker->state.integers[0] != 1) goto done;
    if (!cg_protocol_string_decode(count > 6 ? parts[6] : "", reply, size + 1)) {
        result = 0;
        goto done;
    }
    notifications.drop.network = network;
    notifications.drop.base = actions->item_drop;
    notifications.drop.inventory = *actions->inventory;
    notifications.drop.inventory.current_time = (uint32_t)current_time[0];
    notifications.drop.slot = slot;
    notifications.drop.serial = connection->session.serial;
    notifications.drop.success = 1;
    memcpy(notifications.position, owner->state.integers + 3, sizeof(notifications.position));
    drop = *actions->item_drop;
    drop.current_time = (uint32_t)current_time[0];
    if (drop.random == NULL && network->item_activation != NULL) {
        drop.random = network->item_activation->random;
        drop.random_context = network->item_activation->random_context;
    }
    if (drop.messages == NULL) drop.messages = actions->messages;
    drop.deleting = item_drop_deleting;
    drop.inventory_updated = item_drop_inventory_updated;
    drop.rejected = shovel_drop_rejected;
    drop.completed = shovel_drop_completed;
    drop.notification_context = &notifications;
    result = cg_character_pool_bury_item(connection->character_pool, owner->number, atoi(reply), &drop);
    result = result >= 0 && notifications.drop.success;

done:
    free(parts);
    free(copy);
    free(reply);
    return result;
}

static int receive_item_drop(cg_login_network *network, int slot, char *packet, uint32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    const cg_login_pet_action_context *actions = network->pet_actions;
    cg_character_item_drop_context current;
    cg_character_item_ground_context ground;
    item_drop_notifications notifications = {0};
    char **parts;
    size_t size;
    size_t count;
    int32_t x;
    int32_t y;
    int32_t selector;
    int32_t item_slot;
    int result;

    if (strncmp(packet, "QpfE", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state || character->inventory == NULL ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    x = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    y = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    selector = cg_protocol_integer_decode(count > 3 ? parts[3] : NULL);
    item_slot = cg_protocol_integer_decode(count > 4 ? parts[4] : NULL);
    free(parts);
    if (actions == NULL || actions->verify_position == NULL) return 0;
    actions->verify_position(actions->position_context, character, x, y);
    if (character->work_698 != 0 || (uint32_t)selector - 1u < 5u) return 1;
    if (item_slot > 7) item_slot = inventory_physical_slot(item_slot, character->inventory_page);
    if (cg_character_pool_inventory_item(connection->character_pool, character->number, 0, item_slot) == NULL) return 1;
    if (actions->item_drop == NULL || actions->inventory == NULL || actions->status == NULL) return 0;
    if ((actions->item_drop->appearance_updated == NULL ||
         (actions->item_drop->ground != NULL && actions->item_drop->ground->object_updated == NULL)) &&
        (network->world == NULL || network->world->objects == NULL || network->world->object_display == NULL)) return 0;
    notifications.network = network;
    notifications.base = actions->item_drop;
    notifications.inventory = *actions->inventory;
    notifications.inventory.current_time = current_time;
    notifications.slot = slot;
    notifications.serial = connection->session.serial;
    notifications.success = 1;
    current = *actions->item_drop;
    if (current.random == NULL && network->item_activation != NULL) {
        current.random = network->item_activation->random;
        current.random_context = network->item_activation->random_context;
    }
    if (current.messages == NULL && notifications.inventory.effects != NULL) {
        current.messages = notifications.inventory.effects->messages;
    }
    current.current_time = current_time;
    current.appearance_updated = item_drop_appearance_updated;
    current.deleting = item_drop_deleting;
    current.owner_updated = item_drop_owner_updated;
    current.inventory_updated = item_drop_inventory_updated;
    if (current.dismount != NULL || actions->dismount != NULL || network->riding != NULL) current.dismount = item_drop_dismount;
    current.effect = item_drop_effect;
    current.rejected = item_drop_rejected;
    current.completed = item_drop_completed;
    current.notification_context = &notifications;
    if (current.ground != NULL) {
        ground = *current.ground;
        ground.object_updated = item_drop_object_updated;
        ground.notification_context = &notifications;
        current.ground = &ground;
    }
    result = cg_character_pool_drop_item(connection->character_pool, connection->character_number, item_slot, &current);
    return result >= 0 && notifications.success;
}

typedef struct {
    cg_login_network *network;
    const cg_character_gold_drop_context *base;
    int slot;
    int success;
} gold_drop_notifications;

static void gold_drop_placed(void *context, cg_character_runtime *owner, const cg_map_object *object, int32_t amount)
{
    gold_drop_notifications *notifications = context;

    if (notifications->base->placed != NULL) {
        notifications->base->placed(notifications->base->notification_context, owner, object, amount);
    }
}

static void gold_drop_object_updated(void *context, const cg_map_object *object)
{
    gold_drop_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;

    if (notifications->base->object_updated != NULL) {
        notifications->base->object_updated(notifications->base->notification_context, object);
    } else if (!broadcast_map_object(notifications->network, connection->world_character, object)) {
        notifications->success = 0;
    }
}

static void gold_drop_effect(void *context, cg_character_runtime *owner, const int32_t values[2])
{
    gold_drop_notifications *notifications = context;

    if (notifications->base->effect != NULL) {
        notifications->base->effect(notifications->base->notification_context, owner, values);
    } else if (!ground_observers_updated(notifications->network, notifications->slot, owner, 0x35)) {
        notifications->success = 0;
    }
}

static void gold_drop_owner_updated(void *context, uint32_t mask)
{
    gold_drop_notifications *notifications = context;
    cg_login_network *network = notifications->network;
    cg_login_connection *connection = network->connections + notifications->slot;
    cg_character_runtime *owner = cg_character_pool_get(connection->character_pool, connection->character_number);
    cg_world_character_status status = {0};
    char packet[128];
    size_t length;
    int32_t signed_mask = mask <= INT32_MAX ? (int32_t)mask : -1 - (int32_t)(UINT32_MAX - mask);

    if (owner == NULL) {
        notifications->success = 0;
        return;
    }
    status.numbers[26] = owner->state.integers[54];
    status.extra = owner->state.integers[55];
    if (owner->work_4148 == 0 &&
        (!cg_world_protocol_character_status(&status, signed_mask, network->pet_actions->status->mode,
                packet, sizeof(packet), &length) ||
         !cg_login_network_emit(network, notifications->slot, packet, length))) notifications->success = 0;
    if (notifications->base->owner_updated != NULL) {
        notifications->base->owner_updated(notifications->base->notification_context, mask);
    }
}

static void gold_drop_rejected(void *context, cg_character_runtime *owner, int message)
{
    gold_drop_notifications *notifications = context;

    if (notifications->base->rejected != NULL) {
        notifications->base->rejected(notifications->base->notification_context, owner, message);
    } else if (!entry_channel_message(notifications->network, notifications->slot, owner,
                    notifications->network->pet_actions->messages, message)) notifications->success = 0;
}

static void gold_drop_completed(void *context, cg_character_runtime *owner, int32_t amount)
{
    gold_drop_notifications *notifications = context;

    if (notifications->base->completed != NULL) {
        notifications->base->completed(notifications->base->notification_context, owner, amount);
    } else if (owner->work_4148 == 0 &&
        !send_sound(notifications->network, notifications->slot, amount < 1000 ? 5 : amount < 100000 ? 6 : 7)) {
        notifications->success = 0;
    }
    if (notifications->network->inventory_actions != NULL &&
        notifications->network->inventory_actions->state != NULL &&
        notifications->network->inventory_actions->state->inventory != NULL &&
        !item_titles_updated(notifications->network, owner, notifications->slot,
                                notifications->network->inventory_actions->state->inventory)) {
        notifications->success = 0;
    }
}

static int receive_gold_drop(cg_login_network *network, int slot, char *packet, uint32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    const cg_login_pet_action_context *actions = network->pet_actions;
    cg_character_gold_drop_context current;
    gold_drop_notifications notifications = {0};
    char **parts;
    size_t size;
    size_t count;
    int32_t x;
    int32_t y;
    int32_t amount;
    int result;

    if (strncmp(packet, "woz", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    x = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    y = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    amount = cg_protocol_integer_decode(count > 3 ? parts[3] : NULL);
    free(parts);
    if (actions == NULL || actions->verify_position == NULL) return 0;
    actions->verify_position(actions->position_context, character, x, y);
    if (character->work_698 != 0 || (character->state.data_flags & 1u) != 0) return 1;
    if (actions->gold_drop == NULL || actions->status == NULL ||
        (actions->gold_drop->object_updated == NULL &&
         (network->world == NULL || network->world->objects == NULL || network->world->object_display == NULL))) return 0;
    notifications.network = network;
    notifications.base = actions->gold_drop;
    notifications.slot = slot;
    notifications.success = 1;
    current = *actions->gold_drop;
    current.current_time = current_time;
    current.placed = gold_drop_placed;
    current.object_updated = gold_drop_object_updated;
    current.effect = gold_drop_effect;
    current.owner_updated = gold_drop_owner_updated;
    current.rejected = gold_drop_rejected;
    current.completed = gold_drop_completed;
    current.notification_context = &notifications;
    result = cg_character_pool_drop_gold(connection->character_pool, connection->character_number, amount, &current);
    return result >= 0 && notifications.success;
}

typedef struct {
    cg_login_network *network;
    const cg_character_pet_pickup_context *base;
    const cg_character_gold_pickup_context *gold;
    const cg_character_item_pickup_context *item;
    const cg_character_pickup_context *pickup;
    cg_login_inventory_context inventory;
    int slot;
    int32_t serial;
    int success;
} pet_pickup_notifications;

static void pet_pickup_recalculate(void *context, cg_character_runtime *owner, int slot)
{
    pet_pickup_notifications *notifications = context;

    notifications->base->recalculate(notifications->base->context, owner, slot);
}

static void pet_pickup_loaded(void *context, cg_character_runtime *owner, int pet_slot, int refresh_equipment)
{
    pet_pickup_notifications *notifications = context;
    cg_login_network *network = notifications->network;
    const cg_login_pet_action_context *actions = network->pet_actions;
    int slot = notifications->slot;
    int32_t serial = notifications->serial;
    int item;

    if (!cg_login_network_send_pet_status(network, slot, serial, pet_slot, -1,
            actions->status->experience, actions->status->use_custom_experience,
            actions->status->maximum_level)) notifications->success = 0;
    if (!cg_login_network_send_pet_details(network, slot, serial, pet_slot, -1)) notifications->success = 0;
    if (refresh_equipment && owner->work_4148 == 0) {
        for (item = 0; item < 5; ++item) {
            if (!cg_login_network_send_pet_inventory(network, slot, serial, pet_slot, item,
                                                    &notifications->inventory)) notifications->success = 0;
        }
    }
    if (!cg_login_network_send_pet_skills(network, slot, serial, pet_slot, actions->skills)) notifications->success = 0;
    if (!cg_login_network_send_pet_points(network, slot, serial, pet_slot, 0)) notifications->success = 0;
    if (notifications->base->pet_loaded != NULL) {
        notifications->base->pet_loaded(notifications->base->context, owner, pet_slot, refresh_equipment);
    }
}

static void pet_pickup_updated(void *context, int pet_slot, uint32_t mask)
{
    pet_pickup_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;
    cg_character_runtime *owner = cg_character_pool_get(connection->character_pool, connection->character_number);
    const cg_character_pet_slot *pet;
    cg_world_pet_status status = {0};
    char packet[128];
    size_t length;

    if (owner == NULL) {
        notifications->success = 0;
        return;
    }
    pet = cg_character_pool_pet(connection->character_pool,
                                                                owner->number, 0, pet_slot);

    status.numbers[21] = pet == NULL ? 0 : pet->pet.fields[70];
    if (owner->work_4148 == 0 &&
        (!cg_world_protocol_pet_status(pet_slot, &status, (int32_t)mask, packet, sizeof(packet), &length) ||
         !cg_login_network_emit(notifications->network, notifications->slot, packet, length))) notifications->success = 0;
    if (notifications->base->pet_updated != NULL) {
        notifications->base->pet_updated(notifications->base->context, pet_slot, mask);
    }
}

static void pet_pickup_object_removed(void *context, const cg_map_object *object)
{
    pet_pickup_notifications *notifications = context;

    if (notifications->base->object_removed != NULL) {
        notifications->base->object_removed(notifications->base->context, object);
    } else if (object == NULL) {
        notifications->success = 0;
    } else {
        cg_login_network_pet_mail_removed(notifications->network, object);
    }
}

static int pickup_message(pet_pickup_notifications *notifications, cg_character_runtime *owner,
                            int id, const char *name, int32_t amount)
{
    const char *format = cg_localized_message_get(notifications->network->pet_actions->messages, id);
    char text[256];
    char packet[1024];
    size_t length;
    int written;

    if (owner->work_4148 != 0) return 1;
    if (id == 506) {
        if (name == NULL || memchr(name, '\0', 32) == NULL) return 0;
        written = snprintf(text, sizeof(text), format, name);
    } else if (id == 508) {
        written = snprintf(text, sizeof(text), format, (int)amount);
    } else {
        written = snprintf(text, sizeof(text), "%s", format);
    }
    if (written < 0 || (size_t)written >= sizeof(text)) return 0;
    return cg_world_protocol_zd(text, packet, sizeof(packet), &length) &&
            cg_login_network_emit(notifications->network, notifications->slot, packet, length);
}

static void pet_pickup_completed(void *context, cg_character_runtime *owner, int slot)
{
    pet_pickup_notifications *notifications = context;

    if (notifications->base->picked != NULL) {
        notifications->base->picked(notifications->base->context, owner, slot);
    } else {
        const cg_character_pet_slot *pet = cg_character_pool_pet(
            notifications->network->connections[notifications->slot].character_pool, owner->number, 0, slot);
        const char *name;

        if (pet == NULL) {
            notifications->success = 0;
            return;
        }
        name = pet->pet.strings[1][0] == '\0' ? pet->pet.strings[0] : pet->pet.strings[1];
        if (!pickup_message(notifications, owner, 506, name, 0)) notifications->success = 0;
    }
}

static void gold_pickup_effect(void *context, cg_character_runtime *owner, const int32_t values[2])
{
    pet_pickup_notifications *notifications = context;

    if (notifications->gold->effect != NULL) {
        notifications->gold->effect(notifications->gold->context, owner, values);
    } else if (!ground_observers_updated(notifications->network, notifications->slot, owner, 0x34)) {
        notifications->success = 0;
    }
}

static void gold_pickup_owner_updated(void *context, uint32_t mask)
{
    pet_pickup_notifications *notifications = context;
    cg_login_network *network = notifications->network;
    cg_login_connection *connection = network->connections + notifications->slot;
    cg_character_runtime *owner = cg_character_pool_get(connection->character_pool, connection->character_number);
    cg_world_character_status status = {0};
    char packet[128];
    size_t length;
    int32_t signed_mask = mask <= INT32_MAX ? (int32_t)mask : -1 - (int32_t)(UINT32_MAX - mask);

    if (owner == NULL) {
        notifications->success = 0;
        return;
    }
    status.numbers[26] = owner->state.integers[54];
    status.extra = owner->state.integers[55];
    if (owner->work_4148 == 0 &&
        (!cg_world_protocol_character_status(&status, signed_mask, network->pet_actions->status->mode,
                packet, sizeof(packet), &length) ||
         !cg_login_network_emit(network, notifications->slot, packet, length))) notifications->success = 0;
    if (notifications->gold->owner_updated != NULL) {
        notifications->gold->owner_updated(notifications->gold->context, mask);
    }
}

static void gold_pickup_object_removed(void *context, const cg_map_object *object)
{
    pet_pickup_notifications *notifications = context;

    if (notifications->gold->object_removed != NULL) {
        notifications->gold->object_removed(notifications->gold->context, object);
    } else if (object == NULL) {
        notifications->success = 0;
    } else {
        cg_login_network_pet_mail_removed(notifications->network, object);
    }
}

static void gold_pickup_object_updated(void *context, const cg_map_object *object)
{
    pet_pickup_notifications *notifications = context;
    cg_login_connection *connection = notifications->network->connections + notifications->slot;

    if (notifications->gold->object_updated != NULL) {
        notifications->gold->object_updated(notifications->gold->context, object);
    } else if (!broadcast_map_object(notifications->network, connection->world_character, object)) {
        notifications->success = 0;
    }
}

static void gold_pickup_completed(void *context, cg_character_runtime *owner, int32_t amount)
{
    pet_pickup_notifications *notifications = context;

    if (notifications->gold->completed != NULL) {
        notifications->gold->completed(notifications->gold->context, owner, amount);
    } else {
        if (owner->work_4148 == 0 && amount != 0 &&
            !send_sound(notifications->network, notifications->slot, 4)) notifications->success = 0;
        if (!pickup_message(notifications, owner, amount == 0 ? 507 : 508, NULL, amount)) notifications->success = 0;
    }
}

static void item_pickup_inventory_updated(void *context, cg_character_runtime *owner, int slot)
{
    pet_pickup_notifications *notifications = context;

    if (owner->work_4148 == 0 && !cg_login_network_send_inventory(notifications->network, notifications->slot,
            notifications->serial, &slot, 1, &notifications->inventory)) notifications->success = 0;
    if (notifications->item->inventory_updated != NULL) {
        notifications->item->inventory_updated(notifications->item->notification_context, owner, slot);
    }
}

static void item_pickup_displayed(void *context, const cg_map_object *object)
{
    pet_pickup_notifications *notifications = context;
    cg_character_runtime *owner;

    if (notifications->item->displayed != NULL) {
        notifications->item->displayed(notifications->item->notification_context, object);
        return;
    }
    owner = item_target_character(notifications->network, notifications->slot);
    if (owner == NULL || !broadcast_map_object(notifications->network, &owner->state, object)) notifications->success = 0;
}

static void item_pickup_effect(void *context, cg_character_runtime *owner, const int32_t values[2])
{
    pet_pickup_notifications *notifications = context;

    if (notifications->item->effect != NULL) {
        notifications->item->effect(notifications->item->notification_context, owner, values);
    } else if (!ground_observers_updated(notifications->network, notifications->slot, owner, 0x34)) {
        notifications->success = 0;
    }
}

static void item_pickup_owner_updated(void *context, cg_character_runtime *owner)
{
    pet_pickup_notifications *notifications = context;

    if (owner->work_4148 == 0 && !cg_login_network_send_status(notifications->network, notifications->slot,
            notifications->serial, 0x7ff1c1e, -1, notifications->network->pet_actions->status)) notifications->success = 0;
    cg_login_network_character_party(notifications->network, owner);
    if (notifications->item->owner_updated != NULL) {
        notifications->item->owner_updated(notifications->item->notification_context, owner);
    }
}

static void item_pickup_object_removed(void *context, const cg_map_object *object)
{
    pet_pickup_notifications *notifications = context;

    if (notifications->item->object_removed != NULL) {
        notifications->item->object_removed(notifications->item->notification_context, object);
    } else if (object == NULL) {
        notifications->success = 0;
    } else {
        cg_login_network_pet_mail_removed(notifications->network, object);
    }
}

static void item_pickup_full(void *context, cg_character_runtime *owner)
{
    pet_pickup_notifications *notifications = context;

    if (notifications->item->full != NULL) {
        notifications->item->full(notifications->item->notification_context, owner);
    } else if (!pickup_message(notifications, owner, 509, NULL, 0)) {
        notifications->success = 0;
    }
}

static void item_pickup_collected(void *context, cg_character_runtime *owner, int slot, int number)
{
    pet_pickup_notifications *notifications = context;

    if (notifications->item->collected != NULL) {
        notifications->item->collected(notifications->item->notification_context, owner, slot, number);
    } else if (!send_sound(notifications->network, notifications->slot, 2)) notifications->success = 0;
}

static void item_pickup_completed(void *context, cg_character_runtime *owner, int slot, int number)
{
    pet_pickup_notifications *notifications = context;

    if (notifications->item->completed != NULL) {
        notifications->item->completed(notifications->item->notification_context, owner, slot, number);
    } else {
        cg_character_pool *pool = notifications->network->connections[notifications->slot].character_pool;
        const cg_character_inventory_entry *entry = notifications->item->item == NULL ?
            cg_item_pool_get(cg_character_pool_items(pool), number) :
            notifications->item->item(notifications->item->context, number);
        char empty_name[32] = {0};
        const char *name = empty_name;

        if (entry != NULL && entry->present) {
            const cg_character_item *item = &entry->item;

            name = ((uint32_t)item->fields[4] & 1u) != 0 && item->strings[2][0] != '\0' ?
                        item->strings[2] : cg_character_item_display_name(item);
        }

        if (!pickup_message(notifications, owner, 506, name, 0)) notifications->success = 0;
    }
    if (!item_titles_updated(notifications->network, owner, notifications->slot, &notifications->inventory)) {
        notifications->success = 0;
    }
}

static void pet_pickup_rejected(void *context, cg_character_runtime *owner,
                                const cg_character_pet_slot *pet, cg_character_pet_pickup_rejection reason)
{
    static const int messages[] = {1507, 510, 511, 512, 535};
    pet_pickup_notifications *notifications = context;

    if (notifications->pickup->rejected != NULL) {
        notifications->pickup->rejected(notifications->pickup->notification_context, owner, pet, reason);
    } else if ((unsigned)reason >= sizeof(messages) / sizeof(*messages) ||
               !pickup_message(notifications, owner, messages[reason], NULL, 0)) {
        notifications->success = 0;
    }
}

typedef struct {
    pet_pickup_notifications pickup;
    int32_t position[4];
    int full;
    const cg_character_item_activation_context *activation;
} shovel_pickup_notifications;

static void shovel_pickup_full(void *context, cg_character_runtime *owner)
{
    shovel_pickup_notifications *notifications = context;

    notifications->full = 1;
    if (notifications->pickup.item->full != NULL) {
        notifications->pickup.item->full(notifications->pickup.item->notification_context, owner);
    } else if (!pickup_message(&notifications->pickup, owner, 1273, NULL, 0)) notifications->pickup.success = 0;
}

static void shovel_pickup_completed(void *context, cg_character_runtime *owner, int slot, int number)
{
    shovel_pickup_notifications *notifications = context;
    pet_pickup_notifications *pickup = &notifications->pickup;
    cg_character_pool *pool = pickup->network->connections[pickup->slot].character_pool;
    const cg_character_inventory_entry *entry = pickup->item->item == NULL ?
        cg_item_pool_get(cg_character_pool_items(pool), number) : pickup->item->item(pickup->item->context, number);
    const cg_map_file *map = cg_map_registry_find(pickup->network->world->maps,
                                    (unsigned)notifications->position[0], notifications->position[1]);
    const cg_localized_messages *messages = pickup->inventory.effects == NULL ? NULL : pickup->inventory.effects->messages;
    char map_name[128];
    char text[512];
    char packet[1100];
    char empty_name[32] = {0};
    const char *name = empty_name;
    size_t length;
    int written;

    if (entry != NULL && entry->present) {
        name = ((uint32_t)entry->item.fields[4] & 1u) != 0 && entry->item.strings[2][0] != '\0' ?
                    entry->item.strings[2] : cg_character_item_display_name(&entry->item);
    }
    if (name == NULL || memchr(name, '\0', 32) == NULL || !shovel_map_name(map, map_name)) {
        pickup->success = 0;
        return;
    }
    if (pickup->item->completed != NULL) pickup->item->completed(pickup->item->notification_context, owner, slot, number);
    else {
        written = snprintf(text, sizeof(text), cg_localized_message_get(messages, 1272), name, map_name,
                                notifications->position[2], notifications->position[3]);
        if (written < 0 || (size_t)written >= sizeof(text) ||
            (owner->work_4148 == 0 && (!cg_world_protocol_zd(text, packet, sizeof(packet), &length) ||
                !cg_login_network_emit(pickup->network, pickup->slot, packet, length)))) pickup->success = 0;
    }
    if (entry != NULL && notifications->activation != NULL && notifications->activation->audited != NULL) {
        notifications->activation->audited(notifications->activation->context, owner, &entry->item, "ShovelPickUp");
    }
    if (!item_titles_updated(pickup->network, owner, pickup->slot, &pickup->inventory)) pickup->success = 0;
}

static int item_activation_shovel(item_activation_notifications *binding, cg_character_runtime *owner, int slot)
{
    cg_login_network *network = binding->network;
    const cg_login_pet_action_context *actions = network->pet_actions;
    cg_character_pool *pool = network->connections[binding->slot].character_pool;
    cg_character_item_pickup_context pickup;
    cg_character_box_open_context boxes;
    cg_character_box_loot_context loot;
    shovel_pickup_notifications notifications = {0};
    const cg_map_object *object;
    char text[16];
    char packet[128];
    size_t length;
    int result;
    int written;

    if (actions == NULL || actions->pickup_actions == NULL || actions->pickup_actions->item == NULL ||
        actions->pickup_actions->item->recalculate == NULL || actions->inventory == NULL || actions->status == NULL ||
        network->world == NULL || network->world->objects == NULL || network->world->maps == NULL) return -1;
    if ((owner->state.data_flags & 1u) == 0 && owner->work_698 == 0) {
        notifications.pickup.network = network;
        notifications.pickup.item = actions->pickup_actions->item;
        notifications.pickup.inventory = *actions->inventory;
        notifications.pickup.inventory.current_time = (uint32_t)binding->current_time;
        notifications.pickup.slot = binding->slot;
        notifications.pickup.serial = binding->serial;
        notifications.pickup.success = 1;
        notifications.activation = binding->base;
        memcpy(notifications.position, owner->state.integers + 3, sizeof(notifications.position));
        pickup = *notifications.pickup.item;
        pickup.inventory_updated = item_pickup_inventory_updated;
        pickup.effect = NULL;
        pickup.owner_updated = item_pickup_owner_updated;
        pickup.object_removed = item_pickup_object_removed;
        pickup.full = shovel_pickup_full;
        pickup.collected = item_pickup_collected;
        pickup.completed = shovel_pickup_completed;
        pickup.displayed = item_pickup_displayed;
        pickup.notification_context = &notifications;
        if (pickup.boxes == NULL && prepare_item_boxes(binding, &boxes, &loot) == 1) pickup.boxes = &boxes;
        object = cg_map_objects_first(network->world->objects, (unsigned)notifications.position[0],
                                        notifications.position[1], notifications.position[2], notifications.position[3]);
        while (object != NULL) {
            size_t next = object->next;
            int object_number = object->number;

            if (object->fields[0] == 2) {
                result = cg_character_pool_dig_item(pool, owner->number, object_number, &pickup);
                if (!notifications.pickup.success) binding->success = 0;
                if (result == -2) return -1;
                if (notifications.full) return 1;
                if (result == 1 && cg_map_objects_get(network->world->objects, object_number) == NULL) return 1;
                if (result != 0) break;
            }
            object = next == SIZE_MAX ? NULL : cg_map_objects_get(network->world->objects, (int)next);
        }
    }
    written = snprintf(text, sizeof(text), "%d", slot);
    if (written < 0 || (size_t)written >= sizeof(text) ||
        !cg_world_protocol_window(29, 0, 370, owner->map_object, text, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(network, binding->slot, packet, length)) binding->success = 0;
    return 1;
}

static void pickup_context_turned(void *context, cg_character_runtime *owner)
{
    pet_pickup_notifications *notifications = context;

    if (notifications->pickup->turned != NULL) {
        notifications->pickup->turned(notifications->pickup->notification_context, owner);
    }
}

static int reject_walk(cg_login_network *network, cg_login_connection *connection,
                        const cg_character_runtime *character)
{
    if (network->anitcheatingflg != 0 && character->work_4148 == 0) {
        connection->session.closing = 1;
        if (character->state.cdkey[0] != '\0' && network->disable_account != NULL) {
            network->disable_account(network->disable_account_context, character->state.cdkey);
        }
    }
    return 1;
}

static int32_t walk_signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static double check_walk_speed(cg_login_network *network, cg_login_connection *connection,
                                const cg_character_runtime *character, int32_t x, int32_t y,
                                const int32_t current_time[2])
{
    int32_t difference;
    int32_t seconds;
    double distance;
    double elapsed = 3.0;

    if (connection->walk_x == 0 || connection->walk_floor != character->state.integers[4]) return 0.0;
    difference = walk_signed_value(connection->walk_x == x ?
                        (uint32_t)connection->walk_y - (uint32_t)y :
                        (uint32_t)connection->walk_x - (uint32_t)x);
    distance = difference < 0 ? -(double)difference : (double)difference;
    seconds = walk_signed_value((uint32_t)current_time[0] - (uint32_t)connection->walk_time[0]);
    if (seconds < 3) {
        int32_t microseconds = walk_signed_value((uint32_t)current_time[1] - (uint32_t)connection->walk_time[1]);

        elapsed = (double)seconds + (double)microseconds / 1000000.0;
        if (elapsed <= 0.0) elapsed = 1.0;
    }
    if ((connection->walk_time[0] != 0 || connection->walk_time[1] != 0) && distance / elapsed > 4.85) {
        connection->walk_fast_count = walk_signed_value((uint32_t)connection->walk_fast_count + 1u);
        if (connection->walk_distance > network->highspeedmovenum && connection->walk_distance != 0) {
            int32_t numerator = walk_signed_value((uint32_t)connection->walk_fast_count * 100u);
            int32_t percent = walk_signed_value((uint32_t)((int64_t)numerator / connection->walk_distance));

            if (percent > 25) {
                ++connection->errors;
                if (percent >= connection->walk_fast_percent) {
                    connection->walk_fast_percent = percent;
                    connection->walk_fast_distance = connection->walk_distance;
                }
                connection->session.closing = 1;
                if (network->highspeedblock == 1) reject_walk(network, connection, character);
            }
        }
    }
    return distance;
}

static void finish_walk_speed(cg_login_connection *connection, const cg_character_runtime *character,
                                int32_t x, int32_t y, double distance, const int32_t current_time[2])
{
    double total = (double)connection->walk_distance + distance;

    connection->walk_time[0] = current_time[0];
    connection->walk_time[1] = current_time[1];
    connection->walk_x = x;
    connection->walk_y = y;
    connection->walk_floor = character->state.integers[4];
    connection->walk_distance = total >= (double)INT32_MIN && total < (double)INT32_MAX + 1.0 ?
                                    (int32_t)total : INT32_MIN;
}

static int receive_walk(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    const cg_login_walk_action_context *actions = network->walk_actions;
    cg_character_runtime *character;
    char **parts;
    char *commands;
    size_t size;
    size_t count;
    size_t length;
    int32_t x;
    int32_t y;
    int32_t sequence;
    double distance = 0.0;
    int result;

    if (strncmp(packet, "zA", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->state.integers[0] != 1 ||
        character->source != connection->loaded_character || connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    commands = malloc(size + 1);
    if (parts == NULL || commands == NULL) {
        free(parts);
        free(commands);
        return 0;
    }
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count) ||
        !cg_protocol_string_decode(count > 3 ? parts[3] : "", commands, size + 1)) {
        free(parts);
        free(commands);
        return 0;
    }
    x = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    y = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    sequence = cg_protocol_integer_decode(count > 4 ? parts[4] : NULL);
    free(parts);
    if (network->anitcheatingflg != 0) {
        distance = check_walk_speed(network, connection, character, x, y, current_time);
    }
    length = strlen(commands);
    if (length > 32) {
        result = reject_walk(network, connection, character);
        goto done;
    }
    if (character->work_4154 > 0 || character->work_698 != 0 || character->work_918 != sequence) {
        result = 1;
        goto done;
    }
    if (character->work_82c == 2 && commands[0] >= 'a' && commands[0] <= 'h') {
        result = reject_walk(network, connection, character);
        goto done;
    }
    if (actions == NULL || (actions->receive == NULL && actions->queue == NULL)) {
        result = 0;
        goto done;
    }
    if (actions->receive != NULL) {
        result = actions->receive(actions->context, connection->character_pool, character->number,
                                    x, y, commands, character->work_82c != 2);
    } else {
        cg_character_walk_queue_context queue = *actions->queue;
        cg_character_walk_step_context step;
        cg_character_walk_effect_context effects;
        walk_riding_binding binding;

        bind_walk_riding(network, &queue, &step, &effects, &binding);

        queue.current_time[0] = current_time[0];
        queue.current_time[1] = current_time[1];
        result = cg_character_pool_receive_walk(connection->character_pool, character->number,
                                                x, y, commands, character->work_82c != 2, &queue);
    }
done:
    if (network->anitcheatingflg != 0) finish_walk_speed(connection, character, x, y, distance, current_time);
    free(commands);
    return result;
}

static int receive_pickup(cg_login_network *network, int slot, char *packet, uint32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    const cg_login_pet_action_context *actions = network->pet_actions;
    char **parts;
    size_t size;
    size_t count;
    int32_t x;
    int32_t y;
    int32_t direction;
    cg_character_pickup_context current;
    cg_character_pet_pickup_context pet;
    cg_character_gold_pickup_context gold;
    cg_character_item_pickup_context item;
    cg_character_box_open_context boxes;
    cg_character_box_loot_context loot;
    item_activation_notifications box_notifications = {network, NULL, network->item_activation,
                                                        slot, connection->session.serial, (int32_t)current_time, 1};
    pet_pickup_notifications notifications = {0};
    int result;

    if (strncmp(packet, "fIM", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->pets_loaded ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    x = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    y = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    direction = cg_protocol_integer_decode(count > 3 ? parts[3] : NULL);
    free(parts);
    if (actions == NULL || actions->verify_position == NULL) return 0;
    actions->verify_position(actions->position_context, character, x, y);
    if (character->work_698 != 0) return 1;
    if (direction != character->state.integers[7]) {
        if ((actions->pickup == NULL || actions->pickup->turned == NULL) &&
            (actions->pickup_actions == NULL || actions->pickup_actions->turned == NULL) &&
            (network->world == NULL || network->world->objects == NULL ||
             network->world->object_display == NULL)) return 0;
        character->state.integers[7] = (int32_t)((uint32_t)direction & 7u);
        if (actions->pickup != NULL && actions->pickup->turned != NULL) {
            actions->pickup->turned(actions->pickup->context, character);
            return 1;
        }
        if (actions->pickup_actions != NULL && actions->pickup_actions->turned != NULL) {
            actions->pickup_actions->turned(actions->pickup_actions->notification_context, character);
            return 1;
        }
        return broadcast_entry_object(network, character);
    }
    if ((character->state.data_flags & 1u) != 0 || character->work_698 != 0) return 1;
    if (actions->pickup != NULL && actions->pickup->visit != NULL) {
        return cg_character_pool_pickup_search(connection->character_pool, connection->character_number,
                                                direction, actions->pickup) >= 0;
    }
    if (actions->pickup_actions == NULL || actions->pickup_actions->pet == NULL ||
        actions->pickup_actions->pet->recalculate == NULL || actions->status == NULL ||
        actions->skills == NULL || actions->inventory == NULL ||
        (actions->pickup_actions->pet->object_removed == NULL &&
         (network->world == NULL || network->world->objects == NULL))) return 0;
    if (actions->pickup_actions->gold != NULL &&
        ((actions->pickup_actions->gold->object_removed == NULL &&
          (network->world == NULL || network->world->objects == NULL)) ||
         (actions->pickup_actions->gold->object_updated == NULL &&
          (network->world == NULL || network->world->objects == NULL ||
           network->world->object_display == NULL)))) return 0;
    if (actions->pickup_actions->item != NULL &&
        (((actions->pickup_actions->item->item == NULL || actions->pickup_actions->item->attached == NULL) &&
          cg_character_pool_items(connection->character_pool) == NULL) ||
         actions->pickup_actions->item->recalculate == NULL ||
         (actions->pickup_actions->item->object_removed == NULL &&
          (network->world == NULL || network->world->objects == NULL)))) return 0;
    notifications.network = network;
    notifications.base = actions->pickup_actions->pet;
    notifications.pickup = actions->pickup_actions;
    notifications.inventory = *actions->inventory;
    notifications.inventory.current_time = current_time;
    notifications.slot = slot;
    notifications.serial = connection->session.serial;
    notifications.success = 1;
    pet = *notifications.base;
    pet.recalculate = pet_pickup_recalculate;
    pet.pet_loaded = pet_pickup_loaded;
    pet.pet_updated = pet_pickup_updated;
    pet.object_removed = pet_pickup_object_removed;
    pet.picked = pet_pickup_completed;
    pet.context = &notifications;
    current = *actions->pickup_actions;
    current.rejected = pet_pickup_rejected;
    current.turned = pickup_context_turned;
    current.notification_context = &notifications;
    current.pet = &pet;
    if (current.item != NULL) {
        notifications.item = current.item;
        item = *current.item;
        item.inventory_updated = item_pickup_inventory_updated;
        item.displayed = item_pickup_displayed;
        item.effect = item_pickup_effect;
        item.owner_updated = item_pickup_owner_updated;
        item.object_removed = item_pickup_object_removed;
        item.full = item_pickup_full;
        item.collected = item_pickup_collected;
        item.completed = item_pickup_completed;
        item.notification_context = &notifications;
        box_notifications.owner = character;
        if (item.boxes == NULL && prepare_item_boxes(&box_notifications, &boxes, &loot) == 1) item.boxes = &boxes;
        current.item = &item;
    }
    if (current.gold != NULL) {
        notifications.gold = current.gold;
        gold = *current.gold;
        gold.effect = gold_pickup_effect;
        gold.owner_updated = gold_pickup_owner_updated;
        gold.object_removed = gold_pickup_object_removed;
        gold.object_updated = gold_pickup_object_updated;
        gold.completed = gold_pickup_completed;
        gold.context = &notifications;
        current.gold = &gold;
    }
    result = cg_character_pool_pickup(connection->character_pool, connection->character_number, direction, &current);
    return result >= 0 && notifications.success && box_notifications.success;
}

static int send_skill_slot(cg_login_network *network, int slot, cg_character_runtime *character,
                            int skill_slot, const cg_login_entry_state_context *context)
{
    cg_world_skill_summary summary;
    char output[8216];
    size_t length;

    if (character->work_4148 != 0) return 1;
    if (skill_slot < 0 || (size_t)skill_slot >= character->skill_count) return 1;
    if (!cg_character_skill_summary_view(&character->state, character->skills + skill_slot,
            context->skills->skills, context->skills->jobs, context->skill_experience, &summary)) return 0;
    summary.slot = skill_slot;
    return cg_world_protocol_skill_summary(&summary, 1, output, sizeof(output), &length) &&
            cg_login_network_emit(network, slot, output, length);
}

static void renew_pet_skill_sequence(cg_character_pet *pet, int slot)
{
    int32_t maximum = 0;
    int i;

    for (i = 0; i < 10; ++i) {
        if (i != slot && pet->skills[i] != -1 && pet->skill_sequences[i] > maximum) {
            maximum = pet->skill_sequences[i];
        }
    }
    pet->skill_sequences[slot] = maximum == INT32_MAX ? INT32_MIN : maximum + 1;
}

static int receive_pet_skill_order(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    cg_character_pet_slot *pet;
    const cg_login_entry_state_context *context;
    char **parts;
    size_t size;
    size_t count;
    int32_t pet_slot;
    int32_t source;
    int32_t destination;
    int32_t temporary;
    int limit;

    if (strncmp(packet, "HJQp", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    character = item_target_character(network, slot);
    if (character == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    pet_slot = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    source = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    destination = cg_protocol_integer_decode(count > 3 ? parts[3] : NULL);
    free(parts);
    pet = cg_character_pool_pet(connection->character_pool, character->number, 0, pet_slot);
    if (pet == NULL || pet->pet.fields[0] != 3) return 1;
    if (network->inventory_actions == NULL || network->inventory_actions->state == NULL) return 0;
    context = network->inventory_actions->state;
    if (context->pet_skills == NULL) return 0;
    limit = pet->pet.fields[52] < 10 ? pet->pet.fields[52] : 10;
    if (source >= 0 && source < limit && pet->pet.skills[source] >= 0) {
        if (destination < 0) destination = source == 0 ? 1 : source - 1;
        if (destination < limit) {
            temporary = pet->pet.skills[destination];
            pet->pet.skills[destination] = pet->pet.skills[source];
            pet->pet.skills[source] = temporary;
            renew_pet_skill_sequence(&pet->pet, source);
            renew_pet_skill_sequence(&pet->pet, destination);
        }
    }
    return cg_login_network_send_pet_skills(network, slot, connection->session.serial,
                                            pet_slot, context->pet_skills);
}

static int receive_skill_order(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *character;
    const cg_login_entry_state_context *context;
    char **parts;
    size_t size;
    size_t count;
    size_t i;
    int32_t source;
    int32_t destination;
    int32_t sequence = 2000000000;
    int success = 1;

    if (strncmp(packet, "Noeb", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    character = item_target_character(network, slot);
    if (character == NULL) return 1;
    if (character->skills == NULL || character->skill_count > INT_MAX ||
        network->inventory_actions == NULL || network->inventory_actions->state == NULL) return 0;
    context = network->inventory_actions->state;
    if (context->skills == NULL || context->skills->skills == NULL || context->skills->jobs == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    source = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    destination = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    free(parts);
    if (source < 0 || (size_t)source >= character->skill_count || character->skills[source].id < 0) {
        return send_skill_slot(network, slot, character, 0, context);
    }
    if (destination < 0) {
        destination = -1;
        for (i = 0; i < character->skill_count; ++i) {
            int32_t current;

            if ((int32_t)i == source || character->skills[i].id < 0) continue;
            current = character->skills[i].sequence;
            if (destination < 0 ||
                (sequence < character->skills[source].sequence ? sequence < current :
                    character->skills[source].sequence < current && current < sequence)) {
                destination = (int32_t)i;
                sequence = current;
            }
        }
    } else if ((size_t)destination < character->skill_count && character->skills[destination].id >= 0) {
        sequence = character->skills[destination].sequence;
    } else destination = -1;
    if (destination < 0) return send_skill_slot(network, slot, character, 0, context);
    character->skills[destination].sequence = character->skills[source].sequence;
    character->skills[source].sequence = sequence;
    if (!send_skill_slot(network, slot, character, destination, context)) success = 0;
    if (!send_skill_slot(network, slot, character, source, context)) success = 0;
    return success;
}

static int apply_character_action(cg_login_network *network, int slot,
                                    cg_character_runtime *character, int32_t action)
{
    const cg_login_character_action_context *context = network->character_actions;
    cg_login_connection *connection = network->connections + slot;
    const cg_login_selection_context *selection = NULL;
    int32_t previous_image;
    int32_t previous_effects[3];
    int32_t values[3] = {0, 0, 0};
    int result;

    if (action == 70) return cg_login_network_dismount(network, character) >= 0;
    if (action == 61 || action == 62) {
        if (action == 61 && character->work_7fc == 0) return 1;
        if (context == NULL || context->recalculate == NULL) {
            if (network->inventory_actions == NULL || network->inventory_actions->selection == NULL ||
                character->work_698 != 0) return 0;
            selection = network->inventory_actions->selection;
            if (selection->calculation == NULL) return 0;
        }
        previous_image = character->state.integers[1];
        memcpy(previous_effects, character->head_effects, sizeof(previous_effects));
        character->work_7f8 = action == 61 ? walk_signed_value((uint32_t)character->work_7f8 + 1u) : 0;
        if (selection != NULL) {
            if (!cg_character_pool_recalculate_login(connection->character_pool, character->number,
                    selection->calculation) ||
                !cg_character_pool_prepare_head_covers(connection->character_pool, character->number,
                    selection->head_covers, selection->head_gear, selection->head_mode)) return 0;
        } else if (!context->recalculate(context->context, character)) return 0;
        if (!cg_character_pool_refresh_image(connection->character_pool, character->number, NULL)) return 0;
        if (previous_image == character->state.integers[1] &&
            memcmp(previous_effects, character->head_effects, sizeof(previous_effects)) == 0) return 1;
        values[0] = character->state.integers[1];
        if (action == 62 && character->work_8a8 <= 0 && character->head_effects[0] != -1) {
            values[1] = character->head_effects[0];
        }
        return cg_login_network_broadcast_parameters(network, slot, 60, 1, values);
    }
    if (action < 2 || action > 39) return 1;
    if (cg_morph_puk2_allowed(context == NULL ? NULL : context->morphs, character->state.integers[2]) &&
        (action == 7 || (action >= 11 && action <= 19))) action = 31;
    if (action > 19 && action != 30 && action != 31) {
        if (network->world == NULL || network->world->objects == NULL) return 0;
        result = dispatch_player_event(network, slot,
                    cg_map_objects_get(network->world->objects, character->map_object), action, 0, NULL, 0);
    } else result = cg_login_network_broadcast_action(network, slot, action, 0);
    character->work_77c = action;
    return result;
}

static int receive_character_parameter(cg_login_network *network, int slot, char *packet,
                                        const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    char **parts;
    size_t size;
    size_t count;
    size_t i;
    int32_t fields[3];
    int action_request = strncmp(packet, "MIS", 3) == 0;

    if ((!action_request && strncmp(packet, "klF", 3) != 0) ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    character = item_target_character(network, slot);
    if (character == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    for (i = 0; i < 3; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    free(parts);
    if (network->pet_actions != NULL && network->pet_actions->verify_position != NULL) {
        network->pet_actions->verify_position(network->pet_actions->position_context, character, fields[0], fields[1]);
    } else if (network->walk_actions != NULL && network->walk_actions->queue != NULL) {
        cg_character_walk_queue_context queue = *network->walk_actions->queue;
        cg_character_walk_step_context step;
        cg_character_walk_effect_context effects;
        walk_riding_binding riding;

        bind_walk_riding(network, &queue, &step, &effects, &riding);
        queue.current_time[0] = current_time[0];
        queue.current_time[1] = current_time[1];
        if (queue.verify_position != NULL) queue.verify_position(queue.context, character, fields[0], fields[1]);
        else if (!cg_character_pool_verify_walk(connection->character_pool, character->number,
                    fields[0], fields[1], &queue)) return 0;
    } else return 0;
    if (action_request) return apply_character_action(network, slot, character, fields[2]);
    character->work_7ec = fields[2];
    return broadcast_player_event(network, slot, 46, 1, 1, fields[2], NULL);
}

static int receive_position(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *character;
    char output[32];
    size_t length;

    if (strncmp(packet, "ih", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    character = item_target_character(network, slot);
    if (character == NULL || character->work_698 != 0) return 1;
    character->state.integers[247] = character->state.integers[247] == 0;
    if (character->work_4148 != 0) return 1;
    return cg_world_protocol_ov(character->state.integers[247], output, sizeof(output), &length) &&
            cg_login_network_emit(network, slot, output, length);
}

static int receive_own_title(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    const cg_character_snapshot *source;
    const cg_login_character_status_context *status;
    char **parts;
    char *text;
    char output[4096];
    size_t size;
    size_t count;
    size_t length;
    int guild_id;
    int success = 1;

    if (strncmp(packet, "ACwB", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if ((character->state.data_flags & 1u) != 0) return 1;
    if (network->inventory_actions == NULL || network->inventory_actions->state == NULL ||
        network->inventory_actions->state->status == NULL || character->source == NULL) return 0;
    status = network->inventory_actions->state->status;
    source = character->source->character;
    if (source == NULL || source->count != 431 || source->values == NULL) return 0;
    guild_id = character->state.guild_id;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    text = malloc(size + 1);
    if (parts == NULL || text == NULL) {
        free(parts);
        free(text);
        return 0;
    }
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count) ||
        !cg_protocol_string_decode(count > 1 ? parts[1] : "", text, size + 1)) {
        free(parts);
        free(text);
        return 0;
    }
    free(parts);
    cg_character_login_set_own_title(&character->state, text, NULL);
    free(text);
    if (network->world != NULL && !broadcast_entry_object(network, character)) success = 0;
    if (!cg_login_network_send_status_mask(network, slot, 0x40000000, status)) success = 0;
    if (guild_id != -1) {
        if (network->guild_parameters_updated != NULL) {
            if (!network->guild_parameters_updated(network->guild_parameters_context, character, 0x72)) success = 0;
        } else if (!guild_parameters_notify(network, character, 0x72)) success = 0;
    } else if (character->work_4148 == 0 && network->upstream_emit != NULL) {
        if (!cg_login_protocol_addressbook_update(character->state.cdkey, character->state.integers[49],
                network->upstream_number, character->state.integers[8], character->state.own_title,
                character->state.integers[53], -1, connection->session.serial,
                output, sizeof(output), &length) ||
            !network->upstream_emit(network->upstream_context, network->upstream_slot, output, length)) success = 0;
    }
    return success;
}

static int receive_title(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    const cg_login_entry_state_context *state;
    cg_character_runtime *character;
    char **parts;
    size_t size;
    size_t count;
    size_t command_length;
    int32_t title_slot;
    int deleting;
    int success = 1;

    if (strncmp(packet, "zGp", 3) == 0) {
        command_length = 3;
        deleting = 0;
    } else if (strncmp(packet, "tj", 2) == 0) {
        command_length = 2;
        deleting = 1;
    } else return -1;
    if (packet[command_length] != '\0' && packet[command_length] != ' ' &&
        packet[command_length] != '\x17' && packet[command_length] != '\r' &&
        packet[command_length] != '\n') return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if ((character->state.data_flags & 1u) != 0) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    title_slot = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    if (title_slot < (deleting ? 0 : -1) || title_slot >= 48) return 1;
    if (network->inventory_actions == NULL || network->inventory_actions->state == NULL) return 0;
    state = network->inventory_actions->state;
    if (state->titles == NULL || state->status == NULL ||
        (state->titles->count != 0 && state->titles->entries == NULL)) return 0;
    if (title_slot >= 0 && (character->titles[title_slot].id < 0 ||
        cg_title_names_find_index(state->titles, character->titles[title_slot].id) < 0)) {
        if (deleting) return 1;
    } else if (deleting) {
        character->titles[title_slot].id = -1;
        character->titles[title_slot].maker = -1;
        if (character->state.integers[62] == title_slot) {
            character->state.integers[62] = -1;
            if (network->world != NULL && !broadcast_entry_object(network, character)) success = 0;
        }
    } else {
        character->state.integers[62] = title_slot;
    }
    if (character->work_4148 == 0 && !cg_login_network_send_titles(network, slot,
            connection->session.serial, state->titles)) success = 0;
    if (!cg_login_network_send_status_mask(network, slot, 0x10000000, state->status)) success = 0;
    if (!deleting && network->world != NULL && !broadcast_entry_object(network, character)) success = 0;
    return success;
}

static int receive_pet_name(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    cg_character_pet_slot *pet;
    cg_world_pet_status status = {0};
    char **parts;
    char *name;
    char output[1048];
    size_t size;
    size_t count;
    size_t length;
    int32_t pet_slot;
    int changed;

    if (strncmp(packet, "ycX", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state || !character->pets_loaded ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    name = malloc(size + 1);
    if (parts == NULL || name == NULL) {
        free(parts);
        free(name);
        return 0;
    }
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count) ||
        !cg_protocol_string_decode(count > 2 ? parts[2] : "", name, size + 1)) {
        free(parts);
        free(name);
        return 0;
    }
    pet_slot = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    pet = cg_character_pool_pet(connection->character_pool, character->number, 0, pet_slot);
    if (pet == NULL) {
        free(name);
        return 1;
    }
    changed = cg_character_pet_rename(&pet->pet, character->state.cdkey, name);
    free(name);
    if (changed < 0) return 0;
    if (changed == 0) {
        const char *message = network->pet_name_locked_message;

        if (character->work_4148 != 0) return 1;
        if (message == NULL) {
            const cg_localized_messages *messages = network->pet_actions == NULL ? NULL : network->pet_actions->messages;

            message = cg_localized_message_get(messages, 784);
        }
        return cg_world_protocol_zd(message, output, sizeof(output), &length) &&
                cg_login_network_emit(network, slot, output, length);
    }
    if (character->work_4148 == 0) {
        memcpy(status.own_title, pet->pet.strings[1], sizeof(status.own_title));
        if (!cg_world_protocol_pet_status(pet_slot, &status, 0x800000, output, sizeof(output), &length) ||
            !cg_login_network_emit(network, slot, output, length)) return 0;
    }
    if (character->display_pet == pet_slot && character->work_82c == 0 && network->world != NULL &&
        !broadcast_entry_object(network, character)) return 0;
    if (pet->pet.fields[70] == 3 && network->world != NULL) {
        const cg_map_object *object = cg_map_objects_get(network->world->objects, pet->map_object);

        if (object == NULL || object->fields[0] != 1 || object->fields[1] != pet->number ||
            !broadcast_map_object(network, &character->state, object)) return 0;
    }
    return 1;
}

static int receive_growth(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    const cg_login_growth_context *growth = network->growth;
    char **parts;
    int32_t fields[2];
    size_t count;
    size_t size;
    size_t length;
    int pet_request;
    int changed;
    int success = 1;

    if (strncmp(packet, "IHw", 3) == 0 &&
        (packet[3] == '\0' || packet[3] == ' ' || packet[3] == '\x17' ||
         packet[3] == '\r' || packet[3] == '\n')) pet_request = 0;
    else if (strncmp(packet, "kjSK", 4) == 0 &&
        (packet[4] == '\0' || packet[4] == ' ' || packet[4] == '\x17' ||
         packet[4] == '\r' || packet[4] == '\n')) pet_request = 1;
    else return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    if (character->work_698 != 0) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    fields[0] = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    fields[1] = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    free(parts);
    if (pet_request) {
        cg_character_pet_slot *pet;

        if ((uint32_t)fields[0] >= 5u) return 1;
        if (!character->pets_loaded) return 0;
        pet = cg_character_pool_pet(connection->character_pool, character->number, 0, fields[0]);
        changed = 0;
        if (pet != NULL && (character->state.data_flags & 1u) == 0) {
            if ((uint32_t)fields[1] < 5u && pet->pet.fields[42] > 0 &&
                (growth == NULL || growth->calculation == NULL ||
                 growth->loyalty == NULL || growth->status == NULL || growth->pet_audit == NULL)) return 0;
            changed = cg_character_pet_allocate_point(&pet->pet, fields[1]);
        }
        if (changed < 0) return 0;
        if (changed > 0) {
            const cg_character_login_calculation_context *calculation = growth->calculation;

            if (!cg_character_pool_recalculate_pet(connection->character_pool,
                    connection->character_number, fields[0], calculation->stats,
                    calculation->suits, calculation->limits, growth->loyalty, calculation->riding_options)) return 0;
            if (character->work_4148 == 0) {
                if (!cg_login_network_send_pet_status(network, slot, connection->session.serial,
                        fields[0], 0x7c50, growth->status->experience,
                        growth->status->use_custom_experience, growth->status->maximum_level)) success = 0;
                if (!cg_login_network_send_pet_details(network, slot, connection->session.serial,
                        fields[0], (int32_t)(2u << fields[1]))) success = 0;
            }
            {
                static const char *messages[5] = {"VtlUp", "StrUp", "TghUp", "QuiUp", "MgcUp"};

                growth->pet_audit(growth->audit_context, character, pet, messages[fields[1]]);
            }
        }
        if (!cg_login_network_send_pet_points(network, slot, connection->session.serial, fields[0], 1)) success = 0;
        return success;
    }
    if ((uint32_t)fields[0] < 5u && character->state.integers[42] > 0 &&
        (character->state.data_flags & 1u) == 0 &&
        (growth == NULL || growth->calculation == NULL || growth->status == NULL)) return 0;
    changed = cg_character_allocate_point(&character->state, fields[0]);
    if (changed < 0) return 0;
    if (changed > 0) {
        cg_world_character_status status;
        char packet_out[1032];

        if (!cg_character_pool_recalculate_login(connection->character_pool,
                connection->character_number, growth->calculation)) return 0;
        if (character->work_4148 == 0) {
            if (!cg_character_pool_status_view(connection->character_pool, connection->character_number,
                    growth->status->experience, growth->status->use_custom_experience,
                    growth->status->maximum_level, &status) ||
                !cg_world_protocol_character_status(&status, (int32_t)((0x20u << fields[0]) | 0x1f0014u),
                    growth->status->mode, packet_out, sizeof(packet_out), &length) ||
                !cg_login_network_emit(network, slot, packet_out, length)) success = 0;
        }
        cg_login_network_character_party(network, character);
    }
    if (character->work_4148 == 0) {
        char packet_out[128];

        if (!cg_world_protocol_kg(character->state.integers[42], packet_out, sizeof(packet_out), &length) ||
            !cg_login_network_emit(network, slot, packet_out, length)) success = 0;
    }
    return success;
}

static int receive_client_report(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    const cg_character_runtime *character;
    char *value;
    char *end;
    char saved;
    int32_t report;

    if (strncmp(packet, "PGXE", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\r' && packet[4] != '\n')) return -1;
    value = packet + 4;
    if (*value == ' ') ++value;
    end = value + strcspn(value, " \r\n");
    saved = *end;
    *end = '\0';
    report = cg_protocol_integer_decode(value);
    *end = saved;
    if (report != 1) return 1;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL) return 1;
    if ((character->state.data_flags & 1u) == 0) {
        if (network->macro_user_down == 1) connection->session.closing = 1;
    } else if (character->state.integers[0] == 1 && character->work_4148 == 0) {
        char response[1024];
        size_t length;

        if (cg_world_protocol_zd(cg_localized_message_get(network->macro_messages, 1382),
                                response, sizeof(response), &length)) {
            cg_login_network_emit(network, slot, response, length);
        }
    }
    return 1;
}

static int receive_client_clock(cg_login_network *network, int slot, const char *packet,
                                uint32_t current_time)
{
    cg_login_connection *connection = network->connections + slot;
    const cg_character_runtime *character;

    if (strncmp(packet, "DE", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (network->fctime == 0 || network->fccount == 0 || connection->session.phase != 1) return 1;
    if (connection->fc_deadline == 0) {
        connection->fc_start = current_time;
        connection->fc_count = 0;
        return 1;
    }
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || (character->state.data_flags & 1u) != 0 ||
        connection->fc_start == current_time) return 1;
    if (connection->fc_deadline - 5u < current_time) {
        connection->fc_count = 0;
    } else {
        ++connection->fc_count;
        if (connection->fc_count == 1) connection->fc_start = current_time;
        if (connection->fc_count >= network->fccount) {
            if (network->unfair_user_down == 1) {
                connection->session.closing = 1;
                return 1;
            }
            connection->fc_count = 0;
        }
    }
    connection->fc_deadline = current_time + (uint32_t)network->fctime;
    return 1;
}

static void check_client_clock(cg_login_network *network, cg_login_connection *connection,
                                uint32_t current_time)
{
    const cg_character_runtime *character;

    if (network->fctime == 0 || network->fccount == 0 || network->fcwait == 0 ||
        connection->session.phase != 1) return;
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || character->state.integers[0] != 1 || character->work_4148 != 0 ||
        (character->state.data_flags & 1u) != 0) return;
    if (connection->fc_deadline == 0) {
        connection->fc_deadline = current_time + (uint32_t)network->fctime;
    } else if (connection->fc_deadline + (uint32_t)network->fcwait < current_time &&
                network->unfair_user_down == 1) {
        connection->session.closing = 1;
    }
}

static int receive_logout(cg_login_network *network, int slot, const char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    cg_character_bundle *prepared = NULL;
    char response[128];
    size_t length;
    time_t current;
    int result = cg_login_protocol_logout_decode(packet);

    if (result != 1) return result;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2) return 1;
    if (connection->session.phase != 1) {
        return cg_login_protocol_logout_reply("failed", "Not Logged in\n",
                                                response, sizeof(response), &length) &&
                cg_login_network_emit(network, slot, response, length);
    }
    character = cg_character_pool_get(connection->character_pool, connection->character_number);
    if (character == NULL || connection->loaded_character == NULL ||
        character->source != connection->loaded_character ||
        connection->world_character != &character->state ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0 ||
        network->prepare_logout == NULL) return 0;
    current = time(NULL);
    if (current < 0 || (uintmax_t)current > UINT32_MAX) return 0;
    result = network->prepare_logout(network->logout_context, character, (uint32_t)current, &prepared);
    if (prepared == connection->loaded_character) return 0;
    if (result && prepared != NULL &&
        cg_login_network_submit_save(network, slot, connection->session.serial, prepared)) return 1;
    cg_character_bundle_free(prepared);
    return connection->session.phase == 4;
}

static int receive_creation(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_creation creation;
    cg_character_item crystal = {0};
    cg_character_bundle *prepared;
    const char *message;
    char response[8192];
    size_t length;
    int32_t serial = connection->session.serial;
    time_t current;
    int result;

    if (strncmp(packet, "aSEl", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\r' && packet[4] != '\n') ||
        network->creation_options == NULL) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2) return 1;
    if (connection->session.phase != 0) {
        message = "Not NOTLOGIN State\n";
        goto failed;
    }
    if (!connection->session.authorized) {
        message = "authorization required\n";
        goto failed;
    }
    result = cg_login_protocol_creation_decode(packet, &creation, &message);
    if (result < 0) return 0;
    if (result == 0) goto failed;
    current = time(NULL);
    if (current < 0 || (uintmax_t)current > UINT32_MAX || network->create_water_crystal == NULL ||
        !network->create_water_crystal(network->creation_context, (uint32_t)current, &crystal) ||
        !cg_character_creation_bundle(&creation, connection->session.cdkey, network->creation_options,
                                        &crystal, (uint32_t)current, &prepared)) {
        message = "create error\n";
        goto failed;
    }
    if (cg_login_network_submit_create(network, slot, serial, prepared)) return 1;
    cg_character_bundle_free(prepared);
    return connection->session.phase == 3;

failed:
    return cg_login_protocol_create_reply("failed", -1, message,
                                            response, sizeof(response), &length) &&
            cg_login_network_emit(network, slot, response, length);
}

static void mark_connection_drop(cg_login_connection *connection)
{
    cg_character_runtime *character = cg_character_pool_get(connection->character_pool,
                                                            connection->character_number);

    if (character != NULL) character->state.data_flags |= 1u << 9;
}

static void disconnect_character(cg_login_network *network, size_t slot)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *character;
    time_t current;
    int result;

    if (connection->session.phase == 1 && connection->loaded_character != NULL &&
        connection->character_pool != NULL && network->prepare_logout != NULL) {
        connection->session.closing = 1;
        if (connection->disconnect_bundle == NULL) {
            cg_character_bundle *prepared = NULL;

            character = cg_character_pool_get(connection->character_pool, connection->character_number);
            current = time(NULL);
            if (character == NULL || current < 0 || (uintmax_t)current > UINT32_MAX) return;
            result = network->prepare_logout(network->logout_context, character, (uint32_t)current, &prepared);
            if (prepared == connection->loaded_character) return;
            if (!result || prepared == NULL) {
                cg_character_bundle_free(prepared);
                return;
            }
            connection->disconnect_bundle = prepared;
        }
        connection->session.closing = 0;
        result = cg_login_network_submit_save(network, (int)slot, connection->session.serial,
                                                connection->disconnect_bundle);
        connection->session.closing = 1;
        if (!result) return;
        connection->disconnect_bundle = NULL;
    }
    if (connection->session.phase == 4 && connection->loaded_character != NULL) {
        connection->session.closing = 1;
        if (connection->socket_fd >= 0) close(connection->socket_fd);
        connection->socket_fd = -1;
        return;
    }
    cg_login_network_detach(network, slot);
}

static int selected_account_present(const cg_login_network *network, const char *cdkey)
{
    size_t i;

    for (i = 0; i < network->count; ++i) {
        const cg_login_connection *connection = network->connections + i;

        if (connection->character_pool != NULL &&
            cg_character_pool_find_cdkey(connection->character_pool, cdkey, -1) != NULL) return 1;
    }
    return 0;
}

static void collect_upstream(cg_login_network *network)
{
    char ip[16];
    int socket_fd = cg_login_upstream_collect(network->upstream, ip);
    int slot;

    if (socket_fd < 0) return;
    if (network->upstream_slot >= 0) {
        close(socket_fd);
        return;
    }
    slot = cg_login_network_attach(network, socket_fd, ip);
    if (slot < 0) {
        close(socket_fd);
        cg_login_upstream_connected(network->upstream, 0);
        return;
    }
    if (!cg_login_network_bind_upstream(network, slot, network->upstream_name,
                                        network->upstream_password, network->upstream_number)) {
        cg_login_network_detach(network, (size_t)slot);
        cg_login_upstream_connected(network->upstream, 0);
    }
}

static int tick_walk_queues(cg_login_network *network, const int32_t current_time[2])
{
    cg_character_walk_queue_context queue;
    cg_character_walk_step_context step;
    cg_character_walk_effect_context effects;
    walk_riding_binding binding;
    periodic_item_notifications periodic_binding = {network, 1};
    cg_character_periodic_item_context periodic;
    size_t i;

    if (network->walk_actions == NULL || network->walk_actions->queue == NULL) return 1;
    queue = *network->walk_actions->queue;
    bind_walk_riding(network, &queue, &step, &effects, &binding);
    queue.current_time[0] = current_time[0];
    queue.current_time[1] = current_time[1];
    if (queue.periodic_item == NULL && prepare_periodic_item(&periodic_binding, &periodic)) queue.periodic_item = &periodic;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;
        size_t previous;

        if (connection->socket_fd < 0 || connection->character_pool == NULL) continue;
        for (previous = 0; previous < i; ++previous) {
            if (network->connections[previous].socket_fd >= 0 &&
                network->connections[previous].character_pool == connection->character_pool) break;
        }
        if (previous == i) {
            cg_character_walk_queue_context current = queue;

            if (current.periodic_item == &periodic && cg_character_pool_items(connection->character_pool) == NULL) {
                current.periodic_item = NULL;
            }
            if (!cg_character_pool_tick_walk(connection->character_pool, &current)) return 0;
        }
    }
    return periodic_binding.success;
}

int cg_login_network_step(cg_login_network *network)
{
    cg_login_job job;
    char packet[65536];
    size_t slot;
    unsigned completed = 0;
    uint32_t current_time;
    struct timeval clock_value;
    int32_t walk_time[2];

    if (network == NULL || network->connections == NULL || network->queue == NULL) return 0;
    if (gettimeofday(&clock_value, NULL) != 0) return 0;
    current_time = (uint32_t)clock_value.tv_sec;
    walk_time[0] = current_time <= INT32_MAX ? (int32_t)current_time : -1 - (int32_t)(UINT32_MAX - current_time);
    walk_time[1] = (int32_t)clock_value.tv_usec;
    network->current_time = walk_time[0];
    network->current_microseconds = walk_time[1];
    collect_upstream(network);
    while (completed < 100 && cg_login_queue_collect(network->queue, &job)) {
        if (job.kind == CG_LOGIN_JOB_GUILD_DISSOLVE) {
            cg_login_job_clear(&job);
            ++completed;
            continue;
        }
        if (job.slot >= 0 && (size_t)job.slot < network->count) {
            cg_login_session *session = &network->connections[job.slot].session;

            if (job.kind == CG_LOGIN_JOB_SELECT && job.result > 0 && session->active &&
                !session->closing && session->serial == job.serial &&
                selected_account_present(network, job.cdkey)) {
                job.result = 0;
                memcpy(job.message, "locked", 7);
            }
            if ((job.kind == CG_LOGIN_JOB_LIST || job.kind == CG_LOGIN_JOB_SELECT) && job.result <= 0 &&
                strncmp(job.message, "locked:", 7) == 0 && session->active &&
                !session->closing && session->serial == job.serial &&
                network->upstream_emit != NULL) {
                size_t length;

                if (cg_login_protocol_lock_check(job.message + 7, job.cdkey,
                                                    packet, sizeof(packet), &length)) {
                    network->upstream_emit(network->upstream_context,
                                            network->upstream_slot, packet, length);
                }
            }
            if (job.kind == CG_LOGIN_JOB_CHECKPOINT) {
                cg_login_connection *connection = network->connections + job.slot;
                cg_character_runtime *character = cg_character_pool_get(
                    connection->character_pool, connection->character_number);

                if (session->serial == job.serial && character != NULL &&
                    character->source == connection->loaded_character &&
                    character->state.integers[49] == job.selection.registration &&
                    strcmp(character->state.cdkey, job.cdkey) == 0) {
                    character->other_flags &= ~UINT32_C(4);
                }
            } else if (job.kind == CG_LOGIN_JOB_SELECT && job.result > 0 && session->active &&
                !session->closing && session->serial == job.serial) {
                cg_login_connection *connection = network->connections + job.slot;

                cg_character_bundle_free(connection->loaded_character);
                connection->loaded_character = job.bundle;
                connection->session.trial = job.trial;
                if (network->selection_ready != NULL) {
                    network->selection_ready(network->selection_context, job.slot, &job);
                }
                job.bundle = NULL;
            } else {
                if (job.kind == CG_LOGIN_JOB_SAVE && session->serial == job.serial) {
                    cg_login_connection *connection = network->connections + job.slot;

                    if (connection->character_pool != NULL) {
                        cg_character_runtime *character = cg_character_pool_get(
                            connection->character_pool, connection->character_number);

                        if (character != NULL) finish_guild_save(network, character);
                        cg_character_pool_release(connection->character_pool, connection->character_number);
                    }
                    connection->character_pool = NULL;
                    connection->character_number = -1;
                    connection->world_character = NULL;
                    cg_character_bundle_free(connection->loaded_character);
                    connection->loaded_character = NULL;
                }
                cg_login_service_complete(&network->connections[job.slot].session,
                    job.slot, &job, cg_login_network_emit, network);
                if (job.kind == CG_LOGIN_JOB_SAVE && session->serial == job.serial &&
                    network->connections[job.slot].socket_fd < 0) {
                    cg_login_network_detach(network, (size_t)job.slot);
                }
            }
        }
        cg_login_job_clear(&job);
        ++completed;
    }
    if (network->upstream_slot >= 0 && (size_t)network->upstream_slot < network->count) {
        int upstream_slot = network->upstream_slot;
        cg_login_connection *connection = network->connections + upstream_slot;
        int read_count;

        for (read_count = 0; connection->socket_fd >= 0 &&
             read_count < network->saac_read_count; ++read_count) {
            size_t length;
            int result = cg_protocol_stream_next(&connection->input, packet, sizeof(packet), &length);

            if (result <= 0) {
                if (result < 0) connection->session.closing = 1;
                break;
            }
            if (!cg_login_network_upstream_receive(network, upstream_slot, packet) &&
                connection->errors != UINT_MAX) ++connection->errors;
            if (network->upstream_slot != upstream_slot) break;
        }
    }
    if (!tick_walk_queues(network, walk_time) || !tick_pet_mail(network, walk_time)) return 0;
    for (slot = 0; slot < network->count; ++slot) {
        cg_login_connection *connection = network->connections + slot;
        size_t available;
        size_t length;
        ssize_t received;
        int result;

        if (connection->socket_fd < 0) continue;
        if (!submit_pending_unlock(network, (int)slot)) continue;
        if (connection->session.closing || network->error_limit < 0 ||
            connection->errors > (unsigned)network->error_limit) goto disconnected;
        if (connection->close_after_output) goto flush_output;
        available = connection->input.capacity - connection->input.used;
        if (available != 0) {
            received = cg_network_receive(connection->socket_fd,
                connection->input.data + connection->input.used, available);
            if (received == -1) {
                mark_connection_drop(connection);
                goto disconnected;
            }
            if (received == 0) goto disconnected;
            if (received > 0) {
                connection->input.used += (size_t)received;
                connection->last_receive = current_time;
            }
        }
        if ((int)slot != network->upstream_slot && current_time - connection->last_receive > 120u) {
            mark_connection_drop(connection);
            goto disconnected;
        }
        if (connection->compression_state == 0 && connection->input.used != 0) {
            static const unsigned char header[] = "XCNY \n";
            size_t size = connection->input.used < 6 ? connection->input.used : 6;

            if (memcmp(connection->input.data, header, size) != 0) {
                connection->compression_state = -1;
            } else if (size == 6) {
                memmove(connection->input.data, connection->input.data + 6, connection->input.used - 6);
                connection->input.used -= 6;
                connection->input.scanned_size = 0;
                connection->compression_state = 1;
            } else goto flush_output;
        }
        result = cg_protocol_stream_next(&connection->input, packet, sizeof(packet), &length);
        if (result < 0) goto disconnected;
        if (result > 0 && packet[0] != '\n' &&
            !(packet[0] == '\r' && packet[1] == '\n')) {
            int handled;

            if ((int)slot == network->upstream_slot) {
                handled = cg_login_network_upstream_receive(network, (int)slot, packet);
            } else {
                handled = receive_client_report(network, (int)slot, packet);
                if (handled < 0) handled = receive_client_clock(network, (int)slot, packet, current_time);
                if (handled < 0) handled = receive_logout(network, (int)slot, packet);
                if (handled < 0) handled = receive_creation(network, (int)slot, packet);
                if (handled < 0) handled = receive_walk(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_party(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_item_activation(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_item_use(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_profile_query(network, (int)slot, packet);
                if (handled < 0) handled = receive_battle_command(network, (int)slot, packet);
                if (handled < 0) handled = receive_watch_start(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_watch_window(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_party_window(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_guild_window(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_shovel_window(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_profile_window(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_bank_window(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_bank_page(network, (int)slot, packet);
                if (handled < 0) handled = receive_pet_skill_order(network, (int)slot, packet);
                if (handled < 0) handled = receive_skill_order(network, (int)slot, packet);
                if (handled < 0) handled = receive_character_parameter(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_position(network, (int)slot, packet);
                if (handled < 0) handled = receive_own_title(network, (int)slot, packet);
                if (handled < 0) handled = receive_title(network, (int)slot, packet);
                if (handled < 0) handled = receive_pet_name(network, (int)slot, packet);
                if (handled < 0) handled = receive_pet_swap(network, (int)slot, packet, current_time);
                if (handled < 0) handled = receive_pet_states(network, (int)slot, packet, current_time);
                if (handled < 0) handled = receive_pet_drop(network, (int)slot, packet, current_time);
                if (handled < 0) handled = receive_item_drop(network, (int)slot, packet, current_time);
                if (handled < 0) handled = receive_gold_drop(network, (int)slot, packet, current_time);
                if (handled < 0) handled = receive_pickup(network, (int)slot, packet, current_time);
                if (handled < 0) handled = receive_growth(network, (int)slot, packet);
                if (handled < 0) handled = receive_client_timing(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_skill(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_recipe_list(network, (int)slot, packet);
                if (handled < 0) handled = receive_item_targets(network, (int)slot, packet);
                if (handled < 0) handled = receive_trade_targets(network, (int)slot, packet);
                if (handled < 0) handled = receive_addressbook_exchange(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_addressbook_remove(network, (int)slot, packet);
                if (handled < 0) handled = receive_item_stamp(network, (int)slot, packet);
                if (handled < 0) handled = receive_login_gate(network, (int)slot, packet);
                if (handled < 0) handled = receive_chat(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_profile_detail(network, (int)slot, packet);
                if (handled < 0) handled = receive_profile_categories(network, (int)slot, packet);
                if (handled < 0) handled = receive_profile_update(network, (int)slot, packet);
                if (handled < 0) handled = receive_profile_visibility(network, (int)slot, packet);
                if (handled < 0) handled = receive_profile_contact_remove(network, (int)slot, packet);
                if (handled < 0) handled = receive_profile_mail(network, (int)slot, packet);
                if (handled < 0) handled = receive_mail(network, (int)slot, packet);
                if (handled < 0) handled = receive_guild_metadata(network, (int)slot, packet);
                if (handled < 0) handled = receive_guild_title(network, (int)slot, packet);
                if (handled < 0) handled = receive_guild_dissolution(network, (int)slot, packet);
                if (handled < 0) handled = receive_guild_leave(network, (int)slot, packet);
                if (handled < 0) handled = receive_guild_remove(network, (int)slot, packet);
                if (handled < 0) handled = receive_guild_invite(network, (int)slot, packet, walk_time);
                if (handled < 0) handled = receive_guild_member_title(network, (int)slot, packet);
                if (handled < 0) handled = receive_guild_roster(network, (int)slot, packet);
                if (handled < 0) handled = receive_pet_mail(network, (int)slot, packet);
                if (handled < 0) handled = receive_stall_purchase(network, (int)slot, packet);
                if (handled < 0) handled = receive_stall_browse(network, (int)slot, packet);
                if (handled < 0) handled = receive_stall_start(network, (int)slot, packet);
                if (handled < 0) handled = receive_stall_end(network, (int)slot, packet);
                if (handled < 0) handled = receive_client_flags(network, (int)slot, packet);
                if (handled < 0) handled = receive_pet_equipment(network, (int)slot, packet, current_time);
                if (handled < 0) handled = receive_inventory(network, (int)slot, packet, current_time);
                if (handled < 0) {
                    handled = network->world == NULL ? -1 :
                        cg_world_map_service_receive(network->world, &connection->session,
                            connection->world_character, (int)slot, packet, cg_login_network_emit, network);
                }
                if (handled < 0) {
                    int previous_phase = connection->session.phase;
                    cg_login_upstream_binding upstream = {
                        network->upstream_emit, network->upstream_context, network->upstream_slot
                    };

                    handled = cg_login_service_receive_with_upstream(&connection->session, (int)slot,
                        connection->ip, packet, network->queue, cg_login_network_emit, network, &upstream);
                    if (previous_phase == 0 && connection->session.phase == 2) {
                        connection->fc_deadline = current_time;
                    }
                }
            }

            if (!handled) {
                if (network->error_limit < 0 || connection->errors == UINT_MAX ||
                    ++connection->errors > (unsigned)network->error_limit)
                    goto disconnected;
            }
        }
        check_client_clock(network, connection, current_time);
        if (connection->session.closing) goto disconnected;
flush_output:
        if (!cg_login_network_flush_motions(network, (int)slot)) goto disconnected;
        if (!cg_login_network_flush_removals(network, (int)slot)) goto disconnected;
        result = flush_connection(network, connection);
        if (result < 0) goto disconnected;
        if (connection->close_after_output && connection->output.used == 0 &&
            connection->wire_output.used == 0) goto disconnected;
        continue;

disconnected:
        disconnect_character(network, slot);
    }
    if (network->battle_runtime != NULL &&
        cg_battle_runtime_poll_all(walk_time[0], network->battle_runtime) < 0) return 0;
    return 1;
}

int cg_login_network_send_work_result(cg_login_network *network, int slot, int32_t serial,
                                        int32_t success, int32_t type, const char *details)
{
    cg_character_runtime *character = item_target_character(network, slot);
    cg_login_connection *connection;
    char *packet;
    size_t capacity;
    size_t length;
    size_t text_length;
    int result;

    if (character == NULL || serial < 0 || details == NULL) return 0;
    connection = network->connections + slot;
    if (connection->session.serial != serial ||
        strcmp(character->state.cdkey, connection->session.cdkey) != 0) return 0;
    text_length = strlen(details);
    if (text_length > (SIZE_MAX - 128) / 2) return 0;
    capacity = text_length * 2 + 128;
    packet = malloc(capacity);
    if (packet == NULL) return 0;
    result = cg_world_protocol_work_result(success, type, details, packet, capacity, &length) &&
                cg_login_network_emit(network, slot, packet, length);
    free(packet);
    return result;
}

typedef struct {
    cg_login_network *network;
    cg_character_pool *pool;
    int success;
} party_network_notifications;

static int party_network_slot(party_network_notifications *binding, const cg_character_runtime *member)
{
    size_t i;

    for (i = 0; i < binding->network->count; ++i) {
        if (binding->network->connections[i].character_pool == binding->pool &&
            item_target_character(binding->network, (int)i) == member) return (int)i;
    }
    return -1;
}

static void party_network_flag(party_network_notifications *binding, cg_character_runtime *leader, int value)
{
    int slot = party_network_slot(binding, leader);

    if (slot >= 0 && !broadcast_player_event(binding->network, slot, 41, 1, 1, value, NULL)) binding->success = 0;
}

static void party_network_created(void *context, cg_character_runtime *leader)
{
    party_network_flag(context, leader, 1);
}

static void party_network_removed(void *context, cg_character_runtime *leader)
{
    party_network_flag(context, leader, 0);
}

static void party_network_member(void *context, cg_character_runtime *recipient, int member_slot)
{
    party_network_notifications *binding = context;
    int slot = party_network_slot(binding, recipient);

    if (slot >= 0 && !cg_login_network_send_party_member(binding->network, slot,
            binding->network->connections[slot].session.serial, member_slot)) binding->success = 0;
}

static void party_network_message(void *context, cg_character_runtime *recipient, int message_id, const char *name)
{
    party_network_notifications *binding = context;
    const cg_localized_messages *messages = NULL;
    const cg_login_inventory_action_context *actions = binding->network->inventory_actions;
    const char *format;
    char message[256];
    char packet[1024];
    size_t length;
    int written;
    int slot = party_network_slot(binding, recipient);

    if (slot < 0 || recipient->work_4148 != 0) return;
    if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
        actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
    format = cg_localized_message_get(messages, message_id);
    written = name == NULL ? snprintf(message, sizeof(message), "%s", format) :
                                snprintf(message, sizeof(message), format, name);
    if (written < 0 || (size_t)written >= sizeof(message) ||
        !cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, slot, packet, length)) binding->success = 0;
}

static void party_network_joined(void *context, cg_character_runtime *recipient, const cg_character_runtime *member)
{
    if (recipient == member) party_network_message(context, recipient, 499, NULL);
    else party_network_message(context, recipient, 498, member->state.name);
}

static void party_network_sound(void *context, cg_character_runtime *recipient, int sound)
{
    party_network_notifications *binding = context;
    int slot = party_network_slot(binding, recipient);

    if (slot >= 0 && !send_sound(binding->network, slot, sound)) binding->success = 0;
}

static void party_network_roster(void *context, cg_character_runtime *member)
{
    party_network_notifications *binding = context;

    if (!cg_login_network_send_party_roster(binding->network, binding->pool, member->number)) binding->success = 0;
}

static void party_network_appearance(void *context, cg_character_runtime *member)
{
    party_network_notifications *binding = context;

    if (!broadcast_entry_object(binding->network, member)) binding->success = 0;
}

static void party_network_left(void *context, cg_character_runtime *member)
{
    party_network_notifications *binding = context;
    int slot = party_network_slot(binding, member);
    char packet[64];
    size_t length;

    if (slot >= 0 && (!cg_world_protocol_party_result(0, 1, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, slot, packet, length))) binding->success = 0;
}

static void party_network_step(void *context, cg_character_runtime *member, int direction)
{
    party_network_notifications *binding = context;
    cg_character_walk_queue_context queue;
    cg_character_walk_step_context step;
    cg_character_walk_effect_context effects;
    walk_riding_binding riding;

    if (binding->network->walk_actions == NULL || binding->network->walk_actions->queue == NULL ||
        (binding->network->walk_actions->queue->step == NULL &&
         binding->network->walk_actions->queue->player_step == NULL)) {
        binding->success = 0;
        return;
    }
    queue = *binding->network->walk_actions->queue;
    bind_walk_riding(binding->network, &queue, &step, &effects, &riding);
    queue.current_time[0] = binding->network->current_time;
    queue.current_time[1] = 0;
    if (queue.step != NULL) queue.step(queue.context, member, direction, 0);
    else cg_character_pool_walk_step(queue.player_step, member, direction, 0);
}

int cg_login_network_join_party(cg_login_network *network, int slot, int32_t serial, int target)
{
    cg_character_runtime *owner;
    cg_character_party_join_context context;
    party_network_notifications binding;
    int result;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial || network->world == NULL ||
        network->world->objects == NULL || network->world->object_display == NULL) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return -1;
    binding.network = network;
    binding.pool = network->connections[slot].character_pool;
    binding.success = 1;
    context.leader_created = party_network_created;
    context.member_updated = party_network_member;
    context.joined = party_network_joined;
    context.sound = party_network_sound;
    context.roster_updated = party_network_roster;
    context.appearance_updated = party_network_appearance;
    context.context = &binding;
    result = cg_character_pool_join_party(binding.pool, owner->number, target, &context);
    return result == 1 && !binding.success ? -1 : result;
}

static int party_network_leave_character(cg_login_network *network, cg_character_pool *pool,
                                            cg_character_runtime *owner, int notify)
{
    cg_character_party_leave_context context;
    party_network_notifications binding = {network, pool, 1};
    int result;

    context.left = party_network_left;
    context.leader_removed = party_network_removed;
    context.member_updated = party_network_member;
    context.message = party_network_message;
    context.sound = party_network_sound;
    context.appearance_updated = party_network_appearance;
    context.step = party_network_step;
    context.context = &binding;
    result = cg_character_pool_leave_party(pool, owner->number, notify, &context);
    return result == 1 && !binding.success ? -1 : result;
}

int cg_login_network_leave_party(cg_login_network *network, int slot, int32_t serial, int notify)
{
    cg_character_runtime *owner;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial || network->world == NULL ||
        network->world->objects == NULL || network->world->object_display == NULL ||
        network->walk_actions == NULL || network->walk_actions->queue == NULL ||
        (network->walk_actions->queue->step == NULL && network->walk_actions->queue->player_step == NULL)) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return -1;
    return party_network_leave_character(network, network->connections[slot].character_pool, owner, notify);
}

static int party_network_result(cg_login_network *network, int slot, int success)
{
    char packet[64];
    size_t length;

    return cg_world_protocol_party_result(1, success, packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length);
}

static int party_verify_position(cg_login_network *network, int slot, cg_character_runtime *owner,
                                    int32_t x, int32_t y, const int32_t current_time[2])
{
    if (network->pet_actions != NULL && network->pet_actions->verify_position != NULL) {
        network->pet_actions->verify_position(network->pet_actions->position_context, owner, x, y);
        return 1;
    }
    if (network->walk_actions != NULL && network->walk_actions->queue != NULL) {
        cg_character_walk_queue_context queue = *network->walk_actions->queue;
        cg_character_walk_step_context step;
        cg_character_walk_effect_context effects;
        walk_riding_binding riding;

        bind_walk_riding(network, &queue, &step, &effects, &riding);
        memcpy(queue.current_time, current_time, sizeof(queue.current_time));
        if (queue.verify_position != NULL) {
            queue.verify_position(queue.context, owner, x, y);
            return 1;
        }
        return cg_character_pool_verify_walk(network->connections[slot].character_pool, owner->number, x, y, &queue);
    }
    return 0;
}

static int receive_battle_command(cg_login_network *network, int slot, char *packet)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *owner;
    char **parts;
    char *command;
    size_t count;
    size_t size;
    int result = 0;

    if (strncmp(packet, "eL", 2) == 0 &&
        (packet[2] == '\0' || packet[2] == ' ' || packet[2] == '\x17' ||
         packet[2] == '\r' || packet[2] == '\n')) {
        if (!connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
        owner = item_target_character(network, slot);
        if (owner == NULL || network->battle_return == NULL) return 1;
        return network->battle_return(network->battle_return_context, owner->number) == 1;
    }
    if (strncmp(packet, "NgMy", 4) == 0 &&
        (packet[4] == '\0' || packet[4] == ' ' || packet[4] == '\x17' ||
         packet[4] == '\r' || packet[4] == '\n')) {
        if (!connection->session.active || connection->session.closing ||
            connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
        owner = item_target_character(network, slot);
        if (owner == NULL || network->battle_withdraw == NULL) return 1;
        return network->battle_withdraw(network->battle_command_context, slot, owner->number) == 1;
    }
    if (strncmp(packet, "Rg", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (network->battle_command == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    command = malloc(size + 1);
    if (parts != NULL && command != NULL && cg_protocol_fields_split(packet, parts, size + 2, &count) &&
        cg_protocol_string_decode(count > 1 ? parts[1] : "", command, size + 1)) {
        result = network->battle_command(network->battle_command_context, slot, owner->number, command) == 1;
    }
    free(command);
    free(parts);
    return result;
}

static int receive_watch_start(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *owner;
    char **parts;
    size_t count;
    size_t size;
    int32_t x;
    int32_t y;
    int duel;

    duel = strncmp(packet, "ik", 2) == 0 &&
        (packet[2] == '\0' || packet[2] == ' ' || packet[2] == '\x17' || packet[2] == '\r' || packet[2] == '\n');
    if (!duel && (strncmp(packet, "IMv", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n'))) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    x = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    y = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    free(parts);
    if (!duel || owner->work_82c != 2)
        (void)party_verify_position(network, slot, owner, x, y, current_time);
    if (duel) return network->duel_request == NULL ||
        network->duel_request(network->watch_window_context, owner->number) == 1;
    return network->nearby_watch == NULL ||
        network->nearby_watch(network->watch_window_context, owner->number) == 1;
}

static int receive_watch_window(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *owner;
    char **parts;
    char *copy;
    char *reply;
    size_t size;
    size_t count;
    size_t i;
    int32_t fields[5];
    int result = 0;

    if (strncmp(packet, "xD", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    copy = malloc(size + 1);
    reply = malloc(size + 1);
    if (parts == NULL || copy == NULL || reply == NULL) {
        free(reply);
        free(copy);
        free(parts);
        return 0;
    }
    memcpy(copy, packet, size + 1);
    if (!cg_protocol_fields_split(copy, parts, size + 2, &count)) goto done;
    for (i = 0; i < 5; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    if (fields[2] != 2 && fields[2] != 5 && fields[2] != 0x171) {
        result = -1;
        goto done;
    }
    result = 1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) goto done;
    owner = item_target_character(network, slot);
    if (owner == NULL) {
        result = 0;
        goto done;
    }
    (void)party_verify_position(network, slot, owner, fields[0], fields[1], current_time);
    if (owner->work_698 != 0 || (owner->other_flags & 0x40u) != 0) goto done;
    if (fields[3] >= 0) {
        if (network->world == NULL || network->world->objects == NULL) {
            result = 0;
            goto done;
        }
        if (cg_map_objects_get(network->world->objects, fields[3]) != NULL) goto done;
    }
    if (!cg_protocol_string_decode(count > 6 ? parts[6] : "", reply, size + 1)) {
        result = 0;
        goto done;
    }
    if (network->watch_window != NULL)
        result = network->watch_window(network->watch_window_context, owner->number, fields[2], fields[4], reply) == 1;

done:
    free(reply);
    free(copy);
    free(parts);
    return result;
}

static int party_request_join(cg_login_network *network, int slot, cg_character_runtime *owner)
{
    party_network_notifications binding = {network, network->connections[slot].character_pool, 1};
    const cg_localized_messages *messages = NULL;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    size_t count;
    size_t i;
    size_t used;
    size_t length;
    int found;
    int result;
    int written;
    char text[1025];
    char packet[2200];

    result = cg_character_pool_party_candidates(binding.pool, owner->number, &count, &found);
    if (result < 0) return 0;
    if (result == 0) return party_network_result(network, slot, 0);
    if (count > 1) {
        if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
            actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
        written = snprintf(text, sizeof(text), "%s", cg_localized_message_get(messages, 501));
        if (written < 0 || (size_t)written >= sizeof(text)) return 0;
        used = (size_t)written;
        for (i = 0; i < count; ++i) {
            const cg_character_runtime *candidate = cg_character_pool_get(binding.pool, owner->party_targets[i]);

            if (candidate == NULL) break;
            if (memchr(candidate->state.name, '\0', sizeof(candidate->state.name)) == NULL) return 0;
            written = snprintf(text + used, sizeof(text) - used, "%s\n", candidate->state.name);
            if (written < 0 || (size_t)written >= sizeof(text) - used) return 0;
            used += (size_t)written;
        }
        return cg_world_protocol_window(2, 2, 4, -1, text, packet, sizeof(packet), &length) &&
                    cg_login_network_emit(network, slot, packet, length);
    }
    if (count == 1) {
        result = cg_login_network_join_party(network, slot, network->connections[slot].session.serial,
                                                owner->party_targets[0]);
        if (result < 0) return 0;
        if (result == 1) return party_network_result(network, slot, 1);
    }
    if (found) party_network_message(&binding, owner, 500, NULL);
    return party_network_result(network, slot, 0) && binding.success;
}

static int receive_party(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *owner;
    char **parts;
    size_t size;
    size_t count;
    size_t i;
    int32_t fields[3];

    if (strncmp(packet, "zn", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) return 1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    for (i = 0; i < 3; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    free(parts);
    if (!party_verify_position(network, slot, owner, fields[0], fields[1], current_time)) return 0;
    if (fields[2] == 0) return cg_login_network_leave_party(network, slot, connection->session.serial, 1) >= 0;
    if (fields[2] == 1) return party_request_join(network, slot, owner);
    return 1;
}

static int receive_party_window(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *owner;
    party_network_notifications binding = {network, connection->character_pool, 1};
    char **parts;
    char *copy;
    char *reply;
    size_t size;
    size_t count;
    size_t i;
    int32_t fields[5];
    int target;
    int result = 0;

    if (strncmp(packet, "xD", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    copy = malloc(size + 1);
    reply = malloc(size + 1);
    if (parts == NULL || copy == NULL || reply == NULL) {
        free(reply);
        free(copy);
        free(parts);
        return 0;
    }
    memcpy(copy, packet, size + 1);
    if (!cg_protocol_fields_split(copy, parts, size + 2, &count)) goto done;
    for (i = 0; i < 5; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    if (fields[2] != 3 && fields[2] != 4) {
        result = -1;
        goto done;
    }
    if (!cg_protocol_string_decode(count > 6 ? parts[6] : "", reply, size + 1)) goto done;
    if (!connection->session.active || connection->session.closing ||
        connection->session.connection_type != 2 || connection->session.phase != 1) {
        result = 1;
        goto done;
    }
    owner = item_target_character(network, slot);
    if (owner == NULL || !party_verify_position(network, slot, owner, fields[0], fields[1], current_time)) goto done;
    result = 1;
    if (owner->work_698 != 0 || (owner->other_flags & 0x40u) != 0) goto done;
    if (fields[3] >= 0) {
        if (network->world == NULL || network->world->objects == NULL) {
            result = 0;
            goto done;
        }
        if (cg_map_objects_get(network->world->objects, fields[3]) != NULL) goto done;
    }
    if (fields[2] == 3) {
        if (fields[4] != 2 &&
            cg_character_pool_addressbook_selection(binding.pool, owner->number, atoi(reply), &target) == 1) {
            result = cg_login_network_exchange_addressbook(network, slot, connection->session.serial, target) >= 0;
        }
        goto done;
    }
    if (fields[4] != 2 && cg_character_pool_party_selection(binding.pool, owner->number, atoi(reply), &target) == 1) {
        result = cg_login_network_join_party(network, slot, connection->session.serial, target);
        if (result < 0) {
            result = 0;
            goto done;
        }
        if (result == 1) {
            result = party_network_result(network, slot, 1);
            goto done;
        }
    }
    party_network_message(&binding, owner, 785, NULL);
    result = party_network_result(network, slot, 0) && binding.success;

done:
    free(reply);
    free(copy);
    free(parts);
    return result;
}

typedef struct {
    cg_login_network *network;
    int slot;
    int success;
} stall_end_notifications;

static void stall_end_appearance(void *context, cg_character_runtime *owner)
{
    stall_end_notifications *binding = context;

    if (!broadcast_entry_object(binding->network, owner)) binding->success = 0;
}

static void stall_end_flag(void *context, cg_character_runtime *owner, int value)
{
    stall_end_notifications *binding = context;

    (void)owner;
    if (!broadcast_player_event(binding->network, binding->slot, 200, 0, 1, value, NULL)) binding->success = 0;
}

static void stall_end_result(void *context, cg_character_runtime *owner, int value)
{
    stall_end_notifications *binding = context;
    char packet[32];
    size_t length;

    if (owner->work_4148 != 0) return;
    if (!cg_world_protocol_stall_ended(value, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->slot, packet, length)) binding->success = 0;
}

int cg_login_network_end_stall(cg_login_network *network, int slot, int32_t serial)
{
    cg_character_runtime *owner;
    cg_character_stall_end_context context;
    stall_end_notifications binding = {network, slot, 1};
    int result;

    if (network == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL || network->world == NULL || network->world->objects == NULL || network->world->object_display == NULL) return 0;
    context.appearance_updated = stall_end_appearance;
    context.flag_updated = stall_end_flag;
    context.result = stall_end_result;
    context.context = &binding;
    result = cg_character_pool_end_stall(network->connections[slot].character_pool, owner->number, &context);
    return result == 1 && !binding.success ? -1 : result;
}

static int receive_stall_end(cg_login_network *network, int slot, const char *packet)
{
    if (strncmp(packet, "JMh", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    return cg_login_network_end_stall(network, slot, network->connections[slot].session.serial) == 1;
}

static int stall_start_map(void *context, int32_t floor)
{
    stall_end_notifications *binding = context;
    const cg_character_stall_start_context *configuration = binding->network->stall_start;

    return configuration->map_allowed(configuration->context, floor);
}

static void stall_start_dismount(void *context, cg_character_runtime *owner)
{
    stall_end_notifications *binding = context;
    cg_login_network *network = binding->network;
    const cg_character_stall_start_context *configuration = network->stall_start;

    if (configuration->dismount != NULL) configuration->dismount(configuration->context, owner);
    else if (riding_dismount_ready(network)) {
        if (cg_login_network_dismount(network, owner) < 0) binding->success = 0;
    } else if (cg_character_pool_dismount(network->connections[binding->slot].character_pool,
                            owner->number, network->pet_actions->dismount) < 0) binding->success = 0;
}

static void stall_start_permissions(void *context, cg_character_runtime *owner, uint32_t flags)
{
    stall_end_notifications *binding = context;
    char packet[32];
    size_t length;

    (void)owner;
    if (!cg_world_protocol_entry_flags((int32_t)flags, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->slot, packet, length)) binding->success = 0;
}

static void stall_start_message(void *context, cg_character_runtime *owner, int message_id)
{
    stall_end_notifications *binding = context;
    party_network_notifications message = {binding->network,
                binding->network->connections[binding->slot].character_pool, 1};

    party_network_message(&message, owner, message_id, NULL);
    if (!message.success) binding->success = 0;
}

static void stall_start_result(void *context, cg_character_runtime *owner, int value)
{
    stall_end_notifications *binding = context;
    char packet[32];
    size_t length;

    if (owner->work_4148 != 0) return;
    if (!cg_world_protocol_stall_started(value, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->slot, packet, length)) binding->success = 0;
}

int cg_login_network_start_stall(cg_login_network *network, int slot, int32_t serial,
                                    const char *name, const char *description, const char *prices)
{
    cg_character_runtime *owner;
    cg_character_stall_start_context context;
    stall_end_notifications binding = {network, slot, 1};
    int result;

    if (network == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL || network->stall_start == NULL || network->stall_start->map_allowed == NULL ||
        network->world == NULL || network->world->objects == NULL || network->world->object_display == NULL) return 0;
    if (owner->work_7d8 != -1 && network->stall_start->dismount == NULL && !riding_dismount_ready(network) &&
        (network->pet_actions == NULL || network->pet_actions->dismount == NULL)) return 0;
    context = *network->stall_start;
    context.current_time = network->current_time;
    context.map_allowed = stall_start_map;
    context.dismount = stall_start_dismount;
    context.permissions_updated = stall_start_permissions;
    context.appearance_updated = stall_end_appearance;
    context.flag_updated = stall_end_flag;
    context.message = stall_start_message;
    context.result = stall_start_result;
    context.context = &binding;
    result = cg_character_pool_start_stall(network->connections[slot].character_pool, owner->number,
                                            name, description, prices, &context);
    return result >= 0 && !binding.success ? -1 : result;
}

static int receive_stall_start(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    char *texts[3] = {NULL, NULL, NULL};
    size_t size;
    size_t count;
    size_t i;
    int result = 0;

    if (strncmp(packet, "ylGN", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    for (i = 0; i < 3; ++i) {
        texts[i] = malloc(size + 1);
        if (texts[i] == NULL || !cg_protocol_string_decode(count > i + 1 ? parts[i + 1] : "",
                                                            texts[i], size + 1)) goto done;
    }
    result = cg_login_network_start_stall(network, slot, network->connections[slot].session.serial,
                                            texts[0], texts[1], texts[2]) >= 0;

done:
    for (i = 0; i < 3; ++i) free(texts[i]);
    free(parts);
    return result;
}

typedef struct {
    cg_login_network *network;
    cg_character_pool *pool;
    int slot;
    int success;
    char items[8192];
    char pets[8192];
} stall_browse_notifications;

static void stall_list_append(char *output, size_t capacity, const char *text)
{
    size_t used = strlen(output);
    size_t size = strlen(text);

    if (size >= capacity - used) size = capacity - used - 1;
    memcpy(output + used, text, size);
    output[used + size] = '\0';
}

static int stall_browse_prepare(void *context, cg_character_runtime *owner, cg_character_runtime *seller)
{
    stall_browse_notifications *binding = context;
    const cg_login_stall_browse_context *configuration = binding->network->stall_browse;
    const cg_login_inventory_context *inventory = configuration->inventory;
    const cg_login_character_status_context *status_context = configuration->status;
    char data[8192] = {0};
    size_t count = 0;
    size_t i;
    size_t length;

    (void)owner;
    for (i = 0; i < 20; ++i) {
        int slot = (int)i + 8;
        const cg_character_inventory_entry *entry;
        cg_character_item_view_context view = {0};
        cg_world_inventory_display display;
        char effects[512];
        char record[1024];

        if (seller->stall_item_prices[i] <= 0 || slot >= seller->state.integers[32] ||
            slot >= inventory->maximum_items) continue;
        entry = cg_character_pool_inventory_item(binding->pool, seller->number, 0, slot);
        if (entry == NULL) continue;
        if (!prepare_inventory_view(inventory, &seller->state, &entry->item, seller->level_limit, &view)) return 0;
        view.cdkey = seller->state.cdkey;
        view.runtime_2ec = entry->runtime_enabled;
        if (!prepare_inventory_effects(&entry->item, &view, seller->state.integers[0], binding->pool,
                    seller->number, inventory->limits, effects) ||
            !cg_character_item_display_view(&entry->item, &view, &display) ||
            !cg_world_protocol_stall_item_record(seller->stall_item_prices[i], slot, &display,
                                                    record, sizeof(record), &length)) return 0;
        stall_list_append(data, sizeof(data), record);
        ++count;
    }
    stall_list_append(data, sizeof(data), "|");
    if (count == 0) strcpy(binding->items, "0|");
    else snprintf(binding->items, sizeof(binding->items), "%02d|", (int)count);
    stall_list_append(binding->items, sizeof(binding->items), data);
    binding->pets[0] = '\0';
    data[0] = '\0';
    count = 0;
    for (i = 0; i < 5; ++i) {
        const cg_character_pet_slot *pet = cg_character_pool_pet(binding->pool, seller->number, 0, (int)i);
        cg_world_pet_status status;
        cg_world_pet_details details;
        const char *skills[10];
        size_t skill_count = 0;
        size_t j;
        char status_text[512];
        char details_text[512];
        char record[1024];

        if (pet == NULL || seller->stall_pet_prices[i] <= 0) continue;
        if (!pet->status_valid ||
            !cg_character_pet_status_view(&pet->pet, &pet->status, seller->state.cdkey,
                status_context->experience, status_context->use_custom_experience, status_context->maximum_level, &status) ||
            !cg_character_pet_details_view(&pet->pet, pet->status.combat,
                seller->pets[i].sequence, pet->equipment_weight, &details) ||
            !cg_world_protocol_pet_status_payload(&status, -1, status_text, sizeof(status_text), &length) ||
            !cg_world_protocol_pet_details_payload(&details, (int32_t)0xfff1ffffu,
                                                    details_text, sizeof(details_text), &length)) return 0;
        for (j = 0; j < 10; ++j) {
            int index;
            const cg_tech_record *tech;

            if (pet->pet.skills[j] == -1) continue;
            index = cg_tech_find_index(configuration->techs, pet->pet.skills[j]);
            if (index < 0) continue;
            tech = configuration->techs->entries + index;
            if (memchr(tech->text[0], '\0', sizeof(tech->text[0])) == NULL) return 0;
            skills[skill_count++] = (const char *)tech->text[0];
        }
        if (!cg_world_protocol_stall_pet_record(seller->stall_pet_prices[i], (int32_t)i,
                status_text, details_text, pet->pet.fields[42], skills, skill_count,
                record, sizeof(record), &length)) return 0;
        stall_list_append(data, sizeof(data), record);
        ++count;
    }
    snprintf(binding->pets, sizeof(binding->pets), "%d|", (int)count);
    stall_list_append(binding->pets, sizeof(binding->pets), data);
    return 1;
}

static void stall_browse_result(void *context, cg_character_runtime *owner, cg_character_runtime *seller,
                                int object, int value)
{
    stall_browse_notifications *binding = context;
    char *packet = malloc(33280);
    size_t length;
    const char *name = value == 0 ? seller->stall_name : "";
    const char *description = value == 0 ? seller->stall_description : "";

    (void)owner;
    if (packet == NULL) {
        binding->success = 0;
        return;
    }
    if (!cg_world_protocol_stall_browse(value, object, name, description,
            value == 0 ? binding->items : "", value == 0 ? binding->pets : "",
            packet, 33280, &length) || !cg_login_network_emit(binding->network, binding->slot, packet, length)) {
        binding->success = 0;
    }
    free(packet);
}

int cg_login_network_browse_stall(cg_login_network *network, int slot, int32_t serial, int object)
{
    cg_character_runtime *owner;
    cg_character_stall_browse_context context;
    stall_browse_notifications binding;
    int result;

    if (network == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL || network->stall_browse == NULL || network->stall_browse->inventory == NULL ||
        network->stall_browse->status == NULL || network->stall_browse->techs == NULL) return 0;
    if (owner->work_4148 != 0) return 1;
    binding.network = network;
    binding.pool = network->connections[slot].character_pool;
    binding.slot = slot;
    binding.success = 1;
    context.current_time = network->current_time;
    context.prepare = stall_browse_prepare;
    context.result = stall_browse_result;
    context.context = &binding;
    result = cg_character_pool_browse_stall(binding.pool, owner->number, object, &context);
    return result >= 0 && !binding.success ? -1 : result;
}

static int receive_stall_browse(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    size_t size;
    size_t count;
    int object;

    if (strncmp(packet, "ElVN", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    object = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    return cg_login_network_browse_stall(network, slot, network->connections[slot].session.serial, object) >= 0;
}

typedef struct {
    cg_login_network *network;
    const cg_character_stall_purchase_context *base;
    int slot;
    int success;
} stall_purchase_notifications;

static void stall_purchase_result(void *context, cg_character_runtime *owner, int value)
{
    stall_purchase_notifications *binding = context;
    char packet[32];
    size_t length;

    if (owner->work_4148 != 0) return;
    if (!cg_world_protocol_stall_purchased(value, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->slot, packet, length)) binding->success = 0;
}

static void stall_purchase_send_message(stall_purchase_notifications *binding, cg_character_runtime *owner,
                                        int message_id, const char *name, int32_t value)
{
    const cg_login_inventory_context *inventory = binding->network->stall_browse->inventory;
    const cg_localized_messages *messages = inventory->effects == NULL ? NULL : inventory->effects->messages;
    party_network_notifications recipient = {binding->network,
                binding->network->connections[binding->slot].character_pool, 1};
    const char *format = cg_localized_message_get(messages, message_id);
    char message[64];
    char packet[256];
    size_t length;
    int written;
    int slot = party_network_slot(&recipient, owner);

    if (slot < 0 || owner->work_4148 != 0) return;
    if (message_id == 1884 || message_id == 1885) written = snprintf(message, sizeof(message), format, (int)value);
    else if (message_id == 1886 || message_id == 1887) written = snprintf(message, sizeof(message), format, name);
    else written = snprintf(message, sizeof(message), format, name, (int)value);
    if (written < 0 || !cg_world_protocol_zd(message, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, slot, packet, length)) binding->success = 0;
}

static void stall_purchase_message(void *context, cg_character_runtime *owner, int message_id, int32_t value)
{
    stall_purchase_notifications *binding = context;

    stall_purchase_send_message(binding, owner, message_id, NULL, value);
}

static void stall_purchase_item_message(void *context, cg_character_runtime *owner, int message_id,
                                        int32_t item_id, int32_t price)
{
    stall_purchase_notifications *binding = context;
    const cg_item_template *item = cg_item_template_find(binding->network->stall_purchase->templates, item_id);

    if (item == NULL || memchr(item->strings[1], '\0', sizeof(item->strings[1])) == NULL) {
        binding->success = 0;
        return;
    }
    stall_purchase_send_message(binding, owner, message_id, item->strings[1], price);
}

static void stall_purchase_pet_message(void *context, cg_character_runtime *owner, int message_id,
                                        const cg_character_pet_slot *pet, int32_t price)
{
    stall_purchase_notifications *binding = context;

    if (pet == NULL || memchr(pet->pet.strings[0], '\0', sizeof(pet->pet.strings[0])) == NULL) {
        binding->success = 0;
        return;
    }
    stall_purchase_send_message(binding, owner, message_id, pet->pet.strings[0], price);
}

static void stall_purchase_inventory(void *context, cg_character_runtime *owner, int item_slot)
{
    stall_purchase_notifications *binding = context;
    party_network_notifications recipient = {binding->network,
                binding->network->connections[binding->slot].character_pool, 1};
    cg_login_inventory_context inventory = *binding->network->stall_browse->inventory;
    int slot = party_network_slot(&recipient, owner);

    if (slot < 0 || owner->work_4148 != 0) return;
    inventory.current_time = (uint32_t)binding->network->current_time;
    if (!cg_login_network_send_inventory(binding->network, slot,
            binding->network->connections[slot].session.serial, &item_slot, 1, &inventory)) binding->success = 0;
}

static void stall_purchase_owner(void *context, cg_character_runtime *owner, uint32_t mask)
{
    stall_purchase_notifications *binding = context;
    party_network_notifications recipient = {binding->network,
                binding->network->connections[binding->slot].character_pool, 1};
    int slot = party_network_slot(&recipient, owner);

    if (slot < 0 || owner->work_4148 != 0) return;
    if (!cg_login_network_send_status_mask(binding->network, slot, (int32_t)mask,
                                            binding->network->stall_browse->status)) binding->success = 0;
}

static int stall_purchase_recipient(stall_purchase_notifications *binding, cg_character_runtime *owner)
{
    party_network_notifications recipient = {binding->network,
                binding->network->connections[binding->slot].character_pool, 1};

    return owner->work_4148 == 0 ? party_network_slot(&recipient, owner) : -1;
}

static void stall_purchase_pet_battle(void *context, cg_character_runtime *owner, int pet_slot)
{
    stall_purchase_notifications *binding = context;
    const cg_login_character_status_context *status = binding->network->stall_browse->status;
    int slot = stall_purchase_recipient(binding, owner);

    if (slot < 0) return;
    if (!cg_login_network_send_pet_status(binding->network, slot, binding->network->connections[slot].session.serial,
            pet_slot, 0x1000000, status->experience, status->use_custom_experience,
            status->maximum_level)) binding->success = 0;
}

static void stall_purchase_pet_appearance(void *context, cg_character_runtime *owner)
{
    stall_purchase_notifications *binding = context;

    if (!broadcast_entry_object(binding->network, owner)) binding->success = 0;
}

static void stall_purchase_pet_updated(void *context, cg_character_runtime *owner, int pet_slot)
{
    stall_purchase_notifications *binding = context;
    const cg_login_character_status_context *status = binding->network->stall_browse->status;
    int slot = stall_purchase_recipient(binding, owner);
    int32_t serial;

    if (slot < 0) return;
    serial = binding->network->connections[slot].session.serial;
    if (!cg_login_network_send_pet_status(binding->network, slot, serial, pet_slot, -1,
            status->experience, status->use_custom_experience, status->maximum_level)) binding->success = 0;
    if (!cg_login_network_send_pet_details(binding->network, slot, serial, pet_slot, -1)) binding->success = 0;
    if (!cg_login_network_send_pet_skills(binding->network, slot, serial, pet_slot,
                                binding->network->stall_purchase->pet_skills)) binding->success = 0;
    if (!cg_login_network_send_pet_points(binding->network, slot, serial, pet_slot, 1)) binding->success = 0;
}

static void stall_purchase_pet_inventory(void *context, cg_character_pet_slot *pet, int item_slot)
{
    stall_purchase_notifications *binding = context;
    cg_character_pool *pool = binding->network->connections[binding->slot].character_pool;
    cg_character_runtime *owner = cg_character_pool_get(pool, pet->owner_number);
    int pet_slot;
    int slot;

    if (owner == NULL) {
        binding->success = 0;
        return;
    }
    slot = stall_purchase_recipient(binding, owner);
    if (slot < 0) return;
    for (pet_slot = 0; pet_slot < 5; ++pet_slot) {
        const cg_character_pet_slot *stored = cg_character_pool_pet(pool, owner->number, 0, pet_slot);

        if (stored != NULL && stored->number == pet->number) break;
    }
    if (pet_slot == 5 || !cg_login_network_send_pet_inventory(binding->network, slot,
            binding->network->connections[slot].session.serial, pet_slot, item_slot,
            binding->network->stall_browse->inventory)) binding->success = 0;
}

static void stall_purchase_seller_recalculated(void *context, cg_character_runtime *seller)
{
    stall_purchase_notifications *binding = context;
    const cg_character_stall_item_purchase_context *base = binding->network->stall_purchase->items;
    cg_character_pool *pool = binding->network->connections[binding->slot].character_pool;
    const cg_login_selection_context *selection;
    int slot;

    if (base->seller_recalculated != NULL) {
        base->seller_recalculated(base->context, seller);
        return;
    }
    selection = trade_pet_selection(binding->network);
    if (selection == NULL || !cg_character_pool_recalculate_login(pool, seller->number, selection->calculation) ||
        !cg_character_pool_prepare_head_covers(pool, seller->number, selection->head_covers,
                                                selection->head_gear, selection->head_mode)) {
        binding->success = 0;
        return;
    }
    slot = stall_purchase_recipient(binding, seller);
    if (slot >= 0 && !cg_login_network_send_status(binding->network, slot,
            binding->network->connections[slot].session.serial, -1, -1,
            binding->network->stall_browse->status)) binding->success = 0;
    cg_login_network_character_party(binding->network, seller);
}

static void stall_purchase_pet_recalculated(void *context, cg_character_pet_slot *pet)
{
    stall_purchase_notifications *binding = context;
    const cg_character_stall_pet_purchase_context *base = binding->network->stall_purchase->pets;
    cg_character_pool *pool = binding->network->connections[binding->slot].character_pool;
    const cg_login_selection_context *selection;
    cg_character_runtime *owner;
    int slot;

    if (base->pet_recalculated != NULL) {
        base->pet_recalculated(base->context, pet);
        return;
    }
    selection = trade_pet_selection(binding->network);
    owner = cg_character_pool_pet_owner(pool, pet->number);
    if (selection == NULL || owner == NULL) {
        binding->success = 0;
        return;
    }
    for (slot = 0; slot < 5 && cg_character_pool_pet(pool, owner->number, 0, slot) != pet; ++slot) {}
    if (slot == 5 || !cg_character_pool_recalculate_pet(pool, owner->number, slot,
            selection->calculation->stats, selection->calculation->suits, selection->calculation->limits,
            selection->loyalty, selection->calculation->riding_options) ||
        !cg_character_pet_prepare_head_covers(pet, selection->head_covers, selection->head_gear,
                                                selection->head_mode)) binding->success = 0;
}

static void stall_purchase_field_removed(void *context, const cg_map_object *object)
{
    stall_purchase_notifications *binding = context;

    if (object == NULL) binding->success = 0;
    else cg_login_network_pet_mail_removed(binding->network, object);
}

static void stall_purchase_stop_field(void *context, cg_character_runtime *owner, int pet_slot)
{
    stall_purchase_notifications *binding = context;
    const cg_character_stall_pet_purchase_context *base = binding->network->stall_purchase->pets;
    cg_character_pool *pool = binding->network->connections[binding->slot].character_pool;
    const cg_character_pet_slot *pet;

    if (base->stop_field != NULL) {
        base->stop_field(base->context, owner, pet_slot);
        return;
    }
    pet = cg_character_pool_pet(pool, owner->number, 0, pet_slot);
    if (pet == NULL || !cg_character_pool_recall_pet(pool, owner->number, pet_slot,
                                                    stall_purchase_field_removed, NULL, binding)) {
        binding->success = 0;
        return;
    }
    stall_purchase_pet_battle(binding, owner, pet_slot);
    base->stop_field_audit(base->context, owner, pet);
}

static void stall_purchase_dismount(void *context, cg_character_runtime *owner)
{
    stall_purchase_notifications *binding = context;
    const cg_character_stall_pet_purchase_context *base = binding->network->stall_purchase->pets;
    cg_character_pool *pool = binding->network->connections[binding->slot].character_pool;

    if (base->dismount != NULL) {
        base->dismount(base->context, owner);
        return;
    }
    if (cg_character_pool_dismount(pool, owner->number,
                            binding->network->pet_actions->dismount) < 0) binding->success = 0;
}

int cg_login_network_buy_stall(cg_login_network *network, int slot, int32_t serial, int position)
{
    cg_character_runtime *owner;
    const cg_login_stall_purchase_context *configuration;
    cg_character_stall_purchase_context prepare;
    stall_purchase_notifications binding = {network, NULL, slot, 1};
    int result;

    if (network == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    if ((uint32_t)position > 27u || (position >= 5 && position < 8)) {
        stall_purchase_result(&binding, owner, 100);
        return binding.success ? 0 : -1;
    }
    configuration = network->stall_purchase;
    if (configuration == NULL) return -1;
    if (position < 5) {
        cg_character_stall_pet_purchase_context purchase;

        if (configuration->pets == NULL || configuration->pets->prepare == NULL ||
            configuration->pet_skills == NULL ||
            configuration->pet_skills->techs == NULL || network->stall_browse == NULL ||
            network->stall_browse->inventory == NULL || network->stall_browse->status == NULL) return -1;
        if (configuration->pets->pet_recalculated == NULL && trade_pet_selection(network) == NULL) return -1;
        if (configuration->pets->stop_field == NULL && (configuration->pets->stop_field_audit == NULL ||
            network->world == NULL || network->world->objects == NULL)) return -1;
        if (configuration->pets->dismount == NULL && (network->pet_actions == NULL ||
            network->pet_actions->dismount == NULL || network->pet_actions->dismount->recalculate == NULL)) return -1;
        purchase = *configuration->pets;
        purchase.dismount = stall_purchase_dismount;
        purchase.stop_field = stall_purchase_stop_field;
        purchase.pet_recalculated = stall_purchase_pet_recalculated;
        purchase.message = stall_purchase_pet_message;
        purchase.battle_updated = stall_purchase_pet_battle;
        purchase.appearance_updated = stall_purchase_pet_appearance;
        purchase.pet_updated = stall_purchase_pet_updated;
        purchase.pet_inventory_updated = stall_purchase_pet_inventory;
        purchase.owner_updated = stall_purchase_owner;
        purchase.notification_context = &binding;
        binding.base = purchase.prepare;
        prepare = *purchase.prepare;
        prepare.result = stall_purchase_result;
        prepare.message = stall_purchase_message;
        prepare.context = &binding;
        purchase.prepare = &prepare;
        result = cg_character_pool_buy_stall_pet(network->connections[slot].character_pool,
                                                    owner->number, position, &purchase);
    } else {
        cg_character_stall_item_purchase_context purchase;

        if (configuration->items == NULL || configuration->items->prepare == NULL ||
            configuration->templates == NULL || network->stall_browse == NULL ||
            network->stall_browse->inventory == NULL || network->stall_browse->status == NULL) return -1;
        if (configuration->items->seller_recalculated == NULL && trade_pet_selection(network) == NULL) return -1;
        purchase = *configuration->items;
        purchase.seller_recalculated = stall_purchase_seller_recalculated;
        purchase.message = stall_purchase_item_message;
        purchase.inventory_updated = stall_purchase_inventory;
        purchase.owner_updated = stall_purchase_owner;
        purchase.notification_context = &binding;
        binding.base = purchase.prepare;
        prepare = *purchase.prepare;
        prepare.result = stall_purchase_result;
        prepare.message = stall_purchase_message;
        prepare.context = &binding;
        purchase.prepare = &prepare;
        result = cg_character_pool_buy_stall_item(network->connections[slot].character_pool,
                                                    owner->number, position, &purchase);
    }
    return result >= 0 && !binding.success ? -1 : result;
}

static int receive_stall_purchase(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    size_t size;
    size_t count;
    int position;

    if (strncmp(packet, "wAo", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    position = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    return cg_login_network_buy_stall(network, slot, network->connections[slot].session.serial, position) >= 0;
}

static int pet_mail_guild_recipient(void *context, cg_character_runtime *owner, uint32_t index,
                                        cg_character_addressbook_entry *out)
{
    cg_login_network *network = context;
    cg_guild *guild = cg_guild_find(network->guilds, owner->state.guild_id);
    int32_t sequence = index <= INT32_MAX ? (int32_t)index : -1 - (int32_t)(UINT32_MAX - index);

    return cg_guild_member_addressbook(cg_guild_member_sequence(guild, sequence), out);
}

static int pet_mail_guild_sender(void *context, cg_character_runtime *recipient,
                                    const cg_character_pet_slot *pet, int *index)
{
    cg_login_network *network = context;
    cg_guild *guild = cg_guild_find(network->guilds, recipient->state.guild_id);
    cg_guild_member *member = cg_guild_member_identity(guild, pet->pet.strings[3], pet->pet.fields[48]);

    if (member == NULL) return 0;
    *index = member->sequence;
    return 1;
}

int cg_login_network_send_pet_mail(cg_login_network *network, int slot, int32_t serial,
                                    uint32_t recipient, int pet_slot, int attachment_slot,
                                    const char *text, uint32_t flags)
{
    cg_character_runtime *owner;
    cg_character_pet_mail_send_context context;
    cg_character_pet_mail_target_context target;

    if (network == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    if (network->pet_mail == NULL) return -1;
    context = *network->pet_mail;
    if (context.target == NULL || context.target->guild_recipient == NULL) {
        target.guild_recipient = pet_mail_guild_recipient;
        target.context = network;
        context.target = &target;
    }
    context.current_time = network->current_time;
    context.current_microseconds = network->current_microseconds;
    return cg_character_pool_send_pet_mail(network->connections[slot].character_pool, owner->number,
                                            recipient, pet_slot, attachment_slot, text, flags, &context);
}

static int receive_pet_mail(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    char *text = NULL;
    size_t size;
    size_t count;
    uint32_t recipient;
    uint32_t flags;
    int pet_slot;
    int attachment_slot;
    int result = 0;
    int guild = strncmp(packet, "PfqV", 4) == 0;

    if ((!guild && strncmp(packet, "rMsv", 4) != 0) ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    recipient = (uint32_t)cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    pet_slot = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    attachment_slot = cg_protocol_integer_decode(count > 3 ? parts[3] : NULL);
    flags = (uint32_t)cg_protocol_integer_decode(count > 5 ? parts[5] : NULL);
    if (guild) flags |= 0x100u;
    text = malloc(size + 1);
    if (text == NULL || !cg_protocol_string_decode(count > 4 ? parts[4] : "", text, size + 1)) goto done;
    result = cg_login_network_send_pet_mail(network, slot, network->connections[slot].session.serial,
                                            recipient, pet_slot, attachment_slot, text, flags) >= 0;

done:
    free(text);
    free(parts);
    return result;
}

int cg_login_network_send_pet_mail_history(cg_login_network *network, int slot, int32_t serial,
                                            int sender_index, const cg_character_pet_mail_message *message,
                                            const cg_character_pet_slot *pet, int item_image)
{
    cg_character_runtime *recipient;
    time_t timestamp;
    struct tm *converted;
    int date[5];
    const char *name;
    char payload[2048];
    char packet[4160];
    size_t length;

    if (network == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial || message == NULL || pet == NULL ||
        memchr(message->text, '\0', sizeof(message->text)) == NULL) return 0;
    recipient = item_target_character(network, slot);
    if (recipient == NULL) return 0;
    if (recipient->work_4148 != 0) return 1;
    name = pet->pet.fields[0] == 3 && pet->pet.strings[1][0] != '\0' ?
                pet->pet.strings[1] : pet->pet.strings[0];
    if (memchr(name, '\0', 32) == NULL) return 0;
    timestamp = (time_t)network->current_time;
    converted = localtime(&timestamp);
    if (converted == NULL) return 0;
    date[0] = converted->tm_year + 1900;
    date[1] = converted->tm_mon + 1;
    date[2] = converted->tm_mday;
    date[3] = converted->tm_hour;
    date[4] = converted->tm_min;
    if (!cg_world_protocol_pet_mail_payload(date, message->text, pet->pet.fields[1], pet->pet.fields[8],
                                            name, item_image, payload, sizeof(payload), &length) ||
        !cg_world_protocol_pet_mail(sender_index, payload, message->flags, (message->flags & 0x100u) != 0,
                                    packet, sizeof(packet), &length)) return 0;
    return cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_pet_mail_effect(cg_login_network *network, cg_character_pool *pool,
                                        const cg_character_pet_slot *pet, int group, int floor,
                                        int x, int y, int direction, int arriving, int route)
{
    const cg_map_object *object;
    int32_t fields[7];
    char record[2048] = {0};
    char packet[4256];
    size_t length;
    size_t i;
    int visible;
    int success = 1;

    if (network == NULL || pool == NULL || pet == NULL || network->world == NULL ||
        network->world->objects == NULL || network->world->object_display == NULL ||
        cg_character_pool_get_pet(pool, pet->number) != pet) return 0;
    object = cg_map_objects_get(network->world->objects, pet->map_object);
    if (object == NULL || object->fields[0] != 1 || object->fields[1] != pet->number) return 0;
    visible = network->world->object_display(network->world->object_context, NULL, object, record, sizeof(record));
    if (visible <= 0) record[0] = '\0';
    if (memchr(record, '\0', sizeof(record)) == NULL) return 0;
    fields[0] = pet->map_object;
    fields[1] = pet->pet.fields[1];
    fields[2] = x;
    fields[3] = y;
    fields[4] = direction;
    fields[5] = arriving;
    fields[6] = route;
    if (!cg_world_protocol_pet_mail_effect(fields, record, packet, sizeof(packet), &length)) return 0;
    for (i = 0; i < network->count; ++i) {
        cg_character_runtime *recipient;
        const cg_map_object *recipient_object;
        int64_t dx;
        int64_t dy;

        if (network->connections[i].character_pool != pool) continue;
        recipient = item_target_character(network, (int)i);
        if (recipient == NULL || recipient->work_4148 != 0 || recipient->work_698 != 0 ||
            (recipient->other_flags & 0x40u) != 0 || recipient->state.integers[3] != group ||
            recipient->state.integers[4] != floor) continue;
        recipient_object = cg_map_objects_get(network->world->objects, recipient->map_object);
        if (recipient_object == NULL || recipient_object->fields[0] != 1 ||
            recipient_object->fields[1] != recipient->number) continue;
        dx = (int64_t)recipient_object->fields[3] - x;
        dy = (int64_t)recipient_object->fields[4] - y;
        if (recipient_object->fields[2] != group || recipient_object->fields[5] != floor ||
            dx < -11 || dx > 11 || dy < -11 || dy > 11) continue;
        if (!cg_login_network_emit(network, (int)i, packet, length)) success = 0;
    }
    return success;
}

void cg_login_network_pet_mail_arrived(void *context, const cg_character_pet_slot *pet)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || pet == NULL) return;
    for (i = 0; i < network->count; ++i) {
        cg_character_pool *pool = network->connections[i].character_pool;

        if (cg_character_pool_get_pet(pool, pet->number) != pet) continue;
        cg_login_network_pet_mail_effect(network, pool, pet, pet->pet.fields[3], pet->pet.fields[4],
                                            pet->pet.fields[5], pet->pet.fields[6], 0, 1, pet->pet.fields[63]);
        return;
    }
}

static cg_character_runtime *pet_mail_player(void *context, cg_character_pool *pool,
                                            const char *cdkey, int registration)
{
    cg_login_network *network = context;
    size_t i;

    for (i = 0; i < network->count; ++i) {
        cg_character_runtime *owner;

        if (network->connections[i].character_pool != pool) continue;
        owner = item_target_character(network, (int)i);
        if (owner != NULL && owner->state.integers[49] == registration &&
            strncmp(owner->state.cdkey, cdkey, 32) == 0) return owner;
    }
    return NULL;
}

static int tick_pet_mail(cg_login_network *network, const int32_t current_time[2])
{
    cg_character_pet_mail_tick_context context;
    size_t i;
    size_t j;

    if (network->pet_mail_tick == NULL) return 1;
    context = *network->pet_mail_tick;
    if (context.player == NULL) {
        context.player = pet_mail_player;
        context.context = network;
    }
    if (network->pet_mail_pool != NULL &&
        cg_character_pool_tick_pet_mail(network->pet_mail_pool, current_time, &context) < 0) return 0;
    for (i = 0; i < network->count; ++i) {
        cg_character_pool *pool = network->connections[i].character_pool;

        if (pool == NULL || pool == network->pet_mail_pool) continue;
        for (j = 0; j < i; ++j) {
            if (network->connections[j].character_pool == pool) break;
        }
        if (j != i) continue;
        if (cg_character_pool_tick_pet_mail(pool, current_time, &context) < 0) return 0;
    }
    return 1;
}

void cg_login_network_pet_mail_history(void *context, cg_character_runtime *recipient, int sender_index,
                                        const cg_character_pet_mail_message *message,
                                        const cg_character_pet_slot *pet, int item_image)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || recipient == NULL) return;
    for (i = 0; i < network->count; ++i) {
        if (item_target_character(network, (int)i) != recipient) continue;
        cg_login_network_send_pet_mail_history(network, (int)i, network->connections[i].session.serial,
                                                sender_index, message, pet, item_image);
        return;
    }
}

void cg_login_network_pet_mail_removed(void *context, const cg_map_object *object)
{
    cg_login_network *network = context;
    size_t i;

    if (network == NULL || network->world == NULL || network->world->objects == NULL || object == NULL) return;
    for (i = 0; i < network->count; ++i) {
        cg_character_runtime *recipient = item_target_character(network, (int)i);
        const cg_map_object *target;
        int64_t dx;
        int64_t dy;

        if (recipient == NULL || recipient->work_698 != 0 || recipient->work_4148 != 0 ||
            recipient->map_object == object->number) continue;
        target = cg_map_objects_get(network->world->objects, recipient->map_object);
        if (target == NULL || target->fields[0] != 1 || target->fields[1] != recipient->number ||
            target->fields[2] != object->fields[2] || target->fields[5] != object->fields[5]) continue;
        dx = (int64_t)target->fields[3] - object->fields[3];
        dy = (int64_t)target->fields[4] - object->fields[4];
        if (dx < -18 || dx > 28 || dy < -18 || dy > 28) continue;
        cg_login_network_queue_removal(network, (int)i, object->number);
        cg_login_network_flush_removals(network, (int)i);
    }
}

int cg_login_network_prepare_pet_mail_move(cg_login_network *network, cg_character_pet_mail_move_context *out)
{
    cg_character_pet_mail_move_context pending;

    if (network == NULL || network->world == NULL || network->world->maps == NULL ||
        network->world->objects == NULL || network->world->object_display == NULL || out == NULL) return 0;
    pending.maps = network->world->maps;
    pending.removed = cg_login_network_pet_mail_removed;
    pending.arrived = cg_login_network_pet_mail_arrived;
    pending.context = network;
    *out = pending;
    return 1;
}

static int pet_mail_delivery_slot(cg_login_pet_mail_delivery_binding *binding, cg_character_runtime *recipient)
{
    size_t i;

    for (i = 0; i < binding->network->count; ++i) {
        if (item_target_character(binding->network, (int)i) == recipient) return (int)i;
    }
    return -1;
}

static void pet_mail_delivery_inventory(void *context, cg_character_runtime *recipient, int item_slot)
{
    cg_login_pet_mail_delivery_binding *binding = context;
    cg_login_inventory_context inventory = *binding->inventory;
    int slot = pet_mail_delivery_slot(binding, recipient);

    if (slot < 0 || recipient->work_4148 != 0) return;
    inventory.current_time = (uint32_t)binding->network->current_time;
    if (!cg_login_network_send_inventory(binding->network, slot,
            binding->network->connections[slot].session.serial, &item_slot, 1, &inventory)) binding->success = 0;
}

static void pet_mail_delivery_history(void *context, cg_character_runtime *recipient, int sender_index,
                                        const cg_character_pet_mail_message *message,
                                        const cg_character_pet_slot *pet, int item_image)
{
    cg_login_pet_mail_delivery_binding *binding = context;
    int slot = pet_mail_delivery_slot(binding, recipient);

    if (slot < 0 || recipient->work_4148 != 0) return;
    if (!cg_login_network_send_pet_mail_history(binding->network, slot,
            binding->network->connections[slot].session.serial, sender_index, message, pet, item_image)) binding->success = 0;
}

static void pet_mail_delivery_message(void *context, cg_character_runtime *recipient, int id,
                                        const cg_character_pet_slot *pet, int item_number)
{
    cg_login_pet_mail_delivery_binding *binding = context;
    const cg_character_inventory_entry *item;
    const char *item_name = "";
    const char *pet_name;
    const char *format;
    char text[512];
    char packet[1050];
    size_t length;
    int slot = pet_mail_delivery_slot(binding, recipient);
    int written;

    if (slot < 0 || recipient->work_4148 != 0) return;
    pet_name = pet->pet.fields[0] == 3 && pet->pet.strings[1][0] != '\0' ?
                    pet->pet.strings[1] : pet->pet.strings[0];
    if (memchr(pet_name, '\0', 32) == NULL || memchr(pet->pet.strings[4], '\0', 32) == NULL) {
        binding->success = 0;
        return;
    }
    item = cg_item_pool_get(cg_character_pool_items(binding->network->connections[slot].character_pool), item_number);
    if (item != NULL) item_name = cg_character_item_display_name(&item->item);
    if (item_name == NULL) {
        binding->success = 0;
        return;
    }
    format = cg_localized_message_get(binding->messages, id);
    if (id == 1301) written = snprintf(text, sizeof(text), format, pet->pet.strings[4], pet_name);
    else if (id == 1305) written = snprintf(text, 256, format, pet->pet.strings[4], item_name);
    else if (id == 1307) written = snprintf(text, 256, format, item_name);
    else if (id == 1308) written = snprintf(text, 256, "%s", format);
    else {
        binding->success = 0;
        return;
    }
    if (written < 0 || !cg_world_protocol_zd(text, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, slot, packet, length)) binding->success = 0;
}

static void pet_mail_delivery_recovered(void *context, cg_character_runtime *recipient, int item_number)
{
    cg_login_pet_mail_delivery_binding *binding = context;
    const cg_login_selection_context *selection = trade_pet_selection(binding->network);
    cg_character_pool *pool;
    int slot = pet_mail_delivery_slot(binding, recipient);

    (void)item_number;
    if (slot < 0) return;
    pool = binding->network->connections[slot].character_pool;
    if (selection == NULL || binding->status == NULL ||
        !cg_character_pool_recalculate_login(pool, recipient->number, selection->calculation) ||
        !cg_character_pool_prepare_head_covers(pool, recipient->number, selection->head_covers,
                                                selection->head_gear, selection->head_mode)) {
        binding->success = 0;
        return;
    }
    if (!cg_login_network_send_status_mask(binding->network, slot, 0x7ff1c1e, binding->status) ||
        !cg_login_network_send_detail_mask(binding->network, slot, -1)) binding->success = 0;
    cg_login_network_character_party(binding->network, recipient);
}

int cg_login_network_prepare_pet_mail_delivery(cg_login_pet_mail_delivery_binding *binding,
                                                cg_character_pet_mail_delivery_context *out)
{
    cg_character_pet_mail_delivery_context pending;

    if (binding == NULL || binding->network == NULL || binding->inventory == NULL ||
        binding->configuration == NULL || out == NULL || binding->configuration->techs == NULL ||
        binding->configuration->maximum_items < 1 || binding->configuration->map_blocked == NULL ||
        binding->configuration->item_audit == NULL ||
        binding->configuration->completed == NULL) return 0;
    pending = *binding->configuration;
    if (pending.guild_sender == NULL) {
        pending.guild_sender = pet_mail_guild_sender;
        pending.guild_context = binding->network;
    }
    if (pending.item_recovered == NULL && binding->status != NULL &&
        trade_pet_selection(binding->network) != NULL) {
        pending.item_recovered = pet_mail_delivery_recovered;
        pending.recovery_context = binding;
    }
    pending.inventory_updated = pet_mail_delivery_inventory;
    pending.history = pet_mail_delivery_history;
    pending.message = pet_mail_delivery_message;
    pending.notification_context = binding;
    binding->success = 1;
    *out = pending;
    return 1;
}

static void pet_mail_departure(void *context, cg_character_runtime *owner, cg_character_pet_slot *pet)
{
    cg_login_pet_mail_departure_binding *binding = context;
    cg_login_network *network = binding->network;
    cg_character_pool *pool;
    size_t i;
    int x;
    int y;

    for (i = 0; i < network->count; ++i) {
        if (item_target_character(network, (int)i) == owner) break;
    }
    if (i == network->count) {
        binding->success = 0;
        return;
    }
    pool = network->connections[i].character_pool;
    if (cg_character_pool_pet_drop_position(pool, owner->number, network->world->maps, binding->tiles,
                                            NULL, NULL, &x, &y) != 1 ||
        !cg_login_network_pet_mail_effect(network, pool, pet, owner->state.integers[3],
                                            owner->state.integers[4], x, y, owner->state.integers[7],
                                            0, pet->pet.fields[63])) binding->success = 0;
}

int cg_login_network_prepare_pet_mail_departure(cg_login_pet_mail_departure_binding *binding,
                                                cg_character_pet_mail_send_context *out)
{
    cg_character_pet_mail_send_context pending;

    if (binding == NULL || binding->network == NULL || binding->tiles == NULL ||
        binding->configuration == NULL || out == NULL || binding->network->world == NULL ||
        binding->network->world->maps == NULL || binding->network->world->objects == NULL ||
        binding->network->world->object_display == NULL) return 0;
    pending = *binding->configuration;
    pending.depart = pet_mail_departure;
    pending.departure_context = binding;
    binding->success = 1;
    *out = pending;
    return 1;
}

static const char *addressbook_guild_name(cg_login_network *network, const cg_character_addressbook_entry *entry, int single)
{
    cg_guild *guild;
    cg_guild_member *member;

    if (entry->guild_id < 0) return NULL;
    if (network->addressbook_guild_name != NULL) {
        return network->addressbook_guild_name(network->addressbook_context, entry, single);
    }
    guild = cg_guild_find(network->guilds, entry->guild_id);
    if (guild == NULL || (single && guild->state == 2) ||
        memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL) return NULL;
    member = cg_guild_member_identity(guild, entry->cdkey, entry->registration);
    return member == NULL || member->title_id == -1 ? NULL : guild->name;
}

int cg_login_network_send_addressbook(cg_login_network *network, int slot, int32_t serial)
{
    cg_character_runtime *owner;
    cg_world_addressbook_entry entries[60];
    char payload[7680];
    char packet[15400];
    size_t length;
    size_t i;
    int guild;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    if (owner->work_4148 != 0) return 1;
    memset(entries, 0, sizeof(entries));
    for (i = 0; i < 60; ++i) {
        const cg_character_addressbook_entry *entry = owner->addressbook + i;

        entries[i].present = entry->present;
        if (!entry->present) continue;
        if (memchr(entry->name, '\0', sizeof(entry->name)) == NULL ||
            memchr(entry->own_title, '\0', sizeof(entry->own_title)) == NULL) return 0;
        entries[i].sequence = entry->sequence;
        entries[i].level = entry->level;
        entries[i].online_server = entry->online_server;
        entries[i].image = entry->image;
        entries[i].name = entry->name;
        entries[i].own_title = entry->own_title;
        entries[i].guild_name = addressbook_guild_name(network, entry, 0);
    }
    for (guild = 0; guild < 2; ++guild) {
        if (!cg_world_protocol_addressbook_payload(entries, guild, payload, sizeof(payload), &length) ||
            !cg_world_protocol_addressbook(payload, guild, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, slot, packet, length)) return 0;
    }
    return 1;
}

int cg_login_network_remove_addressbook(cg_login_network *network, int slot, int32_t serial, int position)
{
    cg_character_runtime *owner;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    if (!cg_character_addressbook_remove(owner->addressbook, position)) return 1;
    return cg_login_network_send_addressbook(network, slot, serial);
}

static int receive_addressbook_remove(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    size_t size;
    size_t count;
    int position;

    if (strncmp(packet, "FPkR", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    position = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    return cg_login_network_remove_addressbook(network, slot, network->connections[slot].session.serial, position);
}

static int apply_addressbook_reply(cg_login_network *network, const char *status,
                                    const char *value, const char *key)
{
    char *decoded;
    char *details;
    char *registration_text;
    char *values[5] = {"", "", "", "", ""};
    size_t input = 0;
    size_t used = 0;
    size_t i;
    size_t slot;
    int registration;
    int failed = strcmp(status, "failed") == 0;
    int success = 1;

    decoded = malloc(strlen(key) + 1);
    details = malloc(strlen(value) + 1);
    if (decoded == NULL || details == NULL) {
        free(decoded);
        free(details);
        return 0;
    }
    while (key[input] != '\0') {
        unsigned char c = (unsigned char)key[input++];

        if (c >= 0x80 && key[input] != '\0') {
            decoded[used++] = (char)c;
            decoded[used++] = key[input++];
        } else if (c == '\\' && key[input] != '\0') {
            c = (unsigned char)key[input++];
            if (c == 'n') decoded[used++] = '\n';
            else if (c == 'c') decoded[used++] = ',';
            else if (c == 'z') decoded[used++] = '|';
            else if (c == 'y') decoded[used++] = '\\';
        } else decoded[used++] = (char)c;
    }
    decoded[used] = '\0';
    registration_text = strchr(decoded, '#');
    if (registration_text == NULL) goto done;
    *registration_text++ = '\0';
    if (*decoded == '\0' || *registration_text == '\0') goto done;
    registration = atoi(registration_text);
    memcpy(details, value, strlen(value) + 1);
    values[0] = details;
    for (i = 1; i < 5; ++i) {
        char *separator = strchr(values[i - 1], '|');

        if (separator == NULL) break;
        *separator = '\0';
        values[i] = separator + 1;
    }
    {
        char *separator = strchr(values[4], '|');

        if (separator != NULL) *separator = '\0';
    }
    for (slot = 0; slot < network->count; ++slot) {
        cg_character_runtime *owner = item_target_character(network, (int)slot);

        if (owner == NULL) continue;
        for (i = 0; i < 60; ++i) {
            cg_character_addressbook_entry *entry = owner->addressbook + i;

            if (!entry->present || entry->registration != registration ||
                memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL ||
                strcmp(entry->cdkey, decoded) != 0) continue;
            if (failed) entry->present = 0;
            else {
                size_t size = strlen(values[2]);

                if (size >= sizeof(entry->own_title)) {
                    size = 0;
                    while (size < sizeof(entry->own_title) - 1) {
                        size_t width = (unsigned char)values[2][size] >= 0x80 ? 2 : 1;

                        if (width > sizeof(entry->own_title) - 1 - size) break;
                        size += width;
                    }
                }
                entry->online_server = atoi(values[0]);
                entry->level = atoi(values[1]);
                memcpy(entry->own_title, values[2], size);
                entry->own_title[size] = '\0';
                entry->image = atoi(values[3]);
                entry->guild_id = atoi(values[4]);
            }
            if (!cg_login_network_send_addressbook_entry(network, (int)slot,
                    network->connections[slot].session.serial, (int)i, 0)) success = 0;
        }
    }

done:
    free(decoded);
    free(details);
    return success;
}

int cg_login_network_initialize_addressbook(cg_login_network *network, int slot, int32_t serial)
{
    cg_login_connection *connection;
    cg_character_runtime *owner;
    size_t i;
    int success = 1;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    connection = network->connections + slot;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    if (connection->addressbook_registered != 0) return 1;
    if (!addressbook_presence(network, slot, 1)) success = 0;
    for (i = 0; i < 60; ++i) {
        cg_character_addressbook_entry *entry = owner->addressbook + i;
        const cg_character_addressbook_entry *cached = NULL;
        uint64_t order = 0;
        size_t other_slot;

        if (!entry->present) continue;
        if (memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL) return 0;
        entry->online_server = 0;
        for (other_slot = 0; other_slot < network->count; ++other_slot) {
            cg_login_connection *other_connection = network->connections + other_slot;
            cg_character_runtime *other;
            size_t j;

            if (other_slot == (size_t)slot || other_connection->addressbook_registered == 0) continue;
            other = item_target_character(network, (int)other_slot);
            if (other == NULL) continue;
            for (j = 0; j < 60; ++j) {
                const cg_character_addressbook_entry *candidate = other->addressbook + j;

                if (candidate->present && candidate->registration_order > order &&
                    candidate->registration == entry->registration &&
                    memchr(candidate->cdkey, '\0', sizeof(candidate->cdkey)) != NULL &&
                    strcmp(candidate->cdkey, entry->cdkey) == 0) {
                    cached = candidate;
                    order = candidate->registration_order;
                }
            }
        }
        if (cached != NULL) {
            entry->level = cached->level;
            entry->image = cached->image;
            entry->online_server = cached->online_server;
            memcpy(entry->own_title, cached->own_title, sizeof(entry->own_title));
            entry->guild_id = cached->guild_id;
        } else if (network->upstream_emit != NULL) {
            char packet[2112];
            size_t length;

            if (!cg_login_protocol_broadcast_query(entry->cdkey, entry->registration, 0,
                                                    packet, sizeof(packet), &length) ||
                !network->upstream_emit(network->upstream_context, network->upstream_slot,
                                        packet, length)) success = 0;
        }
    }
    if (network->addressbook_registration_sequence > UINT64_MAX - 60u) return 0;
    for (i = 0; i < 60; ++i) {
        if (owner->addressbook[i].present) {
            owner->addressbook[i].registration_order = ++network->addressbook_registration_sequence;
        }
    }
    connection->addressbook_registered = 1;
    if (!cg_login_network_send_addressbook(network, slot, serial)) success = 0;
    if (network->upstream_emit != NULL) {
        char packet[96];
        size_t length;

        if (!cg_login_protocol_message_flush(owner->state.cdkey, owner->state.integers[49],
                                                packet, sizeof(packet), &length) ||
            !network->upstream_emit(network->upstream_context, network->upstream_slot,
                                    packet, length)) success = 0;
    }
    return success;
}

int cg_login_network_send_addressbook_entry(cg_login_network *network, int slot, int32_t serial,
                                            int position, int32_t update)
{
    cg_character_runtime *owner;
    const cg_character_addressbook_entry *entry;
    cg_world_addressbook_entry view = {0};
    char packet[288];
    size_t length;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial || position < 0 || position > 60) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    if (owner->work_4148 != 0) return 1;
    if (position != 60) {
        entry = owner->addressbook + position;
        view.present = entry->present;
        if (entry->present) {
            if (memchr(entry->name, '\0', sizeof(entry->name)) == NULL ||
                memchr(entry->own_title, '\0', sizeof(entry->own_title)) == NULL) return 0;
            view.sequence = entry->sequence;
            view.level = entry->level;
            view.online_server = entry->online_server;
            view.image = entry->image;
            view.name = entry->name;
            view.own_title = entry->own_title;
            view.guild_name = addressbook_guild_name(network, entry, 1);
        }
    }
    return cg_world_protocol_addressbook_entry(position, &view, update, packet, sizeof(packet), &length) &&
            cg_login_network_emit(network, slot, packet, length);
}

static int guild_addressbook_notify(cg_login_network *network, const cg_guild *guild, const cg_guild_member *member)
{
    size_t slot;
    int success = 1;

    for (slot = 0; slot < network->count && slot <= INT_MAX; ++slot) {
        cg_login_connection *connection = network->connections + slot;
        cg_character_runtime *owner;
        size_t i;

        if (connection->addressbook_registered == 0) continue;
        owner = item_target_character(network, (int)slot);
        if (owner == NULL) continue;
        for (i = 0; i < 60; ++i) {
            cg_character_addressbook_entry *entry = owner->addressbook + i;

            if (!entry->present || entry->registration != member->registration ||
                memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL ||
                strcmp(entry->cdkey, member->cdkey) != 0) continue;
            entry->online_server = member->online_server;
            entry->level = member->level;
            entry->image = member->image;
            memcpy(entry->own_title, member->own_title, sizeof(entry->own_title));
            entry->guild_id = member->title_id != -1 && guild->state != 2 ? member->guild_id : -1;
            entry->guild_title_id = member->title_id;
            if (!cg_login_network_send_addressbook_entry(network, (int)slot, connection->session.serial,
                                                            (int)i, 0)) success = 0;
        }
    }
    return success;
}

static int guild_presence_notify(cg_login_network *network, cg_guild *guild, const cg_guild_member *member, int own_update)
{
    cg_world_addressbook_entry view = {0};
    size_t i;
    int success = 1;

    if (guild == NULL || member == NULL) return 0;
    view.present = 1;
    view.sequence = member->sequence;
    view.level = member->level;
    view.online_server = member->online_server;
    view.image = member->image;
    view.name = member->name;
    view.own_title = member->own_title;
    for (i = 0; i < 110; ++i) {
        const cg_guild_member *recipient = guild->members + i;
        cg_character_runtime *owner;
        char packet[256];
        size_t length;
        int slot;

        if (!recipient->present || memchr(recipient->cdkey, '\0', sizeof(recipient->cdkey)) == NULL) continue;
        slot = mail_recipient(network, recipient->cdkey, recipient->registration);
        if (slot < 0) {
            if (own_update && recipient->sequence == member->sequence &&
                !guild_addressbook_notify(network, guild, member)) success = 0;
            continue;
        }
        owner = item_target_character(network, slot);
        if (own_update && recipient->sequence == member->sequence) {
            uint32_t permissions;

            owner->state.guild_title_id = member->title_id;
            owner->state.guild_sequence = member->sequence;
            if ((uint32_t)member->title_id < 32u) {
                permissions = (uint32_t)guild->permissions[member->title_id];
                if (member->title_id == 0) permissions |= 0x80u;
                if (!cg_world_protocol_guild_member_state(member->title_id, guild->updated_time,
                        permissions <= INT32_MAX ? (int32_t)permissions : -1 - (int32_t)(UINT32_MAX - permissions),
                        1, packet, sizeof(packet), &length) ||
                    !cg_login_network_emit(network, slot, packet, length)) success = 0;
            } else success = 0;
            if (network->world != NULL && !broadcast_entry_object(network, owner)) success = 0;
            if (own_update == 2) {
                if (!cg_login_network_send_guild(network, slot, network->connections[slot].session.serial)) success = 0;
                if (!guild_addressbook_notify(network, guild, member)) success = 0;
                continue;
            }
        }
        if (member->title_id != -1 &&
            (!cg_world_protocol_guild_member(member->sequence, &view, member->title_id, packet, sizeof(packet), &length) ||
             !cg_login_network_emit(network, slot, packet, length))) success = 0;
        if (!cg_world_protocol_guild_member_state(0, guild->updated_time, 0, 0, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, slot, packet, length)) success = 0;
        if (own_update && recipient->sequence == member->sequence &&
            !guild_addressbook_notify(network, guild, member)) success = 0;
    }
    return success;
}

static int guild_parameters_notify(cg_login_network *network, cg_character_runtime *owner, uint32_t mask)
{
    cg_guild *guild = cg_guild_find(network->guilds, owner->state.guild_id);
    cg_guild_member *member = cg_guild_member_sequence(guild, owner->state.guild_sequence);
    char packet[8192];
    size_t length;
    int success;

    if (guild == NULL || member == NULL || guild->state == 2) return 0;
    if ((mask & 2u) != 0) memcpy(member->own_title, owner->state.own_title, sizeof(member->own_title));
    if ((mask & 0x10u) != 0) member->level = owner->state.integers[8];
    if ((mask & 0x40u) != 0) member->image = owner->state.integers[53];
    success = guild_presence_notify(network, guild, member, mask == 0xffffu ? 2 : 1);
    if (network->upstream_emit != NULL &&
        (!cg_login_protocol_guild_member_parameters(guild, member, mask, network->upstream_number,
                                                        packet, sizeof(packet), &length) ||
         !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length))) success = 0;
    return success;
}

int cg_login_network_level_updated(cg_login_network *network, cg_character_pool *pool, int number)
{
    cg_character_runtime *owner;
    cg_login_connection *connection;
    char packet[4096];
    size_t length;
    size_t slot;

    if (network == NULL || pool == NULL || network->count > INT_MAX ||
        (network->count != 0 && network->connections == NULL)) return 0;
    owner = cg_character_pool_get(pool, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (owner->state.guild_id != -1) {
        if (network->guild_parameters_updated != NULL)
            return network->guild_parameters_updated(network->guild_parameters_context, owner, UINT32_C(0x10)) != 0;
        return guild_parameters_notify(network, owner, UINT32_C(0x10));
    }
    if (network->upstream_emit == NULL) return 1;
    for (slot = 0; slot < network->count; ++slot) {
        connection = &network->connections[slot];
        if (connection->character_pool != pool || connection->character_number != number ||
            item_target_character(network, (int)slot) != owner) continue;
        return cg_login_protocol_addressbook_update(owner->state.cdkey, owner->state.integers[49],
                   network->upstream_number, owner->state.integers[8], owner->state.own_title,
                   owner->state.integers[53], -1, connection->session.serial,
                   packet, sizeof(packet), &length) &&
               network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length);
    }
    return 1;
}

static int finish_guild_save(cg_login_network *network, cg_character_runtime *owner)
{
    cg_guild *guild = cg_guild_find(network->guilds, owner->state.guild_id);
    cg_guild_member *member = cg_guild_member_identity(guild, owner->state.cdkey, owner->state.integers[49]);
    uint32_t current_time = (uint32_t)network->current_time;
    char packet[8192];
    size_t length;
    int success;

    if (member == NULL || member->character_number != owner->number) return 1;
    guild->updated_time = current_time <= INT32_MAX ? (int32_t)current_time : -1 - (int32_t)(UINT32_MAX - current_time);
    member->character_number = -1;
    if (member->title_id == -1) return 1;
    member->online_server = 0;
    success = guild_presence_notify(network, guild, member, 1);
    if (network->upstream_emit != NULL &&
        (!cg_login_protocol_guild_member_parameters(guild, member, 0x20, network->upstream_number,
                                                        packet, sizeof(packet), &length) ||
         !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length))) success = 0;
    return success;
}

static int initialize_guild_membership(cg_login_network *network, int slot, uint32_t current_time)
{
    cg_character_runtime *owner = item_target_character(network, slot);
    cg_guild *guild;
    cg_guild_member *member;

    if (owner == NULL) return 0;
    if (owner->state.guild_id == -1 || network->guilds == NULL) return 1;
    guild = cg_guild_find(network->guilds, owner->state.guild_id);
    member = cg_guild_member_identity(guild, owner->state.cdkey, owner->state.integers[49]);
    if (member == NULL) {
        cg_character_login_clear_guild(&owner->state);
        return 1;
    }
    if (member->title_id != -1) {
        member->character_number = owner->number;
        member->online_server = network->upstream_number;
        member->image = owner->state.integers[53];
        if ((uint32_t)member->work_74 >= 32u) member->work_74 = 31;
        member->title_id = member->work_74;
        owner->state.guild_title_id = member->title_id;
        owner->state.guild_sequence = member->sequence;
        if (guild->state != 2) {
            guild->updated_time = current_time <= INT32_MAX ? (int32_t)current_time : -1 - (int32_t)(UINT32_MAX - current_time);
            if (network->guild_parameters_updated != NULL) {
                return network->guild_parameters_updated(network->guild_parameters_context, owner, 0xffff) != 0;
            }
            return guild_parameters_notify(network, owner, 0xffff);
        }
    }
    return leave_guild_member(network, guild, slot, owner);
}

static int addressbook_presence(cg_login_network *network, int slot, int online)
{
    cg_login_connection *connection = network->connections + slot;
    cg_character_runtime *owner = cg_character_pool_get(connection->character_pool, connection->character_number);
    const cg_character_snapshot *source;
    int guild_id;
    int success = 1;
    size_t other_slot;

    if (owner == NULL || owner->source == NULL || owner->source != connection->loaded_character ||
        connection->world_character != &owner->state) return 0;
    if (!online && connection->addressbook_registered == 0) return 1;
    source = owner->source->character;
    if (source == NULL || source->count != 431 || source->values == NULL) return 0;
    guild_id = owner->state.guild_id;
    if (guild_id != -1 && network->guilds != NULL) {
        cg_guild *guild = cg_guild_find(network->guilds, guild_id);

        if (guild == NULL || guild->state == 2 ||
            cg_guild_member_sequence(guild, owner->state.guild_sequence) == NULL) {
            owner->state.guild_id = -1;
            guild_id = -1;
        }
    }
    if (guild_id != -1) {
        if (network->guilds != NULL) {
            cg_guild *guild = cg_guild_find(network->guilds, guild_id);
            int32_t sequence = owner->state.guild_sequence;

            if (!cg_guild_member_presence(guild, sequence, online ? network->upstream_number : 0,
                                            owner->state.integers[53])) success = 0;
        }
        if (network->guild_presence_updated != NULL) {
            if (!network->guild_presence_updated(network->guild_parameters_context, owner, online)) success = 0;
        } else if (network->guilds != NULL) {
            cg_guild *guild = cg_guild_find(network->guilds, guild_id);
            int32_t sequence = owner->state.guild_sequence;
            cg_guild_member *member = cg_guild_member_sequence(guild, sequence);
            char packet[8192];
            size_t length;

            if (!guild_presence_notify(network, guild, member, 1)) success = 0;
            if (network->upstream_emit != NULL &&
                (!cg_login_protocol_guild_member_presence(guild, member, network->upstream_number,
                    packet, sizeof(packet), &length) ||
                 !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length))) success = 0;
        }
    } else if (connection->socket_fd >= 0 && network->upstream_emit != NULL) {
        char packet[4096];
        size_t length;

        if (!cg_login_protocol_addressbook_update(owner->state.cdkey, owner->state.integers[49],
                online ? network->upstream_number : 0, owner->state.integers[8], owner->state.own_title,
                owner->state.integers[53], -1, connection->session.serial,
                packet, sizeof(packet), &length) ||
            !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
    }
    if (online) return success;
    for (other_slot = 0; other_slot < network->count; ++other_slot) {
        cg_login_connection *other_connection = network->connections + other_slot;
        cg_character_runtime *other;
        size_t i;

        if (other_connection->addressbook_registered == 0) continue;
        other = item_target_character(network, (int)other_slot);
        if (other == NULL) continue;
        for (i = 0; i < 60; ++i) {
            cg_character_addressbook_entry *entry = other->addressbook + i;

            if (!entry->present || entry->registration != owner->state.integers[49] ||
                memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL ||
                strcmp(entry->cdkey, owner->state.cdkey) != 0) continue;
            entry->online_server = 0;
            if (!cg_login_network_send_addressbook_entry(network, (int)other_slot,
                    other_connection->session.serial, (int)i, 0)) success = 0;
        }
    }
    connection->addressbook_registered = 0;
    return success;
}

static void addressbook_network_message(void *context, cg_character_runtime *owner, int message_id, const char *name)
{
    party_network_notifications *binding = context;
    const cg_localized_messages *messages = NULL;
    const cg_login_inventory_action_context *actions = binding->network->inventory_actions;
    char text[160];
    char packet[512];
    size_t length;
    int slot = party_network_slot(binding, owner);
    int written;

    if (slot < 0 || owner->work_4148 != 0) return;
    if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
        actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
    written = name == NULL ? snprintf(text, sizeof(text), "%s", cg_localized_message_get(messages, message_id)) :
                snprintf(text, sizeof(text), cg_localized_message_get(messages, message_id), name);
    if (written < 0 || !cg_world_protocol_zd(text, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, slot, packet, length)) binding->success = 0;
}

static void addressbook_network_registered(void *context, cg_character_runtime *owner, int position)
{
    party_network_notifications *binding = context;

    if (binding->network->addressbook_registration_sequence == UINT64_MAX) {
        binding->success = 0;
        return;
    }
    owner->addressbook[position].registration_order = ++binding->network->addressbook_registration_sequence;
}

static void addressbook_network_updated(void *context, cg_character_runtime *owner, int position)
{
    party_network_notifications *binding = context;
    int slot = party_network_slot(binding, owner);

    if (slot >= 0 && !cg_login_network_send_addressbook_entry(binding->network, slot,
            binding->network->connections[slot].session.serial, position, 1)) binding->success = 0;
}

static void addressbook_network_action(void *context, cg_character_runtime *owner, int event)
{
    party_network_notifications *binding = context;
    int slot = party_network_slot(binding, owner);

    if (slot >= 0 && !cg_login_network_broadcast_action(binding->network, slot, event, 1)) binding->success = 0;
}

int cg_login_network_exchange_addressbook(cg_login_network *network, int slot, int32_t serial, int target)
{
    cg_character_runtime *owner;
    party_network_notifications binding;
    cg_character_addressbook_exchange_context context;
    int result;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return -1;
    binding.network = network;
    binding.pool = network->connections[slot].character_pool;
    binding.success = 1;
    context.server_number = network->upstream_number;
    context.registered = addressbook_network_registered;
    context.updated = addressbook_network_updated;
    context.message = addressbook_network_message;
    context.action = addressbook_network_action;
    context.sound = party_network_sound;
    context.context = &binding;
    result = cg_character_pool_exchange_addressbook(binding.pool, owner->number, target, &context);
    return binding.success ? result : -1;
}

static int addressbook_request_exchange(cg_login_network *network, int slot, cg_character_runtime *owner)
{
    party_network_notifications binding = {network, network->connections[slot].character_pool, 1};
    const cg_localized_messages *messages = NULL;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    size_t count;
    int found;
    int result;

    result = cg_character_pool_addressbook_candidates(binding.pool, owner->number, &count, &found);
    if (result < 0) return 0;
    if (result == 0) addressbook_network_message(&binding, owner, 1283, NULL);
    else if (count == 1) {
        cg_character_runtime *target = cg_character_pool_get(binding.pool, owner->addressbook_targets[0]);

        if (target == NULL || target->work_784 != 1 || owner->work_784 != 1) return 1;
        return cg_login_network_exchange_addressbook(network, slot,
                    network->connections[slot].session.serial, target->number) >= 0;
    } else if (count > 1) {
        char text[1025];
        char packet[4200];
        size_t used;
        size_t length;
        size_t i;
        int written;

        if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
            actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
        written = snprintf(text, sizeof(text), "%s", cg_localized_message_get(messages, 1280));
        if (written < 0 || (size_t)written >= sizeof(text)) return 0;
        used = (size_t)written;
        for (i = 0; i < count; ++i) {
            const cg_character_runtime *target = cg_character_pool_get(binding.pool, owner->addressbook_targets[i]);
            size_t size;

            if (target == NULL || memchr(target->state.name, '\0', sizeof(target->state.name)) == NULL) return 0;
            size = strlen(target->state.name);
            if (size + 1 > 1024 - used) break;
            memcpy(text + used, target->state.name, size);
            used += size;
            text[used++] = '\n';
            text[used] = '\0';
        }
        return cg_world_protocol_addressbook_window(text, packet, sizeof(packet), &length) &&
                    cg_login_network_emit(network, slot, packet, length);
    } else addressbook_network_message(&binding, owner, found ? 1279 : 1278, NULL);
    return binding.success;
}

static int receive_addressbook_exchange(cg_login_network *network, int slot, char *packet,
                                        const int32_t current_time[2])
{
    cg_character_runtime *owner;
    char **parts;
    size_t size;
    size_t count;
    int32_t x;
    int32_t y;

    if (strncmp(packet, "vcAz", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    x = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    y = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    free(parts);
    if (!party_verify_position(network, slot, owner, x, y, current_time)) return 0;
    return addressbook_request_exchange(network, slot, owner);
}

static int profile_mail_message(cg_login_network *network, int slot, int id, const char *name)
{
    const cg_localized_messages *messages = NULL;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    char text[256];
    char packet[600];
    size_t length;
    int written;

    if (item_target_character(network, slot)->work_4148 != 0) return 1;
    if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
        actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
    written = name == NULL ? snprintf(text, sizeof(text), "%s", cg_localized_message_get(messages, id)) :
                snprintf(text, sizeof(text), cg_localized_message_get(messages, id), name);
    return written >= 0 && cg_world_protocol_zd(text, packet, sizeof(packet), &length) &&
            cg_login_network_emit(network, slot, packet, length);
}

int cg_login_network_send_profile_mail(cg_login_network *network, int slot, int32_t serial,
                                        int recipient, const char *name, const char *text, int32_t flags)
{
    cg_character_runtime *owner;
    cg_character_runtime *target;
    cg_character_pool *pool;
    time_t timestamp;
    struct tm *converted;
    int date[5];
    char payload[2048];
    char packet[4160];
    size_t length;
    size_t i;
    int success;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial || name == NULL || text == NULL) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL || owner->work_784 != 1) return 0;
    pool = network->connections[slot].character_pool;
    target = cg_character_pool_profile_player(pool, recipient, name);
    if (target == NULL || target->work_784 != 1) {
        return profile_mail_message(network, slot, 1318, NULL) ? 0 : -1;
    }
    timestamp = (time_t)network->current_time;
    converted = localtime(&timestamp);
    if (converted == NULL) return -1;
    date[0] = converted->tm_year + 1900;
    date[1] = converted->tm_mon + 1;
    date[2] = converted->tm_mday;
    date[3] = converted->tm_hour;
    date[4] = converted->tm_min;
    if (!cg_world_protocol_profile_mail_payload(date, text, payload, sizeof(payload), &length)) return -1;
    if (memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) == NULL ||
        memchr(target->state.cdkey, '\0', sizeof(target->state.cdkey)) == NULL) return -1;
    if (cg_character_pool_find_profile_contact(pool, owner->number, target->number) == -1 ||
        (strcmp(owner->state.cdkey, target->state.cdkey) != 0 &&
         cg_character_pool_find_profile_contact(pool, target->number, owner->number) == -1)) {
        return profile_mail_message(network, slot, 1289, target->state.name) ? 0 : -1;
    }
    success = profile_mail_message(network, slot, 1322, target->state.name);
    if (target->work_4148 != 0) return success ? 1 : -1;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;

        if (connection->socket_fd < 0 || connection->character_pool != pool ||
            connection->character_number != target->number || connection->loaded_character != target->source) continue;
        if (!cg_world_protocol_profile_mail(owner->work_4250, payload, flags, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, (int)i, packet, length)) success = 0;
        break;
    }
    return success ? 1 : -1;
}

static void profile_mail_unescape(char *text)
{
    size_t input = 0;
    size_t used = 0;

    while (text[input] != '\0') {
        unsigned char value = (unsigned char)text[input++];

        if (value >= 0x80 && text[input] != '\0') {
            text[used++] = (char)value;
            text[used++] = text[input++];
        } else if (value == '\\') {
            value = (unsigned char)text[input];
            if (value == '\0') break;
            ++input;
            if (value == 'n') text[used++] = '\n';
            else if (value == 'c') text[used++] = ',';
            else if (value == 'z') text[used++] = '|';
            else if (value == 'y') text[used++] = '\\';
        } else text[used++] = (char)value;
    }
    text[used] = '\0';
}

static int apply_guild_info(cg_login_network *network, cg_guild *guild, char *record)
{
    char *fields[4] = {record, "", "", ""};
    int32_t previous = guild->updated_time;
    uint32_t current_time = (uint32_t)network->current_time;
    size_t i;
    int success = 1;
    int changed = 0;

    for (i = 1; i < 4; ++i) {
        char *separator = strchr(fields[i - 1], '|');

        if (separator == NULL) break;
        *separator = '\0';
        fields[i] = separator + 1;
    }
    {
        char *separator = strchr(fields[3], '|');

        if (separator != NULL) *separator = '\0';
    }
    if (fields[1][0] != '\0') {
        if (cg_guild_set_names(guild, fields[1], guild->room_name, 0) < 0) return 0;
        guild->updated_time = previous;
        if (!guild_names_notify(network, guild, 4)) success = 0;
        changed = 1;
    }
    if (fields[2][0] != '\0') {
        if (cg_guild_set_names(guild, guild->name, fields[2], 0) < 0) return 0;
        guild->updated_time = previous;
        if (!guild_names_notify(network, guild, 8)) success = 0;
        changed = 1;
    }
    guild->floor = atoi(fields[3]);
    if (changed) {
        guild->updated_time = current_time <= INT32_MAX ? (int32_t)current_time : -1 - (int32_t)(UINT32_MAX - current_time);
    }
    return success;
}

static int apply_guild_title(cg_login_network *network, cg_guild *guild, char *record)
{
    char *fields[4] = {record, "", "", ""};
    uint32_t current_time = (uint32_t)network->current_time;
    size_t i;
    int title;
    int success;

    for (i = 1; i < 4; ++i) {
        char *separator = strchr(fields[i - 1], '|');

        if (separator == NULL) break;
        *separator = '\0';
        fields[i] = separator + 1;
    }
    {
        char *separator = strchr(fields[3], '|');

        if (separator != NULL) *separator = '\0';
    }
    if (fields[1][0] == '\0') return 1;
    title = atoi(fields[1]);
    if (title < 0 || title >= 32) return 1;
    if (!cg_guild_update_title(guild, title, atoi(fields[3]), fields[2])) return 0;
    success = guild_title_notify(network, guild, title);
    guild->updated_time = current_time <= INT32_MAX ? (int32_t)current_time : -1 - (int32_t)(UINT32_MAX - current_time);
    return success;
}

static int guild_member_deleted_notify(cg_login_network *network, cg_guild *guild, const cg_guild_member *member)
{
    size_t i;
    int success = 1;

    for (i = 0; i < 110; ++i) {
        const cg_guild_member *recipient = guild->members + i;
        int slot;

        if (!recipient->present || memchr(recipient->cdkey, '\0', sizeof(recipient->cdkey)) == NULL) continue;
        slot = mail_recipient(network, recipient->cdkey, recipient->registration);
        if (slot >= 0) {
            cg_character_runtime *owner = item_target_character(network, slot);
            int own = recipient->sequence == member->sequence;
            char packet[2048];
            size_t length;

            if (!cg_world_protocol_guild_removed(own ? guild->id : member->sequence, own,
                                                    packet, sizeof(packet), &length) ||
                !cg_login_network_emit(network, slot, packet, length)) success = 0;
            if (own) {
                const char *message = member->title_id == -1 && guild->state == 2 ?
                                        network->guild_dissolved_message : network->guild_member_removed_message;

                if (owner->work_4148 == 0 &&
                    (!cg_world_protocol_zd(message == NULL ? "" : message, packet, sizeof(packet), &length) ||
                     !cg_login_network_emit(network, slot, packet, length))) success = 0;
                owner->state.guild_id = -1;
                if (network->world != NULL && !broadcast_entry_object(network, owner)) success = 0;
            } else if (!cg_world_protocol_guild_member_state(0, guild->updated_time, 0, 0,
                                                            packet, sizeof(packet), &length) ||
                       !cg_login_network_emit(network, slot, packet, length)) success = 0;
        }
        if (recipient->sequence == member->sequence &&
            !guild_addressbook_notify(network, guild, member)) success = 0;
    }
    return success;
}

static int apply_guild_member_deleted(cg_login_network *network, cg_guild *guild, char *record)
{
    char *field = strchr(record, '|');
    cg_guild_member *member;
    int result;

    if (field == NULL) return 1;
    member = cg_guild_member_sequence(guild, atoi(field + 1));
    if (member == NULL) return 1;
    if (member->title_id != -1) {
        uint32_t count = (uint32_t)guild->member_count - 1u;

        guild->member_count = count <= INT32_MAX ? (int32_t)count : -1 - (int32_t)(UINT32_MAX - count);
        member->guild_id = -1;
    }
    result = guild_member_deleted_notify(network, guild, member);
    memset(member, 0, sizeof(*member));
    member->character_number = -1;
    return result;
}

static int guild_dissolution_notify(cg_login_network *network, cg_guild *guild)
{
    size_t i;
    int success = 1;

    for (i = 0; i < 110; ++i) {
        const cg_guild_member *member = guild->members + i;
        int slot;

        if (!member->present || memchr(member->cdkey, '\0', sizeof(member->cdkey)) == NULL) continue;
        slot = mail_recipient(network, member->cdkey, member->registration);
        if (slot >= 0) {
            cg_character_runtime *owner = item_target_character(network, slot);
            char packet[2048];
            size_t length;

            if (!cg_world_protocol_guild_removed(guild->id, 1, packet, sizeof(packet), &length) ||
                !cg_login_network_emit(network, slot, packet, length)) success = 0;
            if (owner->work_4148 == 0 &&
                (!cg_world_protocol_zd(network->guild_dissolution_message == NULL ? "" : network->guild_dissolution_message,
                                        packet, sizeof(packet), &length) ||
                 !cg_login_network_emit(network, slot, packet, length))) success = 0;
            if (network->world != NULL && !broadcast_entry_object(network, owner)) success = 0;
        }
        if (!guild_addressbook_notify(network, guild, member)) success = 0;
    }
    return success;
}

static int apply_guild_dissolution(cg_login_network *network, cg_guild *guild)
{
    size_t i;
    int success;

    guild->state = 2;
    success = guild_dissolution_notify(network, guild);
    for (i = 0; i < 110; ++i) {
        cg_guild_member *member = guild->members + i;

        if (!member->present || member->online_server <= 0) continue;
        if (member->online_server == network->upstream_number) {
            int slot = mail_recipient(network, member->cdkey, member->registration);

            if (slot >= 0) cg_character_login_clear_guild(&item_target_character(network, slot)->state);
        }
        memset(member, 0, sizeof(*member));
        member->character_number = -1;
    }
    return success;
}

static int apply_guild_member_added(cg_login_network *network, cg_guild *guild, const char *account,
                                    int32_t registration, const char *record)
{
    cg_guild_member *member;
    int32_t original;
    size_t attempts;
    int success = 1;

    if (cg_guild_member_identity(guild, account, registration) != NULL) return 1;
    member = cg_guild_member_add(guild, account, registration, record);
    if (member == NULL) return 0;
    original = member->sequence;
    if (guild->server_number == network->upstream_number) {
        for (attempts = 0; attempts < 110; ++attempts) {
            size_t i;
            uint32_t next;

            for (i = 0; i < 110; ++i) {
                const cg_guild_member *other = guild->members + i;

                if (other != member && other->present && other->sequence == member->sequence) break;
            }
            if (i == 110) break;
            next = (uint32_t)member->sequence + 1u;
            member->sequence = next <= INT32_MAX ? (int32_t)next : -1 - (int32_t)(UINT32_MAX - next);
            member->work_78 = member->sequence;
        }
        if (member->sequence != original && network->upstream_emit != NULL) {
            char packet[8192];
            size_t length;

            if (!cg_login_protocol_guild_member_event(guild, member, 0, 4, member->sequence, network->upstream_number,
                                                        packet, sizeof(packet), &length) ||
                !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
            if (!cg_login_protocol_guild_member_event(guild, member, 0, 0xffff, original, network->upstream_number,
                                                        packet, sizeof(packet), &length) ||
                !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
        }
    }
    if (!guild_presence_notify(network, guild, member, 1)) success = 0;
    return success;
}

static int apply_guild_all_members(cg_login_network *network, cg_guild *guild, char *record)
{
    char *cursor = strchr(record, '|');
    int count;
    int i;
    int success = 1;

    if (cursor == NULL) return 1;
    count = atoi(++cursor);
    cursor = strchr(cursor, '|');
    if (cursor == NULL) return count < 1;
    ++cursor;
    for (i = 0; i < count; ++i) {
        char *account = cursor;
        char *registration = strchr(account, '|');
        char *changes;
        uint32_t mask;
        uint32_t bit;
        cg_guild_member *member;

        if (registration == NULL) return 0;
        *registration++ = '\0';
        changes = strchr(registration, '|');
        if (changes == NULL) return 0;
        *changes++ = '\0';
        mask = (uint32_t)atoi(changes);
        cursor = strchr(changes, '|');
        if (cursor != NULL) ++cursor;
        for (bit = 1; bit <= 0x40u; bit <<= 1) {
            if ((mask & bit) != 0) {
                if (cursor == NULL) return 0;
                cursor = strchr(cursor, '|');
                if (cursor != NULL) ++cursor;
            }
        }
        member = cg_guild_member_identity(guild, account, atoi(registration));
        if (member == NULL) {
            member = cg_guild_member_add(guild, account, atoi(registration), changes);
            if (member == NULL) return 0;
        } else if (!cg_guild_member_update(member, changes)) return 0;
        if (!guild_presence_notify(network, guild, member, 1)) success = 0;
        if (cursor == NULL && i + 1 < count) return 0;
    }
    return success;
}

static int apply_guild_master(cg_login_network *network, cg_guild *guild, char *record)
{
    char *fields[11];
    size_t size = 0;
    size_t i;
    int success = 1;

    fields[0] = record;
    for (i = 1; i < 11; ++i) {
        char *separator = strchr(fields[i - 1], '|');

        if (separator == NULL) return 0;
        fields[i] = separator + 1;
    }
    fields[2][-1] = '\0';
    fields[3][-1] = '\0';
    while (fields[1][size] != '\0' && size < sizeof(guild->cdkey) - 1) {
        size_t width = (unsigned char)fields[1][size] >= 0x80 && fields[1][size + 1] != '\0' ? 2 : 1;

        if (width > sizeof(guild->cdkey) - 1 - size) break;
        size += width;
    }
    memcpy(guild->cdkey, fields[1], size);
    guild->cdkey[size] = '\0';
    guild->registration = atoi(fields[2]);
    for (i = 3; i <= 7; i += 4) {
        cg_guild_member *member;

        fields[i + 1][-1] = '\0';
        fields[i + 2][-1] = '\0';
        member = cg_guild_member_identity(guild, fields[i], atoi(fields[i + 1]));
        if (member == NULL || !cg_guild_member_update(member, fields[i + 2])) return 0;
        if (!guild_presence_notify(network, guild, member, 1)) success = 0;
    }
    return success;
}

static int apply_guild_reply(cg_login_network *network, const char *status, const char *value, const char *key)
{
    char *decoded = NULL;
    char *record = NULL;
    char *identifier;
    char *command;
    char *account;
    char *registration;
    char *changes;
    cg_guild *guild;
    cg_guild_member *member;
    size_t size;
    int result = 1;

    if (strcmp(status, "failed") == 0) return 1;
    size = strlen(key);
    if (size == SIZE_MAX) return 0;
    decoded = malloc(size + 1);
    size = strlen(value);
    if (size == SIZE_MAX) { result = 0; goto done; }
    record = malloc(size + 1);
    if (decoded == NULL || record == NULL) { result = 0; goto done; }
    memcpy(decoded, key, strlen(key) + 1);
    memcpy(record, value, size + 1);
    profile_mail_unescape(decoded);
    profile_mail_unescape(record);
    identifier = strchr(decoded, '#');
    if (identifier == NULL) goto done;
    *identifier++ = '\0';
    command = strchr(decoded, '_');
    if (command != NULL) *command = '\0';
    if (strcmp(decoded, "GuildUpdateMember") != 0 && strcmp(decoded, "GuildInfo") != 0 &&
        strcmp(decoded, "GuildTitleName") != 0 && strcmp(decoded, "GuildDeleteMember") != 0 &&
        strcmp(decoded, "GuildDessolution") != 0 && strcmp(decoded, "GuildGetOutMember") != 0 &&
        strcmp(decoded, "GuildAddMember") != 0 && strcmp(decoded, "GuildUpdateAllMember") != 0 &&
        strcmp(decoded, "GuildReplaceMaster") != 0 && strcmp(decoded, "GuildOrganization") != 0) goto done;
    guild = cg_guild_find(network->guilds, atoi(identifier) % 1000000);
    if (strcmp(decoded, "GuildOrganization") == 0) {
        if (guild == NULL && network->guilds != NULL) {
            result = cg_guild_organize(network->guilds, atoi(identifier) % 1000000, record,
                                        network->guild_default_leader_title,
                                        network->guild_default_member_title) != NULL;
        }
        goto done;
    }
    if (guild == NULL || guild->state == 2) goto done;
    if (strcmp(decoded, "GuildReplaceMaster") == 0) {
        result = apply_guild_master(network, guild, record);
        goto done;
    }
    if (strcmp(decoded, "GuildUpdateAllMember") == 0) {
        result = apply_guild_all_members(network, guild, record);
        goto done;
    }
    if (strcmp(decoded, "GuildDessolution") == 0) {
        result = apply_guild_dissolution(network, guild);
        goto done;
    }
    if (strcmp(decoded, "GuildInfo") == 0) {
        result = apply_guild_info(network, guild, record);
        goto done;
    }
    if (strcmp(decoded, "GuildTitleName") == 0) {
        result = apply_guild_title(network, guild, record);
        goto done;
    }
    if (strcmp(decoded, "GuildGetOutMember") == 0) {
        result = apply_guild_getout(network, guild, record);
        goto done;
    }
    if (strcmp(decoded, "GuildDeleteMember") == 0) {
        result = apply_guild_member_deleted(network, guild, record);
        goto done;
    }
    account = strchr(record, '|');
    if (account == NULL) goto done;
    ++account;
    registration = strchr(account, '|');
    if (registration == NULL) goto done;
    *registration++ = '\0';
    changes = strchr(registration, '|');
    if (changes == NULL) goto done;
    *changes++ = '\0';
    if (strcmp(decoded, "GuildAddMember") == 0) {
        result = apply_guild_member_added(network, guild, account, atoi(registration), changes);
        goto done;
    }
    member = cg_guild_member_identity(guild, account, atoi(registration));
    if (member == NULL || member->title_id == -1) goto done;
    if (!cg_guild_member_update(member, changes)) { result = 0; goto done; }
    result = guild_presence_notify(network, guild, member, 1);

done:
    free(record);
    free(decoded);
    return result;
}

static int mail_notice(cg_login_network *network, int slot, const cg_character_runtime *owner,
                        int id, const char *name)
{
    const cg_localized_messages *messages = NULL;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    char text[256];
    char packet[600];
    size_t length;
    int written;

    if (owner->work_4148 != 0) return 1;
    if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
        actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
    written = name == NULL ? snprintf(text, sizeof(text), "%s", cg_localized_message_get(messages, id)) :
                snprintf(text, sizeof(text), cg_localized_message_get(messages, id), name, name);
    return written >= 0 && cg_world_protocol_zd(text, packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length);
}

static int mail_sender_index(const cg_character_runtime *recipient, const cg_character_runtime *sender)
{
    size_t i;

    for (i = 0; i < 60; ++i) {
        const cg_character_addressbook_entry *entry = recipient->addressbook + i;

        if (entry->present && entry->registration == sender->state.integers[49] &&
            memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) != NULL &&
            strcmp(entry->cdkey, sender->state.cdkey) == 0) return (int)i;
    }
    return -1;
}

static int mail_connection(cg_login_network *network, cg_character_pool *pool,
                            const cg_character_runtime *recipient)
{
    size_t i;

    for (i = 0; i < network->count && i <= INT_MAX; ++i) {
        if (network->connections[i].character_pool == pool &&
            item_target_character(network, (int)i) == recipient) return (int)i;
    }
    return -1;
}

static int mail_forward_record(cg_login_network *network, const char *sender, int32_t sender_registration,
                                const char *destination, int32_t registration, const char *payload,
                                int32_t flags, int32_t destination_server)
{
    char packet[4800];
    size_t length;

    if (network->mail != NULL && network->mail->forward != NULL) {
        return network->mail->forward(network->mail->context, sender, sender_registration,
                                        destination, registration, payload, flags, network->upstream_number, destination_server);
    }
    return network->upstream_emit != NULL &&
                cg_login_protocol_message(sender, sender_registration, destination,
                    registration, payload, flags, network->upstream_number, destination_server,
                    packet, sizeof(packet), &length) &&
                network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length);
}

static int mail_forward(cg_login_network *network, const cg_character_runtime *owner,
                            const char *destination, int32_t registration, const char *payload,
                            int32_t flags, int32_t destination_server)
{
    return mail_forward_record(network, owner->state.cdkey, owner->state.integers[49],
                                destination, registration, payload, flags, destination_server);
}

static void mail_count(cg_character_runtime *owner)
{
    uint32_t count = (uint32_t)owner->state.integers[70] + 1u;

    owner->state.integers[70] = count <= INT32_MAX ? (int32_t)count : -1 - (int32_t)(UINT32_MAX - count);
}

static int mail_deliver(cg_login_network *network, int slot, int sender, const char *payload, int32_t flags)
{
    char packet[4160];
    size_t length;

    return cg_world_protocol_mail(sender, payload, flags, packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length);
}

static int send_addressbook_mail(cg_login_network *network, int slot, cg_character_runtime *owner,
                                    int32_t recipient, const char *payload, int32_t flags)
{
    cg_character_pool *pool = network->connections[slot].character_pool;
    const cg_character_addressbook_entry *entry;
    const cg_character_runtime *target;
    int sender;
    int connection;
    int success = 1;

    if (recipient < 0 || recipient >= 60) return 1;
    entry = owner->addressbook + recipient;
    if (!entry->present) return 1;
    if (memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL ||
        memchr(entry->name, '\0', sizeof(entry->name)) == NULL) return 0;
    target = cg_character_pool_find_identity(pool, entry->cdkey, entry->registration);
    if (target == NULL) {
        success = mail_forward(network, owner, entry->cdkey, entry->registration, payload, flags, entry->online_server);
        mail_count(owner);
        if (!mail_notice(network, slot, owner, 1285, entry->name)) success = 0;
        return success;
    } else {
        sender = mail_sender_index(target, owner);
        if (sender == -1) return mail_notice(network, slot, owner, 1296, target->state.name);
        connection = mail_connection(network, pool, target);
        if (connection >= 0) {
            success = mail_deliver(network, connection, sender, payload, flags);
            if (network->mail != NULL && network->mail->audit != NULL) {
                network->mail->audit(network->mail->context, owner, "Mail", payload);
            }
        }
    }
    if (!mail_notice(network, slot, owner, 1285, entry->name)) success = 0;
    mail_count(owner);
    return success;
}

static int send_group_mail(cg_login_network *network, int slot, cg_character_runtime *owner,
                            int32_t mode, const char *payload, int32_t flags)
{
    cg_character_pool *pool = network->connections[slot].character_pool;
    int servers[13] = {0};
    int delivered = 0;
    int success = 1;
    size_t i;

    for (i = 0; i < 60; ++i) {
        const cg_character_addressbook_entry *entry = owner->addressbook + i;
        const cg_character_runtime *target;
        int sender;
        int connection;

        if (!entry->present) continue;
        if (memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL) { success = 0; continue; }
        if (entry->online_server == 0) {
            if (mode == 0 && !mail_forward(network, owner, entry->cdkey, entry->registration, payload, flags, 0)) success = 0;
            continue;
        }
        if (entry->online_server != network->upstream_number) {
            if (entry->online_server > 0 && entry->online_server < 13) servers[entry->online_server] = 1;
            else success = 0;
            continue;
        }
        target = cg_character_pool_find_identity(pool, entry->cdkey, entry->registration);
        if (target == NULL) continue;
        sender = mail_sender_index(target, owner);
        if (sender == -1) break;
        connection = mail_connection(network, pool, target);
        if (connection < 0) continue;
        ++delivered;
        if (!mail_deliver(network, connection, sender, payload, flags)) success = 0;
    }
    for (i = 1; i < 13; ++i) {
        if (!servers[i]) continue;
        if (!mail_forward(network, owner, "GrpMsg", 0, payload, flags, (int32_t)i)) success = 0;
        ++delivered;
    }
    if (delivered != 0) {
        if (!mail_notice(network, slot, owner, 1287, NULL)) success = 0;
        if (network->mail != NULL && network->mail->audit != NULL) {
            network->mail->audit(network->mail->context, owner, "GroupMail", payload);
        }
        mail_count(owner);
    }
    return success;
}

static void mail_received(cg_login_network *network, const cg_character_runtime *recipient,
                            const char *sender, int32_t registration, const char *payload)
{
    if (network->mail != NULL && network->mail->received != NULL) {
        network->mail->received(network->mail->context, recipient, sender, registration, payload);
    }
}

static int mail_recipient(cg_login_network *network, const char *cdkey, int32_t registration)
{
    size_t i;

    for (i = 0; i < network->count && i <= INT_MAX; ++i) {
        const cg_character_runtime *owner = item_target_character(network, (int)i);

        if (owner != NULL && owner->state.integers[49] == registration &&
            memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) != NULL &&
            strcmp(owner->state.cdkey, cdkey) == 0) return (int)i;
    }
    return -1;
}

static void mail_system(cg_login_network *network, int slot, const char *payload)
{
    const cg_character_runtime *owner = item_target_character(network, slot);
    char *text;
    char *packet;
    char *line;
    size_t size = strlen(payload);
    size_t length;

    if (owner == NULL || owner->work_4148 != 0 || size > (SIZE_MAX - 32) / 2) return;
    text = malloc(size + 1);
    packet = malloc(size * 2 + 32);
    if (text == NULL || packet == NULL) goto done;
    memcpy(text, payload, size + 1);
    line = text;
    for (;;) {
        char *next = strstr(line, "\\n");

        if (next != NULL) *next = '\0';
        if (*line != '\0' && cg_world_protocol_zd(line, packet, size * 2 + 32, &length)) {
            cg_login_network_emit(network, slot, packet, length);
        }
        if (next == NULL) break;
        line = next + 2;
    }

done:
    free(packet);
    free(text);
}

static int receive_guild_group_mail(cg_login_network *network, const char *sender, int32_t registration,
                                    int32_t title, const char *payload, int32_t flags)
{
    char *decoded;
    const char *separator;
    const char *end;
    char account[32];
    char id_text[256];
    cg_guild *guild;
    cg_guild_member *member;
    size_t length = strlen(sender);
    size_t i;
    int result = 0;

    if (length == SIZE_MAX) return 0;
    decoded = malloc(length + 1);
    if (decoded == NULL) return 0;
    memcpy(decoded, sender, length + 1);
    profile_mail_unescape(decoded);
    separator = strchr(decoded, '#');
    if (separator == NULL || separator == decoded || (size_t)(separator - decoded) >= sizeof(account)) goto done;
    memcpy(account, decoded, (size_t)(separator - decoded));
    account[separator - decoded] = '\0';
    ++separator;
    end = strchr(separator, '#');
    length = end == NULL ? strlen(separator) : (size_t)(end - separator);
    if (length == 0) goto done;
    if (length >= sizeof(id_text)) length = sizeof(id_text) - 1;
    memcpy(id_text, separator, length);
    id_text[length] = '\0';
    guild = cg_guild_find(network->guilds, atoi(id_text));
    member = cg_guild_member_identity(guild, account, registration);
    if (member == NULL) goto done;
    for (i = 0; i < 110; ++i) {
        const cg_guild_member *recipient = guild->members + i;
        const cg_character_runtime *owner;
        char packet[4160];
        size_t packet_length;
        int slot;

        if (!recipient->present || (title != -1 && recipient->title_id != title) ||
            memchr(recipient->cdkey, '\0', sizeof(recipient->cdkey)) == NULL) continue;
        slot = mail_recipient(network, recipient->cdkey, recipient->registration);
        if (slot < 0) continue;
        owner = item_target_character(network, slot);
        if (owner->work_4148 != 0) continue;
        if (cg_world_protocol_pet_mail(member->sequence, payload, (uint32_t)flags, 1,
                                        packet, sizeof(packet), &packet_length)) {
            cg_login_network_emit(network, slot, packet, packet_length);
        }
        mail_received(network, owner, decoded, registration, payload);
    }
    result = 1;

done:
    free(decoded);
    return result;
}

static int mail_registered_sender(cg_login_network *network, const char *cdkey, int32_t registration,
                                    cg_character_addressbook_entry *out)
{
    const cg_character_addressbook_entry *latest = NULL;
    size_t i;

    for (i = 0; i < network->count && i <= INT_MAX; ++i) {
        const cg_character_runtime *owner;
        size_t j;

        if (network->connections[i].addressbook_registered == 0) continue;
        owner = item_target_character(network, (int)i);
        if (owner == NULL) continue;
        for (j = 0; j < 60; ++j) {
            const cg_character_addressbook_entry *entry = owner->addressbook + j;

            if (!entry->present || entry->registration != registration ||
                memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL ||
                strcmp(entry->cdkey, cdkey) != 0) continue;
            if (latest == NULL || entry->registration_order > latest->registration_order) latest = entry;
        }
    }
    if (latest == NULL) return 0;
    *out = *latest;
    return 1;
}

static int receive_guild_mail(cg_login_network *network, const char *sender, int32_t sender_registration,
                                const char *destination, int32_t destination_registration,
                                const char *payload, int32_t flags)
{
    const cg_character_runtime *owner;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    const cg_localized_messages *messages = NULL;
    cg_character_addressbook_entry record = {0};
    cg_guild *guild;
    cg_guild_member *member;
    int slot = mail_recipient(network, destination, destination_registration);
    int32_t guild_id;
    int found;
    int message_id;
    const char *second;
    char text[256];

    if (slot < 0) return 0;
    if (sender_registration == -1 && strcmp(sender, "system") == 0) {
        mail_system(network, slot, payload);
        return 1;
    }
    owner = item_target_character(network, slot);
    if (!mail_character_guild(owner, &guild_id)) return 0;
    if (guild_id != -1) {
        char packet[4160];
        size_t length;

        guild = cg_guild_find(network->guilds, guild_id);
        if (guild == NULL) return 0;
        member = cg_guild_member_identity(guild, sender, sender_registration);
        if (member != NULL) {
            if (cg_world_protocol_pet_mail(member->sequence, payload, (uint32_t)flags, 1,
                                            packet, sizeof(packet), &length)) {
                cg_login_network_emit(network, slot, packet, length);
            }
            mail_received(network, owner, sender, sender_registration, payload);
            return 1;
        }
    }
    found = mail_registered_sender(network, sender, sender_registration, &record);
    message_id = guild_id == -1 || (found && record.guild_id == -1) ? 1446 : 1447;
    second = guild_id != -1 && found ? record.name : owner->state.name;
    if (memchr(second, '\0', 32) == NULL) return 0;
    if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
        actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
    if (snprintf(text, sizeof(text), cg_localized_message_get(messages, message_id), owner->state.name, second) < 0) return 0;
    if (!found) mail_forward_record(network, "system", -1, sender, sender_registration, text, 4, 0);
    else if (record.online_server == network->upstream_number) {
        slot = mail_recipient(network, record.cdkey, record.registration);
        if (slot >= 0) mail_system(network, slot, text);
    } else mail_forward_record(network, "system", 0, record.cdkey, record.registration, text, 4, record.online_server);
    return 1;
}

static int receive_mail_message(cg_login_network *network, const char *sender, int32_t sender_registration,
                                const char *destination, int32_t destination_registration,
                                const char *payload, int32_t flags)
{
    const cg_character_runtime *owner;
    int slot;
    size_t i;

    if (sender[0] == '\0') {
        slot = mail_recipient(network, destination, destination_registration);
        if (slot >= 0) mail_system(network, slot, payload);
        return 1;
    }
    if (((uint32_t)flags & 0x100u) != 0) {
        return strcmp(destination, "GrpMsg") == 0 ?
                receive_guild_group_mail(network, sender, sender_registration, destination_registration, payload, flags) :
                receive_guild_mail(network, sender, sender_registration, destination, destination_registration, payload, flags);
    }
    if (strcmp(destination, "GrpMsg") == 0) {
        for (i = 0; i < network->count && i <= INT_MAX; ++i) {
            size_t j;

            if (network->connections[i].addressbook_registered == 0) continue;
            owner = item_target_character(network, (int)i);
            if (owner == NULL) continue;
            for (j = 0; j < 60; ++j) {
                const cg_character_addressbook_entry *entry = owner->addressbook + j;

                if (!entry->present || entry->registration != sender_registration ||
                    memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL ||
                    strcmp(entry->cdkey, sender) != 0) continue;
                mail_deliver(network, (int)i, (int)j, payload, flags);
                mail_received(network, owner, sender, sender_registration, payload);
            }
        }
        return 1;
    }
    slot = mail_recipient(network, destination, destination_registration);
    if (slot < 0) return 0;
    if (strcmp(sender, "system") == 0) mail_system(network, slot, payload);
    else {
        int index = -1;

        owner = item_target_character(network, slot);
        for (i = 0; i < 60; ++i) {
            const cg_character_addressbook_entry *entry = owner->addressbook + i;

            if (entry->present && entry->registration == sender_registration &&
                memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) != NULL &&
                strcmp(entry->cdkey, sender) == 0) { index = (int)i; break; }
        }
        if (index == -1) {
            const cg_localized_messages *messages = NULL;
            const cg_login_inventory_action_context *actions = network->inventory_actions;
            char text[256];

            if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
                actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
            if (snprintf(text, sizeof(text), cg_localized_message_get(messages, 1296),
                            owner->state.name, owner->state.name) >= 0) {
                mail_forward_record(network, "system", -1, sender, sender_registration, text, 4, 0);
            }
        } else {
            mail_deliver(network, slot, index, payload, flags);
            mail_received(network, owner, sender, sender_registration, payload);
        }
    }
    return 1;
}

static int mail_character_guild(const cg_character_runtime *owner, int32_t *id)
{
    const cg_character_snapshot *source = owner->source == NULL ? NULL : owner->source->character;

    if (source == NULL || source->count != 431 || source->values == NULL) return 0;
    *id = owner->state.guild_id;
    return 1;
}

static int guild_mail_sender(const cg_character_runtime *owner, int32_t guild_id, char output[256])
{
    char text[256];
    size_t input = 0;
    size_t used = 0;
    int written = snprintf(text, sizeof(text), "%s#%d", owner->state.cdkey, (int)guild_id);

    if (written < 0 || (size_t)written >= sizeof(text)) return 0;
    while (text[input] != '\0') {
        unsigned char value = (unsigned char)text[input++];
        char escape = value == '\n' ? 'n' : value == ',' ? 'c' :
                        value == '|' ? 'z' : value == '\\' ? 'y' : '\0';

        if (value >= 0x80) {
            if (text[input] == '\0' || used > 253) return 0;
            output[used++] = (char)value;
            output[used++] = text[input++];
        } else if (escape != '\0') {
            if (used > 253) return 0;
            output[used++] = '\\';
            output[used++] = escape;
        } else {
            if (used > 254) return 0;
            output[used++] = (char)value;
        }
    }
    output[used] = '\0';
    return 1;
}

static int send_guild_mail(cg_login_network *network, int slot, cg_character_runtime *owner,
                            cg_guild *guild, int32_t recipient, const char *payload, int32_t flags)
{
    cg_character_pool *pool = network->connections[slot].character_pool;
    cg_guild_member *member = cg_guild_member_sequence(guild, recipient);
    const cg_character_runtime *target;
    int connection;
    int success = 1;

    if (member == NULL) return 1;
    if (memchr(member->cdkey, '\0', sizeof(member->cdkey)) == NULL ||
        memchr(member->name, '\0', sizeof(member->name)) == NULL) return 0;
    target = cg_character_pool_find_identity(pool, member->cdkey, member->registration);
    if (target == NULL) {
        success = mail_forward(network, owner, member->cdkey, member->registration,
                                payload, flags | 0x100, member->online_server);
    } else {
        int32_t id;

        if (!mail_character_guild(target, &id)) return 0;
        if (id != guild->id) return mail_notice(network, slot, owner, 1445, target->state.name);
        connection = mail_connection(network, pool, target);
        if (connection >= 0) {
            cg_guild_member *sender = cg_guild_member_identity(guild, owner->state.cdkey, owner->state.integers[49]);
            char packet[4160];
            size_t length;

            if (sender == NULL) return mail_notice(network, slot, owner, 1445, target->state.name);
            success = cg_world_protocol_pet_mail(sender->sequence, payload, (uint32_t)flags, 1,
                                                    packet, sizeof(packet), &length) &&
                        cg_login_network_emit(network, connection, packet, length);
            if (network->mail != NULL && network->mail->audit != NULL) {
                network->mail->audit(network->mail->context, owner, "Mail", payload);
            }
        }
    }
    if (!mail_notice(network, slot, owner, 1448, member->name)) success = 0;
    mail_count(owner);
    return success;
}

static int send_guild_group_mail(cg_login_network *network, int slot, cg_character_runtime *owner,
                                    cg_guild *guild, unsigned char title, const char *payload, int32_t flags)
{
    char sender[256];
    int servers[13] = {0};
    int matched = 0;
    int success = 1;
    size_t i;

    if (!guild_mail_sender(owner, guild->id, sender)) return 0;
    for (i = 0; i < 110; ++i) {
        const cg_guild_member *member = guild->members + i;

        if (!member->present || member->title_id == -1 || member->title_id != title) continue;
        ++matched;
        if (member->online_server > 0 && member->online_server < 13) servers[member->online_server] = 1;
        else if (member->online_server < 0 || member->online_server >= 13) success = 0;
    }
    if (matched == 0) return success;
    for (i = 1; i < 13; ++i) {
        if (!servers[i]) continue;
        if ((int32_t)i == network->upstream_number) {
            if (!receive_guild_group_mail(network, sender, owner->state.integers[49], title, payload, flags | 0x100)) success = 0;
        } else if (!mail_forward_record(network, sender, owner->state.integers[49],
                                        "GrpMsg", title, payload, flags | 0x100, (int32_t)i)) success = 0;
    }
    for (i = 0; i < 110; ++i) {
        const cg_guild_member *member = guild->members + i;

        if (!member->present || member->title_id == -1 || member->title_id != title || member->online_server != 0) continue;
        if (memchr(member->cdkey, '\0', sizeof(member->cdkey)) == NULL ||
            !mail_forward(network, owner, member->cdkey, member->registration, payload, flags | 0x100, 0)) success = 0;
    }
    if (network->mail != NULL && network->mail->audit != NULL) {
        network->mail->audit(network->mail->context, owner, "GruopMail", payload);
    }
    if (!mail_notice(network, slot, owner, 1449, NULL)) success = 0;
    mail_count(owner);
    return success;
}

static int receive_mail(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    char **parts = NULL;
    char *text = NULL;
    char payload[2048];
    size_t size;
    size_t count;
    size_t length;
    time_t timestamp;
    struct tm *converted;
    int date[5];
    uint32_t recipient;
    int32_t flags;
    int result = 0;

    int guild_request = strncmp(packet, "uId", 3) == 0;
    size_t header = guild_request ? 3 : 2;

    if ((!guild_request && strncmp(packet, "CV", 2) != 0) ||
        (packet[header] != '\0' && packet[header] != ' ' && packet[header] != '\x17' &&
         packet[header] != '\r' && packet[header] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    text = malloc(size + 1);
    if (parts == NULL || text == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count) ||
        !cg_protocol_string_decode(count > 2 ? parts[2] : "", text, size + 1)) goto done;
    recipient = (uint32_t)cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    flags = cg_protocol_integer_decode(count > 3 ? parts[3] : NULL);
    timestamp = (time_t)network->current_time;
    converted = localtime(&timestamp);
    if (converted == NULL) goto done;
    date[0] = converted->tm_year + 1900;
    date[1] = converted->tm_mon + 1;
    date[2] = converted->tm_mday;
    date[3] = converted->tm_hour;
    date[4] = converted->tm_min;
    if (!cg_world_protocol_mail_payload(date, text, payload, sizeof(payload), &length)) goto done;
    if (guild_request) {
        cg_guild *guild;
        int32_t id;

        if (!mail_character_guild(owner, &id)) goto done;
        if (id == -1) { result = 1; goto done; }
        guild = cg_guild_find(network->guilds, id);
        if (guild == NULL) goto done;
        result = (recipient & 0x400u) != 0 ?
                    send_guild_group_mail(network, slot, owner, guild, (unsigned char)(recipient & 0x3ffu), payload, flags) :
                    send_guild_mail(network, slot, owner, guild, cg_protocol_integer_decode(count > 1 ? parts[1] : NULL), payload, flags);
    } else {
        result = (recipient & 0x400u) != 0 ?
                    send_group_mail(network, slot, owner, (int32_t)(recipient & 0x3ffu), payload, flags) :
                    recipient < 60 ? send_addressbook_mail(network, slot, owner, (int32_t)recipient, payload, flags) : 1;
    }

done:
    free(text);
    free(parts);
    return result;
}

static int receive_recipe_list(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    const cg_character_recipe_prepare_context *configuration;
    const cg_character_item_effects_context *effects;
    const cg_character_skill *skill;
    char **parts = NULL;
    char *payload = NULL;
    char *output = NULL;
    size_t size;
    size_t count;
    size_t used = 0;
    size_t length;
    size_t i;
    int requested;
    int skill_slot;
    int alternate;
    int level;
    int found = 0;
    int result = 0;

    if (strncmp(packet, "fS", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (network->skill_execution == NULL || network->skill_execution->recipe == NULL ||
        network->skill_execution->recipe->prepare == NULL || network->inventory_actions == NULL ||
        network->inventory_actions->state == NULL || network->inventory_actions->state->inventory == NULL ||
        network->inventory_actions->state->inventory->effects == NULL) return 0;
    configuration = network->skill_execution->recipe->prepare;
    effects = network->inventory_actions->state->inventory->effects;
    if (configuration->recipes == NULL || configuration->templates == NULL ||
        configuration->skills == NULL || configuration->jobs == NULL || configuration->techs == NULL ||
        (configuration->recipes->count != 0 && configuration->recipes->entries == NULL)) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    requested = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    alternate = requested >= 100;
    skill_slot = alternate ? requested % 100 : requested;
    result = 1;
    if (owner->skills == NULL || skill_slot < 0 || (size_t)skill_slot >= owner->skill_count) goto done;
    skill = owner->skills + skill_slot;
    if (skill->id == -1 || skill->level == -1) goto done;
    level = cg_character_recipe_level(skill->level,
                cg_skill_job_limit(configuration->skills, configuration->jobs, skill->id, owner->state.integers[50]),
                alternate, configuration->maximum_level);
    payload = malloc(131072);
    output = malloc(393248);
    if (payload == NULL || output == NULL) { result = 0; goto done; }
    payload[0] = '\0';
    for (i = 0; i < configuration->recipes->count; ++i) {
        const cg_item_recipe *recipe = configuration->recipes->entries + i;
        const cg_item_template *product;
        cg_world_recipe view = {0};
        char record[6144];
        size_t j;

        if (recipe->fields[2] != skill->id) continue;
        found = 1;
        if (!cg_character_recipe_allowed(&owner->state, recipe->fields[0], skill->id, level,
                                            alternate, configuration->techs)) continue;
        product = cg_item_template_find(configuration->templates, recipe->fields[1]);
        view.id = recipe->fields[0];
        view.rank = product == NULL ? -1 : product->fields[11];
        view.product = recipe->fields[1];
        view.name = product == NULL ? NULL : product->strings[0];
        view.description = product == NULL ? NULL : cg_message_file_get(effects->descriptions, product->fields[58]);
        {
            uint32_t rank_bits = (uint32_t)view.rank * 20u;
            uint32_t level_bits = (uint32_t)level - 1u;
            int32_t rank_value = rank_bits <= INT32_MAX ? (int32_t)rank_bits : -1 - (int32_t)(UINT32_MAX - rank_bits);
            int32_t level_value = level_bits <= INT32_MAX ? (int32_t)level_bits : -1 - (int32_t)(UINT32_MAX - level_bits);
            volatile double reduction = (double)level_value * 0.05;
            volatile double rate = 1.0 - reduction;
            double cost = rate * (double)rank_value;

            view.cost = cost >= -2147483648.0 && cost < 2147483648.0 ? (int32_t)cost : INT32_MIN;
        }
        view.available = view.rank <= level;
        for (j = 0; j < 5; ++j) {
            const cg_item_template *material;

            view.materials[j] = recipe->fields[j + 4];
            view.quantities[j] = recipe->fields[j + 9];
            material = cg_item_template_find(configuration->templates, view.materials[j]);
            view.material_names[j] = material == NULL ? NULL : material->strings[0];
        }
        if (!cg_world_protocol_recipe_record(&view, record, sizeof(record), &length)) { result = 0; goto done; }
        if (length > 131070 - used) break;
        memcpy(payload + used, record, length + 1);
        used += length;
    }
    if (found && used != 0) {
        result = cg_world_protocol_recipe_list(skill_slot, payload, output, 393248, &length) &&
                    cg_login_network_emit(network, slot, output, length);
    }

done:
    free(output);
    free(payload);
    free(parts);
    return result;
}

static int guild_names_notify(cg_login_network *network, cg_guild *guild, int changed)
{
    int success = 1;
    int room;
    size_t i;

    if ((changed & 4) != 0) {
        for (i = 0; i < 110; ++i) {
            const cg_guild_member *member = guild->members + i;
            int slot;

            if (!member->present || memchr(member->cdkey, '\0', sizeof(member->cdkey)) == NULL) continue;
            slot = mail_recipient(network, member->cdkey, member->registration);
            if (slot >= 0 && network->world != NULL &&
                !broadcast_entry_object(network, item_target_character(network, slot))) success = 0;
            if (!guild_addressbook_notify(network, guild, member)) success = 0;
        }
    }
    for (room = 0; room < 2; ++room) {
        char packet[320];
        size_t length;

        if ((changed & (room ? 8 : 4)) == 0) continue;
        if (!cg_world_protocol_guild_name(room ? guild->room_name : guild->name, room,
                                            packet, sizeof(packet), &length)) return 0;
        for (i = 0; i < 110; ++i) {
            const cg_guild_member *member = guild->members + i;
            int slot;

            if (!member->present || memchr(member->cdkey, '\0', sizeof(member->cdkey)) == NULL) continue;
            slot = mail_recipient(network, member->cdkey, member->registration);
            if (slot >= 0 && !cg_login_network_emit(network, slot, packet, length)) success = 0;
        }
    }
    return success;
}

static int update_guild_names(cg_login_network *network, cg_character_runtime *owner, int field, const char *text)
{
    cg_guild *guild;
    int32_t id;
    int changed;
    int success = 1;

    if (!mail_character_guild(owner, &id)) return 0;
    guild = cg_guild_find(network->guilds, id);
    if (guild == NULL || guild->state == 2) return 0;
    changed = cg_guild_set_names(guild, field == 2 ? text : guild->name,
                                field == 3 ? text : guild->room_name, (uint32_t)network->current_time);
    if (changed < 0) return 0;
    success = guild_names_notify(network, guild, changed);
    if (network->upstream_emit != NULL) {
        char packet[4096];
        size_t length;

        if (!cg_login_protocol_guild_info(guild, network->upstream_number, packet, sizeof(packet), &length) ||
            !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
    }
    return success;
}

static int guild_title_notify(cg_login_network *network, cg_guild *guild, int title)
{
    cg_world_guild_title titles[32];
    char packet[1024];
    size_t length;
    size_t i;
    int success = 1;

    for (i = 0; i < 32; ++i) {
        titles[i].name = guild->titles[i];
        titles[i].permissions = guild->permissions[i];
    }
    if (!cg_world_protocol_guild_titles(titles, title, packet, sizeof(packet), &length)) return 0;
    for (i = 0; i < 110; ++i) {
        const cg_guild_member *member = guild->members + i;
        int slot;

        if (!member->present || memchr(member->cdkey, '\0', sizeof(member->cdkey)) == NULL) continue;
        slot = mail_recipient(network, member->cdkey, member->registration);
        if (slot >= 0 && !cg_login_network_emit(network, slot, packet, length)) success = 0;
        if (member->title_id == title) {
            if (slot >= 0) {
                cg_character_runtime *owner = item_target_character(network, slot);
                char state[128];
                size_t state_length;
                int32_t own_title = owner->state.guild_title_id;

                if ((uint32_t)own_title < 32u) {
                    uint32_t bits = (uint32_t)guild->permissions[own_title];

                    if (own_title == 0) bits |= 0x80u;
                    if (!cg_world_protocol_guild_member_state(own_title, guild->updated_time,
                            bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits),
                            1, state, sizeof(state), &state_length) ||
                        !cg_login_network_emit(network, slot, state, state_length)) success = 0;
                } else success = 0;
                if (network->world != NULL && !broadcast_entry_object(network, owner)) success = 0;
            }
            if (!guild_addressbook_notify(network, guild, member)) success = 0;
            if (!guild_presence_notify(network, guild, member, 0)) success = 0;
        }
    }
    return success;
}

int cg_login_network_send_guild(cg_login_network *network, int slot, int32_t serial)
{
    cg_character_runtime *owner;
    cg_guild *guild;
    cg_world_guild_status status = {0};
    cg_world_addressbook_entry entries[110] = {0};
    int32_t title_ids[110];
    cg_world_guild_title titles[32];
    char *packet;
    size_t length;
    size_t i;
    int success = 1;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    guild = cg_guild_find(network->guilds, owner->state.guild_id);
    packet = malloc(28704);
    if (packet == NULL) return 0;
    if (guild == NULL || guild->state == 2) {
        if (!cg_world_protocol_guild_absent(packet, 28704, &length) ||
            !cg_login_network_emit(network, slot, packet, length)) success = 0;
    } else {
        const cg_guild_member *member = cg_guild_member_identity(guild, owner->state.cdkey, owner->state.integers[49]);

        if (member == NULL || (uint32_t)owner->state.guild_title_id >= 32u) {
            free(packet);
            return 0;
        }
        status.guild_id = owner->state.guild_id;
        status.name = guild->name;
        status.room_name = guild->room_name;
        status.title_id = owner->state.guild_title_id;
        status.updated_time = guild->updated_time;
        status.sort = owner->state.guild_sort;
        status.server_number = guild->server_number;
        status.permissions = guild->permissions[owner->state.guild_title_id];
        status.sequence = member->sequence;
        for (i = 0; i < 3; ++i) status.monster_names[i] = cg_guild_guardian_name(guild, (int)i);
        if (!cg_world_protocol_guild_status(&status, packet, 28704, &length) ||
            !cg_login_network_emit(network, slot, packet, length)) success = 0;
        for (i = 0; i < 110; ++i) {
            const cg_guild_member *entry = guild->members + i;

            title_ids[i] = entry->title_id;
            if (!entry->present) continue;
            entries[i].present = 1;
            entries[i].sequence = entry->sequence;
            entries[i].level = entry->level;
            entries[i].online_server = entry->online_server;
            entries[i].image = entry->image;
            entries[i].name = entry->name;
            entries[i].own_title = entry->own_title;
        }
        if (!cg_world_protocol_guild_roster(entries, title_ids, packet, 28704, &length) ||
            !cg_login_network_emit(network, slot, packet, length)) success = 0;
    }
    if (guild != NULL) {
        for (i = 0; i < 32; ++i) {
            titles[i].name = guild->titles[i];
            titles[i].permissions = guild->permissions[i];
        }
        if (!cg_world_protocol_guild_titles(titles, -1, packet, 28704, &length) ||
            !cg_login_network_emit(network, slot, packet, length)) success = 0;
    }
    free(packet);
    return success;
}

static int receive_guild_roster(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    cg_guild *guild;
    cg_world_addressbook_entry entries[110] = {0};
    int32_t titles[110];
    int32_t id;
    int32_t updated_time;
    char **parts = NULL;
    char *output = NULL;
    char state[128];
    size_t length;
    size_t size;
    size_t count;
    size_t i;
    int result = 0;

    if (strncmp(packet, "CZ", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (!mail_character_guild(owner, &id)) return 0;
    if (id == -1) return 1;
    guild = cg_guild_find(network->guilds, id);
    if (guild == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    updated_time = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    result = 1;
    if (updated_time >= guild->updated_time) goto done;
    if (guild->state == 2) {
        result = cg_world_protocol_guild_absent(state, sizeof(state), &length) &&
                    cg_login_network_emit(network, slot, state, length);
        goto done;
    }
    if (!cg_world_protocol_guild_member_state(0, guild->updated_time, 0, 0, state, sizeof(state), &length) ||
        !cg_login_network_emit(network, slot, state, length)) { result = 0; goto done; }
    for (i = 0; i < 110; ++i) {
        const cg_guild_member *member = guild->members + i;

        titles[i] = member->title_id;
        if (!member->present) continue;
        entries[i].present = 1;
        entries[i].sequence = member->sequence;
        entries[i].level = member->level;
        entries[i].online_server = member->online_server;
        entries[i].image = member->image;
        entries[i].name = member->name;
        entries[i].own_title = member->own_title;
    }
    output = malloc(28704);
    result = output != NULL && cg_world_protocol_guild_roster(entries, titles, output, 28704, &length) &&
                cg_login_network_emit(network, slot, output, length);

done:
    free(output);
    free(parts);
    return result;
}

static int dissolve_guild_member(cg_login_network *network, cg_guild *guild, int slot, cg_character_runtime *owner)
{
    cg_guild_member *member = cg_guild_member_identity(guild, owner->state.cdkey, owner->state.integers[49]);
    char packet[2400];
    size_t length;
    int success;
    uint32_t current_time = (uint32_t)network->current_time;

    if (member == NULL) return 1;
    member->guild_id = -1;
    success = guild_member_deleted_notify(network, guild, member);
    if (network->upstream_emit != NULL) {
        if (!cg_login_protocol_guild_event(guild, 10, member->sequence, network->upstream_number,
                                            packet, sizeof(packet), &length) ||
            !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
        if (network->connections[slot].session.phase == 1 &&
            (!cg_login_protocol_guild_member_addressbook(member, packet, sizeof(packet), &length) ||
             !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length))) success = 0;
    }
    guild->updated_time = current_time <= INT32_MAX ? (int32_t)current_time : -1 - (int32_t)(UINT32_MAX - current_time);
    if (member->title_id != -1) {
        uint32_t count = (uint32_t)guild->member_count - 1u;

        guild->member_count = count <= INT32_MAX ? (int32_t)count : -1 - (int32_t)(UINT32_MAX - count);
    }
    memset(member, 0, sizeof(*member));
    member->character_number = -1;
    cg_character_login_clear_guild(&owner->state);
    return success;
}

static int begin_guild_dissolution(cg_login_network *network, cg_guild *guild, int slot, cg_character_runtime *owner)
{
    cg_login_job job = {0};
    char packet[2400];
    size_t length;
    size_t i;
    uint32_t current_time = (uint32_t)network->current_time;
    int success;

    if (network->queue == NULL) return 0;
    guild->state = 2;
    guild->updated_time = current_time <= INT32_MAX ? (int32_t)current_time : -1 - (int32_t)(UINT32_MAX - current_time);
    success = guild_dissolution_notify(network, guild);
    if (network->upstream_emit != NULL &&
        (!cg_login_protocol_guild_event(guild, 1, 0, network->upstream_number, packet, sizeof(packet), &length) ||
         !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length))) success = 0;
    for (i = 0; i < network->count && i <= INT_MAX; ++i) {
        cg_login_connection *connection = network->connections + i;
        cg_character_runtime *member = cg_character_pool_get(connection->character_pool, connection->character_number);

        if (member != NULL && member->state.guild_id == guild->id &&
            !dissolve_guild_member(network, guild, (int)i, member)) success = 0;
    }
    job.kind = CG_LOGIN_JOB_GUILD_DISSOLVE;
    job.slot = slot;
    job.serial = network->connections[slot].session.serial;
    job.guild_id = guild->id;
    memcpy(job.cdkey, owner->state.cdkey, sizeof(job.cdkey));
    if (!cg_login_queue_submit(network->queue, &job)) success = 0;
    return success;
}

static int guild_low_members_notify(cg_login_network *network, const cg_guild *guild)
{
    const char *message = network->guild_low_members_message == NULL ? "" : network->guild_low_members_message;
    size_t i;
    int success = 1;

    for (i = 0; i < 110; ++i) {
        const cg_guild_member *member = guild->members + i;

        if (!member->present || memchr(member->cdkey, '\0', sizeof(member->cdkey)) == NULL) continue;
        if (member->online_server == network->upstream_number) {
            int slot = mail_recipient(network, member->cdkey, member->registration);

            if (slot >= 0) mail_system(network, slot, message);
        } else if (!mail_forward_record(network, "system", 0, member->cdkey, member->registration,
                                        message, 4, member->online_server)) success = 0;
    }
    return success;
}

static int leave_guild_member(cg_login_network *network, cg_guild *guild, int slot, cg_character_runtime *owner)
{
    int success;

    if (cg_guild_member_identity(guild, owner->state.cdkey, owner->state.integers[49]) == NULL) return 1;
    success = dissolve_guild_member(network, guild, slot, owner);
    if (guild->member_count < 5 && guild->state != 2) {
        if (!guild_low_members_notify(network, guild)) success = 0;
        if (!begin_guild_dissolution(network, guild, slot, owner)) success = 0;
    }
    return success;
}

static int guild_member_connection(cg_login_network *network, const cg_guild_member *member)
{
    size_t i;

    for (i = 0; i < network->count && i <= INT_MAX; ++i) {
        cg_login_connection *connection = network->connections + i;
        cg_character_runtime *owner = cg_character_pool_get(connection->character_pool, connection->character_number);

        if (owner != NULL && owner->state.integers[49] == member->registration &&
            memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) != NULL &&
            strcmp(owner->state.cdkey, member->cdkey) == 0) return (int)i;
    }
    return -1;
}

static int apply_guild_getout(cg_login_network *network, cg_guild *guild, char *record)
{
    char *field = strchr(record, '|');
    cg_guild_member *member;
    cg_login_connection *connection;
    cg_character_runtime *owner;
    char packet[2400];
    size_t length;
    uint32_t count;
    int slot;
    int success;

    if (field == NULL) return 1;
    member = cg_guild_member_sequence(guild, atoi(field + 1));
    if (member == NULL || member->title_id == -1) return 1;
    success = guild_member_deleted_notify(network, guild, member);
    if (member->online_server != network->upstream_number) {
        member->guild_id = -1;
        member->title_id = -1;
        count = (uint32_t)guild->member_count - 1u;
        guild->member_count = count <= INT32_MAX ? (int32_t)count : -1 - (int32_t)(UINT32_MAX - count);
        return success;
    }
    slot = guild_member_connection(network, member);
    if (slot < 0) return success;
    connection = network->connections + slot;
    owner = cg_character_pool_get(connection->character_pool, connection->character_number);
    member->guild_id = -1;
    if (network->upstream_emit != NULL) {
        if (!cg_login_protocol_guild_event(guild, 10, owner->state.guild_sequence, network->upstream_number,
                                            packet, sizeof(packet), &length) ||
            !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
        if (connection->session.phase == 1 &&
            (!cg_login_protocol_guild_member_addressbook(member, packet, sizeof(packet), &length) ||
             !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length))) success = 0;
    }
    count = (uint32_t)guild->member_count - 1u;
    guild->member_count = count <= INT32_MAX ? (int32_t)count : -1 - (int32_t)(UINT32_MAX - count);
    cg_character_login_clear_guild(&owner->state);
    memset(member, 0, sizeof(*member));
    member->character_number = -1;
    if (guild->member_count < 5 && guild->state != 2 &&
        !begin_guild_dissolution(network, guild, slot, owner)) success = 0;
    return success;
}

static int request_guild_member_removal(cg_login_network *network, cg_guild *guild,
                                        cg_guild_member *member, int slot, cg_character_runtime *owner)
{
    char packet[2400];
    size_t length;
    uint32_t count;
    int success;

    if (member->title_id == -1) return 1;
    member->title_id = -1;
    success = guild_member_deleted_notify(network, guild, member);
    if (network->upstream_emit != NULL) {
        if (!cg_login_protocol_guild_event(guild, 9, member->sequence, network->upstream_number,
                                            packet, sizeof(packet), &length) ||
            !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
        if (!cg_login_protocol_guild_member_addressbook(member, packet, sizeof(packet), &length) ||
            !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
    }
    count = (uint32_t)guild->member_count - 1u;
    guild->member_count = count <= INT32_MAX ? (int32_t)count : -1 - (int32_t)(UINT32_MAX - count);
    if (guild->member_count < 5 && guild->state != 2) {
        if (!guild_low_members_notify(network, guild)) success = 0;
        if (!begin_guild_dissolution(network, guild, slot, owner)) success = 0;
    }
    return success;
}

static int receive_guild_remove(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    cg_guild *guild;
    cg_guild_member *member;
    char **parts = NULL;
    size_t size;
    size_t count;
    int32_t sequence;
    int target;
    int result = 0;
    const char *message = NULL;

    if (strncmp(packet, "dbQC", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (owner->state.guild_id == -1) return 1;
    guild = cg_guild_find(network->guilds, owner->state.guild_id);
    if (guild == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    sequence = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    result = 1;
    member = cg_guild_member_sequence(guild, sequence);
    if (member == NULL) goto done;
    target = guild_member_connection(network, member);
    if (member->title_id == 0) message = network->guild_leader_remove_message;
    else if (target == slot) {
        result = leave_guild_member(network, guild, slot, owner);
        goto done;
    } else if ((uint32_t)owner->state.guild_title_id < 32u &&
               ((uint32_t)guild->permissions[owner->state.guild_title_id] & 2u) != 0) {
        if (!mail_notice(network, slot, owner, 1467, member->name)) result = 0;
        if (target >= 0) {
            cg_login_connection *connection = network->connections + target;
            cg_character_runtime *recipient = cg_character_pool_get(connection->character_pool, connection->character_number);

            if (!leave_guild_member(network, guild, target, recipient)) result = 0;
        } else if (!request_guild_member_removal(network, guild, member, slot, owner)) result = 0;
        goto done;
    } else message = network->guild_permission_message;
    if (owner->work_4148 == 0) {
        char output[2048];
        size_t length;

        result = cg_world_protocol_zd(message == NULL ? "" : message, output, sizeof(output), &length) &&
                    cg_login_network_emit(network, slot, output, length);
    }

done:
    free(parts);
    return result;
}

static int receive_guild_leave(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    cg_guild *guild;
    char **parts = NULL;
    size_t size;
    size_t count;
    int32_t id;
    int result = 0;

    if (strncmp(packet, "XIsR", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (owner->state.guild_id == -1) return 1;
    guild = cg_guild_find(network->guilds, owner->state.guild_id);
    if (guild == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    id = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    result = 1;
    if (id != guild->id) goto done;
    if (owner->state.guild_title_id == 0) {
        char output[2048];
        size_t length;
        const char *message = network->guild_leader_leave_message;

        if (owner->work_4148 == 0) {
            result = cg_world_protocol_zd(message == NULL ? "" : message, output, sizeof(output), &length) &&
                        cg_login_network_emit(network, slot, output, length);
        }
    } else result = leave_guild_member(network, guild, slot, owner);

done:
    free(parts);
    return result;
}

static int receive_guild_dissolution(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    cg_guild *guild;
    char **parts = NULL;
    size_t size;
    size_t count;
    int32_t id;
    int result = 0;

    if (strncmp(packet, "nkda", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (owner->state.guild_id == -1 || owner->state.guild_title_id != 0) return 1;
    guild = cg_guild_find(network->guilds, owner->state.guild_id);
    if (guild == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    id = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    result = id == guild->id ? begin_guild_dissolution(network, guild, slot, owner) : 1;

done:
    free(parts);
    return result;
}

static int guild_notice(cg_login_network *network, int slot, const cg_character_runtime *owner, const char *message)
{
    char packet[2048];
    size_t length;

    if (slot < 0 || owner->work_4148 != 0) return 1;
    return cg_world_protocol_zd(message == NULL ? "" : message, packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length);
}

static int send_guild_invitation(cg_login_network *network, int slot, cg_character_runtime *owner,
                                    cg_character_runtime *target, int selected)
{
    cg_guild *guild = cg_guild_find(network->guilds, owner->state.guild_id);
    const cg_localized_messages *messages = NULL;
    const cg_login_inventory_action_context *actions = network->inventory_actions;
    char text[256];
    char packet[2200];
    size_t length;
    int target_slot;
    int success = 1;
    int written;

    if (guild == NULL) return 0;
    if (actions != NULL && actions->state != NULL && actions->state->inventory != NULL &&
        actions->state->inventory->effects != NULL) messages = actions->state->inventory->effects->messages;
    target->work_5388 = owner->number;
    target_slot = mail_connection(network, network->connections[slot].character_pool, target);
    written = snprintf(text, sizeof(text), cg_localized_message_get(messages, 1435), owner->state.name, guild->name);
    if (written < 0) return 0;
    if (target_slot >= 0 &&
        (!cg_world_protocol_guild_invite_window(0, text, packet, sizeof(packet), &length) ||
         !cg_login_network_emit(network, target_slot, packet, length))) success = 0;
    if (!selected) {
        if (!mail_notice(network, slot, owner, 1436, target->state.name)) success = 0;
    } else {
        written = snprintf(text, sizeof(text), network->guild_invite_sent_message == NULL ? "" :
                            network->guild_invite_sent_message, target->state.name);
        if (written < 0 || !guild_notice(network, slot, owner, text)) success = 0;
    }
    return success;
}

static int select_guild_invitation(cg_login_network *network, int slot, cg_character_runtime *owner,
                                    int buttons, const char *reply)
{
    cg_guild *guild;
    cg_character_runtime *target;
    const char *message = NULL;
    int index;
    int success = 1;

    if (buttons == 2 || owner->state.guild_id == -1) goto failed;
    if (owner->work_82c != 0) { message = network->guild_inviter_party_message; goto rejected; }
    guild = cg_guild_find(network->guilds, owner->state.guild_id);
    if (guild == NULL) return 0;
    if (guild->member_count >= 100) { message = network->guild_full_message; goto rejected; }
    index = atoi(reply);
    if (index < 1 || index > 10) goto failed;
    target = cg_character_pool_get(network->connections[slot].character_pool, owner->party_targets[index - 1]);
    if (target == NULL || bank_window_distance(owner, target) > 1 || target->work_698 != 0) goto failed;
    if (target->work_82c != 0) { message = network->guild_target_party_message; goto rejected; }
    if ((target->state.data_flags & 0x400u) == 0) goto failed;
    if (target->state.guild_id != -1) { message = network->guild_invite_existing_message; goto rejected; }
    return send_guild_invitation(network, slot, owner, target, 1);

rejected:
    if (!guild_notice(network, slot, owner, message)) success = 0;
failed:
    if (!guild_notice(network, slot, owner, network->guild_invite_cancelled_message)) success = 0;
    return success;
}

static int guild_invitation_candidates(cg_login_network *network, int slot, cg_character_runtime *owner)
{
    static const int offsets[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
    cg_character_pool *pool = network->connections[slot].character_pool;
    const cg_map_object *objects[32];
    const cg_map_object *object;
    cg_guild *guild;
    uint32_t direction = (uint32_t)owner->state.integers[7] & 7u;
    uint32_t x_bits = (uint32_t)owner->state.integers[5] + (uint32_t)offsets[direction][0];
    uint32_t y_bits = (uint32_t)owner->state.integers[6] + (uint32_t)offsets[direction][1];
    int32_t x = x_bits <= INT32_MAX ? (int32_t)x_bits : -1 - (int32_t)(UINT32_MAX - x_bits);
    int32_t y = y_bits <= INT32_MAX ? (int32_t)y_bits : -1 - (int32_t)(UINT32_MAX - y_bits);
    size_t object_count = 0;
    size_t count = 0;
    size_t i;
    int found = 0;
    int reason = 0;

    if (pool == NULL || pool->objects == NULL) return 0;
    object = cg_map_objects_first(pool->objects, (unsigned)owner->state.integers[3], owner->state.integers[4], x, y);
    while (object != NULL && object_count < 32) {
        const cg_character_runtime *candidate = object->fields[0] == 1 ?
                                                cg_character_pool_get(pool, object->fields[1]) : NULL;

        objects[object_count++] = object;
        if (candidate != NULL && candidate->state.integers[0] == 1) found = 1;
        object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(pool->objects, (int)object->next);
    }
    if (!found || owner->work_698 != 0 || owner->state.guild_id == -1) return 1;
    if (owner->work_82c != 0) return guild_notice(network, slot, owner, network->guild_inviter_party_message);
    guild = cg_guild_find(network->guilds, owner->state.guild_id);
    if (guild == NULL) return 0;
    if (guild->member_count >= 100) return guild_notice(network, slot, owner, network->guild_full_message);
    if ((uint32_t)owner->state.guild_title_id >= 32u ||
        ((uint32_t)guild->permissions[owner->state.guild_title_id] & 1u) == 0) {
        return guild_notice(network, slot, owner, network->guild_permission_message);
    }
    for (i = 0; i < 10; ++i) owner->party_targets[i] = -1;
    for (i = 0; i < object_count; ++i) {
        cg_character_runtime *candidate = objects[i]->fields[0] == 1 ?
                                            cg_character_pool_get(pool, objects[i]->fields[1]) : NULL;

        if (candidate == NULL || candidate->state.integers[0] != 1 || candidate->work_698 != 0 ||
            (candidate->other_flags & 0x40u) != 0) continue;
        if (candidate->work_82c != 0) { reason = 1; continue; }
        if (candidate->trial <= 6) continue;
        if (candidate->state.guild_id != -1) { reason = 2; continue; }
        if ((candidate->state.data_flags & 0x400u) != 0) {
            owner->party_targets[count++] = candidate->number;
            if (count == 10) break;
        }
    }
    if (count == 1) {
        return send_guild_invitation(network, slot, owner, cg_character_pool_get(pool, owner->party_targets[0]), 0);
    }
    if (count > 1) {
        char text[1025];
        char packet[4200];
        size_t used;
        size_t length;
        int written = snprintf(text, sizeof(text), "%s", network->guild_invite_list_message == NULL ? "" :
                                network->guild_invite_list_message);

        if (written < 0 || (size_t)written >= sizeof(text)) return 0;
        used = (size_t)written;
        for (i = 0; i < count; ++i) {
            const cg_character_runtime *candidate = cg_character_pool_get(pool, owner->party_targets[i]);
            char name[256];
            size_t size;

            written = snprintf(name, sizeof(name), "%s\n", candidate->state.name);
            if (written < 0) return 0;
            size = strlen(name);
            if (size > 1024 - used) break;
            memcpy(text + used, name, size + 1);
            used += size;
        }
        return cg_world_protocol_guild_invite_window(1, text, packet, sizeof(packet), &length) &&
                    cg_login_network_emit(network, slot, packet, length);
    }
    return guild_notice(network, slot, owner, reason == 1 ? network->guild_target_party_message :
                        reason == 2 ? network->guild_invite_existing_message : network->guild_invite_none_message);
}

static int receive_guild_invite(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_character_runtime *owner;
    char **parts = NULL;
    size_t size;
    size_t count;
    int result = 0;

    if (strncmp(packet, "npzi", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    if (!party_verify_position(network, slot, owner, cg_protocol_integer_decode(count > 1 ? parts[1] : NULL),
                                cg_protocol_integer_decode(count > 2 ? parts[2] : NULL), current_time)) goto done;
    result = guild_invitation_candidates(network, slot, owner);

done:
    free(parts);
    return result;
}

static int accept_guild_invitation(cg_login_network *network, int slot, cg_character_runtime *owner, int buttons)
{
    cg_character_pool *pool = network->connections[slot].character_pool;
    cg_character_runtime *inviter = cg_character_pool_get(pool, owner->work_5388);
    const char *message = network->guild_invite_cancelled_message;
    cg_guild *guild;
    int inviter_slot;
    int success = 1;

    if (inviter == NULL) return guild_notice(network, slot, owner, network->guild_invite_invalid_message);
    inviter_slot = mail_connection(network, pool, inviter);
    if (buttons == 1 && inviter->work_698 == 0) {
        if (inviter->work_82c != 0) message = network->guild_inviter_party_message;
        else if (owner->work_82c != 0) message = network->guild_target_party_message;
        else if (bank_window_distance(owner, inviter) < 2 && inviter->state.guild_id != -1 &&
                 (guild = cg_guild_find(network->guilds, inviter->state.guild_id)) != NULL) {
            if (guild->member_count >= 100) message = network->guild_full_message;
            else {
                cg_guild_member *member = NULL;

                if (owner->state.guild_id == -1) {
                    member = cg_guild_member_create(guild, &owner->state, owner->number, network->upstream_number);
                }
                if (member != NULL) {
                    char packet[8192];
                    size_t length;
                    uint32_t count = (uint32_t)guild->member_count + 1u;
                    static const char complete[] = "GC  \n";

                    guild->member_count = count <= INT32_MAX ? (int32_t)count : -1 - (int32_t)(UINT32_MAX - count);
                    if (!guild_presence_notify(network, guild, member, 2)) success = 0;
                    if (network->upstream_emit != NULL) {
                        if (!cg_login_protocol_guild_member_event(guild, member, 1, 0xffff, member->sequence,
                                network->upstream_number, packet, sizeof(packet), &length) ||
                            !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
                        if (!cg_login_protocol_guild_member_addressbook(member, packet, sizeof(packet), &length) ||
                            !network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length)) success = 0;
                    }
                    if (!cg_login_network_emit(network, slot, complete, sizeof(complete) - 1)) success = 0;
                    if (!mail_notice(network, slot, owner, 1433, guild->name)) success = 0;
                    if (inviter_slot >= 0 && !mail_notice(network, inviter_slot, inviter, 1432, owner->state.name)) success = 0;
                    return success;
                }
                {
                    int id = owner->state.guild_id != -1 ? 2214 : 2215;

                    if (!mail_notice(network, slot, owner, id, owner->state.name)) success = 0;
                    if (inviter_slot >= 0 && !mail_notice(network, inviter_slot, inviter, id, owner->state.name)) success = 0;
                }
            }
        }
    }
    if (!guild_notice(network, slot, owner, network->guild_invite_invalid_message)) success = 0;
    if (!guild_notice(network, inviter_slot, inviter, message)) success = 0;
    return success;
}

static int receive_guild_window(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    cg_character_runtime *owner;
    char **parts = NULL;
    char *copy = NULL;
    char *reply = NULL;
    size_t size;
    size_t count;
    size_t i;
    int32_t fields[5];
    int result = 0;

    if (strncmp(packet, "xD", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    copy = malloc(size + 1);
    reply = malloc(size + 1);
    if (parts == NULL || copy == NULL || reply == NULL) goto done;
    memcpy(copy, packet, size + 1);
    if (!cg_protocol_fields_split(copy, parts, size + 2, &count)) goto done;
    for (i = 0; i < 5; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    if (fields[2] != 388 && fields[2] != 389) { result = -1; goto done; }
    owner = item_target_character(network, slot);
    if (owner == NULL) { result = 1; goto done; }
    if (!party_verify_position(network, slot, owner, fields[0], fields[1], current_time)) goto done;
    result = 1;
    if (owner->work_698 != 0 || (owner->other_flags & 0x40u) != 0) goto done;
    if (fields[3] >= 0) {
        if (network->world == NULL || network->world->objects == NULL) { result = 0; goto done; }
        if (cg_map_objects_get(network->world->objects, fields[3]) != NULL) goto done;
    }
    if (!cg_protocol_string_decode(count > 6 ? parts[6] : "", reply, size + 1)) goto done;
    profile_mail_unescape(reply);
    result = fields[2] == 388 ? select_guild_invitation(network, slot, owner, fields[4], reply) :
                                accept_guild_invitation(network, slot, owner, fields[4]);

done:
    free(reply);
    free(copy);
    free(parts);
    return result;
}

static int receive_guild_member_title(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    cg_guild *guild;
    cg_guild_member *member;
    char **parts = NULL;
    char output[8192];
    size_t size;
    size_t count;
    size_t length;
    int32_t sequence;
    uint32_t title;
    int target;
    int result = 0;

    if (strncmp(packet, "uHb", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (owner->state.guild_id == -1 || owner->state.guild_title_id != 0) return 1;
    guild = cg_guild_find(network->guilds, owner->state.guild_id);
    if (guild == NULL) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    sequence = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    title = (uint32_t)cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    result = 1;
    if (title == 0 || title >= 32u || guild->permissions[title] == 0) goto done;
    member = cg_guild_member_sequence(guild, sequence);
    if (member == NULL || member->title_id == -1) goto done;
    if (member->work_74 == 0) {
        const char *message = network->guild_leader_title_message;

        if (owner->work_4148 != 0) goto done;
        result = cg_world_protocol_zd(message == NULL ? "" : message, output, sizeof(output), &length) &&
                    cg_login_network_emit(network, slot, output, length);
        goto done;
    }
    if (member->title_id == (int32_t)title) goto done;
    member->title_id = (int32_t)title;
    member->work_74 = (int32_t)title;
    target = mail_recipient(network, member->cdkey, member->registration);
    if (target >= 0) item_target_character(network, target)->state.guild_title_id = (int32_t)title;
    result = guild_presence_notify(network, guild, member, 1);
    if (network->upstream_emit != NULL &&
        (!cg_login_protocol_guild_member_parameters(guild, member, 8, network->upstream_number,
                                                        output, sizeof(output), &length) ||
         !network->upstream_emit(network->upstream_context, network->upstream_slot, output, length))) result = 0;

done:
    free(parts);
    return result;
}

static int receive_guild_title(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    cg_guild *guild;
    char **parts = NULL;
    char *text = NULL;
    size_t size;
    size_t count;
    int32_t id;
    uint32_t title;
    uint32_t permissions;
    int result = 0;

    if (strncmp(packet, "GY", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (!mail_character_guild(owner, &id)) return 0;
    if (id == -1 || owner->state.guild_title_id != 0) return 1;
    guild = cg_guild_find(network->guilds, id);
    if (guild == NULL || guild->state == 2) return 0;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    text = malloc(size + 1);
    if (parts == NULL || text == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count) ||
        !cg_protocol_string_decode(count > 3 ? parts[3] : "", text, size + 1)) goto done;
    title = (uint32_t)cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    permissions = (uint32_t)cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    if (title >= 32u) { result = 1; goto done; }
    if (!cg_guild_set_title(guild, title, permissions, text)) goto done;
    result = guild_title_notify(network, guild, (int)title);
    if (network->upstream_emit != NULL) {
        char output[4096];
        size_t length;

        if (!cg_login_protocol_guild_title(guild, (int)title, network->upstream_number, output, sizeof(output), &length) ||
            !network->upstream_emit(network->upstream_context, network->upstream_slot, output, length)) result = 0;
    }

done:
    free(text);
    free(parts);
    return result;
}

static int receive_guild_metadata(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    const cg_character_snapshot *source;
    char **parts = NULL;
    char *text = NULL;
    size_t size;
    size_t count;
    int field;
    int title;
    int result = 0;

    if (strncmp(packet, "Ufm", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    source = owner->source == NULL ? NULL : owner->source->character;
    if (source == NULL || source->count != 431 || source->values == NULL) return 0;
    if (owner->state.guild_id == -1) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    text = malloc(size + 1);
    if (parts == NULL || text == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count) ||
        !cg_protocol_string_decode(count > 2 ? parts[2] : "", text, size + 1)) goto done;
    field = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    title = owner->state.guild_title_id;
    result = 1;
    if (title == 0) {
        profile_mail_unescape(text);
        if (field == 2 || field == 3) {
            result = network->guild_metadata_updated != NULL ?
                        network->guild_metadata_updated(network->guild_parameters_context, owner, field, text) > 0 :
                        update_guild_names(network, owner, field, text);
        }
    } else if (field == 6) owner->state.guild_sort = atoi(text);

done:
    free(text);
    free(parts);
    return result;
}

static int receive_profile_mail(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    char *record;
    char *fields[3] = {"", "", ""};
    char name[30];
    size_t size;
    size_t count;
    size_t i;
    size_t name_length;
    int recipient;
    int32_t flags;
    int result = 0;

    if (strncmp(packet, "GH", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    record = malloc(size + 1);
    if (parts == NULL || record == NULL) goto done;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count) ||
        !cg_protocol_string_decode(count > 1 ? parts[1] : "", record, size + 1)) goto done;
    flags = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    profile_mail_unescape(record);
    fields[0] = record;
    for (i = 1; i < 3; ++i) {
        char *separator = strchr(fields[i - 1], '|');

        if (separator == NULL) break;
        *separator = '\0';
        fields[i] = separator + 1;
    }
    {
        char *separator = strchr(fields[2], '|');

        if (separator != NULL) *separator = '\0';
    }
    recipient = atoi(fields[0]);
    name_length = strlen(fields[1]);
    if (name_length >= sizeof(name)) {
        name_length = 0;
        while (name_length < sizeof(name) - 1) {
            size_t width = (unsigned char)fields[1][name_length] >= 0x80 ? 2 : 1;

            if (width > sizeof(name) - 1 - name_length) break;
            name_length += width;
        }
    }
    memcpy(name, fields[1], name_length);
    name[name_length] = '\0';
    result = cg_login_network_send_profile_mail(network, slot, network->connections[slot].session.serial,
                                                recipient, name, fields[2], flags) >= 0;

done:
    free(record);
    free(parts);
    return result;
}

int cg_login_network_remove_profile_contact(cg_login_network *network, int slot, int32_t serial,
                                                int recipient, const char *name)
{
    cg_character_runtime *owner;
    cg_character_runtime *target;
    cg_character_pool *pool;
    int reciprocal;
    size_t i;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial || name == NULL) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    pool = network->connections[slot].character_pool;
    target = cg_character_pool_profile_player(pool, recipient, name);
    if (target == NULL) return 1;
    if (!cg_character_pool_remove_profile_contact(pool, owner->number, target->number, &reciprocal)) return 0;
    if (!reciprocal || target->work_4148 != 0) return 1;
    for (i = 0; i < network->count; ++i) {
        cg_login_connection *connection = network->connections + i;
        char packet[600];
        size_t length;

        if (connection->socket_fd < 0 || connection->character_pool != pool ||
            connection->character_number != target->number || connection->loaded_character != target->source) continue;
        return cg_world_protocol_profile_mail_removed(owner->work_4250, owner->state.name,
                                                        packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, (int)i, packet, length);
    }
    return 1;
}

static void profile_contact_closed(void *context, cg_character_runtime *recipient,
                                    const cg_character_runtime *departing)
{
    cg_login_network *network = context;
    char packet[600];
    size_t length;
    size_t slot;

    if (recipient->work_4148 != 0) return;
    if (memchr(departing->state.name, '\0', sizeof(departing->state.name)) == NULL ||
        !cg_world_protocol_profile_mail_removed(departing->work_4250, departing->state.name,
                                                    packet, sizeof(packet), &length)) return;
    for (slot = 0; slot < network->count; ++slot) {
        const cg_login_connection *connection = network->connections + slot;

        if (connection->socket_fd >= 0 && connection->loaded_character == recipient->source &&
            cg_character_pool_get(connection->character_pool, connection->character_number) == recipient) {
            cg_login_network_emit(network, (int)slot, packet, length);
            return;
        }
    }
}

static int receive_profile_contact_remove(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    char *name;
    size_t size;
    size_t count;
    int recipient;
    int result = 0;

    if (strncmp(packet, "wD", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    name = malloc(size + 1);
    if (parts == NULL || name == NULL) goto done;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count) ||
        !cg_protocol_string_decode(count > 2 ? parts[2] : "", name, size + 1)) goto done;
    recipient = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    result = cg_login_network_remove_profile_contact(network, slot, network->connections[slot].session.serial,
                                                        recipient, name);

done:
    free(name);
    free(parts);
    return result;
}

int cg_login_network_set_profile_visibility(cg_login_network *network, int slot, int32_t serial, int32_t value)
{
    cg_character_runtime *owner;
    cg_character_pool *pool;
    int result;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return -1;
    if (owner->trial < 8 || value == owner->work_4254) return 0;
    pool = network->connections[slot].character_pool;
    if (!cg_character_pool_bind_profile_tables(pool, network->profile_categories, network->about_categories)) return -1;
    result = cg_character_pool_set_profile_visibility(pool, owner->number, value);
    if (result == 1 && !broadcast_entry_object(network, owner)) return -1;
    return result;
}

static int receive_profile_visibility(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    size_t size;
    size_t count;
    int32_t value;

    if (strncmp(packet, "lz", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    value = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    return cg_login_network_set_profile_visibility(network, slot,
                                                    network->connections[slot].session.serial, value) >= 0;
}

int cg_login_network_update_profile(cg_login_network *network, int slot, int32_t serial,
                                        const int32_t fields[3], const char *const texts[4])
{
    cg_character_runtime *owner;
    cg_character_pool *pool;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return -1;
    if (owner->work_4154 > 0) return 0;
    pool = network->connections[slot].character_pool;
    if (owner->work_4254 != 0 && owner->trial >= 8 &&
        !cg_character_pool_bind_profile_tables(pool, network->profile_categories, network->about_categories)) return -1;
    return cg_character_pool_update_profile(pool, owner->number, fields, texts);
}

static int receive_profile_update(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    char *texts[4] = {NULL, NULL, NULL, NULL};
    const char *views[4];
    int32_t fields[3];
    size_t size;
    size_t count;
    size_t i;
    int result = 0;

    if (strncmp(packet, "Ot", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) goto done;
    for (i = 0; i < 3; ++i) fields[i] = cg_protocol_integer_decode(count > i * 2 + 1 ? parts[i * 2 + 1] : NULL);
    for (i = 0; i < 4; ++i) {
        size_t position = i < 3 ? i * 2 + 2 : 7;

        texts[i] = malloc(size + 1);
        if (texts[i] == NULL ||
            !cg_protocol_string_decode(count > position ? parts[position] : "", texts[i], size + 1)) goto done;
        views[i] = texts[i];
    }
    result = cg_login_network_update_profile(network, slot, network->connections[slot].session.serial,
                                                fields, views) >= 0;

done:
    for (i = 0; i < 4; ++i) free(texts[i]);
    free(parts);
    return result;
}

int cg_login_network_send_profile_categories(cg_login_network *network, int slot, int32_t serial, uint32_t flags)
{
    int about;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial || item_target_character(network, slot) == NULL) return 0;
    for (about = 0; about < 2; ++about) {
        const cg_profile_table *table = about ? network->about_categories : network->profile_categories;
        char packet[4160];
        size_t length;

        if ((flags & (1u << about)) == 0) continue;
        if (!cg_world_protocol_profile_categories(table, about, packet, sizeof(packet), &length) ||
            !cg_login_network_emit(network, slot, packet, length)) return 0;
    }
    return 1;
}

static int receive_profile_categories(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    size_t size;
    size_t count;
    uint32_t flags;

    if (strncmp(packet, "HoW", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    flags = (uint32_t)cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    free(parts);
    return cg_login_network_send_profile_categories(network, slot, network->connections[slot].session.serial, flags);
}

int cg_login_network_send_profile_detail(cg_login_network *network, int slot, int32_t serial, int mode, int value)
{
    cg_character_runtime *owner;
    const cg_character_runtime *target = NULL;
    cg_character_pool *pool;
    cg_character_addressbook_entry member = {0};
    const cg_character_addressbook_entry *contact = NULL;
    const cg_job_table *jobs;
    const cg_job_record *job;
    const char *guild_name = "";
    cg_world_profile_detail detail;
    char packet[4096];
    size_t length;
    size_t i;
    int index;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return 0;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    pool = network->connections[slot].character_pool;
    if (mode == 0) {
        if ((unsigned)value >= 60u || !owner->addressbook[value].present) return 1;
        contact = owner->addressbook + value;
    } else if (mode == 1) {
        int found;

        if (network->profile_guild_member != NULL) {
            found = network->profile_guild_member(network->profile_context, owner, value, &member);
        } else {
            const cg_character_snapshot *source = owner->source == NULL ? NULL : owner->source->character;
            cg_guild *guild;
            int32_t id;

            if (source == NULL || source->count != 431 || source->values == NULL) return 0;
            id = owner->state.guild_id;
            guild = cg_guild_find(network->guilds, id);
            found = cg_guild_member_addressbook(cg_guild_member_sequence(guild, value), &member);
        }
        if (found < 0) return 0;
        if (!found || !member.present) return 1;
        contact = &member;
    } else if (mode == 2) {
        target = cg_character_pool_profile_by_index(pool, value);
    } else if (mode == 3) {
        const cg_map_object *object;

        if (network->world == NULL || network->world->objects == NULL) return 0;
        object = cg_map_objects_get(network->world->objects, value);
        if (object == NULL || object->fields[0] != 1) return 1;
        target = cg_character_pool_get(pool, object->fields[1]);
        if (target == NULL || target->state.integers[0] != 1 || target->work_4154 > 0) return 1;
    } else return 1;
    if (contact != NULL) {
        if (memchr(contact->cdkey, '\0', sizeof(contact->cdkey)) == NULL) return 0;
        target = cg_character_pool_find_identity(pool, contact->cdkey, contact->registration);
        if (target != NULL && (target->state.integers[49] != contact->registration || target->work_784 != 1)) target = NULL;
    }
    if (target == NULL) return 1;
    if ((mode != 2 && target->trial < 8) || target->work_4254 == 0) {
        return profile_mail_message(network, slot, 1321, target->state.name);
    }
    if (network->inventory_actions == NULL || network->inventory_actions->state == NULL ||
        network->inventory_actions->state->skills == NULL) return 0;
    jobs = network->inventory_actions->state->skills->jobs;
    if (jobs == NULL || (jobs->count != 0 && jobs->entries == NULL)) return 0;
    index = cg_job_find_index(jobs, target->state.integers[50]);
    if (index < 0) return 0;
    job = jobs->entries + index;
    if (memchr(job->names[0], '\0', sizeof(job->names[0])) == NULL ||
        memchr(target->state.name, '\0', sizeof(target->state.name)) == NULL ||
        memchr(target->state.own_title, '\0', sizeof(target->state.own_title)) == NULL ||
        memchr(target->profile_description, '\0', sizeof(target->profile_description)) == NULL) return 0;
    if (network->profile_guild_name != NULL) {
        const char *name = network->profile_guild_name(network->profile_context, target);

        if (name != NULL) guild_name = name;
    } else if (target->state.guild_id != -1) {
        const cg_guild *guild = cg_guild_find(network->guilds, target->state.guild_id);

        if (guild != NULL && guild->state != 2) guild_name = guild->name;
    }
    detail.name = target->state.name;
    detail.job = (const char *)job->names[0];
    detail.own_title = target->state.own_title;
    detail.guild_name = guild_name;
    detail.level = target->state.integers[8];
    detail.image = target->state.integers[53];
    for (i = 0; i < 3; ++i) {
        if (memchr(target->profile_text[i], '\0', sizeof(target->profile_text[i])) == NULL) return 0;
        detail.categories[i] = target->profile_fields[i];
        detail.texts[i] = target->profile_text[i];
    }
    detail.description = target->profile_description;
    return cg_world_protocol_profile_detail(&detail, packet, sizeof(packet), &length) &&
            cg_login_network_emit(network, slot, packet, length);
}

static int receive_profile_detail(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    size_t size;
    size_t count;
    int mode;
    int target;

    if (strncmp(packet, "TLKH", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\x17' &&
         packet[4] != '\r' && packet[4] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    mode = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    target = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    free(parts);
    return cg_login_network_send_profile_detail(network, slot, network->connections[slot].session.serial, mode, target);
}

int cg_login_network_stamp_item(cg_login_network *network, int slot, int32_t serial, int target_slot, int tool_slot)
{
    cg_character_runtime *owner;
    cg_character_pool *pool;
    const cg_character_inventory_entry *tool;
    cg_character_inventory_entry *entry;
    cg_character_item *item;
    const cg_login_inventory_context *inventory;
    const cg_localized_messages *messages;
    const char *name;
    char text[256];
    char packet[600];
    size_t length;
    int stamped;
    int result;
    int success;

    if (network == NULL || network->connections == NULL || slot < 0 || (size_t)slot >= network->count ||
        network->connections[slot].session.serial != serial) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 0;
    pool = network->connections[slot].character_pool;
    tool = cg_character_pool_inventory_item(pool, owner->number, 0, tool_slot);
    if (tool == NULL || tool->item.fields[1] != 26569) return 0;
    entry = cg_character_pool_inventory_item(pool, owner->number, 0, target_slot);
    if (entry == NULL) return 0;
    item = &entry->item;
    if (network->inventory_actions == NULL || network->inventory_actions->state == NULL ||
        network->inventory_actions->state->inventory == NULL) return -1;
    inventory = network->inventory_actions->state->inventory;
    messages = inventory->effects == NULL ? NULL : inventory->effects->messages;
    name = cg_character_item_display_name(item);
    if (name == NULL || memchr(name, '\0', 32) == NULL) return -1;
    result = cg_character_item_stamp(item, &owner->state, &stamped);
    if (result <= 0) return result;
    if (stamped) {
        result = snprintf(text, sizeof(text), cg_localized_message_get(messages, 1063), name, owner->state.name);
    } else result = snprintf(text, sizeof(text), "%s", cg_localized_message_get(messages, 1064));
    success = result >= 0 && cg_world_protocol_zd(text, packet, sizeof(packet), &length) &&
                cg_login_network_emit(network, slot, packet, length);
    if (!cg_login_network_send_inventory(network, slot, serial, &target_slot, 1, inventory)) success = 0;
    return success ? 1 : -1;
}

static int receive_item_stamp(cg_login_network *network, int slot, char *packet)
{
    char **parts;
    size_t size;
    size_t count;
    int target;
    int tool;

    if (strncmp(packet, "BG", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    if (item_target_character(network, slot) == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, size + 2, &count)) {
        free(parts);
        return 0;
    }
    target = cg_protocol_integer_decode(count > 1 ? parts[1] : NULL);
    tool = cg_protocol_integer_decode(count > 2 ? parts[2] : NULL);
    free(parts);
    return cg_login_network_stamp_item(network, slot, network->connections[slot].session.serial, target, tool) >= 0;
}

typedef struct {
    cg_login_network *network;
    const cg_character_login_gate_context *base;
    int slot;
    int success;
} login_gate_notifications;

static void login_gate_battle_exit(void *context, cg_character_runtime *owner)
{
    login_gate_notifications *binding = context;

    binding->base->battle_exit(binding->base->context, owner);
}

static void login_gate_fever(void *context, cg_character_runtime *owner)
{
    login_gate_notifications *binding = context;
    char packet[128];
    size_t length;

    if (binding->base->fever_updated != NULL) {
        binding->base->fever_updated(binding->base->context, owner);
    } else if (owner->work_4148 == 0 && owner->work_698 == 0 &&
        (!cg_world_protocol_fever(owner->state.integers[257], owner->fever_deadline != 0,
                                    packet, sizeof(packet), &length) ||
         !cg_login_network_emit(binding->network, binding->slot, packet, length))) binding->success = 0;
}

static void login_gate_daily(void *context, cg_character_runtime *owner, int days)
{
    login_gate_notifications *binding = context;

    if (binding->base->daily_updated != NULL) {
        binding->base->daily_updated(binding->base->context, owner, days);
    }
}

static void login_gate_dismount(void *context, cg_character_runtime *owner)
{
    login_gate_notifications *binding = context;
    cg_login_network *network = binding->network;

    if (binding->base->dismount != NULL) binding->base->dismount(binding->base->context, owner);
    else if (riding_dismount_ready(network)) {
        if (cg_login_network_dismount(network, owner) < 0) binding->success = 0;
    } else if (cg_character_pool_dismount(network->connections[binding->slot].character_pool,
                            owner->number, network->pet_actions->dismount) < 0) binding->success = 0;
}

static void login_gate_leave_party(void *context, cg_character_runtime *owner)
{
    login_gate_notifications *binding = context;

    if (binding->base->leave_party != NULL) binding->base->leave_party(binding->base->context, owner);
    else if (party_network_leave_character(binding->network,
            binding->network->connections[binding->slot].character_pool, owner, 1) < 0) binding->success = 0;
}

static void login_gate_recalculate(void *context, cg_character_runtime *owner)
{
    login_gate_notifications *binding = context;

    if (binding->base->recalculate != NULL) binding->base->recalculate(binding->base->context, owner);
    else if (!cg_character_pool_recalculate_login(binding->network->connections[binding->slot].character_pool,
            owner->number, binding->network->inventory_actions->selection->calculation)) binding->success = 0;
}

static void login_gate_appearance(void *context, cg_character_runtime *owner)
{
    login_gate_notifications *binding = context;

    if (binding->base->appearance_updated != NULL) {
        binding->base->appearance_updated(binding->base->context, owner);
    } else if (!broadcast_entry_object(binding->network, owner)) binding->success = 0;
}

static void login_gate_pet_updated(void *context, cg_character_runtime *owner, int slot, uint32_t mask)
{
    login_gate_notifications *binding = context;
    const cg_character_pet_slot *pet;
    cg_world_pet_status status = {0};
    char packet[128];
    size_t length;

    if (binding->base->pet_updated != NULL) {
        binding->base->pet_updated(binding->base->context, owner, slot, mask);
        return;
    }
    if (owner->work_4148 != 0) return;
    pet = cg_character_pool_pet(binding->network->connections[binding->slot].character_pool, owner->number, 0, slot);
    status.numbers[21] = pet == NULL ? 0 : pet->pet.fields[70];
    if (!cg_world_protocol_pet_status(slot, &status, (int32_t)mask, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->slot, packet, length)) binding->success = 0;
}

static void login_gate_flags(void *context, cg_character_runtime *owner, uint32_t flags)
{
    login_gate_notifications *binding = context;
    char packet[128];
    size_t length;

    if (binding->base->flags_updated != NULL) {
        binding->base->flags_updated(binding->base->context, owner, flags);
    } else if (!cg_world_protocol_entry_flags((int32_t)flags, packet, sizeof(packet), &length) ||
        !cg_login_network_emit(binding->network, binding->slot, packet, length)) binding->success = 0;
}

static int publish_gold_rank(cg_login_network *network, int slot, cg_character_runtime *owner)
{
    const cg_character_login_gate_context *configuration = network->login_gate;
    const cg_job_table *jobs = NULL;
    const char *job = "";
    char packet[4096];
    size_t length;

    if (configuration != NULL && configuration->gold_rank_updated != NULL) {
        configuration->gold_rank_updated(configuration->context, owner);
        return 1;
    }
    if (network->upstream_emit == NULL) return 1;
    if (network->inventory_actions != NULL && network->inventory_actions->state != NULL &&
        network->inventory_actions->state->skills != NULL) jobs = network->inventory_actions->state->skills->jobs;
    if (jobs != NULL) {
        int index;

        if (jobs->count != 0 && jobs->entries == NULL) return 0;
        index = cg_job_find_index(jobs, owner->state.integers[50]);
        if (index >= 0) {
            const cg_job_record *definition = jobs->entries + index;

            if (memchr(definition->names[0], '\0', sizeof(definition->names[0])) == NULL) return 0;
            job = (const char *)definition->names[0];
        }
    }
    return memchr(owner->state.name, '\0', sizeof(owner->state.name)) != NULL &&
            memchr(owner->state.cdkey, '\0', sizeof(owner->state.cdkey)) != NULL &&
            cg_login_protocol_gold_update(owner->state.cdkey, owner->state.integers[49], owner->state.integers[54],
                owner->state.integers[8], job, owner->state.name, network->connections[slot].session.serial,
                owner->map_object, packet, sizeof(packet), &length) &&
            network->upstream_emit(network->upstream_context, network->upstream_slot, packet, length);
}

static void login_gate_gold_rank(void *context, cg_character_runtime *owner)
{
    login_gate_notifications *binding = context;

    if (!publish_gold_rank(binding->network, binding->slot, owner)) binding->success = 0;
}

static void login_gate_save(void *context, cg_character_runtime *owner)
{
    login_gate_notifications *binding = context;
    cg_login_network *network = binding->network;

    if (binding->base->save != NULL) binding->base->save(binding->base->context, owner);
    else if (!cg_login_network_submit_checkpoint(network, binding->slot,
                            network->connections[binding->slot].session.serial)) binding->success = 0;
}

static void login_gate_move(void *context, cg_character_runtime *owner, const int32_t destination[4])
{
    login_gate_notifications *binding = context;
    cg_login_network *network = binding->network;

    if (binding->base->move != NULL) binding->base->move(binding->base->context, owner, destination);
    else {
        item_activation_notifications movement = {network, owner, network->item_activation, binding->slot,
                    network->connections[binding->slot].session.serial, network->current_time, 1};

        item_activation_warp_move(&movement, owner, destination);
        if (!movement.success) binding->success = 0;
    }
}

static int login_gate_prepare_drop(cg_login_network *network, int slot,
                                    cg_character_item_drop_context *drop,
                                    cg_character_item_ground_context *ground,
                                    item_drop_notifications *notifications)
{
    const cg_login_pet_action_context *actions = network->pet_actions;

    if (actions == NULL || actions->item_drop == NULL || actions->inventory == NULL ||
        actions->status == NULL || actions->item_drop->recalculate == NULL) return 0;
    if ((actions->item_drop->appearance_updated == NULL ||
         (actions->item_drop->ground != NULL && actions->item_drop->ground->object_updated == NULL)) &&
        (network->world == NULL || network->world->objects == NULL || network->world->object_display == NULL)) return 0;
    notifications->network = network;
    notifications->base = actions->item_drop;
    notifications->inventory = *actions->inventory;
    notifications->inventory.current_time = (uint32_t)network->current_time;
    notifications->slot = slot;
    notifications->serial = network->connections[slot].session.serial;
    notifications->success = 1;
    *drop = *actions->item_drop;
    if (drop->random == NULL && network->item_activation != NULL) {
        drop->random = network->item_activation->random;
        drop->random_context = network->item_activation->random_context;
    }
    if (drop->messages == NULL && notifications->inventory.effects != NULL) {
        drop->messages = notifications->inventory.effects->messages;
    }
    drop->current_time = (uint32_t)network->current_time;
    drop->appearance_updated = item_drop_appearance_updated;
    drop->deleting = item_drop_deleting;
    drop->owner_updated = item_drop_owner_updated;
    drop->inventory_updated = item_drop_inventory_updated;
    if (drop->dismount != NULL || actions->dismount != NULL || network->riding != NULL) drop->dismount = item_drop_dismount;
    drop->effect = item_drop_effect;
    drop->rejected = item_drop_rejected;
    drop->completed = item_drop_completed;
    drop->notification_context = notifications;
    if (drop->ground != NULL) {
        *ground = *drop->ground;
        ground->object_updated = item_drop_object_updated;
        ground->notification_context = notifications;
        drop->ground = ground;
    }
    return 1;
}

static int receive_login_gate(cg_login_network *network, int slot, char *packet)
{
    cg_character_runtime *owner;
    cg_character_login_gate_context context;
    login_gate_notifications binding = {network, network->login_gate, slot, 1};
    const cg_character_login_gate_context *base = network->login_gate;
    cg_character_item_drop_context drop;
    cg_character_item_ground_context ground;
    item_drop_notifications drop_notifications = {0};
    size_t item_slot;
    time_t timestamp;
    struct tm *converted;
    int result;

    if (strncmp(packet, "lO", 2) != 0 ||
        (packet[2] != '\0' && packet[2] != ' ' && packet[2] != '\x17' &&
         packet[2] != '\r' && packet[2] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    if (network->login_gate == NULL) return 0;
    if (base->daily_updated == NULL && owner->state.guild_id != -1) return 0;
    if ((base->recalculate == NULL || base->move == NULL) &&
        (network->inventory_actions == NULL || network->inventory_actions->selection == NULL ||
         network->inventory_actions->selection->calculation == NULL || network->inventory_actions->state == NULL)) return 0;
    if ((base->appearance_updated == NULL || base->leave_party == NULL || base->move == NULL) &&
        (network->world == NULL || network->world->maps == NULL || network->world->objects == NULL ||
         network->world->object_display == NULL)) return 0;
    if (base->leave_party == NULL &&
        (network->walk_actions == NULL || network->walk_actions->queue == NULL ||
         (network->walk_actions->queue->step == NULL && network->walk_actions->queue->player_step == NULL))) return 0;
    if (owner->work_7d8 != -1 && base->dismount == NULL && !riding_dismount_ready(network) &&
        (network->pet_actions == NULL || network->pet_actions->dismount == NULL)) return 0;
    context = *base;
    drop_notifications.success = 1;
    if (context.drop == NULL) {
        for (item_slot = 0; item_slot < owner->inventory_count; ++item_slot) {
            const cg_character_inventory_entry *item = cg_character_pool_inventory_item(
                network->connections[slot].character_pool, owner->number, 0, (int)item_slot);

            if (item == NULL || item->item.fields[52] != 1) continue;
            if (!login_gate_prepare_drop(network, slot, &drop, &ground, &drop_notifications)) return 0;
            context.drop = &drop;
            break;
        }
    }
    context.battle_exit = base->battle_exit == NULL ? NULL : login_gate_battle_exit;
    context.fever_updated = login_gate_fever;
    context.daily_updated = login_gate_daily;
    context.dismount = login_gate_dismount;
    context.leave_party = login_gate_leave_party;
    context.recalculate = login_gate_recalculate;
    context.appearance_updated = login_gate_appearance;
    context.pet_updated = login_gate_pet_updated;
    context.flags_updated = login_gate_flags;
    context.gold_rank_updated = login_gate_gold_rank;
    context.save = login_gate_save;
    context.move = login_gate_move;
    context.context = &binding;
    context.current_time = (uint32_t)network->current_time;
    timestamp = (time_t)context.current_time;
    converted = localtime(&timestamp);
    if (converted == NULL) return 0;
    context.seconds_since_midnight = converted->tm_hour * 3600 + converted->tm_min * 60 + converted->tm_sec;
    result = cg_character_pool_login_gate(network->connections[slot].character_pool, owner->number, &context);
    return profile_mail_message(network, slot, result == 1 ? 616 : 617, NULL) &&
            binding.success && drop_notifications.success;
}

typedef struct {
    cg_login_network *network;
    cg_character_pool *pool;
    const cg_character_chat_context *base;
    cg_item_template_random random;
    void *random_context;
    const cg_localized_messages *messages;
    int success;
} chat_notifications;

static int chat_has_handler(void *context, const cg_character_runtime *recipient)
{
    chat_notifications *binding = context;

    if (recipient->state.integers[0] == 1) return 1;
    return binding->base != NULL && binding->base->has_handler != NULL &&
            binding->base->has_handler(binding->base->context, recipient);
}

static void chat_deliver(void *context, cg_character_runtime *recipient,
                            cg_character_runtime *sender, const cg_character_chat_request *request)
{
    chat_notifications *binding = context;
    const char *interjection = NULL;
    char packet[4144];
    size_t length;
    size_t slot;

    if (recipient->state.integers[0] != 1) {
        if (binding->base != NULL && binding->base->deliver != NULL) {
            binding->base->deliver(binding->base->context, recipient, sender, request);
        }
        return;
    }
    if (recipient->work_4148 != 0) return;
    for (slot = 0; slot < binding->network->count; ++slot) {
        if (binding->network->connections[slot].character_pool == binding->pool &&
            item_target_character(binding->network, (int)slot) == recipient) break;
    }
    if (slot == binding->network->count) return;
    if (memchr(sender->state.name, '\0', sizeof(sender->state.name)) == NULL) {
        binding->success = 0;
        return;
    }
    if (sender->state.integers[0] == 1) {
        int chance = binding->random(binding->random_context, 1, 100);

        if (chance < 1 || chance > 100) {
            binding->success = 0;
            return;
        }
        if (chance <= sender->state.integers[81]) {
            int phrase = binding->random(binding->random_context, 0, 4);

            if (phrase < 0 || phrase > 4) {
                binding->success = 0;
                return;
            }
            interjection = cg_localized_message_get(binding->messages, 1963 + phrase);
        }
    }
    if (!cg_world_protocol_heard_chat(sender->map_object, sender->state.name, request->text, interjection,
                    sender->work_82c != 0 && (sender->state.data_flags & 0x20u) != 0,
                    request->color, request->mode, packet, sizeof(packet), &length)) {
        binding->success = 0;
        return;
    }
    if (!cg_login_network_emit(binding->network, (int)slot, packet, length)) binding->success = 0;
}

static int chat_battle(void *context, cg_character_runtime *sender,
                        const cg_character_chat_request *request, const int excluded[5])
{
    chat_notifications *binding = context;

    return binding->base->battle(binding->base->context, sender, request, excluded);
}

static int chat_guild(cg_login_network *network, int slot, cg_character_runtime *owner,
                        const cg_character_chat_request *request)
{
    const cg_login_chat_context *configuration = network->chat;
    const cg_localized_messages *messages = configuration == NULL ? NULL : configuration->messages;
    cg_login_guild_chat guild = {0};
    cg_character_addressbook_entry members[110] = {0};
    cg_character_pool *pool = network->connections[slot].character_pool;
    char payload[2048];
    char packet[4144];
    size_t length;
    size_t member;
    int result;
    int success = 1;

    if (request->text[2] != ' ') return entry_channel_message(network, slot, owner, messages, 469);
    if (configuration != NULL && configuration->guild != NULL) {
        result = configuration->guild(configuration->context, owner, &guild);
    } else {
        cg_guild *record = cg_guild_find(network->guilds, owner->state.guild_id);

        result = record != NULL;
        if (record != NULL) {
            guild.server_number = record->server_number;
            guild.members = members;
            guild.count = 110;
            for (member = 0; member < 110; ++member) {
                cg_guild_member_addressbook(record->members + member, members + member);
            }
        }
    }
    if (result < 0) return 0;
    if (result == 0) return entry_channel_message(network, slot, owner, messages, 797);
    if (guild.server_number != network->upstream_number) return entry_channel_message(network, slot, owner, messages, 796);
    if (guild.count > 110 || (guild.count != 0 && guild.members == NULL) ||
        memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL ||
        snprintf(payload, sizeof(payload), cg_localized_message_get(messages, 804),
                    owner->state.name, request->text + 3) < 0 ||
        !cg_world_protocol_chat(owner->map_object, payload, 3, 0, packet, sizeof(packet), &length)) return 0;
    for (member = 0; member < guild.count; ++member) {
        const cg_character_addressbook_entry *entry = guild.members + member;
        const cg_character_runtime *target;
        size_t recipient;

        if (!entry->present || entry->online_server != network->upstream_number) continue;
        if (memchr(entry->cdkey, '\0', sizeof(entry->cdkey)) == NULL) return 0;
        target = cg_character_pool_find_identity(pool, entry->cdkey, entry->registration);
        if (target == NULL || target->state.integers[0] != 1 ||
            target->state.integers[49] != entry->registration || target->work_4148 != 0) continue;
        for (recipient = 0; recipient < network->count; ++recipient) {
            const cg_login_connection *connection = network->connections + recipient;

            if (connection->character_pool == pool && connection->socket_fd >= 0 && connection->session.active &&
                connection->loaded_character == target->source &&
                cg_character_pool_get(pool, connection->character_number) == target) {
                if (!cg_login_network_emit(network, (int)recipient, packet, length)) success = 0;
                break;
            }
        }
    }
    return success;
}

static int chat_private(cg_login_network *network, int slot, cg_character_runtime *owner,
                        const cg_character_chat_request *request, const char *raw_text)
{
    const cg_localized_messages *messages = network->chat == NULL ? NULL : network->chat->messages;
    cg_character_pool *pool = network->connections[slot].character_pool;
    cg_character_runtime *target;
    const char *token = strchr(raw_text, ' ');
    const char *body;
    char name[128];
    char payload[2048];
    char packet[4144];
    size_t token_length;
    size_t used = 0;
    size_t length;
    size_t recipient;
    int success = 1;

    if (token == NULL) return 1;
    ++token;
    token_length = strcspn(token, " ");
    while (used < token_length) {
        size_t width = (unsigned char)token[used] >= 0x80 ? 2 : 1;

        if (width > sizeof(name) - used - 1 || width > token_length - used) break;
        memcpy(name + used, token + used, width);
        used += width;
    }
    name[used] = '\0';
    body = strstr(raw_text, name);
    if (body == NULL) body = raw_text;
    else {
        size_t remaining = strlen(body);

        if (remaining <= used + 1) return 1;
        body += used + 1;
    }
    target = cg_character_pool_chat_target(pool, name);
    if (target == NULL) {
        if (snprintf(payload, sizeof(payload), cg_localized_message_get(messages, 799), name) < 0 ||
            !cg_world_protocol_chat_message(-1, NULL, payload, NULL, 4, 0, packet, sizeof(packet), &length)) return 0;
        return cg_login_network_emit(network, slot, packet, length);
    }
    if (memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL ||
        snprintf(payload, sizeof(payload), cg_localized_message_get(messages, 798), owner->state.name, body) < 0 ||
        !cg_world_protocol_chat(target->map_object, payload, 2, request->mode, packet, sizeof(packet), &length)) return 0;
    for (recipient = 0; recipient < network->count; ++recipient) {
        if (network->connections[recipient].character_pool == pool && item_target_character(network, (int)recipient) == target) {
            if (!cg_login_network_emit(network, (int)recipient, packet, length)) success = 0;
            break;
        }
    }
    if (!cg_login_network_emit(network, slot, packet, length)) success = 0;
    return success;
}

static int chat_channel(cg_login_network *network, int slot, cg_character_runtime *owner,
                        const cg_character_chat_request *request, unsigned channel)
{
    const cg_localized_messages *messages = network->chat == NULL ? NULL : network->chat->messages;
    int *members;
    size_t count;
    size_t i;
    int color;
    int message_id;
    int success = 1;
    char payload[2048];
    char packet[4144];
    size_t length;

    if (request->text[2] != ' ') {
        return entry_channel_message(network, slot, owner, messages, channel == 'N' ? 471 : 470);
    }
    if (channel == 'N') {
        if (owner->newcomer_channel != 1) return entry_channel_message(network, slot, owner, messages, 803);
        members = network->newcomer_channel;
        count = 500;
        color = 1;
        message_id = 795;
    } else {
        if (owner->state.integers[54] <= 0) return entry_channel_message(network, slot, owner, messages, 794);
        if (owner->profession_channel < 1) return entry_channel_message(network, slot, owner, messages, 802);
        if (owner->profession_channel > 5 || network->pet_actions == NULL || network->pet_actions->status == NULL) return 0;
        members = network->profession_channels[owner->profession_channel - 1];
        count = 200;
        color = 5;
        message_id = 793;
    }
    if (memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL ||
        snprintf(payload, sizeof(payload), cg_localized_message_get(messages, message_id),
                    owner->state.name, request->text + 3) < 0 ||
        !cg_world_protocol_chat(owner->map_object, payload, color, 0, packet, sizeof(packet), &length)) return 0;
    if (channel == 'J') {
        --owner->state.integers[54];
        if (!cg_login_network_send_status_mask(network, slot, 0x8000000, network->pet_actions->status)) success = 0;
    }
    for (i = 0; i < count; ++i) {
        int recipient = members[i];

        if (recipient <= 0) continue;
        if ((size_t)recipient >= network->count || network->connections[recipient].socket_fd < 0 ||
            !network->connections[recipient].session.active) {
            members[i] = -1;
            continue;
        }
        if (!cg_login_network_emit(network, recipient, packet, length)) success = 0;
    }
    return success;
}

static int receive_chat(cg_login_network *network, int slot, char *packet, const int32_t current_time[2])
{
    const cg_login_chat_context *configuration = network->chat;
    cg_character_runtime *owner;
    cg_character_chat_request request;
    cg_character_chat_context distribution;
    chat_notifications binding = {0};
    char **parts = NULL;
    char *text = NULL;
    size_t size;
    size_t count;
    size_t text_length;
    int color;
    int volume;
    int mode;
    int result = 0;

    if (strncmp(packet, "uSr", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' && packet[3] != '\x17' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    owner = item_target_character(network, slot);
    if (owner == NULL) return 1;
    size = strlen(packet);
    if (size > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((size + 2) * sizeof(*parts));
    text = malloc(size + 1);
    if (parts == NULL || text == NULL || !cg_protocol_fields_split(packet, parts, size + 2, &count) ||
        !cg_protocol_string_decode(count > 3 ? parts[3] : "", text, size + 1)) goto done;
    if (!party_verify_position(network, slot, owner, cg_protocol_integer_decode(count > 1 ? parts[1] : NULL),
                                cg_protocol_integer_decode(count > 2 ? parts[2] : NULL), current_time)) goto done;
    color = cg_protocol_integer_decode(count > 4 ? parts[4] : NULL);
    volume = cg_protocol_integer_decode(count > 5 ? parts[5] : NULL);
    mode = cg_protocol_integer_decode(count > 6 ? parts[6] : NULL);
    if (!cg_character_pool_prepare_chat(network->connections[slot].character_pool, owner->number,
                                        text, color, volume, mode, &request)) {
        result = 1;
        goto done;
    }
    text_length = strlen(request.text);
    if (request.text[0] == '[' && request.text[text_length - 1] == ']') {
        const char *command = request.text + 1;
        size_t prefix_length;
        int privileged = (owner->other_flags & 1u) != 0;

        if (configuration == NULL || configuration->command_prefix == NULL) goto done;
        request.text[text_length - 1] = '\0';
        prefix_length = strlen(configuration->command_prefix);
        if (strncmp(command, configuration->command_prefix, prefix_length) == 0) {
            size_t command_length = strlen(command);

            if (command_length <= prefix_length) {
                result = 1;
                goto done;
            }
            command += prefix_length + 1;
            privileged = 1;
        }
        if (network->watch_command != NULL) {
            int handled = network->watch_command(network->watch_window_context, owner->number, command, privileged);

            if (handled >= 0) {
                result = handled > 0;
                goto done;
            }
        }
        if (configuration->command == NULL) goto done;
        result = configuration->command(configuration->context, owner, command, privileged) > 0;
        goto done;
    }
    if ((owner->other_flags & 1u) != 0 &&
        (strchr(request.text, '[') != NULL || strchr(request.text, ']') != NULL)) {
        result = 1;
        goto done;
    }
    if (network->use_channel == 1) {
        unsigned channel = (unsigned char)request.text[1] & 0xdfu;

        if (request.text[0] == '/' && (channel == 'J' || channel == 'N')) {
            result = chat_channel(network, slot, owner, &request, channel);
            goto done;
        }
        if (request.text[0] == '/' && channel == 'W') {
            result = chat_private(network, slot, owner, &request, text);
            goto done;
        }
        if (request.text[0] == '/' && channel == 'G') {
            result = chat_guild(network, slot, owner, &request);
            goto done;
        }
        request.color = 0;
    }
    binding.network = network;
    binding.pool = network->connections[slot].character_pool;
    binding.base = configuration == NULL ? NULL : configuration->distribution;
    binding.random = configuration == NULL ? NULL : configuration->random;
    binding.random_context = configuration == NULL ? NULL : configuration->random_context;
    binding.messages = configuration == NULL ? NULL : configuration->messages;
    binding.success = 1;
    if (binding.base != NULL && binding.base->has_handler != NULL && binding.base->deliver == NULL) goto done;
    if (binding.random == NULL && network->item_activation != NULL) {
        binding.random = network->item_activation->random;
        binding.random_context = network->item_activation->random_context;
    }
    if (binding.random == NULL) goto done;
    distribution.has_handler = chat_has_handler;
    distribution.deliver = chat_deliver;
    distribution.battle = binding.base != NULL && binding.base->battle != NULL ? chat_battle : NULL;
    distribution.context = &binding;
    result = cg_character_pool_distribute_chat(binding.pool, owner->number, &request, &distribution) >= 0 && binding.success;
done:
    free(text);
    free(parts);
    return result;
}
