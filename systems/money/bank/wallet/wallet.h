#ifndef SYSTEMS_MONEY_BANK_WALLET_WALLET_H
#define SYSTEMS_MONEY_BANK_WALLET_WALLET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/bank/catalog/bank_catalog.h"

enum {
    WALLET_WALLETS_CAP = 8,
    WALLET_PAYEES_CAP = 128,
    WALLET_TXNS_CAP = 4096,
    WALLET_GONE_PER_PUT = 7,
    WALLET_PUT_EMITS_MAX = 8,
    WALLET_ID_TEXT_MAX = 36,
    WALLET_PAYEE_BYTES = 164,
    WALLET_BOOK_BYTES = 316320
};

typedef struct wallet_payee {
    uint8_t account[BANK_ID_BYTES];
    char iban[BANK_IBAN_MAX];
    uint8_t iban_len;
    uint8_t flags;
    uint16_t currency;
    uint8_t name_len;
    uint8_t friendly_len;
    char name[BANK_NAME_MAX];
    char friendly[BANK_NAME_MAX];
    uint8_t reserved[4];
} wallet_payee;

typedef struct wallet_book {
    bank_wallet_balance wallets[WALLET_WALLETS_CAP];
    wallet_payee payees[WALLET_PAYEES_CAP];
    bank_wallet_txn txns[WALLET_TXNS_CAP];
    int64_t newest_txn_utc;
    uint32_t n_wallets;
    uint32_t n_payees;
    uint32_t n_txns;
    uint32_t txn_next;
    uint32_t n_rejected;
    uint32_t reserved;
} wallet_book;

typedef struct wallet_state {
    wallet_book book;
} wallet_state;

typedef struct wallet_range {
    int64_t from_utc;
    int64_t to_utc;
} wallet_range;

_Static_assert(sizeof(wallet_payee) == WALLET_PAYEE_BYTES, "wallet_payee is 164 bytes");
_Static_assert(offsetof(wallet_payee, currency) == 52, "wallet_payee has no implicit padding");
_Static_assert(offsetof(wallet_payee, name) == 56, "wallet_payee has no implicit padding");
_Static_assert(offsetof(wallet_payee, reserved) == 160, "wallet_payee has no implicit padding");
_Static_assert(offsetof(wallet_book, payees) == 384, "wallet_book has no implicit padding");
_Static_assert(offsetof(wallet_book, txns) == 21376, "wallet_book has no implicit padding");
_Static_assert(offsetof(wallet_book, newest_txn_utc) == 316288, "wallet_book has no implicit padding");
_Static_assert(sizeof(wallet_book) == WALLET_BOOK_BYTES, "the wallet book is 316,320 bytes");
_Static_assert(sizeof(wallet_state) == WALLET_BOOK_BYTES, "the module state is the book");
_Static_assert(sizeof(wallet_range) == 16, "wallet_range has no implicit padding");

extern const ev_module wallet_module;

size_t wallet_balances(const wallet_book *book, const bank_wallet_balance **out, size_t cap);
const bank_wallet_balance *wallet_primary(const wallet_book *book, uint16_t currency);
const wallet_payee *wallet_payee_find(const wallet_book *book, const uint8_t account[BANK_ID_BYTES]);
const wallet_payee *wallet_payee_by_iban(const wallet_book *book, core_str_t iban);
size_t wallet_payees(const wallet_book *book, bool with_archived, const wallet_payee **out, size_t cap);
core_str_t wallet_payee_name(const wallet_payee *payee);
core_str_t wallet_payee_friendly(const wallet_payee *payee);
core_str_t wallet_payee_iban(const wallet_payee *payee);

uint32_t wallet_txn_count(const wallet_book *book);
int64_t wallet_newest_txn_utc(const wallet_book *book);
size_t wallet_txns_between(const wallet_book *book, const wallet_range *range, const bank_wallet_txn **out, size_t cap);

bool wallet_id_from_text(core_str_t text, uint8_t account[BANK_ID_BYTES]);
size_t wallet_id_to_text(const uint8_t account[BANK_ID_BYTES], char *text, size_t cap);

#endif
