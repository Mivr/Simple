#include "systems/club/money/forecast/forecast.h"
#include "systems/club/money/sales/sales.h"
#include "tools/dump/old/src/dump_old_walk.h"

enum { HOURS = SALES_NIGHT_HOURS };

static bool receipt_used(const void *item) {
    return ((const sales_kept_t *)item)->receipt != 0;
}

static int receipt_order(const void *left, const void *right) {
    return dump_old_order_unsigned(((const sales_kept_t *)left)->receipt, ((const sales_kept_t *)right)->receipt);
}

static void print_receipt(dump_old_writer *writer, const sales_kept_t *kept) {
    dump_old_begin(writer, "money.sales_receipt");
    dump_old_unsigned(writer, "receipt", kept->receipt);
    dump_old_signed(writer, "night", kept->night);
    dump_old_signed(writer, "complete", kept->complete_utc);
    dump_old_signed(writer, "cash", kept->cash_cents);
    dump_old_signed(writer, "card", kept->card_cents);
    dump_old_signed(writer, "other", kept->other_cents);
    dump_old_signed(writer, "tip", kept->tip_cents);
    dump_old_unsigned(writer, "register", kept->reg);
    dump_old_unsigned(writer, "status", kept->status);
    dump_old_unsigned(writer, "kind", kept->kind);
    dump_old_end(writer);
}

static void print_receipts(dump_old_writer *writer, const sales_slice_t *slice) {
    dump_old_walk walk = {slice->kept, sizeof slice->kept[0], SALES_KEPT_CAP, receipt_used, receipt_order};
    const void *kept = dump_old_walk_next(&walk, NULL);
    while (kept != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_receipt(writer, kept);
        kept = dump_old_walk_next(&walk, kept);
    }
}

static void night_counts(dump_old_writer *writer, const sales_night_t *night) {
    dump_old_unsigned(writer, "source", night->source);
    dump_old_unsigned(writer, "totals_dropped", night->totals_dropped);
    dump_old_unsigned(writer, "receipts", night->receipts);
    dump_old_unsigned(writer, "refunds", night->refunds);
    dump_old_unsigned(writer, "voided", night->voided);
    dump_old_unsigned(writer, "open", night->open);
    dump_old_unsigned(writer, "refused", night->refused);
}

static void night_cents(dump_old_writer *writer, const sales_night_t *night) {
    dump_old_signed(writer, "bar", night->bar_cents);
    dump_old_signed(writer, "door", night->door_cents);
    dump_old_signed(writer, "other_register", night->other_reg_cents);
    dump_old_signed(writer, "cash", night->cash_cents);
    dump_old_signed(writer, "card", night->card_cents);
    dump_old_signed(writer, "other_payment", night->other_pay_cents);
    dump_old_signed(writer, "tip", night->tip_cents);
    dump_old_signed(writer, "open_cents", night->open_cents);
}

static bool split_empty(const sales_split_t *split) {
    return split->cash_cents == 0 && split->card_cents == 0 && split->other_cents == 0 && split->tip_cents == 0 &&
           split->refund_cents == 0;
}

static void print_split(dump_old_writer *writer, const sales_night_t *night, size_t register_index, size_t part) {
    const sales_split_t *split = &night->split[register_index][part];
    if (split_empty(split)) return;
    dump_old_begin(writer, "money.sales_split");
    dump_old_signed(writer, "night", night->night);
    dump_old_unsigned(writer, "register", register_index);
    dump_old_unsigned(writer, "part", part);
    dump_old_signed(writer, "cash", split->cash_cents);
    dump_old_signed(writer, "card", split->card_cents);
    dump_old_signed(writer, "other", split->other_cents);
    dump_old_signed(writer, "tip", split->tip_cents);
    dump_old_signed(writer, "refund", split->refund_cents);
    dump_old_end(writer);
}

static void print_hour(dump_old_writer *writer, const sales_night_t *night, size_t register_index, size_t hour) {
    const sales_hour_t *cell = &night->hours[register_index][hour];
    if (cell->receipts == 0 && cell->cents == 0) return;
    dump_old_begin(writer, "money.sales_hour");
    dump_old_signed(writer, "night", night->night);
    dump_old_unsigned(writer, "register", register_index);
    dump_old_unsigned(writer, "hour", hour);
    dump_old_unsigned(writer, "receipts", cell->receipts);
    dump_old_signed(writer, "cents", cell->cents);
    dump_old_end(writer);
}

static void print_cells(dump_old_writer *writer, const sales_night_t *night) {
    for (size_t register_index = 0; register_index < SALES_SPLIT_REGISTERS; register_index++) {
        for (size_t part = 0; part < SALES_SPLIT_PARTS; part++) print_split(writer, night, register_index, part);
        for (size_t hour = 0; hour < HOURS; hour++) print_hour(writer, night, register_index, hour);
    }
}

static void print_night(dump_old_writer *writer, const sales_night_t *night) {
    dump_old_begin(writer, "money.sales_night");
    dump_old_signed(writer, "night", night->night);
    night_counts(writer, night);
    night_cents(writer, night);
    dump_old_end(writer);
    print_cells(writer, night);
}

static void print_sales(dump_old_writer *writer, const sales_slice_t *slice) {
    size_t count = dump_old_clamp(slice->n_nights, SALES_NIGHTS_CAP);
    for (size_t index = 0; index < count && dump_old_status(writer) == DUMP_OLD_OK; index++) {
        print_night(writer, &slice->nights[index]);
    }
    print_receipts(writer, slice);
    dump_old_begin(writer, "money.sales_counts");
    dump_old_unsigned(writer, "nights", slice->n_nights);
    dump_old_unsigned(writer, "kept", slice->n_kept);
    dump_old_signed(writer, "taken_up_to", slice->taken_up_to_utc);
    dump_old_signed(writer, "frozen_up_to", slice->frozen_up_to_night);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_end(writer);
}

static void print_forecast(dump_old_writer *writer, const forecast_t *night) {
    dump_old_begin(writer, "money.forecast");
    dump_old_signed(writer, "night", night->night);
    dump_old_unsigned(writer, "has", night->has);
    dump_old_unsigned(writer, "source", night->source);
    dump_old_signed(writer, "made", night->made_utc);
    dump_old_signed(writer, "low", night->low_cents);
    dump_old_signed(writer, "expected", night->expected_cents);
    dump_old_signed(writer, "high", night->high_cents);
    dump_old_signed(writer, "bar", night->bar_cents);
    dump_old_signed(writer, "door", night->door_cents);
    dump_old_end(writer);
}

static void print_forecasts(dump_old_writer *writer, const forecast_slice_t *slice) {
    size_t count = dump_old_clamp(slice->n_nights, FORECAST_NIGHTS_CAP);
    for (size_t index = 0; index < count && dump_old_status(writer) == DUMP_OLD_OK; index++) {
        print_forecast(writer, &slice->nights[index]);
    }
    dump_old_begin(writer, "money.forecast_counts");
    dump_old_unsigned(writer, "nights", slice->n_nights);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_end(writer);
}

void dump_old_money(dump_old_writer *writer) {
    const sales_slice_t *sales = dump_old_slice(writer, SALES_SLICE, sizeof(sales_slice_t));
    const forecast_slice_t *forecast = dump_old_slice(writer, FORECAST_SLICE, sizeof(forecast_slice_t));
    if (sales == NULL || forecast == NULL) return;
    print_sales(writer, sales);
    print_forecasts(writer, forecast);
}
