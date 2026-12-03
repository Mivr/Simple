#include <string.h>

#include "systems/venue/reservations/resv/src/resv_glue.h"

static const char texts_incomplete[] = "texts incomplete";

static uint8_t in_range(uint8_t value, uint8_t high) {
    return value <= high ? value : 0;
}

static reservations_outcome outcome_of(const resv_entry *entry) {
    reservations_outcome outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = entry->request.change;
    outcome.kind = in_range(entry->request.kind, RESERVATIONS_KIND_BOOK);
    outcome.fields = in_range(entry->request.fields, RESERVATIONS_CHANGE_FIELDS_ALL);
    outcome.texts = in_range(entry->request.texts, RESERVATIONS_TEXTS_ALL);
    memcpy(outcome.resv, entry->request.resv, sizeof outcome.resv);
    return outcome;
}

static bool values_known(const reservations_outcome *event) {
    return event->kind <= RESERVATIONS_KIND_BOOK && event->fields <= RESERVATIONS_CHANGE_FIELDS_ALL &&
           event->texts <= RESERVATIONS_TEXTS_ALL && event->applies <= 1;
}

static bool only_change(const reservations_outcome *event) {
    return event->kind == 0 && event->fields == 0 && event->texts == 0 && event->applies == 0 &&
           resv_bytes_zero(event->resv, sizeof event->resv);
}

static bool emit_failed(ev_out *out, const resv_entry *entry, const char *reason, size_t length) {
    reservations_outcome failed = outcome_of(entry);
    memcpy(failed.reason, reason, length);
    return resv_emit_failed(out, &failed);
}

static void refuse(ev_out *out, const reservations_outcome *event, const resv_entry *entry,
                   reservations_rejected *rejected) {
    rejected->change = event->change;
    if (!resv_emit_rejected(out, rejected) || values_known(event)) return;
    if (entry == NULL || entry->state != RESV_ENTRY_WAITING) return;
    if (resv_padded_text_ok(event->reason, sizeof event->reason)) {
        (void)emit_failed(out, entry, event->reason, sizeof event->reason);
    } else {
        (void)emit_failed(out, entry, "", 0);
    }
}

static reservations_rejected rejection_of(const resv_entry *entry, uint16_t command, uint8_t problem) {
    return resv_rejection(entry == NULL ? NULL : entry->request.resv, command, problem);
}

static uint8_t apply_problem(const resv_book *book, const reservations_outcome *event, const resv_entry *entry) {
    if (!only_change(event) || !resv_bytes_zero(event->reason, sizeof event->reason)) {
        return RESERVATIONS_REJECT_BAD_FIELD;
    }
    if (entry == NULL) return RESERVATIONS_REJECT_UNKNOWN;
    if (entry->state == RESV_ENTRY_FAILED) return RESERVATIONS_REJECT_NOT_WAITING;
    if (entry->state == RESV_ENTRY_WAITING && !resv_entry_ready(book, entry)) return RESERVATIONS_REJECT_NOT_READY;
    return 0;
}

static bool applies_to_mirror(const resv_book *book, const resv_entry *entry) {
    bool in_mirror = resv_record_at(book, entry->request.resv) != RESV_NO_SLOT;
    if (entry->request.kind == RESERVATIONS_KIND_BOOK) return in_mirror || book->n_records < RESV_RECORDS_CAP;
    return in_mirror;
}

void resv_on_apply(const ev_view *view, const ev_head *head, const reservations_outcome *event, ev_out *out) {
    const resv_book *book = resv_read_book(view);
    const resv_entry *entry;
    reservations_outcome applied;
    uint8_t problem;
    (void)head;
    if (book == NULL) return;
    entry = resv_entry_of(book, event->change);
    problem = apply_problem(book, event, entry);
    if (problem != 0) {
        reservations_rejected rejected = rejection_of(entry, RESERVATIONS_COMMAND_APPLY, problem);
        refuse(out, event, entry, &rejected);
        return;
    }
    if (entry->state != RESV_ENTRY_WAITING) return;
    applied = outcome_of(entry);
    applied.applies = applies_to_mirror(book, entry) ? 1 : 0;
    (void)resv_emit_applied(out, &applied);
}

static uint8_t fail_problem(const reservations_outcome *event, const resv_entry *entry) {
    if (!only_change(event)) return RESERVATIONS_REJECT_BAD_FIELD;
    if (!resv_padded_text_ok(event->reason, sizeof event->reason)) return RESERVATIONS_REJECT_BAD_TEXT;
    if (entry == NULL) return RESERVATIONS_REJECT_UNKNOWN;
    if (entry->state == RESV_ENTRY_APPLIED) return RESERVATIONS_REJECT_NOT_WAITING;
    return 0;
}

void resv_on_fail(const ev_view *view, const ev_head *head, const reservations_outcome *event, ev_out *out) {
    const resv_book *book = resv_read_book(view);
    const resv_entry *entry;
    uint8_t problem;
    (void)head;
    if (book == NULL) return;
    entry = resv_entry_of(book, event->change);
    problem = fail_problem(event, entry);
    if (problem != 0) {
        reservations_rejected rejected = rejection_of(entry, RESERVATIONS_COMMAND_FAIL, problem);
        refuse(out, event, entry, &rejected);
        return;
    }
    if (entry->state == RESV_ENTRY_WAITING) (void)emit_failed(out, entry, event->reason, sizeof event->reason);
}

static const resv_entry *next_incomplete(const resv_book *book, uint32_t after) {
    const resv_entry *best = NULL;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state != RESV_ENTRY_WAITING || entry->request.change <= after) continue;
        if (best != NULL && entry->request.change >= best->request.change) continue;
        if (!resv_texts_complete(book, entry)) best = entry;
    }
    return best;
}

void resv_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const resv_book *book = resv_read_book(view);
    uint32_t after = 0;
    (void)head;
    (void)event;
    if (book == NULL) return;
    for (uint32_t failures = 0; failures < RESV_TICK_FAILS; failures++) {
        const resv_entry *entry = next_incomplete(book, after);
        if (entry == NULL || !emit_failed(out, entry, texts_incomplete, sizeof texts_incomplete - 1u)) return;
        after = entry->request.change;
    }
}
