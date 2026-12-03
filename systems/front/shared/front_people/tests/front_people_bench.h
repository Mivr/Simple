#ifndef SYSTEMS_FRONT_SHARED_FRONT_PEOPLE_TESTS_FRONT_PEOPLE_BENCH_H
#define SYSTEMS_FRONT_SHARED_FRONT_PEOPLE_TESTS_FRONT_PEOPLE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/shared/front_people/front_people.h"

bool front_people_bench_open(void);
evtest_kit *front_people_bench_kit(void);
const front_people_people *front_people_bench_people(void);
evtest_rc front_people_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc front_people_bench_texts(uint32_t person, const char *name, const char *email, bool stored);
evtest_rc front_people_bench_added_step(uint32_t person, const char *name, const char *email);
evtest_rc front_people_bench_added(uint32_t person, const char *name, const char *email);
evtest_rc front_people_bench_named(uint32_t person, const char *name);
evtest_rc front_people_bench_email_set(uint32_t person, const char *email);
evtest_rc front_people_bench_removed(uint32_t person);
void front_people_bench_refusing(bool value);
evtest_rc front_people_bench_step(uint16_t kind, const void *bytes, uint32_t length);
evtest_rc front_people_bench_fill(uint32_t count);
bool front_people_bench_is(core_str_t value, const char *expected);

#endif
