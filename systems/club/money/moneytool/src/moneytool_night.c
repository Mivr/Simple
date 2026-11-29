#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/moneytool/src/moneytool_impl.h"

const moneytool_ctx_t *moneytool_bound(const void *ctx) {
    const moneytool_ctx_t *bound = ctx;
    if (bound == NULL || bound->sales == NULL || bound->forecast == NULL || bound->cal == NULL) return NULL;
    return bound->env.call == NULL ? NULL : bound;
}

bool moneytool_night_valid(int32_t night) {
    return night >= SALES_NIGHT_MIN && night <= SALES_NIGHT_MAX;
}

int64_t moneytool_now(const moneytool_ctx_t *ctx) {
    return ctx->env.call->now_utc;
}

static moneytool_state_t state_of(const moneytool_ctx_t *ctx, const moneytool_night_t *view) {
    if (view->record != NULL && view->record->source == SALES_SOURCE_TOTALS) return MONEYTOOL_STATE_IMPORTED;
    if (view->final) return view->record != NULL ? MONEYTOOL_STATE_FINAL : MONEYTOOL_STATE_FINAL_EMPTY;
    if (!view->started && view->record == NULL) return MONEYTOOL_STATE_NOT_STARTED;
    if (sales_taken_up_to(ctx->sales) == 0) return MONEYTOOL_STATE_NOTHING_TAKEN;
    return MONEYTOOL_STATE_RUNNING;
}

void moneytool_night_view(const moneytool_ctx_t *ctx, int32_t night, moneytool_night_t *view) {
    view->night = night;
    view->start_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
    view->end_utc = eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S);
    view->stored = sales_night(ctx->sales, night);
    view->record = view->stored != NULL && view->stored->source != SALES_SOURCE_NONE ? view->stored : NULL;
    view->forecast = forecast_night(ctx->forecast, night);
    view->final = sales_night_final(ctx->sales, night);
    view->started = moneytool_now(ctx) >= view->start_utc;
    view->n_events =
        cal_events_between(ctx->cal, view->start_utc, view->end_utc, view->events, MONEYTOOL_EVENTS_PER_NIGHT);
    view->state = state_of(ctx, view);
}

bool moneytool_night_listed(const moneytool_night_t *view) {
    return view->record != NULL || view->forecast != NULL || view->n_events > 0;
}

int64_t moneytool_income(const sales_night_t *record) {
    if (record == NULL) return 0;
    return record->bar_cents + record->door_cents + record->other_reg_cents;
}

static void put_part(core_buf_t *text, const char *label, int64_t cents, bool *first) {
    if (!*first) moneytool_put(text, ", ");
    *first = false;
    moneytool_put(text, label);
    moneytool_put_cents(text, cents);
}

static void put_optional_parts(core_buf_t *text, const forecast_t *forecast) {
    bool first = true;
    bool range = (forecast->has & (FORECAST_HAS_LOW | FORECAST_HAS_HIGH)) != 0;
    bool parts = (forecast->has & (FORECAST_HAS_BAR | FORECAST_HAS_DOOR)) != 0;
    if (!range && !parts) return;
    moneytool_put(text, " (");
    if ((forecast->has & FORECAST_HAS_LOW) != 0) put_part(text, "low ", forecast->low_cents, &first);
    if ((forecast->has & FORECAST_HAS_HIGH) != 0) put_part(text, "high ", forecast->high_cents, &first);
    if (range && parts) moneytool_put(text, "; ");
    first = true;
    if ((forecast->has & FORECAST_HAS_BAR) != 0) put_part(text, "bar ", forecast->bar_cents, &first);
    if ((forecast->has & FORECAST_HAS_DOOR) != 0) put_part(text, "door ", forecast->door_cents, &first);
    moneytool_put(text, ")");
}

void moneytool_put_forecast(core_buf_t *text, const forecast_t *forecast) {
    moneytool_put_cents(text, forecast->expected_cents);
    moneytool_put(text, " EUR");
    put_optional_parts(text, forecast);
    moneytool_put(text, ", made ");
    moneytool_put_local_time(text, forecast->made_utc);
    moneytool_put(text, forecast->source == FORECAST_SOURCE_HAND ? " by hand" : " by import");
}

void moneytool_put_versus(core_buf_t *text, int64_t actual, int64_t expected) {
    moneytool_put_signed_cents(text, actual - expected);
    moneytool_put(text, " (");
    moneytool_put_percent(text, actual - expected, expected);
    moneytool_put(text, ")");
}

static void put_part_versus(core_buf_t *text, const char *label, int64_t actual, int64_t expected) {
    moneytool_put(text, label);
    moneytool_put_signed_cents(text, actual - expected);
    moneytool_put(text, " EUR (");
    moneytool_put_percent(text, actual - expected, expected);
    moneytool_put(text, ")");
}

void moneytool_put_difference(core_buf_t *text, const moneytool_night_t *view) {
    const forecast_t *forecast = view->forecast;
    const sales_night_t *record = view->record;
    put_part_versus(text, "", moneytool_income(record), forecast->expected_cents);
    if ((forecast->has & FORECAST_HAS_BAR) != 0) {
        put_part_versus(text, "; bar ", record == NULL ? 0 : record->bar_cents, forecast->bar_cents);
    }
    if ((forecast->has & FORECAST_HAS_DOOR) != 0) {
        put_part_versus(text, "; door ", record == NULL ? 0 : record->door_cents, forecast->door_cents);
    }
}

void moneytool_put_table_full(core_buf_t *text) {
    moneytool_put(text, "Warning: the income table is full (");
    moneytool_put_u64(text, SALES_NIGHTS_CAP);
    moneytool_put(text, " nights); receipts for new nights are refused.\n");
}
