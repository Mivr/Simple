#include <string.h>

#include "systems/money/books/view_devices/tests/view_devices_model.h"

static void put_first_words(const books_answered *answered, bool device) {
    uint8_t reason = answered->reason;
    if (reason == 1u) model_put(device ? "the device is not valid (a field outside its limits)" : "the report is not valid (a field outside its limits)");
    if (reason == 2u) model_put("the days, the month or the Z numbers are not valid");
    if (reason == 3u) model_put("a figure is above 100000000 in size");
    if (reason == 4u) {
        model_put("device ");
        model_u64(answered->device);
        model_put(" is not known");
    }
}

static bool put_words(const model_state *state, const books_answered *answered, bool device) {
    uint8_t reason = answered->reason;
    put_first_words(answered, device);
    if (reason == 5u) {
        model_device_label(state, answered->device);
        model_put(" was not in use in ");
        model_month(answered->month_day);
    }
    if (reason == 6u) {
        model_month(answered->month_day);
        model_put(" is closed; reopen it first");
    }
    if (reason == 7u) model_put("serial, fiscal memory, vendor, mirror and register cannot change; add the device again from the first of a month");
    if (reason == 9u) model_put(device ? "the list of fiscal devices is full (8)" : "the list of fiscal reports is full (1024)");
    return reason >= 1u && reason <= 9u && reason != 8u;
}

static void put_decided(const model_state *state, const books_answered *answered, bool device) {
    model_put("a person already checked the ");
    model_put(model_kind(device ? 0 : answered->report));
    model_put(" report (");
    model_put(model_source(device ? 0 : answered->report_source));
    model_put(") of ");
    model_device_label(state, answered->device);
    model_put(" for ");
    model_month(answered->month_day);
    model_put("; give checked true to replace it");
}

static void refuse(const model_state *state, const books_answered *answered, bool device) {
    size_t start;
    model_put("Refused: ");
    start = model_length();
    if (answered->reason == 8u) {
        put_decided(state, answered, device);
    } else if (!put_words(state, answered, device)) {
        model_put("the change is not valid (reason ");
        model_u64(answered->reason);
        model_put(")");
    }
    model_put(memchr(model_chars() + start, ';', model_length() - start) != NULL ? ". Nothing changed.\n" : "; nothing changed.\n");
}

static void taken(const books_answered *answered, const model_call *call) {
    model_put("Refused: ");
    if (answered->refusal == 1u) {
        model_put_bytes(call->tail, call->tail_bytes);
        model_put(" is already used by device ");
        model_u64(answered->subject);
        model_put("; nothing changed.\n");
        return;
    }
    model_put("serial ");
    model_put_bytes(call->tail, call->tail_bytes);
    model_put(" is device ");
    model_u64(answered->subject);
    model_put(" on those days; set to_date on device ");
    model_u64(answered->subject);
    model_put(" first. Nothing changed.\n");
}

static void set_refused(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    if (answered->refusal != 0u) {
        taken(answered, call);
        return;
    }
    if (answered->reason == 2u) {
        model_put("Refused: to_date is before from_date; nothing changed.\n");
        return;
    }
    refuse(state, answered, true);
}

void model_set(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    bool adding = answered->added != 0u;
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        set_refused(state, call);
        return;
    }
    if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        model_put("Unchanged.\n");
    } else {
        model_put(adding ? "Added device " : "Changed device ");
        model_u64(answered->device);
        if (adding) model_put(" ");
        if (adding) model_device_label(state, answered->device);
        model_put(".\n");
    }
    model_device_line(state, answered->device);
    model_put("\n");
}

static void put_named(const model_state *state, const books_answered *answered) {
    model_put("the ");
    model_put(model_kind(answered->report));
    model_put(" report (");
    model_put(model_source(answered->report_source));
    model_put(") of ");
    model_device_label(state, answered->device);
    model_put(" for ");
    model_month(answered->month_day);
}

void model_report(const model_state *state, const books_answered *answered) {
    const books_fiscal_device_set *record = fiscal_device(state->fiscal, answered->device);
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && answered->refusal == 3u) {
        model_put("Refused: ");
        model_device_label(state, answered->device);
        model_put(" is mirrored through the POS; its reports are printed, not summed. Nothing changed.\n");
        return;
    }
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        refuse(state, answered, false);
        return;
    }
    model_put(answered->outcome == BOOKS_OUTCOME_UNCHANGED ? "Unchanged: " : "Recorded ");
    put_named(state, answered);
    model_put(answered->outcome == BOOKS_OUTCOME_UNCHANGED ? " is already recorded.\n" : ".\n");
    if (record != NULL) model_register_block(state, record->register_kind, answered->month_day);
}
