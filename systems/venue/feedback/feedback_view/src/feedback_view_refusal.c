#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

typedef void (*feedback_view_reason_fn)(rows *builder, const feedback_view_subject *subject, const requests_entry *entry);

static void feedback_view_put_limit(rows *builder, const char *before, uint64_t limit, const char *after) {
    rows_literal(builder, before);
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_LIMIT, limit);
    rows_literal(builder, after);
}

static void feedback_view_full(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    (void)subject;
    (void)entry;
    feedback_view_put_limit(builder, "the list of requests is full (", FEEDBACK_CAP, " requests); nothing was added. Tell the operator.");
}

static void feedback_view_comments_full(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    (void)subject;
    (void)entry;
    feedback_view_put_limit(builder, "there is no room for more comments (", FEEDBACK_COMMENTS_CAP,
                            " in all); the comment was not added. Tell the operator.");
}

static void feedback_view_changes_full(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    (void)subject;
    (void)entry;
    feedback_view_put_limit(builder, "there is no room for more status changes and edits (", FEEDBACK_CHANGES_CAP,
                            " in all); nothing was changed. Tell the operator.");
}

static void feedback_view_fault(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    (void)entry;
    rows_literal(builder, "the server refused the command (reason ");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_REASON, subject->answered->reason);
    rows_literal(builder, "); nothing was changed. This is a fault of the server: report it with report_bug.");
}

static void feedback_view_not_author(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    rows_literal(builder, "only the author of ");
    feedback_view_put_id(builder, subject->answered->request);
    rows_literal(builder, ", ");
    feedback_view_put_name(builder, subject->people, entry->author);
    rows_literal(builder, ", can edit or withdraw it; you can comment on it instead.");
}

static void feedback_view_closed(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    feedback_view_put_id(builder, subject->answered->request);
    rows_literal(builder, " is ");
    feedback_view_put_status_of(builder, entry);
    rows_literal(builder, "; it can be edited or withdrawn only while it is open.");
}

static void feedback_view_withdrawn(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    feedback_view_put_id(builder, subject->answered->request);
    rows_literal(builder, " was withdrawn by its author, ");
    feedback_view_put_name(builder, subject->people, entry->author);
    rows_literal(builder, "; only the author can reopen it.");
}

static void feedback_view_same(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    feedback_view_put_id(builder, subject->answered->request);
    rows_literal(builder, " is already ");
    feedback_view_put_status_of(builder, entry);
    rows_literal(builder, ".");
}

static void feedback_view_bad_duplicate(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    uint32_t duplicate_of = subject->answered->duplicate_of;
    const requests_entry *original = requests_get(subject->book, duplicate_of);
    uint32_t again = original == NULL ? 0 : original->duplicate_of;
    (void)entry;
    feedback_view_put_id(builder, duplicate_of);
    rows_literal(builder, " is itself a duplicate of ");
    feedback_view_put_id(builder, again);
    rows_literal(builder, "; name ");
    feedback_view_put_id(builder, again);
    rows_literal(builder, " as duplicate_of instead.");
}

static const feedback_view_reason_fn feedback_view_reasons[] = {
    [FEEDBACK_REJECT_FULL] = feedback_view_full,
    [FEEDBACK_REJECT_COMMENTS_FULL] = feedback_view_comments_full,
    [FEEDBACK_REJECT_CHANGES_FULL] = feedback_view_changes_full,
    [FEEDBACK_REJECT_NOT_AUTHOR] = feedback_view_not_author,
    [FEEDBACK_REJECT_CLOSED] = feedback_view_closed,
    [FEEDBACK_REJECT_WITHDRAWN] = feedback_view_withdrawn,
    [FEEDBACK_REJECT_SAME_STATUS] = feedback_view_same,
    [FEEDBACK_REJECT_BAD_DUPLICATE] = feedback_view_bad_duplicate,
};

static bool feedback_view_needs_entry(uint8_t reason) {
    return reason == FEEDBACK_REJECT_NOT_AUTHOR || reason == FEEDBACK_REJECT_CLOSED ||
           reason == FEEDBACK_REJECT_WITHDRAWN || reason == FEEDBACK_REJECT_SAME_STATUS;
}

static feedback_view_reason_fn feedback_view_reason_for(uint8_t reason, const requests_entry *entry) {
    feedback_view_reason_fn found = NULL;
    if (reason < sizeof feedback_view_reasons / sizeof feedback_view_reasons[0]) found = feedback_view_reasons[reason];
    if (found == NULL || (entry == NULL && feedback_view_needs_entry(reason))) return feedback_view_fault;
    return found;
}

void feedback_view_fill_refused(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    uint32_t request = view_subject->answered->request;
    const requests_entry *entry = requests_get(view_subject->book, request);
    feedback_view_reason_fn put = feedback_view_reason_for(view_subject->answered->reason, entry);
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Refused: ");
    put(builder, view_subject, entry);
    rows_literal(builder, "\n");
    feedback_view_put_line(builder, view_subject, request);
}

void feedback_view_fill_nobody(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_HEAD);
    rows_literal(builder, "Refused: you are not signed in as a person; nothing was changed.\n");
}
