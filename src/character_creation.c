#include "character_creation.h"
#include "utf8.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

int cg_character_creation_read(const char *name, const int32_t fields[12],
                                cg_character_creation *out, const char **message)
{
    static const int32_t images[] = {
        100002, 100008, 100014, 100020, 100027, 100033, 100039, 100045,
        100052, 100058, 100064, 100070, 100077, 100083, 100089, 100095,
        100102, 100108, 100114, 100120, 100127, 100133, 100139, 100145,
        100152, 100158, 100164, 100170, 100252, 100258, 100264, 100270,
        100277, 100283, 100289, 100295, 100302, 100308, 100314, 100320,
        100327, 100333, 100339, 100345, 100352, 100358, 100364, 100370,
        100377, 100383, 100389, 100395, 100402, 100408, 100414, 100420,
        106002, 106008, 106014, 106020, 106027, 106033, 106039, 106045,
        106252, 106258, 106264, 106270, 106277, 106283, 106289, 106295,
        106052, 106058, 106064, 106070, 106077, 106083, 106089, 106095,
        106102, 106108, 106114, 106120, 106127, 106133, 106139, 106145,
        106152, 106158, 106164, 106170, 106302, 106308, 106314, 106320,
        106327, 106333, 106339, 106345, 106352, 106358, 106364, 106370,
        106377, 106383, 106389, 106395, 106402, 106408, 106414, 106420,
        105002, 105008, 105014, 105020, 105027, 105033, 105039, 105045,
        105052, 105058, 105064, 105070, 105077, 105083, 105089, 105095,
        105102, 105108, 105114, 105120, 105127, 105133, 105139, 105145,
        105152, 105158, 105164, 105170, 105252, 105258, 105264, 105270,
        105277, 105283, 105289, 105295, 105302, 105308, 105314, 105320,
        105327, 105333, 105339, 105345, 105352, 105358, 105364, 105370,
        105377, 105383, 105389, 105395, 105402, 105408, 105414, 105420,
        110352, 110358, 110364, 110370, 105502, 105508, 105514, 105520,
        105527, 105533, 105539, 105545, 104402, 104408, 104414, 104420,
        104432, 104438, 104444, 104450, 104462, 104468, 104474, 104480,
        104492, 104498, 104504, 104510, 120102, 120108, 120114, 120120,
        120126, 120132, 120138, 120144
    };
    cg_character_creation pending = {0};
    size_t length;
    size_t position = 0;
    size_t i;
    int sum = 0;
    int nonzero = 0;

    if (name == NULL || fields == NULL || out == NULL || message == NULL) return 0;
    *message = NULL;
    length = strlen(name);
    if (length == 0) {
        *message = "0 length name\n";
        return 0;
    }
    if (!cg_utf8_valid(name)) {
        *message = "Invalid UTF-8 charname\n";
        return 0;
    }
    if (length > 31) {
        *message = "Too long charname\n";
        return 0;
    }
    while (position < length) {
        unsigned char value = (unsigned char)name[position];

        if (value == '\\' || value == '|') {
            *message = "inside delimiter\n";
            return 0;
        }
        ++position;
    }
    for (i = 0; i < sizeof(images) / sizeof(images[0]); ++i) {
        if (images[i] == fields[1]) break;
    }
    if (i == sizeof(images) / sizeof(images[0])) {
        *message = "";
        return 0;
    }
    for (i = 0; i < 5; ++i) {
        if ((uint32_t)fields[i + 3] > 15) goto invalid;
        pending.attributes[i] = fields[i + 3];
        sum += fields[i + 3];
    }
    if (sum != 30) goto invalid;
    sum = 0;
    for (i = 0; i < 4; ++i) {
        if ((uint32_t)fields[i + 8] > 10) goto invalid;
        pending.elements[i] = fields[i + 8];
        sum += fields[i + 8];
        if (fields[i + 8] != 0) ++nonzero;
    }
    if (sum != 10 || nonzero > 2 ||
        (pending.elements[0] != 0 && pending.elements[2] != 0) ||
        (pending.elements[1] != 0 && pending.elements[3] != 0)) goto invalid;
    pending.place = fields[0];
    memcpy(pending.name, name, length + 1);
    pending.image = fields[1];
    pending.face = fields[2];
    *out = pending;
    return 1;

invalid:
    *message = "option data is invalid\n";
    return 0;
}

static int valid_creation(const cg_character_creation *creation)
{
    cg_character_creation checked;
    int32_t fields[12];
    const char *message;
    size_t i;

    if (creation == NULL || memchr(creation->name, '\0', sizeof(creation->name)) == NULL) return 0;
    fields[0] = creation->place;
    fields[1] = creation->image;
    fields[2] = creation->face;
    for (i = 0; i < 5; ++i) fields[3 + i] = creation->attributes[i];
    for (i = 0; i < 4; ++i) fields[8 + i] = creation->elements[i];
    return cg_character_creation_read(creation->name, fields, &checked, &message);
}

int cg_character_creation_state(const cg_character_creation *creation, const char *cdkey,
                                const cg_character_creation_options *options,
                                cg_character_login_state *out)
{
    cg_character_login_state pending = {0};
    size_t key_length;
    size_t i;

    if (cdkey == NULL || options == NULL || out == NULL || !valid_creation(creation)) return 0;
    key_length = strlen(cdkey);
    if (key_length >= sizeof(pending.cdkey)) return 0;
    pending.integers[0] = 1;
    pending.integers[1] = creation->image;
    pending.integers[2] = creation->image;
    pending.integers[7] = 5;
    pending.integers[8] = 1;
    pending.integers[9] = INT32_MAX;
    pending.integers[10] = INT32_MAX;
    for (i = 0; i < 5; ++i) pending.integers[11 + i] = creation->attributes[i] * 100;
    pending.integers[32] = options->item_limit;
    pending.integers[39] = options->walk_interval;
    pending.integers[45] = creation->attributes[0] * 0x1000000 + creation->attributes[1] * 0x40000 +
                            creation->attributes[2] * 0x1000 + creation->attributes[3] * 0x40 +
                            creation->attributes[4];
    pending.integers[48] = creation->place;
    pending.integers[50] = 1;
    pending.integers[52] = -1;
    pending.integers[53] = creation->face;
    pending.integers[57] = options->power;
    pending.integers[58] = options->dex;
    pending.integers[59] = options->intelligence;
    pending.integers[60] = options->charm;
    pending.integers[61] = options->fame;
    pending.integers[62] = -1;
    pending.integers[64] = -1;
    pending.integers[243] = 5;
    pending.integers[244] = 10;
    pending.integers[245] = 100;
    pending.integers[248] = cg_debugger_contains(options->debuggers, cdkey);
    pending.guild_id = -1;
    pending.guild_title_id = -1;
    pending.guild_sequence = -1;
    memcpy(pending.name, creation->name, sizeof(pending.name));
    memcpy(pending.cdkey, cdkey, key_length + 1);
    *out = pending;
    return 1;
}

int cg_character_creation_crystal(const cg_character_creation *creation, cg_character_item *item)
{
    static const int32_t images[4][10] = {
        {27536, 27536, 27536, 27536, 27513, 27526, 27526, 27526, 27526, 27511},
        {27539, 27539, 27539, 27539, 27516, 27529, 27529, 27529, 27529, 27510},
        {27538, 27538, 27538, 27538, 27515, 27528, 27528, 27528, 27528, 27508},
        {27537, 27537, 27537, 27537, 27514, 27527, 27527, 27527, 27527, 27509}
    };
    cg_character_item pending;
    int element;
    int slot = 0;
    size_t i;

    if (item == NULL || item->fields[0] != 9200 || !valid_creation(creation)) return 0;
    pending = *item;
    for (i = 0; i < 4; ++i) {
        if (creation->elements[i] != 0) {
            pending.fields[32 + slot] = (int32_t)i + 1;
            pending.fields[34 + slot] = creation->elements[i] * 10;
            ++slot;
        }
    }
    if (creation->elements[0] != 0) element = creation->elements[3] == 0 ? 0 : 3;
    else if (creation->elements[1] != 0) element = 1;
    else element = creation->elements[2] != 0 ? 2 : 3;
    pending.fields[1] = images[element][creation->elements[element] - 1];
    pending.fields[63] = 1;
    pending.pool = 0;
    pending.place = 7;
    *item = pending;
    return 1;
}

int cg_character_creation_bundle(const cg_character_creation *creation, const char *cdkey,
                                    const cg_character_creation_options *options,
                                    const cg_character_item *water_crystal, uint32_t current_time,
                                    cg_character_bundle **out)
{
    cg_character_login_state state;
    cg_character_item crystal;
    cg_character_bundle *pending;
    unsigned char zero[] = "0";
    unsigned char unused[] = "-1";
    unsigned char *values[431] = {0};
    size_t lengths[431] = {0};
    cg_character_snapshot retained;
    size_t i;

    if (water_crystal == NULL || out == NULL ||
        !cg_character_creation_state(creation, cdkey, options, &state)) return 0;
    crystal = *water_crystal;
    if (!cg_character_creation_crystal(creation, &crystal)) return 0;
    /* Pet sequences, title slots and guild identity use -1 sentinels. */
    for (i = 267; i < 431; ++i) {
        int empty = i <= 322 || (i >= 343 && i <= 422);

        values[i] = empty ? unused : zero;
        lengths[i] = empty ? 2 : 1;
    }
    retained.values = values;
    retained.lengths = lengths;
    retained.count = 431;
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    pending->skills = calloc(1, sizeof(*pending->skills));
    pending->addressbook = calloc(1, sizeof(*pending->addressbook));
    pending->items = calloc(1, sizeof(*pending->items));
    pending->pets = calloc(1, sizeof(*pending->pets));
    if (pending->skills == NULL || pending->addressbook == NULL ||
        pending->items == NULL || pending->pets == NULL) goto failed;
    pending->items->rows = calloc(1, sizeof(*pending->items->rows));
    if (pending->items->rows == NULL) goto failed;
    pending->items->count = 1;
    if (!cg_character_login_state_write(&state, &retained, current_time, &pending->character) ||
        !cg_character_item_write(&crystal, state.cdkey, state.integers[49],
                                    pending->items->rows)) goto failed;
    *out = pending;
    return 1;

failed:
    cg_character_bundle_free(pending);
    return 0;
}

