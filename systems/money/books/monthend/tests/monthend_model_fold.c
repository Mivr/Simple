#include <string.h>

#include "systems/money/books/monthend/tests/monthend_model.h"

enum { STATE_OPEN = 1, STATE_CLOSED = 2, KIND_WITHDRAW = 3 };

static uint32_t model_least(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t model_months_used(const monthend_months *state) {
    return model_least(state->n_months, MONTHEND_MONTHS_CAP);
}

uint32_t model_marks_used(const monthend_months *state) {
    return model_least(state->n_marks, MONTHEND_MARKS_CAP);
}

uint32_t model_classes_used(const monthend_months *state) {
    return model_least(state->n_classes, MONTHEND_CLASSES_CAP);
}

uint32_t model_month_index(const monthend_months *state, int32_t month_day) {
    uint32_t index = 0;
    while (index < model_months_used(state) && state->months[index].month_day < month_day) index++;
    return index;
}

uint32_t model_mark_index(const monthend_months *state, const books_monthend_marked *key) {
    for (uint32_t index = 0; index < model_marks_used(state); index++) {
        const monthend_mark_row *row = &state->marks[index];
        if (row->month_day == key->month_day && row->item == key->item && row->subject == key->subject &&
            row->report == key->report) {
            return index;
        }
    }
    return model_marks_used(state);
}

uint32_t model_class_index(const monthend_months *state, const char *eik) {
    uint32_t index = 0;
    while (index < model_classes_used(state) && memcmp(state->classes[index].eik, eik, MONTHEND_EIK_BYTES) < 0) index++;
    return index;
}

static monthend_month_row *model_month_row(monthend_months *state, int32_t month_day) {
    uint32_t index = model_month_index(state, month_day);
    if (index < model_months_used(state) && state->months[index].month_day == month_day) return &state->months[index];
    return NULL;
}

bool model_closed(const monthend_months *state, int32_t month_day) {
    uint32_t index = model_month_index(state, month_day);
    if (index >= model_months_used(state) || state->months[index].month_day != month_day) return false;
    return state->months[index].state == STATE_CLOSED;
}

static void model_reject(monthend_months *state) {
    if (state->n_rejected != UINT32_MAX) state->n_rejected += 1u;
}

static uint8_t model_more(uint8_t count) {
    return count == UINT8_MAX ? count : (uint8_t)(count + 1u);
}

static monthend_month_row *model_add_month(monthend_months *state, int32_t month_day) {
    uint32_t used = model_months_used(state);
    uint32_t index = model_month_index(state, month_day);
    if (used == MONTHEND_MONTHS_CAP) return NULL;
    for (uint32_t move = used; move > index; move--) state->months[move] = state->months[move - 1u];
    memset(&state->months[index], 0, sizeof state->months[index]);
    state->months[index].month_day = month_day;
    state->months[index].state = STATE_OPEN;
    state->n_months = used + 1u;
    return &state->months[index];
}

static bool model_same_close(const monthend_month_row *month, const books_monthend_closed *closing, int64_t seconds) {
    if (month->state != STATE_CLOSED || month->closed_by != closing->person || month->closed_utc != seconds) return false;
    return memcmp(&month->figures, &closing->figures, sizeof month->figures) == 0;
}

static void model_fold_closed(monthend_months *state, const books_monthend_closed *closing, int64_t seconds) {
    monthend_month_row *month = NULL;
    if (model_close_rules(closing, seconds) == MODEL_VALID) month = model_month_row(state, closing->month_day);
    if (month != NULL && model_same_close(month, closing, seconds)) return;
    if (model_close_rules(closing, seconds) == MODEL_VALID && month == NULL) {
        month = model_add_month(state, closing->month_day);
    }
    if (month == NULL || month->state == STATE_CLOSED) {
        model_reject(state);
        return;
    }
    month->state = STATE_CLOSED;
    month->closes = model_more(month->closes);
    month->closed_by = closing->person;
    month->closed_utc = seconds;
    month->figures = closing->figures;
}

static void model_fold_reopened(monthend_months *state, const books_monthend_reopened *reopen, int64_t seconds) {
    monthend_month_row *month = NULL;
    if (model_reopen_rules(reopen, seconds) == MODEL_VALID) month = model_month_row(state, reopen->month_day);
    if (month != NULL && month->state == STATE_OPEN && month->reopened_by == reopen->person &&
        month->reopened_utc == seconds) {
        return;
    }
    if (month == NULL || month->state != STATE_CLOSED) {
        model_reject(state);
        return;
    }
    month->state = STATE_OPEN;
    month->reopens = model_more(month->reopens);
    month->reopened_by = reopen->person;
    month->reopened_utc = seconds;
}

static void model_put_mark(monthend_mark_row *row, const books_monthend_marked *mark, int64_t seconds) {
    memset(row, 0, sizeof *row);
    row->month_day = mark->month_day;
    row->item = mark->item;
    row->action = mark->action;
    row->subject = mark->subject;
    row->report = mark->report;
    row->person = mark->person;
    row->reserved2 = mark->reserved2;
    row->decided_utc = seconds;
    memcpy(row->note, mark->note, sizeof row->note);
}

static void model_fold_marked(monthend_months *state, const books_monthend_marked *mark, int64_t seconds) {
    uint32_t used = model_marks_used(state);
    uint32_t index = model_mark_index(state, mark);
    if (model_mark_rules(mark, seconds) != MODEL_VALID) {
        model_reject(state);
    } else if (index < used) {
        model_put_mark(&state->marks[index], mark, seconds);
    } else if (mark->action == KIND_WITHDRAW || used == MONTHEND_MARKS_CAP) {
        model_reject(state);
    } else {
        model_put_mark(&state->marks[used], mark, seconds);
        state->n_marks = used + 1u;
    }
}

static void model_fold_class(monthend_months *state, const books_monthend_class_set *entry) {
    uint32_t used = model_classes_used(state);
    uint32_t index = model_class_index(state, entry->eik);
    if (!model_class_rules(entry)) {
        model_reject(state);
    } else if (index < used && memcmp(state->classes[index].eik, entry->eik, MONTHEND_EIK_BYTES) == 0) {
        memcpy(&state->classes[index], entry, sizeof state->classes[index]);
    } else if (entry->supplier_class == 0u) {
        return;
    } else if (used == MONTHEND_CLASSES_CAP) {
        model_reject(state);
    } else {
        for (uint32_t move = used; move > index; move--) state->classes[move] = state->classes[move - 1u];
        memcpy(&state->classes[index], entry, sizeof state->classes[index]);
        state->n_classes = used + 1u;
    }
}

void monthend_model_fold(monthend_months *state, const model_input *input) {
    int64_t seconds = model_seconds(input->time_us);
    if (input->kind == BOOKS_MONTHEND_MARKED) model_fold_marked(state, input->payload, seconds);
    if (input->kind == BOOKS_MONTHEND_CLOSED) model_fold_closed(state, input->payload, seconds);
    if (input->kind == BOOKS_MONTHEND_REOPENED) model_fold_reopened(state, input->payload, seconds);
    if (input->kind == BOOKS_MONTHEND_CLASS_SET) model_fold_class(state, input->payload);
    if (input->kind == BOOKS_MONTHEND_REJECTED) model_reject(state);
}
