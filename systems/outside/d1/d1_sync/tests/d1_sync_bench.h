#ifndef SYSTEMS_OUTSIDE_D1_D1_SYNC_TESTS_D1_SYNC_BENCH_H
#define SYSTEMS_OUTSIDE_D1_D1_SYNC_TESTS_D1_SYNC_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/d1_sync/d1_sync.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    BENCH_NOW = 1830002400,
    BENCH_LATER = BENCH_NOW + 4,
    BENCH_FAR = 100000,
    BENCH_SYSTEM = 3,
    BENCH_FOREIGN_COUNT = 74,
    BENCH_RUN_WANTED = OUTSIDE_FOREIGN_POS_ITEM_DROPPED + 1,
    BENCH_CHANGE = 5,
    BENCH_EVENT_TAG = 200,
    BENCH_SERIES_TAG = 210,
    BENCH_ARRIVAL = 1290,
    BENCH_PARTY = 2,
    HTTP_OK = 200
};

bool bench_reset(void);
evtest_kit *bench_kit(void);
const d1_sync_sync *bench_sync(void);
const outside_venue_venue *bench_venue(void);
bool bench_preset(const d1_sync_sync *image);
void bench_at(int64_t now_s);
int64_t bench_now(void);
void bench_refusing(bool enabled);

evtest_rc bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc bench_step(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc bench_kit_step(uint16_t kind, const void *bytes, uint32_t length);
evtest_rc bench_start(void);

uint32_t bench_outputs(void);
uint16_t bench_output_kind(uint32_t index);
bool bench_output(uint16_t kind, void *into, uint32_t length);
bool bench_kinds(const uint16_t *kinds, uint32_t count);
uint64_t bench_output_seq(uint16_t kind);

void bench_id(uint8_t tag, uint8_t identity[D1_ID_BYTES]);
d1_arg_page bench_page_arg(uint16_t page, uint8_t flags);
d1_arg_changed bench_changed_arg(int64_t from_ms, uint16_t page);
d1_arg_change bench_change_arg(uint32_t change, uint8_t rounds);
d1_done_page bench_page_done(uint8_t verdict, uint16_t rows, uint8_t tag);
d1_done_changed bench_changed_done(uint16_t rows, int64_t last_ms, uint8_t tag);
d1_done_change bench_change_done(uint8_t verdict, uint32_t change);

bool bench_started(uint32_t call, uint16_t operation, const void *arg);
bool bench_open_call(uint16_t operation, const void *arg);
d1_ended bench_ending(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, const void *done);
bool bench_end(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, const void *done);
outcall_done bench_outcall_done(uint8_t outcome, const void *done);
evtest_rc bench_answer(uint8_t outcome, const void *done);
bool bench_tick(uint32_t missed);
evtest_rc bench_tick_deliver(uint32_t missed);
bool bench_run_wanted(uint8_t adapter);
bool bench_pull_again(uint16_t operation, const void *arg);
bool bench_unsure(uint32_t change);
bool bench_quiet(void);
d1_started bench_chosen(void);
uint16_t bench_next_operation(void);

bool bench_mirror(uint8_t tag, int64_t updated_utc, uint8_t party);
bool bench_mirror_core(const reservations_core *core);
bool bench_dropped(uint8_t tag);
bool bench_request_party(uint8_t tag, uint32_t change, uint8_t party);
bool bench_request_notes(uint8_t tag, uint32_t change, const char *notes);
bool bench_settled(uint16_t kind, uint32_t change, const char *reason);
bool bench_event(uint8_t tag);
bool bench_series(uint8_t tag);
uint8_t bench_mirror_party(uint8_t tag);

#endif
