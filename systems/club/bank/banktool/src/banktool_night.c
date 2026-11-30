#include "systems/club/bank/banktool/src/banktool_internal.h"

static const banktool_noun_t payments_noun = {"payment", "payments"};
static const banktool_noun_t rows_noun = {"Viva row", "Viva rows"};

void banktool_put_difference(core_buf_t *text, int64_t difference, bool sentence) {
    banktool_put(text, sentence ? "Difference: " : "difference: ");
    if (difference > 0) {
        banktool_put(text, "Viva has ");
        banktool_put_cents(text, difference);
        banktool_put(text, " more than the receipts");
    } else if (difference < 0) {
        banktool_put(text, "the receipts have ");
        banktool_put_cents(text, -difference);
        banktool_put(text, " more card money than Viva");
    } else {
        banktool_put(text, "none");
    }
}

static void put_side(core_buf_t *text, const char *read_up_to, const char *not_read, int64_t up_to_utc) {
    if (up_to_utc <= 0) {
        banktool_put(text, not_read);
        return;
    }
    banktool_put(text, read_up_to);
    banktool_put_time(text, up_to_utc);
}

static void put_state(core_buf_t *text, const banktool_run_t *run, const cardpay_match_t *match) {
    banktool_put(text, "Night ");
    banktool_put_night(text, match->night);
    if (match->night > run->tonight) {
        banktool_put_line(text, ": not started.");
    } else if (match->viva_final != 0 && match->fiscal_final != 0) {
        banktool_put_line(text, ": final on both sides.");
    } else {
        banktool_put(text, ": not final: ");
        put_side(text, "Viva read up to ", "Viva not read yet", cardpay_taken_up_to(run->cardpay));
        put_side(text, ", receipts taken in up to ", ", receipts not taken in yet", sales_taken_up_to(run->sales));
        banktool_put_line(text, ".");
    }
}

static void put_viva_extras(core_buf_t *text, const cardpay_night_t *viva) {
    if (viva->tip_cents != 0) {
        banktool_put(text, "Viva's own tip figure: ");
        banktool_put_cents(text, viva->tip_cents);
        banktool_put_line(text, ".");
    }
    if (viva->other_sales != 0) {
        banktool_put(text, "Other Viva sources (not the venue's terminals): ");
        banktool_put_count(text, viva->other_sales, payments_noun);
        banktool_put(text, ", ");
        banktool_put_cents(text, viva->other_cents);
        banktool_put_line(text, ", not compared.");
    }
    if (viva->not_counted != 0) {
        banktool_put(text, "Not counted: ");
        banktool_put_count(text, viva->not_counted, rows_noun);
        banktool_put(text, ", ");
        banktool_put_cents(text, viva->not_counted_cents);
        banktool_put_line(text,
                          " (failed, pending, refunded, cancelled, disputed or not a card charge).");
    }
}

static void put_totals(core_buf_t *text, const banktool_run_t *run, const cardpay_match_t *match) {
    const cardpay_night_t *viva = cardpay_night(run->cardpay, match->night);
    banktool_put(text, "Viva card: ");
    banktool_put_cents(text, match->viva_cents);
    banktool_put(text, " in ");
    banktool_put_count(text, viva != NULL ? viva->sales : 0u, payments_noun);
    banktool_put_line(text, ".");
    if (viva != NULL) put_viva_extras(text, viva);
    banktool_put(text, "Receipts paid by card: ");
    banktool_put_cents(text, match->fiscal_card_cents);
    banktool_put(text, "; tips on the receipts: ");
    banktool_put_cents(text, match->fiscal_tip_cents);
    banktool_put_line(text, ".");
    banktool_put_difference(text, match->difference_cents, true);
    banktool_put_line(text, ".");
}

static const char *older_side(const cardpay_match_t *match) {
    if (match->viva_whole == 0 && match->fiscal_whole == 0) return "Viva payments and receipts";
    return match->viva_whole == 0 ? "Viva payments" : "receipts";
}

static bool put_matching(core_buf_t *text, const cardpay_match_t *match) {
    if (match->viva_whole == 0 || match->fiscal_whole == 0) {
        banktool_put(text, "Payments cannot be matched one by one: the night is older than the kept ");
        banktool_put(text, older_side(match));
        banktool_put_line(text, "; totals only.");
        return false;
    }
    banktool_put(text, "Matched one to one: ");
    banktool_put_u64(text, (uint64_t)match->matched_near + match->matched_far);
    banktool_put(text, " (");
    banktool_put_u64(text, match->matched_near);
    banktool_put(text, " within 10 minutes, ");
    banktool_put_u64(text, match->matched_far);
    banktool_put_line(text, " within an hour).");
    if (match->truncated != 0) banktool_put_line(text, "Only the first 1024 payments of each side were matched.");
    return true;
}

static bool has_record(const banktool_run_t *run, int32_t night) {
    return cardpay_night(run->cardpay, night) != NULL || sales_night(run->sales, night) != NULL;
}

static void put_empty_night(core_buf_t *text, const banktool_run_t *run, int32_t night) {
    banktool_put(text, "Night ");
    banktool_put_night(text, night);
    banktool_put_line(text, night > run->tonight ? ": not started." : ": no card payments on either side.");
}

void banktool_write_night(banktool_run_t *run, int32_t night, uint32_t offset, core_buf_t *text) {
    cardpay_match_t *match = &run->ctx->match;
    size_t start = core_buf_len(text);
    if (!has_record(run, night) || !cardpay_match_night(run->cardpay, run->sales, night, match)) {
        put_empty_night(text, run, night);
        return;
    }
    put_state(text, run, match);
    put_totals(text, run, match);
    if (put_matching(text, match)) banktool_write_unmatched(run, offset, start, text);
}
