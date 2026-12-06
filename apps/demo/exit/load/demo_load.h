#ifndef APPS_DEMO_EXIT_LOAD_DEMO_LOAD_H
#define APPS_DEMO_EXIT_LOAD_DEMO_LOAD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simrng/simrng.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"

enum {
    DEMO_LOAD_COUNTERS = 70,
    DEMO_LOAD_AMOUNT_SPAN = 900,
    DEMO_LOAD_REQUESTS = 256,
    DEMO_LOAD_PAYLOAD_BYTES = DESK_ASK_BYTES + DESK_LABEL_MAX,
    DEMO_LOAD_ROUNDS = 1000000,
    DEMO_LOAD_KINDS = 32,
    DEMO_LOAD_REFS = 32,
    DEMO_LOAD_INSTANCES = 8,
    DEMO_LOAD_MEMORY_BYTES = 384 * 1024,
    DEMO_LOAD_SCRATCH_BYTES = 64,
    DEMO_LOAD_GROUP_BYTES = 131072,
    DEMO_LOAD_WINDOW_BYTES = 73728,
    DEMO_LOAD_BLOCK_BYTES = 4096,
    DEMO_LOAD_GROUP_STEPS = 8,
    DEMO_LOAD_REFUSAL_LIMIT = 8,
    DEMO_LOAD_RESERVE_BYTES = 65536,
    DEMO_LOAD_FILE_SEED = 5
};

typedef struct demo_load_room {
    evplan_kind kinds[DEMO_LOAD_KINDS];
    evplan_ref refs[DEMO_LOAD_REFS];
    evplan_instance instances[DEMO_LOAD_INSTANCES];
    _Alignas(8) unsigned char memory[DEMO_LOAD_MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[DEMO_LOAD_SCRATCH_BYTES];
    simrng_t random;
    rawfile_guard guard;
    bool held;
} demo_load_room;

typedef struct demo_load_plan {
    uint64_t seed;
    uint32_t asks;
    uint32_t requests;
    uint32_t avoid_counter;
} demo_load_plan;

typedef struct demo_load_ask {
    uint32_t request;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint16_t reserved;
    char label[DESK_LABEL_MAX];
} demo_load_ask;

typedef struct demo_load_tally {
    uint64_t pushed;
    uint64_t groups;
    uint64_t steps;
    uint64_t records;
    uint64_t bytes;
    evhost_rc result;
} demo_load_tally;

void demo_load_random(simrng_t *rng, uint32_t request, demo_load_ask *ask);
uint32_t demo_load_payload(const demo_load_ask *ask, unsigned char *payload, uint32_t cap);
evhost_rc demo_load_push(evhost *host, const demo_load_ask *ask);
evhost_rc demo_load_drain(evhost *host, demo_load_tally *tally);
bool demo_load_run(evhost *host, const demo_load_plan *plan, demo_load_tally *tally);
evhost_config demo_load_config(demo_load_room *room, const ev_application *application, ports_kfs_t files,
                               ports_wall_t wall);
core_str_t demo_load_file_name(void);

#endif
