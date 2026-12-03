#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/front/notify/alerts/src/alerts_glue.h"

static bool alerts_say_opened(ev_out *out, const notify_opened *opened, core_str_t title) {
    unsigned char *tail = alerts_emit_notify_opened(out, opened, (uint32_t)title.len);
    if (tail == NULL) return false;
    memcpy(tail, title.ptr, title.len);
    ev_commit(out);
    return true;
}

bool alerts_say_new(ev_out *out, const notify_raise *raise, core_str_t title) {
    notify_opened opened = {.kind = raise->kind, .title_bytes = raise->title_bytes, .night = raise->night,
                            .amount_cents = raise->amount_cents};
    memcpy(opened.subject, raise->subject, sizeof opened.subject);
    return alerts_say_opened(out, &opened, title);
}

bool alerts_record_fits(const alerts_record *record) {
    if (record == NULL || record->title_bytes < 1u || record->title_bytes > NOTIFY_TITLE_MAX) return false;
    return record->night >= 0 && alerts_kind_known(record->kind);
}

bool alerts_say_existing(ev_out *out, const alerts_record *record) {
    notify_opened opened = {.kind = record->kind, .title_bytes = record->title_bytes, .night = record->night,
                            .amount_cents = record->amount_cents};
    memcpy(opened.subject, record->subject, sizeof opened.subject);
    return alerts_say_opened(out, &opened, alerts_title(record));
}

bool alerts_reject(ev_out *out, const notify_raise *raise, uint8_t reason) {
    notify_rejected rejected = {.kind = raise->kind, .reason = reason};
    memcpy(rejected.subject, raise->subject, sizeof rejected.subject);
    return alerts_emit_notify_rejected(out, &rejected);
}

bool alerts_say_done(ev_out *out, const alerts_mark *mark) {
    notify_done done = {.notification = mark->event->notification, .person = mark->event->call.ticket.person,
                        .note_bytes = (uint16_t)mark->note.len};
    unsigned char *tail = alerts_emit_notify_done(out, &done, (uint32_t)mark->note.len);
    if (tail == NULL) return false;
    if (mark->note.len > 0u) memcpy(tail, mark->note.ptr, mark->note.len);
    ev_commit(out);
    return true;
}

bool alerts_say_refused(ev_out *out, const alerts_mark *mark, uint8_t reason) {
    notify_refused refused = {.notification = mark->event->notification, .request = NOTIFY_REQUEST_MARK_DONE,
                              .reason = reason};
    return alerts_emit_notify_refused(out, &refused);
}

bool alerts_answer(ev_out *out, const alerts_mark *mark, uint8_t outcome, uint8_t reason) {
    uint32_t notification = mark->event->notification;
    notify_answered answered = {.call = mark->event->call, .notification = notification <= NOTIFY_CAP ? notification : 0u,
                                .outcome = outcome, .reason = reason,
                                .note_given = mark->event->note_bytes > 0u};
    unsigned char *tail = alerts_emit_notify_answered(out, &answered, 0);
    if (tail == NULL) return false;
    ev_commit(out);
    return true;
}
