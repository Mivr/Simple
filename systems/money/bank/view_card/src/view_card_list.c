#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

static const words_noun view_card_nights = {"night with card money", "nights with card money"};

static view_card_walk view_card_start_walk(const view_card_subject *subject) {
    const bank_answered_card *answered = subject->answered;
    money_bank_span span = {.from_night = answered->from_day, .to_night = answered->to_day};
    money_sales_shared_range range = {.first_night = answered->from_day, .last_night = answered->to_day};
    view_card_walk walk;
    walk.viva_count = money_bank_nights_between(subject->bank, &span, subject->scratch->viva_nights, VIEW_CARD_RANGE_NIGHTS);
    walk.fiscal_count =
        money_sales_shared_nights_between(subject->sales, &range, subject->scratch->fiscal_nights, VIEW_CARD_RANGE_NIGHTS);
    walk.viva_at = walk.viva_count;
    walk.fiscal_at = walk.fiscal_count;
    return walk;
}

static view_card_pair view_card_pair_at(const view_card_subject *subject, view_card_walk *walk, int32_t night) {
    const view_card_scratch *scratch = subject->scratch;
    view_card_pair pair = {NULL, NULL, 0, 0};
    while (walk->viva_at > 0 && scratch->viva_nights[walk->viva_at - 1u]->night > night) walk->viva_at--;
    while (walk->fiscal_at > 0 && scratch->fiscal_nights[walk->fiscal_at - 1u]->night > night) walk->fiscal_at--;
    if (walk->viva_at > 0 && scratch->viva_nights[walk->viva_at - 1u]->night == night) {
        pair.viva = scratch->viva_nights[walk->viva_at - 1u];
        pair.viva_cents = pair.viva->amount_cents;
    }
    if (walk->fiscal_at > 0 && scratch->fiscal_nights[walk->fiscal_at - 1u]->night == night) {
        pair.fiscal = scratch->fiscal_nights[walk->fiscal_at - 1u];
        pair.fiscal_cents = pair.fiscal->card_cents;
    }
    return pair;
}

static void view_card_put_side(rows *builder, int64_t viva_cents, int64_t fiscal_cents) {
    if (viva_cents == fiscal_cents) {
        rows_literal(builder, " | equal\n");
        return;
    }
    rows_literal(builder, viva_cents > fiscal_cents ? " | Viva +" : " | receipts +");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, viva_cents > fiscal_cents ? view_card_sub(viva_cents, fiscal_cents)
                                                          : view_card_sub(fiscal_cents, viva_cents));
    rows_literal(builder, "\n");
}

static void view_card_put_night_line(rows *builder, const view_card_subject *subject, int32_t night,
                                     const view_card_pair *pair) {
    bool final = money_bank_night_final(subject->bank, night) && money_sales_shared_night_final(subject->sales, night);
    rows_begin(builder, VIEW_CARD_SHAPE_LINE);
    words_put_date(builder, VIEW_CARD_KEY_DATE, night);
    rows_literal(builder, " ");
    view_card_put_weekday(builder, night, false);
    rows_literal(builder, final ? " | final | Viva " : " | not final | Viva ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, pair->viva_cents);
    rows_literal(builder, " (");
    rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, pair->viva != NULL ? pair->viva->sales : 0u);
    rows_literal(builder, ") | receipts ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, pair->fiscal_cents);
    rows_literal(builder, " | tips ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, pair->fiscal != NULL ? pair->fiscal->tip_cents : 0);
    view_card_put_side(builder, pair->viva_cents, pair->fiscal_cents);
}

static void view_card_put_header(rows *builder, const bank_answered_card *answered, const view_card_totals *totals) {
    rows_begin(builder, VIEW_CARD_SHAPE_HEAD);
    rows_literal(builder, totals->nights == 0 ? "No card income from " : "Card income ");
    words_put_date(builder, VIEW_CARD_KEY_DATE, answered->from_day);
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_CARD_KEY_DATE, answered->to_day);
    if (totals->nights == 0) {
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, ": ");
    words_put_count(builder, VIEW_CARD_KEY_NUMBER, totals->nights, &view_card_nights);
    rows_literal(builder, ", Viva ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, totals->viva_cents);
    rows_literal(builder, ", receipts ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, totals->fiscal_cents);
    rows_literal(builder, ", ");
    view_card_put_difference(builder, view_card_sub(totals->viva_cents, totals->fiscal_cents), false);
    rows_literal(builder, ".\n");
}

static view_card_totals view_card_totals_of(const view_card_subject *subject) {
    const bank_answered_card *answered = subject->answered;
    view_card_walk walk = view_card_start_walk(subject);
    view_card_totals totals = {0, 0, 0};
    for (int32_t night = answered->to_day; night >= answered->from_day; night--) {
        view_card_pair pair = view_card_pair_at(subject, &walk, night);
        if (pair.viva == NULL && pair.fiscal == NULL) continue;
        totals.nights++;
        totals.viva_cents = bank_lines_sum(totals.viva_cents, pair.viva_cents);
        totals.fiscal_cents = bank_lines_sum(totals.fiscal_cents, pair.fiscal_cents);
    }
    return totals;
}

void view_card_fill_list(rows *builder, const view_card_subject *subject) {
    const bank_answered_card *answered = subject->answered;
    view_card_totals totals = view_card_totals_of(subject);
    view_card_walk walk = view_card_start_walk(subject);
    view_card_put_header(builder, answered, &totals);
    for (int32_t night = answered->to_day; night >= answered->from_day; night--) {
        view_card_pair pair = view_card_pair_at(subject, &walk, night);
        if (pair.viva != NULL || pair.fiscal != NULL) view_card_put_night_line(builder, subject, night, &pair);
    }
}
