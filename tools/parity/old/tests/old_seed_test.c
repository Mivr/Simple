#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/dump_old.h"
#include "tools/parity/old/tests/oldkit.h"

enum { KINDS = 6 };

static hub_t hub;
static _Alignas(64) unsigned char memory[DUMP_OLD_MEMORY_BYTES];
static dump_old_writer writer;
static const char *const kinds[KINDS] = {"calendar.event ",   "calendar.brand ",     "people.person ",
                                         "reservations.record ", "reservations.change ", "reservations.counts "};
static size_t kind_counts[KINDS];
static char counts_line[1024];

static bool count_line(void *context, core_str_t text) {
    (void)context;
    for (size_t index = 0; index < KINDS; index++) {
        size_t width = strlen(kinds[index]);
        if (text.len >= width && memcmp(text.ptr, kinds[index], width) == 0) {
            kind_counts[index]++;
        }
    }
    if (core_str_starts_with(text, core_str_from_cstr("reservations.counts ")) && text.len < sizeof counts_line) {
        memcpy(counts_line, text.ptr, text.len);
    }
    return true;
}

static dump_old_rc dump_seed(void) {
    dump_old_config config = {&hub, memory, sizeof memory, oldkit_files(), {NULL, count_line}, &writer};
    dump_old_report report;
    memset(kind_counts, 0, sizeof kind_counts);
    return dump_old_run(&config, &report);
}

static void t_writes_the_phase3_seed(ctest_t *test) {
    CHECK(test, oldkit_fresh_files());
    oldkit_prepare();
    CHECK_EQ_I64(test, parity_old_seed(oldkit_runner()), PARITY_OLD_OK);
    CHECK_EQ_I64(test, dump_seed(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, kind_counts[0], PARITY_OLD_SEED_EVENTS);
    CHECK_EQ_U64(test, kind_counts[1], 1);
    CHECK_EQ_U64(test, kind_counts[2], PARITY_OLD_SEED_PEOPLE);
    CHECK_EQ_U64(test, kind_counts[3], PARITY_OLD_SEED_RESERVATIONS);
    CHECK_EQ_U64(test, kind_counts[4], 0);
    CHECK_EQ_U64(test, kind_counts[5], 1);
    CHECK(test, strstr(counts_line, "records=2000 ") != NULL);
    CHECK(test, strstr(counts_line, " waiting=0 ") != NULL);
    CHECK(test, strstr(counts_line, " rejected=0 ") != NULL);
}

static void t_starts_from_a_seed_log(ctest_t *test) {
    CHECK(test, oldkit_fresh_files());
    oldkit_prepare();
    CHECK_EQ_I64(test, parity_old_seed(oldkit_runner()), PARITY_OLD_OK);
    CHECK_EQ_I64(test, oldkit_run_again("case seeded\nat 1760000000\ncall token:caller16 people.list {}\n"
                                        "call token:reader_54 people.list {}\n"),
                 PARITY_OLD_OK);
    CHECK(test, oldkit_line_starts(1, "1 0 Active people: 128.\\nperson 1: Caller 01; email caller01@example.org;"));
    CHECK(test, oldkit_line_holds(1, "person 128: Person 128; email person128@example.org; active"));
    CHECK_EQ_STR(test, oldkit_line(2),
                 "2 1 Refused: the caller could not be added to the people list, because it is full.");
    CHECK_EQ_I64(test, dump_seed(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, kind_counts[3], PARITY_OLD_SEED_RESERVATIONS);
}

CTEST_SUITE("old_seed",
            {"writes_the_phase3_seed", t_writes_the_phase3_seed},
            {"starts_from_a_seed_log", t_starts_from_a_seed_log})
