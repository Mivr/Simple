#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

static bool status_ok(uint8_t status) {
    return status >= FEEDBACK_STATUS_NEW && status <= REQUESTS_STATUS_LAST;
}

static bool status_fits(const requests_entry *entry, const feedback_status_set *event, ev_bytes tail) {
    if (entry == NULL || !status_ok(event->status) || !status_ok(event->from_status)) return false;
    if (event->note_bytes > FEEDBACK_NOTE_MAX) return false;
    return requests_tail_is(tail, event->note_bytes, 0);
}

static void status_history(requests_book *book, const ev_head *head, const feedback_status_set *event, ev_bytes tail) {
    requests_change *change;
    if (book->n_changes >= FEEDBACK_CHANGES_CAP) return;
    change = &book->change[book->n_changes++];
    memset(change, 0, sizeof *change);
    change->time_utc = requests_seconds(head->time_us);
    change->request = event->request;
    change->person = event->changer;
    change->duplicate_of = event->duplicate_of;
    change->status = event->status;
    change->from_status = event->from_status;
    change->note_len = (uint8_t)event->note_bytes;
    if (event->note_bytes > 0u) memcpy(change->note, tail.bytes, event->note_bytes);
}

void requests_book_on_status_set(requests_book *book, const ev_head *head, const feedback_status_set *event, ev_bytes tail) {
    requests_entry *entry = requests_entry_at(book, event->request);
    if (!status_fits(entry, event, tail)) {
        requests_count_unapplied(book);
        return;
    }
    entry->prev_status = event->from_status;
    entry->status = event->status;
    entry->changed_utc = requests_seconds(head->time_us);
    entry->changed_by = event->changer;
    entry->duplicate_of = event->duplicate_of;
    status_history(book, head, event, tail);
}

static bool commented_fits(const requests_book *book, const requests_entry *entry, const feedback_commented *event,
                           ev_bytes tail) {
    if (entry == NULL || book->n_comments >= FEEDBACK_COMMENTS_CAP || event->comment != book->n_comments + 1u) return false;
    if (event->text_bytes > FEEDBACK_COMMENT_MAX) return false;
    return requests_tail_is(tail, event->text_bytes, 0);
}

static void commented_store(requests_book *book, requests_comment_entry *comment, ev_bytes tail) {
    comment->text_at = book->comment_used <= REQUESTS_COMMENT_POOL_BYTES ? book->comment_used : REQUESTS_COMMENT_POOL_BYTES;
    if (comment->text_len == 0u) return;
    if (!requests_comment_fits(book, comment->text_len)) {
        comment->text_len = 0;
        comment->missing = 1;
        return;
    }
    memcpy(book->comment_pool + comment->text_at, tail.bytes, comment->text_len);
    book->comment_used = comment->text_at + comment->text_len;
}

void requests_book_on_commented(requests_book *book, const ev_head *head, const feedback_commented *event, ev_bytes tail) {
    requests_entry *entry = requests_entry_at(book, event->request);
    requests_comment_entry *comment;
    if (!commented_fits(book, entry, event, tail)) {
        requests_count_unapplied(book);
        return;
    }
    comment = &book->comment[book->n_comments];
    memset(comment, 0, sizeof *comment);
    comment->created_utc = requests_seconds(head->time_us);
    comment->request = event->request;
    comment->author = event->author;
    comment->text_len = event->text_bytes;
    comment->missing = event->missing & 1u;
    commented_store(book, comment, tail);
    book->n_comments++;
    if (entry->n_comments < UINT16_MAX) entry->n_comments++;
    entry->commented_utc = comment->created_utc;
}

void requests_book_on_rejected(requests_book *book, const ev_head *head, const feedback_rejected *event) {
    (void)head;
    (void)event;
    if (book->n_rejected < UINT32_MAX) book->n_rejected++;
}
