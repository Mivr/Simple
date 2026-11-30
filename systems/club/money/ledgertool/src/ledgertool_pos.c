#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static const ledgertool_noun_t nights_noun = {"night", "nights"};

typedef struct {
    bool listed, imported, known, final, booked;
    int64_t pos_cents, booked_cents;
} pos_night_t;

typedef struct {
    uint32_t listed, pos_nights, not_booked;
    int64_t pos_cents, booked_cents;
} pos_totals_t;

static void night_of(const ledgertool_ctx_t *ctx, int32_t night, pos_night_t *view) {
    const sales_night_t *record = sales_night(ctx->sales, night);
    bool receipts = record != NULL && record->source == SALES_SOURCE_RECEIPTS;
    memset(view, 0, sizeof *view);
    view->booked = ledger_till_entry(ctx->ledger, night) != 0;
    view->listed = view->booked || (receipts && record->cash_cents != 0);
    view->imported = record != NULL && record->source == SALES_SOURCE_TOTALS;
    view->pos_cents = receipts ? record->cash_cents : 0;
    view->final = !receipts || sales_night_final(ctx->sales, night);
    view->booked_cents = ledger_till_cash(ctx->ledger, night);
}

static void add_night(pos_totals_t *totals, const pos_night_t *view) {
    totals->listed++;
    if (view->imported) return;
    totals->pos_nights++;
    totals->pos_cents += view->pos_cents;
    totals->booked_cents += view->booked_cents;
    if (!view->booked) totals->not_booked++;
}

static void gather(const ledgertool_ctx_t *ctx, int32_t from_night, int32_t to_night, pos_totals_t *totals) {
    pos_night_t view;
    int32_t night;
    memset(totals, 0, sizeof *totals);
    for (night = from_night; night <= to_night; night++) {
        night_of(ctx, night, &view);
        if (view.listed) add_night(totals, &view);
    }
}

static void put_night(core_buf_t *text, int32_t night, const pos_night_t *view) {
    ledgertool_put_date(text, night);
    ledgertool_put(text, " ");
    ledgertool_put_weekday(text, night);
    if (view->imported) {
        ledgertool_put(text, " | POS cash not known (imported night totals) | booked ");
        ledgertool_put_cents(text, view->booked_cents);
        ledgertool_put(text, "\n");
        return;
    }
    ledgertool_put(text, " | POS cash ");
    ledgertool_put_cents(text, view->pos_cents);
    if (!view->final) ledgertool_put(text, ", not final");
    if (!view->booked) {
        ledgertool_put(text, " | booked none | not booked\n");
        return;
    }
    ledgertool_put(text, " | booked ");
    ledgertool_put_cents(text, view->booked_cents);
    ledgertool_put(text, " | difference ");
    ledgertool_put_signed_cents(text, view->booked_cents - view->pos_cents);
    ledgertool_put(text, "\n");
}

static void put_left_out(core_buf_t *text, const pos_totals_t *totals) {
    if (totals->listed == totals->pos_nights) return;
    ledgertool_put(text, "; ");
    ledgertool_put_count(text, totals->listed - totals->pos_nights, "night", "nights");
    ledgertool_put(text, " of imported night totals left out");
}

static void put_closing(core_buf_t *text, const pos_totals_t *totals) {
    ledgertool_put(text, "POS cash ");
    ledgertool_put_cents(text, totals->pos_cents);
    ledgertool_put(text, " on ");
    ledgertool_put_count(text, totals->pos_nights, "night", "nights");
    ledgertool_put(text, totals->pos_nights == 1 ? "; till cash booked on that night "
                                                 : "; till cash booked on those nights ");
    ledgertool_put_cents(text, totals->booked_cents);
    ledgertool_put(text, "; difference ");
    ledgertool_put_signed_cents(text, totals->booked_cents - totals->pos_cents);
    ledgertool_put(text, "; ");
    ledgertool_put_count(text, totals->not_booked, "night", "nights");
    ledgertool_put(text, " not booked");
    put_left_out(text, totals);
    ledgertool_put_line(text, ".");
}

static size_t closing_bytes(core_buf_t *text, const pos_totals_t *totals) {
    size_t mark = core_buf_len(text), bytes;
    put_closing(text, totals);
    bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}

static uint32_t put_nights(core_buf_t *text, const ledgertool_ctx_t *ctx, int32_t from_night, int32_t to_night,
                           uint32_t offset, size_t limit) {
    pos_night_t view;
    uint32_t index = 0, shown = 0;
    int32_t night;
    for (night = from_night; night <= to_night; night++) {
        size_t mark = core_buf_len(text);
        night_of(ctx, night, &view);
        if (!view.listed || index++ < offset) continue;
        put_night(text, night, &view);
        if (core_buf_len(text) > limit) {
            core_buf_truncate(text, mark);
            break;
        }
        shown++;
    }
    return shown;
}

void ledgertool_put_till_section(core_buf_t *text, const ledgertool_ctx_t *ctx, int32_t from_night,
                                 int32_t to_night, uint32_t offset, size_t start) {
    pos_totals_t totals;
    size_t limit;
    uint32_t shown;
    gather(ctx, from_night, to_night, &totals);
    if (totals.listed == 0) return;
    ledgertool_put_line(text, "Till cash against the POS receipts (cash paid on the night's receipts, refunds "
                              "subtracted, tips recorded at the POS included):");
    limit = start + LEDGERTOOL_TEXT_BUDGET - LEDGERTOOL_NOT_SHOWN_RESERVE - closing_bytes(text, &totals);
    shown = offset < totals.listed ? put_nights(text, ctx, from_night, to_night, offset, limit) : 0;
    if (offset + shown < totals.listed) {
        ledgertool_put_not_shown(text, totals.listed - offset - shown, offset + shown, nights_noun);
    }
    put_closing(text, &totals);
}
