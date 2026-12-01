#ifndef CLOSETOOL_TESTS_CTFX_H
#define CLOSETOOL_TESTS_CTFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/books/closetool/closetool.h"

enum {
    CTFX_ANA = 1,
    CTFX_BORIS = 2,
    CTFX_NO_SLICE = 0xFF,
    CTFX_EUR = 978,
    CTFX_BGN = 975,
    CTFX_USD = 840
};

typedef struct {
    int32_t gross_cents;
    int32_t net_cents;
    uint16_t currency;
    uint8_t kind;
    const char *supplier;
    const char *number;
    const char *eik;
    const char *issued;
    const char *tax_day;
} ctfx_invoice_t;

bool ctfx_open(int64_t now_utc);
void ctfx_set_now(int64_t now_utc);
void ctfx_set_caller(uint32_t person);
int32_t ctfx_day(const char *date);
int64_t ctfx_local(const char *date, int32_t hour, int32_t minute);
bool ctfx_bind_without(uint8_t slice);
bool ctfx_rebind(void);
closetool_ctx_t *ctfx_ctx(void);
const void *ctfx_slice(uint8_t slice);

const char *ctfx_call(const char *tool, const char *arguments, bool *is_error);
const char *ctfx_ok(const char *tool, const char *arguments);
const char *ctfx_error(const char *tool, const char *arguments);
const char *ctfx_row(const char *text, size_t row);
size_t ctfx_rows(const char *text);
const char *ctfx_tail(const char *text, const char *other);

void ctfx_fail_submit(uint32_t nth);
void ctfx_forge_rejection(uint16_t command, uint8_t reason);
void ctfx_forge_silence(uint16_t command);
uint32_t ctfx_submits(void);
bool ctfx_command(uint16_t type, const void *payload, size_t bytes, uint16_t expected);
bool ctfx_replay(uint16_t type, const void *payload, size_t bytes);

uint8_t ctfx_account(const char *label, uint16_t currency, const char *iban, const char *opened);
uint16_t ctfx_statement(uint8_t account, const char *first, const char *last, int64_t opening, int64_t closing,
                        uint32_t n_lines, uint32_t file);
uint32_t ctfx_line(uint16_t statement, const char *booked, int64_t amount_cents, uint8_t kind, const char *name,
                   const char *reference);
uint32_t ctfx_ref_line(uint16_t statement, const char *booked, int64_t amount_cents, const char *bank_ref,
                       const char *name, const char *reference, const char *party);
uint32_t ctfx_file(const char *path, const char *drive_id);
uint32_t ctfx_files_until(uint32_t last);
uint32_t ctfx_invoice(const ctfx_invoice_t *spec);
uint32_t ctfx_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount_cents);
uint32_t ctfx_reason(uint32_t match, uint8_t reason, uint8_t undocumented, int64_t amount_cents);
uint32_t ctfx_settle_line(uint32_t line, uint8_t reason, uint8_t undocumented);
uint32_t ctfx_settle_cash(uint32_t entry, uint8_t reason, uint8_t undocumented);
uint32_t ctfx_settle_shift_pay(uint32_t entry, const char *night, uint32_t payee);
uint32_t ctfx_pay_invoice(uint32_t line, uint32_t invoice);
uint32_t ctfx_cash(const char *night, int32_t cents, uint8_t direction, uint8_t kind, uint8_t category,
                   const char *counterparty);
bool ctfx_count(const char *night, int32_t counted_cents, int64_t book_cents);

uint8_t ctfx_device(const char *label, uint8_t vendor, uint8_t register_kind, uint16_t pos_register,
                    const char *serial, const char *from);
bool ctfx_report(uint8_t device, uint8_t kind, uint8_t source, const char *month, const int64_t amounts[5],
                 uint32_t file, uint8_t flags);
bool ctfx_zsum(uint8_t device, uint8_t kind, const char *month, const int64_t amounts[5], uint32_t first_z,
               uint32_t last_z);
bool ctfx_receipt(const char *night, uint8_t reg, int32_t cash, int32_t card, int32_t tip);
bool ctfx_refund(const char *night, uint8_t reg, int32_t cash);
bool ctfx_shift(const char *night, uint32_t person, uint8_t flags, int32_t pay_cents);
bool ctfx_card_sale(const char *night, int32_t amount_cents, uint32_t seed);
bool ctfx_mark(const char *month, uint8_t item, uint8_t action, uint8_t subject, uint8_t report, const char *note);
bool ctfx_close_month(const char *month, int64_t decided_utc);
bool ctfx_class(const char *eik, uint8_t class_kind);
bool ctfx_november(void);
bool ctfx_package_ready(void);
void ctfx_numbered(char *text, size_t size, const char *prefix, uint32_t number);
#endif
