#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_ASK_TESTS_COUNTS_ASK_BENCH_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_ASK_TESTS_COUNTS_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"

enum { ASK_BENCH_TAIL_MAX = 65472, ASK_BENCH_BOOK_BYTES = 65536 };

typedef struct ask_bench_book {
    unsigned char bytes[ASK_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} ask_bench_book;

typedef struct ask_bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool with_scratch;
} ask_bench_scene;

bool counts_ask_bench_open(void);
evtest *counts_ask_bench_get(void);
call_request counts_ask_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc counts_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc counts_ask_bench_ask(uint16_t tool, const char *arguments);
bool counts_ask_bench_only_answered(const call_request *call, const counts_answered *answered, const char *text);
bool counts_ask_bench_only_request(uint16_t kind, const void *request, uint32_t bytes);
void counts_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);

#endif
