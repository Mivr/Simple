#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static const char k_cyrillic_number[] = "Фактура №0000004711";

static invfx_world_t g_world;
static notify_raise_t g_raised;
static ev_t g_out[INVFX_FACTS_CAP];

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
}

static int32_t due(void) {
    return invfx_today() - 15;
}

static uint32_t overdue_invoice(uint32_t seed) {
    return invfx_invoice(&g_world, seed, due() - 10, due());
}

static unsigned tick(int64_t now_utc) {
    return invfx_tick_open(&g_world, now_utc, &g_raised);
}

static bool about(uint32_t invoice) {
    uint8_t subject[CLUB_ID_BYTES];
    club_id_from_u32(subject, invoice);
    return g_raised.kind == NOTIFY_KIND_INVOICE_UNPAID && memcmp(g_raised.subject, subject, CLUB_ID_BYTES) == 0;
}

static bool titled(const char *expected) {
    char padded[NOTIFY_TITLE_BYTES];
    memset(padded, 0, sizeof padded);
    memcpy(padded, expected, strlen(expected));
    return memcmp(g_raised.title, padded, sizeof padded) == 0;
}

static void t_an_overdue_invoice_raises_once_with_its_payload(ctest_t *test) {
    ev_t out[INVOICES_RAISE_PER_TICK];
    reset();
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    CHECK_EQ_U64(test, invfx_tick(&g_world, INVFX_NOW_UTC, out), 1);
    CHECK_EQ_U64(test, out[0].h.type, NOTIFY_RAISE);
    CHECK_EQ_U64(test, out[0].h.corr, 77);
    CHECK_EQ_U64(test, out[0].h.mono_ms, 4200);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 1);
    CHECK(test, about(1));
    CHECK_EQ_U64(test, g_raised.subsystem, 0x0E);
    CHECK_EQ_I64(test, g_raised.night, 0);
    CHECK_EQ_U64(test, g_raised.raised_utc, INVFX_NOW_UTC);
    CHECK_EQ_I64(test, g_raised.amount_cents, INVFX_GROSS);
    CHECK(test, titled("Unpaid invoice 0000004711"));
    CHECK(test, g_raised.reserved[0] == 0 && g_raised.reserved[4] == 0);
    CHECK_EQ_U64(test, notify_count(&g_world.notify), 1);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + 1), 0);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + INVFX_DAY_S), 0);
}

static void t_one_raise_per_tick_and_the_next_on_the_next_tick(ctest_t *test) {
    reset();
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    CHECK_EQ_U64(test, overdue_invoice(3), 3);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 1);
    CHECK(test, about(1));
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + 1), 1);
    CHECK(test, about(3));
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + 2), 0);
    CHECK_EQ_U64(test, notify_count(&g_world.notify), 2);
}

static void t_two_twins_are_notified_once_each(ctest_t *test) {
    reset();
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    CHECK_EQ_U64(test, overdue_invoice(2), 2);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 2), 1);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 1);
    CHECK(test, about(1));
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + 1), 1);
    CHECK(test, about(2));
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + 2), 0);
}

static void t_an_invoice_raised_before_is_skipped_for_the_next(ctest_t *test) {
    ev_t out[INVOICES_RAISE_PER_TICK];
    reset();
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 1);
    CHECK_EQ_U64(test, invfx_tick(&g_world, INVFX_NOW_UTC + 1, out), 0);
    CHECK_EQ_U64(test, overdue_invoice(2), 2);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + 2), 1);
    CHECK(test, about(2));
}

static void t_requested_paid_and_cancelled_requests(ctest_t *test) {
    invoices_payment_t payment;
    reset();
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    payment = invfx_payment(1, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED));
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_SET_PAYMENT, &payment, sizeof payment, g_out), g_out,
                               INVOICES_PAYMENT_SET));
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 0);
    invfx_set_request(&g_world, 1, PAYREQ_PAID);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 0);
    invfx_set_request(&g_world, 1, PAYREQ_CANCELLED);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 1);
    CHECK(test, about(1));
}

static void t_the_title_is_cut_on_a_character_boundary(ctest_t *test) {
    invfx_words_t words = invfx_words();
    invoices_reading_t reading;
    reset();
    CHECK_EQ_U64(test, invfx_add(&g_world, 1), 1);
    words.number = k_cyrillic_number;
    reading = invfx_reading(1, due() - 10, due());
    CHECK(test, invfx_read(&g_world, &reading, &words));
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 1);
    CHECK(test, titled("Unpaid invoice Фактура "));
}

static void t_an_invoice_without_a_number_is_titled_by_its_id(ctest_t *test) {
    invfx_words_t words = invfx_words();
    invoices_reading_t reading;
    reset();
    CHECK_EQ_U64(test, invfx_add(&g_world, 1), 1);
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    words.number = NULL;
    reading = invfx_reading(2, due() - 10, due());
    reading.currency = INVOICES_CURRENCY_BGN;
    reading.gross_cents = 85543;
    CHECK(test, invfx_read(&g_world, &reading, &words));
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 1);
    CHECK(test, titled("Unpaid invoice #2"));
    CHECK_EQ_I64(test, g_raised.amount_cents, 43737);
}

static void t_nothing_without_slices_or_a_valid_time(ctest_t *test) {
    const void *slices[5] = {&g_world.slice, &g_world.texts, &g_world.ledger, NULL, &g_world.payreq};
    ev_t event = invfx_tick_event(INVFX_NOW_UTC);
    ev_t out[INVOICES_RAISE_PER_TICK];
    rx_emit_t emit = {out, 0, INVOICES_RAISE_PER_TICK};
    invoices_file_t file;
    reset();
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    invoices_tick(slices, &event, &emit);
    CHECK_EQ_U64(test, emit.n, 0);
    invoices_tick(NULL, &event, &emit);
    CHECK_EQ_U64(test, emit.n, 0);
    CHECK_EQ_U64(test, invfx_tick(&g_world, 0, out), 0);
    CHECK_EQ_U64(test, invfx_tick(&g_world, (int64_t)UINT32_MAX + 1, out), 0);
    file = invfx_file(5, INVFX_NOW_UTC);
    event = invfx_ev(INVOICES_ADD_FILE, &file, sizeof file);
    slices[3] = &g_world.notify;
    invoices_tick(slices, &event, &emit);
    CHECK_EQ_U64(test, emit.n, 0);
    CHECK_EQ_U64(test, invfx_tick(&g_world, INVFX_NOW_UTC, out), 1);
}

CTEST_SUITE("invoices_tick",
    {"an_overdue_invoice_raises_once_with_its_payload", t_an_overdue_invoice_raises_once_with_its_payload},
    {"one_raise_per_tick_and_the_next_on_the_next_tick", t_one_raise_per_tick_and_the_next_on_the_next_tick},
    {"two_twins_are_notified_once_each", t_two_twins_are_notified_once_each},
    {"an_invoice_raised_before_is_skipped_for_the_next", t_an_invoice_raised_before_is_skipped_for_the_next},
    {"requested_paid_and_cancelled_requests", t_requested_paid_and_cancelled_requests},
    {"the_title_is_cut_on_a_character_boundary", t_the_title_is_cut_on_a_character_boundary},
    {"an_invoice_without_a_number_is_titled_by_its_id", t_an_invoice_without_a_number_is_titled_by_its_id},
    {"nothing_without_slices_or_a_valid_time", t_nothing_without_slices_or_a_valid_time})
