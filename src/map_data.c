#include "map_data.h"
#include "dungeon_slot.h"

#include <limits.h>
#include <stdlib.h>

void cg_dungeon_workspace_free(cg_dungeon_workspace *workspace)
{
    if (workspace == NULL) return;
    free(workspace->context.room_kinds);
    free(workspace->rooms);
    free(workspace->links);
    free(workspace->visited);
    free(workspace);
}

cg_map_result cg_dungeon_workspace_create(size_t capacity, cg_dungeon_random *random,
                                            cg_dungeon_mt_random *shuffle_random,
                                            cg_dungeon_workspace **out)
{
    cg_dungeon_workspace *workspace;

    if (out == NULL) return CG_MAP_INVALID_ARGUMENT;
    *out = NULL;
    if (capacity < 20 || capacity > 1019 || random == NULL || random->state == 0 ||
        random->state >= 2147483647u || shuffle_random == NULL || shuffle_random->index > 624) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    workspace = calloc(1, sizeof(*workspace));
    if (workspace == NULL) return CG_MAP_NO_MEMORY;
    workspace->rooms = calloc(capacity, sizeof(*workspace->rooms));
    workspace->links = calloc(capacity, sizeof(*workspace->links));
    workspace->visited = calloc(capacity, sizeof(*workspace->visited));
    workspace->context.room_kinds = calloc(capacity, sizeof(*workspace->context.room_kinds));
    if (workspace->rooms == NULL || workspace->links == NULL || workspace->visited == NULL ||
        workspace->context.room_kinds == NULL) {
        cg_dungeon_workspace_free(workspace);
        return CG_MAP_NO_MEMORY;
    }
    workspace->capacity = capacity;
    workspace->visited_capacity = capacity;
    workspace->context.rooms = workspace->rooms;
    workspace->context.random = random;
    workspace->context.shuffle_random = shuffle_random;
    *out = workspace;
    return CG_MAP_OK;
}

cg_map_result cg_map_data_load(const cg_map_data_paths *paths, size_t tech_area_reserve,
                                size_t npc_reserve,
                                cg_encounter_dungeon_lookup lookup, void *context,
                                cg_map_data **out)
{
    cg_map_data *data;
    cg_map_result result;

    if (paths == NULL || out == NULL || paths->tiles == NULL ||
        paths->dungeon_configs == NULL || paths->main_directory == NULL ||
        paths->material_directory == NULL || paths->encounters == NULL ||
        paths->tech_areas == NULL || paths->borders == NULL || paths->warps == NULL ||
        paths->dungeon_times == NULL || paths->effects == NULL || paths->npcs == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    data = calloc(1, sizeof(*data));
    if (data == NULL) return CG_MAP_NO_MEMORY;
    result = cg_map_tiles_load(paths->tiles, &data->tiles);
    if (result != CG_MAP_OK) goto fail;
    result = cg_dungeon_config_load(paths->dungeon_configs, data->tiles,
                                      &data->dungeon_configs);
    if (result != CG_MAP_OK) goto fail;
    result = cg_map_registry_create(&data->maps);
    if (result != CG_MAP_OK) goto fail;
    result = cg_map_registry_load_directory(data->maps, 0, paths->main_directory, data->tiles);
    if (result != CG_MAP_OK) goto fail;
    result = cg_map_registry_load_directory(data->maps, 4, paths->material_directory, data->tiles);
    if (result != CG_MAP_OK) goto fail;
    result = cg_encounter_file_load_with_dungeons(paths->encounters, &data->encounters,
                                                   lookup, context);
    if (result != CG_MAP_OK) goto fail;
    result = cg_map_registry_bind_encounters(data->maps, 0, data->encounters);
    if (result != CG_MAP_OK) goto fail;
    result = cg_map_registry_bind_encounters(data->maps, 4, data->encounters);
    if (result != CG_MAP_OK) goto fail;
    result = cg_tech_area_load(paths->tech_areas, paths->stored_tech_areas,
                                 tech_area_reserve, &data->tech_areas);
    if (result != CG_MAP_OK) goto fail;
    result = cg_dungeon_border_load(paths->borders, &data->borders);
    if (result != CG_MAP_OK) goto fail;
    result = cg_make_times_load(paths->dungeon_times, &data->dungeon_times);
    if (result != CG_MAP_OK) goto fail;
    result = cg_effect_load(paths->effects, &data->effects);
    if (result != CG_MAP_OK) goto fail;
    result = cg_npc_load(paths->npcs, paths->stored_npcs, npc_reserve,
                           lookup, context, &data->npcs);
    if (result != CG_MAP_OK) goto fail;
    result = cg_map_warps_load(paths->warps, &data->warps);
    if (result != CG_MAP_OK) goto fail;
    *out = data;
    return CG_MAP_OK;

fail:
    cg_map_data_free(data);
    return result;
}

cg_map_result cg_map_data_save_dungeons(const cg_map_data *data, const char *npc_path,
                                         const char *encounter_path, const char *tech_area_path)
{
    cg_map_result result;
    cg_map_result next;

    if (data == NULL || data->npcs == NULL || data->encounters == NULL ||
        data->tech_areas == NULL || npc_path == NULL || encounter_path == NULL ||
        tech_area_path == NULL) return CG_MAP_INVALID_ARGUMENT;
    result = cg_npc_save_dungeons(npc_path, data->npcs);
    next = cg_encounter_file_save_dungeons(encounter_path, data->encounters);
    if (result == CG_MAP_OK) result = next;
    next = cg_tech_area_save_dungeons(tech_area_path, data->tech_areas);
    if (result == CG_MAP_OK) result = next;
    return result;
}

static int generate_queued_dungeon(void *user, const cg_dungeon_config *config)
{
    cg_dungeon_generation_job *job = user;
    cg_dungeon_floor_context *context = &job->workspace->context;
    const unsigned char *name = job->base_name;

    if (name[0] == '\0') name = (const unsigned char *)config->text[0];

    context->map = NULL;
    job->result = cg_map_data_generate_ordinary(job->data, job->slots, job->slot_count,
                      job->entries, job->count, job->boxes, config, job->counter, job->workspace,
                      name, job->debug, job->hooks, job->user, job->now,
                      &job->generated, &job->registered, &job->box_registered);
    return job->generated;
}

cg_map_result cg_map_data_generate_config(cg_dungeon_generation_job *job, int config_id)
{
    const cg_dungeon_config *config;

    if (job == NULL) return CG_MAP_INVALID_ARGUMENT;
    job->result = CG_MAP_INVALID_ARGUMENT;
    job->generated = 0;
    job->registered = 0;
    job->box_registered = 0;
    if (job->data == NULL || job->data->maps == NULL || job->data->dungeon_configs == NULL ||
        (job->data->dungeon_configs->count != 0 && job->data->dungeon_configs->entries == NULL) ||
        job->workspace == NULL || job->slots == NULL || job->entries == NULL ||
        job->boxes == NULL || job->counter == NULL || job->base_name == NULL ||
        job->hooks == NULL) return job->result;
    config = cg_dungeon_config_find(job->data->dungeon_configs, config_id);
    if (config == NULL) {
        job->result = CG_MAP_INVALID_FORMAT;
        job->generated = -1;
        return job->result;
    }
    generate_queued_dungeon(job, config);
    return job->result;
}

int cg_map_data_generate_queued(cg_dungeon_generation_job *job, int *queue, size_t count,
                                  size_t *cursor, int *current_config_id, int other_config_id)
{
    int result;

    if (job == NULL) return -1;
    job->result = CG_MAP_INVALID_ARGUMENT;
    job->generated = 0;
    job->registered = 0;
    job->box_registered = 0;
    if (job->data == NULL || job->data->maps == NULL || job->data->dungeon_configs == NULL ||
        job->workspace == NULL || job->slots == NULL || job->entries == NULL ||
        job->boxes == NULL || job->counter == NULL || job->base_name == NULL ||
        job->hooks == NULL) return -1;
    job->result = CG_MAP_INVALID_FORMAT;
    result = cg_dungeon_queue_process(queue, count, cursor, current_config_id, other_config_id,
                 job->data->dungeon_configs, generate_queued_dungeon, job, &job->generated);
    if (result == 0) job->result = CG_MAP_OK;
    else if (result < 0) job->result = CG_MAP_INVALID_ARGUMENT;
    return result;
}

int cg_map_data_generate_specials(cg_map_data *data, int *slots, size_t slot_count,
                                    cg_dungeon_runtime_entry *entries, size_t count,
                                    int32_t *counter, const cg_dungeon_config *config,
                                    const cg_dungeon_workspace *workspace,
                                    const unsigned char base_name[64], int condition_item,
                                    const cg_message_file *messages,
                                    const cg_dungeon_fixed_npc_hooks *fixed_hooks,
                                    const cg_dungeon_template_npc_hooks *template_hooks,
                                    void *user, int32_t now, cg_dungeon_special_floors *out)
{
    const cg_dungeon_floor_context *context;
    cg_dungeon_special_floors pending = {0};
    int result;

    if (data == NULL || data->maps == NULL || data->encounters == NULL ||
        data->tech_areas == NULL || data->warps == NULL || data->borders == NULL ||
        slots == NULL || entries == NULL || counter == NULL || config == NULL ||
        workspace == NULL || base_name == NULL || out == NULL ||
        slot_count > (size_t)INT_MAX + 1 || workspace->plan.floor_count <= 0 ||
        (data->encounters->count != 0 && data->encounters->entries == NULL) ||
        (data->tech_areas->count != 0 && data->tech_areas->entries == NULL) ||
        !cg_map_warps_valid(data->warps, data->maps)) return -1;
    context = &workspace->context;
    if (context->map == NULL || context->map->id > INT_MAX ||
        cg_map_registry_find(data->maps, 1, (int)context->map->id) != context->map ||
        context->map->dungeon_config_id != config->fields[0] ||
        context->map->sequence != workspace->sequence || context->random == NULL ||
        context->random->state == 0 || context->random->state >= 2147483647u ||
        context->shuffle_random == NULL || context->shuffle_random->index > 624) return -1;
    if (config->fields[94] != 0 &&
        (fixed_hooks == NULL || fixed_hooks->create == NULL || fixed_hooks->destroy == NULL)) return -1;
    if (config->fields[95] > 3 &&
        (template_hooks == NULL || template_hooks->create == NULL ||
         data->encounters->count > UINT16_MAX ||
         (messages != NULL && messages->count != 0 && messages->entries == NULL))) return -1;
    pending.return_position[0] = config->fields[5];
    pending.return_position[1] = config->fields[6];
    pending.return_position[2] = workspace->plan.positions[0];
    pending.return_position[3] = workspace->plan.positions[1];
    *out = pending;
    if (config->fields[95] > 3) {
        cg_dungeon_template selected = {0};

        result = cg_map_data_generate_template(data, slots, slot_count, entries, count,
                     config, context->random, counter, &out->template_sequence,
                     workspace->plan.positions[0], workspace->plan.positions[1], messages,
                     now, template_hooks, user, &selected, &out->template_index,
                     &out->template_registered);
        out->template_position[0] = selected.x;
        out->template_position[1] = selected.y;
        out->template_floor = result == 1 ? (int)out->template_index : -1;
    } else if (config->fields[94] != 0) {
        int floor = config->fields[6];
        int x = workspace->plan.positions[0];
        int y = workspace->plan.positions[1];

        if (config->fields[11] != 0) {
            /* The sample uses field 11 as the fixed return room's destination floor. */
            floor = config->fields[11];
            x = config->fields[13];
            y = config->fields[14];
        }
        result = cg_dungeon_slot_generate_npc_floor(slots, slot_count, data->maps, config,
                     data->encounters, workspace->sequence, workspace->plan.floor_count,
                     base_name, data->warps, floor, x, y, fixed_hooks, user, &out->npc_index);
        if (result != 1 && result != CG_DUNGEON_ENCOUNTER_FALLBACK) return -1;
        out->return_position[0] = 1;
        out->return_position[1] = (int)out->npc_index;
        out->return_position[2] = 2;
        out->return_position[3] = 5;
    }
    if (config->fields[94] == 0) return 1;
    result = cg_dungeon_slot_generate_boss_floor(slots, slot_count, data->maps, config,
                 data->encounters, workspace->sequence, workspace->plan.floor_count,
                 base_name, data->borders, context->shuffle_random, data->warps,
                 (int)context->map->id, context->stairs[2], context->stairs[3], condition_item,
                 fixed_hooks, user, &out->boss_index);
    return result == 1 || result == CG_DUNGEON_ENCOUNTER_FALLBACK ? 1 : -1;
}

cg_map_result cg_map_data_generate_ordinary(cg_map_data *data, int *slots, size_t slot_count,
                                             cg_dungeon_runtime_entry *entries, size_t count,
                                             cg_item_box_runtime *boxes,
                                             const cg_dungeon_config *config, int32_t *counter,
                                             cg_dungeon_workspace *workspace,
                                             const unsigned char base_name[64], int debug,
                                             const cg_dungeon_generation_hooks *hooks,
                                             void *user, int32_t now, int *generated,
                                             int *registered, int *box_registered)
{
    cg_dungeon_floor_context *context;
    cg_dungeon_runtime_table runtime;
    size_t encounter_index;
    int result;

    if (generated == NULL || registered == NULL || box_registered == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    *generated = 0;
    *registered = 0;
    *box_registered = 0;
    if (data == NULL || data->maps == NULL || data->tiles == NULL || data->borders == NULL ||
        data->encounters == NULL || data->tech_areas == NULL || data->warps == NULL ||
        slots == NULL || entries == NULL ||
        slot_count > (size_t)INT_MAX + 1 || boxes == NULL ||
        (boxes->count != 0 && boxes->entries == NULL) || config == NULL || counter == NULL ||
        workspace == NULL ||
        base_name == NULL || hooks == NULL || hooks->position == NULL || hooks->ready == NULL ||
        hooks->specials == NULL || workspace->rooms == NULL || workspace->links == NULL ||
        workspace->visited == NULL || workspace->capacity < 20 || workspace->capacity > 1019 ||
        workspace->visited_capacity < workspace->capacity ||
        (data->encounters->count != 0 && data->encounters->entries == NULL) ||
        (data->tech_areas->count != 0 && data->tech_areas->entries == NULL) ||
        !cg_map_warps_valid(data->warps, data->maps)) return CG_MAP_INVALID_ARGUMENT;
    if (config->fields[94] != 0 &&
        (hooks->fixed_hooks == NULL || hooks->fixed_hooks->create == NULL ||
         hooks->fixed_hooks->destroy == NULL)) return CG_MAP_INVALID_ARGUMENT;
    if (config->fields[95] > 3 &&
        (hooks->template_hooks == NULL || hooks->template_hooks->create == NULL ||
         (hooks->messages != NULL && hooks->messages->count != 0 &&
          hooks->messages->entries == NULL))) return CG_MAP_INVALID_ARGUMENT;
    context = &workspace->context;
    if (context->map != NULL || context->random == NULL || context->random->state == 0 ||
        context->random->state >= 2147483647u || context->shuffle_random == NULL ||
        context->shuffle_random->index > 624 || context->room_kinds == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    workspace->last_index = 0;
    *hooks->specials = (cg_dungeon_special_floors){0};
    runtime.entries = entries;
    runtime.count = count;
    if (!cg_map_registry_lock(data->maps)) return CG_MAP_INVALID_ARGUMENT;
    result = cg_dungeon_sequence_reserve(&runtime, counter, &workspace->sequence);
    cg_map_registry_unlock(data->maps);
    if (result != 1) {
        return CG_MAP_INVALID_FORMAT;
    }
    if (workspace->sequence == -1 ||
        !cg_encounter_file_find_id(data->encounters, config->fields[46], &encounter_index)) {
        return CG_MAP_INVALID_FORMAT;
    }
    context->tiles = data->tiles;
    context->border = data->borders;
    if (!cg_dungeon_config_prepare(config, data->tiles, context->random, data->maps,
                                     hooks->position, user, &workspace->plan)) {
        return CG_MAP_INVALID_FORMAT;
    }
    result = cg_dungeon_slot_generate_ordinary_floors(slots, slot_count, data->maps,
                 config, data->encounters, workspace->sequence, &workspace->plan, context, base_name,
                 data->warps, debug, hooks->ready, user, workspace->rooms, workspace->links,
                 workspace->capacity, workspace->visited, workspace->visited_capacity,
                 &workspace->last_index);
    if (result == 1) {
        int condition_item = hooks->condition_item == NULL ? -1 : *hooks->condition_item;

        result = cg_map_data_generate_specials(data, slots, slot_count, entries, count,
                     counter, config, workspace, base_name, condition_item, hooks->messages,
                     hooks->fixed_hooks, hooks->template_hooks, user, now, hooks->specials);
    }
    if (result == 1 && hooks->complete != NULL && !hooks->complete(user, config, workspace)) result = -1;
    *generated = result;
    return cg_map_data_finish_dungeon(data, entries, count, boxes, config, &workspace->plan,
                                        workspace->sequence, now, result != 1, registered,
                                        box_registered);
}

cg_map_result cg_map_data_schedule(const cg_map_data *data, const struct tm *local_time,
                                    const cg_dungeon_runtime_table *runtime,
                                    int *queue, size_t queue_count, size_t *enqueued)
{
    size_t count = 0;
    size_t i;

    if (data == NULL || data->dungeon_configs == NULL || data->dungeon_times == NULL ||
        local_time == NULL || runtime == NULL || enqueued == NULL ||
        (queue_count != 0 && queue == NULL) ||
        (data->dungeon_configs->count != 0 && data->dungeon_configs->entries == NULL) ||
        (data->dungeon_times->count != 0 && data->dungeon_times->entries == NULL) ||
        (runtime->count != 0 && runtime->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    for (i = 0; i < data->dungeon_configs->count; ++i) {
        if (cg_dungeon_config_schedule(&data->dungeon_configs->entries[i], data->dungeon_times,
                                         local_time, runtime, queue, queue_count)) ++count;
    }
    *enqueued = count;
    return CG_MAP_OK;
}

int cg_map_data_generate_template(cg_map_data *data, int *slots, size_t slot_count,
                                    cg_dungeon_runtime_entry *entries, size_t count,
                                    const cg_dungeon_config *config,
                                    cg_dungeon_random *random, int32_t *counter, int *sequence,
                                    int outside_x, int outside_y, const cg_message_file *messages,
                                    int32_t now, const cg_dungeon_template_npc_hooks *hooks,
                                    void *user, cg_dungeon_template *selected,
                                    size_t *index, int *registered)
{
    cg_dungeon_runtime_table runtime;
    int result;

    if (index == NULL || registered == NULL) return -1;
    *index = 0;
    *registered = 0;
    if (data == NULL || slots == NULL || entries == NULL || config == NULL ||
        random == NULL || selected == NULL || counter == NULL || sequence == NULL ||
        (messages != NULL && messages->count != 0 && messages->entries == NULL) ||
        slot_count > (size_t)INT_MAX + 1) return -1;
    runtime.entries = entries;
    runtime.count = count;
    result = cg_dungeon_slot_generate_template_npc(slots, slot_count, data->maps,
                config, random, data->encounters, data->tech_areas, &runtime, counter, sequence,
                data->warps, outside_x, outside_y, hooks, user, selected, index);
    if (*index != 0) {
        const char *name = cg_message_file_get(messages, 854 + selected->family);

        if (!cg_map_registry_lock(data->maps)) return -1;
        *registered = cg_dungeon_runtime_register_template(entries, count, config,
                          *sequence, outside_x, outside_y, name, now, result != 1);
        cg_map_registry_unlock(data->maps);
    }
    return result;
}

static cg_map_result finish_dungeon(cg_map_data *data,
                                          cg_dungeon_runtime_entry *entries, size_t count,
                                          cg_item_box_runtime *boxes,
                                          const cg_dungeon_config *config,
                                          const cg_dungeon_plan *plan, int sequence,
                                          int32_t now, int failed, int *registered,
                                          int *box_registered)
{
    size_t released;

    if (data == NULL || data->maps == NULL || data->encounters == NULL || entries == NULL || boxes == NULL ||
        config == NULL || plan == NULL || registered == NULL || box_registered == NULL ||
        (boxes->count != 0 && boxes->entries == NULL) ||
        (data->encounters->count != 0 && data->encounters->entries == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    *box_registered = 0;
    if (!cg_map_registry_lock(data->maps)) return CG_MAP_INVALID_ARGUMENT;
    if (!failed && config->fields[51] > 0) {
        *box_registered = cg_item_box_runtime_register(boxes, config->fields[51], sequence);
    }
    *registered = cg_dungeon_runtime_register_result(entries, count, config, plan,
                                                        sequence, now, failed);
    cg_map_registry_unlock(data->maps);
    if (!failed) return CG_MAP_OK;
    return cg_encounter_file_release_sequence(data->encounters, config->fields[0],
                                                sequence, &released);
}

static cg_map_result release_dungeon(cg_map_data *data, int *slots, size_t slot_count,
                                           cg_item_box_runtime *boxes,
                                           cg_dungeon_runtime_entry *entry, size_t *removed)
{
    cg_map_result result;

    if (data == NULL || boxes == NULL || entry == NULL || entry->active == 0 ||
        removed == NULL || (boxes->count != 0 && boxes->entries == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    result = cg_dungeon_slots_destroy(slots, slot_count, data->maps, data->encounters,
                                        data->tech_areas, data->warps, entry->first,
                                        entry->second, removed);
    if (result != CG_MAP_OK) return result;
    cg_item_box_runtime_release(boxes, 1, entry->second);
    entry->active = 0;
    entry->first = 0;
    entry->second = 0;
    entry->fields[0] = 0;
    entry->fields[6] = 0;
    return CG_MAP_OK;
}

static cg_map_result tick_dungeons(cg_map_data *data, int *slots, size_t slot_count,
                                         cg_item_box_runtime *boxes,
                                         cg_dungeon_runtime_entry *entries, size_t count,
                                         int32_t now, const cg_dungeon_lifecycle_hooks *hooks,
                                         void *user, size_t *released)
{
    size_t completed = 0;
    size_t i;

    if (data == NULL || data->maps == NULL || data->encounters == NULL ||
        data->tech_areas == NULL || data->warps == NULL || slots == NULL || boxes == NULL ||
        (boxes->count != 0 && boxes->entries == NULL) ||
        slot_count > (size_t)INT_MAX + 1 || (count != 0 && entries == NULL) ||
        hooks == NULL || hooks->warning == NULL || hooks->evacuate == NULL || released == NULL ||
        data->encounters->base_count > data->encounters->count ||
        (data->encounters->count != 0 && data->encounters->entries == NULL) ||
        (data->encounters->count > data->encounters->base_count && data->encounters->active == NULL) ||
        (data->tech_areas->count != 0 && data->tech_areas->entries == NULL) ||
        !cg_map_warps_valid(data->warps, data->maps)) return CG_MAP_INVALID_ARGUMENT;
    if (!cg_map_registry_dungeon_slots_valid(data->maps, slots, slot_count)) {
        return CG_MAP_INVALID_FORMAT;
    }
    for (i = 0; i < count; ++i) {
        cg_dungeon_runtime_entry snapshot = entries[i];
        unsigned int actions = cg_dungeon_runtime_tick(&snapshot, now);

        if ((actions & CG_DUNGEON_RUNTIME_WARNING) != 0) {
            hooks->warning(user, &entries[i]);
            entries[i].fields[6] |= 1;
        }
        if ((actions & CG_DUNGEON_RUNTIME_EXPIRED) != 0) {
            size_t maps_removed;
            cg_map_result result;

            hooks->evacuate(user, &entries[i]);
            if (hooks->cleanup != NULL && !hooks->cleanup(hooks->cleanup_context, &entries[i])) {
                *released = completed;
                return CG_MAP_INVALID_FORMAT;
            }
            result = cg_map_data_release_dungeon(data, slots, slot_count, boxes, &entries[i],
                                                   &maps_removed);
            if (result != CG_MAP_OK) {
                *released = completed;
                return result;
            }
            ++completed;
        }
    }
    *released = completed;
    return CG_MAP_OK;
}

static int lock_dungeon_state(cg_map_data *data)
{
    if (data == NULL || !cg_map_registry_lock(data->maps)) return 0;
    if (!cg_encounter_file_lock(data->encounters)) {
        cg_map_registry_unlock(data->maps);
        return 0;
    }
    return 1;
}

static void unlock_dungeon_state(cg_map_data *data)
{
    cg_encounter_file_unlock(data->encounters);
    cg_map_registry_unlock(data->maps);
}

cg_map_result cg_map_data_finish_dungeon(cg_map_data *data,
                                          cg_dungeon_runtime_entry *entries, size_t count,
                                          cg_item_box_runtime *boxes,
                                          const cg_dungeon_config *config,
                                          const cg_dungeon_plan *plan, int sequence,
                                          int32_t now, int failed, int *registered,
                                          int *box_registered)
{
    cg_map_result result;

    if (!lock_dungeon_state(data)) return CG_MAP_INVALID_ARGUMENT;
    result = finish_dungeon(data, entries, count, boxes, config, plan, sequence,
                                now, failed, registered, box_registered);
    unlock_dungeon_state(data);
    return result;
}

cg_map_result cg_map_data_release_dungeon(cg_map_data *data, int *slots, size_t slot_count,
                                           cg_item_box_runtime *boxes,
                                           cg_dungeon_runtime_entry *entry, size_t *removed)
{
    cg_map_result result;

    if (!lock_dungeon_state(data)) return CG_MAP_INVALID_ARGUMENT;
    result = release_dungeon(data, slots, slot_count, boxes, entry, removed);
    unlock_dungeon_state(data);
    return result;
}

cg_map_result cg_map_data_close_dungeon(cg_map_data *data, int *slots, size_t slot_count,
                                        cg_item_box_runtime *boxes, cg_dungeon_runtime_entry *entries,
                                        size_t count, int config, int sequence,
                                        const cg_dungeon_lifecycle_hooks *hooks, void *user)
{
    cg_map_result result = CG_MAP_INVALID_ARGUMENT;
    if (entries == NULL || slots == NULL || boxes == NULL || hooks == NULL ||
        hooks->evacuate == NULL || hooks->cleanup == NULL || !lock_dungeon_state(data)) return result;
    for (size_t i = 0; i < count; ++i) {
        cg_dungeon_runtime_entry *entry = entries + i;
        if (!entry->active || entry->first != config || entry->second != sequence) continue;
        hooks->evacuate(user, entry);
        if (hooks->cleanup(hooks->cleanup_context, entry)) {
            size_t removed;
            result = release_dungeon(data, slots, slot_count, boxes, entry, &removed);
        } else result = CG_MAP_INVALID_FORMAT;
        break;
    }
    unlock_dungeon_state(data);
    return result;
}

cg_map_result cg_map_data_tick_dungeons(cg_map_data *data, int *slots, size_t slot_count,
                                         cg_item_box_runtime *boxes,
                                         cg_dungeon_runtime_entry *entries, size_t count,
                                         int32_t now, const cg_dungeon_lifecycle_hooks *hooks,
                                         void *user, size_t *released)
{
    cg_map_result result;

    if (!lock_dungeon_state(data)) return CG_MAP_INVALID_ARGUMENT;
    result = tick_dungeons(data, slots, slot_count, boxes, entries, count, now, hooks, user, released);
    unlock_dungeon_state(data);
    return result;
}

cg_map_result cg_map_data_create_houses(cg_map_data *data, cg_house_rooms *rooms,
                                        uint16_t fdnum, size_t requested_capacity,
                                        const cg_message_file *messages,
                                        size_t *capacity, size_t *created)
{
    cg_map_result result;

    if (data == NULL) return CG_MAP_INVALID_ARGUMENT;
    result = cg_house_maps_create(rooms, data->maps, fdnum, requested_capacity,
                                  (const unsigned char *)cg_message_file_get(messages, 2100),
                                  capacity, created);
    if (result != CG_MAP_OK || data->encounters == NULL) return result;
    return cg_map_registry_bind_encounters(data->maps, 3, data->encounters);
}

void cg_map_data_free(cg_map_data *data)
{
    if (data == NULL) return;
    cg_map_warps_free(data->warps);
    cg_npc_free(data->npcs);
    cg_effect_free(data->effects);
    cg_make_times_free(data->dungeon_times);
    cg_dungeon_border_free(data->borders);
    cg_tech_area_free(data->tech_areas);
    cg_map_registry_free(data->maps);
    cg_encounter_file_free(data->encounters);
    cg_dungeon_config_free(data->dungeon_configs);
    cg_map_tiles_free(data->tiles);
    free(data);
}
