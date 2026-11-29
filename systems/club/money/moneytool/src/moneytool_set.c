#include <string.h>

#include "systems/club/money/moneytool/src/moneytool_impl.h"

enum { FACTS_CAP = 2 };

typedef enum {
    MONEYTOOL_SET_NEW,
    MONEYTOOL_SET_UNCHANGED,
    MONEYTOOL_SET_REFUSED,
    MONEYTOOL_SET_NOT_RECORDED
} moneytool_set_outcome_t;

static const char *const set_names[] = {"date", "expected", "low", "high", "bar", "door"};

typedef struct {
    const char *name;
    uint8_t has;
    size_t offset;
} moneytool_part_t;

static const moneytool_part_t optional_parts[] = {
    {"low", FORECAST_HAS_LOW, offsetof(forecast_t, low_cents)},
    {"high", FORECAST_HAS_HIGH, offsetof(forecast_t, high_cents)},
    {"bar", FORECAST_HAS_BAR, offsetof(forecast_t, bar_cents)},
    {"door", FORECAST_HAS_DOOR, offsetof(forecast_t, door_cents)},
};

static bool read_part(const json_value_t *args, const moneytool_part_t *part, forecast_t *put, core_buf_t *text) {
    int64_t cents = 0;
    moneytool_arg_t got = moneytool_arg_cents(args, part->name, &cents, text);
    if (got == MONEYTOOL_ARG_BAD) return false;
    if (got == MONEYTOOL_ARG_ABSENT) return true;
    put->has = (uint8_t)(put->has | part->has);
    memcpy((unsigned char *)put + part->offset, &cents, sizeof cents);
    return true;
}

static bool parts_consistent(const forecast_t *put, core_buf_t *text) {
    if ((put->has & FORECAST_HAS_LOW) != 0 && put->low_cents > put->expected_cents) {
        return moneytool_fail(text, "low: must not be above expected.");
    }
    if ((put->has & FORECAST_HAS_HIGH) != 0 && put->high_cents < put->expected_cents) {
        return moneytool_fail(text, "high: must not be below expected.");
    }
    if (put->bar_cents + put->door_cents > put->expected_cents) {
        return moneytool_fail(text, "bar, door: together must not be above expected.");
    }
    return true;
}

static bool forecast_from_args(const json_value_t *args, forecast_t *put, core_buf_t *text) {
    size_t at;
    if (!moneytool_args_object(args, text)) return false;
    if (!moneytool_args_known(args, set_names, sizeof set_names / sizeof set_names[0], text)) return false;
    if (!moneytool_required(moneytool_arg_night(args, "date", &put->night, text), "date", text)) return false;
    if (!moneytool_required(moneytool_arg_cents(args, "expected", &put->expected_cents, text), "expected", text)) {
        return false;
    }
    for (at = 0; at < sizeof optional_parts / sizeof optional_parts[0]; at++) {
        if (!read_part(args, &optional_parts[at], put, text)) return false;
    }
    return parts_consistent(put, text);
}

static const ev_type_t *forecast_row(uint16_t type) {
    size_t at;
    for (at = 0; at < forecast_n_types; at++) {
        if (forecast_types[at].id == type) return &forecast_types[at];
    }
    return NULL;
}

static moneytool_set_outcome_t outcome_of(const ev_t *facts, size_t n_facts, uint8_t *reason) {
    forecast_rejected_t rejected;
    size_t at;
    for (at = 0; at < n_facts; at++) {
        if (facts[at].h.type == FORECAST_SET) return MONEYTOOL_SET_NEW;
        if (ev_get(&facts[at], forecast_row(FORECAST_REJECTED), &rejected, sizeof rejected)) {
            *reason = rejected.reason;
            return MONEYTOOL_SET_REFUSED;
        }
    }
    return MONEYTOOL_SET_UNCHANGED;
}

static moneytool_set_outcome_t submit(const moneytool_ctx_t *ctx, const forecast_t *put, uint8_t *reason) {
    ev_t command;
    ev_t facts[FACTS_CAP];
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, forecast_row(FORECAST_PUT), put, sizeof *put)) return MONEYTOOL_SET_NOT_RECORDED;
    if (club_submit(&ctx->env, &command, facts, FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) {
        return MONEYTOOL_SET_NOT_RECORDED;
    }
    return outcome_of(facts, n_facts, reason);
}

static void put_made(core_buf_t *text, const forecast_t *forecast) {
    moneytool_put(text, "made ");
    moneytool_put_local_time(text, forecast->made_utc);
    moneytool_put(text, forecast->source == FORECAST_SOURCE_HAND ? " by hand" : " by import");
}

static void put_set(core_buf_t *text, const forecast_t *before, bool had_before) {
    if (!had_before) {
        moneytool_put_line(text, "Set.");
        return;
    }
    moneytool_put(text, "Set; it replaces the forecast ");
    put_made(text, before);
    moneytool_put(text, " (expected ");
    moneytool_put_cents(text, before->expected_cents);
    moneytool_put_line(text, " EUR).");
}

static void put_refused(core_buf_t *text, int32_t night, const forecast_t *before, uint8_t reason) {
    if (reason == FORECAST_REJECT_OLDER) {
        moneytool_put(text, "Refused: the stored forecast of ");
        moneytool_put_date(text, night);
        moneytool_put(text, " was made later (");
        moneytool_put_local_time(text, before->made_utc);
        moneytool_put_line(text, ") than this call; nothing changed.");
    } else if (reason == FORECAST_REJECT_FULL) {
        moneytool_put(text, "Refused: the forecast table is full (");
        moneytool_put_u64(text, FORECAST_NIGHTS_CAP);
        moneytool_put_line(text, " nights); nothing changed.");
    } else {
        moneytool_put(text, "Refused: the forecast is not valid (reason ");
        moneytool_put_u64(text, reason);
        moneytool_put_line(text, "); nothing changed.");
    }
}

static void put_stored(core_buf_t *text, const moneytool_ctx_t *ctx, int32_t night) {
    const forecast_t *now = forecast_night(ctx->forecast, night);
    moneytool_put(text, "Forecast for night ");
    moneytool_put_date(text, night);
    moneytool_put(text, " (");
    moneytool_put_weekday(text, night, true);
    if (now == NULL) {
        moneytool_put_line(text, "): none.");
        return;
    }
    moneytool_put(text, "): ");
    moneytool_put_forecast(text, now);
    moneytool_put_line(text, ", gross (VAT included).");
}

static bool answer(core_buf_t *text, const moneytool_ctx_t *ctx, const forecast_t *put) {
    const forecast_t *stored = forecast_night(ctx->forecast, put->night);
    forecast_t before;
    bool had_before = stored != NULL;
    uint8_t reason = 0;
    moneytool_set_outcome_t outcome;
    memset(&before, 0, sizeof before);
    if (had_before) before = *stored;
    outcome = submit(ctx, put, &reason);
    if (outcome == MONEYTOOL_SET_NOT_RECORDED) {
        moneytool_put_line(text, "Not set: the change could not be recorded.");
        return true;
    }
    if (outcome == MONEYTOOL_SET_NEW) put_set(text, &before, had_before);
    if (outcome == MONEYTOOL_SET_UNCHANGED) moneytool_put_line(text, "Unchanged.");
    if (outcome == MONEYTOOL_SET_REFUSED) put_refused(text, put->night, &before, reason);
    put_stored(text, ctx, put->night);
    return outcome == MONEYTOOL_SET_REFUSED;
}

bool moneytool_set_night_forecast(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const moneytool_ctx_t *bound = moneytool_bound(ctx);
    forecast_t put;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    memset(&put, 0, sizeof put);
    if (bound == NULL) {
        moneytool_put_line(text, "the money data is not available.");
    } else if (forecast_from_args(args, &put, text)) {
        put.source = FORECAST_SOURCE_HAND;
        put.made_utc = moneytool_now(bound);
        *is_error = answer(text, bound, &put);
    }
    return !core_buf_overflow(text);
}
