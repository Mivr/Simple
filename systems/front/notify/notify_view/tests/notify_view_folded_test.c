#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"
#include "systems/front/notify/notify_view/tests/notify_view_folded.h"

static const char key_note[] = "key renewed in the portal";

static bool fold_story(void) {
    folded_raise invoice = {NOTIFY_KIND_INVOICE_UNPAID, 31, 0, 41280, view_bench_local("2026-12-03", 9, 15), "Invoice 0000123 not paid"};
    folded_raise adapter = {NOTIFY_KIND_ADAPTER_FAILING, 4, 0, 0, view_bench_local("2026-11-20", 6, 0), "Card payments not synced 24 h"};
    folded_done done = {2, VB_ANA, view_bench_local("2026-11-20", 10, 42), key_note};
    return folded_open() && folded_person(VB_ANA, "Ana Petrova") && folded_person(VB_BORIS, "Boris Kolev") &&
           folded_opened(&invoice) && folded_opened(&adapter) && folded_closed(&done);
}

static bool hand_story(void) {
    view_bench_raise invoice = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, 31, view_bench_local("2026-12-03", 9, 15),
                                                   "Invoice 0000123 not paid");
    view_bench_raise adapter = view_bench_numbered(NOTIFY_KIND_ADAPTER_FAILING, 4, view_bench_local("2026-11-20", 6, 0),
                                                   "Card payments not synced 24 h");
    invoice.amount_cents = 41280;
    return view_bench_open() && view_bench_raise_one(&invoice) == 1 && view_bench_raise_one(&adapter) == 2 &&
           view_bench_close(2, VB_ANA, view_bench_local("2026-11-20", 10, 42), key_note);
}

static void t_a_list_built_by_the_folds_equals_the_one_built_by_hand(ctest_t *test) {
    const alerts_list *folded;
    CHECK(test, fold_story());
    folded = folded_list();
    CHECK(test, hand_story());
    CHECK_EQ_U64(test, folded->n_records, notify_view_bench_list()->n_records);
    CHECK_EQ_U64(test, folded->n_open, notify_view_bench_list()->n_open);
    CHECK_EQ_U64(test, folded->note_used, notify_view_bench_list()->note_used);
    CHECK(test, memcmp(folded->records, notify_view_bench_list()->records, 2 * sizeof folded->records[0]) == 0);
    CHECK(test, memcmp(folded->pool, notify_view_bench_list()->pool, sizeof key_note - 1u) == 0);
}

static void t_the_replies_read_the_same_from_the_folded_list(ctest_t *test) {
    notify_answered list = view_bench_listing(NOTIFY_SHOW_ALL, 0, NOTIFY_VIEW_NO_UPPER_DAY, 0);
    notify_answered again = view_bench_marked(NOTIFY_OUTCOME_UNCHANGED, 2, 1);
    static char by_hand[2048];
    static char by_folds[2048];
    CHECK(test, hand_story());
    strcpy(by_hand, view_bench_ok(&list));
    strcat(by_hand, view_bench_ok(&again));
    CHECK(test, fold_story());
    view_bench_adopt(folded_list(), folded_people());
    strcpy(by_folds, view_bench_ok(&list));
    strcat(by_folds, view_bench_ok(&again));
    CHECK_EQ_STR(test, by_folds, by_hand);
    CHECK(test, strstr(by_folds, " | done by Ana Petrova 2026-11-20 10:42 | note: key renewed in the portal\n") != NULL);
    CHECK(test, strstr(by_folds, "was already done by Ana Petrova 2026-11-20 10:42.\n") != NULL);
}

CTEST_SUITE("notify_view_folded",
            {"a_list_built_by_the_folds_equals_the_one_built_by_hand",
             t_a_list_built_by_the_folds_equals_the_one_built_by_hand},
            {"the_replies_read_the_same_from_the_folded_list", t_the_replies_read_the_same_from_the_folded_list})
