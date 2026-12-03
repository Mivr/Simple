#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

static bool shape_fits(const feedback_opened *event, ev_bytes tail) {
    if (event->title_bytes > FEEDBACK_TITLE_MAX || event->body_bytes > FEEDBACK_BODY_MAX) return false;
    return requests_tail_is(tail, event->title_bytes, event->body_bytes);
}

static bool opened_fits(const requests_book *book, const feedback_opened *event, ev_bytes tail) {
    if (book->n_requests >= FEEDBACK_CAP || event->request != book->n_requests + 1u) return false;
    return shape_fits(event, tail);
}

static void opened_fill(requests_entry *entry, const ev_head *head, const feedback_opened *event) {
    int64_t seconds = requests_seconds(head->time_us);
    memset(entry, 0, sizeof *entry);
    entry->created_utc = seconds;
    entry->changed_utc = seconds;
    entry->author = event->author;
    entry->changed_by = event->author;
    entry->kind = event->kind;
    entry->status = FEEDBACK_STATUS_NEW;
    entry->title_len = event->title_bytes;
    entry->missing = event->missing & FEEDBACK_MISSING_ALL;
}

void requests_book_on_opened(requests_book *book, const ev_head *head, const feedback_opened *event, ev_bytes tail) {
    requests_entry *entry;
    if (!opened_fits(book, event, tail)) {
        requests_count_unapplied(book);
        return;
    }
    entry = &book->request[book->n_requests];
    opened_fill(entry, head, event);
    if (event->title_bytes > 0u) memcpy(entry->title, tail.bytes, event->title_bytes);
    requests_body_append(book, entry, tail.bytes + event->title_bytes, event->body_bytes);
    book->n_requests++;
}

static bool edited_fits(const requests_entry *entry, const feedback_edited *event, ev_bytes tail) {
    if (entry == NULL) return false;
    if (event->title_bytes > FEEDBACK_TITLE_MAX || event->body_bytes > FEEDBACK_BODY_MAX) return false;
    return requests_tail_is(tail, event->title_bytes, event->body_bytes);
}

static void edited_title(requests_entry *entry, const feedback_edited *event, ev_bytes tail) {
    memset(entry->title, 0, sizeof entry->title);
    if (event->title_bytes > 0u) memcpy(entry->title, tail.bytes, event->title_bytes);
    entry->title_len = event->title_bytes;
    entry->missing = (uint8_t)((entry->missing & ~FEEDBACK_MISSING_TITLE) | (event->missing & FEEDBACK_MISSING_TITLE));
}

static void edited_history(requests_book *book, const ev_head *head, const feedback_edited *event) {
    requests_change *change;
    if (book->n_changes >= FEEDBACK_CHANGES_CAP) return;
    change = &book->change[book->n_changes++];
    memset(change, 0, sizeof *change);
    change->time_utc = requests_seconds(head->time_us);
    change->request = event->request;
    change->person = event->editor;
    change->edits = (uint8_t)(event->edits & FEEDBACK_EDITS_ALL);
}

void requests_book_on_edited(requests_book *book, const ev_head *head, const feedback_edited *event, ev_bytes tail) {
    requests_entry *entry = requests_entry_at(book, event->request);
    if (!edited_fits(entry, event, tail)) {
        requests_count_unapplied(book);
        return;
    }
    entry->edited_utc = requests_seconds(head->time_us);
    if ((event->edits & FEEDBACK_EDITS_TITLE) != 0) edited_title(entry, event, tail);
    if ((event->edits & FEEDBACK_EDITS_BODY) != 0) {
        requests_body_store(book, entry, tail.bytes + event->title_bytes, event->body_bytes);
        entry->missing |= event->missing & FEEDBACK_MISSING_BODY;
    }
    edited_history(book, head, event);
}
