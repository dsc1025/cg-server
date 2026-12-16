#ifndef CG_REGISTRATION_H
#define CG_REGISTRATION_H

#include "database.h"
#include "login_queue.h"
#include "setup_config.h"

typedef struct {
    int enabled;
    int interval;
    int limit;
    int trial;
} cg_registration_config;

cg_registration_config cg_registration_config_read(const cg_setup_config *setup);
void cg_registration_process(cg_database *database, const cg_registration_config *config, cg_login_job *job);

#endif
