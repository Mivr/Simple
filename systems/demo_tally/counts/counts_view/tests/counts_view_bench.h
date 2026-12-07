#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_VIEW_TESTS_COUNTS_VIEW_BENCH_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_VIEW_TESTS_COUNTS_VIEW_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counts_view/counts_view.h"

enum { VIEW_BENCH_BOOK_BYTES = 70000, VIEW_BENCH_TEXT_MAX = 4096 };

typedef struct view_bench_book {
    unsigned char bytes[VIEW_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} view_bench_book;

typedef struct view_bench_reply {
    uint64_t conn;
    bool is_error;
    const char *text;
} view_bench_reply;

bool counts_view_bench_open(void);
evtest *counts_view_bench_get(void);
counts_answered counts_view_bench_answered(uint8_t outcome, uint32_t counter, int64_t total, int32_t amount);
evtest_rc counts_view_bench_deliver(const counts_answered *answered, const char *text, bool stored);
evtest_rc view_bench_deliver_stored(const unsigned char *payload, uint32_t bytes);
bool view_bench_payload_is(const unsigned char *payload, uint32_t bytes, const view_bench_reply *reply);
bool counts_view_bench_payload_sized(const unsigned char *payload, uint32_t bytes, const view_bench_reply *reply, core_str_t text);
bool counts_view_bench_only_reply(const view_bench_reply *reply);
void counts_view_bench_direct(const counts_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_book *book);

#endif
