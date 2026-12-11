#ifndef TOOLS_PARITY_OLD_PARITY_OLD_H
#define TOOLS_PARITY_OLD_PARITY_OLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/club/root/app/app.h"
#include "tools/parity/case/case.h"
#include "tools/parity/outside/parity_outside.h"

enum {
    PARITY_OLD_SETTLE_TURNS = 256,
    PARITY_OLD_REQUEST_BYTES = 2 * CASE_BYTES,
    PARITY_OLD_TEXT_BYTES = APP_BODY_CAP + 64,
    PARITY_OLD_JSON_BYTES = 8388608,
    PARITY_OLD_CREDENTIAL_BYTES = 4096,
    PARITY_OLD_CREDENTIAL_STORE = 65536,
    PARITY_OLD_SEED_TIME = 1750000000,
    PARITY_OLD_SEED_FIRST_NIGHT = 1800000000,
    PARITY_OLD_SEED_EVENTS = 20,
    PARITY_OLD_SEED_PEOPLE = 128,
    PARITY_OLD_SEED_CALLERS = 16,
    PARITY_OLD_SEED_RESERVATIONS = 2000,
    PARITY_OLD_GOLDEN_TIME = 1700000000
};

typedef enum {
    PARITY_OLD_OK = 0,
    PARITY_OLD_E_ARG,
    PARITY_OLD_E_OPEN,
    PARITY_OLD_E_TOKEN,
    PARITY_OLD_E_BODY,
    PARITY_OLD_E_LOG,
    PARITY_OLD_E_SETTLE,
    PARITY_OLD_E_FULL,
    PARITY_OLD_E_WRITE,
    PARITY_OLD_E_SEED
} parity_old_rc;

typedef struct parity_old_bodies {
    void *context;
    bool (*read)(void *context, core_str_t path, core_buf_t *into);
} parity_old_bodies;

typedef struct parity_old_counts {
    uint32_t exchanges;
    uint32_t key_fetches;
    uint32_t scripted;
    uint32_t unanswered;
    uint32_t outside;
    uint32_t opens;
    uint32_t ticks;
} parity_old_counts;

typedef struct parity_old_runner {
    app_t app;
    simclock_t clock;
    simfs_t credentials;
    ports_kfs_t files;
    parity_old_bodies bodies;
    parity_old_counts counts;
    parity_old_rc failure;
    const case_file *file;
    uint32_t queued;
    uint16_t queue[CASE_STEPS];
    parity_outside_setup outside;
    parity_outside_queue outside_queue;
    core_buf_t *exchanges;
    uint32_t step_number;
    case_values values;
    core_arena_t arena;
    core_buf_t text;
    _Alignas(16) unsigned char credential_store[PARITY_OLD_CREDENTIAL_STORE];
    _Alignas(16) unsigned char json_memory[PARITY_OLD_JSON_BYTES];
    char credential_text[PARITY_OLD_CREDENTIAL_BYTES];
    char request[PARITY_OLD_REQUEST_BYTES];
    char substituted[PARITY_OLD_REQUEST_BYTES];
    char arguments[PARITY_OLD_REQUEST_BYTES];
    char text_room[PARITY_OLD_TEXT_BYTES];
} parity_old_runner;

void parity_old_prepare(parity_old_runner *runner, ports_kfs_t files, parity_old_bodies bodies);
bool parity_old_outside(parity_old_runner *runner, const parity_outside_setup *setup, core_buf_t *exchanges);
parity_old_rc parity_old_run(parity_old_runner *runner, const case_file *file, core_buf_t *transcript);
parity_old_rc parity_old_golden(parity_old_runner *runner, ports_kfs_t golden, ports_kfs_t rows);
parity_old_rc parity_old_seed(parity_old_runner *runner);
bool parity_old_reply(core_str_t response, bool tool_call, core_arena_t *arena, core_buf_t *text);
const char *parity_old_rc_text(parity_old_rc result);

#endif
