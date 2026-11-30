#ifndef PAYREQ_TESTS_PRFX_H
#define PAYREQ_TESTS_PRFX_H

#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/notify/alerts/alerts.h"

enum { PRFX_PERSON = 7, PRFX_NOW_UTC = 1781000000, PRFX_DAY_S = 86400, PRFX_FACTS_CAP = 1 };

extern const char prfx_iban_bg[];
extern const char prfx_iban_de[];
extern const char prfx_iban_nl[];
extern const char prfx_iban_longest[];

typedef struct {
    payreq_slice_t slice;
    payreq_texts_t texts;
} prfx_desk_t;

typedef struct {
    prfx_desk_t desk;
    cardpay_slice_t cardpay;
    sales_slice_t sales;
    notify_slice_t notify;
    notify_notes_t notes;
} prfx_world_t;

const ev_type_t *prfx_row(uint16_t type_id);
ev_t prfx_ev(uint16_t type, const void *payload, size_t bytes);
ev_t prfx_tick(int64_t now_utc);
int32_t prfx_today(void);
bool prfx_is(core_str_t text, const char *expected);

payreq_request_t prfx_request(int32_t amount_cents, int32_t due_day, uint16_t reason_len, const char *iban);
payreq_paid_t prfx_paid(uint32_t request, int32_t paid_day);
payreq_cancel_t prfx_cancel(uint32_t request);
textparts_part_t prfx_part(uint32_t request, const char *text, size_t part);

unsigned prfx_react(const prfx_desk_t *desk, const ev_t *command, ev_t *out);
void prfx_fold(prfx_desk_t *desk, const ev_t *fact);
unsigned prfx_deliver(prfx_desk_t *desk, const ev_t *command, ev_t *out);
unsigned prfx_run(prfx_desk_t *desk, uint16_t type, const void *payload, size_t bytes, ev_t *out);
uint32_t prfx_open(prfx_desk_t *desk, int32_t amount_cents, int32_t due_day, const char *reason);

payreq_rejected_t prfx_rejected(const ev_t *event);
bool prfx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason);
bool prfx_added_as(unsigned emitted, const ev_t *out, uint32_t request);

void prfx_viva_sale(prfx_world_t *world, uint32_t number, int32_t night, int32_t amount_cents);
void prfx_fiscal_card(prfx_world_t *world, uint32_t receipt, int32_t night, int32_t card_cents);
void prfx_marks(prfx_world_t *world, int64_t viva_up_to_utc, int64_t fiscal_up_to_utc);
int64_t prfx_night_start(int32_t night);
int32_t prfx_tonight(int64_t now_utc);

unsigned prfx_watch(const prfx_world_t *world, int64_t now_utc, ev_t *out);
unsigned prfx_watch_and_open(prfx_world_t *world, int64_t now_utc, notify_raise_t *raised);
#endif
