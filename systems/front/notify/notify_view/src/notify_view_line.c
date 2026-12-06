#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/notify_view/src/notify_view_glue.h"

static void notify_view_put_about(rows *builder, const alerts_record *record) {
    rows_literal(builder, record->state == ALERTS_STATE_DONE ? " | done | " : " | open | ");
    rows_text(builder, NOTIFY_VIEW_KEY_KIND, alerts_kind_words(record->kind));
    rows_literal(builder, " | for ");
    notify_view_put_subject(builder, record);
    rows_literal(builder, " | night ");
    if (record->night == 0) {
        rows_literal(builder, "-");
    } else {
        words_put_date(builder, NOTIFY_VIEW_KEY_DATE, record->night);
    }
    rows_literal(builder, " | amount ");
    if (record->amount_cents == 0) {
        rows_literal(builder, "-");
    } else {
        words_put_euro(builder, NOTIFY_VIEW_KEY_AMOUNT, record->amount_cents);
    }
}

static void notify_view_put_done(rows *builder, const notify_view_subject *subject, const alerts_record *record,
                                 uint32_t notification) {
    core_str_t note;
    if (record->state != ALERTS_STATE_DONE) return;
    rows_literal(builder, " | done by ");
    notify_view_put_person(builder, subject->people, record->done_by);
    rows_literal(builder, " ");
    notify_view_put_time(builder, record->done_utc);
    if (record->note_bytes == 0) return;
    note = alerts_note(subject->list, notification);
    if (note.len == 0) {
        rows_literal(builder, " | note incomplete");
        return;
    }
    rows_literal(builder, " | note: ");
    rows_text(builder, NOTIFY_VIEW_KEY_NOTE, note);
}

void notify_view_put_line(rows *builder, const notify_view_subject *subject, uint32_t notification) {
    const alerts_record *record = alerts_get(subject->list, notification);
    if (record == NULL) return;
    rows_begin(builder, NOTIFY_VIEW_SHAPE_LINE);
    rows_unsigned(builder, NOTIFY_VIEW_KEY_NOTIFICATION, notification);
    notify_view_put_about(builder, record);
    rows_literal(builder, " | ");
    rows_text(builder, NOTIFY_VIEW_KEY_TITLE, alerts_title(record));
    rows_literal(builder, " | raised ");
    notify_view_put_time(builder, record->raised_utc);
    notify_view_put_done(builder, subject, record, notification);
    rows_literal(builder, "\n");
}

void notify_view_put_open_left(rows *builder, const alerts_list *list) {
    words_put_count(builder, NOTIFY_VIEW_KEY_COUNT, alerts_open_count(list), &(words_noun){"open notification left.", "open notifications left."});
    rows_literal(builder, "\n");
}
