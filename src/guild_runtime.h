#ifndef CG_GUILD_RUNTIME_H
#define CG_GUILD_RUNTIME_H

#include "character_relations.h"
#include "character_login_state.h"
#include "guild_monster_data.h"

typedef struct {
    int present;
    int32_t level;
    int32_t image;
    int32_t sequence;
    int32_t registration;
    char cdkey[32];
    char name[32];
    char own_title[32];
    int32_t work_74;
    int32_t work_78;
    int32_t online_server;
    int character_number;
    int32_t guild_id;
    int32_t title_id;
} cg_guild_member;

typedef struct {
    int32_t active;
    int32_t display_slot;
    char name[25];
    int32_t type;
    /* Native guardian integer slots 09..2b, persisted columns 7..41. */
    int32_t fields[35];
    int32_t enemy_id;
} cg_guild_guardian;

typedef struct {
    int32_t id;
    char cdkey[32];
    int32_t registration;
    int32_t server_number;
    int32_t room_type;
    int32_t floor;
    char name[32];
    char room_name[32];
    char brief[100];
    int32_t create_time;
    int32_t last_access;
    int32_t mark;
    char titles[32][32];
    int32_t permissions[32];
    int32_t updated_time;
    int32_t member_count;
    int32_t state;
    int dissolution_pending;
    cg_guild_member members[110];
    cg_guild_guardian guardians[3];
} cg_guild;

enum { CG_GUILD_REVIEW_PENDING, CG_GUILD_REVIEW_MATCHED, CG_GUILD_REVIEW_CONFLICT };

typedef struct cg_guild_review {
    int operation;
    int global_id;
    int last_access;
    int status;
    struct cg_guild_review *next;
} cg_guild_review;

typedef struct cg_guild_registry_node cg_guild_registry_node;

/* Zero-initialize; entries are borrowed, while created records belong to this registry. */
typedef struct {
    cg_guild *entries;
    size_t count;
    cg_guild_registry_node *created;
} cg_guild_registry;

int cg_guild_read(const cg_character_snapshot *row, int32_t default_floor,
                    int32_t member_count, cg_guild *out);
int cg_guild_update_title(cg_guild *guild, int title, int32_t permissions, const char *name);
int cg_guild_set_title(cg_guild *guild, uint32_t title, uint32_t permissions, const char *name);
int cg_guild_set_names(cg_guild *guild, const char *name, const char *room_name, uint32_t current_time);
int cg_guild_member_read(cg_guild *guild, const cg_character_snapshot *row);
int cg_guild_guardian_read(cg_guild *guild, const cg_character_snapshot *row);
/* Enemy-link phase of native 04c5a0; fields[0] directly indexes the definition.
   Returns 1 linked, 0 inactive, -1 invalid. Other guardian initialization follows. */
int cg_guild_guardian_link(cg_guild_guardian *guardian, const cg_guild_monster_table *definitions);
const char *cg_guild_guardian_name(const cg_guild *guild, int display_slot);
cg_guild_member *cg_guild_member_add(cg_guild *guild, const char *cdkey, int32_t registration, const char *record);
cg_guild_member *cg_guild_member_create(cg_guild *guild, cg_character_login_state *owner,
                                        int character_number, int32_t server_number);
cg_guild *cg_guild_find_member(cg_guild_registry *registry, const char *cdkey, int32_t registration,
                              cg_guild_member **out);
cg_guild *cg_guild_find(cg_guild_registry *registry, int32_t id);
void cg_guild_initialize_titles(cg_guild *guild, const char *leader_title, const char *member_title);
cg_guild *cg_guild_register_created(cg_guild_registry *registry, const cg_guild *created);
cg_guild *cg_guild_organize(cg_guild_registry *registry, int32_t id, const char *record,
                            const char *leader_title, const char *member_title);
void cg_guild_registry_clear(cg_guild_registry *registry);
cg_guild_member *cg_guild_member_sequence(cg_guild *guild, int32_t sequence);
cg_guild_member *cg_guild_member_identity(cg_guild *guild, const char *cdkey, int32_t registration);
int cg_guild_member_update(cg_guild_member *member, const char *record);
int cg_guild_member_presence(cg_guild *guild, int32_t sequence, int32_t server_number, int32_t image);
int cg_guild_member_addressbook(const cg_guild_member *member, cg_character_addressbook_entry *out);

#endif
