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

static void t_the_mirror_inputs_of_cardpay_bound_nothing_the_handler_judges(ctest_t *test) {
    const ev_entry *sale = &bank_cardpay_put_sale_entry;
    take(test, sale, "night", 0);
    take(test, sale, "status", 99);
    take(test, sale, "amount_cents", INT32_MIN);
    take(test, sale, "ins_utc", INT64_MIN);
    unbounded(test, sale, "flags");
    unbounded(test, &bank_cardpay_put_taken_up_to_entry, "up_to_utc");
    CHECK_EQ_I64(test, bank_kit_with(sale, "reserved", 1), EVCAT_NOT_ZERO);
}

static void t_the_mirror_inputs_of_wallet_bound_nothing_the_handler_judges(ctest_t *test) {
    unbounded(test, &bank_wallet_put_balance_entry, "currency");
    unbounded(test, &bank_wallet_put_beneficiary_entry, "iban_len");
    unbounded(test, &bank_wallet_put_beneficiary_entry, "flags");
    unbounded(test, &bank_wallet_put_beneficiary_name_entry, "field");
    unbounded(test, &bank_wallet_put_txn_entry, "text_len");
    CHECK_EQ_I64(test, bank_kit_with(&bank_wallet_put_balance_entry, "reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, bank_kit_with(&bank_wallet_put_beneficiary_entry, "reserved", 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, bank_kit_with(&bank_wallet_put_beneficiary_name_entry, "reserved", 1), EVCAT_NOT_ZERO);
}

static void t_sale_set_takes_the_nights_statuses_and_amounts_the_reactor_took(ctest_t *test) {
    const ev_entry *entry = &bank_cardpay_sale_set_entry;
    take(test, entry, "night", BANK_DAY_MAX);
    refuse(test, entry, "night", BANK_DAY_MAX + 1);
    refuse(test, entry, "night", BANK_DAY_MIN - 1);
    take(test, entry, "status", BANK_SALE_OTHER);
    refuse(test, entry, "status", 0);
    take(test, entry, "flags", BANK_SALE_FLAGS_ALL);
    refuse(test, entry, "flags", BANK_SALE_FLAGS_ALL + 1);
    take(test, entry, "amount_cents", -BANK_SALE_MAX_CENTS);
    refuse(test, entry, "amount_cents", BANK_SALE_MAX_CENTS + 1);
    refuse(test, entry, "tip_cents", -1);
    refuse(test, entry, "commission_cents", BANK_SALE_MAX_CENTS + 1);
    refuse(test, entry, "ins_utc", 0);
    unbounded(test, entry, "type");
}

static void t_taken_up_to_holds_the_second_before_the_night_after_the_last(ctest_t *test) {
    const ev_entry *entry = &bank_cardpay_taken_up_to_entry;
    refuse(test, entry, "up_to_utc", 0);
    take(test, entry, "up_to_utc", 1);
    take(test, entry, "up_to_utc", 4102480799LL);
    refuse(test, entry, "up_to_utc", 4102480800LL);
}

static void t_cardpay_rejected_names_a_command_and_an_old_reason(ctest_t *test) {
    const ev_entry *entry = &bank_cardpay_rejected_entry;
    take(test, entry, "command", BANK_CARDPAY_COMMANDS);
    refuse(test, entry, "command", 0);
    refuse(test, entry, "command", BANK_CARDPAY_COMMANDS + 1);
    take(test, entry, "reason", BANK_CARDPAY_REJECT_FULL);
    refuse(test, entry, "reason", BANK_CARDPAY_REJECT_MAX + 1);
    unbounded(test, entry, "night");
}

static void t_balance_set_takes_a_currency_a_flag_and_the_balance_limits(ctest_t *test) {
    const ev_entry *entry = &bank_wallet_balance_set_entry;
    refuse(test, entry, "currency", 0);
    take(test, entry, "currency", BANK_CURRENCY_MAX);
    refuse(test, entry, "currency", BANK_CURRENCY_MAX + 1);
    take(test, entry, "primary", 1);
    refuse(test, entry, "primary", 2);
    take(test, entry, "amount_cents", -BANK_BALANCE_MAX_CENTS);
    refuse(test, entry, "available_cents", BANK_BALANCE_MAX_CENTS + 1);
    refuse(test, entry, "overdraft_cents", -BANK_BALANCE_MAX_CENTS - 1);
    refuse(test, entry, "changed_utc", 0);
}

static void t_beneficiary_set_takes_the_archived_and_gone_flags_only(ctest_t *test) {
    const ev_entry *entry = &bank_wallet_beneficiary_set_entry;
    take(test, entry, "flags", BANK_BENEFICIARY_ARCHIVED | BANK_BENEFICIARY_GONE);
    refuse(test, entry, "flags", BANK_BENEFICIARY_NAME_CUT);
    take(test, entry, "iban_len", BANK_IBAN_MIN);
    refuse(test, entry, "iban_len", BANK_IBAN_MIN - 1);
    refuse(test, entry, "iban_len", BANK_IBAN_MAX + 1);
    take(test, entry, "currency", 0);
    refuse(test, entry, "currency", BANK_CURRENCY_MAX + 1);
}

static void t_beneficiary_named_takes_one_of_the_two_names_and_a_cut_mark(ctest_t *test) {
    const ev_entry *entry = &bank_wallet_beneficiary_named_entry;
    refuse(test, entry, "field", 0);
    take(test, entry, "field", BANK_NAME_FRIENDLY);
    refuse(test, entry, "field", BANK_NAME_FRIENDLY + 1);
    take(test, entry, "flags", BANK_NAME_CUT);
    refuse(test, entry, "flags", BANK_NAME_CUT + 1);
    take(test, entry, "len", BANK_NAME_MAX);
    refuse(test, entry, "len", BANK_NAME_MAX + 1);
}

static void t_txn_set_takes_a_text_of_20_bytes_and_the_balance_limits(ctest_t *test) {
    const ev_entry *entry = &bank_wallet_txn_set_entry;
    take(test, entry, "text_len", BANK_TXN_TEXT_MAX);
    refuse(test, entry, "text_len", BANK_TXN_TEXT_MAX + 1);
    refuse(test, entry, "created_utc", 0);
    refuse(test, entry, "amount_cents", BANK_BALANCE_MAX_CENTS + 1);
    refuse(test, entry, "balance_after_cents", -BANK_BALANCE_MAX_CENTS - 1);
    unbounded(test, entry, "subtype");
    unbounded(test, entry, "wallet");
}

static void t_wallet_rejected_names_a_command_and_an_old_reason(ctest_t *test) {
    const ev_entry *entry = &bank_wallet_rejected_entry;
    take(test, entry, "command", BANK_WALLET_COMMANDS);
    refuse(test, entry, "command", BANK_WALLET_COMMANDS + 1);
    take(test, entry, "reason", BANK_WALLET_REJECT_FULL);
    refuse(test, entry, "reason", 0);
    CHECK_EQ_I64(test, bank_kit_with(entry, "reserved2", 1), EVCAT_NOT_ZERO);
}

static void t_added_carries_its_reason_as_the_tail_and_a_missing_mark(ctest_t *test) {
    const ev_entry *entry = &bank_payreq_added_entry;
    CHECK_EQ_I64(test, bank_kit_field(entry, "reason_len")->role, EV_TAIL_PART);
    take(test, entry, "reason_len", BANK_REASON_MAX);
    refuse(test, entry, "reason_len", BANK_REASON_MAX + 1);
    take(test, entry, "text_missing", 1);
    refuse(test, entry, "text_missing", 2);
    refuse(test, entry, "request", 0);
    refuse(test, entry, "request", BANK_REQUESTS_MAX + 1);
    refuse(test, entry, "requested_by", 0);
    refuse(test, entry, "amount_cents", 0);
    refuse(test, entry, "due_day", BANK_DAY_MAX + 1);
    refuse(test, entry, "iban_len", BANK_IBAN_MAX + 1);
}

static void t_reason_set_is_a_reason_that_changes_alone(ctest_t *test) {
    const ev_entry *entry = &bank_payreq_reason_set_entry;
    CHECK_EQ_I64(test, bank_kit_field(entry, "text_bytes")->role, EV_TAIL_PART);
    take(test, entry, "text_bytes", BANK_REASON_MAX);
    refuse(test, entry, "text_bytes", 0);
    refuse(test, entry, "text_bytes", BANK_REASON_MAX + 1);
    refuse(test, entry, "request", BANK_REQUESTS_MAX + 1);
}

static void t_payment_marked_names_who_marked_it_and_how_it_was_paid(ctest_t *test) {
    const ev_entry *entry = &bank_payreq_payment_marked_entry;
    take(test, entry, "paid_by", BANK_PAID_BY_WALLET);
    refuse(test, entry, "paid_by", 0);
    refuse(test, entry, "paid_by", BANK_PAID_BY_WALLET + 1);
    refuse(test, entry, "marked_by", 0);
    refuse(test, entry, "paid_day", BANK_DAY_MIN - 1);
    take(test, entry, "paid_day", BANK_DAY_MAX);
    CHECK_EQ_U64(test, bank_kit_field(entry, "txn")->count, 16);
}

static void t_cancel_recorded_names_the_request_and_the_person(ctest_t *test) {
    const ev_entry *entry = &bank_payreq_cancel_recorded_entry;
    take(test, entry, "request", BANK_REQUESTS_MAX);
    refuse(test, entry, "request", 0);
    refuse(test, entry, "cancelled_by", 0);
    take(test, entry, "cancelled_by", UINT32_MAX);
}

static void t_payreq_rejected_names_a_command_and_an_old_reason(ctest_t *test) {
    const ev_entry *entry = &bank_payreq_rejected_entry;
    take(test, entry, "command", BANK_PAYREQ_COMMANDS);
    refuse(test, entry, "command", 0);
    take(test, entry, "reason", BANK_PAYREQ_REJECT_TEXT_DONE);
    refuse(test, entry, "reason", BANK_PAYREQ_REJECT_MAX + 1);
    unbounded(test, entry, "request");
}

CTEST_SUITE("bank_facts",
            {"the_mirror_inputs_of_cardpay_bound_nothing_the_handler_judges",
             t_the_mirror_inputs_of_cardpay_bound_nothing_the_handler_judges},
            {"the_mirror_inputs_of_wallet_bound_nothing_the_handler_judges",
             t_the_mirror_inputs_of_wallet_bound_nothing_the_handler_judges},
            {"sale_set_takes_the_nights_statuses_and_amounts_the_reactor_took",
             t_sale_set_takes_the_nights_statuses_and_amounts_the_reactor_took},
            {"taken_up_to_holds_the_second_before_the_night_after_the_last",
             t_taken_up_to_holds_the_second_before_the_night_after_the_last},
            {"cardpay_rejected_names_a_command_and_an_old_reason", t_cardpay_rejected_names_a_command_and_an_old_reason},
            {"balance_set_takes_a_currency_a_flag_and_the_balance_limits",
             t_balance_set_takes_a_currency_a_flag_and_the_balance_limits},
            {"beneficiary_set_takes_the_archived_and_gone_flags_only",
             t_beneficiary_set_takes_the_archived_and_gone_flags_only},
            {"beneficiary_named_takes_one_of_the_two_names_and_a_cut_mark",
             t_beneficiary_named_takes_one_of_the_two_names_and_a_cut_mark},
            {"txn_set_takes_a_text_of_20_bytes_and_the_balance_limits",
             t_txn_set_takes_a_text_of_20_bytes_and_the_balance_limits},
            {"wallet_rejected_names_a_command_and_an_old_reason", t_wallet_rejected_names_a_command_and_an_old_reason},
            {"added_carries_its_reason_as_the_tail_and_a_missing_mark",
             t_added_carries_its_reason_as_the_tail_and_a_missing_mark},
            {"reason_set_is_a_reason_that_changes_alone", t_reason_set_is_a_reason_that_changes_alone},
            {"payment_marked_names_who_marked_it_and_how_it_was_paid",
             t_payment_marked_names_who_marked_it_and_how_it_was_paid},
            {"cancel_recorded_names_the_request_and_the_person", t_cancel_recorded_names_the_request_and_the_person},
            {"payreq_rejected_names_a_command_and_an_old_reason", t_payreq_rejected_names_a_command_and_an_old_reason})
