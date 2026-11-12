#include "map_objects.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct object_cell {
    unsigned group;
    int floor;
    int x;
    int y;
    size_t first;
    size_t last;
    struct object_cell *next;
} object_cell;

struct cg_map_objects {
    const cg_map_registry *maps;
    cg_map_object *entries;
    size_t capacity;
    size_t cursor;
    size_t used;
    object_cell *cells;
};

int cg_map_objects_create(const cg_map_registry *maps, size_t capacity, cg_map_objects **out)
{
    cg_map_objects *objects;

    if (maps == NULL || out == NULL || capacity == 0 || capacity > INT_MAX ||
        capacity > SIZE_MAX / sizeof(cg_map_object)) return 0;
    objects = calloc(1, sizeof(*objects));
    if (objects == NULL) return 0;
    objects->entries = calloc(capacity, sizeof(*objects->entries));
    if (objects->entries == NULL) {
        free(objects);
        return 0;
    }
    objects->maps = maps;
    objects->capacity = capacity;
    *out = objects;
    return 1;
}

void cg_map_objects_free(cg_map_objects *objects)
{
    object_cell *cell;

    if (objects == NULL) return;
    cell = objects->cells;
    while (cell != NULL) {
        object_cell *next = cell->next;

        free(cell);
        cell = next;
    }
    free(objects->entries);
    free(objects);
}

static object_cell *find_cell(const cg_map_objects *objects, unsigned group,
                                int floor, int x, int y)
{
    object_cell *cell;

    for (cell = objects->cells; cell != NULL; cell = cell->next) {
        if (cell->group == group && cell->floor == floor && cell->x == x && cell->y == y) return cell;
    }
    return NULL;
}

int cg_map_objects_add(cg_map_objects *objects, const int fields[12])
{
    size_t index;
    size_t examined;
    object_cell *cell;
    cg_map_object *entry;

    if (objects == NULL || fields == NULL || fields[0] == 0) return -1;
    index = objects->cursor;
    for (examined = 0; examined < objects->capacity; ++examined) {
        if (objects->entries[index].fields[0] == 0) break;
        index = (index + 1) % objects->capacity;
    }
    if (examined == objects->capacity) return -1;
    objects->cursor = (index + 1) % objects->capacity;
    if (!cg_map_registry_contains(objects->maps, (unsigned)fields[2], fields[5], fields[3], fields[4])) return -1;
    cell = find_cell(objects, (unsigned)fields[2], fields[5], fields[3], fields[4]);
    if (cell == NULL) {
        cell = calloc(1, sizeof(*cell));
        if (cell == NULL) return -1;
        cell->group = (unsigned)fields[2];
        cell->floor = fields[5];
        cell->x = fields[3];
        cell->y = fields[4];
        cell->first = SIZE_MAX;
        cell->last = SIZE_MAX;
        cell->next = objects->cells;
        objects->cells = cell;
    }
    entry = objects->entries + index;
    memcpy(entry->fields, fields, sizeof(entry->fields));
    entry->number = (int)index;
    entry->next = SIZE_MAX;
    if (cell->last == SIZE_MAX) cell->first = index;
    else objects->entries[cell->last].next = index;
    cell->last = index;
    ++objects->used;
    return (int)index;
}

int cg_map_objects_remove(cg_map_objects *objects, int number)
{
    cg_map_object *entry;
    object_cell **link;
    object_cell *cell;
    size_t previous = SIZE_MAX;
    size_t current;

    if (objects == NULL || number < 0 || (size_t)number >= objects->capacity ||
        objects->entries[number].fields[0] == 0) return 0;
    entry = objects->entries + number;
    for (link = &objects->cells; *link != NULL; link = &(*link)->next) {
        cell = *link;
        if (cell->group != (unsigned)entry->fields[2] || cell->floor != entry->fields[5] ||
            cell->x != entry->fields[3] || cell->y != entry->fields[4]) continue;
        for (current = cell->first; current != SIZE_MAX;
             current = objects->entries[current].next) {
            if (current == (size_t)number) {
                if (previous == SIZE_MAX) cell->first = entry->next;
                else objects->entries[previous].next = entry->next;
                if (cell->last == current) cell->last = previous;
                entry->next = SIZE_MAX;
                entry->fields[0] = 0;
                --objects->used;
                if (cell->first == SIZE_MAX) {
                    *link = cell->next;
                    free(cell);
                }
                return 1;
            }
            previous = current;
        }
        break;
    }
    entry->fields[0] = 0;
    --objects->used;
    return 0;
}

int cg_map_objects_move(cg_map_objects *objects, int number, unsigned group, int floor, int x, int y)
{
    cg_map_object *entry;
    object_cell *source;
    object_cell *destination;
    object_cell **link;
    size_t current;
    size_t previous = SIZE_MAX;

    if (objects == NULL || number < 0 || (size_t)number >= objects->capacity ||
        objects->entries[number].fields[0] == 0 ||
        !cg_map_registry_contains(objects->maps, group, floor, x, y)) return 0;
    entry = objects->entries + number;
    source = find_cell(objects, (unsigned)entry->fields[2], entry->fields[5], entry->fields[3], entry->fields[4]);
    if (source == NULL) return 0;
    for (current = source->first; current != SIZE_MAX && current != (size_t)number;
         current = objects->entries[current].next) previous = current;
    if (current == SIZE_MAX) return 0;
    destination = find_cell(objects, group, floor, x, y);
    if (destination == NULL) {
        destination = calloc(1, sizeof(*destination));
        if (destination == NULL) return 0;
        destination->group = group;
        destination->floor = floor;
        destination->x = x;
        destination->y = y;
        destination->first = SIZE_MAX;
        destination->last = SIZE_MAX;
        destination->next = objects->cells;
        objects->cells = destination;
    }
    if (previous == SIZE_MAX) source->first = entry->next;
    else objects->entries[previous].next = entry->next;
    if (source->last == (size_t)number) source->last = previous;
    if (source->first == SIZE_MAX && source != destination) {
        for (link = &objects->cells; *link != source; link = &(*link)->next) {}
        *link = source->next;
        free(source);
    }
    entry->next = SIZE_MAX;
    if (destination->last == SIZE_MAX) destination->first = (size_t)number;
    else objects->entries[destination->last].next = (size_t)number;
    destination->last = (size_t)number;
    entry->fields[2] = (int)group;
    entry->fields[3] = x;
    entry->fields[4] = y;
    entry->fields[5] = floor;
    return 1;
}

int cg_map_objects_set_gold(cg_map_objects *objects, int number, int32_t amount)
{
    if (objects == NULL || number < 0 || (size_t)number >= objects->capacity ||
        objects->entries[number].fields[0] != 3) return 0;
    objects->entries[number].fields[1] = amount;
    return 1;
}

int cg_map_objects_set_time(cg_map_objects *objects, int number, int32_t current_time)
{
    if (objects == NULL || number < 0 || (size_t)number >= objects->capacity ||
        objects->entries[number].fields[0] == 0) return 0;
    objects->entries[number].fields[10] = current_time;
    objects->entries[number].fields[11] = current_time < 0 ? -1 : 0;
    return 1;
}

const cg_map_object *cg_map_objects_get(const cg_map_objects *objects, int number)
{
    if (objects == NULL || number < 0 || (size_t)number >= objects->capacity ||
        objects->entries[number].fields[0] == 0) return NULL;
    return objects->entries + number;
}

const cg_map_object *cg_map_objects_first(const cg_map_objects *objects,
                                        unsigned group, int floor, int x, int y)
{
    object_cell *cell;

    if (objects == NULL) return NULL;
    cell = find_cell(objects, group, floor, x, y);
    return cell == NULL || cell->first == SIZE_MAX ? NULL : objects->entries + cell->first;
}

static int visit_cell(const cg_map_objects *objects, unsigned group, int floor,
                                int64_t x, int64_t y,
                                int (*visit)(void *context, const cg_map_object *object), void *context)
{
    const cg_map_object *object;

    if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX) return 1;
    object = cg_map_objects_first(objects, group, floor, (int)x, (int)y);
    while (object != NULL) {
        size_t next = object->next;

        if (!visit(context, object)) return 0;
        object = next == SIZE_MAX || next > INT_MAX ? NULL : cg_map_objects_get(objects, (int)next);
    }
    return 1;
}

int cg_map_objects_visit_departed(const cg_map_objects *objects, unsigned group, int floor,
                                    int x, int y, int x_step, int y_step,
                                    int (*visit)(void *context, const cg_map_object *object), void *context)
{
    int64_t position;
    int64_t first;
    int64_t last;

    if (objects == NULL || visit == NULL || x_step < -1 || x_step > 1 ||
        y_step < -1 || y_step > 1) return 0;
    if (x_step != 0) {
        first = (int64_t)y - 11 - y_step;
        last = (int64_t)y + 11 - y_step;
        for (position = first; position <= last; ++position) {
            if (!visit_cell(objects, group, floor, (int64_t)x - x_step * 12,
                                        position, visit, context)) return 0;
        }
    }
    if (y_step != 0) {
        first = (int64_t)x - 11 - x_step;
        last = (int64_t)x + 11 - x_step;
        for (position = first; position <= last; ++position) {
            if (!visit_cell(objects, group, floor, position,
                                        (int64_t)y - y_step * 12, visit, context)) return 0;
        }
    }
    return 1;
}

int cg_map_objects_visit_entered(const cg_map_objects *objects, unsigned group, int floor,
                                    int x, int y, int x_step, int y_step,
                                    int (*visit)(void *context, const cg_map_object *object), void *context)
{
    int64_t position;

    if (objects == NULL || visit == NULL || x_step < -1 || x_step > 1 ||
        y_step < -1 || y_step > 1) return 0;
    if (x_step != 0) {
        for (position = (int64_t)y - 11; position <= (int64_t)y + 11; ++position) {
            if (!visit_cell(objects, group, floor, (int64_t)x + x_step * 11,
                                position, visit, context)) return 0;
        }
    }
    if (y_step != 0) {
        for (position = (int64_t)x - 11; position <= (int64_t)x + 11; ++position) {
            if (!visit_cell(objects, group, floor, position,
                                (int64_t)y + y_step * 11, visit, context)) return 0;
        }
    }
    return 1;
}

int cg_map_objects_visit_visible(const cg_map_objects *objects, unsigned group, int floor, int x, int y,
                                    int (*visit)(void *context, const cg_map_object *object), void *context)
{
    int64_t column;
    int64_t row;

    if (objects == NULL || visit == NULL) return 0;
    for (column = (int64_t)x - 11; column <= (int64_t)x + 11; ++column) {
        for (row = (int64_t)y - 11; row <= (int64_t)y + 11; ++row) {
            if (!visit_cell(objects, group, floor, column, row, visit, context)) return 0;
        }
    }
    return 1;
}

size_t cg_map_objects_used(const cg_map_objects *objects)
{
    return objects == NULL ? 0 : objects->used;
}

size_t cg_map_objects_capacity(const cg_map_objects *objects)
{
    return objects == NULL ? 0 : objects->capacity;
}
