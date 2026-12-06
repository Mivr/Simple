#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/labour/lbcase_old.h"

static lbcase_old_work work;

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = LBCASE_EMPTY; seed <= LBCASE_BUSY; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (lbcase_seed_log((lbcase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        work.golden.families = DUMP_OLD_VENUE;
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, lbcase_seed_base((lbcase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("labour_old_bases", {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
