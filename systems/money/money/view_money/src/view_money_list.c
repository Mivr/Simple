#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_money/src/view_money_glue.h"

typedef struct view_money_totals {
    view_money_amounts amounts;
    uint64_t receipts;
    uint64_t voided;
    int64_t forecast_expected;
    int64_t forecast_income;
    int64_t forecast_ahead;
    uint32_t listed;
    uint32_t forecast_nights;
    uint32_t ahead_nights;
    uint32_t not_final;
    uint32_t receipt_nights;
    uint32_t imported_nights;
} view_money_totals;

static void add_record(view_money_totals *totals, const money_sales_shared_night *record) {
    view_money_amounts_add(&totals->amounts, record);
    totals->receipts += record->receipts;
    totals->voided += record->voided;
    if (record->source == MONEY_SOURCE_TOTALS) totals->imported_nights++;
    if (record->source == MONEY_SOURCE_RECEIPTS) totals->receipt_nights++;
}

static void add_forecast(view_money_totals *totals, const view_money_night *current) {
    if (current->forecast == NULL) return;
    if (!current->started) {
        totals->forecast_ahead = view_money_add(totals->forecast_ahead, current->forecast->expected_cents);
        totals->ahead_nights++;
        return;
    }
    totals->forecast_expected = view_money_add(totals->forecast_expected, current->forecast->expected_cents);
    totals->forecast_income = view_money_add(totals->forecast_income, view_money_income(current->record));
    totals->forecast_nights++;
}

static void add_night(view_money_totals *totals, const view_money_night *current) {
    totals->listed++;
    if (current->record != NULL) add_record(totals, current->record);
    add_forecast(totals, current);
    if (current->state == VIEW_MONEY_STATE_RUNNING || current->state == VIEW_MONEY_STATE_NOTHING_TAKEN) totals->not_final++;
}

static view_money_totals gather(const view_money_subject *subject) {
    view_money_totals totals = {0};
    view_money_night current;
    for (int32_t night = subject->answered->first_night; night <= subject->answered->last_night; night++) {
        view_money_night_of(subject, night, &current);
        if (view_money_night_listed(&current)) add_night(&totals, &current);
    }
    return totals;
}

static void put_header(rows *builder, const view_money_subject *subject, uint32_t listed) {
    rows_begin(builder, VIEW_MONEY_SHAPE_HEAD);
    words_put_count(builder, VIEW_MONEY_KEY_COUNT, listed, &(words_noun){"night", "nights"});
    rows_literal(builder, " from ");
    words_put_date(builder, VIEW_MONEY_KEY_DATE, subject->answered->first_night);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_MONEY_KEY_DATE, subject->answered->last_night);
    rows_literal(builder, " with income, a forecast or an event. Amounts in EUR, gross (VAT included); ");
    rows_literal(builder, "income does not include tips.\n");
}

static void put_forecast_ahead(rows *builder, const view_money_totals *totals) {
    rows_literal(builder, "forecast ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, totals->forecast_ahead);
    rows_literal(builder, " over ");
    words_put_count(builder, VIEW_MONEY_KEY_COUNT, totals->ahead_nights, &(words_noun){"night", "nights"});
    rows_literal(builder, " not started yet");
}

static void put_forecast_total(rows *builder, const view_money_totals *totals) {
    if (totals->forecast_nights == 0) {
        if (totals->ahead_nights > 0) put_forecast_ahead(builder, totals);
        rows_literal(builder, totals->ahead_nights > 0 ? "; nothing to compare yet.\n" : "no forecast to compare.\n");
        return;
    }
    rows_literal(builder, "forecast ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, totals->forecast_expected);
    rows_literal(builder, " vs income ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, totals->forecast_income);
    rows_literal(builder, ", diff ");
    view_money_put_versus(builder, totals->forecast_income, totals->forecast_expected);
    rows_literal(builder, " over ");
    words_put_count(builder, VIEW_MONEY_KEY_COUNT, totals->forecast_nights, &(words_noun){"night", "nights"});
    rows_literal(builder, " with a forecast.\n");
}

static void put_receipt_totals(rows *builder, const view_money_totals *totals) {
    view_money_put_payments_segments(builder, &totals->amounts);
    rows_literal(builder, "receipts ");
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, totals->receipts);
    rows_literal(builder, ", voided ");
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, totals->voided);
    if (totals->imported_nights == 0) return;
    rows_literal(builder, " on the ");
    words_put_count(builder, VIEW_MONEY_KEY_COUNT, totals->receipt_nights, &(words_noun){"night", "nights"});
    rows_literal(builder, " with POS receipts; cash, card and tips not known for the ");
    words_put_count(builder, VIEW_MONEY_KEY_COUNT, totals->imported_nights, &(words_noun){"imported night", "imported nights"});
}

static void put_money_totals(rows *builder, const view_money_totals *totals) {
    bool imported_only = totals->imported_nights > 0 && totals->receipt_nights == 0;
    view_money_put_income_sum(builder, &totals->amounts, !imported_only);
    rows_literal(builder, " | ");
    if (imported_only) {
        rows_literal(builder, "cash, card and tips not known: imported night totals have bar and door only");
    } else {
        put_receipt_totals(builder, totals);
    }
    rows_literal(builder, " | ");
}

static void put_trailer(rows *builder, const view_money_subject *subject, const view_money_totals *totals) {
    rows_literal(builder, "Totals over ");
    words_put_count(builder, VIEW_MONEY_KEY_COUNT, totals->listed, &(words_noun){"night", "nights"});
    rows_literal(builder, ": ");
    put_money_totals(builder, totals);
    put_forecast_total(builder, totals);
    if (totals->not_final > 0) {
        rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, totals->not_final);
        rows_literal(builder, totals->not_final == 1u ? " of these nights is not final.\n"
                                                      : " of these nights are not final.\n");
    }
    if (money_sales_shared_nights_full(subject->sales)) view_money_put_table_full(builder);
    rows_literal(builder, "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are ");
    rows_literal(builder, "not included.\n");
}

static uint32_t trailer_bytes(rows *builder, const view_money_subject *subject, const view_money_totals *totals) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    put_trailer(builder, subject, totals);
    uint32_t bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

static uint32_t put_lines(rows *builder, const view_money_subject *subject, int64_t limit) {
    view_money_night current;
    uint32_t index = 0;
    uint32_t shown = 0;
    for (int32_t night = subject->answered->first_night; night <= subject->answered->last_night; night++) {
        rows mark = *builder;
        view_money_night_of(subject, night, &current);
        if (!view_money_night_listed(&current)) continue;
        if (index++ < subject->answered->offset) continue;
        view_money_put_night_line(builder, &current);
        if ((int64_t)rows_shown(builder) > limit) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    return shown;
}

static void put_not_shown(rows *builder, uint32_t not_shown, uint32_t next_offset) {
    words_put_count(builder, VIEW_MONEY_KEY_COUNT, not_shown, &(words_noun){"more night", "more nights"});
    rows_literal(builder, " not shown; call again with offset ");
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, next_offset);
    rows_literal(builder, " to see them.\n");
}

void view_money_fill_list(rows *builder, const void *subject) {
    const view_money_subject *view_subject = subject;
    view_money_totals totals = gather(view_subject);
    int64_t limit;
    uint32_t shown;
    uint32_t offset = view_subject->answered->offset;
    put_header(builder, view_subject, totals.listed);
    if (totals.listed == 0) return;
    limit = (int64_t)VIEW_MONEY_TEXT_BUDGET - VIEW_MONEY_NOT_SHOWN_RESERVE - trailer_bytes(builder, view_subject, &totals);
    shown = put_lines(builder, view_subject, limit);
    rows_begin(builder, VIEW_MONEY_SHAPE_HEAD);
    put_trailer(builder, view_subject, &totals);
    if (offset + shown < totals.listed) put_not_shown(builder, totals.listed - offset - shown, offset + shown);
}
