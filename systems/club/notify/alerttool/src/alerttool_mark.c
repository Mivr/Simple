#include <string.h>

#include "systems/club/notify/alerttool/src/alerttool_internal.h"

typedef struct {
    uint32_t notification;
    core_str_t note;
} mark_query_t;

static const char *const mark_names[] = {"notification_id", "note"};

static bool bad_id(core_buf_t *text) {
    alerttool_put(text, "notification_id: give a whole number from 1 to ");
    alerttool_put_u64(text, NOTIFY_CAP);
    return alerttool_fail(text, ".");
}

static bool id_arg(const alerttool_ctx_t *bound, const json_value_t *args, uint32_t *notification,
                   core_buf_t *text) {
    const json_value_t *given = alerttool_arg(args, "notification_id");
    if (given == NULL) return alerttool_fail(text, "notification_id: required.");
    if (!alerttool_whole_number(given, NOTIFY_CAP, notification) || *notification == 0) return bad_id(text);
    if (bound == NULL || notify_get(bound->alerts, *notification) != NULL) return true;
    alerttool_put(text, "notification_id: no notification ");
    alerttool_put_u64(text, *notification);
    return alerttool_fail(text, ".");
}

static bool mark_args(const alerttool_ctx_t *bound, const json_value_t *args, mark_query_t *query,
                      core_buf_t *text) {
    query->notification = 0;
    query->note = (core_str_t){NULL, 0};
    if (!alerttool_args_object(args, text)) return false;
    if (!alerttool_args_known(args, mark_names, sizeof mark_names / sizeof mark_names[0], text)) return false;
    if (!id_arg(bound, args, &query->notification, text)) return false;
    if (alerttool_arg_note(args, &query->note, text) == ALERTTOOL_ARG_BAD) return false;
    if (bound != NULL) return true;
    alerttool_put_not_available(text);
    return false;
}

static void put_unchanged(core_buf_t *text, const alerttool_ctx_t *ctx, const mark_query_t *query) {
    const notify_record_t *record = notify_get(ctx->alerts, query->notification);
    alerttool_put(text, "Unchanged: notification ");
    alerttool_put_u64(text, query->notification);
    alerttool_put(text, " was already done by ");
    alerttool_put_person(text, ctx, record->done_by);
    core_buf_put_char(text, ' ');
    alerttool_put_time(text, record->done_utc);
    alerttool_put_line(text, ".");
    alerttool_put_notification(text, ctx, query->notification);
    if (query->note.len > 0) alerttool_put_line(text, "The note was not saved: a done notification keeps what it has.");
    alerttool_put_open_left(text, ctx);
}

static void put_done(core_buf_t *text, const alerttool_ctx_t *ctx, uint32_t notification, bool note_saved) {
    alerttool_put(text, "Done: notification ");
    alerttool_put_u64(text, notification);
    alerttool_put_line(text, note_saved ? "." : "; the note was not saved completely.");
    alerttool_put_notification(text, ctx, notification);
    alerttool_put_open_left(text, ctx);
}

static void put_failure(core_buf_t *text, const alerttool_ctx_t *ctx, alerttool_result_t result) {
    if (result.outcome == ALERTTOOL_NOT_RECORDED) {
        alerttool_put_line(text, "Not marked: the change could not be recorded.");
    } else if (result.reason == NOTIFY_REJECT_NOTES_FULL) {
        alerttool_put(text, "Refused: there is no room left for notes (");
        alerttool_put_u64(text, notify_note_room(ctx->notes));
        alerttool_put_line(text, " bytes free); mark it done without a note or with a shorter one. Nothing changed.");
    } else {
        alerttool_put(text, "Refused: the change is not valid (reason ");
        alerttool_put_u64(text, result.reason);
        alerttool_put_line(text, "); nothing changed.");
    }
}

static alerttool_result_t submit_done(alerttool_ctx_t *ctx, const mark_query_t *query) {
    notify_done_t done;
    memset(&done, 0, sizeof done);
    done.id = query->notification;
    done.person = ctx->env.call->person;
    done.done_utc = ctx->env.call->now_utc;
    done.note_len = (uint16_t)query->note.len;
    return alerttool_submit(ctx, NOTIFY_MARK_DONE, &done, sizeof done, NOTIFY_DONE);
}

static bool mark(alerttool_ctx_t *ctx, const mark_query_t *query, core_buf_t *text) {
    const notify_record_t *record = notify_get(ctx->alerts, query->notification);
    core_str_t note = {ctx->note, query->note.len};
    alerttool_result_t result;
    if (record->state == NOTIFY_STATE_DONE) {
        put_unchanged(text, ctx, query);
        return true;
    }
    if (note.len > 0) memcpy(ctx->note, query->note.ptr, note.len);
    result = submit_done(ctx, query);
    if (result.outcome == ALERTTOOL_ANSWERED) {
        put_done(text, ctx, query->notification, note.len == 0 || alerttool_send_note(ctx, query->notification, note));
        return true;
    }
    if (result.outcome != ALERTTOOL_NO_FACT) {
        put_failure(text, ctx, result);
        return false;
    }
    put_unchanged(text, ctx, query);
    return true;
}

bool alerttool_mark_notification_done(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    alerttool_ctx_t *bound = alerttool_bound(ctx);
    mark_query_t query;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (mark_args(bound, args, &query, text)) *is_error = !mark(bound, &query, text);
    return !core_buf_overflow(text);
}
