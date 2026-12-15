#include "world_service.h"
#include "utf8.h"
#include "world_protocol.h"
#include "protocol_fields.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

int cg_world_map_service_send_header(const cg_world_map_service *service,
                                    const cg_character_login_state *character, int32_t runtime_value,
                                    int slot, cg_login_emit emit, void *context)
{
    const cg_map_file *map;
    int32_t fields[12];
    char metadata[128];
    char name[520];
    size_t metadata_length;
    size_t name_length;

    if (service == NULL || service->maps == NULL || character == NULL || emit == NULL || slot < 0) return 0;
    map = cg_map_registry_find(service->maps, (unsigned)character->integers[3], character->integers[4]);
    if (map == NULL || memchr(map->name, '\0', sizeof(map->name)) == NULL) return 0;
    fields[0] = character->integers[3];
    fields[1] = character->integers[4];
    fields[2] = map->width;
    fields[3] = map->height;
    fields[4] = character->integers[5];
    fields[5] = character->integers[6];
    fields[6] = fields[0] == 1 ? map->dungeon_config_id : 0;
    fields[7] = fields[0] == 1 ? map->sequence : 0;
    fields[8] = map->extended;
    fields[9] = map->bgm_id;
    fields[10] = map->source_floor;
    fields[11] = runtime_value;
    if (!cg_world_protocol_map(fields, metadata, sizeof(metadata), &metadata_length) ||
        !cg_world_protocol_map_name((const char *)map->name, name, sizeof(name), &name_length)) return 0;
    return emit(context, slot, metadata, metadata_length) && emit(context, slot, name, name_length);
}

static int cell_event(const cg_world_map_service *service, unsigned group, int floor,
                        int x, int y, int *event)
{
    const cg_map_object *object = cg_map_objects_first(service->objects, group, floor, x, y);

    *event = 0;
    while (object != NULL) {
        if (object->fields[0] == 4) {
            *event = 10;
            return 1;
        }
        if (object->fields[0] == 1 && service->character_event != NULL) {
            int kind;
            int value;

            if (service->character_event(service->character_context, object->fields[1],
                                            &kind, &value) && (unsigned)kind - 1u > 2 && value != 0) {
                if (value < 0 || value > UINT16_MAX) return 0;
                *event = value;
                return 1;
            }
        }
        object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                    cg_map_objects_get(service->objects, (int)object->next);
    }
    return 1;
}

static int send_region(const cg_world_map_service *service, int slot, const int32_t fields[6],
                        cg_login_emit emit, void *context)
{
    const cg_map_file *map = cg_map_registry_find(service->maps, (unsigned)fields[0], fields[1]);
    cg_map_rectangle requested;
    cg_map_rectangle clipped;
    int64_t width = (int64_t)fields[4] - fields[2];
    int64_t height = (int64_t)fields[5] - fields[3];
    uint16_t *layers;
    uint16_t *information;
    char *response;
    size_t information_count;
    size_t length;
    size_t i;
    int result = 0;

    if (map == NULL || width < 0 || width > 45 || height < 0 || height > 45) return 1;
    requested.x = fields[2];
    requested.y = fields[3];
    requested.width = (int)width;
    requested.height = (int)height;
    layers = malloc(3 * 2025 * sizeof(*layers));
    response = malloc(3 * 2025 * 4 + 128);
    if (layers == NULL || response == NULL) goto done;
    information = layers + 2 * 2025;
    if (cg_map_file_read_region(map, &requested, layers, layers + 2025,
                                information, 2025, &clipped) != CG_MAP_OK) goto done;
    information_count = (size_t)clipped.width * (size_t)clipped.height;
    for (i = 0; i < information_count; ++i) {
        int event;
        int x = clipped.x + (int)(i % (size_t)clipped.width);
        int y = clipped.y + (int)(i / (size_t)clipped.width);

        if (fields[0] == 3 && layers[i] == 0x735) event = 10;
        else if (!cell_event(service, (unsigned)fields[0], fields[1], x, y, &event)) goto done;
        information[i] |= (uint16_t)event;
    }
    if (cg_map_file_apply_walk_overrides(map, &clipped, information, 2025,
                                        &information_count) != CG_MAP_OK) goto done;
    if (!cg_world_protocol_map_region(fields[0], fields[1], &clipped, layers, layers + 2025,
                                        information, information_count, response,
                                        3 * 2025 * 4 + 128, &length)) goto done;
    result = emit(context, slot, response, length);

done:
    free(layers);
    free(response);
    return result;
}

int cg_world_map_service_send_entry_region(const cg_world_map_service *service,
                                            const cg_character_login_state *character,
                                            int slot, cg_login_emit emit, void *context)
{
    int32_t fields[6];
    int32_t x;
    int32_t y;

    if (service == NULL || service->maps == NULL || character == NULL || emit == NULL || slot < 0 ||
        character->integers[0] != 1) return 0;
    x = character->integers[5];
    y = character->integers[6];
    if (x < INT32_MIN + 13 || x > INT32_MAX - 14 ||
        y < INT32_MIN + 13 || y > INT32_MAX - 14) return 0;
    fields[0] = character->integers[3];
    fields[1] = character->integers[4];
    fields[2] = x - 13;
    fields[3] = y - 13;
    fields[4] = x + 14;
    fields[5] = y + 14;
    return send_region(service, slot, fields, emit, context);
}

int cg_world_map_service_send_cell_at(const cg_world_map_service *service, const int32_t location[4],
                                        int slot, cg_login_emit emit, void *context)
{
    int32_t fields[6];

    if (service == NULL || service->maps == NULL || location == NULL || emit == NULL || slot < 0 ||
        location[2] == INT32_MAX || location[3] == INT32_MAX) return 0;
    memcpy(fields, location, 4 * sizeof(*fields));
    fields[4] = fields[2] + 1;
    fields[5] = fields[3] + 1;
    return send_region(service, slot, fields, emit, context);
}

int cg_world_map_service_send_cell(const cg_world_map_service *service,
                                    const cg_character_login_state *character,
                                    int slot, cg_login_emit emit, void *context)
{
    if (character == NULL || character->integers[0] != 1) return 0;
    return cg_world_map_service_send_cell_at(service, character->integers + 3, slot, emit, context);
}

static int checksum_cell_event(const cg_world_map_service *service, unsigned group, int floor, int x, int y)
{
    const cg_map_object *object = cg_map_objects_first(service->objects, group, floor, x, y);

    while (object != NULL) {
        if (object->fields[0] == 4) return 10;
        if (object->fields[0] == 1 && service->character_event != NULL) {
            int kind;
            int event;

            if (service->character_event(service->character_context, object->fields[1], &kind, &event) &&
                (uint32_t)kind - 1u > 2u && event != 0) return event;
        }
        object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                    cg_map_objects_get(service->objects, (int)object->next);
    }
    return 0;
}

static int send_projected_region(const cg_world_map_service *service, const cg_map_file *map,
                                unsigned group, int floor, const cg_map_rectangle *requested,
                                int slot, cg_login_emit emit, void *context)
{
    uint16_t layers[3][729] = {{0}};
    uint16_t source[3][729];
    uint16_t checksums[3];
    cg_map_rectangle clipped;
    char packet[128];
    size_t destination = 0;
    int row;
    size_t i;
    size_t length;

    if (cg_map_file_read_region(map, requested, source[0], source[1], source[2], 729, &clipped) != CG_MAP_OK) return 0;
    if (clipped.width == 0 && clipped.height == 0) return 1;
    for (row = 0; row < clipped.height; ++row) {
        int column;

        for (column = 0; column < clipped.width; ++column) {
            size_t cell = (size_t)row * (size_t)clipped.width + (size_t)column;
            int event;

            if (group == 3 && source[0][cell] == 0x735) {
                layers[2][destination] = 10;
                break;
            }
            event = checksum_cell_event(service, group, floor, clipped.x + column, clipped.y + row);
            if (event != 0) layers[2][destination] = (uint16_t)event;
            layers[2][destination] |= source[2][cell];
            layers[0][destination] = source[0][cell];
            layers[1][destination] = source[1][cell];
            ++destination;
        }
    }
    for (i = 0; i < 3; ++i) {
        if (cg_map_layer_checksum(layers[i], 729, checksums + i) != CG_MAP_OK) return 0;
    }
    return cg_world_protocol_map_checksum((int32_t)group, floor, &clipped, checksums,
                                            packet, sizeof(packet), &length) &&
                emit(context, slot, packet, length);
}

int cg_world_map_service_send_projected(const cg_world_map_service *service, unsigned group, int floor,
                                        int x, int y, int target_x, int target_y,
                                        int slot, cg_login_emit emit, void *context)
{
    const cg_map_file *map;
    cg_map_rectangle region;
    int64_t dx = (int64_t)target_x - x;
    int64_t dy = (int64_t)target_y - y;
    int width;
    int height;

    if (service == NULL || service->maps == NULL || service->objects == NULL || slot < 0 || emit == NULL) return 0;
    if (dx < -12 || dx > 12 || dy < -12 || dy > 12 || (dx == 0 && dy == 0)) return 1;
    if (x < INT32_MIN + 25 || x > INT32_MAX - 14 || y < INT32_MIN + 25 || y > INT32_MAX - 14) return 0;
    map = cg_map_registry_find(service->maps, group, floor);
    if (map == NULL) return 1;
    width = (int)(dx < 0 ? -dx : dx);
    height = (int)(dy < 0 ? -dy : dy);
    if (dx != 0) {
        region.x = dx > 0 ? x + 14 : x - 13 - width;
        region.y = dy < 0 ? y - 13 - height : y - 13;
        region.width = width;
        region.height = height + 27;
        if (!send_projected_region(service, map, group, floor, &region, slot, emit, context)) return 0;
    }
    if (dy != 0) {
        region.x = dx < 0 ? x - 13 - width : x - 13;
        region.y = dy > 0 ? y + 14 : y - 13 - height;
        region.width = width + 27;
        region.height = height;
        if (!send_projected_region(service, map, group, floor, &region, slot, emit, context)) return 0;
    }
    return 1;
}

int cg_world_map_service_send_objects(const cg_world_map_service *service,
                                        const cg_character_login_state *character, int own_object,
                                        int slot, cg_login_emit emit, void *context)
{
    const cg_map_file *map;
    char *storage = NULL;
    char *packet = NULL;
    const char **records = NULL;
    size_t count = 0;
    size_t capacity = 0;
    size_t used = 0;
    size_t length;
    int64_t x;
    int64_t y;
    int result = 0;

    if (service == NULL || service->maps == NULL || service->objects == NULL ||
        service->object_display == NULL || character == NULL || character->integers[0] != 1 ||
        own_object < 0 || slot < 0 || emit == NULL) return 0;
    map = cg_map_registry_find(service->maps, (unsigned)character->integers[3], character->integers[4]);
    if (map == NULL) return 0;
    storage = malloc(57334);
    packet = malloc(114680);
    if (storage == NULL || packet == NULL) goto done;
    for (x = (int64_t)character->integers[5] - 11; x <= (int64_t)character->integers[5] + 11; ++x) {
        if (x < 0 || x >= map->width) continue;
        for (y = (int64_t)character->integers[6] - 11; y <= (int64_t)character->integers[6] + 11; ++y) {
            const cg_map_object *object;

            if (y < 0 || y >= map->height) continue;
            object = cg_map_objects_first(service->objects, (unsigned)character->integers[3],
                                            character->integers[4], (int)x, (int)y);
            while (object != NULL) {
                char record[512] = {0};
                const char *end;
                size_t size;
                int visible = 0;

                if (object->number != own_object) {
                    visible = service->object_display(service->object_context, character,
                                                        object, record, sizeof(record));
                }
                if (visible < 0) goto done;
                if (visible > 0) {
                    end = memchr(record, '\0', sizeof(record));
                    if (end == NULL) goto done;
                    size = (size_t)(end - record);
                    if (size + 1 <= 57333 - used) {
                        if (count == capacity) {
                            size_t next = capacity == 0 ? 32 : capacity * 2;
                            const char **pending = realloc(records, next * sizeof(*records));

                            if (pending == NULL) goto done;
                            records = pending;
                            capacity = next;
                        }
                        records[count++] = storage + used;
                        memcpy(storage + used, record, size + 1);
                        used += size + 1;
                    }
                }
                if (object->next == SIZE_MAX) break;
                if (object->next > INT_MAX) goto done;
                object = cg_map_objects_get(service->objects, (int)object->next);
            }
        }
    }
    result = count == 0 || (cg_world_protocol_objects(records, count, packet, 114680, &length) &&
                            emit(context, slot, packet, length));

done:
    free(records);
    free(packet);
    free(storage);
    return result;
}

typedef struct {
    const cg_world_map_service *service;
    const cg_character_login_state *character;
    char *payload;
    size_t used;
    int truncated;
    int slot;
    cg_login_emit emit;
    void *context;
    int (*character_entered)(void *context, const cg_map_object *object);
    unsigned group;
    int floor;
    int complete;
} entered_objects;

static int append_entered_object(void *context, const cg_map_object *object)
{
    entered_objects *entered = context;
    char record[513] = {0};
    const char *end;
    size_t length;
    int visible;

    if (object->fields[0] == 4) return 1;
    if (object->fields[0] == 5 || object->fields[0] == 6) {
        const cg_world_map_service *service = entered->service;
        char packet[64];
        size_t packet_length;
        int32_t value;

        if (object->fields[0] == 5) {
            value = (object->fields[1] / 1000) * 100 + 2;
        } else {
            const cg_ship_runtime *ship;
            int harbor;
            uint32_t bits;

            if (service->ship_runtime == NULL) return 1;
            ship = service->ship_runtime(service->ship_context, object->fields[1]);
            if (ship == NULL) return 1;
            harbor = ship->current_harbor;
            if (ship->state == 3) {
                const cg_ship_route *route;

                if (service->ship_route == NULL) return 0;
                route = service->ship_route(service->ship_context, object->fields[1]);
                if (route == NULL || route->count > 5 || ship->current_stop >= route->count) return 0;
                harbor = route->stops[ship->current_stop].harbor_id;
            }
            bits = UINT32_C(0) - (uint32_t)harbor * UINT32_C(100) - UINT32_C(2);
            value = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
        }
        return cg_world_protocol_map_object_effect(value, (int32_t)entered->group,
                    entered->floor, object->fields[3], object->fields[4],
                    packet, sizeof(packet), &packet_length) &&
                    entered->emit(entered->context, entered->slot, packet, packet_length);
    }
    visible = entered->service->object_display(entered->service->object_context,
                                                entered->character, object, record, 512);
    if (visible < 0) return 0;
    if (object->fields[0] == 1 && entered->character_entered != NULL &&
        !entered->character_entered(entered->context, object)) return 0;
    if (visible == 0) return 1;
    end = memchr(record, '\0', 512);
    if (end == NULL) return 0;
    length = (size_t)(end - record);
    if (entered->complete && length + entered->used + 11 > 0xdfffu) return 1;
    if (entered->truncated) return 1;
    record[length] = '\t';
    record[length + 1] = '\0';
    if (length + 1 >= 98304 - entered->used) {
        size_t copied = 0;
        size_t remaining = 98304 - entered->used;

        while (copied < length + 1) {
            size_t width = cg_utf8_width(record[copied]);

            if (width == 0 || width >= remaining - copied) break;
            memcpy(entered->payload + entered->used + copied, record + copied, width);
            copied += width;
        }
        entered->used += copied;
        entered->payload[entered->used] = '\0';
        entered->truncated = 1;
        return 1;
    }
    memcpy(entered->payload + entered->used, record, length);
    entered->used += length;
    entered->payload[entered->used++] = '\t';
    entered->payload[entered->used] = '\0';
    return 1;
}

static int send_entered_region(const cg_world_map_service *service,
                                        const cg_character_login_state *character,
                                        unsigned group, int floor, int x, int y, int x_step, int y_step, int slot,
                                        cg_login_emit emit, void *context,
                                        int (*character_entered)(void *context, const cg_map_object *object), int complete)
{
    entered_objects entered;
    char *packet;
    size_t length;
    int result = 0;

    if (service == NULL || service->objects == NULL || service->object_display == NULL ||
        character == NULL || character->integers[0] != 1 || slot < 0 || emit == NULL ||
        x_step < -1 || x_step > 1 || y_step < -1 || y_step > 1) return 0;
    entered.service = service;
    entered.character = character;
    entered.used = 0;
    entered.truncated = 0;
    entered.slot = slot;
    entered.emit = emit;
    entered.context = context;
    entered.character_entered = character_entered;
    entered.group = group;
    entered.floor = floor;
    entered.complete = complete;
    entered.payload = malloc(98304);
    packet = malloc(196615);
    if (entered.payload == NULL || packet == NULL) goto done;
    if (complete) {
        if (!cg_map_objects_visit_visible(service->objects, group, floor, x, y,
                append_entered_object, &entered)) goto done;
    } else if (!cg_map_objects_visit_entered(service->objects, group, floor, x, y,
                x_step, y_step, append_entered_object, &entered)) goto done;
    if (entered.used == 0) {
        result = 1;
        goto done;
    }
    if (entered.payload[entered.used - 1] == '\t') entered.payload[entered.used - 1] = '\0';
    if (entered.payload[0] == '\0') {
        result = 1;
        goto done;
    }
    result = cg_world_protocol_object_payload(entered.payload, packet, 196615, &length) &&
                emit(context, slot, packet, length);

done:
    free(packet);
    free(entered.payload);
    return result;
}

int cg_world_map_service_send_entered_at(const cg_world_map_service *service,
                                        const cg_character_login_state *character,
                                        unsigned group, int floor, int x, int y, int x_step, int y_step, int slot,
                                        cg_login_emit emit, void *context,
                                        int (*character_entered)(void *context, const cg_map_object *object))
{
    return send_entered_region(service, character, group, floor, x, y, x_step, y_step, slot,
        emit, context, character_entered, 0);
}

int cg_world_map_service_send_visible_objects(const cg_world_map_service *service,
                                                const cg_character_login_state *character, int slot,
                                                cg_login_emit emit, void *context,
                                                int (*character_entered)(void *context, const cg_map_object *object))
{
    if (character == NULL) return 0;
    return send_entered_region(service, character, (unsigned)character->integers[3], character->integers[4],
        character->integers[5], character->integers[6], 0, 0, slot, emit, context, character_entered, 1);
}

int cg_world_map_service_send_entered_objects(const cg_world_map_service *service,
                                                const cg_character_login_state *character,
                                                int x_step, int y_step, int slot,
                                                cg_login_emit emit, void *context,
                                                int (*character_entered)(void *context, const cg_map_object *object))
{
    if (character == NULL) return 0;
    return cg_world_map_service_send_entered_at(service, character, (unsigned)character->integers[3],
                character->integers[4], character->integers[5], character->integers[6],
                x_step, y_step, slot, emit, context, character_entered);
}

int cg_world_map_service_receive(const cg_world_map_service *service,
                                cg_login_session *session,
                                const cg_character_login_state *character,
                                int slot, char *packet, cg_login_emit emit, void *context)
{
    char **parts;
    int32_t fields[6];
    size_t count;
    size_t length;
    size_t i;

    if (packet == NULL) return 0;
    if (strncmp(packet, "UUN", 3) != 0 ||
        (packet[3] != '\0' && packet[3] != ' ' &&
         packet[3] != '\r' && packet[3] != '\n')) return -1;
    if (service == NULL || service->maps == NULL || session == NULL || emit == NULL || slot < 0) return 0;
    if (!session->active || session->closing || session->connection_type != 2 || session->phase != 1) return 1;
    if (character == NULL) {
        session->closing = 1;
        return 1;
    }
    length = strlen(packet);
    if (length > SIZE_MAX / sizeof(*parts) - 2) return 0;
    parts = malloc((length + 2) * sizeof(*parts));
    if (parts == NULL) return 0;
    if (!cg_protocol_fields_split(packet, parts, length + 2, &count)) {
        free(parts);
        return 0;
    }
    for (i = 0; i < 6; ++i) fields[i] = cg_protocol_integer_decode(count > i + 1 ? parts[i + 1] : NULL);
    free(parts);
    if (fields[0] != character->integers[3] && fields[1] != character->integers[4]) {
        session->closing = 1;
        return 1;
    }
    for (i = 2; i < 6; ++i) {
        int64_t distance = (int64_t)fields[i] - character->integers[5 + (i & 1)];

        if (distance < -23 || distance > 23) return 1;
    }
    return send_region(service, slot, fields, emit, context);
}
