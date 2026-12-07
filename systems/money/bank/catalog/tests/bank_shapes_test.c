#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/catalog/tests/bank_kit.h"

enum { EVENT_BYTES_MAX = 65536, HEAD_BYTES = 32, CALL_ROWS = 9 };

typedef struct entry_shape {
    const char *name;
    uint32_t fixed;
    ev_tail_form tail;
    uint32_t tail_max;
} entry_shape;

static const entry_shape shapes[BANK_OWN_ENTRIES] = {
    {"bank.cardpay_put_sale", 48, EV_TAIL_NONE, 0},
    {"bank.cardpay_put_taken_up_to", 8, EV_TAIL_NONE, 0},
    {"bank.cardpay_sale_set", 48, EV_TAIL_NONE, 0},
    {"bank.cardpay_taken_up_to", 8, EV_TAIL_NONE, 0},
    {"bank.cardpay_rejected", 24, EV_TAIL_NONE, 0},
    {"bank.wallet_put_balance", 48, EV_TAIL_NONE, 0},
    {"bank.wallet_put_beneficiary", 72, EV_TAIL_NONE, 0},
    {"bank.wallet_put_beneficiary_name", 72, EV_TAIL_NONE, 0},
    {"bank.wallet_put_txn", 72, EV_TAIL_NONE, 0},
    {"bank.wallet_balance_set", 48, EV_TAIL_NONE, 0},
    {"bank.wallet_beneficiary_set", 72, EV_TAIL_NONE, 0},
    {"bank.wallet_beneficiary_named", 72, EV_TAIL_NONE, 0},
    {"bank.wallet_txn_set", 72, EV_TAIL_NONE, 0},
    {"bank.wallet_rejected", 24, EV_TAIL_NONE, 0},
    {"bank.payreq_request", 144, EV_TAIL_TEXT, 140},
    {"bank.payreq_mark_paid", 40, EV_TAIL_NONE, 0},
    {"bank.payreq_cancel", 40, EV_TAIL_NONE, 0},
    {"bank.payreq_added", 56, EV_TAIL_TEXT, 140},
    {"bank.payreq_reason_set", 8, EV_TAIL_TEXT, 140},
    {"bank.payreq_payment_marked", 32, EV_TAIL_NONE, 0},
    {"bank.payreq_cancel_recorded", 8, EV_TAIL_NONE, 0},
    {"bank.payreq_rejected", 16, EV_TAIL_NONE, 0},
    {"bank.answered_card", 56, EV_TAIL_TEXT, 4096},
    {"bank.answered_requests", 200, EV_TAIL_TEXT, 4096},
    {"bank.raise_refused", 24, EV_TAIL_NONE, 0},
};

static const char *const call_rows[CALL_ROWS] = {
    "call.ticket.conn", "call.ticket.person", "call.ticket.tool", "call.ticket.caller", "call.ticket.reserved",
    "call.starts", "call.address.system", "call.address.slot", "call.args_bytes"};

static uint16_t fixed_index(const ev_entry *entry, const char *name) {
    return bank_kit_index(entry->fields, entry->field_count, name);
}

static void t_every_own_entry_has_its_fixed_part_and_tail(ctest_t *test) {
    for (uint16_t index = 0; index < BANK_OWN_ENTRIES; index++) {
        const ev_entry *entry = bank_kit_own_entry(index);
        CHECK_EQ_STR(test, entry->name, shapes[index].name);
        CHECK_EQ_U64(test, entry->fixed_bytes, shapes[index].fixed);
        CHECK_EQ_I64(test, entry->tail, shapes[index].tail);
        CHECK_EQ_U64(test, entry->tail_max_bytes, shapes[index].tail_max);
        CHECK_EQ_U64(test, evcat_payload_max(entry), shapes[index].fixed + shapes[index].tail_max);
    }
}

static void t_every_fixed_part_fits_and_every_tail_is_aligned(ctest_t *test) {
    for (uint16_t index = 0; index < BANK_OWN_ENTRIES; index++) {
        const ev_entry *entry = bank_kit_own_entry(index);
        CHECK(test, entry->fixed_bytes <= 256);
        CHECK(test, entry->tail == EV_TAIL_NONE || entry->fixed_bytes % 8 == 0);
        CHECK(test, HEAD_BYTES + entry->fixed_bytes + entry->tail_max_bytes <= EVENT_BYTES_MAX);
        CHECK(test, entry->field_count <= EV_MAX_FIELDS);
    }
}

static bool has_call_prefix(uint16_t index) {
    return index == BANK_PAYREQ_REQUEST - BANK_CARDPAY_PUT_SALE || index == BANK_PAYREQ_MARK_PAID - BANK_CARDPAY_PUT_SALE ||
           index == BANK_PAYREQ_CANCEL - BANK_CARDPAY_PUT_SALE || index == BANK_ANSWERED_CARD - BANK_CARDPAY_PUT_SALE ||
           index == BANK_ANSWERED_REQUESTS - BANK_CARDPAY_PUT_SALE;
}

static void t_every_request_and_answer_starts_with_the_call_prefix(ctest_t *test) {
    uint16_t found = 0;
    for (uint16_t index = 0; index < BANK_OWN_ENTRIES; index++) {
        const ev_entry *entry = bank_kit_own_entry(index);
        if (!has_call_prefix(index)) {
            CHECK(test, strncmp(entry->fields[0].name, "call.", 5) != 0);
            continue;
        }
        found++;
        for (uint16_t row = 0; row < CALL_ROWS; row++) CHECK_EQ_STR(test, entry->fields[row].name, call_rows[row]);
        CHECK_EQ_U64(test, entry->fields[CALL_ROWS].offset, CALL_REQUEST_BYTES);
    }
    CHECK_EQ_U64(test, found, 5);
}

static void fill_request(bank_kit_payload *payload, uint16_t reason_len, uint8_t invoices) {
    const ev_entry *entry = &bank_payreq_request_entry;
    bank_kit_baseline(entry, payload);
    bank_kit_set(payload, entry, fixed_index(entry, "invoice_count"), invoices);
    bank_kit_set(payload, entry, fixed_index(entry, "reason_len"), reason_len);
    memset(payload->bytes + offsetof(bank_payreq_request, invoices), 0xFF, sizeof(uint32_t) * BANK_INVOICES_MAX);
    memset(payload->bytes + sizeof(bank_payreq_request), 'r', reason_len);
}

static void t_a_140_byte_reason_and_16_invoices_fit_one_request(ctest_t *test) {
    bank_kit_payload payload;
    fill_request(&payload, BANK_REASON_MAX, BANK_INVOICES_MAX);
    CHECK_EQ_U64(test, payload.length, sizeof(bank_payreq_request) + BANK_REASON_MAX);
    CHECK_EQ_I64(test, bank_kit_field(&bank_payreq_request_entry, "reason_len")->role, EV_TAIL_PART);
    CHECK_EQ_I64(test, bank_kit_judge(&bank_payreq_request_entry, &payload), EVCAT_VALID);
    CHECK(test, EV_RECORD_EVENT_OVERHEAD + payload.length <= EVENT_BYTES_MAX);
}

static void t_a_141_byte_reason_is_refused(ctest_t *test) {
    bank_kit_payload payload;
    fill_request(&payload, BANK_REASON_MAX + 1, 0);
    CHECK(test, bank_kit_judge(&bank_payreq_request_entry, &payload) != EVCAT_VALID);
    fill_request(&payload, 0, 0);
    CHECK_EQ_I64(test, bank_kit_judge(&bank_payreq_request_entry, &payload), EVCAT_OUT_OF_RANGE);
}

static void t_a_17th_invoice_is_refused(ctest_t *test) {
    bank_kit_payload payload;
    fill_request(&payload, 1, BANK_INVOICES_MAX + 1);
    CHECK_EQ_I64(test, bank_kit_judge(&bank_payreq_request_entry, &payload), EVCAT_OUT_OF_RANGE);
    fill_request(&payload, 1, 0);
    CHECK_EQ_I64(test, bank_kit_judge(&bank_payreq_request_entry, &payload), EVCAT_VALID);
}

static void t_a_tail_that_differs_from_its_part_is_refused(ctest_t *test) {
    bank_kit_payload payload;
    fill_request(&payload, 20, 2);
    payload.length -= 1;
    CHECK_EQ_I64(test, bank_kit_judge(&bank_payreq_request_entry, &payload), EVCAT_TAIL_MISMATCH);
}

static void t_the_facts_keep_the_old_layouts_less_the_removed_times(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(bank_cardpay_sale), 48);
    CHECK_EQ_U64(test, sizeof(bank_wallet_balance), 48);
    CHECK_EQ_U64(test, sizeof(bank_wallet_beneficiary), 72);
    CHECK_EQ_U64(test, sizeof(bank_wallet_name), 72);
    CHECK_EQ_U64(test, sizeof(bank_wallet_txn), 72);
    CHECK_EQ_U64(test, sizeof(bank_payreq_added), 72 - 16);
    CHECK_EQ_U64(test, sizeof(bank_payreq_payment_marked), 40 - 8);
    CHECK_EQ_U64(test, sizeof(bank_payreq_cancel_recorded), 16 - 8);
    CHECK_EQ_U64(test, offsetof(bank_cardpay_sale, ins_utc), 16);
    CHECK_EQ_U64(test, offsetof(bank_cardpay_sale, status), 44);
    CHECK_EQ_U64(test, offsetof(bank_wallet_txn, text), 52);
    CHECK_EQ_U64(test, offsetof(bank_payreq_added, iban), 20);
}

CTEST_SUITE("bank_shapes",
            {"every_own_entry_has_its_fixed_part_and_tail", t_every_own_entry_has_its_fixed_part_and_tail},
            {"every_fixed_part_fits_and_every_tail_is_aligned", t_every_fixed_part_fits_and_every_tail_is_aligned},
            {"every_request_and_answer_starts_with_the_call_prefix",
             t_every_request_and_answer_starts_with_the_call_prefix},
            {"a_140_byte_reason_and_16_invoices_fit_one_request", t_a_140_byte_reason_and_16_invoices_fit_one_request},
            {"a_141_byte_reason_is_refused", t_a_141_byte_reason_is_refused},
            {"a_17th_invoice_is_refused", t_a_17th_invoice_is_refused},
            {"a_tail_that_differs_from_its_part_is_refused", t_a_tail_that_differs_from_its_part_is_refused},
            {"the_facts_keep_the_old_layouts_less_the_removed_times",
             t_the_facts_keep_the_old_layouts_less_the_removed_times})
