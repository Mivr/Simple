#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

static const words_noun view_card_payments = {"payment", "payments"};
static const words_noun view_card_rows = {"Viva row", "Viva rows"};

static void view_card_put_side(rows *builder, const char *read_up_to, const char *not_read, int64_t up_to_utc) {
    if (up_to_utc <= 0) {
        rows_literal(builder, not_read);
        return;
    }
    rows_literal(builder, read_up_to);
    words_put_time(builder, VIEW_CARD_KEY_TIME, bank_lines_clamped_moment(up_to_utc), VIEW_CARD_UTC_OFFSET_S);
}

static void view_card_put_state(rows *builder, const view_card_subject *subject, const cardpay_match *match) {
    rows_begin(builder, VIEW_CARD_SHAPE_HEAD);
    rows_literal(builder, "Night ");
    view_card_put_night(builder, match->night);
    if (match->night > subject->tonight) {
        rows_literal(builder, ": not started.\n");
    } else if (match->viva_final != 0 && match->fiscal_final != 0) {
        rows_literal(builder, ": final on both sides.\n");
    } else {
        rows_literal(builder, ": not final: ");
        view_card_put_side(builder, "Viva read up to ", "Viva not read yet", money_bank_taken_up_to(subject->bank));
        view_card_put_side(builder, ", receipts taken in up to ", ", receipts not taken in yet",
                           money_sales_shared_taken_up_to(subject->sales));
        rows_literal(builder, ".\n");
    }
}

static void view_card_put_other(rows *builder, const money_bank_night *viva, const cardpay_match *match) {
    if (viva->other_sales == 0) return;
    rows_literal(builder, "Other Viva sources (not the venue's terminals): ");
    words_put_count(builder, VIEW_CARD_KEY_NUMBER, viva->other_sales, &view_card_payments);
    rows_literal(builder, ", ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, match->viva_other_cents);
    rows_literal(builder, ", not compared.\n");
}

static void view_card_put_not_counted(rows *builder, const cardpay_match *match) {
    if (match->not_counted == 0) return;
    rows_literal(builder, "Not counted: ");
    words_put_count(builder, VIEW_CARD_KEY_NUMBER, match->not_counted, &view_card_rows);
    rows_literal(builder, ", ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, match->not_counted_cents);
    rows_literal(builder, " (failed, pending, refunded, cancelled, disputed or not a card charge).\n");
}

static void view_card_put_extras(rows *builder, const money_bank_night *viva, const cardpay_match *match) {
    if (match->viva_tip_cents != 0) {
        rows_literal(builder, "Viva's own tip figure: ");
        words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, match->viva_tip_cents);
        rows_literal(builder, ".\n");
    }
    view_card_put_other(builder, viva, match);
    view_card_put_not_counted(builder, match);
}

static void view_card_put_totals(rows *builder, const view_card_subject *subject, const cardpay_match *match) {
    const money_bank_night *viva = money_bank_night_of(subject->bank, match->night);
    rows_literal(builder, "Viva card: ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, match->viva_cents);
    rows_literal(builder, " in ");
    words_put_count(builder, VIEW_CARD_KEY_NUMBER, viva != NULL ? viva->sales : 0u, &view_card_payments);
    rows_literal(builder, ".\n");
    if (viva != NULL) view_card_put_extras(builder, viva, match);
    rows_literal(builder, "Receipts paid by card: ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, match->fiscal_card_cents);
    rows_literal(builder, "; tips on the receipts: ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, match->fiscal_tip_cents);
    rows_literal(builder, ".\n");
    view_card_put_difference(builder, match->difference_cents, true);
    rows_literal(builder, ".\n");
}

static const char *view_card_older_side(const cardpay_match *match) {
    if (match->viva_whole == 0 && match->fiscal_whole == 0) return "Viva payments and receipts";
    return match->viva_whole == 0 ? "Viva payments" : "receipts";
}

static bool view_card_put_matching(rows *builder, const cardpay_match *match) {
    if (match->viva_whole == 0 || match->fiscal_whole == 0) {
        rows_literal(builder, "Payments cannot be matched one by one: the night is older than the kept ");
        rows_literal(builder, view_card_older_side(match));
        rows_literal(builder, "; totals only.\n");
        return false;
    }
    rows_literal(builder, "Matched one to one: ");
    rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, (uint64_t)match->matched_near + match->matched_far);
    rows_literal(builder, " (");
    rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, match->matched_near);
    rows_literal(builder, " within 10 minutes, ");
    rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, match->matched_far);
    rows_literal(builder, " within an hour).\n");
    if (match->truncated != 0) rows_literal(builder, "Only the first 1024 payments of each side were matched.\n");
    return true;
}

static bool view_card_has_record(const view_card_subject *subject, int32_t night) {
    return money_bank_night_of(subject->bank, night) != NULL || money_sales_shared_night_of(subject->sales, night) != NULL;
}

static void view_card_put_empty(rows *builder, const view_card_subject *subject, int32_t night) {
    rows_begin(builder, VIEW_CARD_SHAPE_HEAD);
    rows_literal(builder, "Night ");
    view_card_put_night(builder, night);
    rows_literal(builder, night > subject->tonight ? ": not started.\n" : ": no card payments on either side.\n");
}

void view_card_fill_night(rows *builder, const view_card_subject *subject) {
    int32_t night = subject->answered->night;
    cardpay_match *match = &subject->scratch->match;
    uint32_t start = rows_shown(builder);
    if (!view_card_has_record(subject, night) || !cardpay_match_night(subject->bank, subject->sales, night, match)) {
        view_card_put_empty(builder, subject, night);
        return;
    }
    view_card_put_state(builder, subject, match);
    rows_begin(builder, VIEW_CARD_SHAPE_LINE);
    view_card_put_totals(builder, subject, match);
    if (view_card_put_matching(builder, match)) view_card_put_unmatched(builder, subject, start);
}

void view_card_fill_card(rows *builder, const void *subject) {
    const view_card_subject *held = subject;
    if (held->answered->night != 0) {
        view_card_fill_night(builder, held);
        return;
    }
    view_card_fill_list(builder, held);
}
