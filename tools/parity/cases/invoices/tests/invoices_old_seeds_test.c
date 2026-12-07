#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/ivcase_old.h"

static ivcase_old_work work;

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = IVCASE_EMPTY; seed <= IVCASE_FULL; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (ivcase_seed_log((ivcase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        work.golden.families = DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY;
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, ivcase_seed_base((ivcase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("invoices_old_seeds", {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
