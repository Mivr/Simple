#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/perf.h"
#include "apps/demo/app/demo_app.h"
#include "apps/demo/exit/load/demo_load.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    PERF_FILES = 4,
    PERF_DATA_BYTES = 2 * 1024 * 1024,
    PERF_STORAGE_BYTES = PERF_DATA_BYTES + 64 * 1024,
    PERF_BATCH = 64,
    PERF_WALL_SECONDS = 1800000000,
    PERF_WALL_MS = 100
};

static const uint64_t FNV_OFFSET = 14695981039346656037ull;
static const uint64_t FNV_PRIME = 1099511628211ull;

typedef struct perf_part {
    uint16_t system;
    const char *name;
} perf_part;

static const perf_part PARTS[] = {
    {DEMO_KIOSK, "desk.book"},
    {DEMO_KIOSK, "desk.roster"},
    {DEMO_KIOSK, "roll.label"},
    {DEMO_TALLY, "counts.totals"},
    {DEMO_TALLY, "roll.label"},
};

static _Alignas(16) unsigned char storage[PERF_STORAGE_BYTES];
static simfs_t files;
static simclock_t wall_clock;
static demo_load_room room;
static evhost host;

size_t perf_gen(uint64_t seed, size_t asks, char *out, size_t cap) {
    simrng_t rng;
    size_t need = asks * sizeof(demo_load_ask);
    if (need > cap) return need;
    simrng_seed(&rng, seed);
    for (size_t index = 0; index < asks; index++) {
        demo_load_ask ask;
        demo_load_random(&rng, (uint32_t)(index % DEMO_LOAD_REQUESTS), &ask);
        memcpy(out + index * sizeof ask, &ask, sizeof ask);
    }
    return need;
}

static uint64_t mix(uint64_t digest, const unsigned char *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) digest = (digest ^ bytes[index]) * FNV_PRIME;
    return digest;
}

static uint64_t states_digest(const demo_load_tally *tally) {
    uint64_t digest = mix(FNV_OFFSET, (const unsigned char *)&tally->records, sizeof tally->records);
    for (size_t index = 0; index < sizeof PARTS / sizeof PARTS[0]; index++) {
        uint32_t bytes = 0;
        uint16_t selector = evhost_selector(&host, PARTS[index].system, PARTS[index].name);
        const void *state = evhost_state(&host, PARTS[index].system, selector, &bytes);
        if (state == NULL) return PERF_ERR;
        digest = mix(digest, state, bytes);
    }
    return digest;
}

static bool feed(const char *input, size_t count, demo_load_tally *tally) {
    for (size_t index = 0; index < count; index++) {
        demo_load_ask ask;
        memcpy(&ask, input + index * sizeof ask, sizeof ask);
        if (demo_load_push(&host, &ask) != EVHOST_OK) return false;
        tally->pushed++;
        if (tally->pushed % PERF_BATCH == 0 && demo_load_drain(&host, tally) != EVHOST_IDLE) return false;
    }
    return demo_load_drain(&host, tally) == EVHOST_IDLE;
}

static bool open_fresh(void) {
    evhost_config config;
    if (!simfs_init(&files, storage, sizeof storage, PERF_FILES, PERF_DATA_BYTES)) return false;
    simclock_init(&wall_clock, 1);
    simclock_wall_set(&wall_clock, PERF_WALL_SECONDS, PERF_WALL_MS);
    config = demo_load_config(&room, &demo_application, simfs_port(&files), simclock_wall_port(&wall_clock));
    return evhost_open(&host, &config, NULL) == EVHOST_OK;
}

uint64_t perf_run(const char *input, size_t len) {
    demo_load_tally tally;
    uint64_t digest = PERF_ERR;
    if (len % sizeof(demo_load_ask) != 0 || !open_fresh()) return PERF_ERR;
    memset(&tally, 0, sizeof tally);
    if (feed(input, len / sizeof(demo_load_ask), &tally)) digest = states_digest(&tally);
    evhost_close(&host);
    return digest;
}
