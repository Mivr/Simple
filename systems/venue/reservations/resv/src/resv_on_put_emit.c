#include <string.h>

#include "systems/venue/reservations/resv/src/resv_glue.h"

static bool carried(const resv_put_run *run, uint8_t field) {
    uint8_t action = run->actions[field - 1u];
    return action == RESV_TEXT_WRITE || action == RESV_TEXT_SAME;
}

static void set_length(reservations_core *event, uint8_t field, uint16_t length) {
    uint16_t *lengths[RESV_TEXT_FIELDS] = {&event->name_bytes, &event->phone_bytes, &event->email_bytes,
                                           &event->notes_bytes, &event->reason_bytes};
    *lengths[field - 1u] = length;
}

static bool emit_set(const resv_put_run *run, ev_out *out) {
    reservations_core event = *run->event;
    uint32_t tail_bytes = 0;
    unsigned char *tail;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        uint16_t length = carried(run, field) ? run->texts.lengths[field - 1u] : 0;
        set_length(&event, field, length);
        tail_bytes += length;
    }
    tail = resv_emit_set(out, &event, tail_bytes);
    if (tail == NULL) return false;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        core_str_t text = resv_texts_field(&run->texts, field);
        if (!carried(run, field) || text.len == 0) continue;
        memcpy(tail, text.ptr, text.len);
        tail += text.len;
    }
    ev_commit(out);
    return true;
}

static bool emit_text_set(const resv_put_run *run, ev_out *out, uint8_t field) {
    core_str_t text = resv_texts_field(&run->texts, field);
    reservations_text_set event;
    unsigned char *tail;
    memset(&event, 0, sizeof event);
    memcpy(event.reservation, run->core.reservation, sizeof event.reservation);
    event.field = field;
    event.text_bytes = (uint16_t)text.len;
    tail = resv_emit_text_set(out, &event, (uint32_t)text.len);
    if (tail == NULL) return false;
    memcpy(tail, text.ptr, text.len);
    ev_commit(out);
    return true;
}

bool resv_put_emit_core_or_texts(const resv_put_run *run, ev_out *out) {
    if (run->changes_core) return emit_set(run, out);
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        if (run->actions[field - 1u] == RESV_TEXT_WRITE && !emit_text_set(run, out, field)) return false;
    }
    return true;
}

bool resv_put_emit_refusals(const resv_put_run *run, ev_out *out) {
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        reservations_rejected rejected;
        if (run->actions[field - 1u] != RESV_TEXT_REFUSED) continue;
        rejected = resv_rejection(run->core.reservation, RESERVATIONS_COMMAND_PUT_TEXT, run->reasons[field - 1u]);
        rejected.field = field;
        if (!resv_emit_rejected(out, &rejected)) return false;
    }
    return true;
}

static uint8_t changed_fields(const resv_core *old, const resv_core *now) {
    uint8_t fields = resv_field_bits_of_texts((uint8_t)(old->texts ^ now->texts));
    if (!resv_same_id(old->event, now->event)) fields |= RESERVATIONS_CHANGE_EVENT;
    if (memcmp(old->table, now->table, sizeof old->table) != 0) fields |= RESERVATIONS_CHANGE_TABLE;
    if (old->party != now->party) fields |= RESERVATIONS_CHANGE_PARTY;
    if (old->arrival_min != now->arrival_min) fields |= RESERVATIONS_CHANGE_ARRIVAL;
    if (old->status != now->status) fields |= RESERVATIONS_CHANGE_STATUS;
    if (memcmp(old->lang, now->lang, sizeof old->lang) != 0) fields |= RESERVATIONS_CHANGE_GUEST;
    return fields;
}

static uint8_t outside_fields(const resv_put_run *run) {
    uint8_t flags = run->record == NULL ? 0 : run->record->flags;
    bool seen = (flags & RESV_RECORD_SEEN) != 0;
    bool texts_count = run->changes_core ? seen : seen && (flags & RESV_RECORD_FRESH) == 0;
    uint8_t fields = 0;
    if (run->changes_core && seen) fields = changed_fields(&run->record->core, &run->core);
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON && texts_count; field++) {
        if (run->actions[field - 1u] == RESV_TEXT_WRITE) fields |= resv_field_bit_of_text(field);
    }
    return (uint8_t)(fields & ~resv_waiting_fields(run->book, run->core.reservation));
}

void resv_put_emit_outside(const resv_put_run *run, ev_out *out) {
    reservations_outside event;
    uint8_t fields = outside_fields(run);
    if (fields == 0) return;
    memset(&event, 0, sizeof event);
    memcpy(event.reservation, run->core.reservation, sizeof event.reservation);
    event.updated_utc = run->core.updated_utc;
    event.fields = fields;
    (void)resv_emit_changed_outside(out, &event);
}
