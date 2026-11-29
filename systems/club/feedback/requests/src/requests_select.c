#include "systems/club/feedback/requests/requests.h"

bool requests_is_open(uint8_t status) {
    (void)status;
    return false;
}

uint32_t requests_count(const requests_slice_t *s) {
    (void)s;
    return 0;
}

const requests_entry_t *requests_get(const requests_slice_t *s, uint32_t id) {
    (void)s;
    (void)id;
    return NULL;
}

bool requests_title_complete(const requests_slice_t *s, uint32_t id) {
    (void)s;
    (void)id;
    return false;
}

core_str_t requests_title(const requests_slice_t *s, uint32_t id) {
    (void)s;
    (void)id;
    return (core_str_t){NULL, 0};
}

bool requests_body_complete(const requests_bodies_t *b, uint32_t id) {
    (void)b;
    (void)id;
    return false;
}

core_str_t requests_body(const requests_bodies_t *b, uint32_t id) {
    (void)b;
    (void)id;
    return (core_str_t){NULL, 0};
}

size_t requests_list(const requests_slice_t *s, const requests_filter_t *f, size_t skip, uint32_t *out, size_t cap,
                     size_t *total) {
    (void)s;
    (void)f;
    (void)skip;
    (void)out;
    (void)cap;
    if (total != NULL) *total = 0;
    return 0;
}

size_t requests_changes(const requests_history_t *h, uint32_t request, size_t skip, const requests_change_t **out,
                        size_t cap, size_t *total) {
    (void)h;
    (void)request;
    (void)skip;
    (void)out;
    (void)cap;
    if (total != NULL) *total = 0;
    return 0;
}

size_t requests_comments_of(const requests_comments_t *c, uint32_t request, size_t skip,
                            const requests_comment_entry_t **out, size_t cap, size_t *total) {
    (void)c;
    (void)request;
    (void)skip;
    (void)out;
    (void)cap;
    if (total != NULL) *total = 0;
    return 0;
}

bool requests_comment_complete(const requests_comment_entry_t *c) {
    (void)c;
    return false;
}

core_str_t requests_comment_text(const requests_comment_entry_t *c) {
    (void)c;
    return (core_str_t){NULL, 0};
}
