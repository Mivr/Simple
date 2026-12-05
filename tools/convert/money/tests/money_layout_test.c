#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/club/money/forecast/forecast.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/sales/sales.h"
#include "tools/convert/money/old/old_money.h"

static void t_sales_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_SALES_PUT_RECEIPT, SALES_PUT_RECEIPT);
    CHECK_EQ_U64(test, OLD_SALES_PUT_TAKEN_UP_TO, SALES_PUT_TAKEN_UP_TO);
    CHECK_EQ_U64(test, OLD_SALES_RECEIPT_SET, SALES_RECEIPT_SET);
    CHECK_EQ_U64(test, OLD_SALES_NIGHT_TOTALS_SET, SALES_NIGHT_TOTALS_SET);
    CHECK_EQ_U64(test, OLD_SALES_NIGHT_TOTALS_DROPPED, SALES_NIGHT_TOTALS_DROPPED);
    CHECK_EQ_U64(test, OLD_SALES_TAKEN_UP_TO, SALES_TAKEN_UP_TO);
    CHECK_EQ_U64(test, OLD_SALES_REJECTED, SALES_REJECTED);
    CHECK_EQ_U64(test, sizeof(old_sales_receipt_t), sizeof(sales_receipt_t));
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, complete_utc), offsetof(sales_receipt_t, complete_utc));
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, cash_cents), offsetof(sales_receipt_t, cash_cents));
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, tip_cents), offsetof(sales_receipt_t, tip_cents));
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, reg), offsetof(sales_receipt_t, reg));
    CHECK_EQ_U64(test, offsetof(old_sales_receipt_t, kind), offsetof(sales_receipt_t, kind));
    CHECK_EQ_U64(test, sizeof(old_sales_night_totals_t), sizeof(sales_night_totals_t));
    CHECK_EQ_U64(test, offsetof(old_sales_night_totals_t, bar_cents), offsetof(sales_night_totals_t, bar_cents));
    CHECK_EQ_U64(test, offsetof(old_sales_night_totals_t, door_cents), offsetof(sales_night_totals_t, door_cents));
    CHECK_EQ_U64(test, sizeof(old_sales_taken_up_to_t), sizeof(sales_taken_up_to_t));
    CHECK_EQ_U64(test, sizeof(old_sales_rejected_t), sizeof(sales_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_sales_rejected_t, command), offsetof(sales_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_sales_rejected_t, reason), offsetof(sales_rejected_t, reason));
}

static void t_forecast_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_FORECAST_PUT, FORECAST_PUT);
    CHECK_EQ_U64(test, OLD_FORECAST_DROP, FORECAST_DROP);
    CHECK_EQ_U64(test, OLD_FORECAST_SET, FORECAST_SET);
    CHECK_EQ_U64(test, OLD_FORECAST_CLEARED, FORECAST_CLEARED);
    CHECK_EQ_U64(test, OLD_FORECAST_REJECTED, FORECAST_REJECTED);
    CHECK_EQ_U64(test, sizeof(old_forecast_t), sizeof(forecast_t));
    CHECK_EQ_U64(test, offsetof(old_forecast_t, has), offsetof(forecast_t, has));
    CHECK_EQ_U64(test, offsetof(old_forecast_t, source), offsetof(forecast_t, source));
    CHECK_EQ_U64(test, offsetof(old_forecast_t, made_utc), offsetof(forecast_t, made_utc));
    CHECK_EQ_U64(test, offsetof(old_forecast_t, low_cents), offsetof(forecast_t, low_cents));
    CHECK_EQ_U64(test, offsetof(old_forecast_t, expected_cents), offsetof(forecast_t, expected_cents));
    CHECK_EQ_U64(test, offsetof(old_forecast_t, high_cents), offsetof(forecast_t, high_cents));
    CHECK_EQ_U64(test, offsetof(old_forecast_t, bar_cents), offsetof(forecast_t, bar_cents));
    CHECK_EQ_U64(test, offsetof(old_forecast_t, door_cents), offsetof(forecast_t, door_cents));
    CHECK_EQ_U64(test, sizeof(old_forecast_night_id_t), sizeof(forecast_night_id_t));
    CHECK_EQ_U64(test, sizeof(old_forecast_rejected_t), sizeof(forecast_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_forecast_rejected_t, command), offsetof(forecast_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_forecast_rejected_t, reason), offsetof(forecast_rejected_t, reason));
}

static void t_ledger_kinds_and_entries_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_LEDGER_ADD_ENTRY, LEDGER_ADD_ENTRY);
    CHECK_EQ_U64(test, OLD_LEDGER_PUT_IMPORTED_COUNT, LEDGER_PUT_IMPORTED_COUNT);
    CHECK_EQ_U64(test, OLD_LEDGER_ENTRY_ADDED, LEDGER_ENTRY_ADDED);
    CHECK_EQ_U64(test, OLD_LEDGER_TEXT_SET, LEDGER_TEXT_SET);
    CHECK_EQ_U64(test, OLD_LEDGER_ENTRY_VOIDED, LEDGER_ENTRY_VOIDED);
    CHECK_EQ_U64(test, OLD_LEDGER_COUNT_RECORDED, LEDGER_COUNT_RECORDED);
    CHECK_EQ_U64(test, OLD_LEDGER_REJECTED, LEDGER_REJECTED);
    CHECK_EQ_U64(test, OLD_LEDGER_TEXT_ENTRY_NOTE, LEDGER_TEXT_ENTRY_NOTE);
    CHECK_EQ_U64(test, OLD_LEDGER_TEXT_COUNT_NOTE, LEDGER_TEXT_COUNT_NOTE);
    CHECK_EQ_U64(test, sizeof(old_ledger_entry_t), sizeof(ledger_entry_t));
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, recorded_utc), offsetof(ledger_entry_t, recorded_utc));
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, import_key), offsetof(ledger_entry_t, import_key));
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, replaces), offsetof(ledger_entry_t, replaces));
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, direction), offsetof(ledger_entry_t, direction));
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, till), offsetof(ledger_entry_t, till));
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, flags), offsetof(ledger_entry_t, flags));
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, reserved), offsetof(ledger_entry_t, reserved));
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, note_len), offsetof(ledger_entry_t, note_len));
    CHECK_EQ_U64(test, offsetof(old_ledger_entry_t, counterparty), offsetof(ledger_entry_t, counterparty));
    CHECK_EQ_U64(test, OLD_LEDGER_COUNTERPARTY_BYTES, LEDGER_COUNTERPARTY_MAX);
}

static void t_ledger_voids_counts_and_rejections_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_ledger_void_t), sizeof(ledger_void_t));
    CHECK_EQ_U64(test, offsetof(old_ledger_void_t, voided_utc), offsetof(ledger_void_t, voided_utc));
    CHECK_EQ_U64(test, offsetof(old_ledger_void_t, number), offsetof(ledger_void_t, number));
    CHECK_EQ_U64(test, offsetof(old_ledger_void_t, reason_len), offsetof(ledger_void_t, reason_len));
    CHECK_EQ_U64(test, offsetof(old_ledger_void_t, reason), offsetof(ledger_void_t, reason));
    CHECK_EQ_U64(test, sizeof(old_ledger_count_t), sizeof(ledger_count_t));
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, counted_utc), offsetof(ledger_count_t, counted_utc));
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, book_cents), offsetof(ledger_count_t, book_cents));
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, correction_entry), offsetof(ledger_count_t, correction_entry));
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, coins_cents), offsetof(ledger_count_t, coins_cents));
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, pieces), offsetof(ledger_count_t, pieces));
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, flags), offsetof(ledger_count_t, flags));
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, note_len), offsetof(ledger_count_t, note_len));
    CHECK_EQ_U64(test, offsetof(old_ledger_count_t, reserved2), offsetof(ledger_count_t, reserved2));
    CHECK_EQ_U64(test, sizeof(old_ledger_rejected_t), sizeof(ledger_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_ledger_rejected_t, command), offsetof(ledger_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_ledger_rejected_t, field), offsetof(ledger_rejected_t, field));
    CHECK_EQ_U64(test, offsetof(old_ledger_rejected_t, import_key), offsetof(ledger_rejected_t, import_key));
    CHECK_EQ_U64(test, OLD_LEDGER_DENOMINATIONS, LEDGER_DENOMINATIONS);
}

CTEST_SUITE("money_convert_layout", {"sales_kinds_and_layouts_match_the_old", t_sales_kinds_and_layouts_match_the_old},
            {"forecast_kinds_and_layouts_match_the_old", t_forecast_kinds_and_layouts_match_the_old},
            {"ledger_kinds_and_entries_match_the_old", t_ledger_kinds_and_entries_match_the_old},
            {"ledger_voids_counts_and_rejections_match_the_old", t_ledger_voids_counts_and_rejections_match_the_old})
