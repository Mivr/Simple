#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/front/src/front_convert_internal.h"

enum { OWNER_NUMBER_BYTES = 4 };

static convert_rc emit_done(front_convert *front, convert *frame, const old_notify_done_t *old, const char *note) {
    notify_done event;
    front_convert_out out = {NOTIFY_DONE, sizeof event, CONVERT_TIME_WHEN, old->done_utc};
    convert_rc result;
    memset(&event, 0, sizeof event);
    event.notification = old->notification;
    event.person = old->person;
    event.note_bytes = old->note_len;
    memcpy(front->payload, &event, sizeof event);
    if (old->note_len > 0) memcpy(front->payload + sizeof event, note, old->note_len);
    out.bytes += old->note_len;
    result = front_convert_emit(front, frame, &out);
    if (result != CONVERT_OK) return result;
    front->pool_used += old->note_len;
    front->held = false;
    return CONVERT_OK;
}

static bool faulty(const front_convert *front, const old_notify_done_t *old, front_convert_fault *fault) {
    fault->value = old->note_len;
    fault->field = "reserved";
    if (!front_convert_zero(old->reserved, sizeof old->reserved)) return true;
    fault->field = "note_bytes";
    if (old->note_len > OLD_NOTIFY_NOTE_MAX) return true;
    fault->field = "note_pool_bytes";
    fault->in_tail = true;
    fault->value = (uint64_t)front->pool_used + old->note_len;
    return fault->value > ALERTS_NOTE_POOL;
}

convert_rc front_convert_done(front_convert *front, const convert_old *record, convert *frame) {
    old_notify_done_t old;
    front_convert_fault fault = {NOTIFY_DONE, NULL, 0, false};
    memcpy(&old, record->payload, sizeof old);
    if (faulty(front, &old, &fault)) return front_convert_stop(front, frame, &fault);
    if (old.note_len == 0) return emit_done(front, frame, &old, NULL);
    memset(&front->state, 0, sizeof front->state);
    memset(front->note, 0, sizeof front->note);
    front->done = old;
    front->held = true;
    return CONVERT_OK;
}

convert_rc front_convert_cut(front_convert *front, convert *frame) {
    front_convert_fault fault = {NOTIFY_DONE, "note_incomplete", front->done.note_len, false};
    front->held = false;
    return front_convert_stop(front, frame, &fault);
}

static bool owner_is_held(const front_convert *front, const textparts_part_t *part) {
    uint32_t number = 0;
    if (!front_convert_zero(part->owner + OWNER_NUMBER_BYTES, TEXTPARTS_OWNER_BYTES - OWNER_NUMBER_BYTES)) return false;
    for (uint32_t index = 0; index < OWNER_NUMBER_BYTES; index++) number |= (uint32_t)part->owner[index] << (8u * index);
    return number == front->done.notification;
}

static bool order_holds(const front_convert *front, const textparts_part_t *part) {
    uint32_t total;
    if (part->part != 0 && (part->part != front->state.next_part || part->n_parts != front->state.n_parts)) return false;
    total = (part->part == 0 ? 0u : front->state.len) + part->len;
    if (total > front->done.note_len) return false;
    return part->part + 1u != part->n_parts || total == front->done.note_len;
}

static bool part_holds(const front_convert *front, const textparts_part_t *part) {
    if (!textparts_part_ok(part) || part->field != OLD_NOTIFY_NOTE_FIELD) return false;
    return owner_is_held(front, part) && order_holds(front, part);
}

convert_rc front_convert_part(front_convert *front, const convert_old *record, convert *frame) {
    textparts_part_t part;
    front_convert_fault fault = {NOTIFY_DONE, "note_part", record->seq, false};
    textparts_rc_t applied;
    memcpy(&part, record->payload, sizeof part);
    if (!front->held) fault.field = "note_without_done";
    if (!front->held || !part_holds(front, &part)) return front_convert_stop(front, frame, &fault);
    applied = textparts_apply(&front->state, front->note, front->done.note_len, &part);
    if (applied == TEXTPARTS_REFUSED) return front_convert_stop(front, frame, &fault);
    if (applied != TEXTPARTS_COMPLETE) return CONVERT_OK;
    return emit_done(front, frame, &front->done, front->note);
}
