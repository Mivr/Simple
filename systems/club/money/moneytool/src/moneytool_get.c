#include "systems/club/money/moneytool/src/moneytool_impl.h"

static const char *const get_names[] = {"date", "event_id"};

static void put_state(core_buf_t *text, const moneytool_ctx_t *ctx, const moneytool_night_t *view) {
    if (view->state == MONEYTOOL_STATE_IMPORTED) {
        moneytool_put(text, "final, from imported night totals (bar and door only, no tips)");
    } else if (view->state == MONEYTOOL_STATE_FINAL) {
        moneytool_put(text, "final");
    } else if (view->state == MONEYTOOL_STATE_FINAL_EMPTY) {
        moneytool_put(text, "final, no receipts");
    } else if (view->state == MONEYTOOL_STATE_NOT_STARTED) {
        moneytool_put(text, "not started; it starts ");
        moneytool_put_local_time(text, view->start_utc);
        return;
    } else if (view->state == MONEYTOOL_STATE_NOTHING_TAKEN) {
        moneytool_put(text, view->record != NULL ? "not final, the receipts are still being taken in"
                                                 : "not final, no receipts taken in yet");
    } else {
        moneytool_put(text, "not final, receipts taken in up to ");
        moneytool_put_local_time(text, sales_taken_up_to(ctx->sales));
    }
    if (view->final) return;
    moneytool_put(text, moneytool_now(ctx) >= view->end_utc ? "; the night ended " : "; the night ends ");
    moneytool_put_local_time(text, view->end_utc);
}

static void put_state_line(core_buf_t *text, const moneytool_ctx_t *ctx, const moneytool_night_t *view) {
    moneytool_put(text, "Night ");
    moneytool_put_date(text, view->night);
    moneytool_put(text, " (");
    moneytool_put_weekday(text, view->night, true);
    moneytool_put(text, "): ");
    put_state(text, ctx, view);
    moneytool_put(text, ".\n");
}

static void put_events_line(core_buf_t *text, const moneytool_night_t *view) {
    size_t at;
    if (view->n_events == 0) {
        moneytool_put(text, "Events: none in the calendar.\n");
        return;
    }
    moneytool_put(text, "Events: ");
    for (at = 0; at < view->n_events; at++) {
        const cal_entry_t *event = view->events[at];
        if (at > 0) moneytool_put(text, ", ");
        moneytool_put_event_name(text, event);
        moneytool_put(text, " (event ");
        moneytool_put_uuid(text, event->core.id);
        if (event->core.status == MONEYTOOL_EVENT_CANCELLED) moneytool_put(text, ", cancelled");
        moneytool_put(text, ")");
    }
    moneytool_put(text, ".\n");
}

static void put_receipts_income(core_buf_t *text, const moneytool_night_t *view) {
    const sales_night_t *record = view->record;
    moneytool_put(text, view->final ? "Income " : "Income so far ");
    moneytool_put_cents(text, moneytool_income(record));
    moneytool_put(text, " EUR (gross, VAT included; tips not included): bar ");
    moneytool_put_cents(text, record->bar_cents);
    moneytool_put(text, ", door ");
    moneytool_put_cents(text, record->door_cents);
    moneytool_put(text, ", other ");
    moneytool_put_cents(text, record->other_reg_cents);
    moneytool_put(text, ".\n");
}

static void put_payments(core_buf_t *text, const sales_night_t *record) {
    moneytool_put(text, "Paid ");
    moneytool_put_cents(text, record->cash_cents + record->card_cents + record->other_pay_cents);
    moneytool_put(text, " EUR: cash ");
    moneytool_put_cents(text, record->cash_cents);
    moneytool_put(text, ", card ");
    moneytool_put_cents(text, record->card_cents);
    moneytool_put(text, ", other ");
    moneytool_put_cents(text, record->other_pay_cents);
    moneytool_put(text, "; this includes tips ");
    moneytool_put_cents(text, record->tip_cents);
    moneytool_put(text, ".\nTips ");
    moneytool_put_cents(text, record->tip_cents);
    moneytool_put(text, " EUR: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                        "included.\nReceipts ");
    moneytool_put_u64(text, record->receipts);
    moneytool_put(text, ", refunds ");
    moneytool_put_u64(text, record->refunds);
    moneytool_put(text, ", voided ");
    moneytool_put_u64(text, record->voided);
    moneytool_put(text, ".\n");
}

static void put_imported_income(core_buf_t *text, const sales_night_t *record) {
    moneytool_put(text, "Income ");
    moneytool_put_cents(text, moneytool_income(record));
    moneytool_put(text, " EUR (gross, VAT included): bar ");
    moneytool_put_cents(text, record->bar_cents);
    moneytool_put(text, ", door ");
    moneytool_put_cents(text, record->door_cents);
    moneytool_put(text, ".\n");
}

static void put_income(core_buf_t *text, const moneytool_night_t *view) {
    if (view->record == NULL) {
        moneytool_put(text, "No income recorded.\n");
    } else if (view->record->source == SALES_SOURCE_TOTALS) {
        put_imported_income(text, view->record);
    } else {
        put_receipts_income(text, view);
        put_payments(text, view->record);
    }
}

static void put_notes(core_buf_t *text, const sales_night_t *stored) {
    if (stored == NULL) return;
    if (stored->open > 0) {
        moneytool_put(text, "Open receipts, not counted until completed: ");
        moneytool_put_u64(text, stored->open);
        moneytool_put(text, ", paid ");
        moneytool_put_cents(text, stored->open_cents);
        moneytool_put(text, " EUR.\n");
    }
    if (stored->refused > 0) {
        moneytool_put(text, "Refused corrections: ");
        moneytool_put_u64(text, stored->refused);
        moneytool_put(text, " deliveries for receipts older than the kept window; the totals above may be off by "
                            "them.\n");
    }
    if (stored->totals_dropped != 0) {
        moneytool_put(text, "Imported night totals for this night were replaced by POS receipts.\n");
    }
}

static void put_forecast_lines(core_buf_t *text, const moneytool_night_t *view) {
    if (view->forecast == NULL) {
        moneytool_put(text, "Forecast: none.\n");
        return;
    }
    moneytool_put(text, "Forecast ");
    moneytool_put_forecast(text, view->forecast);
    moneytool_put(text, ".\n");
    if (!view->started) return;
    moneytool_put(text, view->final ? "Difference to expected: " : "Difference to expected so far: ");
    moneytool_put_difference(text, view);
    moneytool_put(text, ".\n");
}

void moneytool_write_night(const moneytool_ctx_t *ctx, int32_t night, core_buf_t *text) {
    moneytool_night_t view;
    moneytool_night_view(ctx, night, &view);
    put_state_line(text, ctx, &view);
    put_events_line(text, &view);
    put_income(text, &view);
    put_notes(text, view.stored);
    put_forecast_lines(text, &view);
    if (sales_nights_full(ctx->sales)) moneytool_put_table_full(text);
}

static bool event_night(const moneytool_ctx_t *ctx, const json_value_t *value, int32_t *night, core_buf_t *text) {
    core_str_t uuid;
    uint8_t id[CLUB_ID_BYTES];
    const cal_entry_t *event;
    if (!json_get_str(value, &uuid) || !club_id_from_uuid_text(id, uuid.ptr, uuid.len)) {
        return moneytool_fail(text, "event_id: not a UUID.");
    }
    event = cal_event(ctx->cal, id);
    if (event == NULL || event->core.brand == 0) {
        return moneytool_fail(text, "event_id: no event with this id in the calendar.");
    }
    *night = cal_event_night(event);
    if (moneytool_night_valid(*night)) return true;
    moneytool_put(text, "event_id: the event's night is not between ");
    moneytool_put_date(text, SALES_NIGHT_MIN);
    moneytool_put(text, " and ");
    moneytool_put_date(text, SALES_NIGHT_MAX);
    return moneytool_fail(text, ".");
}

static bool night_from_args(const moneytool_ctx_t *ctx, const json_value_t *args, int32_t *night, core_buf_t *text) {
    const json_value_t *date = moneytool_arg(args, "date");
    const json_value_t *event = moneytool_arg(args, "event_id");
    if (!moneytool_args_object(args, text)) return false;
    if (!moneytool_args_known(args, get_names, sizeof get_names / sizeof get_names[0], text)) return false;
    if ((date == NULL) == (event == NULL)) return moneytool_fail(text, "give either date or event_id.");
    if (event != NULL) return event_night(ctx, event, night, text);
    return moneytool_arg_night(args, "date", night, text) == MONEYTOOL_ARG_GIVEN;
}

bool moneytool_get_night_income(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const moneytool_ctx_t *bound = moneytool_bound(ctx);
    int32_t night = 0;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (bound == NULL) {
        moneytool_put_line(text, "the money data is not available.");
    } else if (night_from_args(bound, args, &night, text)) {
        *is_error = false;
        moneytool_write_night(bound, night, text);
    }
    return !core_buf_overflow(text);
}
