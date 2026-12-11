#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/d1/d1case_new.h"

enum { FIRST = -15, POINTS = 6, CALL_GROUP_POINTS = 13 };

typedef struct crash_row {
    const char *early;
    const char *late;
    const char *operation;
    const char *kept;
    uint32_t most;
    bool writes;
    uint32_t lost_before;
} crash_row;

static const crash_row read_row = {"crash_read", NULL, "query.select.changed", "Todor Example | active | in sync", 8, false, 0};
static const crash_row check_row = {"crash_update_early", NULL, "query.select.check", "table: K9", 2, false, CALL_GROUP_POINTS};
static const crash_row update_row = {"crash_update_early", "crash_update_late", "query.update", "table: K9", 1, true, 0};
static const crash_row book_row = {"crash_book_early", "crash_book_late", "query.insert", "Guest Alpha | active | in sync", 1, true, 0};

static d1case_new_work work;

static bool has(const char *part) {
    return core_str_find(core_buf_str(&work.transcript), core_str_from_cstr(part)) != CORE_NPOS;
}

static uint64_t served_at(const crash_row *row) {
    d1case_crash_at crash_at = {row->operation, 0};
    if (d1case_new_crash(&work, d1case_crash_named(row->early), &crash_at) != D1CASE_NEW_OK) return 0;
    return work.runner.crash.served >= 1 && has(row->kept) ? work.runner.crash.served_at : 0;
}

static void check_lost(ctest_t *test, const crash_row *row) {
    CHECK_EQ_U64(test, work.runner.crash.served, 0);
    CHECK(test, has("\n9 1 http 0\n"));
    CHECK(test, !has(row->kept));
}

static void check_point(ctest_t *test, const crash_row *row, uint64_t served, uint64_t point) {
    const char *name = row->late != NULL && point > served ? row->late : row->early;
    d1case_crash_at crash_at = {row->operation, point};
    const parity_new_crash *crash = &work.runner.crash;
    CHECK_EQ_I64(test, d1case_new_crash(&work, d1case_crash_named(name), &crash_at), D1CASE_NEW_OK);
    CHECK_EQ_U64(test, crash->crashes, 1);
    if (row->writes) CHECK_EQ_U64(test, crash->watched_repeats, 0);
    CHECK_EQ_U64(test, crash->open_calls, 0);
    CHECK(test, has("waiting changes 0; failed changes 0; idle.\\nviva"));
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
static void t_check_first(ctest_t *test) { sweep(test, &check_row, FIRST); }
static void t_check_second(ctest_t *test) { sweep(test, &check_row, FIRST + POINTS); }
static void t_check_third(ctest_t *test) { sweep(test, &check_row, FIRST + 2 * POINTS); }
static void t_check_last(ctest_t *test) { sweep(test, &check_row, FIRST + 3 * POINTS); }
static void t_update_first(ctest_t *test) { sweep(test, &update_row, FIRST); }
static void t_update_second(ctest_t *test) { sweep(test, &update_row, FIRST + POINTS); }
static void t_update_third(ctest_t *test) { sweep(test, &update_row, FIRST + 2 * POINTS); }
static void t_update_last(ctest_t *test) { sweep(test, &update_row, FIRST + 3 * POINTS); }
static void t_book_first(ctest_t *test) { sweep(test, &book_row, FIRST); }
static void t_book_second(ctest_t *test) { sweep(test, &book_row, FIRST + POINTS); }
static void t_book_third(ctest_t *test) { sweep(test, &book_row, FIRST + 2 * POINTS); }
static void t_book_last(ctest_t *test) { sweep(test, &book_row, FIRST + 3 * POINTS); }

CTEST_SUITE("d1_crash", {"read_first", t_read_first}, {"read_second", t_read_second}, {"read_third", t_read_third},
            {"read_last", t_read_last}, {"check_first", t_check_first}, {"check_second", t_check_second},
            {"check_third", t_check_third}, {"check_last", t_check_last}, {"update_first", t_update_first},
            {"update_second", t_update_second}, {"update_third", t_update_third}, {"update_last", t_update_last},
            {"book_first", t_book_first}, {"book_second", t_book_second}, {"book_third", t_book_third},
            {"book_last", t_book_last})
