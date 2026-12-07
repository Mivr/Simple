#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_TESTS_PEOPLE_BENCH_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_TESTS_PEOPLE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/people/people/people.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum { BENCH_TEXT_MAX = 400, BENCH_SYSTEM = 1, BENCH_SLOT = 2 };

typedef struct bench_result {
    uint32_t person;
    uint32_t holder;
    uint16_t tool;
    uint8_t outcome;
    uint8_t reason;
    uint8_t name_given;
    uint8_t email_given;
} bench_result;

typedef struct bench_rejection {
    uint32_t person;
    uint32_t holder;
    uint8_t request;
    uint8_t reason;
} bench_rejection;

typedef struct bench_payload {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const void *tail;
    uint32_t tail_bytes;
} bench_payload;

uint64_t people_bench_conn(void);
bool people_bench_open(void);
evtest_kit *people_bench_kit(void);
const venue_people_people *people_bench_people(void);
const people_seed *people_bench_seed(void);
void people_bench_refusing(bool refusing);

evtest_rc people_bench_fold(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail);
uint32_t people_bench_person(const char *name, const char *email);
void people_bench_fill(uint32_t count);
void people_bench_drop(uint32_t person);

evtest_rc people_bench_add(const char *name, const char *email, bool step);
evtest_rc people_bench_update(uint32_t person, const char *name, const char *email, bool step);
evtest_rc people_bench_remove(uint32_t person, bool step);
evtest_rc people_bench_ask(const char *email, const char *name, bool step);
evtest_rc people_bench_tick(void);
evtest_rc people_bench_fold_payload(const bench_payload *payload);
evtest_rc people_bench_deliver_payload(const bench_payload *payload);
evtest_rc people_bench_deliver(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail);

uint16_t people_bench_kind(uint32_t index);
uint32_t people_bench_count(void);
bool people_bench_answered(uint32_t index, const bench_result *result, const char *text);
bool people_bench_rejected(uint32_t index, const bench_rejection *rejection);
bool people_bench_added(uint32_t index, uint32_t person, const char *name, const char *email);
bool people_bench_named(uint32_t index, uint32_t person, const char *name);
bool people_bench_email_set(uint32_t index, uint32_t person, const char *email);
bool people_bench_known(uint32_t index, uint64_t conn, uint32_t person, const char *email);
bool people_bench_gone(uint32_t index, uint32_t person);
bool people_bench_refused(uint32_t index, const char *email, uint8_t reason);
bool people_bench_seed_next(uint32_t index, uint32_t next, uint8_t done);

#endif
