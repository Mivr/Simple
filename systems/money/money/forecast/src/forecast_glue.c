#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/forecast/src/forecast_glue.h"

static void forecast_thunk_put(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_forecast_put event;
    memcpy(&event, payload, sizeof event);
    forecast_on_put(view, head, &event, out);
}

static void forecast_nights_thunk_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_forecast_set event;
    memcpy(&event, payload, sizeof event);
    forecast_nights_on_set(state, head, &event);
}

static void forecast_nights_thunk_cleared(void *state, const ev_head *head, const unsigned char *payload) {
    money_forecast_cleared event;
    memcpy(&event, payload, sizeof event);
    forecast_nights_on_cleared(state, head, &event);
}

static void forecast_nights_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    money_forecast_rejected event;
    memcpy(&event, payload, sizeof event);
    forecast_nights_on_rejected(state, head, &event);
}

static const ev_emit forecast_put_emits[] = {
    {.kind = MONEY_FORECAST_SET, .most = 1, .entry = &money_forecast_set_entry},
    {.kind = MONEY_FORECAST_REJECTED, .most = 1, .entry = &money_forecast_rejected_entry},
    {.kind = MONEY_ANSWERED_MONEY, .most = 1, .entry = &money_answered_money_entry},
};

static const ev_handler forecast_handlers[] = {
    {.kind = MONEY_FORECAST_PUT, .least = sizeof(money_forecast_put), .entry = &money_forecast_put_entry,
     .handle = forecast_thunk_put, .emits = forecast_put_emits,
     .emit_count = sizeof forecast_put_emits / sizeof forecast_put_emits[0]},
};

static const ev_fold forecast_nights_folds[] = {
    {.kind = MONEY_FORECAST_SET, .least = sizeof(money_forecast_set), .entry = &money_forecast_set_entry,
     .fold = forecast_nights_thunk_set},
    {.kind = MONEY_FORECAST_CLEARED, .least = sizeof(money_forecast_cleared), .entry = &money_forecast_cleared_entry,
     .fold = forecast_nights_thunk_cleared},
    {.kind = MONEY_FORECAST_REJECTED, .least = sizeof(money_forecast_rejected), .entry = &money_forecast_rejected_entry,
     .fold = forecast_nights_thunk_rejected},
};

static const ev_selector forecast_selectors[] = {
    {.name = "money.forecast", .offset = offsetof(forecast_state, nights), .bytes = sizeof(forecast_nights),
     .folds = forecast_nights_folds, .fold_count = sizeof forecast_nights_folds / sizeof forecast_nights_folds[0]},
};

static const ev_read forecast_reads[] = {
    {.selector = "money.forecast", .bytes = sizeof(forecast_nights)},
};

const ev_module forecast_module = {
    .name = "money.forecast",
    .handlers = forecast_handlers,
    .handler_count = sizeof forecast_handlers / sizeof forecast_handlers[0],
    .reads = forecast_reads,
    .read_count = sizeof forecast_reads / sizeof forecast_reads[0],
    .selectors = forecast_selectors,
    .selector_count = sizeof forecast_selectors / sizeof forecast_selectors[0],
    .state_bytes = sizeof(forecast_state),
};

const forecast_nights *forecast_read_nights(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(forecast_nights));
}

bool forecast_emit_money_forecast_set(ev_out *out, const money_forecast_set *event) {
    unsigned char *payload = ev_reserve(out, MONEY_FORECAST_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool forecast_emit_money_forecast_rejected(ev_out *out, const money_forecast_rejected *event) {
    unsigned char *payload = ev_reserve(out, MONEY_FORECAST_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool forecast_emit_money_answered_money(ev_out *out, const money_answered_money *event) {
    unsigned char *payload = ev_reserve(out, MONEY_ANSWERED_MONEY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
