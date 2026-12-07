#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_bench.h"

static bench_record found;

static void expect_link_refused(ctest_t *test, const invoices_link_payment *link, const char *note, uint8_t reason) {
    CHECK_EQ_U64(test, bench_send_link(link, note), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_refusal(), reason);
    CHECK_EQ_U64(test, invoices_bench_rejected().command, INVOICES_COMMAND_SET_PAYMENT);
    CHECK_EQ_U64(test, invoices_bench_rejected().reference, link->entry);
    CHECK_EQ_U64(test, bench_list_answer().outcome, INVOICES_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_list_answer().refusal, reason);
}

static void expect_set_refused(ctest_t *test, const invoices_set_payment *set, const char *note, uint8_t reason) {
    CHECK_EQ_U64(test, bench_send_set(set, note), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_refusal(), reason);
    CHECK_EQ_U64(test, invoices_bench_rejected().reference, set->reference);
    CHECK_EQ_U64(test, invoices_bench_rejected().command, INVOICES_COMMAND_SET_PAYMENT);
}

static invoices_set_payment request_link(uint32_t invoice, uint32_t request) {
    invoices_set_payment set = {.invoice = invoice, .reference = request, .person = BENCH_PERSON,
                                .paid_by = INVOICES_PAID_BY_REQUEST};
    return set;
}

static void t_each_kind_of_link_is_stored(ctest_t *test) {
    invoices_link_payment link;
    invoices_payment_set made;
    invoices_set_payment set;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, bench_add_read(2), 2);
    CHECK_EQ_U64(test, bench_add_read(3), 3);
    link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, bench_ledger_entry(LEDGER_SHARED_OUT, 0), 0);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    CHECK(test, invoices_bench_find(INVOICES_PAYMENT_SET, 0, &found));
    memcpy(&made, found.bytes, sizeof made);
    CHECK_EQ_U64(test, made.reference, 1);
    CHECK_EQ_U64(test, made.person, BENCH_PERSON);
    CHECK_EQ_U64(test, bench_list_answer().entry, 1);
    CHECK_EQ_U64(test, bench_list_answer().result, INVOICES_RESULT_DONE);
    link = bench_link_of(2, INVOICES_PAID_ELSEWHERE, 0, 13);
    CHECK_EQ_U64(test, bench_send_link(&link, "paid by phone"), EVTEST_OK);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 2, INVOICES_FIELD_PERSON_NOTE), "paid by phone"));
    set = request_link(3, bench_bank_request(MONEY_BANK_REQUESTED));
    CHECK_EQ_U64(test, bench_send_set(&set, ""), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 3)->paid_by, INVOICES_PAID_BY_REQUEST);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->paid_by, INVOICES_PAID_BY_LEDGER);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 2)->paid_by, INVOICES_PAID_ELSEWHERE);
}

static void t_the_same_link_again_changes_nothing(ctest_t *test) {
    invoices_link_payment link;
    invoices_set_payment set;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, bench_ledger_entry(LEDGER_SHARED_OUT, 0), 0);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_list_answer().result, INVOICES_RESULT_UNCHANGED);
    CHECK_EQ_U64(test, bench_add_read(2), 2);
    set = request_link(2, bench_bank_request(MONEY_BANK_REQUESTED));
    CHECK_EQ_U64(test, bench_send_set(&set, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_send_set(&set, ""), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 0);
}

static void t_payment_refusals_for_bad_fields(ctest_t *test) {
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_BY_REQUEST, 1, 0);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, bench_ledger_entry(LEDGER_SHARED_OUT, 0), 1);
    expect_link_refused(test, &link, "", INVOICES_REJECT_BAD_FIELD);
    link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 0, 0);
    expect_link_refused(test, &link, "", INVOICES_REJECT_BAD_FIELD);
    link = bench_link_of(1, INVOICES_PAID_ELSEWHERE, 1, 4);
    expect_link_refused(test, &link, "cash", INVOICES_REJECT_BAD_FIELD);
    link = bench_link_of(1, INVOICES_PAID_ELSEWHERE, 0, 0);
    expect_link_refused(test, &link, "", INVOICES_REJECT_BAD_FIELD);
    link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 1, 4);
    expect_link_refused(test, &link, "cash", INVOICES_REJECT_BAD_FIELD);
    link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 1, 0);
    link.call.ticket.person = 0;
    expect_link_refused(test, &link, "", INVOICES_REJECT_BAD_FIELD);
    link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 1, 0);
    link.reserved[4] = 1;
    expect_link_refused(test, &link, "", INVOICES_REJECT_BAD_FIELD);
    link = bench_link_of(1, INVOICES_PAID_ELSEWHERE, 0, 4);
    expect_link_refused(test, &link, "c\x7fsh", INVOICES_REJECT_BAD_FIELD);
}

static void t_set_payment_refuses_bad_fields_without_an_answer(ctest_t *test) {
    invoices_set_payment set = request_link(1, 0);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    expect_set_refused(test, &set, "", INVOICES_REJECT_BAD_FIELD);
    set = request_link(1, 1);
    set.paid_by = INVOICES_PAID_ELSEWHERE + 1;
    expect_set_refused(test, &set, "", INVOICES_REJECT_BAD_FIELD);
    set = request_link(1, 1);
    set.person = 0;
    expect_set_refused(test, &set, "", INVOICES_REJECT_BAD_FIELD);
    set = request_link(1, 1);
    set.reserved = 1;
    expect_set_refused(test, &set, "", INVOICES_REJECT_BAD_FIELD);
    set = request_link(1, 1);
    set.note_len = 2;
    expect_set_refused(test, &set, "no", INVOICES_REJECT_BAD_FIELD);
    set = request_link(1, 1);
    expect_set_refused(test, &set, "", INVOICES_REJECT_UNKNOWN);
}

static void t_unknown_invoices_entries_and_requests(ctest_t *test) {
    invoices_link_payment link = bench_link_of(2, INVOICES_PAID_BY_LEDGER, 1, 0);
    invoices_set_payment set = request_link(1, 3);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, bench_ledger_entry(LEDGER_SHARED_OUT, 0), 1);
    expect_link_refused(test, &link, "", INVOICES_REJECT_UNKNOWN);
    link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 2, 0);
    expect_link_refused(test, &link, "", INVOICES_REJECT_UNKNOWN);
    link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, INVOICES_LEDGER_ENTRY_MAX + 1, 0);
    expect_link_refused(test, &link, "", INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bench_list_answer().entry, 0);
    CHECK_EQ_U64(test, bench_bank_request(MONEY_BANK_PAID), 1);
    expect_set_refused(test, &set, "", INVOICES_REJECT_UNKNOWN);
}

static void t_only_a_read_invoice_that_is_not_a_credit_note_is_payable(ctest_t *test) {
    bench_reading reading = bench_read_of(2);
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 1, 0);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_ledger_entry(LEDGER_SHARED_OUT, 0), 1);
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    expect_link_refused(test, &link, "", INVOICES_REJECT_NOT_PAYABLE);
    CHECK_EQ_U64(test, invoices_bench_add_file(2), 2);
    reading.reading.kind = INVOICES_KIND_CREDIT_NOTE;
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    link.invoice = 2;
    expect_link_refused(test, &link, "", INVOICES_REJECT_NOT_PAYABLE);
}

static void t_unusable_entries_and_requests(ctest_t *test) {
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 0, 0);
    invoices_set_payment set;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    link.entry = bench_ledger_entry(LEDGER_SHARED_OUT, LEDGER_SHARED_FLAG_VOIDED);
    expect_link_refused(test, &link, "", INVOICES_REJECT_UNUSABLE);
    link.entry = bench_ledger_entry(LEDGER_SHARED_IN, 0);
    expect_link_refused(test, &link, "", INVOICES_REJECT_UNUSABLE);
    set = request_link(1, bench_bank_request(MONEY_BANK_CANCELLED));
    expect_set_refused(test, &set, "", INVOICES_REJECT_UNUSABLE);
}

static void t_each_live_link_refuses_another(ctest_t *test) {
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 0, 0);
    invoices_link_payment other = bench_link_of(2, INVOICES_PAID_BY_LEDGER, 0, 0);
    invoices_link_payment elsewhere = bench_link_of(2, INVOICES_PAID_ELSEWHERE, 0, 4);
    invoices_set_payment set;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, bench_add_read(2), 2);
    CHECK_EQ_U64(test, bench_add_read(3), 3);
    link.entry = bench_ledger_entry(LEDGER_SHARED_OUT, 0);
    other.entry = bench_ledger_entry(LEDGER_SHARED_OUT, 0);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    link.entry = other.entry;
    expect_link_refused(test, &link, "", INVOICES_REJECT_ALREADY_LINKED);
    CHECK_EQ_U64(test, bench_send_link(&elsewhere, "cash"), EVTEST_OK);
    expect_link_refused(test, &other, "", INVOICES_REJECT_ALREADY_LINKED);
    expect_link_refused(test, &elsewhere, "cash", INVOICES_REJECT_ALREADY_LINKED);
    set = request_link(3, bench_bank_request(MONEY_BANK_REQUESTED));
    CHECK_EQ_U64(test, bench_send_set(&set, ""), EVTEST_OK);
    other.invoice = 3;
    expect_link_refused(test, &other, "", INVOICES_REJECT_ALREADY_LINKED);
}

static void t_a_dead_link_is_replaced(ctest_t *test) {
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 0, 0);
    invoices_set_payment set;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    link.entry = bench_ledger_entry(LEDGER_SHARED_OUT, 0);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    bench_ledger_image()->entries[0].flags = LEDGER_SHARED_FLAG_VOIDED;
    link.entry = bench_ledger_entry(LEDGER_SHARED_OUT, 0);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->paid_ref, 2);
    set = request_link(1, bench_bank_request(MONEY_BANK_CANCELLED));
    bench_ledger_image()->entries[1].flags = LEDGER_SHARED_FLAG_VOIDED;
    bench_bank_image()->request[0].status = MONEY_BANK_REQUESTED;
    CHECK(test, bench_push());
    CHECK_EQ_U64(test, bench_send_set(&set, ""), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->paid_by, INVOICES_PAID_BY_REQUEST);
}

static void t_an_unlink_needs_a_link_that_is_not_an_active_request(ctest_t *test) {
    invoices_set_payment set;
    invoices_link_payment link = bench_link_of(2, INVOICES_PAID_BY_LEDGER, 0, 0);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, bench_add_read(2), 2);
    CHECK_EQ_U64(test, bench_send_unlink(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_NOT_LINKED);
    set = request_link(1, bench_bank_request(MONEY_BANK_PAID));
    CHECK_EQ_U64(test, bench_send_set(&set, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_send_unlink(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_REQUEST_ACTIVE);
    link.entry = bench_ledger_entry(LEDGER_SHARED_OUT, 0);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    CHECK_EQ_U64(test, bench_send_unlink(2), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_PAYMENT_SET), 1);
    CHECK_EQ_U64(test, bench_list_answer().pay_before, INVOICES_PAY_PAID);
    CHECK_EQ_U64(test, bench_list_answer().entry, link.entry);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 2)->paid_by, INVOICES_PAID_BY_NONE);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_invoices(), 2, NULL), INVOICES_PAY_UNPAID);
}

static void t_an_unlink_with_reserved_bytes_is_a_bad_field(ctest_t *test) {
    invoices_unlink_payment unlink = {.call = invoices_bench_call(BENCH_PERSON), .invoice = 1, .reserved = 1};
    bench_parts parts = {.kind = INVOICES_UNLINK_PAYMENT, .fixed = &unlink, .fixed_bytes = sizeof unlink};
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, bench_send_parts(&parts), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
    unlink.reserved = 0;
    parts.texts[0] = "x";
    CHECK_EQ_U64(test, bench_send_parts(&parts), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_list_answer().pay_before, 0);
}

CTEST_SUITE("invoices_payment",
    {"each_kind_of_link_is_stored", t_each_kind_of_link_is_stored},
    {"the_same_link_again_changes_nothing", t_the_same_link_again_changes_nothing},
    {"payment_refusals_for_bad_fields", t_payment_refusals_for_bad_fields},
    {"set_payment_refuses_bad_fields_without_an_answer", t_set_payment_refuses_bad_fields_without_an_answer},
    {"unknown_invoices_entries_and_requests", t_unknown_invoices_entries_and_requests},
    {"only_a_read_invoice_that_is_not_a_credit_note_is_payable", t_only_a_read_invoice_that_is_not_a_credit_note_is_payable},
    {"unusable_entries_and_requests", t_unusable_entries_and_requests},
    {"each_live_link_refuses_another", t_each_live_link_refuses_another},
    {"a_dead_link_is_replaced", t_a_dead_link_is_replaced},
    {"an_unlink_needs_a_link_that_is_not_an_active_request", t_an_unlink_needs_a_link_that_is_not_an_active_request},
    {"an_unlink_with_reserved_bytes_is_a_bad_field", t_an_unlink_with_reserved_bytes_is_a_bad_field})
