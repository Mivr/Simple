#ifndef LIB_DRV_ROOT_SRC_ROOT_INTERNAL_H
#define LIB_DRV_ROOT_SRC_ROOT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/drv/rootslots/rootslots.h"

typedef struct root_job {
    const root_world *world;
    root_memory *memory;
    const root_config *config;
} root_job;

int32_t root_run(const root_world *world, root_memory *memory, const root_config *config, const root_words *words);

int32_t root_load(root_job *job);
int32_t root_access_check(root_job *job);
int32_t root_start_check(root_job *job);

int32_t root_wire(root_job *job);
int32_t root_outlets_bound(root_job *job);

int32_t root_start(root_job *job);
int32_t root_serve(root_job *job);
int32_t root_turn(root_job *job);

root_crew root_crew_of(const root_job *job);

#endif
