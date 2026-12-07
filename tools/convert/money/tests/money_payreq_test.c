#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/payreq/payreq.h"
#include "tools/convert/money/old/old_bank.h"
#include "tools/convert/money/tests/money_kit.h"

enum { REQUEST = 1, CLERK = 4, DAY = 20120, STAMP = 1736600000, NOW = 1736700000 };

static const char IBAN[] = "GB82WEST12345698765432";
static const char REASON[] = "Monthly rent for the storage room behind the stage, second half of the month, as agreed.";

static old_payreq_request_t request_of(uint16_t reason_len) {
    old_payreq_request_t old;
    memset(&old, 0, sizeof old);
    old.request = REQUEST;
    old.requested_by = CLERK;
    old.requested_utc = STAMP;
    old.amount_cents = 125050;
    old.due_day = DAY;
    old.reason_len = reason_len;
    old.iban_len = sizeof IBAN - 1u;
    memcpy(old.iban, IBAN, sizeof IBAN - 1u);
    return old;
}

static convert_rc run(uint32_t parts, bool later) {
    old_payreq_request_t old = request_of(sizeof REASON - 1u);
    kit_text text = {OLD_PAYREQ_REASON_SET, 0, REQUEST, OLD_PAYREQ_FIELD_REASON, REASON, parts};
    convert_report report;
    uint32_t corr;
    if (!convert_money_kit_reset()) return CONVERT_ARG;
    corr = convert_money_kit_log_called(CLERK, NOW);
    convert_money_kit_log(OLD_PAYREQ_ADDED, corr, &old, sizeof old);
    text.corr = later ? convert_money_kit_log_called(CLERK, NOW + 1) : corr;
    kit_log_text(&text);
    if (convert_money_kit_convert(&report) != CONVERT_OK) return report.result;
    return convert_money_kit_read() > 0 ? CONVERT_OK : CONVERT_FILE;
}

static void t_payreq_added_moves_requested_utc_to_the_head(ctest_t *test) {
    bank_payreq_added event;
    int found;
    CHECK_EQ_I64(test, run(255, false), CONVERT_OK);
    found = convert_money_kit_find(BANK_PAYREQ_ADDED, 0);
    CHECK(test, found >= 0);
    if (found < 0) return;
    memcpy(&event, convert_money_kit_records[found].copy, sizeof event);
    CHECK_EQ_U64(test, convert_money_kit_records[found].bytes, sizeof event + sizeof REASON - 1u);
    CHECK_EQ_I64(test, convert_money_kit_records[found].head.time_us, (int64_t)STAMP * 1000000);
    CHECK_EQ_U64(test, event.request, REQUEST);
    CHECK_EQ_U64(test, event.requested_by, CLERK);
    CHECK_EQ_I64(test, event.amount_cents, 125050);
    CHECK_EQ_I64(test, event.due_day, DAY);
    CHECK_EQ_U64(test, event.text_missing, 0);
    CHECK_EQ_U64(test, event.iban_len, sizeof IBAN - 1u);
    CHECK_EQ_MEM(test, event.iban, sizeof IBAN - 1u, IBAN, sizeof IBAN - 1u);
}

static void t_reason_parts_join_the_request(ctest_t *test) {
    const unsigned char *payload;
    bank_payreq_added event;
    CHECK_EQ_I64(test, run(255, false), CONVERT_OK);
    payload = convert_money_kit_payload(BANK_PAYREQ_ADDED, 0);
    CHECK(test, payload != NULL);
    if (payload == NULL) return;
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.reason_len, sizeof REASON - 1u);
    CHECK_EQ_U64(test, event.text_missing, 0);
    CHECK_EQ_MEM(test, payload + sizeof event, sizeof REASON - 1u, REASON, sizeof REASON - 1u);
    CHECK_EQ_I64(test, convert_money_kit_count(BANK_PAYREQ_REASON_SET), 0);
}

static void t_a_reason_in_a_later_group_becomes_reason_set(ctest_t *test) {
    const unsigned char *payload;
    bank_payreq_added event;
    bank_payreq_reason_set reason;
    CHECK_EQ_I64(test, run(255, true), CONVERT_OK);
    memcpy(&event, convert_money_kit_payload(BANK_PAYREQ_ADDED, 0), sizeof event);
    CHECK_EQ_U64(test, event.reason_len, 0);
    CHECK_EQ_U64(test, event.text_missing, 1);
    payload = convert_money_kit_payload(BANK_PAYREQ_REASON_SET, 0);
    CHECK(test, payload != NULL);
    if (payload == NULL) return;
    memcpy(&reason, payload, sizeof reason);
    CHECK_EQ_U64(test, reason.request, REQUEST);
    CHECK_EQ_U64(test, reason.text_bytes, sizeof REASON - 1u);
    CHECK_EQ_MEM(test, payload + sizeof reason, sizeof REASON - 1u, REASON, sizeof REASON - 1u);
    CHECK(test, payreq_reason_of(&convert_money_kit_money.reasons.reasons, &convert_money_kit_money.bank.bank, REQUEST).len == sizeof REASON - 1u);
}

static void t_a_cut_reason_keeps_text_missing(ctest_t *test) {
    bank_payreq_added event;
    CHECK_EQ_I64(test, run(1, false), CONVERT_OK);
    memcpy(&event, convert_money_kit_payload(BANK_PAYREQ_ADDED, 0), sizeof event);
    CHECK_EQ_U64(test, event.reason_len, 0);
    CHECK_EQ_U64(test, event.text_missing, 1);
    CHECK_EQ_I64(test, convert_money_kit_count(BANK_PAYREQ_REASON_SET), 0);
    CHECK(test, payreq_reason_missing(&convert_money_kit_money.reasons.reasons, &convert_money_kit_money.bank.bank, REQUEST));
}

static void t_a_reason_without_its_request_stops(ctest_t *test) {
    kit_text text = {OLD_PAYREQ_REASON_SET, 0, REQUEST, OLD_PAYREQ_FIELD_REASON, REASON, 255};
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    kit_log_text(&text);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.kind, BANK_PAYREQ_REASON_SET);
    CHECK_EQ_STR(test, report.field, "reason_without_request");
    CHECK_EQ_U64(test, report.value, REQUEST);
}

static void t_payment_marked_moves_marked_utc_to_the_head(ctest_t *test) {
    old_payreq_paid_t old;
    bank_payreq_payment_marked event;
    int found;
    memset(&old, 0, sizeof old);
    old.request = REQUEST;
    old.marked_by = CLERK;
    old.marked_utc = STAMP + 9;
    old.paid_day = DAY;
    old.paid_by = 2;
    for (uint8_t index = 0; index < OLD_BANK_ID_BYTES; index++) old.txn[index] = (uint8_t)(index + 1u);
    found = kit_one(OLD_PAYREQ_PAYMENT_MARKED, &old, sizeof old, BANK_PAYREQ_PAYMENT_MARKED);
    CHECK(test, found >= 0);
    if (found < 0) return;
    memcpy(&event, convert_money_kit_records[found].copy, sizeof event);
    CHECK_EQ_U64(test, convert_money_kit_records[found].bytes, sizeof event);
    CHECK_EQ_I64(test, convert_money_kit_records[found].head.time_us, (int64_t)(STAMP + 9) * 1000000);
    CHECK_EQ_U64(test, event.request, REQUEST);
    CHECK_EQ_U64(test, event.marked_by, CLERK);
    CHECK_EQ_I64(test, event.paid_day, DAY);
    CHECK_EQ_U64(test, event.paid_by, 2);
    CHECK_EQ_MEM(test, event.txn, sizeof event.txn, old.txn, sizeof old.txn);
}

static void t_cancel_recorded_moves_cancelled_utc_to_the_head(ctest_t *test) {
    old_payreq_cancel_t old = {REQUEST, CLERK, STAMP + 11};
    bank_payreq_cancel_recorded event;
    int found = kit_one(OLD_PAYREQ_CANCEL_RECORDED, &old, sizeof old, BANK_PAYREQ_CANCEL_RECORDED);
    CHECK(test, found >= 0);
    if (found < 0) return;
    memcpy(&event, convert_money_kit_records[found].copy, sizeof event);
    CHECK_EQ_U64(test, convert_money_kit_records[found].bytes, sizeof event);
    CHECK_EQ_I64(test, convert_money_kit_records[found].head.time_us, (int64_t)(STAMP + 11) * 1000000);
    CHECK_EQ_U64(test, event.request, REQUEST);
    CHECK_EQ_U64(test, event.cancelled_by, CLERK);
}

static void t_payreq_rejected_maps_each_command(ctest_t *test) {
    for (uint16_t command = 0; command < 4; command++) {
        old_payreq_rejected_t old = {REQUEST, (uint16_t)(OLD_PAYREQ_REQUEST + command), 7, {0}};
        bank_payreq_rejected event;
        int found = kit_one(OLD_PAYREQ_REJECTED, &old, sizeof old, BANK_PAYREQ_REJECTED);
        CHECK(test, found >= 0);
        if (found < 0) return;
        memcpy(&event, convert_money_kit_records[found].copy, sizeof event);
        CHECK_EQ_U64(test, event.command, command + 1u);
        CHECK_EQ_U64(test, event.reason, 7);
        CHECK_EQ_U64(test, event.request, REQUEST);
    }
}

static void t_a_set_old_reserved_byte_stops(ctest_t *test) {
    old_payreq_request_t old = request_of(sizeof REASON - 1u);
    convert_report report;
    old.reserved2[3] = 1;
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_log(OLD_PAYREQ_ADDED, 0, &old, sizeof old);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "reserved");
}

static void t_a_request_without_a_reason_stops(ctest_t *test) {
    old_payreq_request_t old = request_of(0);
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_log(OLD_PAYREQ_ADDED, 0, &old, sizeof old);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "reason_len");
    CHECK_EQ_U64(test, report.value, 0);
}

CTEST_SUITE("money_convert_payreq", {"payreq_added_moves_requested_utc_to_the_head", t_payreq_added_moves_requested_utc_to_the_head},
            {"reason_parts_join_the_request", t_reason_parts_join_the_request},
            {"a_reason_in_a_later_group_becomes_reason_set", t_a_reason_in_a_later_group_becomes_reason_set},
            {"a_cut_reason_keeps_text_missing", t_a_cut_reason_keeps_text_missing},
            {"a_reason_without_its_request_stops", t_a_reason_without_its_request_stops},
            {"payment_marked_moves_marked_utc_to_the_head", t_payment_marked_moves_marked_utc_to_the_head},
            {"cancel_recorded_moves_cancelled_utc_to_the_head", t_cancel_recorded_moves_cancelled_utc_to_the_head},
            {"payreq_rejected_maps_each_command", t_payreq_rejected_maps_each_command},
            {"a_set_old_reserved_byte_stops", t_a_set_old_reserved_byte_stops},
            {"a_request_without_a_reason_stops", t_a_request_without_a_reason_stops})
