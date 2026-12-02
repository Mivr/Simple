#ifndef APPS_DEMO_EXIT_LOAD_DEMO_LOAD_H
#define APPS_DEMO_EXIT_LOAD_DEMO_LOAD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simrng/simrng.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"

enum {
    DEMO_LOAD_COUNTERS = 70,
    DEMO_LOAD_AMOUNT_SPAN = 900,
    DEMO_LOAD_REQUESTS = 256,
    DEMO_LOAD_PAYLOAD_BYTES = DESK_ASK_BYTES + DESK_LABEL_MAX,
    DEMO_LOAD_ROUNDS = 1000000
};

typedef struct {
    uint32_t request;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint16_t reserved;
    char label[DESK_LABEL_MAX];
} demo_load_ask;

typedef struct {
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
bool demo_load_run(evhost *host, uint64_t seed, uint32_t asks, demo_load_tally *tally);

#endif
