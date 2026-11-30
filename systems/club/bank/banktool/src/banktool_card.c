#include "systems/club/bank/banktool/src/banktool_internal.h"

enum { DEFAULT_SPAN = BANKTOOL_DEFAULT_NIGHTS - 1 };

typedef struct {
    int32_t from_night;
    int32_t to_night;
    int32_t night;
    uint32_t offset;
    bool one_night;
} card_query_t;

typedef struct {
    const cardpay_night_t *viva;
    const sales_night_t *fiscal;
    int64_t viva_cents;
    int64_t fiscal_cents;
} night_pair_t;

typedef struct {
    size_t n_viva;
    size_t n_fiscal;
    size_t viva_at;
    size_t fiscal_at;
} night_walk_t;

static const char *const card_names[] = {"date", "from_date", "to_date", "offset"};
static const banktool_noun_t nights_noun = {"night with card money", "nights with card money"};

static void default_range(const banktool_run_t *run, card_query_t *query, bool from_given, bool to_given) {
    if (from_given && !to_given) {
        query->to_night = query->from_night + DEFAULT_SPAN;
        if (query->from_night <= run->tonight && query->to_night > run->tonight) query->to_night = run->tonight;
    } else if (!from_given && to_given) {
        query->from_night = query->to_night - DEFAULT_SPAN;
    } else if (!from_given) {
        query->to_night = run->tonight;
        query->from_night = run->tonight - DEFAULT_SPAN;
    }
    if (query->from_night < BANKTOOL_FIRST_DAY) query->from_night = BANKTOOL_FIRST_DAY;
}

static bool range_args(const banktool_run_t *run, const json_value_t *args, card_query_t *query, core_buf_t *text) {
    banktool_arg_t date = banktool_arg_date(args, "date", &query->night, text), from_arg, to_arg;
    if (date == BANKTOOL_ARG_BAD) return false;
    from_arg = banktool_arg_date(args, "from_date", &query->from_night, text);
    if (from_arg == BANKTOOL_ARG_BAD) return false;
    to_arg = banktool_arg_date(args, "to_date", &query->to_night, text);
    if (to_arg == BANKTOOL_ARG_BAD) return false;
    query->one_night = date == BANKTOOL_ARG_GIVEN;
    if (query->one_night && (from_arg == BANKTOOL_ARG_GIVEN || to_arg == BANKTOOL_ARG_GIVEN)) {
        return banktool_fail(text, "date: give either date or from_date and to_date.");
    }
    if (query->one_night) return true;
    default_range(run, query, from_arg == BANKTOOL_ARG_GIVEN, to_arg == BANKTOOL_ARG_GIVEN);
    if (query->to_night < query->from_night) return banktool_fail(text, "to_date: must not be before from_date.");
    if (query->to_night - query->from_night >= BANKTOOL_RANGE_MAX_NIGHTS) {
        return banktool_fail(text, "to_date: give at most 62 nights from from_date.");
    }
    return true;
}

static bool card_args(const banktool_run_t *run, const json_value_t *args, card_query_t *query, core_buf_t *text) {
    query->from_night = 0;
    query->to_night = 0;
    query->night = 0;
    query->offset = 0;
    query->one_night = false;
    if (!banktool_args_object(args, text)) return false;
    if (!banktool_args_known(args, card_names, sizeof card_names / sizeof card_names[0], text)) return false;
    if (!range_args(run, args, query, text)) return false;
    return banktool_arg_offset(args, BANKTOOL_PAYMENTS_OFFSET_MAX, &query->offset, text);
}

static night_pair_t pair_at(const banktool_run_t *run, night_walk_t *walk, int32_t night) {
    const banktool_ctx_t *ctx = run->ctx;
    night_pair_t pair = {NULL, NULL, 0, 0};
    while (walk->viva_at > 0 && ctx->viva_nights[walk->viva_at - 1u]->night > night) walk->viva_at--;
    while (walk->fiscal_at > 0 && ctx->fiscal_nights[walk->fiscal_at - 1u]->night > night) walk->fiscal_at--;
    if (walk->viva_at > 0 && ctx->viva_nights[walk->viva_at - 1u]->night == night) {
        pair.viva = ctx->viva_nights[walk->viva_at - 1u];
        pair.viva_cents = pair.viva->amount_cents;
    }
    if (walk->fiscal_at > 0 && ctx->fiscal_nights[walk->fiscal_at - 1u]->night == night) {
        pair.fiscal = ctx->fiscal_nights[walk->fiscal_at - 1u];
        pair.fiscal_cents = pair.fiscal->card_cents;
    }
    return pair;
}

static night_walk_t start_walk(banktool_run_t *run, const card_query_t *query) {
    night_walk_t walk;
    walk.n_viva = cardpay_nights_between(run->cardpay, query->from_night, query->to_night, run->ctx->viva_nights,
                                         BANKTOOL_RANGE_MAX_NIGHTS);
    walk.n_fiscal = sales_nights_between(run->sales, query->from_night, query->to_night, run->ctx->fiscal_nights,
                                         BANKTOOL_RANGE_MAX_NIGHTS);
    walk.viva_at = walk.n_viva;
    walk.fiscal_at = walk.n_fiscal;
    return walk;
}

static void put_side(core_buf_t *text, int64_t viva_cents, int64_t fiscal_cents) {
    if (viva_cents == fiscal_cents) {
        banktool_put_line(text, " | equal");
        return;
    }
    banktool_put(text, viva_cents > fiscal_cents ? " | Viva +" : " | receipts +");
    banktool_put_cents(text, viva_cents > fiscal_cents ? viva_cents - fiscal_cents : fiscal_cents - viva_cents);
    core_buf_put_char(text, '\n');
}

static void put_night_line(core_buf_t *text, const banktool_run_t *run, int32_t night, const night_pair_t *pair) {
    bool final = cardpay_night_final(run->cardpay, night) && sales_night_final(run->sales, night);
    banktool_put_date(text, night);
    core_buf_put_char(text, ' ');
    banktool_put_weekday(text, night, false);
    banktool_put(text, final ? " | final | Viva " : " | not final | Viva ");
    banktool_put_cents(text, pair->viva_cents);
    banktool_put(text, " (");
    banktool_put_u64(text, pair->viva != NULL ? pair->viva->sales : 0u);
    banktool_put(text, ") | receipts ");
    banktool_put_cents(text, pair->fiscal_cents);
    banktool_put(text, " | tips ");
    banktool_put_cents(text, pair->fiscal != NULL ? pair->fiscal->tip_cents : 0);
    put_side(text, pair->viva_cents, pair->fiscal_cents);
}

static void put_list_header(core_buf_t *text, const card_query_t *query, size_t nights, int64_t viva_cents,
                            int64_t fiscal_cents) {
    banktool_put(text, nights == 0 ? "No card income from " : "Card income ");
    banktool_put_date(text, query->from_night);
    banktool_put(text, " to ");
    banktool_put_date(text, query->to_night);
    if (nights == 0) {
        banktool_put_line(text, ".");
        return;
    }
    banktool_put(text, ": ");
    banktool_put_count(text, nights, nights_noun);
    banktool_put(text, ", Viva ");
    banktool_put_cents(text, viva_cents);
    banktool_put(text, ", receipts ");
    banktool_put_cents(text, fiscal_cents);
    banktool_put(text, ", ");
    banktool_put_difference(text, viva_cents - fiscal_cents, false);
    banktool_put_line(text, ".");
}

static void write_list(banktool_run_t *run, const card_query_t *query, core_buf_t *text) {
    night_walk_t walk = start_walk(run, query);
    size_t nights = 0;
    int64_t viva_cents = 0, fiscal_cents = 0;
    int32_t night;
    for (night = query->to_night; night >= query->from_night; night--) {
        night_pair_t pair = pair_at(run, &walk, night);
        if (pair.viva == NULL && pair.fiscal == NULL) continue;
        nights++;
        viva_cents += pair.viva_cents;
        fiscal_cents += pair.fiscal_cents;
    }
    put_list_header(text, query, nights, viva_cents, fiscal_cents);
    walk = start_walk(run, query);
    for (night = query->to_night; night >= query->from_night; night--) {
        night_pair_t pair = pair_at(run, &walk, night);
        if (pair.viva != NULL || pair.fiscal != NULL) put_night_line(text, run, night, &pair);
    }
}

bool banktool_card_income(banktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    card_query_t query;
    if (!card_args(run, args, &query, text)) return false;
    if (query.one_night) {
        banktool_write_night(run, query.night, query.offset, text);
    } else {
        write_list(run, &query, text);
    }
    return true;
}
