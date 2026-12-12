#include <stdbool.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/icash/iccase_from.h"
#include "tools/parity/cases/icash/iccase_new.h"
#include "tools/parity/cases/icash/seed_convert_prep.h"

static iccase_new_work work;

static void t_the_new_side_starts_there_on_its_first_start_after_conversion(ctest_t *test) {
    core_str_t log = {(const char *)iccase_seed_convert_prep, iccase_seed_convert_prep_len};
    core_str_t from;
    CHECK_EQ_I64(test, iccase_new_converted(&work, &iccase_convert_after, log), ICCASE_NEW_OK);
    from = iccase_listing_from(core_buf_str(&work.exchanges), false);
    CHECK(test, core_str_eq(from, iccase_taken_less_overlap()));
}

static const char week_back[] = "2025-12-25%2003%3A00%3A06";

static void t_without_the_seed_it_starts_a_week_back(ctest_t *test) {
    core_str_t from;
    CHECK_EQ_I64(test, iccase_new_run(&work, &iccase_convert_after), ICCASE_NEW_OK);
    from = iccase_listing_from(core_buf_str(&work.exchanges), false);
    CHECK(test, core_str_eq(from, core_str_from_cstr(week_back)));
}

CTEST_SUITE("icash_convert_new",
            {"the_new_side_starts_there_after_conversion", t_the_new_side_starts_there_on_its_first_start_after_conversion},
            {"without_the_seed_it_starts_a_week_back", t_without_the_seed_it_starts_a_week_back})
