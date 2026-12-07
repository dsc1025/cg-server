#ifndef CG_CHARACTER_SQLITE_H
#define CG_CHARACTER_SQLITE_H

#include "account_sqlite.h"
#include "character_list.h"
#include "job_data.h"

typedef struct {
    void *context;
    const char *(*job_name)(void *context, int job_id);
    int (*guild_available)(void *context, int guild_id);
} cg_character_list_lookup;

typedef struct {
    const cg_job_table *jobs;
    void *guild_context;
    int (*guild_available)(void *context, int guild_id);
} cg_character_data_lookup;

int cg_character_sqlite_transfer(cg_database *database, const char *source, int registration,
                                 const char *destination, int *new_registration);

typedef struct {
    void *context;
    /* Called by the worker before backups; name is borrowed for this call. */
    void (*before_delete)(void *context, const char *cdkey, int registration,
                            int guild_id, int sequence, const char *name);
} cg_character_delete_hooks;

void cg_character_list_bind_data(cg_character_data_lookup *data,
                                    cg_character_list_lookup *lookup);

int cg_character_sqlite_list(cg_database *database, const char *cdkey,
                            const cg_character_list_lookup *lookup,
                            char *output, size_t capacity, int *trial);
int cg_character_sqlite_user_flags(cg_database *database, const char *cdkey, int *trial, int *down);
int cg_character_sqlite_unlock(cg_database *database, const char *cdkey);
int cg_character_sqlite_unlock_selection(cg_database *database, const char *cdkey,
                                        const char *server, int registration, int login_time);
/* Returns -1 when the selection no longer owns the lock. */
int cg_character_sqlite_unlock_owned(cg_database *database, const char *cdkey,
                                    const char *server, int registration, int login_time);
/* Returns 1 for a match, 0 for no match, or -1 on a query error. */
int cg_character_sqlite_owns_lock(cg_database *database, const char *cdkey,
                                  const char *server, int registration, int login_time);
int cg_character_sqlite_lock(cg_database *database, const char *cdkey,
                            const char *server, int registration, int login_time,
                            const char *ip);
int cg_character_sqlite_check_lock(cg_database *database, const char *cdkey,
                                    char *server, size_t capacity);
/* Returns -1 for a missing character; an existing transaction remains caller-owned. */
int cg_character_sqlite_delete(cg_database *database, const char *cdkey, int registration,
                                const cg_character_delete_hooks *hooks);

#endif
