#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_model.h"

static void put_side(const char *read_up_to, const char *not_read, int64_t up_to_utc) {
    if (up_to_utc <= 0) {
        view_card_model_put(not_read);
        return;
    }
    view_card_model_put(read_up_to);
    model_time(up_to_utc);
}

static void put_state(const model_state *state, const cardpay_match *match) {
    view_card_model_put("Night ");
    model_date(match->night);
    view_card_model_put(" (");
    model_weekday(match->night, true);
    view_card_model_put(")");
    if (match->night > state->tonight) {
        view_card_model_put(": not started.\n");
    } else if (match->viva_final != 0 && match->fiscal_final != 0) {
        view_card_model_put(": final on both sides.\n");
    } else {
        view_card_model_put(": not final: ");
        put_side("Viva read up to ", "Viva not read yet", money_bank_taken_up_to(state->bank));
        put_side(", receipts taken in up to ", ", receipts not taken in yet", money_sales_shared_taken_up_to(state->sales));
        view_card_model_put(".\n");
    }
}

static void put_extras(const money_bank_night *viva) {
    if (viva->tip_cents != 0) {
        view_card_model_put("Viva's own tip figure: ");
        view_card_model_eur(viva->tip_cents);
        view_card_model_put(".\n");
    }
    if (viva->other_sales != 0) {
        view_card_model_put("Other Viva sources (not the venue's terminals): ");
        model_count(viva->other_sales, "payment", "payments");
        view_card_model_put(", ");
        view_card_model_eur(viva->other_cents);
        view_card_model_put(", not compared.\n");
    }
    if (viva->not_counted != 0) {
        view_card_model_put("Not counted: ");
        model_count(viva->not_counted, "Viva row", "Viva rows");
        view_card_model_put(", ");
        view_card_model_eur(viva->not_counted_cents);
        view_card_model_put(" (failed, pending, refunded, cancelled, disputed or not a card charge).\n");
    }
}

static void put_totals(const model_state *state, const cardpay_match *match) {
    const money_bank_night *viva = money_bank_night_of(state->bank, match->night);
    view_card_model_put("Viva card: ");
    view_card_model_eur(match->viva_cents);
    view_card_model_put(" in ");
    model_count(viva != NULL ? viva->sales : 0u, "payment", "payments");
    view_card_model_put(".\n");
    if (viva != NULL) put_extras(viva);
    view_card_model_put("Receipts paid by card: ");
    view_card_model_eur(match->fiscal_card_cents);
    view_card_model_put("; tips on the receipts: ");
    view_card_model_eur(match->fiscal_tip_cents);
    view_card_model_put(".\n");
    model_difference(match->difference_cents, true);
    view_card_model_put(".\n");
}

static bool put_matching(const cardpay_match *match) {
    const char *older = match->viva_whole == 0 && match->fiscal_whole == 0 ? "Viva payments and receipts"
                        : match->viva_whole == 0                          ? "Viva payments"
                                                                           : "receipts";
    if (match->viva_whole == 0 || match->fiscal_whole == 0) {
        view_card_model_put("Payments cannot be matched one by one: the night is older than the kept ");
        view_card_model_put(older);
        view_card_model_put("; totals only.\n");
        return false;
    }
    view_card_model_put("Matched one to one: ");
    model_u64((uint64_t)match->matched_near + match->matched_far);
    view_card_model_put(" (");
    model_u64(match->matched_near);
    view_card_model_put(" within 10 minutes, ");
    model_u64(match->matched_far);
    view_card_model_put(" within an hour).\n");
    if (match->truncated != 0) view_card_model_put("Only the first 1024 payments of each side were matched.\n");
    return true;
}

void model_night(const model_state *state, int32_t night, uint32_t offset) {
    static cardpay_match match;
    size_t start = model_length();
    bool held = money_bank_night_of(state->bank, night) != NULL || money_sales_shared_night_of(state->sales, night) != NULL;
    if (!held || !cardpay_match_night(state->bank, state->sales, night, &match)) {
        view_card_model_put("Night ");
        model_date(night);
        view_card_model_put(" (");
        model_weekday(night, true);
        view_card_model_put(")");
        view_card_model_put(night > state->tonight ? ": not started.\n" : ": no card payments on either side.\n");
        return;
    }
    put_state(state, &match);
    put_totals(state, &match);
    if (put_matching(&match)) model_unmatched(&match, offset, start);
}
