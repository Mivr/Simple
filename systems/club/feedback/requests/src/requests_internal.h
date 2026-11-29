#ifndef REQUESTS_SRC_INTERNAL_H
#define REQUESTS_SRC_INTERNAL_H

#include "systems/club/feedback/requests/requests.h"

enum { REQUESTS_TYPE_VERSION = 1, REQUESTS_FINE = 0 };

typedef struct {
    const requests_slice_t *list;
    const requests_bodies_t *bodies;
    const requests_comments_t *comments;
    const requests_history_t *history;
} requests_view_t;

bool requests_all_zero(const void *bytes, size_t n);
bool requests_text_ok(const char *text, size_t n, bool breaks_allowed);
size_t requests_room(size_t declared, size_t capacity);
uint32_t requests_known_count(const requests_slice_t *s);

void requests_reply(rx_emit_t *out, const ev_t *cmd, uint16_t type, const void *payload, size_t n);
void requests_refuse(rx_emit_t *out, const ev_t *cmd, uint32_t subject, uint8_t reason, uint8_t field);

void requests_react_put_text(const requests_view_t *v, const ev_t *cmd, rx_emit_t *out);
void requests_react_set_status(const requests_view_t *v, const ev_t *cmd, rx_emit_t *out);
#endif
