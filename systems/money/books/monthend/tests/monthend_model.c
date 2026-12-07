#include <string.h>

#include "systems/money/books/monthend/tests/monthend_model.h"

enum {
    NOT_CLOSED_YET = 5, CLOSED_ALREADY = 4, ALREADY = 6, TOO_EARLY = 7, NOT_MARKED = 8, FULL = 9, BAD_FIELD = 1,
    STATE_CLOSED = 2, ACTION_WITHDRAW = 3, PACKAGE_SENT = 9, DONE = 2, UNCHANGED = 3, REFUSED = 4
};

typedef struct model_asked {
    uint16_t request;
    uint16_t kind;
    int32_t month_day;
    uint8_t item;
    const char *text;
    uint32_t text_bytes;
    const call_request *call;
} model_asked;

static const monthend_mark_row *model_stored_mark(const monthend_months *state, const books_monthend_marked *key) {
    uint32_t index = model_mark_index(state, key);
    return index < model_marks_used(state) ? &state->marks[index] : NULL;
}

static bool model_live(const monthend_mark_row *row) {
    return row != NULL && row->action != ACTION_WITHDRAW;
}

static uint8_t model_month_state(const monthend_months *state, const books_monthend_marked *mark) {
    bool closed = model_closed(state, mark->month_day);
    if (mark->item == PACKAGE_SENT) return closed ? MODEL_VALID : NOT_CLOSED_YET;
    return closed ? CLOSED_ALREADY : MODEL_VALID;
}

uint8_t model_mark_decision(const monthend_months *state, const books_monthend_marked *mark, int64_t seconds) {
    const monthend_mark_row *row = model_stored_mark(state, mark);
    uint8_t rules = model_mark_rules(mark, seconds);
    if (rules == MODEL_VALID) rules = model_month_state(state, mark);
    if (rules != MODEL_VALID) return rules;
    if (mark->action == ACTION_WITHDRAW && !model_live(row)) return NOT_MARKED;
    if (row == NULL && model_marks_used(state) == MONTHEND_MARKS_CAP) return FULL;
    if (model_live(row) && row->action == mark->action && memcmp(row->note, mark->note, sizeof row->note) == 0) {
        return MODEL_SAME;
    }
    return MODEL_VALID;
}

uint8_t model_close_decision(const monthend_months *state, const books_monthend_closed *closing, int64_t seconds) {
    uint32_t index = model_month_index(state, closing->month_day);
    bool known = index < model_months_used(state) && state->months[index].month_day == closing->month_day;
    uint8_t rules = model_close_rules(closing, seconds);
    if (rules != MODEL_VALID) return rules;
    if (known && state->months[index].state == STATE_CLOSED) return ALREADY;
    if (!model_in_time(closing->month_day, seconds)) return TOO_EARLY;
    return !known && model_months_used(state) == MONTHEND_MONTHS_CAP ? FULL : MODEL_VALID;
}

uint8_t model_reopen_decision(const monthend_months *state, const books_monthend_reopened *reopen, int64_t seconds) {
    uint8_t rules = model_reopen_rules(reopen, seconds);
    if (rules != MODEL_VALID) return rules;
    return model_closed(state, reopen->month_day) ? MODEL_VALID : NOT_CLOSED_YET;
}

uint8_t model_class_decision(const monthend_months *state, const books_monthend_class_set *entry) {
    uint32_t index = model_class_index(state, entry->eik);
    bool known = index < model_classes_used(state) && memcmp(state->classes[index].eik, entry->eik, sizeof entry->eik) == 0;
    uint8_t held = known ? state->classes[index].supplier_class : 0u;
    if (!model_class_rules(entry)) return BAD_FIELD;
    if (held == entry->supplier_class) return MODEL_SAME;
    return !known && model_classes_used(state) == MONTHEND_CLASSES_CAP ? FULL : MODEL_VALID;
}

static void model_add(model_output *output, uint16_t kind, const void *bytes, uint32_t length) {
    model_record *record = &output->record[output->count++];
    record->kind = kind;
    record->length = length;
    memset(record->bytes, 0, sizeof record->bytes);
    memcpy(record->bytes, bytes, length);
}

static void model_answer(model_output *output, const model_asked *asked, books_answered *answered) {
    static unsigned char bytes[SINK_RECORD_BYTES];
    answered->call = *asked->call;
    answered->month_day = asked->month_day >= 0 && asked->month_day <= 47481 ? asked->month_day : 0;
    answered->text_bytes = (uint16_t)asked->text_bytes;
    memset(bytes, 0, sizeof bytes);
    memcpy(bytes, answered, sizeof *answered);
    memcpy(bytes + sizeof *answered, asked->text, asked->text_bytes);
    model_add(output, asked->kind, bytes, (uint32_t)sizeof *answered + asked->text_bytes);
}

static void model_finish(model_output *output, const model_asked *asked, books_answered *answered,
                         uint8_t decision) {
    books_monthend_rejected rejected;
    if (decision == MODEL_SAME) answered->outcome = UNCHANGED;
    if (decision == MODEL_VALID) answered->outcome = DONE;
    if (decision != MODEL_SAME && decision != MODEL_VALID) {
        memset(&rejected, 0, sizeof rejected);
        rejected.month_day = asked->month_day;
        rejected.request = asked->request;
        rejected.reason = decision;
        rejected.item = asked->item;
        model_add(output, BOOKS_MONTHEND_REJECTED, &rejected, sizeof rejected);
        answered->outcome = REFUSED;
        answered->reason = decision;
        answered->what = 0;
    }
    model_answer(output, asked, answered);
}

static uint8_t model_capped(uint8_t value, uint8_t most) {
    return value > most ? 0u : value;
}

static uint32_t model_shown(uint32_t length, uint32_t capacity) {
    return length > capacity ? capacity : length;
}

static books_monthend_marked model_mark_of(const books_monthend_confirm *event) {
    books_monthend_marked mark;
    memset(&mark, 0, sizeof mark);
    mark.month_day = event->month_day;
    mark.item = event->item;
    mark.action = event->action;
    mark.subject = event->subject;
    mark.report = event->report;
    mark.person = event->call.ticket.person;
    memcpy(mark.note, event->note, sizeof mark.note);
    return mark;
}

static void model_confirm(const monthend_months *state, const books_monthend_confirm *event, int64_t seconds,
                          model_output *output) {
    books_monthend_marked mark = model_mark_of(event);
    const monthend_mark_row *row = model_stored_mark(state, &mark);
    model_asked asked = {BOOKS_REQUEST_MONTHEND_CONFIRM, BOOKS_ANSWERED_STATUS, event->month_day, event->item,
                         event->note, model_shown(event->note_len, sizeof event->note), &event->call};
    books_answered answered;
    uint8_t decision = BAD_FIELD;
    bool shaped = monthend_model_zero(event->reserved, sizeof event->reserved) && event->note_len <= sizeof event->note &&
                  monthend_model_length(event->note, sizeof event->note) == event->note_len;
    memset(&answered, 0, sizeof answered);
    if (shaped) decision = model_mark_decision(state, &mark, seconds);
    answered.checklist_item = model_capped(event->item, 9u);
    answered.mark = model_capped(event->action, 3u);
    answered.mark_subject = model_capped(event->subject, 16u);
    answered.report = model_capped(event->report, 2u);
    if (mark.action == ACTION_WITHDRAW && model_live(row)) answered.what = row->action;
    if (decision == MODEL_VALID) model_add(output, BOOKS_MONTHEND_MARKED, &mark, sizeof mark);
    model_finish(output, &asked, &answered, decision);
}

static void model_class(const monthend_months *state, const books_monthend_set_supplier_class *event,
                        model_output *output) {
    books_monthend_class_set entry;
    model_asked asked = {BOOKS_REQUEST_MONTHEND_SET_SUPPLIER_CLASS, BOOKS_ANSWERED_PNL, 0, 0, event->eik,
                         model_shown(event->eik_len, sizeof event->eik), &event->call};
    books_answered answered;
    uint8_t decision = BAD_FIELD;
    memset(&entry, 0, sizeof entry);
    memcpy(entry.eik, event->eik, sizeof entry.eik);
    entry.supplier_class = event->supplier_class;
    entry.person = event->call.ticket.person;
    memset(&answered, 0, sizeof answered);
    answered.supplier_class = model_capped(event->supplier_class, 9u);
    if (event->reserved == 0u && monthend_model_length(event->eik, sizeof event->eik) == event->eik_len) {
        decision = model_class_decision(state, &entry);
    }
    if (decision == MODEL_VALID) model_add(output, BOOKS_MONTHEND_CLASS_SET, &entry, sizeof entry);
    model_finish(output, &asked, &answered, decision);
}

static uint32_t model_reopens(const monthend_months *state, int32_t month_day, uint8_t decision) {
    uint32_t index = model_month_index(state, month_day);
    uint32_t reopens = 0;
    if (index < model_months_used(state) && state->months[index].month_day == month_day) {
        reopens = state->months[index].reopens;
    }
    return decision == MODEL_VALID && reopens != UINT8_MAX ? reopens + 1u : reopens;
}

static void model_reopen(const monthend_months *state, const books_monthend_reopen *event, int64_t seconds,
                         model_output *output) {
    books_monthend_reopened reopen;
    model_asked asked = {BOOKS_REQUEST_MONTHEND_REOPEN, BOOKS_ANSWERED_STATUS, event->month_day, 0, event->reason,
                         model_shown(event->reason_len, sizeof event->reason), &event->call};
    books_answered answered;
    uint8_t decision = BAD_FIELD;
    memset(&reopen, 0, sizeof reopen);
    reopen.month_day = event->month_day;
    reopen.person = event->call.ticket.person;
    memcpy(reopen.note, event->reason, sizeof reopen.note);
    if (monthend_model_zero(event->reserved, sizeof event->reserved) &&
        monthend_model_length(event->reason, sizeof event->reason) == event->reason_len) {
        decision = model_reopen_decision(state, &reopen, seconds);
    }
    memset(&answered, 0, sizeof answered);
    answered.reopens = model_reopens(state, event->month_day, decision);
    if (decision == MODEL_VALID) model_add(output, BOOKS_MONTHEND_REOPENED, &reopen, sizeof reopen);
    model_finish(output, &asked, &answered, decision);
}

void model_request(const monthend_months *state, const model_input *input, model_output *output) {
    const call_request *call = input->payload;
    int64_t seconds = model_seconds(input->time_us);
    output->count = 0;
    if (!model_call_holds(call)) return;
    if (input->kind == BOOKS_MONTHEND_CONFIRM) model_confirm(state, input->payload, seconds, output);
    if (input->kind == BOOKS_MONTHEND_SET_SUPPLIER_CLASS) model_class(state, input->payload, output);
    if (input->kind == BOOKS_MONTHEND_REOPEN) model_reopen(state, input->payload, seconds, output);
}
