#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_VIEW_TESTS_PEOPLE_VIEW_BENCH_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_VIEW_TESTS_PEOPLE_VIEW_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/people_view/people_view.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum { VIEW_BENCH_BOOK_BYTES = 70000, VIEW_BENCH_TEXT_MAX = 4096 };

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

uint64_t view_bench_conn(void);
bool people_view_bench_open(void);
evtest *people_view_bench_get(void);
void view_bench_person(uint32_t number, const char *name, const char *email, bool active);
void view_bench_people(uint32_t count);
void view_bench_stored_count(uint32_t count);
const venue_people_people *view_bench_staged(void);
evtest_rc view_bench_publish(void);
bool view_bench_seed_three(void);
bool view_bench_seed_pair(void);
bool view_bench_seed_full(void);
people_answered people_view_bench_answered(uint16_t tool, uint8_t outcome, uint32_t person);
evtest_rc people_view_bench_deliver(const people_answered *answered, const char *text, bool stored);
evtest_rc view_bench_deliver_bytes(const people_answered *answered, const unsigned char *text, uint32_t length);
bool view_bench_rendered(core_str_t *text, bool *is_error);
bool view_bench_only_reply(const view_bench_reply *reply);
bool view_bench_reply_is(const people_answered *answered, const char *tail, const view_bench_reply *reply);
bool view_bench_stored_reply_is(const people_answered *answered, const char *tail, const view_bench_reply *reply);
bool view_bench_payload_sized(const unsigned char *payload, uint32_t bytes, const view_bench_reply *reply, core_str_t text);
void view_bench_direct(const people_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_book *book);

#endif
