#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

static nfx_store_t g_store;
static ev_t g_first_fact;
static ev_t g_spare[NFX_FACTS_CAP];

static ev_t raise_event(uint16_t kind, uint32_t number) {
    notify_raise_t raise = nfx_raise(kind, number);
    ev_t event = nfx_ev(NOTIFY_RAISE, &raise, sizeof raise);
    event.h.corr = 77;
    event.h.mono_ms = 123456;
    return event;
}

static void t_the_first_raise_emits_opened_with_the_raise_fields(ctest_t *t) {
    ev_t input = raise_event(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    notify_raise_t raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    notify_opened_t opened;
    nfx_reset(&g_store);
    CHECK_EQ_U64(t, nfx_react(&g_store, &input), 1);
    CHECK_EQ_U64(t, nfx_fact(0)->h.type, NOTIFY_OPENED);
    CHECK_EQ_U64(t, nfx_fact(0)->h.ver, NOTIFY_TYPE_VERSION);
    CHECK_EQ_U64(t, nfx_fact(0)->h.corr, 77);
    CHECK_EQ_U64(t, nfx_fact(0)->h.mono_ms, 123456);
    memcpy(&opened, nfx_fact(0)->p.b, sizeof opened);
    CHECK_EQ_I64(t, opened.raised_utc, NFX_NOW);
    CHECK_EQ_I64(t, opened.amount_cents, raise.amount_cents);
    CHECK_EQ_MEM(t, opened.subject, CLUB_ID_BYTES, raise.subject, CLUB_ID_BYTES);
    CHECK_EQ_MEM(t, opened.title, NOTIFY_TITLE_BYTES, raise.title, NOTIFY_TITLE_BYTES);
    CHECK_EQ_I64(t, opened.night, NFX_NIGHT);
    CHECK_EQ_U64(t, opened.kind, NOTIFY_KIND_INVOICE_UNPAID);
    CHECK_EQ_U64(t, opened.reserved, 0);
    CHECK_EQ_U64(t, g_store.records.n_records, 0);
}

static void t_the_fold_opens_the_first_raise_as_id_one(ctest_t *t) {
    const notify_record_t *record;
    uint8_t subject[CLUB_ID_BYTES];
    nfx_reset(&g_store);
    nfx_subject(subject, NFX_SUBJECT);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT), 1);
    record = notify_get(&g_store.records, 1);
    CHECK(t, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(t, record->state, NOTIFY_STATE_OPEN);
    CHECK_EQ_U64(t, record->kind, NOTIFY_KIND_INVOICE_UNPAID);
    CHECK_EQ_I64(t, record->raised_utc, NFX_NOW);
    CHECK_EQ_I64(t, record->done_utc, 0);
    CHECK_EQ_U64(t, record->done_by, 0);
    CHECK(t, nfx_str_is(notify_title(record), "Invoice 0000123 not paid"));
    CHECK(t, notify_raised(&g_store.records, NOTIFY_KIND_INVOICE_UNPAID, subject));
    CHECK_EQ_U64(t, notify_open_count(&g_store.records), 1);
}

static unsigned react_count(uint16_t kind, uint32_t number) {
    ev_t input = raise_event(kind, number);
    return nfx_react(&g_store, &input);
}

static void t_a_second_raise_of_the_same_pair_emits_nothing_open_or_done(ctest_t *t) {
    nfx_reset(&g_store);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT), 1);
    CHECK_EQ_U64(t, react_count(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT), 0);
    CHECK_EQ_U64(t, nfx_mark(&g_store, 1, 0), NFX_ACCEPTED);
    CHECK_EQ_U64(t, react_count(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT), 0);
    CHECK_EQ_U64(t, notify_count(&g_store.records), 1);
}

static void t_the_same_subject_with_another_kind_opens_a_new_one(ctest_t *t) {
    nfx_reset(&g_store);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_PAYMENT_OVERDUE, NFX_SUBJECT), 1);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_CARD_GAP, NFX_SUBJECT), 2);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_CARD_GAP, NFX_SUBJECT + 1), 3);
    CHECK_EQ_U64(t, notify_open_count(&g_store.records), 3);
}

static void t_an_invalid_raise_emits_nothing(ctest_t *t) {
    notify_raise_t raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    ev_t input;
    nfx_reset(&g_store);
    raise.raised_utc = 0;
    input = nfx_ev(NOTIFY_RAISE, &raise, sizeof raise);
    CHECK_EQ_U64(t, nfx_react(&g_store, &input), 0);
    raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    raise.subsystem = 0;
    input = nfx_ev(NOTIFY_RAISE, &raise, sizeof raise);
    CHECK_EQ_U64(t, nfx_react(&g_store, &input), 0);
    input = raise_event(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    input.h.ver = NOTIFY_TYPE_VERSION + 1;
    CHECK_EQ_U64(t, nfx_react(&g_store, &input), 0);
    CHECK_EQ_U64(t, g_store.records.n_rejected, 0);
}

static void t_the_reactor_ignores_null_arguments_and_foreign_types(ctest_t *t) {
    ev_t input = raise_event(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    const void *missing_notes[2] = {&g_store.records, NULL};
    rx_emit_t out = {g_spare, 0, NFX_FACTS_CAP};
    nfx_reset(&g_store);
    notify_react(NULL, &input, &out);
    notify_react(missing_notes, &input, &out);
    CHECK_EQ_U64(t, out.n, 0);
    input.h.type = NOTIFY_OPENED;
    CHECK_EQ_U64(t, nfx_react(&g_store, &input), 0);
}

static void t_two_raises_in_one_input_are_folded_as_ids_one_and_two(ctest_t *t) {
    ev_t first = raise_event(NOTIFY_KIND_PAYMENT_OVERDUE, 4);
    ev_t second = raise_event(NOTIFY_KIND_INVOICE_UNPAID, 9);
    nfx_reset(&g_store);
    CHECK_EQ_U64(t, nfx_react(&g_store, &first), 1);
    g_first_fact = *nfx_fact(0);
    CHECK_EQ_U64(t, nfx_react(&g_store, &second), 1);
    CHECK_EQ_U64(t, g_first_fact.h.type, NOTIFY_OPENED);
    CHECK_EQ_U64(t, nfx_fact(0)->h.type, NOTIFY_OPENED);
    nfx_fold(&g_store, &g_first_fact);
    nfx_fold(&g_store, nfx_fact(0));
    CHECK_EQ_U64(t, g_store.records.n_records, 2);
    CHECK_EQ_U64(t, g_store.records.n_ignored, 0);
    CHECK_EQ_U64(t, notify_get(&g_store.records, 1)->kind, NOTIFY_KIND_PAYMENT_OVERDUE);
    CHECK_EQ_U64(t, notify_get(&g_store.records, 2)->kind, NOTIFY_KIND_INVOICE_UNPAID);
    CHECK_EQ_U64(t, notify_get(&g_store.records, 2)->subject[0], 9);
}

CTEST_SUITE("alerts_raise",
    {"the_first_raise_emits_opened_with_the_raise_fields", t_the_first_raise_emits_opened_with_the_raise_fields},
    {"the_fold_opens_the_first_raise_as_id_one", t_the_fold_opens_the_first_raise_as_id_one},
    {"a_second_raise_of_the_same_pair_emits_nothing_open_or_done",
     t_a_second_raise_of_the_same_pair_emits_nothing_open_or_done},
    {"the_same_subject_with_another_kind_opens_a_new_one", t_the_same_subject_with_another_kind_opens_a_new_one},
    {"an_invalid_raise_emits_nothing", t_an_invalid_raise_emits_nothing},
    {"the_reactor_ignores_null_arguments_and_foreign_types", t_the_reactor_ignores_null_arguments_and_foreign_types},
    {"two_raises_in_one_input_are_folded_as_ids_one_and_two",
     t_two_raises_in_one_input_are_folded_as_ids_one_and_two})
