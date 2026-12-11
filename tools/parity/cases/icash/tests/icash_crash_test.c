#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/icash/iccase_new.h"

enum { FIRST = -15, POINTS = 6, CALL_GROUP_POINTS = 13 };

typedef struct crash_row {
    const char *early;
    const char *late;
    const char *operation;
    const char *kept;
    uint32_t most;
    uint32_t lost_before;
} crash_row;

static const crash_row read_row = {"crash_read", NULL, "get-sale-items",
                                   "1003 | Negroni | 9.00 EUR | Cocktails | on sale | on the POS", 2, 0};
static const crash_row login_row = {"crash_read", NULL, "login", "1003 | Negroni | 9.00 EUR | Cocktails | on sale | on the POS",
                                    3, 0};
static const crash_row add_row = {"crash_add_early", "crash_add_late", "add-sale-item",
                                  "2001 | Mojito | 10.00 EUR | Cocktails | on sale | on the POS", 1, CALL_GROUP_POINTS};
static const crash_row update_row = {"crash_update", NULL, "update-sale-item",
                                     "1001 | Lager | 4.80 EUR | Beer | on sale | on the POS", 2, CALL_GROUP_POINTS};

static iccase_new_work work;

static bool has(const char *part) {
    return core_str_find(core_buf_str(&work.transcript), core_str_from_cstr(part)) != CORE_NPOS;
}

static uint64_t served_at(const crash_row *row) {
    iccase_crash_at crash_at = {row->operation, 0};
    if (iccase_new_crash(&work, iccase_crash_named(row->early), &crash_at) != ICCASE_NEW_OK) return 0;
    return work.runner.crash.served >= 1 && has(row->kept) ? work.runner.crash.served_at : 0;
}

static void check_lost(ctest_t *test, const crash_row *row) {
    CHECK_EQ_U64(test, work.runner.crash.served, 0);
    CHECK(test, has("\n9 1 http 0\n"));
    if (row->late != NULL) CHECK(test, !has(row->kept));
}

static void check_point(ctest_t *test, const crash_row *row, uint64_t served, uint64_t point) {
    const char *name = row->late != NULL && point > served ? row->late : row->early;
    iccase_crash_at crash_at = {row->operation, point};
    const parity_new_crash *crash = &work.runner.crash;
    CHECK_EQ_I64(test, iccase_new_crash(&work, iccase_crash_named(name), &crash_at), ICCASE_NEW_OK);
    CHECK_EQ_U64(test, crash->crashes, 1);
    CHECK_EQ_U64(test, crash->repeats, 0);
    CHECK_EQ_U64(test, crash->open_calls, 0);
    CHECK(test, has("changes: nothing is waiting for the POS."));
    CHECK(test, has("waiting changes 0; failed changes 0; idle.\\naccess"));
    if (row->lost_before > 0 && point + row->lost_before <= served) {
        check_lost(test, row);
        return;
    }
    CHECK(test, crash->served >= 1 && crash->served <= row->most);
    CHECK(test, has(row->kept));
}

static void sweep(ctest_t *test, const crash_row *row, int64_t first) {
    uint64_t served = served_at(row);
    CHECK(test, served > (uint64_t)-FIRST);
    if (served <= (uint64_t)-FIRST) return;
    for (int64_t offset = first; offset < first + POINTS; offset++) {
        check_point(test, row, served, (uint64_t)((int64_t)served + offset));
    }
}

static void t_read_first(ctest_t *test) { sweep(test, &read_row, FIRST); }
static void t_read_second(ctest_t *test) { sweep(test, &read_row, FIRST + POINTS); }
static void t_read_third(ctest_t *test) { sweep(test, &read_row, FIRST + 2 * POINTS); }
static void t_read_last(ctest_t *test) { sweep(test, &read_row, FIRST + 3 * POINTS); }
static void t_login_first(ctest_t *test) { sweep(test, &login_row, FIRST); }
static void t_login_second(ctest_t *test) { sweep(test, &login_row, FIRST + POINTS); }
static void t_login_third(ctest_t *test) { sweep(test, &login_row, FIRST + 2 * POINTS); }
static void t_login_last(ctest_t *test) { sweep(test, &login_row, FIRST + 3 * POINTS); }
static void t_add_first(ctest_t *test) { sweep(test, &add_row, FIRST); }
static void t_add_second(ctest_t *test) { sweep(test, &add_row, FIRST + POINTS); }
static void t_add_third(ctest_t *test) { sweep(test, &add_row, FIRST + 2 * POINTS); }
static void t_add_last(ctest_t *test) { sweep(test, &add_row, FIRST + 3 * POINTS); }
static void t_update_first(ctest_t *test) { sweep(test, &update_row, FIRST); }
static void t_update_second(ctest_t *test) { sweep(test, &update_row, FIRST + POINTS); }
static void t_update_third(ctest_t *test) { sweep(test, &update_row, FIRST + 2 * POINTS); }
static void t_update_last(ctest_t *test) { sweep(test, &update_row, FIRST + 3 * POINTS); }

CTEST_SUITE("icash_crash", {"read_first", t_read_first}, {"read_second", t_read_second}, {"read_third", t_read_third},
            {"read_last", t_read_last}, {"login_first", t_login_first}, {"login_second", t_login_second},
            {"login_third", t_login_third}, {"login_last", t_login_last}, {"add_first", t_add_first},
            {"add_second", t_add_second}, {"add_third", t_add_third}, {"add_last", t_add_last},
            {"update_first", t_update_first}, {"update_second", t_update_second}, {"update_third", t_update_third},
            {"update_last", t_update_last})
