#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/parity/readsweep/src/readsweep_internal.h"

enum { PERSON_DAYS = 30 };

typedef struct id_call {
    readsweep_kind kind;
    const char *form;
    const char *head;
    const char *tail;
} id_call;

static const id_call id_calls[] = {
    {READSWEEP_FEEDBACK, "feedback.get", "{\"id\":\"", "\"}"},
    {READSWEEP_RESERVATIONS, "reservations.get", "{\"reservation_id\":\"", "\"}"},
    {READSWEEP_INVOICES, "invoices.get", "{\"invoice_id\":", "}"},
    {READSWEEP_REQUESTS, "bank.list_requests", "{\"request_id\":", "}"},
    {READSWEEP_PRODUCTS, "pos.check_changes", "{\"product_id\":\"", "\"}"},
    {READSWEEP_EVENTS, "money.get", "{\"event_id\":\"", "\"}"},
    {READSWEEP_EVENTS, "shifts.list_defaults", "{\"event_id\":\"", "\"}"},
    {READSWEEP_EVENTS, "reservations.list", "{\"event_id\":\"", "\",\"include_cancelled\":true}"},
};

static bool send_ids(const readsweep_list *list, const id_call *call, readsweep_sink *sink) {
    readsweep_args args;
    for (uint32_t index = 0; index < list->count; index++) {
        readsweep_args_start(&args, call->head);
        readsweep_args_text(&args, list->ids[index]);
        if (!readsweep_send(sink, call->form, &args, call->tail)) return false;
    }
    return true;
}

static bool send_people(const readsweep_list *list, readsweep_range range, readsweep_sink *sink) {
    readsweep_args args;
    int32_t until = range.first_day + PERSON_DAYS < range.last_day ? range.first_day + PERSON_DAYS : range.last_day;
    for (uint32_t index = 0; index < list->count; index++) {
        readsweep_args_start(&args, "{\"person\":");
        readsweep_args_text(&args, list->ids[index]);
        readsweep_args_text(&args, ",\"from_date\":");
        readsweep_args_day(&args, range.first_day);
        readsweep_args_text(&args, ",\"to_date\":");
        readsweep_args_day(&args, until);
        if (!readsweep_send(sink, "shifts.list", &args, "}")) return false;
    }
    return true;
}

bool readsweep_found(const readsweep_ids *ids, readsweep_range range, readsweep_sink *sink) {
    for (size_t index = 0; index < sizeof id_calls / sizeof id_calls[0]; index++) {
        if (!send_ids(&ids->lists[id_calls[index].kind], &id_calls[index], sink)) return false;
    }
    return send_people(&ids->lists[READSWEEP_PEOPLE], range, sink);
}

bool readsweep_plan(const readsweep_ids *ids, readsweep_range range, readsweep_sink *sink) {
    if (sink == NULL || sink->emit == NULL || ids == NULL || range.first_day > range.last_day) return false;
    if (!readsweep_fixed(sink)) return false;
    if (!readsweep_days(range, sink)) return false;
    return readsweep_found(ids, range, sink);
}
