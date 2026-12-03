#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/case_prep_pool.h"
#include "tools/parity/cases/reservations/rvcase_old.h"

enum { LOG_ROOM = 2097152, HEADER = 32, RECORD = 104 };

static rvcase_old_work work;
static unsigned char log_room[LOG_ROOM];

static bool log_of_old(size_t *length) {
    return golden_old_read_log(&work.golden, log_room, sizeof log_room, length) == GOLDEN_OLD_OK;
}

static void t_the_pool_seed_is_what_the_prep_case_makes_on_the_old_side(ctest_t *test) {
    core_str_t stored;
    size_t length = 0;
    core_str_t prep = {(const char *)rvcase_case_prep_pool, rvcase_case_prep_pool_len};
    CHECK(test, rvcase_seed_log(RVCASE_POOL, &stored));
    CHECK_EQ_I64(test, rvcase_old_run_text(&work, RVCASE_FULL, prep), RVCASE_OLD_OK);
    CHECK(test, log_of_old(&length));
    CHECK_EQ_U64(test, length, stored.len);
    CHECK(test, memcmp(log_room, stored.ptr, length < stored.len ? length : stored.len) == 0);
}

static void t_the_top_seed_is_the_typical_seed_and_one_record(ctest_t *test) {
    core_str_t typical;
    core_str_t top;
    CHECK(test, rvcase_seed_log(RVCASE_TYPICAL, &typical));
    CHECK(test, rvcase_seed_log(RVCASE_TOP, &top));
    CHECK_EQ_U64(test, typical.len, HEADER + RECORD * RVCASE_SEED_RECORDS);
    CHECK_EQ_U64(test, top.len, typical.len + RECORD);
    CHECK(test, memcmp(typical.ptr, top.ptr, typical.len) == 0);
}

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = RVCASE_EMPTY; seed <= RVCASE_TOP; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (rvcase_seed_log((rvcase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, rvcase_seed_base((rvcase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("reservations_old_seeds",
            {"the_pool_seed_is_what_the_prep_case_makes_on_the_old_side", t_the_pool_seed_is_what_the_prep_case_makes_on_the_old_side},
            {"the_top_seed_is_the_typical_seed_and_one_record", t_the_top_seed_is_the_typical_seed_and_one_record},
            {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
