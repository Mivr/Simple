#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/catalog/tests/bank_kit.h"

static void take(ctest_t *test, const ev_entry *entry, const char *name, int64_t value) {
    CHECK_EQ_I64(test, bank_kit_with(entry, name, value), EVCAT_VALID);
}

static void refuse(ctest_t *test, const ev_entry *entry, const char *name, int64_t value) {
    CHECK(test, bank_kit_with(entry, name, value) != EVCAT_VALID);
}

static void unbounded(ctest_t *test, const ev_entry *entry, const char *name) {
    const ev_field *field = bank_kit_field(entry, name);
    CHECK(test, field != NULL && !field->bounded);
}

static void t_request_payment_takes_what_the_ask_lets_through(ctest_t *test) {
    const ev_entry *entry = &bank_payreq_request_entry;
    refuse(test, entry, "amount_cents", 0);
    take(test, entry, "amount_cents", BANK_REQUEST_MAX_CENTS);
    refuse(test, entry, "amount_cents", BANK_REQUEST_MAX_CENTS + 1);
    refuse(test, entry, "due_day", BANK_DAY_MIN - 1);
    take(test, entry, "due_day", BANK_DAY_MAX);
    refuse(test, entry, "iban_len", BANK_IBAN_MIN - 1);
    take(test, entry, "iban_len", BANK_IBAN_MAX);
    take(test, entry, "invoice_count", BANK_INVOICES_MAX);
    refuse(test, entry, "invoice_count", BANK_INVOICES_MAX + 1);
    refuse(test, entry, "call.ticket.caller", 0);
}

static void t_request_payment_holds_its_invoice_ids_without_a_range(ctest_t *test) {
    const ev_entry *entry = &bank_payreq_request_entry;
    unbounded(test, entry, "invoices");
    CHECK_EQ_U64(test, bank_kit_field(entry, "invoices")->count, BANK_INVOICES_MAX);
    CHECK_EQ_U64(test, bank_kit_field(entry, "iban")->count, BANK_IBAN_MAX);
    CHECK_EQ_I64(test, bank_kit_with(entry, "reserved", 1), EVCAT_NOT_ZERO);
}

static void t_mark_paid_names_a_request_and_a_day(ctest_t *test) {
    const ev_entry *entry = &bank_payreq_mark_paid_entry;
    refuse(test, entry, "request", 0);
    take(test, entry, "request", BANK_REQUESTS_MAX);
    refuse(test, entry, "request", BANK_REQUESTS_MAX + 1);
    refuse(test, entry, "paid_day", 0);
    take(test, entry, "paid_day", BANK_DAY_MIN);
    refuse(test, entry, "paid_day", BANK_DAY_MAX + 1);
}

static void t_cancel_names_a_request(ctest_t *test) {
    const ev_entry *entry = &bank_payreq_cancel_entry;
    refuse(test, entry, "request", 0);
    take(test, entry, "request", BANK_REQUESTS_MAX);
    refuse(test, entry, "request", BANK_REQUESTS_MAX + 1);
    CHECK_EQ_I64(test, bank_kit_with(entry, "reserved", 1), EVCAT_NOT_ZERO);
    refuse(test, entry, "call.address.slot", 0);
}

static void t_answered_card_carries_the_dates_the_ask_resolved(ctest_t *test) {
    const ev_entry *entry = &bank_answered_card_entry;
    take(test, entry, "night", 0);
    take(test, entry, "from_day", BANK_DAY_MAX);
    refuse(test, entry, "to_day", BANK_DAY_MAX + 1);
    take(test, entry, "offset", BANK_PAYMENTS_OFFSET_MAX);
    refuse(test, entry, "offset", BANK_PAYMENTS_OFFSET_MAX + 1);
    take(test, entry, "dates_given", BANK_DATES_ALL);
    refuse(test, entry, "dates_given", BANK_DATES_ALL + 1);
    take(test, entry, "include_archived", 1);
    refuse(test, entry, "include_archived", 2);
}

static void t_answered_card_takes_the_outcomes_one_to_five(ctest_t *test) {
    const ev_entry *entry = &bank_answered_card_entry;
    CHECK_EQ_I64(test, bank_kit_field(entry, "text_bytes")->role, EV_TAIL_PART);
    refuse(test, entry, "outcome", 0);
    take(test, entry, "outcome", BANK_OUTCOME_BROKEN);
    refuse(test, entry, "outcome", BANK_OUTCOME_BROKEN + 1);
    take(test, entry, "text_bytes", BANK_ANSWERED_TEXT_MAX);
    refuse(test, entry, "text_bytes", BANK_ANSWERED_TEXT_MAX + 1);
}

static void t_answered_requests_names_the_refusal_and_the_module_reason(ctest_t *test) {
    const ev_entry *entry = &bank_answered_requests_entry;
    take(test, entry, "refusal", BANK_REFUSAL_MAX);
    refuse(test, entry, "refusal", BANK_REFUSAL_MAX + 1);
    take(test, entry, "module_reason", BANK_PAYREQ_REJECT_MAX);
    refuse(test, entry, "module_reason", BANK_PAYREQ_REJECT_MAX + 1);
    take(test, entry, "status", BANK_LIST_CANCELLED);
    refuse(test, entry, "status", BANK_LIST_CANCELLED + 1);
    refuse(test, entry, "outcome", 0);
    take(test, entry, "outcome", BANK_OUTCOME_BROKEN);
}

static void t_answered_requests_echoes_the_request_the_view_prints(ctest_t *test) {
    const ev_entry *entry = &bank_answered_requests_entry;
    take(test, entry, "request", 0);
    refuse(test, entry, "request", BANK_REQUESTS_MAX + 1);
    take(test, entry, "offset", BANK_REQUESTS_MAX);
    refuse(test, entry, "offset", BANK_REQUESTS_MAX + 1);
    take(test, entry, "invoice_count", BANK_INVOICES_MAX);
    refuse(test, entry, "invoice_count", BANK_INVOICES_MAX + 1);
    refuse(test, entry, "iban_len", BANK_IBAN_MAX + 1);
    refuse(test, entry, "amount_cents", BANK_REQUEST_MAX_CENTS + 1);
    refuse(test, entry, "paid_day", BANK_DAY_MAX + 1);
}

static void t_answered_requests_holds_ids_and_link_reasons_without_a_range(ctest_t *test) {
    const ev_entry *entry = &bank_answered_requests_entry;
    unbounded(test, entry, "invoice");
    unbounded(test, entry, "other_request");
    unbounded(test, entry, "invoices");
    unbounded(test, entry, "link_reasons");
    unbounded(test, entry, "account");
    CHECK_EQ_U64(test, bank_kit_field(entry, "link_reasons")->count, BANK_INVOICES_MAX);
    CHECK_EQ_U64(test, bank_kit_field(entry, "account")->count, BANK_ID_BYTES);
}

CTEST_SUITE("bank_calls",
            {"request_payment_takes_what_the_ask_lets_through", t_request_payment_takes_what_the_ask_lets_through},
            {"request_payment_holds_its_invoice_ids_without_a_range",
             t_request_payment_holds_its_invoice_ids_without_a_range},
            {"mark_paid_names_a_request_and_a_day", t_mark_paid_names_a_request_and_a_day},
            {"cancel_names_a_request", t_cancel_names_a_request},
            {"answered_card_carries_the_dates_the_ask_resolved", t_answered_card_carries_the_dates_the_ask_resolved},
            {"answered_card_takes_the_outcomes_one_to_five", t_answered_card_takes_the_outcomes_one_to_five},
            {"answered_requests_names_the_refusal_and_the_module_reason",
             t_answered_requests_names_the_refusal_and_the_module_reason},
            {"answered_requests_echoes_the_request_the_view_prints",
             t_answered_requests_echoes_the_request_the_view_prints},
            {"answered_requests_holds_ids_and_link_reasons_without_a_range",
             t_answered_requests_holds_ids_and_link_reasons_without_a_range})
