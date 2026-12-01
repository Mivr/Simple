#ifndef BOOKTOOL_TESTS_BTFX_H
#define BOOKTOOL_TESTS_BTFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/books/booktool/booktool.h"
#include "systems/club/books/monthend/monthend.h"

enum { BTFX_ANA = 1, BTFX_BORIS = 2, BTFX_NO_SLICE = 0xFF, BTFX_EUR = 978, BTFX_BGN = 975, BTFX_USD = 840 };

bool btfx_open(int64_t now_utc);
void btfx_set_now(int64_t now_utc);
int32_t btfx_day(const char *date);
int64_t btfx_local(const char *date, int32_t hour, int32_t minute);
bool btfx_bind_without(uint8_t slice);
bool btfx_rebind(void);
booktool_ctx_t *btfx_ctx(void);
const bankbook_slice_t *btfx_book(void);
const void *btfx_slice(uint8_t slice);

const char *btfx_call(const char *tool, const char *arguments, bool *is_error);
const char *btfx_ok(const char *tool, const char *arguments);
const char *btfx_error(const char *tool, const char *arguments);
const char *btfx_row(const char *text, size_t row);
size_t btfx_rows(const char *text);
size_t btfx_text_len(void);

void btfx_fail_submit(uint32_t nth);
void btfx_forge_rejection(uint16_t command, uint8_t reason);
void btfx_forge_silence(uint16_t command);
uint32_t btfx_submits(void);
uint16_t btfx_submitted(size_t position);
bool btfx_command(uint16_t type, const void *payload, size_t bytes, uint16_t expected);

uint8_t btfx_account(const char *label, uint8_t kind, uint16_t currency, const char *iban, const char *opened);
bool btfx_close_account(uint8_t account, const char *closed);
uint16_t btfx_statement(uint8_t account, const char *first, const char *last, int64_t opening, int64_t closing,
                        uint32_t n_lines);
bool btfx_attach(uint16_t statement, uint32_t file);
void btfx_ref(uint32_t seed, uint8_t ref[BANKBOOK_REF_BYTES]);
uint32_t btfx_line(uint16_t statement, const char *booked, int64_t amount_cents, uint32_t seed);
uint32_t btfx_lines_on(uint16_t statement, int32_t first_day, int32_t days, uint32_t count, int64_t amount_cents,
                       uint32_t first_seed);
uint32_t btfx_files(uint32_t count);
bool btfx_close_month(const char *month_first);
bool btfx_void_statement(uint16_t statement);

bool btfx_replay(uint16_t type, const void *payload, size_t bytes);
void btfx_set_caller(uint32_t person);
uint32_t btfx_bank_line(uint16_t statement, const char *booked, int64_t amount_cents, uint8_t kind, uint32_t seed,
                        const char *name, const char *reference, const char *party);
uint32_t btfx_card_night(uint16_t statement, const char *booked, int64_t amount_cents, const char *night,
                         uint32_t seed);
bool btfx_void_line(uint32_t line, uint8_t reason);
uint32_t btfx_settle(uint32_t line, uint8_t reason);
uint32_t btfx_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount_cents);
uint32_t btfx_cash(const char *night, int32_t cents, uint8_t direction, uint8_t kind, uint8_t category,
                   const char *counterparty);
bool btfx_void_cash(uint32_t entry);
uint32_t btfx_invoice(int32_t gross_cents, uint16_t currency, uint8_t kind, const char *supplier, const char *number,
                      const char *iban);
bool btfx_link(uint32_t invoice, uint8_t paid_by, uint32_t reference);
uint32_t btfx_request(int32_t cents, const char *iban, const char *requested);
bool btfx_cancel_request(uint32_t request);
uint32_t btfx_matches(void);
bool btfx_match_world(void);
#endif
