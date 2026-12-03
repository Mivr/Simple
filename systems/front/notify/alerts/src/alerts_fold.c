#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/front/notify/alerts/src/alerts_glue.h"

static void alerts_count_ignored(alerts_list *state) {
    if (state->n_ignored < UINT32_MAX) state->n_ignored++;
}

static alerts_record *alerts_record_at(alerts_list *state, uint32_t notification) {
    if (notification == 0u || notification > state->n_records || notification > NOTIFY_CAP) return NULL;
    return &state->records[notification - 1u];
}

static bool alerts_opened_applies(const alerts_list *state, const notify_opened *event, ev_bytes tail) {
    alerts_fields fields = {.kind = event->kind, .night = event->night, .subject = event->subject,
                            .title = {(const char *)tail.bytes, tail.len}};
    if (state->n_records >= NOTIFY_CAP || tail.len != event->title_bytes) return false;
    if (alerts_fields_problem(&fields) != 0u) return false;
    return alerts_index_find(state, event->kind, event->subject) == 0u;
}

static void alerts_record_fill(alerts_record *record, const ev_head *head, const notify_opened *event, ev_bytes tail) {
    memset(record, 0, sizeof *record);
    record->raised_utc = alerts_seconds_of(head->time_us);
    record->amount_cents = event->amount_cents;
    memcpy(record->subject, event->subject, sizeof record->subject);
    memcpy(record->title, tail.bytes, tail.len);
    record->night = event->night;
    record->kind = event->kind;
    record->state = ALERTS_STATE_OPEN;
    record->title_bytes = (uint8_t)tail.len;
}

void alerts_list_on_opened(alerts_list *state, const ev_head *head, const notify_opened *event, ev_bytes tail) {
    uint32_t notification;
    if (!alerts_opened_applies(state, event, tail)) {
        alerts_count_ignored(state);
        return;
    }
    notification = state->n_records + 1u;
    alerts_record_fill(&state->records[notification - 1u], head, event, tail);
    alerts_index_insert(state, event->kind, event->subject, (uint16_t)notification);
    state->n_records = notification;
    state->n_open++;
}

static bool alerts_note_fits(const alerts_list *state, const notify_done *event, ev_bytes tail) {
    if (event->note_bytes == 0u) return true;
    if (event->note_bytes > NOTIFY_NOTE_MAX || tail.len != event->note_bytes) return false;
    return state->note_used <= ALERTS_NOTE_POOL && event->note_bytes <= ALERTS_NOTE_POOL - state->note_used;
}

static void alerts_note_keep(alerts_list *state, alerts_record *record, const notify_done *event, ev_bytes tail) {
    if (event->note_bytes == 0u) return;
    if (!alerts_note_fits(state, event, tail)) {
        alerts_count_ignored(state);
        return;
    }
    memcpy(state->pool + state->note_used, tail.bytes, tail.len);
    record->note_at = state->note_used;
    record->note_bytes = event->note_bytes;
    state->note_used += event->note_bytes;
}

void alerts_list_on_done(alerts_list *state, const ev_head *head, const notify_done *event, ev_bytes tail) {
    alerts_record *record = alerts_record_at(state, event->notification);
    if (record == NULL || record->state != ALERTS_STATE_OPEN) {
        alerts_count_ignored(state);
        return;
    }
    record->state = ALERTS_STATE_DONE;
    record->done_by = event->person;
    record->done_utc = alerts_seconds_of(head->time_us);
    if (state->n_open > 0u) state->n_open--;
    alerts_note_keep(state, record, event, tail);
}

void alerts_list_on_rejected(alerts_list *state, const ev_head *head, const notify_rejected *event) {
    (void)head;
    (void)event;
    if (state->n_rejected < UINT32_MAX) state->n_rejected++;
}

void alerts_list_on_refused(alerts_list *state, const ev_head *head, const notify_refused *event) {
    (void)head;
    (void)event;
    if (state->n_refused < UINT32_MAX) state->n_refused++;
}
