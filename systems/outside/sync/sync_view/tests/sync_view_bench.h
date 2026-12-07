#ifndef SYSTEMS_OUTSIDE_SYNC_SYNC_VIEW_TESTS_SYNC_VIEW_BENCH_H
#define SYSTEMS_OUTSIDE_SYNC_SYNC_VIEW_TESTS_SYNC_VIEW_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/outside/shared/outside_money/outside_money.h"
#include "systems/outside/shared/outside_status/outside_status.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/outside/sync/sync_view/sync_view.h"

enum { VIEW_BENCH_BOOK_BYTES = 70000, VIEW_BENCH_TEXT_MAX = 512, VIEW_BENCH_NOW_S = 1796500800 };

typedef struct view_bench_book {
    unsigned char bytes[VIEW_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} view_bench_book;

typedef struct view_bench_reply {
    bool is_error;
    const char *text;
} view_bench_reply;

uint64_t sync_view_bench_conn(void);
void view_bench_clear(void);
bool sync_view_bench_open(void);
evtest *sync_view_bench_get(void);
outside_status_status *view_bench_status(void);
outside_venue_venue *view_bench_venue(void);
outside_money_money *view_bench_money(void);
evtest_rc view_bench_publish_status(void);
evtest_rc view_bench_publish_venue(void);
evtest_rc view_bench_publish_money(void);
sync_answered view_bench_answered(uint16_t tool, uint8_t outcome, uint8_t systems);
evtest_rc sync_view_bench_deliver(const sync_answered *answered, const char *text, bool stored);
evtest_rc sync_view_bench_deliver_bytes(const sync_answered *answered, const unsigned char *text, uint32_t length);
bool sync_view_bench_rendered(core_str_t *text, bool *is_error);
bool sync_view_bench_only_reply(const view_bench_reply *reply);
bool sync_view_bench_reply_is(const sync_answered *answered, const char *tail, const view_bench_reply *reply);
bool sync_view_bench_stored_reply_is(const sync_answered *answered, const char *tail, const view_bench_reply *reply);
bool sync_view_bench_payload_sized(const unsigned char *payload, uint32_t bytes, const view_bench_reply *reply, core_str_t text);
void sync_view_bench_direct(const sync_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_book *book);
void view_bench_direct_unread(const sync_answered *answered, view_bench_book *book);

#endif
