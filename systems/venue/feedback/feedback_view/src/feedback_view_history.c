#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

static void feedback_view_put_who_and_when(rows *builder, const feedback_view_subject *subject, int64_t utc, uint32_t person) {
    rows_literal(builder, "- ");
    feedback_view_put_time(builder, utc);
    rows_literal(builder, " ");
    feedback_view_put_name(builder, subject->people, person);
    rows_literal(builder, ": ");
}

static void feedback_view_put_edit(rows *builder, uint8_t edits) {
    rows_literal(builder, "edited ");
    if (edits == FEEDBACK_EDITS_ALL) rows_literal(builder, "the title and the body");
    else rows_literal(builder, edits == FEEDBACK_EDITS_TITLE ? "the title" : "the body");
}

static void feedback_view_put_move(rows *builder, uint8_t kind, const requests_change *change) {
    size_t note_bytes = change->note_len < FEEDBACK_NOTE_MAX ? change->note_len : FEEDBACK_NOTE_MAX;
    rows_literal(builder, feedback_view_status_word(kind, change->from_status));
    rows_literal(builder, " -> ");
    rows_literal(builder, feedback_view_status_word(kind, change->status));
    if (change->status == FEEDBACK_STATUS_DUPLICATE && change->duplicate_of != 0) {
        rows_literal(builder, " of ");
        feedback_view_put_id(builder, change->duplicate_of);
    }
    if (note_bytes == 0) return;
    rows_literal(builder, "; note: ");
    rows_text(builder, FEEDBACK_VIEW_KEY_NOTE, (core_str_t){change->note, note_bytes});
}

static void feedback_view_put_change(rows *builder, const feedback_view_subject *subject, uint8_t kind,
                                     const requests_change *change) {
    feedback_view_put_who_and_when(builder, subject, change->time_utc, change->person);
    if (change->edits != 0) feedback_view_put_edit(builder, change->edits);
    else feedback_view_put_move(builder, kind, change);
    rows_literal(builder, "\n");
}

static void feedback_view_put_creation(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    feedback_view_put_who_and_when(builder, subject, entry->created_utc, entry->author);
    rows_literal(builder, "created as ");
    rows_literal(builder, feedback_view_status_word(entry->kind, FEEDBACK_STATUS_NEW));
    rows_literal(builder, "\n");
}

static void feedback_view_put_skipped(rows *builder, size_t skip) {
    if (skip == 0) return;
    rows_literal(builder, "- (");
    words_put_count(builder, FEEDBACK_VIEW_KEY_COUNT, skip, &(words_noun){"earlier change", "earlier changes"});
    rows_literal(builder, " not shown)\n");
}

void feedback_view_put_history(rows *builder, const feedback_view_subject *subject, uint32_t request) {
    const requests_entry *entry = requests_get(subject->book, request);
    const requests_change *changes[FEEDBACK_VIEW_CHANGES_SHOWN];
    requests_page page = {.skip = 0, .room = 0, .total = 0};
    size_t skip, shown;
    (void)requests_changes(subject->book, request, changes, &page);
    skip = page.total > FEEDBACK_VIEW_CHANGES_SHOWN ? page.total - FEEDBACK_VIEW_CHANGES_SHOWN : 0;
    rows_literal(builder, "History (");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_COUNT, (uint64_t)page.total + 1u);
    rows_literal(builder, "):\n");
    page = (requests_page){.skip = skip, .room = FEEDBACK_VIEW_CHANGES_SHOWN, .total = 0};
    shown = requests_changes(subject->book, request, changes, &page);
    feedback_view_put_creation(builder, subject, entry);
    feedback_view_put_skipped(builder, skip);
    for (size_t place = 0; place < shown; place++) feedback_view_put_change(builder, subject, entry->kind, changes[place]);
}
