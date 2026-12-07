#ifndef SYSTEMS_MONEY_BANK_BANK_ASK_TESTS_BANK_ASK_BENCH_H
#define SYSTEMS_MONEY_BANK_BANK_ASK_TESTS_BANK_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/bank/bank_ask/bank_ask.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_SLOT = 3,
    BENCH_PERSON = 7,
    BENCH_TAIL_MAX = 65472,
    BENCH_BOOK_BYTES = 8192,
    BENCH_HUNDRED = 10000
};

extern const char bench_ice_id[];
extern const char bench_ice_iban[];
extern const char bench_sound_id[];
extern const char bench_sound_iban[];
extern const char bench_other_iban[];

typedef struct bench_book {
    unsigned char bytes[BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
    bool without_state;
} bench_book;

typedef struct bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    int64_t time_us;
} bench_scene;

bool bank_ask_bench_reset(void);
bool bank_ask_bench_preset(void);
evtest_kit *bank_ask_bench_kit(void);
money_bank_bank *bank_ask_bench_bank(void);
money_invoices_slice *bank_ask_bench_invoices(void);
money_ledger_shared_ledger *bank_ask_bench_ledger(void);
wallet_book *bench_wallet(void);
void bench_set_now(int64_t time_us);
int64_t bank_ask_bench_now(void);
int64_t bench_local_us(const char *date, int32_t hour, int32_t minute);
int32_t bank_ask_bench_day(const char *date);

bool bank_ask_bench_payee(const char *account_id, const char *iban, uint8_t flags);
void bank_ask_bench_invoice(uint32_t invoice, const char *iban);
void bench_invoice_of(uint32_t invoice, const char *iban, uint8_t kind, uint8_t flags);
void bench_unread(uint32_t invoice);
void bank_ask_bench_link(uint32_t invoice, uint8_t paid_by, uint32_t reference);
void bank_ask_bench_entry(uint32_t entry, bool voided);
void bank_ask_bench_request(uint32_t request, uint8_t status, int32_t paid_day);
bool bank_ask_bench_account(const char *account_id, uint8_t account[BANK_ID_BYTES]);

call_request bank_ask_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc bank_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes);
evtest_rc bank_ask_bench_ask(uint16_t tool, const char *arguments);
uint32_t bank_ask_bench_outputs(void);
uint16_t bank_ask_bench_output_kind(uint32_t index);
bool bank_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool bank_ask_bench_broken(uint16_t tool, const char *arguments);
bool bench_card_is(uint16_t tool, const char *arguments, const bank_answered_card *answered);
bool bench_requests_is(uint16_t tool, const char *arguments, const bank_answered_requests *answered, const char *text);
bool bench_request_is(const char *arguments, const bank_payreq_request *request, const char *reason);
bool bench_mark_is(const char *arguments, uint32_t request, int32_t paid_day);
bool bench_cancel_is(const char *arguments, uint32_t request);
void bank_ask_bench_direct(const bench_scene *scene, const call_request *call, bench_book *book);

#endif
