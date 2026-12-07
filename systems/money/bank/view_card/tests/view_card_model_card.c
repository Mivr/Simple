#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_model.h"

static bool day_ok(int32_t day) {
    return day >= 10957 && day <= 47481;
}

bool view_card_model_valid_read(const bank_answered_card *answered) {
    int64_t nights = (int64_t)answered->to_day - answered->from_day + 1;
    if (answered->call.ticket.tool == 1) {
        if (answered->dates_given > 3 || answered->include_archived > 1) return false;
        return day_ok(answered->from_day) && day_ok(answered->to_day) && answered->to_day >= answered->from_day;
    }
    if (answered->night != 0) return day_ok(answered->night);
    return day_ok(answered->from_day) && day_ok(answered->to_day) && nights >= 1 && nights <= MODEL_NIGHTS_MAX;
}

static void put_side(int64_t viva_cents, int64_t fiscal_cents) {
    if (viva_cents == fiscal_cents) {
        view_card_model_put(" | equal\n");
        return;
    }
    view_card_model_put(viva_cents > fiscal_cents ? " | Viva +" : " | receipts +");
    view_card_model_eur(viva_cents > fiscal_cents ? view_card_model_subtract(viva_cents, fiscal_cents) : view_card_model_subtract(fiscal_cents, viva_cents));
    view_card_model_put("\n");
}

static void put_night_line(const model_state *state, int32_t night, const money_bank_night *viva,
                           const money_sales_shared_night *fiscal) {
    bool final = money_bank_night_final(state->bank, night) && money_sales_shared_night_final(state->sales, night);
    int64_t viva_cents = viva != NULL ? viva->amount_cents : 0;
    int64_t fiscal_cents = fiscal != NULL ? fiscal->card_cents : 0;
    model_date(night);
    view_card_model_put(" ");
    model_weekday(night, false);
    view_card_model_put(final ? " | final | Viva " : " | not final | Viva ");
    view_card_model_eur(viva_cents);
    view_card_model_put(" (");
    model_u64(viva != NULL ? viva->sales : 0u);
    view_card_model_put(") | receipts ");
    view_card_model_eur(fiscal_cents);
    view_card_model_put(" | tips ");
    view_card_model_eur(fiscal != NULL ? fiscal->tip_cents : 0);
    put_side(viva_cents, fiscal_cents);
}

static void count_nights(const model_state *state, const bank_answered_card *answered, size_t *nights, int64_t *sums) {
    *nights = 0;
    sums[0] = 0;
    sums[1] = 0;
    for (int32_t night = answered->to_day; night >= answered->from_day; night--) {
        const money_bank_night *viva = money_bank_night_of(state->bank, night);
        const money_sales_shared_night *fiscal = money_sales_shared_night_of(state->sales, night);
        if (viva == NULL && fiscal == NULL) continue;
        (*nights)++;
        sums[0] = view_card_model_add(sums[0], viva != NULL ? viva->amount_cents : 0);
        sums[1] = view_card_model_add(sums[1], fiscal != NULL ? fiscal->card_cents : 0);
    }
}

void model_card_income(const model_state *state, const bank_answered_card *answered) {
    size_t nights;
    int64_t sums[2];
    count_nights(state, answered, &nights, sums);
    view_card_model_put(nights == 0 ? "No card income from " : "Card income ");
    model_date(answered->from_day);
    view_card_model_put(" to ");
    model_date(answered->to_day);
    if (nights == 0) {
        view_card_model_put(".\n");
    } else {
        view_card_model_put(": ");
        model_count(nights, "night with card money", "nights with card money");
        view_card_model_put(", Viva ");
        view_card_model_eur(sums[0]);
        view_card_model_put(", receipts ");
        view_card_model_eur(sums[1]);
        view_card_model_put(", ");
        model_difference(view_card_model_subtract(sums[0], sums[1]), false);
        view_card_model_put(".\n");
    }
    for (int32_t night = answered->to_day; night >= answered->from_day; night--) {
        const money_bank_night *viva = money_bank_night_of(state->bank, night);
        const money_sales_shared_night *fiscal = money_sales_shared_night_of(state->sales, night);
        if (viva != NULL || fiscal != NULL) put_night_line(state, night, viva, fiscal);
    }
}

core_str_t model_read(const model_state *state, const bank_answered_card *answered) {
    view_card_model_reset();
    if (answered->call.ticket.tool == 1) {
        model_wallet(state, answered);
    } else if (answered->night != 0) {
        model_night(state, answered->night, answered->offset);
    } else {
        model_card_income(state, answered);
    }
    return (core_str_t){view_card_model_chars(), model_length()};
}
