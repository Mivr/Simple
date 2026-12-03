#ifndef SYSTEMS_VENUE_SHARED_VENUE_PEOPLE_TESTS_VENUE_PEOPLE_BENCH_H
#define SYSTEMS_VENUE_SHARED_VENUE_PEOPLE_TESTS_VENUE_PEOPLE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/shared/venue_people/venue_people.h"

bool venue_people_bench_open(void);
evtest_kit *venue_people_bench_kit(void);
const venue_people_people *venue_people_bench_people(void);
evtest_rc venue_people_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc venue_people_bench_texts(uint32_t person, const char *name, const char *email, bool stored);
evtest_rc venue_people_bench_added(uint32_t person, const char *name, const char *email);
evtest_rc venue_people_bench_named(uint32_t person, const char *name);
evtest_rc venue_people_bench_email_set(uint32_t person, const char *email);
evtest_rc venue_people_bench_removed(uint32_t person);
evtest_rc venue_people_bench_rejected(void);
evtest_rc venue_people_bench_fill(uint32_t count);
bool venue_people_bench_is(core_str_t value, const char *expected);

#endif
