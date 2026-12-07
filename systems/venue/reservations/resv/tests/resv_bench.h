#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_TESTS_RESV_BENCH_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_TESTS_RESV_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/resv/resv.h"

enum {
    BENCH_NOW = 1795600000,
    BENCH_PERSON = 3,
    BENCH_NO_OUTPUT = 0xFF,
    BENCH_BOOKING_BASE = 1000,
    BENCH_TEXT_MAX = 2048
};

typedef struct bench_texts {
    const char *text[RESV_TEXT_FIELDS];
} bench_texts;

bool bench_open(void);
bool bench_reset(void);
void bench_refuse_on(uint16_t kind);
evtest_kit *bench_kit(void);
const resv_book *bench_book(void);
int64_t bench_time_us(int64_t seconds);

evtest_rc bench_step_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
uint32_t bench_send(uint16_t kind, const void *payload, uint32_t length);
evtest_rc bench_fold_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
evtest_rc bench_fold_stored(uint16_t kind, const void *payload, uint32_t length);
bool bench_refold(void);

uint32_t bench_outputs(void);
uint16_t bench_kind(uint32_t index);
uint8_t bench_reason(uint32_t index);
reservations_rejected bench_rejected(uint32_t index);
reservations_outcome bench_outcome(uint32_t index);
reservations_outside bench_outside(uint32_t index);
uint32_t bench_output_bytes(uint32_t index);

void bench_id(uint8_t identity[16], unsigned number);
void bench_event_id(uint8_t identity[16], unsigned number);
reservations_core bench_core(unsigned resv, unsigned event, const char *table, uint8_t party);
uint32_t bench_put(const reservations_core *core, const bench_texts *texts);
uint32_t bench_put_row(const reservations_core *core, const bench_texts *texts);
uint32_t bench_seed_row(unsigned resv, unsigned event, const char *table);
evtest_rc bench_fold_set(const reservations_core *core, const bench_texts *texts);

resv_request bench_update(unsigned resv, uint8_t fields, const char *table, uint8_t party);
resv_request bench_cancel(unsigned resv);
resv_request bench_reinstate(unsigned resv);
resv_request bench_book_request(unsigned event, const char *table, uint8_t party, uint8_t texts);
uint32_t bench_ask(const resv_request *request, const bench_texts *texts);
evtest_rc bench_fold_requested(const resv_request *request, const bench_texts *texts, bool stored);
reservations_outcome bench_result(uint32_t change, const char *reason);
uint32_t bench_apply(uint32_t change);
uint32_t bench_fail(uint32_t change, const char *reason);
uint32_t bench_tick(void);

const resv_record *bench_mirror(unsigned resv);
const resv_view_row *bench_view(unsigned resv);
core_str_t bench_text(unsigned resv, uint8_t field);
bool bench_str_is(core_str_t text, const char *expected);
const char *bench_fill(size_t count, char letter);
void bench_table(char table[16], const char *text);

#endif
