#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/feedback/fbcase_old.h"

static fbcase_old_work work;

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = FBCASE_EMPTY; seed <= FBCASE_FULL; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (fbcase_seed_log((fbcase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        work.golden.families = DUMP_OLD_VENUE;
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, fbcase_seed_base((fbcase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("feedback_old_seeds", {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
