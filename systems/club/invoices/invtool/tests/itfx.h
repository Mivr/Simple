#ifndef INVTOOL_TESTS_ITFX_H
#define INVTOOL_TESTS_ITFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/invoices/invtool/invtool.h"

enum { ITFX_ANA = 1, ITFX_BORIS = 2, ITFX_VERA = 3, ITFX_UNKNOWN = 9, ITFX_NO_SLICE = 0xFF, ITFX_TEXT_CAP = 32768 };

extern const char itfx_iban[];
extern const char itfx_iban_other[];

bool itfx_open(int64_t now_utc);
void itfx_set_now(int64_t now_utc);
void itfx_set_caller(uint32_t person);
invtool_ctx_t *itfx_ctx(void);
bool itfx_bind_without(uint8_t slice);

int32_t itfx_day(const char *date);
int64_t itfx_local(const char *date, int32_t hour, int32_t minute);

const char *itfx_call(const char *tool, const char *arguments, bool *is_error);
const char *itfx_ok(const char *tool, const char *arguments);
const char *itfx_error(const char *tool, const char *arguments);
size_t itfx_text_len(void);
const char *itfx_line(const char *text, size_t line);
size_t itfx_lines(const char *text);
bool itfx_starts(const char *text, const char *prefix);

uint32_t itfx_filler(uint32_t seed);
bool itfx_fillers(size_t count);
uint32_t itfx_file(const char *arguments);
uint32_t itfx_invoice(uint32_t seed, const char *eik, const char *issue_date, const char *gross,
                      const char *extra);
bool itfx_bulk_files(size_t count);

uint32_t itfx_cash(int32_t night, int32_t cents, uint8_t direction, uint8_t kind, const char *counterparty);
bool itfx_cash_fillers(size_t count);
bool itfx_void_cash(uint32_t entry);
uint32_t itfx_request(int32_t cents, int32_t due_day);
bool itfx_requests(size_t count);
bool itfx_pay_request(uint32_t request);
bool itfx_cancel_request(uint32_t request);
bool itfx_link(uint32_t invoice, uint8_t paid_by, uint32_t reference);

void itfx_fail_submit(uint32_t nth);
void itfx_forge_rejection(uint16_t command, uint8_t reason);
void itfx_forge_silence(uint16_t command);
void itfx_refuse_part(uint32_t part, uint8_t reason);
uint32_t itfx_submits(void);
size_t itfx_log_size(void);
uint16_t itfx_log_type(size_t position);
#endif
