#include "systems/club/money/moneytool/src/moneytool_impl.h"

typedef struct {
    int64_t bar, door, other_reg, cash, card, other_pay, tips;
    uint64_t receipts, voided;
    int64_t forecast_expected, forecast_income;
    uint32_t listed, forecast_nights, not_final;
} moneytool_totals_t;

static void add_record(moneytool_totals_t *totals, const sales_night_t *record) {
    totals->bar += record->bar_cents;
    totals->door += record->door_cents;
    totals->other_reg += record->other_reg_cents;
    totals->cash += record->cash_cents;
    totals->card += record->card_cents;
    totals->other_pay += record->other_pay_cents;
    totals->tips += record->tip_cents;
    totals->receipts += record->receipts;
    totals->voided += record->voided;
}

static void add_night(moneytool_totals_t *totals, const moneytool_night_t *view) {
    totals->listed++;
    if (view->record != NULL) add_record(totals, view->record);
    if (view->forecast != NULL && view->started) {
        totals->forecast_expected += view->forecast->expected_cents;
        totals->forecast_income += moneytool_income(view->record);
        totals->forecast_nights++;
    }
    if (view->state == MONEYTOOL_STATE_RUNNING || view->state == MONEYTOOL_STATE_NOTHING_TAKEN) totals->not_final++;
}

static void gather(const moneytool_ctx_t *ctx, int32_t from_night, int32_t to_night, moneytool_totals_t *totals) {
    moneytool_night_t view;
    int32_t night;
    for (night = from_night; night <= to_night; night++) {
        moneytool_night_view(ctx, night, &view);
        if (moneytool_night_listed(&view)) add_night(totals, &view);
    }
}

static void put_header(core_buf_t *text, uint32_t listed, int32_t from_night, int32_t to_night) {
    moneytool_put_u64(text, listed);
    moneytool_put(text, " nights from ");
    moneytool_put_date(text, from_night);
    moneytool_put(text, " to ");
    moneytool_put_date(text, to_night);
    moneytool_put(text, " with income, a forecast or an event. Amounts in EUR, gross (VAT included); income does "
                        "not include tips.\n");
}

static void put_forecast_total(core_buf_t *text, const moneytool_totals_t *totals) {
    if (totals->forecast_nights == 0) {
        moneytool_put(text, "no forecast to compare.\n");
        return;
    }
    moneytool_put(text, "forecast ");
    moneytool_put_cents(text, totals->forecast_expected);
    moneytool_put(text, " vs income ");
    moneytool_put_cents(text, totals->forecast_income);
    moneytool_put(text, ", diff ");
    moneytool_put_versus(text, totals->forecast_income, totals->forecast_expected);
    moneytool_put(text, " over ");
    moneytool_put_u64(text, totals->forecast_nights);
    moneytool_put(text, " nights with a forecast.\n");
}

static void put_trailer(core_buf_t *text, const moneytool_ctx_t *ctx, const moneytool_totals_t *totals) {
    moneytool_put(text, "Totals over ");
    moneytool_put_u64(text, totals->listed);
    moneytool_put(text, " nights: ");
    moneytool_put_income_sum(text, totals->bar, totals->door, &totals->other_reg);
    moneytool_put(text, " | ");
    moneytool_put_payments_segments(text, totals->cash, totals->card, totals->other_pay, totals->tips);
    moneytool_put(text, "receipts ");
    moneytool_put_u64(text, totals->receipts);
    moneytool_put(text, ", voided ");
    moneytool_put_u64(text, totals->voided);
    moneytool_put(text, " | ");
    put_forecast_total(text, totals);
    if (totals->not_final > 0) {
        moneytool_put_u64(text, totals->not_final);
        moneytool_put(text, " of these nights are not final.\n");
    }
    if (sales_nights_full(ctx->sales)) moneytool_put_table_full(text);
    moneytool_put(text, "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                        "included.\n");
}

static size_t trailer_bytes(core_buf_t *text, const moneytool_ctx_t *ctx, const moneytool_totals_t *totals) {
    size_t mark = core_buf_len(text);
    size_t bytes;
    put_trailer(text, ctx, totals);
    bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}

static uint32_t put_lines(core_buf_t *text, const moneytool_ctx_t *ctx, int32_t from_night, int32_t to_night,
                          uint32_t offset, size_t limit) {
    moneytool_night_t view;
    uint32_t index = 0, shown = 0;
    int32_t night;
    for (night = from_night; night <= to_night; night++) {
        size_t mark = core_buf_len(text);
        moneytool_night_view(ctx, night, &view);
        if (!moneytool_night_listed(&view)) continue;
        if (index++ < offset) continue;
        moneytool_put_night_line(text, &view);
        if (core_buf_len(text) > limit) {
            core_buf_truncate(text, mark);
            break;
        }
        shown++;
    }
    return shown;
}

static void put_not_shown(core_buf_t *text, uint32_t not_shown, uint32_t next_offset) {
    moneytool_put_u64(text, not_shown);
    moneytool_put(text, " more nights not shown; call again with offset ");
    moneytool_put_u64(text, next_offset);
    moneytool_put(text, " to see them.\n");
}

void moneytool_write_range(const moneytool_ctx_t *ctx, int32_t from_night, int32_t to_night, uint32_t offset,
                           core_buf_t *text) {
    moneytool_totals_t totals = {0};
    size_t start = core_buf_len(text);
    size_t limit;
    uint32_t shown;
    gather(ctx, from_night, to_night, &totals);
    put_header(text, totals.listed, from_night, to_night);
    if (totals.listed == 0) return;
    limit = start + MONEYTOOL_TEXT_BUDGET - MONEYTOOL_NOT_SHOWN_RESERVE - trailer_bytes(text, ctx, &totals);
    shown = put_lines(text, ctx, from_night, to_night, offset, limit);
    put_trailer(text, ctx, &totals);
    if (offset + shown < totals.listed) put_not_shown(text, totals.listed - offset - shown, offset + shown);
}
