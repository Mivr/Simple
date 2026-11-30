#ifndef WALLET_H
#define WALLET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    WALLET_WALLETS_CAP = 8,
    WALLET_BENEFICIARIES_CAP = 128,
    WALLET_TXNS_CAP = 4096,
    WALLET_IBAN_MIN = 15,
    WALLET_IBAN_MAX = 34,
    WALLET_NAME_MAX = 52,
    WALLET_TXN_TEXT_MAX = 20,
    WALLET_ID_TEXT_MAX = 36,
    WALLET_BALANCE_MAX_CENTS = 2000000000,
    WALLET_GONE_PER_COMMAND = 7,
    WALLET_MAX_EMIT = 8,
    WALLET_TYPE_VERSION = 1,
    WALLET_IDS_AT = 0x08,
    WALLET_SLICE = CLUB_SLICE_BANK + 1
};

enum {
    WALLET_PUT_BALANCE = CLUB_BASE_BANK + CLUB_COMMANDS_AT + WALLET_IDS_AT,
    WALLET_PUT_BENEFICIARY,
    WALLET_PUT_BENEFICIARY_NAME,
    WALLET_PUT_TXN,
    WALLET_BALANCE_SET = CLUB_BASE_BANK + CLUB_FACTS_AT + WALLET_IDS_AT,
    WALLET_BENEFICIARY_SET,
    WALLET_BENEFICIARY_NAMED,
    WALLET_TXN_SET,
    WALLET_REJECTED
};

enum {
    WALLET_BENEFICIARY_ARCHIVED = 1,
    WALLET_BENEFICIARY_GONE = 2,
    WALLET_BENEFICIARY_NAME_CUT = 4,
    WALLET_BENEFICIARY_FRIENDLY_CUT = 8
};

typedef enum { WALLET_NAME_BENEFICIARY = 1, WALLET_NAME_FRIENDLY = 2 } wallet_name_field_t;

enum { WALLET_NAME_FLAG_CUT = 1 };

typedef enum {
    WALLET_REJECT_BAD_FIELD = 1,
    WALLET_REJECT_BAD_IBAN = 2,
    WALLET_REJECT_BAD_AMOUNT = 3,
    WALLET_REJECT_BAD_TIME = 4,
    WALLET_REJECT_UNKNOWN = 5,
    WALLET_REJECT_FULL = 6
} wallet_reject_t;

typedef struct {
    uint64_t wallet;
    int64_t amount_cents;
    int64_t available_cents;
    int64_t overdraft_cents;
    int64_t changed_utc;
    uint16_t currency;
    uint8_t primary;
    uint8_t reserved[5];
} wallet_balance_t;

typedef struct {
    uint8_t account[CLUB_ID_BYTES];
    uint8_t prev_account[CLUB_ID_BYTES];
    char iban[WALLET_IBAN_MAX];
    uint8_t iban_len;
    uint8_t flags;
    uint16_t currency;
    uint8_t reserved[2];
} wallet_beneficiary_t;

typedef struct {
    uint8_t account[CLUB_ID_BYTES];
    uint8_t field;
    uint8_t flags;
    uint8_t len;
    uint8_t reserved;
    char text[WALLET_NAME_MAX];
} wallet_name_t;

typedef struct {
    uint8_t txn_id[CLUB_ID_BYTES];
    int64_t created_utc;
    int64_t amount_cents;
    int64_t balance_after_cents;
    uint64_t wallet;
    uint16_t subtype;
    uint8_t type;
    uint8_t text_len;
    char text[WALLET_TXN_TEXT_MAX];
} wallet_txn_t;

typedef struct {
    uint8_t record[CLUB_ID_BYTES];
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t reserved2;
} wallet_rejected_t;

_Static_assert(sizeof(wallet_balance_t) == 48, "WALLET_PUT_BALANCE / WALLET_BALANCE_SET payload is 48 bytes");
_Static_assert(offsetof(wallet_balance_t, changed_utc) == 32, "wallet_balance_t has no implicit padding");
_Static_assert(offsetof(wallet_balance_t, currency) == 40, "wallet_balance_t has no implicit padding");
_Static_assert(offsetof(wallet_balance_t, primary) == 42, "wallet_balance_t has no implicit padding");
_Static_assert(sizeof(wallet_beneficiary_t) == 72, "beneficiary payloads are 72 bytes");
_Static_assert(offsetof(wallet_beneficiary_t, prev_account) == 16, "wallet_beneficiary_t has no implicit padding");
_Static_assert(offsetof(wallet_beneficiary_t, iban) == 32, "wallet_beneficiary_t has no implicit padding");
_Static_assert(offsetof(wallet_beneficiary_t, iban_len) == 66, "wallet_beneficiary_t has no implicit padding");
_Static_assert(offsetof(wallet_beneficiary_t, flags) == 67, "wallet_beneficiary_t has no implicit padding");
_Static_assert(offsetof(wallet_beneficiary_t, currency) == 68, "wallet_beneficiary_t has no implicit padding");
_Static_assert(sizeof(wallet_name_t) == 72, "name payloads are 72 bytes");
_Static_assert(offsetof(wallet_name_t, text) == 20, "wallet_name_t has no implicit padding");
_Static_assert(sizeof(wallet_txn_t) == 72, "transaction payloads are 72 bytes");
_Static_assert(offsetof(wallet_txn_t, created_utc) == 16, "wallet_txn_t has no implicit padding");
_Static_assert(offsetof(wallet_txn_t, wallet) == 40, "wallet_txn_t has no implicit padding");
_Static_assert(offsetof(wallet_txn_t, subtype) == 48, "wallet_txn_t has no implicit padding");
_Static_assert(offsetof(wallet_txn_t, text) == 52, "wallet_txn_t has no implicit padding");
_Static_assert(sizeof(wallet_rejected_t) == 24, "WALLET_REJECTED payload is 24 bytes");
_Static_assert(offsetof(wallet_rejected_t, command) == 16, "wallet_rejected_t has no implicit padding");
_Static_assert(offsetof(wallet_rejected_t, reason) == 18, "wallet_rejected_t has no implicit padding");

typedef struct {
    uint8_t account[CLUB_ID_BYTES];
    char iban[WALLET_IBAN_MAX];
    uint8_t iban_len;
    uint8_t flags;
    uint16_t currency;
    uint8_t name_len;
    uint8_t friendly_len;
    char name[WALLET_NAME_MAX];
    char friendly[WALLET_NAME_MAX];
    uint8_t reserved[4];
} wallet_payee_t;

typedef struct {
    wallet_balance_t wallets[WALLET_WALLETS_CAP];
    wallet_payee_t payees[WALLET_BENEFICIARIES_CAP];
    wallet_txn_t txns[WALLET_TXNS_CAP];
    int64_t newest_txn_utc;
    uint32_t n_wallets;
    uint32_t n_payees;
    uint32_t n_txns;
    uint32_t txn_next;
    uint32_t n_rejected;
    uint32_t reserved;
} wallet_slice_t;

_Static_assert(sizeof(wallet_payee_t) == 164, "wallet_payee_t is 164 bytes");
_Static_assert(offsetof(wallet_payee_t, currency) == 52, "wallet_payee_t has no implicit padding");
_Static_assert(offsetof(wallet_payee_t, name) == 56, "wallet_payee_t has no implicit padding");
_Static_assert(offsetof(wallet_payee_t, reserved) == 160, "wallet_payee_t has no implicit padding");
_Static_assert(offsetof(wallet_slice_t, payees) == 384, "wallet_slice_t has no implicit padding");
_Static_assert(offsetof(wallet_slice_t, txns) == 21376, "wallet_slice_t has no implicit padding");
_Static_assert(offsetof(wallet_slice_t, newest_txn_utc) == 316288, "wallet_slice_t has no implicit padding");
_Static_assert(sizeof(wallet_slice_t) == 316320, "the wallet slice is 316,320 bytes");

extern const ev_type_t wallet_types[];
extern const size_t wallet_n_types;
extern const club_module_t wallet_module;

void wallet_fold(void *slice, const ev_t *event);
void wallet_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

bool wallet_iban_ok(core_str_t iban);
bool wallet_id_from_text(core_str_t text, uint8_t account[CLUB_ID_BYTES]);
size_t wallet_id_to_text(const uint8_t account[CLUB_ID_BYTES], char *text, size_t cap);

size_t wallet_balances(const wallet_slice_t *wallet, const wallet_balance_t **out, size_t cap);
const wallet_balance_t *wallet_primary(const wallet_slice_t *wallet, uint16_t currency);
const wallet_payee_t *wallet_payee(const wallet_slice_t *wallet, const uint8_t account[CLUB_ID_BYTES]);
const wallet_payee_t *wallet_payee_by_iban(const wallet_slice_t *wallet, core_str_t iban);
size_t wallet_payees(const wallet_slice_t *wallet, bool with_archived, const wallet_payee_t **out, size_t cap);
core_str_t wallet_payee_name(const wallet_payee_t *payee);
core_str_t wallet_payee_friendly(const wallet_payee_t *payee);
core_str_t wallet_payee_iban(const wallet_payee_t *payee);

uint32_t wallet_txn_count(const wallet_slice_t *wallet);
int64_t wallet_newest_txn_utc(const wallet_slice_t *wallet);
size_t wallet_txns_between(const wallet_slice_t *wallet, int64_t from_utc, int64_t to_utc, const wallet_txn_t **out,
                           size_t cap);
#endif
