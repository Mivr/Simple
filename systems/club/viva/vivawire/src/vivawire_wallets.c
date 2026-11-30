#include <string.h>

#include "systems/club/viva/vivawire/src/vivawire_internal.h"

enum { BALANCE_WALLET, BALANCE_CURRENCY, BALANCE_PRIMARY, BALANCE_AMOUNT, BALANCE_AVAILABLE, BALANCE_OVERDRAFT, BALANCE_KEYS };

typedef struct {
    wallet_balance_t balance;
    bool wallet_ok;
    bool currency_ok;
    bool amount_ok;
    bool bad;
} viva_balance_row_t;

static const char *const balance_keys[BALANCE_KEYS] = {"WalletId", "CurrencyCode", "IsPrimary",
                                                       "Amount",   "Available",    "Overdraft"};

static bool balance_cents(const viva_reader_t *reader, jpull_kind_t kind, int64_t *cents) {
    int64_t value = 0;
    if (kind != JP_NULL && !viva_value_cents(reader, kind, &value)) return false;
    if (value > WALLET_BALANCE_MAX_CENTS || value < -(int64_t)WALLET_BALANCE_MAX_CENTS) return false;
    *cents = value;
    return true;
}

static void take_primary(viva_balance_row_t *row, jpull_kind_t kind) {
    if (kind == JP_TRUE) row->balance.primary = 1;
    else if (kind != JP_FALSE && kind != JP_NULL) row->bad = true;
}

static viva_take_t balance_field(viva_walk_t *walk, void *row, uint8_t key, jpull_kind_t kind) {
    viva_balance_row_t *entry = row;
    wallet_balance_t *balance = &entry->balance;
    const viva_reader_t *reader = &walk->reader;
    if (key == BALANCE_WALLET) entry->wallet_ok = viva_value_u64(reader, kind, INT64_MAX, &balance->wallet);
    if (key == BALANCE_CURRENCY) entry->currency_ok = viva_value_currency(reader, kind, &balance->currency);
    if (key == BALANCE_PRIMARY) take_primary(entry, kind);
    if (key == BALANCE_AMOUNT) entry->amount_ok = balance_cents(reader, kind, &balance->amount_cents);
    if (key == BALANCE_AVAILABLE && !balance_cents(reader, kind, &balance->available_cents)) entry->bad = true;
    if (key == BALANCE_OVERDRAFT && !balance_cents(reader, kind, &balance->overdraft_cents)) entry->bad = true;
    return VIVA_TAKE_SKIP;
}

static void balance_end(viva_walk_t *walk, void *row, bool repeated) {
    viva_balance_row_t *entry = row;
    if (repeated || entry->bad || !entry->wallet_ok || entry->balance.wallet == 0 || !entry->currency_ok ||
        !entry->amount_ok) {
        viva_count_skip(walk);
        return;
    }
    entry->balance.changed_utc = walk->arg.now_utc;
    if (viva_issue(walk, WALLET_PUT_BALANCE, &entry->balance, sizeof entry->balance)) walk->done.put++;
}

static const viva_rows_t balance_rows = {balance_keys, BALANCE_KEYS, balance_field, balance_end,
                                         sizeof(viva_balance_row_t)};

bool viva_parse_wallets(viva_walk_t *walk) {
    viva_balance_row_t *row = viva_walk_alloc(walk, sizeof *row);
    if (row == NULL || viva_reader_next(&walk->reader) != JP_BEGIN_ARR) return false;
    return viva_walk_array(walk, row, &balance_rows);
}

enum { TXN_ID, TXN_CREATED, TXN_WALLET, TXN_TYPE, TXN_SUBTYPE, TXN_AMOUNT, TXN_TARGET, TXN_USER, TXN_COUNTER, TXN_KEYS };

enum { TXN_TYPE_MAX = 255, TXN_SUBTYPE_MAX = 65535 };

typedef struct {
    wallet_txn_t txn;
    char counter[WALLET_TXN_TEXT_MAX];
    uint8_t counter_len;
    bool id_ok;
    bool created_ok;
    bool wallet_ok;
    bool type_ok;
    bool subtype_ok;
    bool amount_ok;
    bool bad;
} viva_txn_row_t;

static const char *const txn_keys[TXN_KEYS] = {"accountTransactionId", "created", "walletId",
                                               "typeId",               "subTypeId", "amount",
                                               "targetAmount",         "userDescription", "counterPart"};

static void take_txn_text(const viva_reader_t *reader, jpull_kind_t kind, char *out, uint8_t *len) {
    core_str_t text;
    bool cut;
    if (!viva_value_string(reader, kind, &text)) return;
    *len = (uint8_t)viva_clean_copy(text, out, WALLET_TXN_TEXT_MAX, &cut);
}

static void take_txn_numbers(const viva_reader_t *reader, viva_txn_row_t *row, uint8_t key, jpull_kind_t kind) {
    uint64_t value = 0;
    if (key == TXN_WALLET) row->wallet_ok = viva_value_u64(reader, kind, INT64_MAX, &row->txn.wallet);
    if (key == TXN_TYPE && viva_value_u64(reader, kind, TXN_TYPE_MAX, &value)) {
        row->txn.type = (uint8_t)value;
        row->type_ok = true;
    }
    if (key == TXN_SUBTYPE && viva_value_u64(reader, kind, TXN_SUBTYPE_MAX, &value)) {
        row->txn.subtype = (uint16_t)value;
        row->subtype_ok = true;
    }
    if (key == TXN_AMOUNT) row->amount_ok = kind != JP_NULL && balance_cents(reader, kind, &row->txn.amount_cents);
    if (key == TXN_TARGET && !balance_cents(reader, kind, &row->txn.balance_after_cents)) row->bad = true;
}

static viva_take_t txn_field(viva_walk_t *walk, void *row, uint8_t key, jpull_kind_t kind) {
    viva_txn_row_t *entry = row;
    const viva_reader_t *reader = &walk->reader;
    core_str_t text;
    if (key == TXN_ID) entry->id_ok = viva_value_string(reader, kind, &text) && viva_uuid(text, entry->txn.txn_id);
    if (key == TXN_CREATED) {
        entry->created_ok = viva_value_string(reader, kind, &text) && viva_time_utc(text, &entry->txn.created_utc);
    }
    if (key == TXN_USER) take_txn_text(reader, kind, entry->txn.text, &entry->txn.text_len);
    if (key == TXN_COUNTER) take_txn_text(reader, kind, entry->counter, &entry->counter_len);
    take_txn_numbers(reader, entry, key, kind);
    return VIVA_TAKE_SKIP;
}

static bool txn_ok(const viva_txn_row_t *entry, bool repeated) {
    if (repeated || entry->bad || !entry->id_ok || !entry->created_ok || !entry->wallet_ok) return false;
    return entry->txn.wallet != 0 && entry->type_ok && entry->subtype_ok && entry->amount_ok;
}

static void txn_end(viva_walk_t *walk, void *row, bool repeated) {
    viva_txn_row_t *entry = row;
    if (!txn_ok(entry, repeated)) {
        viva_count_skip(walk);
        return;
    }
    if (entry->txn.text_len == 0) {
        memcpy(entry->txn.text, entry->counter, sizeof entry->txn.text);
        entry->txn.text_len = entry->counter_len;
    }
    if (viva_issue(walk, WALLET_PUT_TXN, &entry->txn, sizeof entry->txn)) walk->done.put++;
}

static const viva_rows_t txn_rows = {txn_keys, TXN_KEYS, txn_field, txn_end, sizeof(viva_txn_row_t)};

bool viva_parse_txns(viva_walk_t *walk) {
    viva_txn_row_t *row = viva_walk_alloc(walk, sizeof *row);
    if (row == NULL || viva_reader_next(&walk->reader) != JP_BEGIN_ARR) return false;
    if (!viva_walk_array(walk, row, &txn_rows)) return false;
    if (walk->done.rows < VIVA_TXN_PAGE_ROWS) walk->done.flags |= VIVA_DONE_LIST_COMPLETE;
    return true;
}
