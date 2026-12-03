#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

static const core_str_t no_text = {NULL, 0};

bool requests_is_open(uint8_t status) {
    return status >= FEEDBACK_STATUS_NEW && status <= FEEDBACK_STATUS_IN_PROGRESS;
}

uint32_t requests_count(const requests_book *book) {
    return book == NULL ? 0 : book->n_requests;
}

const requests_entry *requests_get(const requests_book *book, uint32_t request) {
    if (book == NULL || request == 0 || request > requests_known(book)) return NULL;
    return &book->request[request - 1u];
}

bool requests_title_complete(const requests_book *book, uint32_t request) {
    const requests_entry *entry = requests_get(book, request);
    if (entry == NULL || entry->title_len == 0 || entry->title_len > FEEDBACK_TITLE_MAX) return false;
    return (entry->missing & FEEDBACK_MISSING_TITLE) == 0;
}

core_str_t requests_title(const requests_book *book, uint32_t request) {
    if (!requests_title_complete(book, request)) return no_text;
    return (core_str_t){book->request[request - 1u].title, book->request[request - 1u].title_len};
}

static bool body_inside(const requests_book *book, const requests_entry *entry) {
    uint64_t end = (uint64_t)entry->body_at + entry->body_len;
    return entry->body_len <= FEEDBACK_BODY_MAX && end <= book->body_used && book->body_used <= REQUESTS_BODY_POOL_BYTES;
}

bool requests_body_complete(const requests_book *book, uint32_t request) {
    const requests_entry *entry = requests_get(book, request);
    if (entry == NULL || (entry->missing & FEEDBACK_MISSING_BODY) != 0) return false;
    return entry->body_len == 0 || body_inside(book, entry);
}

core_str_t requests_body(const requests_book *book, uint32_t request) {
    const requests_entry *entry = requests_get(book, request);
    if (entry == NULL || entry->body_len == 0 || !requests_body_complete(book, request)) return no_text;
    return (core_str_t){book->body_pool + entry->body_at, entry->body_len};
}

bool requests_comment_complete(const requests_comment_entry *comment) {
    return comment != NULL && comment->text_len > 0 && comment->missing == 0;
}

core_str_t requests_comment_text(const requests_book *book, const requests_comment_entry *comment) {
    uint64_t end;
    if (book == NULL || !requests_comment_complete(comment)) return no_text;
    end = (uint64_t)comment->text_at + comment->text_len;
    if (comment->text_len > FEEDBACK_COMMENT_MAX || end > book->comment_used || book->comment_used > REQUESTS_COMMENT_POOL_BYTES) {
        return no_text;
    }
    return (core_str_t){book->comment_pool + comment->text_at, comment->text_len};
}
