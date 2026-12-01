#include "systems/club/notify/alerttool/src/alerttool_internal.h"

static const alerttool_noun_t open_left_noun = {"open notification left.", "open notifications left."};

static void put_about(core_buf_t *text, const notify_record_t *record) {
    alerttool_put(text, record->state == NOTIFY_STATE_DONE ? " | done | " : " | open | ");
    alerttool_put_str(text, notify_kind_words(record->kind));
    alerttool_put(text, " | for ");
    alerttool_put_subject(text, record);
    alerttool_put(text, " | night ");
    if (record->night == 0) {
        alerttool_put(text, "-");
    } else {
        alerttool_put_date(text, record->night);
    }
    alerttool_put(text, " | amount ");
    if (record->amount_cents == 0) {
        alerttool_put(text, "-");
    } else {
        alerttool_put_cents(text, record->amount_cents);
    }
}

static void put_done(core_buf_t *text, const alerttool_ctx_t *ctx, const notify_record_t *record,
                     uint32_t notification) {
    if (record->state != NOTIFY_STATE_DONE) return;
    alerttool_put(text, " | done by ");
    alerttool_put_person(text, ctx, record->done_by);
    core_buf_put_char(text, ' ');
    alerttool_put_time(text, record->done_utc);
    if (record->note_len == 0) return;
    if (!notify_note_complete(ctx->notes, notification)) {
        alerttool_put(text, " | note incomplete");
        return;
    }
    alerttool_put(text, " | note: ");
    alerttool_put_str(text, notify_note(ctx->notes, notification));
}

void alerttool_put_notification(core_buf_t *text, const alerttool_ctx_t *ctx, uint32_t notification) {
    const notify_record_t *record = notify_get(ctx->alerts, notification);
    if (record == NULL) return;
    alerttool_put_u64(text, notification);
    put_about(text, record);
    alerttool_put(text, " | ");
    alerttool_put_str(text, notify_title(record));
    alerttool_put(text, " | raised ");
    alerttool_put_time(text, record->raised_utc);
    put_done(text, ctx, record, notification);
    core_buf_put_char(text, '\n');
}

void alerttool_put_open_left(core_buf_t *text, const alerttool_ctx_t *ctx) {
    alerttool_put_count(text, notify_open_count(ctx->alerts), open_left_noun);
    core_buf_put_char(text, '\n');
}
