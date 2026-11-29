#ifndef REQUESTS_TESTS_REQFX_H
#define REQUESTS_TESTS_REQFX_H

#include "systems/club/feedback/requests/requests.h"

enum {
    RFX_MIRA = 3,
    RFX_TEO = 5,
    RFX_NOBODY = 0,
    RFX_NOT_REJECTED = 0,
    RFX_NO_FACT = 0xFF,
    RFX_TEXT_MAX = REQUESTS_BODY_MAX + 8,
    RFX_NOW = 1795600000
};

typedef struct {
    requests_slice_t list;
    requests_bodies_t bodies;
    requests_comments_t comments;
    requests_history_t history;
} rfx_store_t;

ev_t rfx_ev(uint16_t type, const void *payload, size_t n);
requests_open_t rfx_open(uint32_t author, uint8_t kind, uint16_t title_len, uint16_t body_len);
requests_edit_t rfx_edit(uint32_t request, uint32_t by, uint8_t edits, uint16_t title_len, uint16_t body_len);
requests_status_t rfx_status(uint32_t request, uint32_t by, uint8_t status, uint32_t duplicate_of);
requests_comment_t rfx_comment(uint32_t request, uint32_t author, uint16_t len);
textparts_part_t rfx_part(uint8_t field, uint32_t owner, const char *text, size_t part);
const char *rfx_fill(size_t n, char c);

void rfx_reset(rfx_store_t *st);
void rfx_record(ev_t *log, size_t cap, size_t *n);
unsigned rfx_react(const rfx_store_t *st, const ev_t *cmd, ev_t *out, uint8_t cap);
void rfx_fold(rfx_store_t *st, const ev_t *fact);
const ev_t *rfx_run(rfx_store_t *st, const ev_t *cmd);
unsigned rfx_last_count(void);
uint8_t rfx_reason(const ev_t *fact);
requests_rejected_t rfx_rejected(const ev_t *fact);

uint8_t rfx_send(rfx_store_t *st, uint16_t type, const void *payload, size_t n);
uint8_t rfx_send_text(rfx_store_t *st, uint8_t field, uint32_t owner, const char *text);
uint32_t rfx_create(rfx_store_t *st, uint32_t author, uint8_t kind, const char *title, const char *body);
uint32_t rfx_add_comment(rfx_store_t *st, uint32_t request, uint32_t author, const char *text);
uint8_t rfx_set(rfx_store_t *st, uint32_t request, uint32_t by, uint8_t status, uint32_t duplicate_of);
uint8_t rfx_change(rfx_store_t *st, uint32_t request, uint32_t by, const char *title, const char *body);
core_str_t rfx_str(const char *text);
bool rfx_str_is(core_str_t s, const char *text);
#endif
