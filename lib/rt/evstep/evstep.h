#ifndef LIB_RT_EVSTEP_EVSTEP_H
#define LIB_RT_EVSTEP_EVSTEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"

typedef enum {
    EVSTEP_DONE = 0,
    EVSTEP_REFUSED,
    EVSTEP_ARG,
    EVSTEP_NO_ROOM,
    EVSTEP_NOT_INPUT,
    EVSTEP_INVALID
} evstep_rc;

enum { EVSTEP_BLOB_WINDOWS = 2, EVSTEP_PAGE_BYTES = 4096 };

typedef const unsigned char *(*evstep_blob_fn)(void *context, const unsigned char *hash, uint32_t *bytes);

typedef struct evstep_page {
    const unsigned char *source;
    uint64_t first_word;
    uint64_t sum;
    uint64_t seal;
    unsigned char copy[EVSTEP_PAGE_BYTES];
} evstep_page;

enum { EVSTEP_WATCHES = 128, EVSTEP_WORD_BYTES = 8 };

typedef struct evstep_watch {
    const unsigned char *state;
    uint32_t bytes;
    uint64_t first_word;
    uint64_t sum;
} evstep_watch;

typedef struct evstep_slice {
    evstep_watch cover;
    uint32_t head;
    uint32_t bytes;
    uint64_t before;
    unsigned char edges[2 * EVSTEP_WORD_BYTES];
} evstep_slice;

typedef struct evstep_watching {
    bool known;
    const unsigned char *zero_bytes;
    uint32_t zero_cap;
    uint32_t zero_from;
    uint64_t expected;
    evstep_slice slice;
    uint32_t count;
    evstep_watch watches[EVSTEP_WATCHES];
} evstep_watching;

typedef struct evstep_engine {
    const evplan *plan;
    void *scratch;
    uint32_t scratch_bytes;
    bool check_states;
    evstep_blob_fn blobs;
    void *blob_context;
    evstep_page *pages;
    uint32_t page_count;
    evstep_watching *watching;
} evstep_engine;

typedef struct evstep_input {
    uint16_t system;
    bool stored;
    const rawfile_origin *origin;
    ev_head head;
    const unsigned char *payload;
} evstep_input;

typedef struct evstep_area {
    unsigned char *bytes;
    uint32_t used;
    uint32_t cap;
} evstep_area;

typedef struct evstep_result {
    uint64_t next_seq;
    uint32_t start;
    uint32_t bytes;
    uint32_t records;
    ev_refusal reason;
    uint16_t instance;
    uint16_t kind;
    uint16_t emit_kind;
    uint64_t at_seq;
} evstep_result;

typedef struct evstep_call_args {
    uint16_t system;
    uint16_t instance;
    ev_head head;
    const unsigned char *payload;
} evstep_call_args;

evstep_rc evstep_run(const evstep_engine *engine, const evstep_input *input, evstep_area *area,
                     evstep_result *result);
evstep_rc evstep_call(const evstep_engine *engine, const evstep_call_args *call, evstep_area *area,
                      evstep_result *result);
void evstep_fold(const evplan *plan, uint16_t system, const ev_head *head, const unsigned char *payload);
uint32_t evstep_reservation(const evplan *plan, uint16_t system, uint16_t kind, bool routed);

#endif
