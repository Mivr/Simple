#ifndef MONTHCHECK_TESTS_MCFX_H
#define MONTHCHECK_TESTS_MCFX_H

#include "systems/club/books/monthcheck/monthcheck.h"
#include "systems/club/notify/alerts/alerts.h"

enum {
    MCFX_LOG_CAP = 512,
    MCFX_PERSON = 41,
    MCFX_EUR = 978,
    MCFX_BGN = 975,
    MCFX_NOON = 43200,
    MCFX_RAISES_CAP = 2
};

typedef enum {
    MCFX_TO_BANKBOOK = 0,
    MCFX_TO_RECON = 1,
    MCFX_TO_FISCAL = 2,
    MCFX_TO_MONTHEND = 3,
    MCFX_TO_LEDGER = 4,
    MCFX_TO_SALES = 5,
    MCFX_TO_SHIFTS = 6,
    MCFX_TO_CAL = 7,
    MCFX_TO_TEXTS = 8,
    MCFX_TO_NOTIFY = 9,
    MCFX_TO_NOTES = 10
} mcfx_target_t;

typedef struct {
    uint8_t target;
    uint8_t reserved[7];
    ev_t event;
} mcfx_logged_t;

typedef struct {
    monthend_slice_t monthend;
    bankbook_slice_t bankbook;
    recon_slice_t recon;
    fiscal_slice_t fiscal;
    ledger_slice_t ledger;
    invoices_slice_t invoices;
    invoices_texts_t texts;
    sales_slice_t sales;
    shifts_slice_t shifts;
    cal_slice_t cal;
    notify_slice_t notify;
    notify_notes_t notes;
    mcfx_logged_t log[MCFX_LOG_CAP];
    uint32_t n_log;
    uint32_t n_refused;
    ev_t tick;
    ev_t raised[MCFX_RAISES_CAP];
    ev_t facts[NOTIFY_MAX_EMIT];
} mcfx_world_t;

typedef struct {
    uint16_t kind;
    uint8_t subject[CLUB_ID_BYTES];
    char title[NOTIFY_TITLE_BYTES + 1];
    int64_t amount_cents;
    uint32_t raised_utc;
} mcfx_raise_t;

int32_t mcfx_day(const char *text);
int64_t mcfx_utc(const char *day, int32_t second_of_day);
void mcfx_reset(mcfx_world_t *world);
monthcheck_inputs_t mcfx_inputs(const mcfx_world_t *world);
bool mcfx_apply(mcfx_world_t *world, uint8_t target, uint16_t type, const void *payload, size_t bytes);
void mcfx_replay(const mcfx_world_t *source, mcfx_world_t *target);

uint8_t mcfx_account(mcfx_world_t *world, const char *label, uint16_t currency, const char *opened, const char *closed);
uint16_t mcfx_statement(mcfx_world_t *world, uint8_t account, const char *from_day, const char *to_day, int64_t opening,
                        int64_t closing, uint32_t lines, uint32_t file);
uint32_t mcfx_line(mcfx_world_t *world, uint8_t account, uint16_t statement, const char *day, int64_t amount);
uint32_t mcfx_cash(mcfx_world_t *world, const char *night, uint8_t direction, int32_t amount);
bool mcfx_count(mcfx_world_t *world, const char *night);
uint32_t mcfx_invoice(mcfx_world_t *world, uint8_t state, uint8_t kind, int32_t gross, uint16_t currency,
                      const char *tax_day, const char *seen_day);
bool mcfx_invoice_texts(mcfx_world_t *world, uint32_t invoice);

uint32_t mcfx_match(mcfx_world_t *world, uint8_t kind, uint32_t ref, int64_t amount, int32_t money_day);
bool mcfx_member(mcfx_world_t *world, uint32_t match, uint8_t kind, uint32_t ref, int64_t amount, int32_t money_day);
bool mcfx_reason(mcfx_world_t *world, uint32_t match, uint8_t reason, uint8_t undocumented, int64_t amount);
uint8_t mcfx_device(mcfx_world_t *world, uint8_t register_kind, uint8_t mirror, const char *from);
bool mcfx_report(mcfx_world_t *world, uint8_t device, uint8_t kind, uint8_t source, const char *month,
                 const int64_t amounts[FISCAL_AMOUNTS], uint32_t file);
bool mcfx_mark(mcfx_world_t *world, const char *month, uint8_t item, uint8_t action, uint8_t subject, uint8_t report,
               int64_t decided_utc);
bool mcfx_close(mcfx_world_t *world, const char *month, int64_t decided_utc);
bool mcfx_reopen(mcfx_world_t *world, const char *month, int64_t decided_utc);

bool mcfx_receipt(mcfx_world_t *world, const char *night, uint8_t reg, int32_t cash, int32_t card, int32_t tip);
bool mcfx_shift(mcfx_world_t *world, const char *night, uint8_t slot, uint32_t person, uint8_t flags, int32_t pay);
size_t mcfx_tick(mcfx_world_t *world, int64_t now_utc, mcfx_raise_t *raises);
bool mcfx_check(const mcfx_world_t *world, const char *month, const char *today, monthcheck_t *out);

bool mcfx_clean_month(mcfx_world_t *world);
#endif
