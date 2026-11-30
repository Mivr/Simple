#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

static nfx_store_t g_store;

static bool open_all_but_one(void) {
    uint32_t number;
    nfx_reset(&g_store);
    for (number = 1; number < NOTIFY_CAP; number++) {
        if (nfx_open(&g_store, NOTIFY_KIND_INVOICE_UNPAID, number) != number) return false;
    }
    return true;
}

static void t_the_last_free_record_opens_as_id_2048(ctest_t *t) {
    CHECK(t, open_all_but_one());
    CHECK_EQ_U64(t, notify_free(&g_store.records), 1);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_CARD_GAP, NFX_NIGHT), NOTIFY_CAP);
    CHECK_EQ_U64(t, notify_free(&g_store.records), 0);
    CHECK_EQ_U64(t, notify_count(&g_store.records), NOTIFY_CAP);
    CHECK_EQ_U64(t, notify_get(&g_store.records, NOTIFY_CAP)->kind, NOTIFY_KIND_CARD_GAP);
}

static void t_a_raise_on_a_full_list_emits_nothing(ctest_t *t) {
    notify_raise_t raise = nfx_raise(NOTIFY_KIND_PAYMENT_OVERDUE, 1);
    ev_t input = nfx_ev(NOTIFY_RAISE, &raise, sizeof raise);
    CHECK(t, open_all_but_one());
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_CARD_GAP, NFX_NIGHT), NOTIFY_CAP);
    CHECK_EQ_U64(t, nfx_react(&g_store, &input), 0);
    CHECK_EQ_U64(t, g_store.records.n_rejected, 0);
    CHECK(t, !notify_raised(&g_store.records, NOTIFY_KIND_PAYMENT_OVERDUE, raise.subject));
}

static void t_an_opened_fact_beyond_the_cap_is_ignored(ctest_t *t) {
    notify_raise_t raise = nfx_raise(NOTIFY_KIND_PAYMENT_OVERDUE, 1);
    ev_t input = nfx_ev(NOTIFY_RAISE, &raise, sizeof raise);
    CHECK(t, open_all_but_one());
    CHECK_EQ_U64(t, nfx_react(&g_store, &input), 1);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_CARD_GAP, NFX_NIGHT), NOTIFY_CAP);
    nfx_fold(&g_store, nfx_fact(0));
    CHECK_EQ_U64(t, g_store.records.n_records, NOTIFY_CAP);
    CHECK_EQ_U64(t, g_store.records.n_ignored, 1);
    CHECK_EQ_U64(t, g_store.records.n_open, NOTIFY_CAP);
}

static void t_done_records_still_count_against_the_cap(ctest_t *t) {
    CHECK(t, open_all_but_one());
    CHECK_EQ_U64(t, nfx_mark(&g_store, 1, 0), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_CARD_GAP, NFX_NIGHT), NOTIFY_CAP);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_CARD_GAP, NFX_NIGHT + 1), 0);
    CHECK_EQ_U64(t, notify_open_count(&g_store.records), NOTIFY_CAP - 1);
    CHECK_EQ_U64(t, nfx_mark(&g_store, NOTIFY_CAP, 0), NFX_ACCEPTED);
}

CTEST_SUITE("alerts_capacity",
    {"the_last_free_record_opens_as_id_2048", t_the_last_free_record_opens_as_id_2048},
    {"a_raise_on_a_full_list_emits_nothing", t_a_raise_on_a_full_list_emits_nothing},
    {"an_opened_fact_beyond_the_cap_is_ignored", t_an_opened_fact_beyond_the_cap_is_ignored},
    {"done_records_still_count_against_the_cap", t_done_records_still_count_against_the_cap})
