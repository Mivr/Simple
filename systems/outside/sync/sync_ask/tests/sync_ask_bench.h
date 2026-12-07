#ifndef SYSTEMS_OUTSIDE_SYNC_SYNC_ASK_TESTS_SYNC_ASK_BENCH_H
#define SYSTEMS_OUTSIDE_SYNC_SYNC_ASK_TESTS_SYNC_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/sync/sync_ask/sync_ask.h"

enum { ASK_BENCH_TAIL_MAX = 65472, ASK_BENCH_RECORDS = 8, ASK_BENCH_RECORD_BYTES = 512 };

typedef struct ask_bench_book {
    unsigned char bytes[ASK_BENCH_RECORDS][ASK_BENCH_RECORD_BYTES];
    uint16_t kinds[ASK_BENCH_RECORDS];
    uint32_t lengths[ASK_BENCH_RECORDS];
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
} ask_bench_book;

typedef struct ask_bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
} ask_bench_scene;

extern const char ask_bench_internal_failure[];

bool ask_bench_open(void);
evtest *ask_bench_get(void);
call_request ask_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc sync_ask_bench_ask(uint16_t tool, const char *arguments);
bool sync_ask_bench_answered_is(uint32_t index, const sync_answered *answered, const char *text);
bool ask_bench_wanted_is(uint32_t index, uint8_t adapter);
bool ask_bench_fetch_is(uint32_t index);
bool ask_bench_only_answered(const sync_answered *answered, const char *text);
bool sync_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool sync_ask_bench_broken(uint16_t tool, const char *arguments);
bool ask_bench_status(const char *arguments);
bool ask_bench_requested(const char *arguments, uint8_t systems);
bool ask_bench_requests_of(const call_request *call, uint8_t systems);
void ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);
bool ask_bench_book_broken(const ask_bench_book *book, const call_request *call);

#endif
