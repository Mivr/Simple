#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthend/tests/mefx.h"

static monthend_slice_t g_slice;
static monthend_slice_t g_before;

static int32_t october(void) {
    return mefx_month("2026-10");
}

static void fold(uint16_t type, const void *payload, size_t bytes) {
    ev_t fact = mefx_ev(type, payload, bytes);
    monthend_fold(&g_slice, &fact);
}

static void remember(void) {
    memcpy(&g_before, &g_slice, sizeof g_before);
}

static bool only_one_more_rejected(void) {
    g_before.n_rejected++;
    return memcmp(&g_before, &g_slice, sizeof g_slice) == 0;
}

static void t_each_fact_folded_twice_gives_the_same_bytes(ctest_t *test) {
    monthend_mark_t mark = mefx_waiver(october(), MONTHEND_ITEM_CASH, 0, 0, "Counted twice");
    monthend_close_t closing = mefx_close(october());
    monthend_reopen_t reopen = mefx_reopen(october(), "Late invoice");
    monthend_class_t entry = mefx_class(mefx_eik_short, MONTHEND_CLASS_RENT);
    memset(&g_slice, 0, sizeof g_slice);
    fold(MONTHEND_MARKED, &mark, sizeof mark);
    fold(MONTHEND_CLASS_SET, &entry, sizeof entry);
    fold(MONTHEND_CLOSED, &closing, sizeof closing);
    remember();
    fold(MONTHEND_MARKED, &mark, sizeof mark);
    fold(MONTHEND_CLASS_SET, &entry, sizeof entry);
    fold(MONTHEND_CLOSED, &closing, sizeof closing);
    CHECK(test, memcmp(&g_before, &g_slice, sizeof g_slice) == 0);
    fold(MONTHEND_REOPENED, &reopen, sizeof reopen);
    remember();
    fold(MONTHEND_REOPENED, &reopen, sizeof reopen);
    CHECK(test, memcmp(&g_before, &g_slice, sizeof g_slice) == 0);
    CHECK_EQ_U64(test, monthend_month(&g_slice, october())->closes, 1);
    CHECK_EQ_U64(test, monthend_month(&g_slice, october())->reopens, 1);
    CHECK_EQ_U64(test, g_slice.n_rejected, 0);
}

static void t_a_second_close_with_other_figures_is_counted_and_ignored(ctest_t *test) {
    monthend_close_t closing = mefx_close(october());
    memset(&g_slice, 0, sizeof g_slice);
    fold(MONTHEND_CLOSED, &closing, sizeof closing);
    remember();
    closing.figures.bank_net_cents += 1;
    fold(MONTHEND_CLOSED, &closing, sizeof closing);
    CHECK(test, only_one_more_rejected());
}

static void t_a_reopen_of_an_open_or_unknown_month_is_counted_and_ignored(ctest_t *test) {
    monthend_reopen_t reopen = mefx_reopen(october(), "Nothing to reopen");
    monthend_close_t closing = mefx_close(october());
    memset(&g_slice, 0, sizeof g_slice);
    remember();
    fold(MONTHEND_REOPENED, &reopen, sizeof reopen);
    CHECK(test, only_one_more_rejected());
    fold(MONTHEND_CLOSED, &closing, sizeof closing);
    fold(MONTHEND_REOPENED, &reopen, sizeof reopen);
    remember();
    reopen.decided_utc += MEFX_DAY_S;
    fold(MONTHEND_REOPENED, &reopen, sizeof reopen);
    CHECK(test, only_one_more_rejected());
}

static void t_a_withdraw_of_nothing_or_a_malformed_fact_is_counted(ctest_t *test) {
    monthend_mark_t withdraw = mefx_mark(october(), MONTHEND_ITEM_CASH, MONTHEND_WITHDRAW, NULL);
    monthend_mark_t nobody = mefx_waiver(october(), MONTHEND_ITEM_CASH, 0, 0, "No person");
    monthend_class_t entry = mefx_class("301122331", MONTHEND_CLASS_RENT);
    monthend_close_t closing = mefx_close(october());
    ev_t wrong_version;
    memset(&g_slice, 0, sizeof g_slice);
    nobody.person = 0;
    closing.month_day += 1;
    remember();
    fold(MONTHEND_MARKED, &withdraw, sizeof withdraw);
    fold(MONTHEND_MARKED, &nobody, sizeof nobody);
    fold(MONTHEND_CLASS_SET, &entry, sizeof entry);
    fold(MONTHEND_CLOSED, &closing, sizeof closing);
    wrong_version = mefx_ev(MONTHEND_CLOSED, &closing, sizeof closing);
    wrong_version.h.ver = MONTHEND_TYPE_VERSION + 1;
    monthend_fold(&g_slice, &wrong_version);
    g_before.n_rejected += 4;
    CHECK(test, only_one_more_rejected());
}

static void t_rejected_facts_are_counted_and_other_events_ignored(ctest_t *test) {
    monthend_rejected_t rejected;
    monthend_mark_t command = mefx_waiver(october(), MONTHEND_ITEM_CASH, 0, 0, "A command, not a fact");
    memset(&rejected, 0, sizeof rejected);
    memset(&g_slice, 0, sizeof g_slice);
    fold(MONTHEND_REJECTED, &rejected, sizeof rejected);
    fold(MONTHEND_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(test, g_slice.n_rejected, 2);
    remember();
    fold(MONTHEND_MARK, &command, sizeof command);
    monthend_fold(NULL, NULL);
    monthend_fold(&g_slice, NULL);
    CHECK(test, memcmp(&g_before, &g_slice, sizeof g_slice) == 0);
}

static void t_a_class_removal_of_an_unknown_eik_leaves_the_slice(ctest_t *test) {
    monthend_class_t entry = mefx_class(mefx_eik_other, MONTHEND_CLASS_NONE);
    memset(&g_slice, 0, sizeof g_slice);
    remember();
    fold(MONTHEND_CLASS_SET, &entry, sizeof entry);
    CHECK(test, memcmp(&g_before, &g_slice, sizeof g_slice) == 0);
}

CTEST_SUITE("monthend_fold",
    {"each_fact_folded_twice_gives_the_same_bytes", t_each_fact_folded_twice_gives_the_same_bytes},
    {"a_second_close_with_other_figures_is_counted_and_ignored",
     t_a_second_close_with_other_figures_is_counted_and_ignored},
    {"a_reopen_of_an_open_or_unknown_month_is_counted_and_ignored",
     t_a_reopen_of_an_open_or_unknown_month_is_counted_and_ignored},
    {"a_withdraw_of_nothing_or_a_malformed_fact_is_counted",
     t_a_withdraw_of_nothing_or_a_malformed_fact_is_counted},
    {"rejected_facts_are_counted_and_other_events_ignored", t_rejected_facts_are_counted_and_other_events_ignored},
    {"a_class_removal_of_an_unknown_eik_leaves_the_slice", t_a_class_removal_of_an_unknown_eik_leaves_the_slice})
