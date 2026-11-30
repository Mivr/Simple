#ifndef INVOICES_TESTS_INVFX_H
#define INVOICES_TESTS_INVFX_H

#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/notify/alerts/alerts.h"

enum {
    INVFX_PERSON = 7,
    INVFX_NOW_UTC = 1781000000,
    INVFX_DAY_S = 86400,
    INVFX_NOON_S = 36000,
    INVFX_FACTS_CAP = 1,
    INVFX_GROSS = 43737,
    INVFX_NET = 36448,
    INVFX_VAT = 7289,
    INVFX_IBAN_BYTES = 23,
    INVFX_FAKE_REQUESTS = 16
};

extern const char invfx_supplier[];
extern const char invfx_supplier_cyrillic[];
extern const char invfx_number[];
extern const char invfx_eik[];
extern const char invfx_eik_other[];
extern const char invfx_vat_no[];
extern const char invfx_iban[];
extern const char invfx_iban_other[];
extern const char invfx_bic[];
extern const char invfx_path[];
extern const char invfx_drive_id[];

typedef struct {
    invoices_slice_t slice;
    invoices_texts_t texts;
    ledger_slice_t ledger;
    notify_slice_t notify;
    notify_notes_t notes;
    payreq_slice_t payreq;
} invfx_world_t;

typedef struct {
    const char *supplier;
    const char *eik;
    const char *vat_no;
    const char *iban;
    const char *bic;
    const char *number;
    const char *note;
} invfx_words_t;

typedef struct {
    uint8_t status[INVFX_FAKE_REQUESTS];
    unsigned *calls;
} invfx_fake_requests_t;

const ev_type_t *invfx_row(uint16_t type_id);
ev_t invfx_ev(uint16_t type, const void *payload, size_t bytes);
ev_t invfx_tick_event(int64_t now_utc);
int32_t invfx_today(void);
int64_t invfx_noon_utc(int32_t day);
bool invfx_is(core_str_t text, const char *expected);

unsigned invfx_react(const invfx_world_t *world, const ev_t *command, ev_t *out);
void invfx_fold(invfx_world_t *world, const ev_t *fact);
unsigned invfx_run(invfx_world_t *world, uint16_t type, const void *payload, size_t bytes, ev_t *out);
invoices_rejected_t invfx_rejected(const ev_t *event);
bool invfx_refused(unsigned emitted, const ev_t *out, uint8_t reason);
bool invfx_answered(unsigned emitted, const ev_t *out, uint16_t type);

void invfx_checksum(uint32_t seed, uint8_t checksum[INVOICES_CHECKSUM_BYTES]);
invoices_file_t invfx_file(uint32_t seed, int64_t seen_utc);
textparts_part_t invfx_part(uint32_t invoice, uint8_t field, const char *text, size_t part);
bool invfx_send(invfx_world_t *world, uint32_t invoice, uint8_t field, const char *text);
uint32_t invfx_add_at(invfx_world_t *world, uint32_t seed, int64_t seen_utc);
uint32_t invfx_add(invfx_world_t *world, uint32_t seed);

invfx_words_t invfx_words(void);
invoices_reading_t invfx_reading(uint32_t invoice, int32_t issued_day, int32_t due_day);
invoices_reading_t invfx_worded(const invoices_reading_t *reading, const invfx_words_t *words);
invoices_reading_t invfx_correction(uint32_t invoice, uint16_t fields);
bool invfx_send_words(invfx_world_t *world, uint32_t invoice, const invfx_words_t *words);
bool invfx_read(invfx_world_t *world, const invoices_reading_t *reading, const invfx_words_t *words);
uint32_t invfx_invoice(invfx_world_t *world, uint32_t seed, int32_t issued_day, int32_t due_day);
invoices_mark_t invfx_mark(uint32_t invoice, uint8_t note_len);
invoices_payment_t invfx_payment(uint32_t invoice, uint8_t paid_by, uint32_t reference);

uint32_t invfx_cash(invfx_world_t *world, int32_t night, int32_t amount_cents, uint8_t direction, uint8_t kind);
void invfx_void_cash(invfx_world_t *world, uint32_t entry);
uint32_t invfx_request(invfx_world_t *world, uint8_t status);
void invfx_set_request(invfx_world_t *world, uint32_t request, uint8_t status);
invoices_requests_t invfx_requests(const invfx_world_t *world);
invoices_requests_t invfx_fake(const invfx_fake_requests_t *fake);
void invfx_make_iban(uint32_t number, char out[INVFX_IBAN_BYTES]);

unsigned invfx_tick(const invfx_world_t *world, int64_t now_utc, ev_t *out);
unsigned invfx_tick_open(invfx_world_t *world, int64_t now_utc, notify_raise_t *raised);
#endif
