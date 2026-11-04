#include "battle_output.h"
#include "protocol_fields.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

int cg_battle_output_encode_name(const char *name, char escaped[65])
{
    size_t input = 0;
    size_t used = 0;
    unsigned char value;

    if (name == NULL || escaped == NULL || strlen(name) > 32) return 0;
    while (name[input] != '\0') {
        value = (unsigned char)name[input++];
        if (value >= 0x80) {
            escaped[used++] = (char)value;
            if (name[input] != '\0') escaped[used++] = name[input++];
        } else if (value == '\n' || value == ',' || value == '|' || value == '\\') {
            escaped[used++] = '\\';
            escaped[used++] = value == '\n' ? 'n' : value == ',' ? 'c' : value == '|' ? 'z' : 'y';
        } else escaped[used++] = (char)value;
    }
    escaped[used] = '\0';
    return 1;
}

int cg_battle_output_append_text(cg_battle_output *output, const char *text)
{
    size_t length;

    if (output == NULL || text == NULL || output->data == NULL || output->capacity == 0 ||
        output->used >= output->capacity || output->data[output->used] != '\0') return -1;
    length = strlen(text);
    if (length >= output->capacity - output->used - 1) return 0;
    memcpy(output->data + output->used, text, length + 1);
    output->used += length;
    return 1;
}

int cg_battle_output_append_reward_fragment(cg_battle_output *output, const char *text)
{
    size_t length;
    size_t available;
    size_t copied = 0;

    if (output == NULL || text == NULL || output->data == NULL || output->used >= output->capacity ||
        output->data[output->used] != '\0') return -1;
    length = strlen(text);
    available = output->capacity - output->used - 1;

    if (length <= available) {
        copied = length;
    } else {
        while (copied < available) {
            size_t width = (unsigned char)text[copied] >= 0x80 ? 2 : 1;

            if (width > available - copied) break;
            copied += width;
        }
    }
    memcpy(output->data + output->used, text, copied);
    output->used += copied;
    output->data[output->used] = '\0';
    return 1;
}

int cg_battle_output_reward(cg_battle_output *output, const cg_battle_reward_record records[4],
                                const char *items, const char *skills)
{
    char number[8];
    char record[32];
    int i;

    if (output == NULL || output->data == NULL || output->used >= output->capacity ||
        output->data[output->used] != '\0' || records == NULL || items == NULL || skills == NULL) return -1;
    for (i = 0; i < 4; ++i) {
        if (i == 0 || records[i].experience >= 0) {
            if (!cg_protocol_integer_encode(records[i].experience, number, sizeof(number))) return -1;
            snprintf(record, sizeof(record), "%d|%d|%s", (int)records[i].slot, (int)records[i].level_up, number);
            cg_battle_output_append_reward_fragment(output, record);
        }
        cg_battle_output_append_reward_fragment(output, ",");
    }
    cg_battle_output_append_reward_fragment(output, items);
    cg_battle_output_append_reward_fragment(output, ",");
    cg_battle_output_append_reward_fragment(output, skills);
    return 1;
}

int cg_battle_output_command_request(cg_battle_output *output, int position, uint32_t flags,
                                        uint32_t player_skills, uint32_t pet_skills,
                                        int32_t work_7fc, int mount_slot)
{
    return cg_battle_output_append(output, "P|%X|%X|%X|%X|%X|%X", (unsigned)position,
        (unsigned)flags, (unsigned)player_skills, (unsigned)pet_skills,
        (unsigned)work_7fc, (unsigned)mount_slot);
}

int cg_battle_output_flush(void *context)
{
    cg_battle_output_flush_context *access = context;
    cg_battle_output *source;
    cg_battle_output *transcript;

    if (access == NULL || access->source == NULL || access->transcript == NULL) return 0;
    source = access->source;
    transcript = access->transcript;
    if (source == transcript || source->data == NULL || transcript->data == NULL ||
        source->data == transcript->data || source->used >= source->capacity ||
        transcript->used >= transcript->capacity || source->data[source->used] != '\0' ||
        transcript->data[transcript->used] != '\0' || strlen(source->data) != source->used ||
        strlen(transcript->data) != transcript->used) return 0;
    if (source->used != 0) {
        if (transcript->used >= 0x3fffu || source->used >= 0x3fffu - transcript->used)
            return CG_BATTLE_OUTPUT_TRANSCRIPT_FULL;
        if (source->used >= transcript->capacity - transcript->used) return 0;
        memcpy(transcript->data + transcript->used, source->data, source->used + 1);
        transcript->used += source->used;
    }
    source->used = 0;
    source->data[0] = '\0';
    return 1;
}

int cg_battle_output_sup(cg_battle_output *output, int *positions, size_t capacity, int *count)
{
    int i;

    if (output == NULL || positions == NULL || capacity == 0 || count == NULL ||
        *count < 0 || *count > 20 || (size_t)*count > capacity) return -1;
    if (positions[0] == -1) return 0;
    if (cg_battle_output_append_text(output, "SUP|") < 0) return -1;
    for (i = 0; i < *count; ++i) {
        if (cg_battle_output_append(output, "%X|", (unsigned)positions[i]) < 0) return -1;
        positions[i] = -1;
    }
    *count = 0;
    return cg_battle_output_append_text(output, "FF|") < 0 ? -1 : 1;
}

int cg_battle_output_scene_character(cg_battle_output *output, int head_mode,
                                         const cg_battle_scene_snapshot *snapshot)
{
    char text[256];
    cg_battle_output fragment = {text, sizeof(text), 0, NULL};
    const cg_battle_riding_snapshot *character;

    if (output == NULL || snapshot == NULL || snapshot->character.name == NULL) return -1;
    text[0] = '\0';
    character = &snapshot->character;
    if (cg_battle_output_append(&fragment, "%X|%s|%X|%X|%X|%X|%X|%X|%X|%X|%X|",
            (unsigned)snapshot->position, character->name, (unsigned)character->image,
            (unsigned)snapshot->weapon_image, (unsigned)character->level,
            (unsigned)(character->hp < 0 ? 0 : character->hp), (unsigned)character->maximum_hp,
            (unsigned)(character->fp < 0 ? 0 : character->fp), (unsigned)character->maximum_fp,
            (unsigned)character->flags, (unsigned)snapshot->extra) != 1) return -1;
    if (head_mode == 2) {
        if (cg_battle_output_append(&fragment, "%X|%X|%X|%X|%X|%X|",
                (unsigned)snapshot->head_effects[0], (unsigned)snapshot->head_effects[1],
                (unsigned)snapshot->head_categories[0], (unsigned)snapshot->head_effects[0],
                (unsigned)snapshot->head_effects[2], (unsigned)snapshot->head_categories[1]) != 1) return -1;
    } else if (cg_battle_output_append(&fragment, "%X|", (unsigned)snapshot->head_effects[0]) != 1) return -1;
    return cg_battle_output_append_text(output, text);
}

int cg_battle_output_guardian(cg_battle_output *output, int position, int mode, int player_position,
                                 int32_t sound, int32_t background, const cg_battle_riding_snapshot *snapshot)
{
    if (output == NULL || snapshot == NULL || snapshot->name == NULL ||
        (position != 50 && position != 51) || (mode != 1 && mode != 2)) return -1;
    if (cg_battle_output_append(output, "GMN|m%X|%d|p%X|se%X|bg%X|", (unsigned)position, mode,
            (unsigned)player_position, (unsigned)sound, (unsigned)background) < 0) return -1;
    return cg_battle_output_append(output, "%s|%X|%X|%X|%X|%X|%X|%X|", snapshot->name,
        (unsigned)snapshot->image, (unsigned)snapshot->level,
        (unsigned)(snapshot->hp < 0 ? 0 : snapshot->hp), (unsigned)snapshot->maximum_hp,
        (unsigned)(snapshot->fp < 0 ? 0 : snapshot->fp), (unsigned)snapshot->maximum_fp,
        (unsigned)snapshot->flags) < 0 ? -1 : 1;
}

int cg_battle_output_riding_separation(cg_battle_output *output, int position, int companion_position,
                                         uint32_t flags, const cg_battle_riding_snapshot *rider,
                                         const cg_battle_riding_snapshot *pet)
{
    if (output == NULL || rider == NULL || pet == NULL || rider->name == NULL || pet->name == NULL) return -1;
    if (cg_battle_output_append(output, "a%X|d%X|f%X|", (unsigned)position,
                                   (unsigned)companion_position, (unsigned)flags) < 0 ||
        cg_battle_output_append(output, "%s|%X|%X|%X|%X|%X|%X|%X|%X|", rider->name,
            (unsigned)rider->image, (unsigned)rider->work_8e4, (unsigned)rider->level, (unsigned)rider->hp,
            (unsigned)rider->maximum_hp, (unsigned)rider->fp, (unsigned)rider->maximum_fp, (unsigned)rider->flags) < 0 ||
        cg_battle_output_append(output, "%s|%X|%X|%X|%X|%X|%X|%X|", pet->name,
            (unsigned)pet->image, (unsigned)pet->level, (unsigned)pet->hp, (unsigned)pet->maximum_hp,
            (unsigned)pet->fp, (unsigned)pet->maximum_fp, (unsigned)pet->flags) < 0) return -1;
    return 1;
}

int cg_battle_output_physical_header(cg_battle_output *output, int position, int format,
                                        int tech, int32_t cost, int32_t weather)
{
    int status;

    if (output == NULL) return -1;
    switch (format) {
    case 0:
        status = cg_battle_output_append_text(output, "SKL|s1C84|f0|i49|l1E|pFFFFFFFF|a0|");
        break;
    case 1:
        status = cg_battle_output_append(output, "SKL|s1C84|f0|i49|l1E|pFFFFFFFF|w%X|a%X|",
                                            (unsigned)weather, (unsigned)position);
        break;
    case 2:
        status = cg_battle_output_append(output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|",
                                            (unsigned)tech, (unsigned)cost);
        break;
    case 3:
        status = cg_battle_output_append(output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|a%X|",
                                            (unsigned)tech, (unsigned)cost, (unsigned)position);
        break;
    case 4:
        return 1;
    case 5:
        status = cg_battle_output_append(output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|w%X|",
                                            (unsigned)tech, (unsigned)cost, (unsigned)weather);
        break;
    case 6:
        status = cg_battle_output_append(output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|w%X|a%X|",
                                            (unsigned)tech, (unsigned)cost, (unsigned)weather, (unsigned)position);
        break;
    default:
        return -1;
    }
    return status < 0 ? -1 : 1;
}

int cg_battle_output_append(cg_battle_output *output, const char *format, ...)
{
    char fragment[256];
    va_list arguments;
    int length;

    if (output == NULL || format == NULL || output->data == NULL || output->capacity == 0 ||
        output->used >= output->capacity || output->data[output->used] != '\0') return -1;
    va_start(arguments, format);
    length = vsnprintf(fragment, sizeof(fragment), format, arguments);
    va_end(arguments);
    if (length < 0 || (size_t)length >= sizeof(fragment)) return -1;
    return cg_battle_output_append_text(output, fragment);
}
