#ifndef SYSTEMS_MONEY_BANK_VIEW_CARD_TESTS_VIEW_CARD_BENCH_H
#define SYSTEMS_MONEY_BANK_VIEW_CARD_TESTS_VIEW_CARD_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/bank/view_card/view_card.h"

enum {
    CARD_SYSTEM = 2,
    CARD_UTC_OFFSET = 7200,
    CARD_BOOK_BYTES = 70000,
    CARD_TEXT_BYTES = 4096,
    CARD_TERMINAL = 7001
};

extern const char card_ice_id[];
extern const char card_stools_id[];
extern const char card_ice_iban[];
extern const char card_sound_id[];
extern const char card_sound_iban[];
extern const char card_other_iban[];

typedef struct card_book {
    unsigned char bytes[CARD_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} card_book;

typedef struct card_direct {
    const char *tail;
    uint32_t tail_bytes;
    bool without_scratch;
    bool without_bank;
    bool without_sales;
    bool without_wallet;
    int64_t time_us;
} card_direct;

bool card_open(void);
evtest_kit *card_kit(void);
money_bank_bank *card_bank(void);
money_sales_shared_sales *card_sales(void);
wallet_book *card_wallet(void);
int32_t card_day(const char *date);
int64_t card_local(const char *date, int32_t hour, int32_t minute);
void card_set_now(int64_t utc);
int64_t card_now(void);
const char *card_line(const char *text, size_t index);
size_t card_lines(const char *text);
const char *card_repeat(const char *piece, uint32_t times);

bank_cardpay_sale card_sale_of(uint32_t number, int64_t ins_utc, int32_t amount_cents);
bool card_put_sale(const bank_cardpay_sale *sale);
bool card_sale(uint32_t number, int64_t ins_utc, int32_t amount_cents);
bool card_viva_up_to(int64_t up_to_utc);
money_sales_receipt card_receipt_of(uint32_t receipt, int64_t complete_utc, int32_t card_cents, int32_t tip_cents);
bool card_put_receipt(const money_sales_receipt *receipt);
bool card_receipt(uint32_t receipt, int64_t complete_utc, int32_t card_cents, int32_t tip_cents);
bool card_receipts_up_to(int64_t up_to_utc);
bool card_balance(uint64_t wallet, int64_t amount_cents, uint16_t currency, uint8_t primary);
bool card_put_balance(const bank_wallet_balance *balance);
bool card_payee(const char *account, const char *iban, const char *friendly, const char *name);
bool card_payee_flagged(const char *account, const char *iban, uint8_t flags);
bool card_payee_named(const char *account, uint8_t field, core_str_t text);
bool card_txn(uint32_t seed, int64_t created_utc, int64_t amount_cents, const char *note);
bool card_put_txn(const bank_wallet_txn *txn);
bool card_story_week(void);
bool card_story_list(void);
bool card_story_wallet(void);

bank_answered_card card_answered(uint16_t tool);
bank_answered_card card_night(const char *date);
bank_answered_card card_range(const char *from, const char *until);
bank_answered_card card_wallet_query(bool archived, const char *from, const char *until);

evtest_rc card_deliver(const bank_answered_card *answered, const char *tail, bool stored);
bool card_rendered(core_str_t *text, bool *is_error);
bool card_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error);
const char *card_text(const bank_answered_card *answered, bool *is_error);
bool card_says(const bank_answered_card *answered, const char *expected);
bool card_refuses(const bank_answered_card *answered, const char *tail, const char *expected);
bool card_broken_reply(const bank_answered_card *answered, const char *tail, bool stored);
void card_direct_run(const bank_answered_card *answered, const card_direct *given, card_book *book);
size_t card_text_length(void);
bool card_has_bytes(const void *needle, size_t length);

#endif
