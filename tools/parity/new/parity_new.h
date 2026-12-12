#ifndef TOOLS_PARITY_NEW_PARITY_NEW_H
#define TOOLS_PARITY_NEW_PARITY_NEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/venue/venue_convert.h"
#include "tools/parity/case/case.h"
#include "tools/parity/outside/parity_outside.h"

enum {
    PARITY_NEW_REQUEST_BYTES = 2 * CASE_BYTES,
    PARITY_NEW_TEXT_BYTES = HOSTSIM_ANSWER_BYTES + 64,
    PARITY_NEW_JSON_BYTES = 8388608,
    PARITY_NEW_ANSWERS = 8,
    PARITY_NEW_ANSWER_BYTES = 131072,
    PARITY_NEW_CONVERT_BYTES = 18874368,
    PARITY_NEW_MOVE_BYTES = 65536,
    PARITY_NEW_SECOND_MS = 1000,
    PARITY_NEW_FILE_ROOM = 16777216,
    PARITY_NEW_BLOB_STORE_BYTES = 100728832,
    PARITY_NEW_KIT_DATA = 134217728,
    PARITY_NEW_CREDENTIAL_BYTES = 8192,
    PARITY_NEW_SETTLES_BYTES = 262144,
    PARITY_NEW_BOOTS = 64,
    PARITY_NEW_RESTARTS = 64
};

typedef enum {
    PARITY_NEW_OK = 0,
    PARITY_NEW_E_ARG,
    PARITY_NEW_E_OPEN,
    PARITY_NEW_E_TOKEN,
    PARITY_NEW_E_BODY,
    PARITY_NEW_E_HOST,
    PARITY_NEW_E_SETTLE,
    PARITY_NEW_E_FULL,
    PARITY_NEW_E_SEED
} parity_new_rc;

typedef struct parity_new_bodies {
    void *context;
    bool (*read)(void *context, core_str_t path, core_buf_t *into);
} parity_new_bodies;

typedef struct parity_new_counts {
    uint32_t starts;
    uint32_t quiesced;
    uint32_t requests;
    uint32_t scripted;
    uint32_t stalls;
    uint32_t recycled;
    uint32_t kept;
    uint32_t outside;
    uint32_t unanswered;
} parity_new_counts;

typedef struct parity_new_answer {
    uint32_t rule;
    uint32_t status;
    uint32_t len;
    uint32_t reserved;
    char body[PARITY_NEW_ANSWER_BYTES];
} parity_new_answer;

typedef struct parity_new_filter {
    uint64_t old_seq;
    uint64_t new_seq;
    uint32_t run_old;
    uint32_t run_new;
    uint32_t dropped;
    bool intact;
    size_t read_bytes;
} parity_new_filter;

typedef struct parity_new_seeder {
    convert frame;
    convert_report report;
    venue_convert venue;
    simrng_t random;
    parity_new_filter filter;
    _Alignas(16) unsigned char memory[PARITY_NEW_CONVERT_BYTES];
    unsigned char chunk[PARITY_NEW_MOVE_BYTES];
} parity_new_seeder;

enum { PARITY_NEW_CRASH_PRINTS = 512 };

typedef struct parity_new_crash {
    simfs_t *place;
    const char *service;
    char operation[PARITY_OUTSIDE_OPERATION_BYTES];
    size_t operation_length;
    uint64_t die_at;
    uint64_t served_at;
    uint32_t served;
    uint32_t crashes;
    uint32_t printed;
    uint32_t repeats;
    uint32_t open_calls;
    uint32_t watched_repeats;
    uint64_t prints[PARITY_NEW_CRASH_PRINTS];
} parity_new_crash;

typedef struct parity_new_settle {
    int64_t case_s;
    int64_t landed_s;
} parity_new_settle;

typedef struct parity_new_boot {
    int64_t case_s;
    int64_t boot_s;
    int64_t rest_s;
} parity_new_boot;

typedef struct parity_new_runner {
    hostsim sim;
    ports_kfs_t files;
    parity_new_bodies bodies;
    parity_new_counts counts;
    const case_file *file;
    int64_t case_now;
    uint32_t keys_rule;
    uint32_t answer_count;
    parity_new_answer answers[PARITY_NEW_ANSWERS];
    parity_outside_setup outside;
    parity_outside_queue outside_queue;
    core_buf_t *exchanges;
    uint32_t step_number;
    uint32_t queued_until;
    uint32_t settle_count;
    parity_new_settle settle[CASE_STEPS];
    uint32_t boot_count;
    parity_new_boot boot[PARITY_NEW_BOOTS];
    uint32_t run_starts;
    uint32_t restart_count;
    int64_t restart[PARITY_NEW_RESTARTS];
    parity_new_rc failure;
    char credentials[PARITY_NEW_CREDENTIAL_BYTES];
    core_str_t given_credentials;
    hostsim_place blobs;
    parity_new_crash crash;
    parity_new_seeder seeder;
    case_values values;
    core_arena_t arena;
    core_buf_t text;
    _Alignas(16) unsigned char json_memory[PARITY_NEW_JSON_BYTES];
    char request[PARITY_NEW_REQUEST_BYTES];
    char substituted[PARITY_NEW_REQUEST_BYTES];
    char arguments[PARITY_NEW_REQUEST_BYTES];
    char text_room[PARITY_NEW_TEXT_BYTES];
} parity_new_runner;

void parity_new_prepare(parity_new_runner *runner, ports_kfs_t files, parity_new_bodies bodies);
bool parity_new_outside(parity_new_runner *runner, const parity_outside_setup *setup, core_buf_t *exchanges);
bool parity_new_outside_blobs(parity_new_runner *runner, void *storage, size_t storage_bytes);
bool parity_new_crash_place(parity_new_runner *runner, simfs_t *place);
bool parity_new_crash_watch(parity_new_runner *runner, const char *service, core_str_t operation);
bool parity_new_crash_arm(parity_new_runner *runner, uint64_t die_at);
parity_new_rc parity_new_run(parity_new_runner *runner, const case_file *file, core_buf_t *transcript);
parity_new_rc parity_new_seed(parity_new_runner *runner, ports_kfs_t old_files, core_str_t old_name);
bool parity_new_reply(core_str_t response, bool tool_call, core_arena_t *arena, core_buf_t *text);
const char *parity_new_rc_text(parity_new_rc result);
core_str_t parity_new_file_name(void);
bool parity_new_drop_listed(parity_new_runner *runner, ports_kfs_t old_files, core_str_t old_name);
core_str_t parity_new_seed_name(void);
size_t parity_new_disk_bytes(void);
const char *parity_new_settles_text(const parity_new_runner *runner, core_str_t case_id, char *room, size_t size);

#endif
