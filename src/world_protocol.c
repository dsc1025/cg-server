#include "world_protocol.h"
#include "utf8.h"
#include "protocol_fields.h"

#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static int encode_integers(const char *header, const int32_t *fields, size_t count,
                            char *output, size_t capacity, size_t *length)
{
    char packet[128];
    size_t used = strlen(header);
    size_t i;

    if (fields == NULL || output == NULL || length == NULL || count > 12) return 0;
    memcpy(packet, header, used);
    packet[used++] = ' ';
    for (i = 0; i < count; ++i) {
        char number[8];
        size_t size;

        if (!cg_protocol_integer_encode(fields[i], number, sizeof(number))) return 0;
        size = strlen(number);
        if (size > sizeof(packet) - used - 3) return 0;
        memcpy(packet + used, number, size);
        used += size;
        packet[used++] = ' ';
    }
    packet[used++] = '\n';
    packet[used] = '\0';
    if (used >= capacity) return 0;
    memcpy(output, packet, used + 1);
    *length = used;
    return 1;
}

int cg_world_protocol_object(int32_t number, int32_t time, int32_t server,
                            int32_t server_value, char *output, size_t capacity,
                            size_t *length)
{
    int32_t fields[4] = {number, time, server, server_value};

    return encode_integers("PudO", fields, 4, output, capacity, length);
}

int cg_world_protocol_map(const int32_t fields[12], char *output,
                            size_t capacity, size_t *length)
{
    return encode_integers("GmNM", fields, 12, output, capacity, length);
}

int cg_world_protocol_job(int32_t value, const char *name, char *output,
                            size_t capacity, size_t *length)
{
    char number[8];
    char encoded[127];
    char packet[144];
    int written;

    if (name == NULL || output == NULL || length == NULL || strlen(name) > 63 ||
        !cg_protocol_integer_encode(value, number, sizeof(number)) ||
        !cg_protocol_string_encode(name, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "jv %s %s \n", number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_oahi(int32_t first, int32_t second, char *output,
                            size_t capacity, size_t *length)
{
    int32_t fields[2] = {first, second};

    return encode_integers("OaHi", fields, 2, output, capacity, length);
}

int cg_world_protocol_battle_resource(int32_t category, uint32_t resource, char *output,
                                         size_t capacity, size_t *length)
{
    int32_t fields[2] = {category, resource <= INT32_MAX ? (int32_t)resource :
                                    -1 - (int32_t)(UINT32_MAX - resource)};

    return encode_integers("dAgg", fields, 2, output, capacity, length);
}

int cg_world_protocol_entry_flags(int32_t flags, char *output,
                                    size_t capacity, size_t *length)
{
    return encode_integers("SkBD", &flags, 1, output, capacity, length);
}

int cg_world_protocol_wib(int32_t value, char *output, size_t capacity, size_t *length)
{
    return encode_integers("wiB", &value, 1, output, capacity, length);
}

int cg_world_protocol_ov(int32_t value, char *output, size_t capacity, size_t *length)
{
    return encode_integers("Ov", &value, 1, output, capacity, length);
}

int cg_world_protocol_remove_object(int32_t number, char *output,
                                    size_t capacity, size_t *length)
{
    return encode_integers("uSB", &number, 1, output, capacity, length);
}

int cg_world_protocol_kg(int32_t points, char *output, size_t capacity, size_t *length)
{
    return encode_integers("kg", &points, 1, output, capacity, length);
}

int cg_world_protocol_sound(int32_t sound, char *output, size_t capacity, size_t *length)
{
    return encode_integers("TFCu", &sound, 1, output, capacity, length);
}

int cg_world_protocol_script_sound(const int32_t fields[3], char *output, size_t capacity, size_t *length)
{
    return encode_integers("murD", fields, 3, output, capacity, length);
}

int cg_world_protocol_change_palette(const int32_t fields[2], char *output, size_t capacity, size_t *length)
{
    return encode_integers("bJg", fields, 2, output, capacity, length);
}

int cg_world_protocol_position(int32_t x, int32_t y, int32_t direction,
                                char *output, size_t capacity, size_t *length)
{
    int32_t fields[3] = {x, y, direction};

    return encode_integers("QBt", fields, 3, output, capacity, length);
}

int cg_world_protocol_map_object_effect(int32_t value, int32_t group, int32_t floor,
                                        int32_t x, int32_t y, char *output,
                                        size_t capacity, size_t *length)
{
    int32_t fields[5] = {value, group, floor, x, y};

    return encode_integers("PVfz", fields, 5, output, capacity, length);
}

int cg_world_protocol_inventory_move(int32_t source, int32_t destination, char *output,
                                        size_t capacity, size_t *length)
{
    int32_t fields[2] = {source, destination};

    return encode_integers("vWpn", fields, 2, output, capacity, length);
}

int cg_world_protocol_tq(int32_t first, int32_t second, char *output,
                            size_t capacity, size_t *length)
{
    int32_t fields[2] = {first, second};

    return encode_integers("tq", fields, 2, output, capacity, length);
}

int cg_world_protocol_fever(int32_t remaining, int32_t active, char *output,
                            size_t capacity, size_t *length)
{
    int32_t fields[2] = {remaining, active};

    return encode_integers("MTg", fields, 2, output, capacity, length);
}

int cg_world_protocol_map_effect(int32_t mask, int32_t enabled, char *output,
                                    size_t capacity, size_t *length)
{
    int32_t fields[2] = {mask, enabled};
    char packet[32];
    size_t used;

    if (output == NULL || length == NULL ||
        !encode_integers("zzd", fields, 2, packet, sizeof(packet), &used) ||
        used + 1 >= capacity) return 0;
    packet[used - 1] = ' ';
    packet[used] = '\n';
    packet[used + 1] = '\0';
    memcpy(output, packet, used + 2);
    *length = used + 1;
    return 1;
}

int cg_world_protocol_album(int32_t value, const int32_t album[30],
                            char *output, size_t capacity, size_t *length)
{
    char text[361];
    char encoded[722];
    char number[8];
    char packet[768];
    size_t used = 0;
    int written;

    if (album == NULL || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(value, number, sizeof(number))) return 0;
    for (size_t i = 0; i < 30; ++i) {
        written = snprintf(text + used, sizeof(text) - used, "%d|", album[i]);
        if (written < 0 || (size_t)written >= sizeof(text) - used) return 0;
        used += (size_t)written;
    }
    if (!cg_protocol_string_encode(text, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "Ilz %s %s \n", number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_ilz(int32_t value, char *output, size_t capacity, size_t *length)
{
    char number[8];
    char packet[24];
    int written;

    if (output == NULL || length == NULL ||
        !cg_protocol_integer_encode(value, number, sizeof(number))) return 0;
    written = snprintf(packet, sizeof(packet), "Ilz %s  \n", number);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_window(int32_t type, int32_t buttons, int32_t sequence, int32_t object,
                                const char *text, char *output, size_t capacity, size_t *length)
{
    int32_t fields[4] = {type, buttons, sequence, object};
    char prefix[128];
    char *encoded;
    size_t prefix_length;
    size_t text_length;
    size_t encoded_length;

    if (text == NULL || output == NULL || length == NULL ||
        !encode_integers("BZ", fields, 4, prefix, sizeof(prefix), &prefix_length)) return 0;
    text_length = strlen(text);
    if (text_length > (SIZE_MAX - sizeof(prefix) - 3) / 2) return 0;
    encoded = malloc(text_length * 2 + 1);
    if (encoded == NULL) return 0;
    if (!cg_protocol_string_encode(text, encoded, text_length * 2 + 1)) {
        free(encoded);
        return 0;
    }
    encoded_length = strlen(encoded);
    --prefix_length;
    if (prefix_length + encoded_length + 2 >= capacity) {
        free(encoded);
        return 0;
    }
    memcpy(output, prefix, prefix_length);
    memcpy(output + prefix_length, encoded, encoded_length);
    memcpy(output + prefix_length + encoded_length, " \n", 3);
    *length = prefix_length + encoded_length + 2;
    free(encoded);
    return 1;
}

int cg_world_protocol_bank_gold(int32_t object, int32_t gold,
                                char *output, size_t capacity, size_t *length)
{
    char text[32];
    int written = snprintf(text, sizeof(text), "G|%d", (int)gold);

    if (written < 0 || (size_t)written >= sizeof(text)) return 0;
    return cg_world_protocol_window(23, 0, 339, object, text, output, capacity, length);
}

int cg_world_protocol_bank_item_record(int32_t slot, const cg_world_bank_item *item,
                                        char *output, size_t capacity, size_t *length)
{
    char image[16];
    int written;

    if (output == NULL || length == NULL || capacity == 0 || slot < 0) return 0;
    if (item == NULL) written = snprintf(output, capacity, "%d|||||||", (int)(slot % 20));
    else {
        if (item->name == NULL || item->description == NULL) return 0;
        image[0] = '\0';
        if (item->image != -1) snprintf(image, sizeof(image), "%d", (int)item->image);
        written = snprintf(output, capacity, "%d|%s|%d|%d|%s|%s|%d|", (int)(slot % 20),
                            image, (int)item->quantity, (int)item->flags, item->name,
                            item->description, (int)item->description_kind);
    }
    if (written < 0 || (size_t)written >= capacity) return 0;
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_bank_pet_record(int32_t slot, const cg_world_bank_pet *pet,
                                        char *output, size_t capacity, size_t *length)
{
    size_t used;
    size_t i;
    int written;

    if (slot < 0 || output == NULL || capacity == 0 || length == NULL) return 0;
    written = snprintf(output, capacity, "%d|", (int)(slot % 5));
    if (written < 0 || (size_t)written >= capacity) return 0;
    used = (size_t)written;
    if (pet == NULL) {
        if (capacity - used < 36) return 0;
        memset(output + used, '|', 35);
        used += 35;
        output[used] = '\0';
    } else {
        if (pet->name == NULL || pet->base_name == NULL) return 0;
        written = snprintf(output + used, capacity - used, "%s|", pet->name);
        if (written < 0 || (size_t)written >= capacity - used) return 0;
        used += (size_t)written;
        for (i = 0; i < 23; ++i) {
            if (i == 11) {
                written = snprintf(output + used, capacity - used, "%s|", pet->base_name);
                if (written < 0 || (size_t)written >= capacity - used) return 0;
                used += (size_t)written;
            }
            written = snprintf(output + used, capacity - used, "%d|", (int)pet->numbers[i]);
            if (written < 0 || (size_t)written >= capacity - used) return 0;
            used += (size_t)written;
        }
        for (i = 0; i < 10; ++i) {
            if (pet->skills[i] == NULL) return 0;
            written = snprintf(output + used, capacity - used, "%s|", pet->skills[i]);
            if (written < 0 || (size_t)written >= capacity - used) return 0;
            used += (size_t)written;
        }
    }
    *length = used;
    return 1;
}

static int bank_records(char type, int32_t object, const char *const *records, size_t count,
                        char *output, size_t capacity, size_t *length)
{
    char *payload;
    size_t used = type == '\0' ? 0 : 2;
    size_t required = used + 1;
    size_t i;
    int result;

    if ((records == NULL && count != 0) || output == NULL || length == NULL) return 0;
    for (i = 0; i < count; ++i) {
        size_t size;

        if (records[i] == NULL) return 0;
        size = strlen(records[i]);
        if (size == 0 || records[i][size - 1] != '|' || size > SIZE_MAX - required) return 0;
        required += size;
    }
    payload = malloc(required);
    if (payload == NULL) return 0;
    if (type != '\0') {
        payload[0] = type;
        payload[1] = '|';
    }
    for (i = 0; i < count; ++i) {
        size_t size = strlen(records[i]);

        memcpy(payload + used, records[i], size);
        used += size;
    }
    payload[used == 0 ? 0 : used - 1] = '\0';
    result = cg_world_protocol_window(23, 0, 339, object, payload, output, capacity, length);
    free(payload);
    return result;
}

int cg_world_protocol_bank_items(int32_t object, const char *const *records, size_t count,
                                    char *output, size_t capacity, size_t *length)
{
    return bank_records('I', object, records, count, output, capacity, length);
}

int cg_world_protocol_bank_pets(int32_t object, const char *const *records, size_t count,
                                char *output, size_t capacity, size_t *length)
{
    return bank_records('P', object, records, count, output, capacity, length);
}

static int bank_batch_pet_record(const cg_world_bank_batch_pet *pet, char *output, size_t capacity)
{
    size_t used = 0;
    size_t i;
    int written;

    if (pet == NULL) {
        if (capacity < 29) return 0;
        memset(output, '|', 28);
        output[28] = '\0';
        return 1;
    }
    for (i = 0; i < 17; ++i) {
        written = snprintf(output + used, capacity - used, "%d|", (int)pet->numbers[i]);
        if (written < 0 || (size_t)written >= capacity - used) return 0;
        used += (size_t)written;
    }
    if (pet->name == NULL) return 0;
    written = snprintf(output + used, capacity - used, "%s|", pet->name);
    if (written < 0 || (size_t)written >= capacity - used) return 0;
    used += (size_t)written;
    for (i = 0; i < 10; ++i) {
        if (pet->skills[i] == NULL) return 0;
        written = snprintf(output + used, capacity - used, "%s|", pet->skills[i]);
        if (written < 0 || (size_t)written >= capacity - used) return 0;
        used += (size_t)written;
    }
    return 1;
}

static int bank_page(int32_t object, const cg_world_bank_item *const items[20],
                        const cg_world_bank_pet *const pets[5], const cg_world_bank_batch_pet *const batch_pets[5],
                        int32_t gold, char *output, size_t capacity, size_t *length)
{
    char (*storage)[4096];
    const char *records[26];
    size_t i;
    size_t record_length;
    int written;
    int result = 0;

    if (items == NULL || (pets == NULL && batch_pets == NULL) || output == NULL || length == NULL) return 0;
    storage = malloc(26 * sizeof(*storage));
    if (storage == NULL) return 0;
    for (i = 0; i < 20; ++i) {
        if (!cg_world_protocol_bank_item_record((int32_t)i, items[i], storage[i], sizeof(*storage), &record_length)) goto done;
        records[i] = strchr(storage[i], '|') + 1;
    }
    for (i = 0; i < 5; ++i) {
        cg_world_bank_pet view;
        const cg_world_bank_pet *value = NULL;

        if (batch_pets != NULL) {
            if (!bank_batch_pet_record(batch_pets[i], storage[20 + i], sizeof(*storage))) goto done;
            records[20 + i] = storage[20 + i];
            continue;
        }
        if (pets[i] != NULL) {
            view = *pets[i];
            view.numbers[21] = 1;
            view.numbers[22] = 2;
            value = &view;
        }
        if (!cg_world_protocol_bank_pet_record((int32_t)i, value, storage[20 + i], sizeof(*storage), &record_length)) goto done;
        records[20 + i] = strchr(storage[20 + i], '|') + 1;
    }
    written = snprintf(storage[25], sizeof(*storage), "%d|", (int)gold);
    if (written < 0 || (size_t)written >= sizeof(*storage)) goto done;
    records[25] = storage[25];
    result = bank_records(batch_pets == NULL ? 'A' : '\0', object, records, 26, output, capacity, length);

done:
    free(storage);
    return result;
}

int cg_world_protocol_bank_page(int32_t object, const cg_world_bank_item *const items[20],
                                const cg_world_bank_pet *const pets[5], int32_t gold,
                                char *output, size_t capacity, size_t *length)
{
    return bank_page(object, items, pets, NULL, gold, output, capacity, length);
}

int cg_world_protocol_bank_batch_page(int32_t object, const cg_world_bank_item *const items[20],
                                        const cg_world_bank_batch_pet *const pets[5], int32_t gold,
                                        char *output, size_t capacity, size_t *length)
{
    return bank_page(object, items, NULL, pets, gold, output, capacity, length);
}

static int encode_text(const char *header, const char *text, char *output,
                        size_t capacity, size_t *length)
{
    char *encoded;
    size_t input_length;
    size_t encoded_length;
    size_t header_length = strlen(header);

    if (text == NULL || output == NULL || length == NULL) return 0;
    input_length = strlen(text);
    if (input_length > (SIZE_MAX - 8) / 2) return 0;
    encoded = malloc(input_length * 2 + 1);
    if (encoded == NULL) return 0;
    if (!cg_protocol_string_encode(text, encoded, input_length * 2 + 1)) {
        free(encoded);
        return 0;
    }
    encoded_length = strlen(encoded);
    if (encoded_length > SIZE_MAX - header_length - 3 ||
        encoded_length + header_length + 3 >= capacity) {
        free(encoded);
        return 0;
    }
    memcpy(output, header, header_length);
    output[header_length] = ' ';
    memcpy(output + header_length + 1, encoded, encoded_length);
    memcpy(output + header_length + 1 + encoded_length, " \n", 3);
    *length = encoded_length + header_length + 3;
    free(encoded);
    return 1;
}

int cg_world_protocol_lsz(const char *text, char *output, size_t capacity, size_t *length)
{
    return encode_text("lSZ", text, output, capacity, length);
}

int cg_world_protocol_display_pet_injury(int32_t number, int32_t x, int32_t y,
                                        int32_t direction, int injured, char *output,
                                        size_t capacity, size_t *length)
{
    char id[8];
    char record[96];
    int written;

    if (!cg_protocol_integer_encode(number, id, sizeof(id))) return 0;
    written = snprintf(record, sizeof(record), "%s|%d|%d|48|%d|%d", id,
                        (int)x, (int)y, (int)direction, injured != 0);
    if (written < 0 || (size_t)written >= sizeof(record)) return 0;
    return encode_text("NI", record, output, capacity, length);
}

int cg_world_protocol_duel_score(int32_t change, int32_t total, char *output, size_t capacity, size_t *length)
{
    char encoded_change[8];
    char encoded_total[8];
    char text[20];
    int written;

    if (!cg_protocol_integer_encode(change, encoded_change, sizeof(encoded_change)) ||
        !cg_protocol_integer_encode(total, encoded_total, sizeof(encoded_total))) return 0;
    written = snprintf(text, sizeof(text), "%s|%s|", encoded_change, encoded_total);
    if (written < 0 || (size_t)written >= sizeof(text)) return 0;
    return encode_text("hB", text, output, capacity, length);
}

int cg_world_protocol_zd(const char *text, char *output, size_t capacity, size_t *length)
{
    return encode_text("Zd", text, output, capacity, length);
}

int cg_world_protocol_character_effects(int mode, const int32_t effects[3],
                                        const cg_head_gear_table *gear, char *output, size_t capacity,
                                        size_t *length, int32_t *flags)
{
    char pending[96] = {0};
    size_t used = 0;
    int32_t bits = 0;
    size_t i;

    if (effects == NULL || output == NULL || length == NULL || flags == NULL ||
        (gear != NULL && gear->count != 0 && gear->entries == NULL)) return 0;
    if (mode != 2) {
        if (effects[0] > 0) {
            int written = snprintf(pending, sizeof(pending), "|%d", (int)effects[0]);

            if (written < 0 || (size_t)written >= sizeof(pending)) return 0;
            used = (size_t)written;
            bits = 1;
        }
    } else {
        for (i = 0; i < 3; ++i) {
            int written;

            if (effects[i] <= 0) continue;
            written = snprintf(pending + used, sizeof(pending) - used, "|%d|%d",
                                    cg_head_gear_category(gear, effects[i]), (int)effects[i]);
            if (written < 0 || (size_t)written >= sizeof(pending) - used) return 0;
            used += (size_t)written;
            bits = 0x11;
        }
        if (sizeof(pending) - used < 4) return 0;
        memcpy(pending + used, "|EF", 4);
        used += 3;
    }
    if (used >= capacity) return 0;
    memcpy(output, pending, used + 1);
    *length = used;
    *flags = bits;
    return 1;
}

int cg_world_protocol_ground_item_record(int32_t number, int32_t x, int32_t y,
                                            int32_t image, int32_t flags, const char *name,
                                            int32_t quantity, char *output,
                                            size_t capacity, size_t *length)
{
    char id[8];
    char record[512];
    int written;

    if (name == NULL || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(number, id, sizeof(id))) return 0;
    written = snprintf(record, sizeof(record), "%s|%d|%d|%d|%d|%s|%d", id,
                            (int)x, (int)y, (int)image, (int)flags, name, (int)quantity);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_ground_gold_record(int32_t number, int32_t x, int32_t y,
                                            int32_t amount, char *output,
                                            size_t capacity, size_t *length)
{
    char id[8];
    char record[64];
    int written;

    if (number < 0 || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(number, id, sizeof(id))) return 0;
    written = snprintf(record, sizeof(record), "%s|%d|%d|%d", id, (int)x, (int)y, (int)amount);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_objects(const char *const *records, size_t count,
                                char *output, size_t capacity, size_t *length)
{
    char *payload;
    char *encoded;
    size_t used = 0;
    size_t encoded_length;
    size_t i;
    int result = 0;

    if (records == NULL || count == 0 || output == NULL || length == NULL) return 0;
    payload = malloc(57334);
    encoded = malloc(114667);
    if (payload == NULL || encoded == NULL) goto done;
    for (i = 0; i < count; ++i) {
        size_t size;

        if (records[i] == NULL) goto done;
        size = strlen(records[i]);
        if (size >= 512 || size + 1 > 57333 - used) goto done;
        memcpy(payload + used, records[i], size);
        used += size;
        payload[used++] = '\t';
    }
    payload[used - 1] = '\0';
    if (!cg_protocol_string_encode(payload, encoded, 114667)) goto done;
    encoded_length = strlen(encoded);
    if (encoded_length + 6 >= capacity) goto done;
    memcpy(output, "nsY ", 4);
    memcpy(output + 4, encoded, encoded_length);
    memcpy(output + 4 + encoded_length, " \n", 3);
    *length = encoded_length + 6;
    result = 1;

done:
    free(encoded);
    free(payload);
    return result;
}

int cg_world_protocol_walk_record(int32_t number, int32_t x, int32_t y, int32_t direction,
                                    int32_t speed, char *output, size_t capacity, size_t *length)
{
    return cg_world_protocol_parameter_record(number, x, y, 1, direction, speed, output, capacity, length);
}

int cg_world_protocol_parameter_record(int32_t number, int32_t x, int32_t y, int32_t event,
                                        int32_t direction, int32_t value, char *output,
                                        size_t capacity, size_t *length)
{
    char object[8];
    char record[128];
    int written;

    if (number < 0 || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(number, object, sizeof(object))) return 0;
    written = snprintf(record, sizeof(record), "%s|%d|%d|%d|%d|%d", object,
                        (int)x, (int)y, (int)event, (int)direction, (int)value);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_parameters_record(int32_t number, int32_t x, int32_t y, int32_t event,
                                        int32_t direction, const int32_t values[3], char *output,
                                        size_t capacity, size_t *length)
{
    char object[8];
    char record[128];
    int written;

    if (number < 0 || values == NULL || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(number, object, sizeof(object))) return 0;
    written = snprintf(record, sizeof(record), "%s|%d|%d|%d|%d|%d|%d|%d", object,
                        (int)x, (int)y, (int)event, (int)direction,
                        (int)values[0], (int)values[1], (int)values[2]);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_action_record(int32_t number, int32_t x, int32_t y, int32_t event,
                                    int32_t direction, char *output, size_t capacity, size_t *length)
{
    char object[8];
    char record[128];
    int written;

    if (number < 0 || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(number, object, sizeof(object))) return 0;
    written = snprintf(record, sizeof(record), "%s|%d|%d|%d|%d", object,
                        (int)x, (int)y, (int)event, (int)direction);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

static int encode_object_payload(const char *header, const char *payload,
                                    size_t payload_capacity, char *output, size_t capacity, size_t *length)
{
    char *encoded;
    size_t size;
    size_t prefix = strlen(header) + 1;
    size_t encoded_length;
    int result = 0;

    if (payload == NULL || output == NULL || length == NULL) return 0;
    size = strlen(payload);
    if (size == 0 || size >= payload_capacity) return 0;
    encoded = malloc(payload_capacity * 2);
    if (encoded == NULL) return 0;
    if (!cg_protocol_string_encode(payload, encoded, payload_capacity * 2)) goto done;
    encoded_length = strlen(encoded);
    if (encoded_length + prefix + 2 >= capacity) goto done;
    memcpy(output, header, prefix - 1);
    output[prefix - 1] = ' ';
    memcpy(output + prefix, encoded, encoded_length);
    memcpy(output + prefix + encoded_length, " \n", 3);
    *length = encoded_length + prefix + 2;
    result = 1;

done:
    free(encoded);
    return result;
}

int cg_world_protocol_motion_payload(const char *payload, char *output, size_t capacity, size_t *length)
{
    return encode_object_payload("NI", payload, 4096, output, capacity, length);
}

int cg_world_protocol_removal_payload(const char *payload, char *output, size_t capacity, size_t *length)
{
    return encode_object_payload("uSB", payload, 4096, output, capacity, length);
}

int cg_world_protocol_object_payload(const char *payload, char *output, size_t capacity, size_t *length)
{
    return encode_object_payload("nsY", payload, 98304, output, capacity, length);
}

int cg_world_protocol_motions(const char *const *records, size_t count,
                                char *output, size_t capacity, size_t *length)
{
    char *payload;
    size_t used = 0;
    size_t i;
    int result = 0;

    if (records == NULL || count == 0 || output == NULL || length == NULL) return 0;
    payload = malloc(4096);
    if (payload == NULL) return 0;
    for (i = 0; i < count; ++i) {
        size_t size;

        if (records[i] == NULL) goto done;
        size = strlen(records[i]);
        if (size == 0 || size >= 128 || size + 1 > 4096 - used) goto done;
        memcpy(payload + used, records[i], size);
        used += size;
        payload[used++] = ',';
    }
    payload[used - 1] = '\0';
    result = cg_world_protocol_motion_payload(payload, output, capacity, length);

done:
    free(payload);
    return result;
}

int cg_world_protocol_pet_points(int32_t slot, int32_t points, char *output,
                                    size_t capacity, size_t *length)
{
    int32_t fields[2] = {slot, points};

    if (slot < 0 || slot >= 5) return 0;
    return encode_integers("sA", fields, 2, output, capacity, length);
}

int cg_world_protocol_map_name(const char *name, char *output,
                                size_t capacity, size_t *length)
{
    char prepared[256];
    char encoded[513];
    char packet[520];
    size_t used = 0;
    size_t position = 0;
    size_t size;

    if (output == NULL || length == NULL) return 0;
    if (name != NULL) {
        while (name[position] != '\0') {
            unsigned char value = (unsigned char)name[position];
            char escape = value == '\n' ? 'n' : value == ',' ? 'c' :
                            value == '|' ? 'z' : value == '\\' ? 'y' : '\0';
            size_t width = escape != '\0' ? 2 : cg_utf8_next(name + position);

            if (width == 0 || width > sizeof(prepared) - used - 1) break;
            if (value >= 0x80) {
                memcpy(prepared + used, name + position, width);
                used += width;
                position += width;
            } else {
                if (escape != '\0') {
                    prepared[used++] = '\\';
                    prepared[used++] = escape;
                } else {
                    prepared[used++] = (char)value;
                }
                ++position;
            }
        }
    }
    prepared[used] = '\0';
    if (!cg_protocol_string_encode(prepared, encoded, sizeof(encoded))) return 0;
    size = strlen(encoded);
    if (size + 6 >= capacity) return 0;
    memcpy(packet, "TeD ", 4);
    memcpy(packet + 4, encoded, size);
    packet[size + 4] = ' ';
    packet[size + 5] = '\n';
    packet[size + 6] = '\0';
    memcpy(output, packet, size + 7);
    *length = size + 6;
    return 1;
}

int cg_world_protocol_map_checksum(int32_t group, int32_t floor, const cg_map_rectangle *region,
                                    const uint16_t checksums[3], char *output, size_t capacity, size_t *length)
{
    int32_t fields[9];

    if (region == NULL || checksums == NULL || region->x < 0 || region->y < 0 ||
        region->width < 0 || region->height < 0 || region->x > INT32_MAX - region->width ||
        region->y > INT32_MAX - region->height) return 0;
    fields[0] = group;
    fields[1] = floor;
    fields[2] = region->x;
    fields[3] = region->y;
    fields[4] = region->x + region->width;
    fields[5] = region->y + region->height;
    fields[6] = checksums[0];
    fields[7] = checksums[1];
    fields[8] = checksums[2];
    return encode_integers("jmb", fields, 9, output, capacity, length);
}

int cg_world_protocol_map_region(int32_t group, int32_t floor,
                                const cg_map_rectangle *region,
                                const uint16_t *tiles, const uint16_t *objects,
                                const uint16_t *information, size_t information_count, char *output,
                                size_t capacity, size_t *length)
{
    const uint16_t *layers[3] = {tiles, objects, information};
    int32_t fields[6];
    char header[128];
    char *packet;
    size_t used;
    size_t count;
    size_t layer;

    if (output == NULL || length == NULL || region == NULL || group < 0 || group >= 6 ||
        floor < 0 || region->x < 0 || region->y < 0 || region->width < 0 ||
        region->height < 0 || region->width > 45 || region->height > 45 ||
        region->x > INT_MAX - region->width || region->y > INT_MAX - region->height) return 0;
    count = (size_t)region->width * (size_t)region->height;
    if (information_count > count || (information_count != 0 && information == NULL) ||
        (count != 0 && (tiles == NULL || objects == NULL))) return 0;
    fields[0] = group;
    fields[1] = floor;
    fields[2] = region->x;
    fields[3] = region->y;
    fields[4] = region->x + region->width;
    fields[5] = region->y + region->height;
    if (!encode_integers("aBS", fields, 6, header, sizeof(header), &used)) return 0;
    --used;
    packet = malloc(used + count * 12 + 3);
    if (packet == NULL) return 0;
    memcpy(packet, header, used);
    if (count != 0) {
        for (layer = 0; layer < 3; ++layer) {
            size_t i;
            size_t layer_count = layer == 2 ? information_count : count;

            for (i = 0; i < layer_count; ++i) {
                if (layer == 0 || layers[layer][i] != 0) {
                    char number[8];
                    size_t size;

                    if (!cg_protocol_integer_encode(layers[layer][i], number, sizeof(number))) {
                        free(packet);
                        return 0;
                    }
                    size = strlen(number);
                    memcpy(packet + used, number, size);
                    used += size;
                }
                if (i + 1 < layer_count) packet[used++] = ',';
            }
            if (layer < 2) packet[used++] = '|';
        }
    }
    packet[used++] = ' ';
    packet[used++] = '\n';
    packet[used] = '\0';
    if (used >= capacity) {
        free(packet);
        return 0;
    }
    memcpy(output, packet, used + 1);
    *length = used;
    free(packet);
    return 1;
}

static int append_status_number(char *payload, size_t capacity, size_t *used, int32_t value)
{
    int size = snprintf(payload + *used, capacity - *used, "%d|", (int)value);

    if (size < 0 || (size_t)size >= capacity - *used) return 0;
    *used += (size_t)size;
    return 1;
}

static int encode_status(const char *header, const char *payload, char *output,
                            size_t capacity, size_t *length)
{
    char encoded[1025];
    char packet[1032];
    size_t prefix = strlen(header);
    size_t size;
    size_t needed;

    if (!cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    size = strlen(encoded);
    needed = prefix + size + 3;
    if (needed >= capacity || needed >= sizeof(packet)) return 0;
    memcpy(packet, header, prefix);
    packet[prefix] = ' ';
    memcpy(packet + prefix + 1, encoded, size);
    packet[needed - 2] = ' ';
    packet[needed - 1] = '\n';
    packet[needed] = '\0';
    memcpy(output, packet, needed + 1);
    *length = needed;
    return 1;
}

int cg_world_protocol_character_status(const cg_world_character_status *status,
                                        int32_t mask, int mode, char *output,
                                        size_t capacity, size_t *length)
{
    char payload[512];
    char number[8];
    const char *texts[2];
    size_t used;
    size_t size;
    size_t i;

    if (status == NULL || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(mask == -1 ? 1 : mask, number, sizeof(number))) return 0;
    used = strlen(number);
    memcpy(payload, number, used);
    payload[used++] = '|';
    payload[used] = '\0';
    for (i = 0; i < 28; ++i) {
        int32_t value;

        if (((uint32_t)mask & (1u << (i + 1))) == 0) continue;
        value = status->numbers[i];
        if (i >= 4 && i <= 8) value /= 100;
        else if (i >= 22 && i <= 25 && value < 0) value = 0;
        if (!append_status_number(payload, sizeof(payload), &used, value)) return 0;
    }
    texts[0] = status->name;
    texts[1] = status->own_title;
    for (i = 0; i < 2; ++i) {
        const char *end;

        if (((uint32_t)mask & (1u << (i + 29))) == 0) continue;
        end = memchr(texts[i], '\0', 32);
        if (end == NULL) return 0;
        size = (size_t)(end - texts[i]);
        if (size + 1 >= sizeof(payload) - used) return 0;
        memcpy(payload + used, texts[i], size);
        used += size;
        payload[used++] = '|';
        payload[used] = '\0';
    }
    if (mode == 2 && ((uint32_t)mask & (1u << 27)) != 0 &&
        !append_status_number(payload, sizeof(payload), &used, status->extra)) return 0;
    return encode_status("aPc", payload, output, capacity, length);
}

int cg_world_protocol_character_details(const cg_world_character_details *details,
                                        int32_t mask, char *output,
                                        size_t capacity, size_t *length)
{
    /* Native UU groups stop at the first unset bit within each group. */
    static const uint32_t required[18] = {
        0x2, 0x6, 0xe, 0x10, 0x30, 0x70, 0xf0, 0x1f0, 0x3f0,
        0x7f0, 0x800, 0x1000, 0x3000, 0x4000, 0xc000, 0x10000, 0x20000, 0x40000
    };
    char payload[512];
    char number[8];
    size_t used;
    size_t i;

    if (details == NULL || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(mask == -1 ? 1 : mask, number, sizeof(number))) return 0;
    used = strlen(number);
    memcpy(payload, number, used);
    payload[used++] = '|';
    payload[used] = '\0';
    for (i = 0; i < 18; ++i) {
        if (((uint32_t)mask & required[i]) == required[i] &&
            !append_status_number(payload, sizeof(payload), &used, details->numbers[i])) return 0;
    }
    if (((uint32_t)mask & 0x60000u) == 0x60000u) {
        for (i = 0; i < 6; ++i) {
            if (!append_status_number(payload, sizeof(payload), &used, details->extra[i])) return 0;
        }
    }
    return encode_status("UU", payload, output, capacity, length);
}

int cg_world_protocol_skill(int32_t slot, const cg_world_skill_level *levels,
                            size_t count, char *output, size_t capacity, size_t *length)
{
    char payload[4096] = {0};
    char encoded[8193];
    char number[8];
    char packet[8216];
    size_t used = 0;
    size_t i;
    int written;

    if ((count != 0 && levels == NULL) || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(slot, number, sizeof(number))) return 0;
    for (i = 0; i < count; ++i) {
        const cg_world_skill_level *level = levels + i;

        if (memchr(level->name, '\0', sizeof(level->name)) == NULL ||
            memchr(level->description, '\0', sizeof(level->description)) == NULL) return 0;
        written = snprintf(payload + used, sizeof(payload) - used,
                            "%s|%s|%d|%d|%d|%d|", level->name, level->description,
                            (int)level->numbers[0], (int)level->numbers[1],
                            (int)level->numbers[2], (int)level->numbers[3]);
        if (written < 0 || (size_t)written > 4094 - used) return 0;
        used += (size_t)written;
    }
    if (!cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "Rspn %s %s \n", number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_inventory(const char *const *records, size_t count,
                                char *output, size_t capacity, size_t *length)
{
    char *payload;
    char *encoded;
    char *packet;
    size_t used = 0;
    size_t i;
    int written;
    int result = 0;

    if (records == NULL || count == 0 || output == NULL || length == NULL) return 0;
    payload = malloc(16384);
    encoded = malloc(32769);
    packet = malloc(32776);
    if (payload == NULL || encoded == NULL || packet == NULL) goto done;
    for (i = 0; i < count; ++i) {
        size_t size;

        if (records[i] == NULL) goto done;
        size = strlen(records[i]);
        if (size >= 512 || size + 1 > 16382 - used) goto done;
        memcpy(payload + used, records[i], size);
        used += size;
        payload[used++] = '|';
    }
    payload[used - 1] = '\0';
    if (!cg_protocol_string_encode(payload, encoded, 32769)) goto done;
    written = snprintf(packet, 32776, "rU %s \n", encoded);
    if (written < 0 || written >= 32776 || (size_t)written >= capacity) goto done;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    result = 1;

done:
    free(packet);
    free(encoded);
    free(payload);
    return result;
}

int cg_world_protocol_pet_inventory(int pet_slot, const char *record,
                                    char *output, size_t capacity, size_t *length)
{
    char number[8];
    char encoded[1025];
    char packet[1048];
    int written;

    if (pet_slot < 0 || pet_slot >= 5 || record == NULL || output == NULL || length == NULL ||
        strlen(record) >= 512 || !cg_protocol_integer_encode(pet_slot, number, sizeof(number)) ||
        !cg_protocol_string_encode(record, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "iKe %s %s \n", number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_skill_summary(const cg_world_skill_summary *skills, size_t count,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[4096];
    char encoded[8193];
    char packet[8216];
    size_t used = 0;
    size_t i;
    int written;

    if (skills == NULL || count == 0 || output == NULL || length == NULL) return 0;
    for (i = 0; i < count; ++i) {
        const cg_world_skill_summary *skill = skills + i;
        char entry[256];

        if (skill->present) {
            if (memchr(skill->name, '\0', sizeof(skill->name)) == NULL) return 0;
            written = snprintf(entry, sizeof(entry), "%d|%d|%s|%d|%d|%d|%d|%d|%d|%d|%d|",
                                (int)skill->slot, (int)skill->id, skill->name,
                                (int)skill->numbers[0], (int)skill->numbers[1],
                                (int)skill->numbers[2], (int)skill->numbers[3],
                                (int)skill->numbers[4], (int)skill->numbers[5],
                                (int)skill->numbers[6], (int)skill->numbers[7]);
        } else written = snprintf(entry, sizeof(entry), "%d|||||||||||", (int)skill->slot);
        if (written < 0 || (size_t)written >= sizeof(entry) || (size_t)written > 4094 - used) return 0;
        memcpy(payload + used, entry, (size_t)written);
        used += (size_t)written;
    }
    payload[used] = '\0';
    if (!cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "cNE %s \n", encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_pet_status_payload(const cg_world_pet_status *status, int32_t mask,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[512];
    char number[8];
    uint32_t bits = (uint32_t)mask;
    size_t used;
    unsigned bit;

    if (output == NULL || length == NULL) return 0;
    if (status == NULL) {
        memcpy(payload, "0", 2);
    } else {
        if (!cg_protocol_integer_encode(mask == -1 ? 1 : mask, number, sizeof(number))) return 0;
        used = strlen(number);
        memcpy(payload, number, used);
        payload[used++] = '|';
        payload[used] = '\0';
        for (bit = 1; bit <= 25; ++bit) {
            int32_t value;

            if ((bits & (1u << bit)) == 0) continue;
            if (bit == 8 && (bits & 0xc0u) != 0 && (bits & 0xc0u) != 0xc0u) continue;
            if (bit == 9 && (bits & 0xc0u) != 0 && (bits & 0x1c0u) != 0x1c0u) continue;
            if (bit == 20 && (bits & 0xe0000u) != 0 && (bits & 0xe0000u) != 0xe0000u) continue;
            if (bit == 21 && (bits & 0x1e0000u) != 0 && (bits & 0x1e0000u) != 0x1e0000u) continue;
            if (bit == 22 || bit == 23) {
                const char *text = bit == 22 ? status->name : status->own_title;
                const char *end = memchr(text, '\0', 32);
                size_t size;

                if (end == NULL) return 0;
                size = (size_t)(end - text);
                if (size + 1 >= sizeof(payload) - used) return 0;
                memcpy(payload + used, text, size);
                used += size;
                payload[used++] = '|';
                payload[used] = '\0';
                continue;
            }
            value = status->numbers[bit <= 21 ? bit - 1 : bit - 3];
            if (bit >= 16 && bit <= 19 && value < 0) value = 0;
            if (!append_status_number(payload, sizeof(payload), &used, value)) return 0;
        }
    }
    used = strlen(payload);
    if (used >= capacity) return 0;
    memcpy(output, payload, used + 1);
    *length = used;
    return 1;
}

int cg_world_protocol_pet_status(int32_t slot, const cg_world_pet_status *status, int32_t mask,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[512];
    char encoded[1025];
    char packet[1048];
    char slot_number[8];
    size_t payload_length;
    int written;

    if (slot < -1 || slot >= 5 || (slot == -1 && status != NULL) || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(slot, slot_number, sizeof(slot_number)) ||
        !cg_world_protocol_pet_status_payload(status, mask, payload, sizeof(payload), &payload_length) ||
        !cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "IsSy %s %s \n", slot_number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_pet_details_payload(const cg_world_pet_details *details, int32_t mask,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[512];
    char number[8];
    size_t used;
    unsigned bit;

    if (output == NULL || length == NULL) return 0;
    if (details == NULL) {
        memcpy(payload, "0", 2);
    } else {
        if (!cg_protocol_integer_encode(mask == -1 ? 1 : mask, number, sizeof(number))) return 0;
        used = strlen(number);
        memcpy(payload, number, used);
        payload[used++] = '|';
        payload[used] = '\0';
        for (bit = 1; bit <= 19; ++bit) {
            int32_t value;

            if (((uint32_t)mask & (1u << bit)) == 0) continue;
            value = details->numbers[bit - 1];
            if (bit <= 5) value /= 100;
            if (!append_status_number(payload, sizeof(payload), &used, value)) return 0;
        }
    }
    used = strlen(payload);
    if (used >= capacity) return 0;
    memcpy(output, payload, used + 1);
    *length = used;
    return 1;
}

int cg_world_protocol_pet_details(int32_t slot, const cg_world_pet_details *details, int32_t mask,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[512];
    char encoded[1025];
    char packet[1048];
    char slot_number[8];
    size_t payload_length;
    int written;

    if (slot < 0 || slot >= 5 || output == NULL || length == NULL ||
        !cg_protocol_integer_encode(slot, slot_number, sizeof(slot_number)) ||
        !cg_world_protocol_pet_details_payload(details, mask, payload, sizeof(payload), &payload_length) ||
        !cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "AU %s %s \n", slot_number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_pet_skills(int32_t slot, const cg_world_pet_skill *skills, size_t count,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[4096];
    char encoded[8193];
    char packet[8216];
    char number[8];
    size_t used = 0;
    size_t i;
    int written;

    if (slot < 0 || slot >= 5 || skills == NULL || count == 0 || count > 10 ||
        output == NULL || length == NULL ||
        !cg_protocol_integer_encode(slot, number, sizeof(number))) return 0;
    for (i = 0; i < count; ++i) {
        const cg_world_pet_skill *skill = skills + i;
        char entry[1024];

        if (skill->name == NULL || skill->description == NULL) return 0;
        written = snprintf(entry, sizeof(entry), "%d|%d|%s|%s|%d|%d|%d|%d|",
                            (int)skill->slot, (int)skill->id, skill->name, skill->description,
                            (int)skill->numbers[0], (int)skill->numbers[1],
                            (int)skill->numbers[2], (int)skill->numbers[3]);
        if (written < 0 || (size_t)written >= sizeof(entry) || (size_t)written > 4094 - used) return 0;
        memcpy(payload + used, entry, (size_t)written);
        used += (size_t)written;
    }
    payload[used] = '\0';
    if (!cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "OBee %s %s \n", number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

static int prepare_inventory_text(const char *text, char *output, size_t capacity)
{
    size_t used = 0;
    size_t position = 0;

    if (text != NULL) {
        while (text[position] != '\0') {
            unsigned char value = (unsigned char)text[position];
            char escape = value == '\n' ? 'n' : value == ',' ? 'c' :
                            value == '|' ? 'z' : value == '\\' ? 'y' : '\0';
            size_t width = escape != '\0' ? 2 : cg_utf8_next(text + position);

            if (width == 0 || width > capacity - used - 1) break;
            if (value >= 0x80) {
                memcpy(output + used, text + position, width);
                used += width;
                position += width;
            } else {
                if (escape != '\0') {
                    output[used++] = '\\';
                    output[used++] = escape;
                } else output[used++] = (char)value;
                ++position;
            }
        }
    }
    output[used] = '\0';
    return 1;
}

int cg_world_protocol_map_event_reply(int32_t sequence, int success,
                                        char *output, size_t capacity, size_t *length)
{
    int32_t fields[2] = {sequence, success != 0};

    return encode_integers("EZ", fields, 2, output, capacity, length);
}

int cg_world_protocol_shop_buy_record_optional(const char *name, const int32_t *image, const int32_t *price,
                                        const char *description, int allowed, int32_t stack,
                                        char *output, size_t capacity, size_t *length)
{
    char item_name[64];
    char effects[1024];
    char picture[16] = "";
    char cost[16] = "";
    int written;

    if (output == NULL || length == NULL ||
        !prepare_inventory_text(name, item_name, sizeof(item_name)) ||
        !prepare_inventory_text(description, effects, sizeof(effects))) return 0;
    if (image != NULL) snprintf(picture, sizeof(picture), "%d", (int)*image);
    if (price != NULL) snprintf(cost, sizeof(cost), "%d", (int)*price);
    written = snprintf(output, capacity, "%s|%s|%s|%s|%d|%d|",
                        item_name, picture, cost, effects, allowed != 0, (int)stack);
    if (written < 0 || (size_t)written >= capacity) return 0;
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_shop_buy_record(const char *name, int32_t image, int32_t price,
                                        const char *description, int allowed, int32_t stack,
                                        char *output, size_t capacity, size_t *length)
{
    return cg_world_protocol_shop_buy_record_optional(name, &image, &price, description, allowed,
                                                        stack, output, capacity, length);
}

int cg_world_protocol_shop_sell_record_optional_price(int32_t slot, const cg_world_bank_item *item,
                                        const int32_t *price, const char *description,
                                        int32_t available, int32_t unit,
                                        char *output, size_t capacity, size_t *length)
{
    char name[64];
    char label[64];
    char effects[1024];
    char cost[16] = "";
    char image[16] = "";
    int written;

    if (item == NULL || output == NULL || length == NULL ||
        !prepare_inventory_text(item->name, name, sizeof(name)) ||
        !prepare_inventory_text(item->description, label, sizeof(label)) ||
        !prepare_inventory_text(description, effects, sizeof(effects))) return 0;
    if (price != NULL) snprintf(cost, sizeof(cost), "%d", (int)*price);
    if (item->image != -1) snprintf(image, sizeof(image), "%d", (int)item->image);
    written = snprintf(output, capacity, "%s|%d|%s|%s|%d|%d|%s|%s|%d|%d|",
                        name, (int)item->quantity,
                        image, cost, (int)slot, (int)item->flags,
                        label, effects, (int)available, (int)unit);
    if (written < 0 || (size_t)written >= capacity) return 0;
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_shop_sell_record(int32_t slot, const cg_world_bank_item *item,
                                        int32_t price, const char *description,
                                        int32_t available, int32_t unit,
                                        char *output, size_t capacity, size_t *length)
{
    cg_world_bank_item view;

    if (item == NULL) return 0;
    view = *item;
    if (view.quantity <= 0) view.quantity = 1;
    return cg_world_protocol_shop_sell_record_optional_price(slot, &view, &price, description,
                                                              available, unit, output, capacity, length);
}

int cg_world_protocol_trade_status(int32_t status, char *output, size_t capacity, size_t *length)
{
    return encode_integers("We", &status, 1, output, capacity, length);
}

int cg_world_protocol_trade_gold(int32_t gold, char *output, size_t capacity, size_t *length)
{
    return encode_integers("hJq", &gold, 1, output, capacity, length);
}

int cg_world_protocol_trade_items(const char *payload, char *output, size_t capacity, size_t *length)
{
    return encode_object_payload("nUbJ", payload, 32768, output, capacity, length);
}

int cg_world_protocol_trade_pet_record(const cg_world_trade_pet *pet,
                                        char *output, size_t capacity, size_t *length)
{
    size_t used;
    size_t i;
    int written;

    if (pet == NULL || pet->name == NULL || pet->base_name == NULL || output == NULL || length == NULL) return 0;
    written = snprintf(output, capacity, "%s|", pet->name);
    if (written < 0 || (size_t)written >= capacity) return 0;
    used = (size_t)written;
    for (i = 0; i < 21; ++i) {
        if (i == 11) {
            written = snprintf(output + used, capacity - used, "%s|", pet->base_name);
            if (written < 0 || (size_t)written >= capacity - used) return 0;
            used += (size_t)written;
        }
        written = snprintf(output + used, capacity - used, "%d|", (int)pet->numbers[i]);
        if (written < 0 || (size_t)written >= capacity - used) return 0;
        used += (size_t)written;
    }
    *length = used;
    return 1;
}

int cg_world_protocol_trade_pet(int32_t index, const char *payload, int skills,
                                char *output, size_t capacity, size_t *length)
{
    char number[8];
    char header[16];
    int written;

    if (!cg_protocol_integer_encode(index, number, sizeof(number))) return 0;
    written = snprintf(header, sizeof(header), "%s %s", skills ? "Yq" : "RwK", number);
    if (written < 0 || (size_t)written >= sizeof(header)) return 0;
    return encode_object_payload(header, payload, 32768, output, capacity, length);
}

int cg_world_protocol_trade_offer_end(char *output, size_t capacity, size_t *length)
{
    if (output == NULL || length == NULL || capacity <= 5) return 0;
    memcpy(output, "NdM \n", 6);
    *length = 5;
    return 1;
}

int cg_world_protocol_trade_targets(const char *const *names, size_t count,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[2048];
    char encoded[4097];
    size_t used = 0;
    size_t i;
    size_t size;

    if (names == NULL || count == 0 || count > 10 || output == NULL || length == NULL) return 0;
    for (i = 0; i < count; ++i) {
        char prepared[128];

        if (names[i] == NULL || strlen(names[i]) >= 32 ||
            !prepare_inventory_text(names[i], prepared, sizeof(prepared))) return 0;
        size = strlen(prepared);
        if (size + 1 >= sizeof(payload) - used) return 0;
        memcpy(payload + used, prepared, size);
        used += size;
        payload[used++] = '|';
    }
    payload[used] = '\0';
    if (!cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    size = strlen(encoded);
    if (size + 6 >= capacity) return 0;
    memcpy(output, "Cxo ", 4);
    memcpy(output + 4, encoded, size);
    memcpy(output + 4 + size, " \n", 3);
    *length = size + 6;
    return 1;
}

int cg_world_protocol_trade_request(const char *name, int32_t level,
                                    char *output, size_t capacity, size_t *length)
{
    char prepared[64];
    char encoded[129];
    char number[8];
    char packet[160];
    int written;

    if (name == NULL || strlen(name) >= 32 || output == NULL || length == NULL ||
        !prepare_inventory_text(name, prepared, sizeof(prepared)) ||
        !cg_protocol_string_encode(prepared, encoded, sizeof(encoded)) ||
        !cg_protocol_integer_encode(level, number, sizeof(number))) return 0;
    written = snprintf(packet, sizeof(packet), "ms %s %s \n", encoded, number);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_target_name_record(const char *name, int non_player,
                                            char *output, size_t capacity, size_t *length)
{
    char encoded[128];
    char record[256];
    int written;

    if (output == NULL || length == NULL || !prepare_inventory_text(name, encoded, sizeof(encoded))) return 0;
    written = snprintf(record, sizeof(record), "%s|%d|", encoded, non_player != 0);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_target_status_record(const char *name, const int32_t values[6],
                                            char *output, size_t capacity, size_t *length)
{
    char encoded[128];
    char record[512];
    int written;

    if (values == NULL || output == NULL || length == NULL ||
        !prepare_inventory_text(name, encoded, sizeof(encoded))) return 0;
    written = snprintf(record, sizeof(record), "%s|%d|%d|%d|%d|%d|%d|", encoded,
                        (int)values[0], (int)values[1], (int)values[2],
                        (int)values[3], (int)values[4], (int)values[5]);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_target_list(const char *payload, int detailed, int mode,
                                    char *output, size_t capacity, size_t *length)
{
    char encoded[4097];
    const char *header = detailed ? (mode == 0 ? "ND" : "nFV") : (mode == 0 ? "ysVc" : "LY");
    size_t prefix = strlen(header);
    size_t size;

    if (payload == NULL || output == NULL || length == NULL || strlen(payload) >= 2048 ||
        !cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    size = strlen(encoded);
    if (prefix + size + 3 >= capacity) return 0;
    memcpy(output, header, prefix);
    output[prefix] = ' ';
    memcpy(output + prefix + 1, encoded, size);
    memcpy(output + prefix + size + 1, " \n", 3);
    *length = prefix + size + 3;
    return 1;
}

int cg_world_protocol_party_result(int32_t action, int32_t success, char *output, size_t capacity, size_t *length)
{
    int32_t fields[2] = {action, success};

    return encode_integers("bNY", fields, 2, output, capacity, length);
}

int cg_world_protocol_party_member(int32_t slot, const int32_t values[5], const char *name,
                                    char *output, size_t capacity, size_t *length)
{
    char record[128] = "0|";
    char encoded[257];
    char number[8];
    char packet[288];
    int written;

    if (slot < 0 || slot > 4 || output == NULL || length == NULL ||
        (values == NULL) != (name == NULL)) return 0;
    if (values != NULL) {
        if (strlen(name) >= 32) return 0;
        written = snprintf(record, sizeof(record), "1|%d|%d|%d|%d|%d|%s|",
                            (int)values[0], (int)values[1], (int)values[2], (int)values[3], (int)values[4], name);
        if (written < 0 || (size_t)written >= sizeof(record)) return 0;
    }
    if (!cg_protocol_integer_encode(slot, number, sizeof(number)) ||
        !cg_protocol_string_encode(record, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "JJQj %s %s \n", number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_party_roster(const int32_t *objects, const int32_t (*values)[4], size_t count,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[640] = "";
    size_t used = 0;
    size_t i;

    if (count > 5 || (count != 0 && (objects == NULL || values == NULL))) return 0;
    for (i = 0; i < count; ++i) {
        char number[8];
        int written;

        if (!cg_protocol_integer_encode(objects[i], number, sizeof(number))) return 0;
        written = snprintf(payload + used, sizeof(payload) - used, "%s|%d|%d|%d|%d|", number,
                            (int)values[i][0], (int)values[i][1], (int)values[i][2], (int)values[i][3]);
        if (written < 0 || (size_t)written >= sizeof(payload) - used) return 0;
        used += (size_t)written;
    }
    return encode_object_payload("TNT", payload, 1024, output, capacity, length);
}

int cg_world_protocol_party_status(int32_t object, const int32_t values[4],
                                    char *output, size_t capacity, size_t *length)
{
    char number[8];
    char payload[128];
    int written;

    if (values == NULL || !cg_protocol_integer_encode(object, number, sizeof(number))) return 0;
    written = snprintf(payload, sizeof(payload), "%s|%d|%d|%d|%d|", number,
                        (int)values[0], (int)values[1], (int)values[2], (int)values[3]);
    if (written < 0 || (size_t)written >= sizeof(payload)) return 0;
    return encode_object_payload("TNT", payload, 1024, output, capacity, length);
}

int cg_world_protocol_character_record(const cg_world_character_object *character,
                                        char *output, size_t capacity, size_t *length)
{
    char number[8];
    char name[256];
    char title[256];
    char combined[256];
    char affiliation[256];
    char record[512];
    int written;

    if (character == NULL || output == NULL || length == NULL || character->kind < 1 ||
        character->kind > 3 || character->number < 0 || character->own_title == NULL ||
        character->guild_name == NULL || character->guild_title == NULL || character->extra == NULL ||
        (character->extra[0] != '\0' && character->extra[0] != '|') ||
        !cg_protocol_integer_encode(character->number, number, sizeof(number)) ||
        !prepare_inventory_text(character->name, name, sizeof(name)) ||
        !prepare_inventory_text(character->title, title, sizeof(title))) return 0;
    written = snprintf(combined, sizeof(combined), "%s|%s|%s", character->own_title,
                            character->guild_name, character->guild_title);
    if (written < 0 || (size_t)written >= sizeof(combined) ||
        !prepare_inventory_text(combined, affiliation, sizeof(affiliation))) return 0;
    written = snprintf(record, sizeof(record),
                        "%d|%s|%d|%d|%d|%d|%d|%d|%s|%s|0|0|%d|%s|0|0|%d%s",
                        (int)character->kind, number, (int)character->x, (int)character->y,
                        (int)character->direction, (int)character->image, (int)character->level,
                        (int)character->name_color, name, affiliation, (int)character->popup_color,
                        title, (int)character->extra_flags, character->extra);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_inventory_record(int32_t slot, const cg_world_inventory_display *display,
                                        char *output, size_t capacity, size_t *length)
{
    char first[1024];
    char second[2048];
    char third[1024];
    char record[512];
    int written;

    if (output == NULL || length == NULL) return 0;
    if (display == NULL) {
        written = snprintf(record, sizeof(record), "%d|||||||||||||", (int)slot);
    } else {
        if (!prepare_inventory_text(display->texts[0], first, sizeof(first)) ||
            !prepare_inventory_text(display->texts[1], second, sizeof(second)) ||
            !prepare_inventory_text(display->texts[2], third, sizeof(third))) return 0;
        written = snprintf(record, sizeof(record),
                            "%d|%s|%d|%s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%s",
                            (int)slot, first, (int)display->numbers[0], second,
                            (int)display->numbers[1], (int)display->numbers[2],
                            (int)display->numbers[3], (int)display->numbers[4],
                            (int)display->numbers[5], (int)display->numbers[6],
                            (int)display->numbers[7], (int)display->numbers[8],
                            (int)display->numbers[9], third);
    }
    if (written < 0) return 0;
    if ((size_t)written >= sizeof(record)) written = (int)sizeof(record) - 1;
    if ((size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_titles(const cg_world_title titles[48], char *output,
                                size_t capacity, size_t *length)
{
    char payload[2048];
    char encoded[4097];
    char packet[4104];
    size_t used = 0;
    size_t i;
    int written;

    if (titles == NULL || output == NULL || length == NULL) return 0;
    for (i = 0; i < 48; ++i) {
        char name[256];
        char entry[256];

        if (titles[i].present) {
            if (memchr(titles[i].name, '\0', sizeof(titles[i].name)) == NULL ||
                !prepare_inventory_text(titles[i].name, name, sizeof(name))) return 0;
            written = snprintf(entry, sizeof(entry), "%s|%d|%d|", name,
                                (int)titles[i].maker, (int)titles[i].id);
        } else written = snprintf(entry, sizeof(entry), "|||");
        if (written < 0 || (size_t)written >= sizeof(entry)) return 0;
        if ((size_t)written > 2046 - used) break;
        memcpy(payload + used, entry, (size_t)written);
        used += (size_t)written;
    }
    payload[used - 1] = '\0';
    if (!cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "Sc %s \n", encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_work_result(int32_t success, int32_t type, const char *details,
                                    char *output, size_t capacity, size_t *length)
{
    int32_t fields[2] = {success, type};
    char prefix[128];
    char *encoded;
    size_t prefix_length;
    size_t text_length;
    size_t encoded_length;

    if (details == NULL || output == NULL || length == NULL ||
        !encode_integers("JgO", fields, 2, prefix, sizeof(prefix), &prefix_length)) return 0;
    text_length = strlen(details);
    if (text_length > (SIZE_MAX - sizeof(prefix) - 3) / 2) return 0;
    encoded = malloc(text_length * 2 + 1);
    if (encoded == NULL) return 0;
    if (!cg_protocol_string_encode(details, encoded, text_length * 2 + 1)) {
        free(encoded);
        return 0;
    }
    encoded_length = strlen(encoded);
    --prefix_length;
    if (prefix_length + encoded_length + 2 >= capacity) {
        free(encoded);
        return 0;
    }
    memcpy(output, prefix, prefix_length);
    memcpy(output + prefix_length, encoded, encoded_length);
    memcpy(output + prefix_length + encoded_length, " \n", 3);
    *length = prefix_length + encoded_length + 2;
    free(encoded);
    return 1;
}

int cg_world_protocol_recipe_record(const cg_world_recipe *recipe,
                                    char *output, size_t capacity, size_t *length)
{
    char name[512];
    char description[512];
    char record[6144];
    size_t used;
    size_t i;
    int written;

    if (recipe == NULL || output == NULL || length == NULL ||
        !prepare_inventory_text(recipe->name, name, sizeof(name)) ||
        !prepare_inventory_text(recipe->description, description, sizeof(description))) return 0;
    written = snprintf(record, 1024, "%d|%d|%d|%s|%s|%d|%d|",
                        (int)recipe->id, (int)recipe->rank, (int)recipe->product, name, description,
                        (int)recipe->cost, (int)recipe->available);
    if (written < 0) return 0;
    used = strlen(record);
    for (i = 0; i < 5; ++i) {
        char material[1024];

        if (!prepare_inventory_text(recipe->material_names[i], name, sizeof(name))) return 0;
        written = snprintf(material, sizeof(material), "%d|%s|%d|",
                            (int)recipe->materials[i], name, (int)recipe->quantities[i]);
        if (written < 0 || strlen(material) > sizeof(record) - used - 1) return 0;
        memcpy(record + used, material, strlen(material) + 1);
        used += strlen(material);
    }
    if (used >= capacity) return 0;
    memcpy(output, record, used + 1);
    *length = used;
    return 1;
}

int cg_world_protocol_recipe_list(int32_t slot, const char *payload,
                                    char *output, size_t capacity, size_t *length)
{
    char number[8];
    size_t prefix;
    size_t used;

    if (payload == NULL || output == NULL || length == NULL || capacity < 16 ||
        !cg_protocol_integer_encode(slot, number, sizeof(number))) return 0;
    prefix = 5 + strlen(number) + 1;
    memcpy(output, "xmgQ ", 5);
    memcpy(output + 5, number, strlen(number));
    output[prefix - 1] = ' ';
    if (!cg_protocol_string_encode(payload, output + prefix, capacity - prefix)) return 0;
    used = prefix + strlen(output + prefix);
    if (capacity - used < 3) return 0;
    memcpy(output + used, " \n", 3);
    *length = used + 2;
    return 1;
}

int cg_world_protocol_recipe_material(const char *name, int32_t quantity,
                                        char *output, size_t capacity, size_t *length)
{
    char prepared[128];
    char record[144];
    int written;

    if (output == NULL || length == NULL || !prepare_inventory_text(name, prepared, sizeof(prepared))) return 0;
    if (quantity < 2) written = snprintf(record, sizeof(record), "%s|", prepared);
    else written = snprintf(record, sizeof(record), "%s%d|", prepared, (int)quantity);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_heard_chat(int32_t object, const char *name, const char *text,
                                    const char *interjection, int group, int32_t color, int32_t mode,
                                    char *output, size_t capacity, size_t *length)
{
    char formatted[256];
    char escaped[256];
    char payload[256];
    int written;

    if (name == NULL || text == NULL || output == NULL || length == NULL) return 0;
    if (interjection == NULL) written = snprintf(formatted, sizeof(formatted), "%s: %s", name, text);
    else written = snprintf(formatted, sizeof(formatted), "%s#:#%s %s", name, interjection, text);
    if (written < 0 || !prepare_inventory_text(formatted, escaped, sizeof(escaped))) return 0;
    written = snprintf(payload, sizeof(payload), group ? "P|[GP]%s" : "P|%s", escaped);
    if (written < 0) return 0;
    return cg_world_protocol_chat(object, payload, color, mode, output, capacity, length);
}

int cg_world_protocol_chat_message(int32_t object, const char *name, const char *text,
                                    const char *interjection, int32_t color, int32_t mode,
                                    char *output, size_t capacity, size_t *length)
{
    char formatted[1024];
    char escaped[2048];
    char payload[2048];
    int microphone = (uint32_t)color - 1000u < 10u;
    int written;

    if (text == NULL || output == NULL || length == NULL) return 0;
    if (name == NULL) written = snprintf(formatted, sizeof(formatted), "%s", text);
    else if (interjection == NULL) written = snprintf(formatted, sizeof(formatted), "%s: %s", name, text);
    else written = snprintf(formatted, sizeof(formatted), "%s#:#%s %s", name, interjection, text);
    if (written < 0 || !prepare_inventory_text(formatted, escaped, sizeof(escaped))) return 0;
    written = snprintf(payload, sizeof(payload), microphone ? "P|[MIC]%s" : "P|%s", escaped);
    if (written < 0) return 0;
    return cg_world_protocol_chat(object, payload, microphone ? color - 1000 : color, mode,
                                    output, capacity, length);
}

int cg_world_protocol_chat(int32_t object, const char *payload, int32_t color, int32_t mode,
                            char *output, size_t capacity, size_t *length)
{
    char first[8];
    char third[8];
    char fourth[8];
    char encoded[4097];
    char packet[4144];
    int written;

    if (payload == NULL || output == NULL || length == NULL || strlen(payload) > 2047 ||
        !cg_protocol_integer_encode(object, first, sizeof(first)) ||
        !cg_protocol_integer_encode(color, third, sizeof(third)) ||
        !cg_protocol_integer_encode(mode, fourth, sizeof(fourth)) ||
        !cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "zdr %s %s %s %s \n", first, encoded, third, fourth);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_bank_pet_error(int32_t object, const char *text,
                                    char *output, size_t capacity, size_t *length)
{
    char escaped[512];
    char payload[1024];

    if (text == NULL || !prepare_inventory_text(text, escaped, sizeof(escaped)) ||
        snprintf(payload, sizeof(payload), "P:|%s", escaped) < 0) return 0;
    return cg_world_protocol_chat(object, payload, 4, 0, output, capacity, length);
}

int cg_world_protocol_profile(const int32_t fields[15], const char *description, const char *name,
                                char *output, size_t capacity, size_t *length)
{
    char *packet;
    const char *texts[2] = {description, name};
    size_t used = 3;
    size_t i;
    int result = 0;

    if (fields == NULL || description == NULL || name == NULL || output == NULL || length == NULL || capacity < 4) return 0;
    packet = malloc(capacity);
    if (packet == NULL) return 0;
    memcpy(packet, "dM ", 3);
    for (i = 0; i < 15; ++i) {
        char number[8];
        size_t size;

        if (!cg_protocol_integer_encode(fields[i], number, sizeof(number))) goto done;
        size = strlen(number);
        if (size + 1 >= capacity - used) goto done;
        memcpy(packet + used, number, size);
        used += size;
        packet[used++] = ' ';
    }
    for (i = 0; i < 2; ++i) {
        if (!cg_protocol_string_encode(texts[i], packet + used, capacity - used)) goto done;
        used += strlen(packet + used);
        if (capacity - used < 2) goto done;
        packet[used++] = ' ';
    }
    if (capacity - used < 2) goto done;
    packet[used++] = '\n';
    packet[used] = '\0';
    memcpy(output, packet, used + 1);
    *length = used;
    result = 1;

done:
    free(packet);
    return result;
}

int cg_world_protocol_profile_registered(int32_t id, char *output, size_t capacity, size_t *length)
{
    return encode_integers("IYo", &id, 1, output, capacity, length);
}

int cg_world_protocol_stall_ended(int32_t result, char *output, size_t capacity, size_t *length)
{
    return encode_integers("KXhH", &result, 1, output, capacity, length);
}

int cg_world_protocol_stall_started(int32_t result, char *output, size_t capacity, size_t *length)
{
    return encode_integers("Tmrx", &result, 1, output, capacity, length);
}

int cg_world_protocol_stall_browse(int32_t result, int32_t object, const char *name,
                                    const char *description, const char *items, const char *pets,
                                    char *output, size_t capacity, size_t *length)
{
    int32_t fields[2] = {result, object};
    const char *texts[4] = {name, description, items, pets};
    char prefix[128];
    char *packet;
    size_t used;
    size_t i;
    int success = 0;

    if (name == NULL || description == NULL || items == NULL || pets == NULL || output == NULL || length == NULL ||
        !encode_integers("ft", fields, 2, prefix, sizeof(prefix), &used)) return 0;
    --used;
    if (used >= capacity) return 0;
    packet = malloc(capacity);
    if (packet == NULL) return 0;
    memcpy(packet, prefix, used);
    for (i = 0; i < 4; ++i) {
        if (!cg_protocol_string_encode(texts[i], packet + used, capacity - used)) goto done;
        used += strlen(packet + used);
        if (capacity - used < 2) goto done;
        packet[used++] = ' ';
    }
    if (capacity - used < 2) goto done;
    packet[used++] = '\n';
    packet[used] = '\0';
    memcpy(output, packet, used + 1);
    *length = used;
    success = 1;

done:
    free(packet);
    return success;
}

int cg_world_protocol_stall_item_record(int32_t price, int32_t slot, const cg_world_inventory_display *display,
                                        char *output, size_t capacity, size_t *length)
{
    char item[512];
    char record[1024];
    size_t item_length;
    int written;

    if (display == NULL || output == NULL || length == NULL || (uint32_t)slot - 8u >= 20u ||
        !cg_world_protocol_inventory_record(slot, display, item, sizeof(item), &item_length)) return 0;
    written = snprintf(record, sizeof(record), "%d|%s|", (int)price, item);
    if (written < 0 || (size_t)written >= sizeof(record) || (size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_stall_pet_record(int32_t price, int32_t slot, const char *status,
                                        const char *details, int32_t field42, const char *const *skills,
                                        size_t skill_count, char *output, size_t capacity, size_t *length)
{
    char skill_text[256] = {0};
    char record[1024];
    size_t used = 0;
    size_t i;
    int written;

    if (status == NULL || details == NULL || output == NULL || length == NULL ||
        (uint32_t)slot >= 5u || skill_count > 10 || (skill_count != 0 && skills == NULL)) return 0;
    for (i = 0; i < skill_count; ++i) {
        char fragment[64];

        if (skills[i] == NULL) return 0;
        written = snprintf(fragment, sizeof(fragment), "%d|%s|", (int)i, skills[i]);
        if (written < 0) return 0;
        written = snprintf(skill_text + used, sizeof(skill_text) - used, "%s", fragment);
        if (written < 0) return 0;
        if ((size_t)written >= sizeof(skill_text) - used) used = sizeof(skill_text) - 1;
        else used += (size_t)written;
    }
    written = snprintf(record, sizeof(record), "%d|%d|%s%s0|2000|5|%d|%02d|%s",
                        (int)price, (int)slot, status, details, (int)field42, (int)skill_count, skill_text);
    if (written < 0) return 0;
    if ((size_t)written >= sizeof(record)) written = (int)sizeof(record) - 1;
    if ((size_t)written >= capacity) return 0;
    memcpy(output, record, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_stall_purchased(int32_t result, char *output, size_t capacity, size_t *length)
{
    return encode_integers("Yx", &result, 1, output, capacity, length);
}

int cg_world_protocol_pet_mail_payload(const int date[5], const char *text, int32_t image,
                                        int32_t level, const char *pet_name, int32_t item_image,
                                        char *output, size_t capacity, size_t *length)
{
    char name[128];
    char payload[2048];
    int written;

    if (date == NULL || text == NULL || pet_name == NULL || output == NULL || length == NULL ||
        !prepare_inventory_text(pet_name, name, sizeof(name))) return 0;
    written = snprintf(payload, sizeof(payload), "%4d/%2d/%02d %2d:%02d|%s|%d|%d|%s|%d",
                        date[0], date[1], date[2], date[3], date[4], text,
                        (int)image, (int)level, name, (int)item_image);
    if (written < 0) return 0;
    if ((size_t)written >= sizeof(payload)) written = (int)sizeof(payload) - 1;
    if ((size_t)written >= capacity) return 0;
    memcpy(output, payload, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_pet_mail(int32_t sender_index, const char *payload, uint32_t flags, int guild,
                                char *output, size_t capacity, size_t *length)
{
    char prefix[128];
    char flag[8];
    char *packet;
    int32_t flag_value;
    size_t used;
    size_t flag_length;
    int success = 0;

    if (payload == NULL || output == NULL || length == NULL ||
        !encode_integers(guild ? "Rll" : "Mhbt", &sender_index, 1, prefix, sizeof(prefix), &used)) return 0;
    if (guild) flags &= 0xffu;
    flag_value = flags <= INT32_MAX ? (int32_t)flags : -1 - (int32_t)(UINT32_MAX - flags);
    if (!cg_protocol_integer_encode(flag_value, flag, sizeof(flag))) return 0;
    --used;
    if (used >= capacity) return 0;
    packet = malloc(capacity);
    if (packet == NULL) return 0;
    memcpy(packet, prefix, used);
    if (!cg_protocol_string_encode(payload, packet + used, capacity - used)) goto done;
    used += strlen(packet + used);
    flag_length = strlen(flag);
    if (capacity - used < flag_length + 4) goto done;
    packet[used++] = ' ';
    memcpy(packet + used, flag, flag_length);
    used += flag_length;
    packet[used++] = ' ';
    packet[used++] = '\n';
    packet[used] = '\0';
    memcpy(output, packet, used + 1);
    *length = used;
    success = 1;

done:
    free(packet);
    return success;
}

int cg_world_protocol_pet_mail_effect(const int32_t fields[7], const char *record,
                                        char *output, size_t capacity, size_t *length)
{
    char prefix[128];
    char *packet;
    size_t used;
    int success = 0;

    if (record == NULL || output == NULL || length == NULL ||
        !encode_integers("lDuJ", fields, 7, prefix, sizeof(prefix), &used)) return 0;
    --used;
    if (used >= capacity) return 0;
    packet = malloc(capacity);
    if (packet == NULL) return 0;
    memcpy(packet, prefix, used);
    if (!cg_protocol_string_encode(record, packet + used, capacity - used)) goto done;
    used += strlen(packet + used);
    if (capacity - used < 3) goto done;
    packet[used++] = ' ';
    packet[used++] = '\n';
    packet[used] = '\0';
    memcpy(output, packet, used + 1);
    *length = used;
    success = 1;

done:
    free(packet);
    return success;
}

int cg_world_protocol_addressbook_payload(const cg_world_addressbook_entry entries[60], int guild,
                                            char *output, size_t capacity, size_t *length)
{
    char payload[7680];
    size_t used = 0;
    size_t book_used = 0;
    size_t i;

    if (entries == NULL || output == NULL || length == NULL) return 0;
    payload[0] = '\0';
    for (i = 0; i < 60; ++i) {
        const cg_world_addressbook_entry *entry = entries + i;
        char name[64];
        char record[544];
        int written;

        if (!entry->present) written = snprintf(record, sizeof(record), "|||||||");
        else {
            if (!prepare_inventory_text(entry->name, name, sizeof(name))) return 0;
            written = snprintf(record, sizeof(record), "%d|%s|%s|%d|%d|%d|%d|",
                                (int)entry->present, name, entry->own_title == NULL ? "" : entry->own_title,
                                (int)entry->sequence, (int)entry->level,
                                (int)entry->online_server, (int)entry->image);
        }
        if (written < 0) return 0;
        if ((size_t)written >= sizeof(record)) written = (int)sizeof(record) - 1;
        if ((size_t)written > 7678 - book_used) break;
        book_used += (size_t)written;
        if (guild) {
            if (!entry->present || entry->guild_name == NULL) {
                written = snprintf(record, sizeof(record), "||");
            } else {
                if (!prepare_inventory_text(entry->guild_name, name, sizeof(name))) return 0;
                written = snprintf(record, sizeof(record), "%s||", name);
            }
            if (written < 0) return 0;
        }
        if ((size_t)written > 7678 - used) break;
        memcpy(payload + used, record, (size_t)written);
        used += (size_t)written;
        payload[used] = '\0';
    }
    if (used != 0 && payload[used - 1] == '|') payload[--used] = '\0';
    if (used >= capacity) return 0;
    memcpy(output, payload, used + 1);
    *length = used;
    return 1;
}

int cg_world_protocol_addressbook(const char *payload, int guild,
                                    char *output, size_t capacity, size_t *length)
{
    return encode_text(guild ? "PhdQ" : "gnxd", payload, output, capacity, length);
}

int cg_world_protocol_addressbook_entry(int32_t slot, const cg_world_addressbook_entry *entry,
                                        int32_t update, char *output, size_t capacity, size_t *length)
{
    char name[64];
    char guild_name[64];
    char guild[256] = "||";
    char record[128] = "|||||||||";
    char encoded[257];
    char number[8];
    char packet[288];
    int written;

    if (slot < 0 || slot > 60 || output == NULL || length == NULL) return 0;
    if (slot != 60 && entry != NULL && entry->present) {
        if (!prepare_inventory_text(entry->name, name, sizeof(name))) return 0;
        if (entry->guild_name != NULL) {
            if (!prepare_inventory_text(entry->guild_name, guild_name, sizeof(guild_name))) return 0;
            written = snprintf(guild, sizeof(guild), "%s|", guild_name);
            if (written < 0) return 0;
        }
        written = snprintf(record, sizeof(record), "%d|%s|%s|%d|%d|%d|%d|%d|%s",
                            (int)entry->present, name, entry->own_title == NULL ? "" : entry->own_title,
                            (int)entry->sequence, (int)entry->level, (int)entry->online_server,
                            (int)entry->image, (int)update, guild);
        if (written < 0) return 0;
    }
    if (!cg_protocol_integer_encode(slot, number, sizeof(number)) ||
        !cg_protocol_string_encode(record, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "vI %s %s \n", number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_guild_removed(int32_t value, int own, char *output, size_t capacity, size_t *length)
{
    return encode_integers(own ? "frQp" : "oRut", &value, 1, output, capacity, length);
}

int cg_world_protocol_guild_status(const cg_world_guild_status *status,
                                    char *output, size_t capacity, size_t *length)
{
    char name[512];
    char room_name[512];
    char monsters[3][512];
    char payload[4096];
    uint32_t bits;
    int32_t permissions;
    size_t i;
    int written;

    if (status == NULL) return cg_world_protocol_guild_absent(output, capacity, length);
    if (status->name == NULL || status->room_name == NULL ||
        !prepare_inventory_text(status->name, name, sizeof(name)) ||
        !prepare_inventory_text(status->room_name, room_name, sizeof(room_name))) return 0;
    for (i = 0; i < 3; ++i) {
        if (!prepare_inventory_text(status->monster_names[i] == NULL ? " " : status->monster_names[i],
                                        monsters[i], sizeof(monsters[i]))) return 0;
    }
    bits = (uint32_t)status->permissions;
    if (status->title_id == 0) bits |= 0x80u;
    permissions = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    written = snprintf(payload, sizeof(payload), "1|%d|%s|%s|%d|%d|%d|%d|%d|%s|%s|%s|%d|",
                        (int)status->guild_id, name, room_name, (int)status->title_id, (int)status->updated_time,
                        (int)status->sort, (int)status->server_number, (int)permissions,
                        monsters[0], monsters[1], monsters[2], (int)status->sequence);
    if (written < 0 || written > 4094) return 0;
    return encode_text("aDn", payload, output, capacity, length);
}

int cg_world_protocol_guild_invite_window(int selection, const char *text,
                                        char *output, size_t capacity, size_t *length)
{
    char prepared[2048];

    if (text == NULL || !prepare_inventory_text(text, prepared, selection ? sizeof(prepared) : 1024)) return 0;
    return cg_world_protocol_window(selection ? 2 : 0, selection ? 2 : 3,
                                    selection ? 388 : 389, -1, prepared, output, capacity, length);
}

int cg_world_protocol_guild_absent(char *output, size_t capacity, size_t *length)
{
    return encode_text("aDn", "2|-1|", output, capacity, length);
}

int cg_world_protocol_guild_roster(const cg_world_addressbook_entry entries[110], const int32_t titles[110],
                                    char *output, size_t capacity, size_t *length)
{
    char payload[14336] = {0};
    size_t used = 0;
    size_t i;

    if (entries == NULL || titles == NULL) return 0;
    for (i = 0; i < 110; ++i) {
        const cg_world_addressbook_entry *entry = entries + i;
        char name[64];
        char combined[96];
        char escaped[128];
        char record[144];
        size_t size;
        int written;

        if (!entry->present || titles[i] == -1) continue;
        if (!prepare_inventory_text(entry->name, name, sizeof(name))) return 0;
        written = snprintf(combined, sizeof(combined), "%s|%s", name, entry->own_title == NULL ? "" : entry->own_title);
        if (written < 0 || !prepare_inventory_text(combined, escaped, sizeof(escaped))) return 0;
        written = snprintf(record, sizeof(record), "1|%d|%s|%d|%d|%d|%d|%d|",
                            (int)entry->sequence, escaped, (int)entry->sequence, (int)entry->level,
                            (int)entry->online_server, (int)entry->image, (int)titles[i]);
        if (written < 0) return 0;
        size = strlen(record);
        if (size > 14334 - used) break;
        memcpy(payload + used, record, size + 1);
        used += size;
    }
    if (used != 0 && payload[used - 1] == '|') payload[--used] = '\0';
    return encode_text("yuD", payload, output, capacity, length);
}

int cg_world_protocol_guild_member(int32_t sequence, const cg_world_addressbook_entry *entry, int32_t title_id,
                                    char *output, size_t capacity, size_t *length)
{
    char name[64];
    char combined[96];
    char escaped[128];
    char record[96];
    char encoded[193];
    char number[8];
    char packet[256];
    int written;

    if (entry == NULL || output == NULL || length == NULL || title_id == -1 ||
        !prepare_inventory_text(entry->name, name, sizeof(name))) return 0;
    written = snprintf(combined, sizeof(combined), "%s|%s", name, entry->own_title == NULL ? "" : entry->own_title);
    if (written < 0 || !prepare_inventory_text(combined, escaped, sizeof(escaped))) return 0;
    written = snprintf(record, sizeof(record), "1|%d|%s|%d|%d|%d|%d|%d|",
                        (int)entry->sequence, escaped, (int)entry->sequence, (int)entry->level,
                        (int)entry->online_server, (int)entry->image, (int)title_id);
    if (written < 0 || !cg_protocol_string_encode(record, encoded, sizeof(encoded)) ||
        !cg_protocol_integer_encode(sequence, number, sizeof(number))) return 0;
    written = snprintf(packet, sizeof(packet), "Kka %s %s \n", number, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_guild_titles(const cg_world_guild_title titles[32], int index,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[4096];
    size_t used;
    int first = index == -1 ? 0 : index;
    int count = index == -1 ? 32 : 1;
    int i;
    int written;

    if (titles == NULL || first < 0 || first >= 32) return 0;
    written = snprintf(payload, sizeof(payload), "%d|", count);
    if (written < 0) return 0;
    used = (size_t)written;
    for (i = first; i < first + count; ++i) {
        const char *name = titles[i].name == NULL ? "" : titles[i].name;
        uint32_t bits = (uint32_t)titles[i].permissions;
        int32_t permissions;
        char record[256];
        size_t size;

        if (i == 0) bits |= 0x80u;
        permissions = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
        if (titles[i].permissions == 0 && name[0] == '\0') written = snprintf(record, sizeof(record), "%d|||", i);
        else written = snprintf(record, sizeof(record), "%d|%d|%s|", i, (int)permissions, name);
        if (written < 0) return 0;
        size = strlen(record);
        if (size > 4094 - used) break;
        memcpy(payload + used, record, size + 1);
        used += size;
    }
    return encode_text("znv", payload, output, capacity, length);
}

int cg_world_protocol_guild_name(const char *name, int room,
                                char *output, size_t capacity, size_t *length)
{
    char escaped[128];
    char record[144];
    int written;

    if (!prepare_inventory_text(name, escaped, sizeof(escaped))) return 0;
    written = snprintf(record, sizeof(record), "%d|%s|", room ? 8 : 4, escaped);
    if (written < 0 || (size_t)written >= sizeof(record)) return 0;
    return encode_text("aDn", record, output, capacity, length);
}

int cg_world_protocol_guild_member_state(int32_t title_id, int32_t updated_time, int32_t permissions, int own,
                                        char *output, size_t capacity, size_t *length)
{
    char mask[8];
    char record[64];
    int written;

    if (!cg_protocol_integer_encode(own ? 0x130 : 0x20, mask, sizeof(mask))) return 0;
    written = own ? snprintf(record, sizeof(record), "%s|%d|%d|%d|", mask, (int)title_id, (int)updated_time, (int)permissions) :
                    snprintf(record, sizeof(record), "%s|%d|", mask, (int)updated_time);
    if (written < 0 || (size_t)written >= sizeof(record)) return 0;
    return encode_text("aDn", record, output, capacity, length);
}

int cg_world_protocol_addressbook_window(const char *text, char *output, size_t capacity, size_t *length)
{
    char prepared[2048];

    if (text == NULL || !prepare_inventory_text(text, prepared, sizeof(prepared))) return 0;
    return cg_world_protocol_window(2, 2, 3, -1, prepared, output, capacity, length);
}

int cg_world_protocol_mail_payload(const int date[5], const char *text,
                                    char *output, size_t capacity, size_t *length)
{
    char payload[2048];
    int written;

    if (date == NULL || text == NULL || output == NULL || length == NULL) return 0;
    written = snprintf(payload, sizeof(payload), "%4d/%2d/%2d %2d:%02d|%s|-1",
                        date[0], date[1], date[2], date[3], date[4], text);
    if (written < 0) return 0;
    if ((size_t)written >= sizeof(payload)) written = (int)sizeof(payload) - 1;
    if ((size_t)written >= capacity) return 0;
    memcpy(output, payload, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_mail(int32_t sender, const char *payload, int32_t flags,
                            char *output, size_t capacity, size_t *length)
{
    char sender_text[8];
    char flag_text[8];
    char encoded[4097];
    char packet[4160];
    int written;

    if (payload == NULL || output == NULL || length == NULL || strlen(payload) >= 2048 ||
        !cg_protocol_integer_encode(sender, sender_text, sizeof(sender_text)) ||
        !cg_protocol_integer_encode(flags, flag_text, sizeof(flag_text)) ||
        !cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "Mhbt %s %s %s \n", sender_text, encoded, flag_text);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_profile_mail_payload(const int date[5], const char *text,
                                            char *output, size_t capacity, size_t *length)
{
    char message[512];
    char payload[2048];
    size_t size;
    int written;

    if (date == NULL || text == NULL || output == NULL || length == NULL) return 0;
    size = strlen(text);
    if (size >= sizeof(message)) {
        size = 0;
        while (size < sizeof(message) - 1) {
            size_t width = cg_utf8_width(text[size]);

            if (width == 0 || width > sizeof(message) - 1 - size) break;
            size += width;
        }
    }
    memcpy(message, text, size);
    message[size] = '\0';
    written = snprintf(payload, sizeof(payload), "%4d/%2d/%2d %2d:%02d|%s|",
                        date[0], date[1], date[2], date[3], date[4], message);
    if (written < 0) return 0;
    if ((size_t)written >= sizeof(payload)) written = (int)sizeof(payload) - 1;
    if ((size_t)written >= capacity) return 0;
    memcpy(output, payload, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_profile_mail(int32_t sender, const char *payload, int32_t flags,
                                    char *output, size_t capacity, size_t *length)
{
    char sender_text[8];
    char flag_text[8];
    char encoded[4097];
    char packet[4160];
    int written;

    if (payload == NULL || output == NULL || length == NULL || strlen(payload) >= 2048 ||
        !cg_protocol_integer_encode(sender, sender_text, sizeof(sender_text)) ||
        !cg_protocol_integer_encode(flags, flag_text, sizeof(flag_text)) ||
        !cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "ow %s %s %s \n", sender_text, encoded, flag_text);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_world_protocol_profile_mail_removed(int32_t sender, const char *name,
                                            char *output, size_t capacity, size_t *length)
{
    char payload[256];
    int written;

    if (name == NULL) return 0;
    written = snprintf(payload, sizeof(payload), "%d|%s", (int)sender, name);
    if (written < 0) return 0;
    return encode_text("cNB", payload, output, capacity, length);
}

int cg_world_protocol_profile_categories(const cg_profile_table *table, int about,
                                            char *output, size_t capacity, size_t *length)
{
    char payload[2048];
    size_t used;
    size_t i;
    int written;

    if (table == NULL || (table->count != 0 && table->entries == NULL)) return 0;
    written = snprintf(payload, sizeof(payload), "%d|", table->version);
    if (written < 0 || (size_t)written >= sizeof(payload)) return 0;
    used = (size_t)written;
    for (i = 0; i < table->count; ++i) {
        const cg_profile_record *entry = table->entries + i;
        char record[256];
        size_t size;

        if (memchr(entry->text, '\0', sizeof(entry->text)) == NULL) return 0;
        written = snprintf(record, sizeof(record), "%d|%d|%s|", entry->fields[0], entry->fields[1], entry->text);
        if (written < 0) return 0;
        size = (size_t)written >= sizeof(record) ? sizeof(record) - 1 : (size_t)written;
        if (size > 2046 - used) break;
        memcpy(payload + used, record, size);
        used += size;
        payload[used] = '\0';
    }
    if (used != 0 && payload[used - 1] == '|') payload[--used] = '\0';
    return encode_text(about ? "IUn" : "eZT", payload, output, capacity, length);
}

int cg_world_protocol_profile_detail(const cg_world_profile_detail *detail,
                                        char *output, size_t capacity, size_t *length)
{
    const char *strings[13] = {NULL};
    int32_t numbers[13] = {0};
    char packet[4096] = "DpSY ";
    size_t used = 5;
    size_t i;

    if (detail == NULL || output == NULL || length == NULL) return 0;
    strings[0] = detail->name;
    numbers[1] = detail->level;
    strings[2] = detail->job;
    strings[3] = detail->own_title;
    strings[4] = detail->guild_name;
    numbers[5] = detail->image;
    numbers[6] = detail->categories[0];
    strings[7] = detail->texts[0];
    numbers[8] = detail->categories[1];
    strings[9] = detail->texts[1];
    numbers[10] = detail->categories[2];
    strings[11] = detail->texts[2];
    strings[12] = detail->description;
    for (i = 0; i < 13; ++i) {
        char field[1025];
        size_t size;

        if (i == 1 || i == 5 || i == 6 || i == 8 || i == 10) {
            if (!cg_protocol_integer_encode(numbers[i], field, sizeof(field))) return 0;
        } else if (strings[i] == NULL || !cg_protocol_string_encode(strings[i], field, sizeof(field))) return 0;
        size = strlen(field);
        if (size > sizeof(packet) - used - 3) return 0;
        memcpy(packet + used, field, size);
        used += size;
        packet[used++] = ' ';
    }
    packet[used++] = '\n';
    packet[used] = '\0';
    if (used >= capacity) return 0;
    memcpy(output, packet, used + 1);
    *length = used;
    return 1;
}

int cg_world_protocol_profile_options(const int32_t fields[4], char *output, size_t capacity, size_t *length)
{
    char payload[256];
    int written;

    if (fields == NULL) return 0;
    written = snprintf(payload, sizeof(payload), "%d|%d|%d|%d",
                        (int)fields[0], (int)fields[1], (int)fields[2], (int)fields[3]);
    if (written < 0 || (size_t)written >= sizeof(payload)) return 0;
    return encode_text("HNP", payload, output, capacity, length);
}
