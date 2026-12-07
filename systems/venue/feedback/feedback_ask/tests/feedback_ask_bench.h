#ifndef SYSTEMS_VENUE_FEEDBACK_FEEDBACK_ASK_TESTS_FEEDBACK_ASK_BENCH_H
#define SYSTEMS_VENUE_FEEDBACK_FEEDBACK_ASK_TESTS_FEEDBACK_ASK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/feedback_ask/feedback_ask.h"
#include "systems/venue/feedback/requests/requests.h"

enum {
    ASK_BENCH_TAIL_MAX = 65472,
    ASK_BENCH_BOOK_BYTES = 8192,
    ASK_BENCH_NOW = 1795946400,
    ASK_BENCH_MIRA = 1,
    ASK_BENCH_TEO = 2,
    ASK_BENCH_DARA = 3,
    ASK_BENCH_JOIN_BYTES = 16384
};

typedef struct ask_bench_book {
    unsigned char bytes[ASK_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
    bool without_state;
} ask_bench_book;

typedef struct ask_bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    const requests_book *book;
} ask_bench_scene;

typedef struct ask_bench_request {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const char *tail;
} ask_bench_request;

bool feedback_ask_bench_open(void);
bool ask_bench_reset(void);
evtest_kit *feedback_ask_bench_kit(void);
const requests_book *ask_bench_book_state(void);
void ask_bench_as(uint32_t person);
evtest_rc feedback_ask_bench_fold(uint16_t kind, const void *bytes, uint32_t length);
uint32_t ask_bench_seed(uint32_t author, uint8_t kind, const char *title);
uint32_t ask_bench_seed_many(uint32_t count, uint32_t author, uint8_t kind);
bool ask_bench_seed_comments(uint32_t request, uint32_t count);
bool ask_bench_seed_status(uint32_t request, uint8_t status, uint32_t duplicate_of);
bool ask_bench_one_request(void);

call_request feedback_ask_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc feedback_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc feedback_ask_bench_ask(uint16_t tool, const char *arguments);
bool feedback_ask_bench_answered_is(uint16_t tool, const char *arguments, const feedback_answered *answered, const char *text);
bool ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool ask_bench_nobody(uint16_t tool, const char *arguments, uint32_t request, uint32_t duplicate_of);
bool feedback_ask_bench_broken(uint16_t tool, const char *arguments);
bool ask_bench_read_is(uint16_t tool, const char *arguments, const feedback_answered *answered);
bool ask_bench_request_is(uint16_t tool, const char *arguments, const ask_bench_request *request);
uint32_t feedback_ask_bench_outputs(void);
uint16_t feedback_ask_bench_output_kind(uint32_t index);
bool feedback_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes);
void feedback_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);

const char *ask_bench_repeat(const char *unit, size_t times);
const char *ask_bench_join(const char *first, const char *second);
const char *ask_bench_quoted(const char *raw);

#endif
