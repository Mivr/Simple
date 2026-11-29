#ifndef RESV_TESTS_RVFX_H
#define RESV_TESTS_RVFX_H

#include "systems/club/calendar/cal/cal.h"
#include "systems/club/reservations/resv/resv.h"

enum {
    RVFX_NOW = 1795600000,
    RVFX_EVENT_START = RVFX_NOW + 86400,
    RVFX_EVENT_END = RVFX_EVENT_START + 21600,
    RVFX_PERSON = 3,
    RVFX_NO_FACT = 0xFF,
    RVFX_FACTS = 8,
    RVFX_TEXT_MAX = 2048
};

typedef struct {
    resv_slice_t core;
    resv_texts_t texts;
    cal_slice_t cal;
} rvfx_store_t;

typedef struct {
    const char *text[RESV_TEXT_FIELDS];
} rvfx_texts_t;

void rvfx_reset(rvfx_store_t *st);
void rvfx_record(ev_t *log, size_t cap, size_t *n);
void rvfx_keep_for_log(const ev_t *fact);
const ev_type_t *rvfx_tick_row(void);
void rvfx_id(uint8_t id[16], unsigned n);
void rvfx_event_id(uint8_t id[16], unsigned n);
bool rvfx_add_event(rvfx_store_t *st, unsigned n, int64_t start_utc, int64_t end_utc);
const ev_type_t *rvfx_row(uint16_t type);
ev_t rvfx_ev(uint16_t type, const void *payload, size_t n);
core_str_t rvfx_str(const char *text);
bool rvfx_str_is(core_str_t s, const char *text);
const char *rvfx_fill(size_t n, char c);

resv_core_t rvfx_core(unsigned resv, unsigned event, const char *table, uint8_t party, uint16_t arrival);
resv_request_t rvfx_update(unsigned resv, uint8_t fields, const char *table, uint8_t party, uint16_t arrival);
resv_request_t rvfx_cancel(unsigned resv);
resv_request_t rvfx_reinstate(unsigned resv);
resv_request_t rvfx_book(unsigned event, const char *table, uint8_t party, uint16_t arrival, uint8_t texts);
resv_outcome_t rvfx_outcome(uint32_t change, const char *reason);
textparts_part_t rvfx_part(const uint8_t owner[16], uint8_t field, const char *text, size_t part);

unsigned rvfx_react(const rvfx_store_t *st, const ev_t *cmd, ev_t *out, uint8_t cap);
void rvfx_fold(rvfx_store_t *st, const ev_t *fact);
unsigned rvfx_send(rvfx_store_t *st, uint16_t type, const void *payload, size_t n);
unsigned rvfx_tick(rvfx_store_t *st);
const ev_t *rvfx_fact(unsigned i);
uint8_t rvfx_reason(const ev_t *fact);
const resv_rejected_t *rvfx_rejected(const ev_t *fact);
const resv_outcome_t *rvfx_outcome_of(const ev_t *fact);
const resv_request_t *rvfx_requested(const ev_t *fact);

unsigned rvfx_put(rvfx_store_t *st, const resv_core_t *core);
unsigned rvfx_put_texts(rvfx_store_t *st, const uint8_t id[16], const rvfx_texts_t *texts);
unsigned rvfx_put_row(rvfx_store_t *st, const resv_core_t *core, const rvfx_texts_t *texts);
unsigned rvfx_send_text(rvfx_store_t *st, uint16_t type, const uint8_t owner[16], uint8_t field, const char *text);
uint32_t rvfx_ask(rvfx_store_t *st, const resv_request_t *r);
uint32_t rvfx_ask_with_texts(rvfx_store_t *st, const resv_request_t *r, const rvfx_texts_t *texts);
unsigned rvfx_apply(rvfx_store_t *st, uint32_t change);
unsigned rvfx_fail(rvfx_store_t *st, uint32_t change, const char *reason);
uint32_t rvfx_seed_row(rvfx_store_t *st, unsigned resv, unsigned event, const char *table);
const resv_view_t *rvfx_view(const rvfx_store_t *st, unsigned resv);
const resv_record_t *rvfx_mirror(const rvfx_store_t *st, unsigned resv);
uint8_t rvfx_status(const rvfx_store_t *st, unsigned resv);
uint8_t rvfx_mark(const rvfx_store_t *st, unsigned resv);
core_str_t rvfx_text(const rvfx_store_t *st, unsigned resv, uint8_t field);
rx_wiring_t rvfx_wiring(void);
bool rvfx_zero(const void *bytes, size_t n);
bool rvfx_add_draft_event(rvfx_store_t *st, unsigned n);
#endif
