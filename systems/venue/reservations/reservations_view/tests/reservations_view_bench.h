#ifndef SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_VIEW_TESTS_RESERVATIONS_VIEW_BENCH_H
#define SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_VIEW_TESTS_RESERVATIONS_VIEW_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/reservations/reservations_view/reservations_view.h"

enum {
    VB_NOW = 1795946400,
    VB_MINUTE = 60,
    VB_HOUR = 3600,
    VB_DAY = 86400,
    VB_OPENING = 1796500800,
    VB_LATE = 1796518800,
    VB_PAST = 1795291200,
    VB_CREATED = 1795197840,
    VB_MIRA = 1,
    VB_TEO = 2,
    VB_DARA = 3,
    VB_WINTER = 0x5f,
    VB_AFTER = 0x60,
    VB_GONE = 0x61,
    VB_DRAFT = 0x62,
    VB_TEXT_MAX = 2048
};

typedef struct view_bench_row {
    unsigned resv;
    unsigned event;
    const char *table;
    uint8_t party;
    uint16_t arrival;
    uint8_t status;
    int64_t updated_utc;
    int64_t cancelled_utc;
    const char *lang;
    const char *text[RESV_TEXT_FIELDS];
} view_bench_row;

typedef struct view_bench_change {
    unsigned resv;
    uint8_t kind;
    uint8_t fields;
    const char *table;
    uint8_t party;
    uint16_t arrival;
    uint32_t person;
    int64_t at_utc;
    unsigned event;
    const char *lang;
    const char *text[RESV_TEXT_FIELDS];
} view_bench_change;

typedef struct view_bench_reply {
    bool is_error;
    const char *text;
} view_bench_reply;

enum { VB_DIRECT_BYTES = 70000 };

typedef struct view_bench_direct_run {
    unsigned char bytes[VB_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t reads;
    bool with_scratch;
} view_bench_direct_run;

bool reserve_view_bench_open(void);
bool reserve_view_bench_standard(void);
bool view_bench_staff(void);
bool reserve_view_bench_person(uint32_t number, const char *name);
bool view_bench_event(unsigned number, int64_t start_utc, int64_t end_utc, const char *name);
bool view_bench_draft(unsigned number);
void view_bench_event_id(uint8_t identity[16], unsigned number);
void view_bench_resv_id(uint8_t identity[16], unsigned number);
const char *view_bench_resv_text(unsigned number);
const char *view_bench_event_text(unsigned number);
const char *reserve_view_bench_repeat(const char *unit, size_t times);

view_bench_row view_bench_row_of(unsigned resv, unsigned event, const char *table, uint16_t arrival);
view_bench_row view_bench_ana(void);
view_bench_row view_bench_ben(void);
bool view_bench_put(const view_bench_row *row);
bool view_bench_outside(unsigned resv, int64_t updated_utc, uint8_t fields);
view_bench_change view_bench_change_of(unsigned resv, uint8_t kind, uint8_t fields, uint32_t person);
uint32_t view_bench_request(const view_bench_change *change);
bool view_bench_apply(uint32_t change);
bool view_bench_fail(uint32_t change, const char *reason);
const resv_book *view_bench_book(void);
const evtest *reserve_view_bench_get(void);
evtest_rc view_bench_fold(uint16_t kind, const void *payload, uint32_t length, int64_t at_utc);

reservations_answered reserve_view_bench_answered(uint16_t tool, uint8_t outcome, uint32_t resv);
evtest_rc view_bench_deliver(const reservations_answered *answered, const char *tail, bool stored);
bool reserve_view_bench_rendered(core_str_t *text, bool *is_error);
bool reserve_view_bench_reply_is(const reservations_answered *answered, const char *tail, const view_bench_reply *reply);
bool reserve_view_bench_stored_reply_is(const reservations_answered *answered, const char *tail, const view_bench_reply *reply);
bool view_bench_shows(const reservations_answered *answered, bool *is_error);
bool reserve_view_bench_seed_pair(void);
bool view_bench_get_of(unsigned resv);
bool reserve_view_bench_direct_is(const reservations_answered *answered, const char *tail, uint32_t tail_bytes,
                          view_bench_direct_run *run);
bool reserve_view_bench_direct_text(const view_bench_direct_run *run, core_str_t *text, bool *is_error);
void view_bench_stored_people_count(uint32_t count);
bool view_bench_direct_reply(const view_bench_direct_run *run, const view_bench_reply *reply);
bool view_bench_has(const char *part);
bool view_bench_has_each(const char *const *parts);
bool view_bench_starts(const char *part);
const char *view_bench_text(void);
size_t view_bench_lines_with(const char *part);

reservations_answered view_bench_list_event(unsigned event, bool with_cancelled, uint32_t offset);
reservations_answered view_bench_list_night(int32_t night, uint32_t offset);
reservations_answered view_bench_requested(uint16_t tool, unsigned resv, uint32_t change);
reservations_answered view_bench_refused(uint16_t tool, unsigned resv, uint8_t reason);
bool view_bench_ok_as(const reservations_answered *answered, const char *expected);

#endif
