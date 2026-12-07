#ifndef SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_ASK_TESTS_RESERVATIONS_ASK_BENCH_H
#define SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_ASK_TESTS_RESERVATIONS_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/reservations_ask/reservations_ask.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    ASK_BENCH_TAIL_MAX = 65472,
    ASK_BENCH_BOOK_BYTES = 70000,
    ASK_BENCH_OPENING = 1796500800,
    ASK_BENCH_LATE = 1796518800,
    ASK_BENCH_PAST = 1795291200,
    ASK_BENCH_HOUR = 3600,
    ASK_BENCH_DAY = 86400,
    ASK_BENCH_WINTER = 0x5f,
    ASK_BENCH_AFTER = 0x60,
    ASK_BENCH_GONE = 0x61,
    ASK_BENCH_DRAFT = 0x62,
    ASK_BENCH_QUIET = 0x63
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
    const resv_book *book;
    const venue_calendar_calendar *calendar;
} ask_bench_scene;

typedef struct ask_bench_request {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const char *tail;
} ask_bench_request;

bool reserve_ask_bench_open(void);
bool reserve_ask_bench_reset(void);
evtest_kit *ask_bench_kit(void);
void ask_bench_resv_id(uint8_t identity[16], unsigned number);
void ask_bench_event_id(uint8_t identity[16], unsigned number);
void ask_bench_event(unsigned number, int64_t start_utc, int64_t end_utc);
void ask_bench_draft(unsigned number);
venue_calendar_calendar *ask_bench_staged_calendar(void);
evtest_rc ask_bench_publish_calendar(void);
evtest_rc ask_bench_reservation(unsigned resv, unsigned event, const char *table, uint8_t status);
evtest_rc ask_bench_booking(unsigned resv, unsigned event, uint32_t change);
bool ask_bench_standard(void);
bool ask_bench_seeded(void);

call_request reserve_ask_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc reserve_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc ask_bench_ask(uint16_t tool, const char *arguments);
bool ask_bench_answered_is(uint16_t tool, const char *arguments, const reservations_answered *answered,
                           const char *text);
bool reserve_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool reserve_ask_bench_broken(uint16_t tool, const char *arguments);
bool ask_bench_late(uint16_t tool, const char *arguments, const reservations_answered *answered);
bool reserve_ask_bench_request_is(uint16_t tool, const char *arguments, const ask_bench_request *request);
uint32_t ask_bench_outputs(void);
uint16_t ask_bench_output_kind(uint32_t index);
bool ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes);
void reserve_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);

#endif
