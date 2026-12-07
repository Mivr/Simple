#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "tools/convert/money/old/old_bank.h"
#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/old/old_pos.h"
#include "tools/convert/money/tests/money_kit.h"

enum { NIGHT = 20100, STAMP = 1736600000, CLERK = 3, DAY = 20120, LONG_NOTE = 768, LONG_REASON = 140, TEXT_MAX = 800 };

static const char IBAN[] = "GB82WEST12345698765432";
static char text_room[TEXT_MAX + 1];

static const char *text_of(uint32_t length, char letter) {
    for (uint32_t index = 0; index < length; index++) text_room[index] = (char)(letter + (char)(index % 7u));
    text_room[length] = 0;
    return text_room;
}

static void t_exactly_the_old_stored_kinds_are_claimed(ctest_t *test) {
    uint32_t claimed = 0;
    for (uint32_t type = 0; type <= UINT16_MAX; type++) {
        if (money_convert_claims((uint16_t)type)) claimed++;
    }
    CHECK_EQ_U64(test, claimed, 43);
    CHECK(test, money_convert_claims(OLD_SALES_RECEIPT_SET) && money_convert_claims(OLD_PAYREQ_REJECTED));
    CHECK(test, money_convert_claims(OLD_POS_ITEM_SET) && money_convert_claims(OLD_POS_CATEGORY_DROPPED));
}

static void t_the_old_commands_are_not_claimed(ctest_t *test) {
    CHECK(test, !money_convert_claims(OLD_SALES_PUT_RECEIPT) && !money_convert_claims(OLD_SALES_REJECTED + 1u));
    CHECK(test, !money_convert_claims(OLD_POS_PUT_ITEM) && !money_convert_claims(OLD_POS_CATEGORY_DROPPED + 1u));
    CHECK(test, !money_convert_claims(OLD_LEDGER_ADD_ENTRY) && !money_convert_claims(OLD_PAYREQ_REQUEST));
    CHECK(test, !money_convert_claims(CONVERT_OLD_CALLED));
}

static void t_a_version_other_than_one_is_unmapped(ctest_t *test) {
    old_forecast_night_id_t old = {NIGHT, 0};
    kit_old record = {OLD_FORECAST_CLEARED, 2, 0, &old, sizeof old};
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_log_raw(&record);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_UNMAPPED);
}

static void t_bytes_past_the_old_payload_stop(ctest_t *test) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    old_forecast_night_id_t old = {NIGHT, 0};
    convert_report report;
    memcpy(payload, &old, sizeof old);
    payload[sizeof old] = 1;
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_log(OLD_FORECAST_CLEARED, 0, payload, sizeof payload);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_MAPPING);
}

static void log_entry(uint32_t entry, uint32_t counterparty, uint32_t note) {
    old_ledger_entry_t old;
    kit_text text = {OLD_LEDGER_TEXT_SET, entry, entry, OLD_LEDGER_TEXT_ENTRY_NOTE, NULL, 255};
    memset(&old, 0, sizeof old);
    old.entry = entry;
    old.night = NIGHT;
    old.recorded_by = CLERK;
    old.recorded_utc = STAMP;
    old.direction = MONEY_LEDGER_OUT;
    old.kind = 2;
    old.category = 2;
    old.note_len = (uint16_t)note;
    memcpy(old.counterparty, text_of(counterparty, 'A'), counterparty);
    convert_money_kit_log(OLD_LEDGER_ENTRY_ADDED, entry, &old, sizeof old);
    text.text = text_of(note, 'a');
    if (note > 0) kit_log_text(&text);
}

static uint32_t fill_ledger_pool(void) {
    uint32_t full = LEDGER_SHARED_TEXT_POOL / (OLD_LEDGER_COUNTERPARTY_BYTES + LONG_NOTE);
    uint32_t rest = LEDGER_SHARED_TEXT_POOL - full * (OLD_LEDGER_COUNTERPARTY_BYTES + LONG_NOTE);
    for (uint32_t entry = 1; entry <= full; entry++) log_entry(entry, OLD_LEDGER_COUNTERPARTY_BYTES, LONG_NOTE);
    log_entry(full + 1u, OLD_LEDGER_COUNTERPARTY_BYTES, rest - OLD_LEDGER_COUNTERPARTY_BYTES);
    return full + 2u;
}

static void t_the_ledger_pool_fits_to_its_last_byte(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    (void)fill_ledger_pool();
    CHECK_EQ_I64(test, convert_money_kit_direct_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, convert_money_kit_money.ledger.ledger.pool_used, LEDGER_SHARED_TEXT_POOL);
    CHECK_EQ_U64(test, convert_money_kit_money.ledger.ledger.n_texts_refused, 0);
}

static void t_a_ledger_text_past_the_pool_stops(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    log_entry(fill_ledger_pool(), 2, 0);
    CHECK_EQ_I64(test, convert_money_kit_direct_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.kind, MONEY_LEDGER_ENTRY_ADDED);
    CHECK_EQ_STR(test, report.field, "ledger_pool_bytes");
    CHECK(test, report.in_tail);
    CHECK_EQ_U64(test, report.value, LEDGER_SHARED_TEXT_POOL + 2u);
}

static void log_request(uint32_t request, uint32_t reason, bool parts_later) {
    old_payreq_request_t old;
    kit_text text = {OLD_PAYREQ_REASON_SET, request * 2u, request, OLD_PAYREQ_FIELD_REASON, NULL, 255};
    memset(&old, 0, sizeof old);
    old.request = request;
    old.requested_by = CLERK;
    old.requested_utc = STAMP;
    old.amount_cents = 100;
    old.due_day = DAY;
    old.reason_len = (uint16_t)reason;
    old.iban_len = sizeof IBAN - 1u;
    memcpy(old.iban, IBAN, sizeof IBAN - 1u);
    convert_money_kit_log(OLD_PAYREQ_ADDED, request * 2u, &old, sizeof old);
    text.text = text_of(reason, 'k');
    if (parts_later) text.corr = request * 2u + 1u;
    kit_log_text(&text);
}

static uint32_t fill_reasons(uint32_t pool, bool parts_later) {
    uint32_t full = pool / LONG_REASON;
    for (uint32_t request = 1; request <= full; request++) log_request(request, LONG_REASON, parts_later);
    log_request(full + 1u, pool - full * LONG_REASON, parts_later);
    return full + 2u;
}

static void t_the_reason_pool_fits_to_its_last_byte(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    (void)fill_reasons(MONEY_BANK_REASON_POOL_BYTES, false);
    CHECK_EQ_I64(test, convert_money_kit_direct_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, convert_money_kit_money.bank.bank.reasons_used, MONEY_BANK_REASON_POOL_BYTES);
    CHECK_EQ_U64(test, convert_money_kit_money.bank.bank.n_reason_refused, 0);
}

static void t_a_reason_past_the_pool_stops(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    log_request(fill_reasons(MONEY_BANK_REASON_POOL_BYTES, false), 1, false);
    CHECK_EQ_I64(test, convert_money_kit_direct_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.kind, BANK_PAYREQ_ADDED);
    CHECK_EQ_STR(test, report.field, "reason_pool_bytes");
    CHECK_EQ_U64(test, report.value, MONEY_BANK_REASON_POOL_BYTES + 1u);
}

static void t_the_reason_set_pool_fits_to_its_last_byte(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    (void)fill_reasons(PAYREQ_REASON_POOL_BYTES, true);
    CHECK_EQ_I64(test, convert_money_kit_direct_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, convert_money_kit_money.reasons.reasons.used, PAYREQ_REASON_POOL_BYTES);
    CHECK_EQ_U64(test, convert_money_kit_money.reasons.reasons.n_refused, 0);
}

static void t_a_reason_set_past_the_pool_stops(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    log_request(fill_reasons(PAYREQ_REASON_POOL_BYTES, true), 1, true);
    CHECK_EQ_I64(test, convert_money_kit_direct_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.kind, BANK_PAYREQ_REASON_SET);
    CHECK_EQ_STR(test, report.field, "reason_set_pool_bytes");
    CHECK_EQ_U64(test, report.value, PAYREQ_REASON_POOL_BYTES + 1u);
}

CTEST_SUITE("money_convert_checks", {"exactly_the_old_stored_kinds_are_claimed", t_exactly_the_old_stored_kinds_are_claimed},
            {"the_old_commands_are_not_claimed", t_the_old_commands_are_not_claimed},
            {"a_version_other_than_one_is_unmapped", t_a_version_other_than_one_is_unmapped},
            {"bytes_past_the_old_payload_stop", t_bytes_past_the_old_payload_stop},
            {"the_ledger_pool_fits_to_its_last_byte", t_the_ledger_pool_fits_to_its_last_byte},
            {"a_ledger_text_past_the_pool_stops", t_a_ledger_text_past_the_pool_stops},
            {"the_reason_pool_fits_to_its_last_byte", t_the_reason_pool_fits_to_its_last_byte},
            {"a_reason_past_the_pool_stops", t_a_reason_past_the_pool_stops},
            {"the_reason_set_pool_fits_to_its_last_byte", t_the_reason_set_pool_fits_to_its_last_byte},
            {"a_reason_set_past_the_pool_stops", t_a_reason_set_past_the_pool_stops})
