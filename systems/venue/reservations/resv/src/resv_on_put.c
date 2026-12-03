#include <string.h>

#include "systems/venue/reservations/resv/src/resv_glue.h"

reservations_rejected resv_rejection(const uint8_t *identity, uint16_t command, uint8_t reason) {
    reservations_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    if (identity != NULL) memcpy(rejected.reservation, identity, sizeof rejected.reservation);
    rejected.command = command;
    rejected.reason = reason;
    return rejected;
}

static bool labels_ok(const reservations_core *event) {
    bool lang_ok = resv_lang_letters(event->lang) || (event->lang[0] == 0 && event->lang[1] == 0);
    bool status_ok = event->status == RESERVATIONS_STATUS_ACTIVE || event->status == RESERVATIONS_STATUS_CANCELLED;
    return lang_ok && status_ok;
}

static bool core_fields_ok(const reservations_core *event) {
    if (resv_bytes_zero(event->reservation, RESV_ID_BYTES) || resv_bytes_zero(event->event, RESV_ID_BYTES)) return false;
    if (!labels_ok(event) || event->party == 0 || event->arrival_min > RESERVATIONS_ARRIVAL_MIRROR_MAX) return false;
    if ((event->texts & ~RESERVATIONS_TEXTS_ALL) != 0 || event->reserved_core != 0) return false;
    return event->created_utc > 0 && event->updated_utc >= event->created_utc;
}

static uint8_t put_problem(const resv_put_run *run, bool tail_ok) {
    const reservations_core *event = run->event;
    if (!core_fields_ok(event) || !tail_ok) return RESERVATIONS_REJECT_BAD_FIELD;
    if (!resv_padded_text_ok(event->table, sizeof event->table)) return RESERVATIONS_REJECT_BAD_TABLE;
    if (run->record == NULL && run->book->n_records >= RESV_RECORDS_CAP) return RESERVATIONS_REJECT_FULL;
    return 0;
}

static uint8_t text_action(const resv_put_run *run, uint8_t field, core_str_t text, uint8_t *reason) {
    core_str_t stored;
    bool declared = (run->core.texts & resv_text_bit(field)) != 0;
    *reason = RESERVATIONS_REJECT_BAD_TEXT;
    if (text.len == 0) return RESV_TEXT_NONE;
    if (!declared || text.len > resv_text_max(field) || !resv_text_ok((const unsigned char *)text.ptr, text.len)) {
        return RESV_TEXT_REFUSED;
    }
    stored = resv_blob_text(run->book, run->core.reservation, RESV_OWNER_RECORD, field);
    if (stored.len == text.len && memcmp(stored.ptr, text.ptr, text.len) == 0) return RESV_TEXT_SAME;
    *reason = RESERVATIONS_REJECT_TEXTS_FULL;
    return RESV_TEXT_WRITE;
}

static void plan_texts(resv_put_run *run) {
    resv_plan plan;
    resv_plan_of(run->book, run->core.reservation, RESV_OWNER_RECORD, &plan);
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON && run->changes_core; field++) {
        if ((run->core.texts & resv_text_bit(field)) == 0) resv_plan_write(&plan, field, 0);
    }
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        core_str_t text = resv_texts_field(&run->texts, field);
        uint8_t action = text_action(run, field, text, &run->reasons[field - 1u]);
        if (action == RESV_TEXT_WRITE && !resv_plan_fits(&plan, field, (uint32_t)text.len)) action = RESV_TEXT_REFUSED;
        if (action == RESV_TEXT_WRITE) resv_plan_write(&plan, field, (uint32_t)text.len);
        run->actions[field - 1u] = action;
    }
}

static bool start_put(const ev_view *view, const reservations_core *event, resv_put_run *run) {
    const uint16_t lengths[RESV_TEXT_FIELDS] = {event->name_bytes, event->phone_bytes, event->email_bytes,
                                                event->notes_bytes, event->reason_bytes};
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    uint32_t slot;
    bool tail_ok;
    memset(run, 0, sizeof *run);
    run->book = resv_read_book(view);
    run->event = event;
    tail_ok = resv_texts_read(&run->texts, lengths, tail, tail_bytes);
    resv_core_of(event, &run->core);
    if (run->book == NULL) return false;
    slot = resv_record_at(run->book, event->reservation);
    run->record = slot == RESV_NO_SLOT ? NULL : &run->book->records[slot];
    run->changes_core = run->record == NULL || memcmp(&run->record->core, &run->core, sizeof run->core) != 0;
    return tail_ok;
}

void resv_on_put(const ev_view *view, const ev_head *head, const reservations_core *event, ev_out *out) {
    resv_put_run run;
    bool tail_ok = start_put(view, event, &run);
    uint8_t problem;
    (void)head;
    if (run.book == NULL) return;
    problem = put_problem(&run, tail_ok);
    if (problem != 0) {
        reservations_rejected rejected = resv_rejection(event->reservation, RESERVATIONS_COMMAND_PUT, problem);
        (void)resv_emit_rejected(out, &rejected);
        return;
    }
    plan_texts(&run);
    if (!resv_put_emit_core_or_texts(&run, out) || !resv_put_emit_refusals(&run, out)) return;
    resv_put_emit_outside(&run, out);
}
