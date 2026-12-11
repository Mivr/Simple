#include "systems/money/money/forecast/forecast.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static bool receipt_used(const void *item) {
    return ((const money_sales_shared_kept *)item)->receipt != 0;
}

static int receipt_order(const void *left, const void *right) {
    return dump_money_order_unsigned(((const money_sales_shared_kept *)left)->receipt,
                                     ((const money_sales_shared_kept *)right)->receipt);
}

static void print_receipt(dump_new_writer *writer, const money_sales_shared_kept *kept) {
    dump_new_begin(writer, "money.sales_receipt");
    dump_new_unsigned(writer, "receipt", kept->receipt);
    dump_new_signed(writer, "night", kept->night);
    dump_new_signed(writer, "complete", kept->complete_utc);
    dump_new_signed(writer, "cash", kept->cash_cents);
    dump_new_signed(writer, "card", kept->card_cents);
    dump_new_signed(writer, "other", kept->other_cents);
    dump_new_signed(writer, "tip", kept->tip_cents);
    dump_new_unsigned(writer, "register", kept->reg);
    dump_new_unsigned(writer, "status", kept->status);
    dump_new_unsigned(writer, "kind", kept->kind);
    dump_new_end(writer);
}

static void print_receipts(dump_new_writer *writer, const money_sales_shared_sales *sales) {
    dump_money_walk walk = {sales->kept, sizeof sales->kept[0], MONEY_SALES_SHARED_KEPT_CAP, receipt_used, receipt_order};
    const void *kept = dump_money_walk_next(&walk, NULL);
    while (kept != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_receipt(writer, kept);
        kept = dump_money_walk_next(&walk, kept);
    }
}

static void night_counts(dump_new_writer *writer, const money_sales_shared_night *night) {
    dump_new_unsigned(writer, "source", night->source);
    dump_new_unsigned(writer, "totals_dropped", night->totals_dropped);
    dump_new_unsigned(writer, "receipts", night->receipts);
    dump_new_unsigned(writer, "refunds", night->refunds);
    dump_new_unsigned(writer, "voided", night->voided);
    dump_new_unsigned(writer, "open", night->open);
    dump_new_unsigned(writer, "refused", night->refused);
}

static void night_cents(dump_new_writer *writer, const money_sales_shared_night *night) {
    dump_new_signed(writer, "bar", night->bar_cents);
    dump_new_signed(writer, "door", night->door_cents);
    dump_new_signed(writer, "other_register", night->other_reg_cents);
    dump_new_signed(writer, "cash", night->cash_cents);
    dump_new_signed(writer, "card", night->card_cents);
    dump_new_signed(writer, "other_payment", night->other_pay_cents);
    dump_new_signed(writer, "tip", night->tip_cents);
    dump_new_signed(writer, "open_cents", night->open_cents);
}

static bool split_empty(const money_sales_shared_split *split) {
    return split->cash_cents == 0 && split->card_cents == 0 && split->other_cents == 0 && split->tip_cents == 0 &&
           split->refund_cents == 0;
}

static void print_split(dump_new_writer *writer, const money_sales_shared_night *night, size_t lane, size_t part) {
    const money_sales_shared_split *split = &night->split[lane][part];
    if (split_empty(split)) return;
    dump_new_begin(writer, "money.sales_split");
    dump_new_signed(writer, "night", night->night);
    dump_new_unsigned(writer, "register", lane);
    dump_new_unsigned(writer, "part", part);
    dump_new_signed(writer, "cash", split->cash_cents);
    dump_new_signed(writer, "card", split->card_cents);
    dump_new_signed(writer, "other", split->other_cents);
    dump_new_signed(writer, "tip", split->tip_cents);
    dump_new_signed(writer, "refund", split->refund_cents);
    dump_new_end(writer);
}

static void print_hour(dump_new_writer *writer, const money_sales_shared_night *night, size_t lane, size_t hour) {
    const money_sales_hour *cell = &night->hours[lane][hour];
    if (cell->receipts == 0 && cell->cents == 0) return;
    dump_new_begin(writer, "money.sales_hour");
    dump_new_signed(writer, "night", night->night);
    dump_new_unsigned(writer, "register", lane);
    dump_new_unsigned(writer, "hour", hour);
    dump_new_unsigned(writer, "receipts", cell->receipts);
    dump_new_signed(writer, "cents", cell->cents);
    dump_new_end(writer);
}

static void print_night(dump_new_writer *writer, const money_sales_shared_night *night) {
    dump_new_begin(writer, "money.sales_night");
    dump_new_signed(writer, "night", night->night);
    night_counts(writer, night);
    night_cents(writer, night);
    dump_new_end(writer);
    for (size_t lane = 0; lane < MONEY_SALES_SHARED_LANES; lane++) {
        for (size_t part = 0; part < MONEY_SALES_SHARED_PARTS; part++) print_split(writer, night, lane, part);
        for (size_t hour = 0; hour < MONEY_SALES_SHARED_HOURS; hour++) print_hour(writer, night, lane, hour);
    }
}

static void print_sales(dump_new_writer *writer, const money_sales_shared_sales *sales) {
    size_t count = dump_money_clamp(sales->n_nights, MONEY_SALES_SHARED_NIGHTS_CAP);
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) {
        print_night(writer, &sales->nights[index]);
    }
    print_receipts(writer, sales);
    dump_new_begin(writer, "money.sales_counts");
    dump_new_unsigned(writer, "nights", sales->n_nights);
    dump_new_unsigned(writer, "kept", sales->n_kept);
    dump_new_signed(writer, "taken_up_to", sales->taken_up_to_utc);
    dump_new_signed(writer, "frozen_up_to", sales->frozen_up_to_night);
    dump_new_unsigned(writer, "rejected", sales->n_rejected);
    dump_new_end(writer);
}

static void print_forecast(dump_new_writer *writer, const forecast_record *night) {
    dump_new_begin(writer, "money.forecast");
    dump_new_signed(writer, "night", night->night);
    dump_new_unsigned(writer, "has", night->has);
    dump_new_unsigned(writer, "source", night->source);
    dump_new_signed(writer, "made", night->made_utc);
    dump_new_signed(writer, "low", night->low_cents);
    dump_new_signed(writer, "expected", night->expected_cents);
    dump_new_signed(writer, "high", night->high_cents);
    dump_new_signed(writer, "bar", night->bar_cents);
    dump_new_signed(writer, "door", night->door_cents);
    dump_new_end(writer);
}

static void print_forecasts(dump_new_writer *writer, const forecast_nights *nights) {
    size_t count = dump_money_clamp(nights->n_nights, FORECAST_CAP);
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) {
        print_forecast(writer, &nights->record[index]);
    }
    dump_new_begin(writer, "money.forecast_counts");
    dump_new_unsigned(writer, "nights", nights->n_nights);
    dump_new_unsigned(writer, "rejected", nights->n_rejected);
    dump_new_end(writer);
}

void dump_money_sales(dump_new_writer *writer) {
    const money_sales_shared_sales *sales = dump_new_state_of(writer, "money.sales_shared", sizeof(money_sales_shared_sales));
    const forecast_nights *nights = dump_new_state_of(writer, "money.forecast", sizeof(forecast_nights));
    if (sales == NULL || nights == NULL) return;
    print_sales(writer, sales);
    print_forecasts(writer, nights);
}
