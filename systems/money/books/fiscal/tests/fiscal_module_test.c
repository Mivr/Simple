#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { TILL = 1, CARD = 482000, TIPS = 12000 };

static fiscal_book empty;
static fiscal_book kept;
static fiscal_compare compared;

static int32_t november(void) {
    return bench_month("2026-11");
}

static void t_payloads_have_the_contract_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(books_fiscal_device_set), 72);
    CHECK_EQ_U64(test, sizeof(books_fiscal_report_set), 72);
    CHECK_EQ_U64(test, sizeof(books_fiscal_rejected), 16);
    CHECK_EQ_U64(test, sizeof(fiscal_book), FISCAL_BOOK_BYTES);
    CHECK_EQ_U64(test, sizeof(fiscal_expected), 88);
    CHECK_EQ_U64(test, sizeof(fiscal_device_check), 96);
    CHECK_EQ_U64(test, sizeof(fiscal_compare), 344);
    CHECK_EQ_U64(test, sizeof(fiscal_register_month), 88);
}

static void t_device_fields_sit_at_their_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(books_fiscal_device_set, pos_register), 2);
    CHECK_EQ_U64(test, offsetof(books_fiscal_device_set, from_day), 4);
    CHECK_EQ_U64(test, offsetof(books_fiscal_device_set, to_day), 8);
    CHECK_EQ_U64(test, offsetof(books_fiscal_device_set, vendor), 15);
    CHECK_EQ_U64(test, offsetof(books_fiscal_device_set, serial), 16);
    CHECK_EQ_U64(test, offsetof(books_fiscal_device_set, memory), 32);
    CHECK_EQ_U64(test, offsetof(books_fiscal_device_set, label), 48);
    CHECK_EQ_U64(test, offsetof(books_fiscal_device_set, mirror), 64);
}

static void t_report_fields_sit_at_their_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(books_fiscal_report_set, currency), 2);
    CHECK_EQ_U64(test, offsetof(books_fiscal_report_set, month_day), 4);
    CHECK_EQ_U64(test, offsetof(books_fiscal_report_set, file), 8);
    CHECK_EQ_U64(test, offsetof(books_fiscal_report_set, first_z), 12);
    CHECK_EQ_U64(test, offsetof(books_fiscal_report_set, last_z), 16);
    CHECK_EQ_U64(test, offsetof(books_fiscal_report_set, source), 22);
    CHECK_EQ_U64(test, offsetof(books_fiscal_report_set, z_count), 23);
    CHECK_EQ_U64(test, offsetof(books_fiscal_report_set, amounts), 24);
    CHECK_EQ_U64(test, offsetof(books_fiscal_report_set, rates), 64);
    CHECK_EQ_U64(test, offsetof(books_fiscal_rejected, reason), 8);
    CHECK_EQ_U64(test, offsetof(books_fiscal_rejected, source), 9);
}

static void t_the_slice_keeps_its_counters_at_the_end(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(fiscal_book, reports), 576);
    CHECK_EQ_U64(test, offsetof(fiscal_book, closed), 74304);
    CHECK_EQ_U64(test, offsetof(fiscal_book, n_devices), 74456);
    CHECK_EQ_U64(test, offsetof(fiscal_book, n_reports), 74460);
    CHECK_EQ_U64(test, offsetof(fiscal_book, n_rejected), 74464);
}

static bool emits_are(const ev_handler *handler, uint16_t fact) {
    if (handler->emit_count != 3) return false;
    if (handler->emits[0].kind != fact || handler->emits[0].most != 1) return false;
    if (handler->emits[1].kind != BOOKS_FISCAL_REJECTED || handler->emits[1].most != 1) return false;
    return handler->emits[2].kind == BOOKS_ANSWERED_DEVICES && handler->emits[2].most == 1;
}

static void t_two_requests_and_three_facts_are_declared(ctest_t *test) {
    CHECK(test, strcmp(fiscal_module.name, "books.fiscal") == 0);
    CHECK_EQ_U64(test, fiscal_module.handler_count, 2);
    CHECK_EQ_U64(test, fiscal_module.handlers[0].kind, BOOKS_MONTHEND_SET_DEVICE);
    CHECK_EQ_U64(test, fiscal_module.handlers[0].least, sizeof(books_monthend_set_device));
    CHECK_EQ_U64(test, fiscal_module.handlers[1].kind, BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT);
    CHECK_EQ_U64(test, fiscal_module.handlers[1].least, sizeof(books_monthend_submit_fiscal_report));
    CHECK(test, emits_are(&fiscal_module.handlers[0], BOOKS_FISCAL_DEVICE_SET));
    CHECK(test, emits_are(&fiscal_module.handlers[1], BOOKS_FISCAL_REPORT_SET));
}

static void t_the_module_folds_its_slice_and_reads_monthend(ctest_t *test) {
    const ev_selector *selector = &fiscal_module.selectors[0];
    CHECK_EQ_U64(test, fiscal_module.selector_count, 1);
    CHECK(test, strcmp(selector->name, "books.fiscal") == 0);
    CHECK_EQ_U64(test, selector->bytes, sizeof(fiscal_book));
    CHECK_EQ_U64(test, selector->fold_count, 5);
    CHECK_EQ_U64(test, selector->folds[2].kind, BOOKS_FISCAL_REJECTED);
    CHECK_EQ_U64(test, selector->folds[3].kind, BOOKS_MONTHEND_CLOSED);
    CHECK_EQ_U64(test, selector->folds[4].kind, BOOKS_MONTHEND_REOPENED);
    CHECK_EQ_U64(test, fiscal_module.read_count, 1);
    CHECK(test, strcmp(fiscal_module.reads[0].selector, "books.fiscal") == 0);
    CHECK_EQ_U64(test, fiscal_module.state_bytes, sizeof(fiscal_state));
}

static void t_an_empty_slice_holds_nothing(ctest_t *test) {
    const books_fiscal_device_set *found[FISCAL_DEVICES_CAP];
    fiscal_key key = bench_key(1, BOOKS_REPORT_VAT, november(), BOOKS_REPORT_PRINTED);
    memset(&empty, 0, sizeof empty);
    CHECK(test, fiscal_device(&empty, 1) == NULL);
    CHECK_EQ_U64(test, fiscal_devices(&empty, found, FISCAL_DEVICES_CAP), 0);
    CHECK(test, fiscal_device_by_serial(&empty, core_str_from_cstr("XB000101"), november()) == NULL);
    CHECK(test, !fiscal_active(&empty, 1, november()));
    CHECK(test, fiscal_report(&empty, &key) == NULL);
    CHECK(test, !fiscal_month_closed(&empty, november()));
}

static void t_null_inputs_give_nothing(ctest_t *test) {
    const books_fiscal_device_set *found[1];
    fiscal_key key = bench_key(1, BOOKS_REPORT_VAT, november(), BOOKS_REPORT_PRINTED);
    CHECK(test, fiscal_device(NULL, 1) == NULL);
    CHECK_EQ_U64(test, fiscal_devices(NULL, found, 1), 0);
    CHECK_EQ_U64(test, fiscal_devices(&empty, NULL, 1), 0);
    CHECK(test, fiscal_device_by_serial(NULL, core_str_from_cstr("XB000101"), november()) == NULL);
    CHECK(test, !fiscal_active(NULL, 1, november()));
    CHECK(test, fiscal_report(NULL, &key) == NULL);
    CHECK(test, fiscal_report(&empty, NULL) == NULL);
}

static void t_null_inputs_to_the_checks_give_false(ctest_t *test) {
    fiscal_month month = {.month_day = november(), .register_kind = BOOKS_REGISTER_BAR};
    fiscal_device_check check;
    CHECK(test, !fiscal_vat_ok(NULL));
    CHECK(test, !fiscal_expected_of(NULL, BOOKS_REGISTER_BAR, november(), NULL));
    CHECK(test, !fiscal_device_check_of(NULL, 1, november(), &check));
    CHECK(test, !fiscal_compare_of(NULL, NULL, &month, NULL));
    CHECK(test, !fiscal_compare_of(&empty, fiscal_bench_sales(), NULL, &compared));
    CHECK(test, !fiscal_register_month_of(NULL, NULL, &month, NULL));
}

static void t_the_three_modules_open_together(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, fiscal_bench_open());
    CHECK(test, evtest_state(&fiscal_bench_kit()->bench, "books.fiscal", &bytes) == fiscal_bench_book());
    CHECK_EQ_U64(test, bytes, sizeof(fiscal_book));
}

static bool put_till_and_reports(void) {
    bench_spec spec = {"bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, bench_month("2026-06")};
    books_fiscal_device_set till = bench_device(&spec);
    bench_where printed = bench_at_month(TILL, november(), BOOKS_REPORT_PRINTED);
    books_fiscal_report_set payments = bench_payments(printed, 0, CARD);
    books_fiscal_report_set vat = bench_vat(printed, TIPS, CARD - TIPS);
    money_sales_receipt sale = fiscal_bench_sale(1, fiscal_bench_day("2026-11-21"), MONEY_REG_BAR, CARD);
    sale.tip_cents = TIPS;
    return bench_put_sale(&sale) && bench_add_device(&till) && bench_put_report(&payments) && bench_put_report(&vat);
}

static uint8_t a_month_closed_then_a_late_report(void) {
    books_fiscal_report_set late = bench_payments(bench_at_month(TILL, november(), BOOKS_REPORT_PRINTED), 100, CARD);
    if (!fiscal_bench_open() || !put_till_and_reports() || !bench_close_month(november())) return BENCH_ODD;
    return bench_report_outcome(&late);
}

static void t_a_closed_month_refuses_a_late_report_through_the_hub(ctest_t *test) {
    books_answered answered;
    CHECK_EQ_U64(test, a_month_closed_then_a_late_report(), BOOKS_FISCAL_REJECT_CLOSED);
    answered = fiscal_bench_answered();
    CHECK_EQ_U64(test, fiscal_bench_kind(0), BOOKS_FISCAL_REJECTED);
    CHECK_EQ_U64(test, fiscal_bench_kind(1), BOOKS_ANSWERED_DEVICES);
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answered.reason, BOOKS_FISCAL_REJECT_CLOSED);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_reports, 2);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, 1);
}

static void t_the_reports_compare_with_the_mirrored_receipts(ctest_t *test) {
    fiscal_month month = {.month_day = november(), .register_kind = BOOKS_REGISTER_BAR};
    CHECK_EQ_U64(test, a_month_closed_then_a_late_report(), BOOKS_FISCAL_REJECT_CLOSED);
    CHECK(test, fiscal_compare_of(fiscal_bench_book(), fiscal_bench_sales(), &month, &compared));
    CHECK_EQ_I64(test, compared.expected.card_cents, CARD);
    CHECK_EQ_I64(test, compared.vat_difference[FISCAL_GROUP_A], 0);
    CHECK_EQ_I64(test, compared.payments_difference[FISCAL_PAY_TOTAL], 0);
    CHECK_EQ_U64(test, compared.in_order, 1);
}

static void t_replaying_the_logged_facts_rebuilds_the_slices(ctest_t *test) {
    CHECK_EQ_U64(test, a_month_closed_then_a_late_report(), BOOKS_FISCAL_REJECT_CLOSED);
    CHECK(test, fiscal_bench_refold_same());
    CHECK(test, fiscal_month_closed(fiscal_bench_book(), november()));
}

static void t_a_refused_step_leaves_the_book_as_it_was(ctest_t *test) {
    bench_spec spec = {"bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, bench_month("2026-06")};
    books_fiscal_device_set till = bench_device(&spec);
    CHECK(test, fiscal_bench_open());
    memcpy(&kept, fiscal_bench_book(), sizeof kept);
    fiscal_bench_refusing(true);
    CHECK_EQ_U64(test, bench_device_outcome(&till), BENCH_STEP_FAILED);
    CHECK_EQ_U64(test, evtest_kit_refusal(fiscal_bench_kit()).reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK(test, memcmp(&kept, fiscal_bench_book(), sizeof kept) == 0);
    fiscal_bench_refusing(false);
    CHECK_EQ_U64(test, bench_device_outcome(&till), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_devices, 1);
}

CTEST_SUITE("fiscal_module",
    {"payloads_have_the_contract_sizes", t_payloads_have_the_contract_sizes},
    {"device_fields_sit_at_their_offsets", t_device_fields_sit_at_their_offsets},
    {"report_fields_sit_at_their_offsets", t_report_fields_sit_at_their_offsets},
    {"the_slice_keeps_its_counters_at_the_end", t_the_slice_keeps_its_counters_at_the_end},
    {"two_requests_and_three_facts_are_declared", t_two_requests_and_three_facts_are_declared},
    {"the_module_folds_its_slice_and_reads_monthend", t_the_module_folds_its_slice_and_reads_monthend},
    {"an_empty_slice_holds_nothing", t_an_empty_slice_holds_nothing},
    {"null_inputs_give_nothing", t_null_inputs_give_nothing},
    {"null_inputs_to_the_checks_give_false", t_null_inputs_to_the_checks_give_false},
    {"the_three_modules_open_together", t_the_three_modules_open_together},
    {"a_closed_month_refuses_a_late_report_through_the_hub", t_a_closed_month_refuses_a_late_report_through_the_hub},
    {"the_reports_compare_with_the_mirrored_receipts", t_the_reports_compare_with_the_mirrored_receipts},
    {"replaying_the_logged_facts_rebuilds_the_slices", t_replaying_the_logged_facts_rebuilds_the_slices},
    {"a_refused_step_leaves_the_book_as_it_was", t_a_refused_step_leaves_the_book_as_it_was})
