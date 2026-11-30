#ifndef BANKTOOL_TESTS_BKFX_H
#define BANKTOOL_TESTS_BKFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/bank/banktool/banktool.h"

enum { BKFX_ANA = 1, BKFX_BORIS = 2, BKFX_VERA = 3, BKFX_NO_SLICE = 0xFF, BKFX_TERMINAL = 7001 };

extern const char bkfx_ice_id[];
extern const char bkfx_ice_iban[];
extern const char bkfx_sound_id[];
extern const char bkfx_sound_iban[];
extern const char bkfx_other_iban[];

bool bkfx_open(int64_t now_utc);
int64_t bkfx_now(void);
bool bkfx_submit(uint16_t type, const void *payload, size_t bytes);
bool bkfx_command(uint16_t type, const void *payload, size_t bytes, uint16_t expected);
bool bkfx_replay(uint16_t type, const void *payload, size_t bytes);
void bkfx_world_reset(void);
void bkfx_set_now(int64_t now_utc);
void bkfx_set_caller(uint32_t person);
bool bkfx_bind_without(uint8_t slice);
bool bkfx_rebind(void);

int32_t bkfx_day(const char *date);
int64_t bkfx_local(const char *date, int32_t hour, int32_t minute);

cardpay_sale_t bkfx_sale_of(uint32_t seed, int64_t ins_utc, int32_t amount_cents);
bool bkfx_put_sale(const cardpay_sale_t *sale);
bool bkfx_sale(uint32_t seed, int64_t ins_utc, int32_t amount_cents);
bool bkfx_viva_up_to(int64_t up_to_utc);
sales_receipt_t bkfx_receipt_of(uint32_t receipt, int64_t complete_utc, int32_t card_cents, int32_t tip_cents);
bool bkfx_put_receipt(const sales_receipt_t *receipt);
bool bkfx_receipt(uint32_t receipt, int64_t complete_utc, int32_t card_cents, int32_t tip_cents);
bool bkfx_receipts_up_to(int64_t up_to_utc);

bool bkfx_put_balance(const wallet_balance_t *balance);
bool bkfx_balance(uint64_t wallet, int64_t amount_cents, uint16_t currency, uint8_t primary, int64_t changed_utc);
bool bkfx_payee(const char *account, const char *iban, const char *friendly, const char *name, bool archived);
bool bkfx_payees_end(const char *last_kept);
bool bkfx_txn(uint32_t seed, int64_t created_utc, int64_t amount_cents, const char *note);

uint32_t bkfx_unread_invoice(uint32_t seed);
uint32_t bkfx_invoice_of(uint32_t seed, int32_t gross_cents, const char *iban, uint8_t kind, uint8_t flags);
uint32_t bkfx_invoice(uint32_t seed, int32_t gross_cents, const char *iban);
bool bkfx_link(uint32_t invoice, uint8_t paid_by, uint32_t reference);
bool bkfx_replay_elsewhere(uint32_t invoice);
uint32_t bkfx_cash_out(int32_t night, int32_t amount_cents);
bool bkfx_void_cash(uint32_t entry);
uint32_t bkfx_invoice_count(void);

const char *bkfx_call(const char *tool, const char *arguments, bool *is_error);
const char *bkfx_ok(const char *tool, const char *arguments);
const char *bkfx_error(const char *tool, const char *arguments);
size_t bkfx_text_len(void);
const char *bkfx_line(const char *text, size_t line);
size_t bkfx_lines(const char *text);

void bkfx_fail_submit(uint32_t nth);
void bkfx_forge_rejection(uint16_t command, uint8_t reason);
void bkfx_forge_silence(uint16_t command);
uint32_t bkfx_submits(void);
uint16_t bkfx_submitted(size_t position);
banktool_ctx_t *bkfx_ctx(void);
const void *bkfx_slice(uint8_t slice);
#endif
