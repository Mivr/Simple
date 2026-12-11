#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/icash/iccase_from.h"
#include "tools/parity/cases/icash/iccase_old.h"
#include "tools/parity/cases/icash/seed_convert_prep.h"

enum { LOG_BYTES = 4194304 };

static iccase_old_work work;
static unsigned char log_room[LOG_BYTES];

static void t_the_seed_is_the_old_log_of_convert_prep(ctest_t *test) {
    size_t length = 0;
    CHECK_EQ_I64(test, iccase_old_run(&work, &iccase_convert_prep), ICCASE_OLD_OK);
    CHECK_EQ_I64(test, golden_old_read_log(&work.golden, log_room, sizeof log_room, &length), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, length, iccase_seed_convert_prep_len);
    CHECK(test, memcmp(log_room, iccase_seed_convert_prep, length < iccase_seed_convert_prep_len ? length : iccase_seed_convert_prep_len) == 0);
}

static void t_the_old_side_starts_at_the_taken_receipt_after_a_restart(ctest_t *test) {
    core_str_t from;
    CHECK_EQ_I64(test, iccase_old_run(&work, &iccase_convert_whole), ICCASE_OLD_OK);
    from = iccase_listing_from(core_buf_str(&work.exchanges), true);
    CHECK(test, core_str_eq(from, iccase_taken_less_overlap()));
}

CTEST_SUITE("icash_convert_old", {"the_seed_is_the_old_log_of_convert_prep", t_the_seed_is_the_old_log_of_convert_prep},
            {"the_old_side_starts_at_the_taken_receipt", t_the_old_side_starts_at_the_taken_receipt_after_a_restart})
