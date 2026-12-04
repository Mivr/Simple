#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

enum { BALANCE_WALLET, BALANCE_CURRENCY, BALANCE_PRIMARY, BALANCE_AMOUNT, BALANCE_AVAILABLE, BALANCE_OVERDRAFT, BALANCE_KEYS };

enum { TXN_ID, TXN_CREATED, TXN_WALLET, TXN_TYPE, TXN_SUBTYPE, TXN_AMOUNT, TXN_TARGET, TXN_USER, TXN_COUNTER, TXN_KEYS };

enum { TXN_TYPE_MOST = 255, TXN_SUBTYPE_MOST = 65535 };

static const char *const balance_keys[BALANCE_KEYS] = {"WalletId", "CurrencyCode", "IsPrimary",
                                                       "Amount",   "Available",    "Overdraft"};

static const char *const txn_keys[TXN_KEYS] = {"accountTransactionId", "created",      "walletId",
                                               "typeId",               "subTypeId",    "amount",
                                               "targetAmount",         "userDescription", "counterPart"};

static bool balance_cents(const viva_parse_reader *reader, jpull_kind_t kind, int64_t *cents) {
    int64_t value = 0;
    if (kind != JP_NULL && !viva_parse_value_cents(reader, kind, &value)) return false;
    if (value > BANK_BALANCE_MAX_CENTS || value < -(int64_t)BANK_BALANCE_MAX_CENTS) return false;
    *cents = value;
    return true;
}

static void balance_start(viva_parse_walker *walker) {
    memset(&walker->balance, 0, sizeof walker->balance);
}

static void take_primary(viva_parse_balance_row *row, jpull_kind_t kind) {
    if (kind == JP_TRUE) row->balance.primary = 1;
    else if (kind != JP_FALSE && kind != JP_NULL) row->bad = true;
}

static int balance_field(viva_parse_walker *walker, uint8_t key, jpull_kind_t kind) {
    viva_parse_balance_row *row = &walker->balance;
    bank_wallet_balance *balance = &row->balance;
    const viva_parse_reader *reader = &walker->reader;
    if (key == BALANCE_WALLET) row->wallet_ok = viva_parse_value_u64(reader, kind, INT64_MAX, &balance->wallet);
    if (key == BALANCE_CURRENCY) row->currency_ok = viva_parse_value_currency(reader, kind, &balance->currency);
    if (key == BALANCE_PRIMARY) take_primary(row, kind);
    if (key == BALANCE_AMOUNT) row->amount_ok = balance_cents(reader, kind, &balance->amount_cents);
    if (key == BALANCE_AVAILABLE && !balance_cents(reader, kind, &balance->available_cents)) row->bad = true;
    if (key == BALANCE_OVERDRAFT && !balance_cents(reader, kind, &balance->overdraft_cents)) row->bad = true;
    return VIVA_PARSE_TAKE_SKIP;
}

static void balance_end(viva_parse_walker *walker, bool repeated) {
    viva_parse_balance_row *row = &walker->balance;
    if (repeated || row->bad || !row->wallet_ok || row->balance.wallet == 0 || !row->currency_ok || !row->amount_ok) {
        viva_parse_count_skip(walker);
        return;
    }
    row->balance.changed_utc = walker->arg.now_utc;
    if (viva_parse_emitted(walker, !walker->failed && viva_parse_emit_bank_wallet_put_balance(walker->out, &row->balance))) {
        viva_parse_count_put(walker, 1);
    }
}

static const viva_parse_rows balance_rows = {balance_keys, BALANCE_KEYS, balance_start, balance_field, balance_end};

int viva_parse_wallets(viva_parse_walker *walker) {
    return viva_parse_rows_read(walker, &balance_rows);
}

static void take_txn_text(const viva_parse_reader *reader, jpull_kind_t kind, char *out, uint8_t *length) {
    core_str_t text;
    bool cut;
    if (!viva_parse_value_string(reader, kind, &text)) return;
    *length = (uint8_t)viva_parse_clean_copy(text, out, BANK_TXN_TEXT_MAX, &cut);
}

static void take_txn_numbers(const viva_parse_reader *reader, viva_parse_txn_row *row, uint8_t key, jpull_kind_t kind) {
    uint64_t value = 0;
    if (key == TXN_WALLET) row->wallet_ok = viva_parse_value_u64(reader, kind, INT64_MAX, &row->txn.wallet);
    if (key == TXN_TYPE && viva_parse_value_u64(reader, kind, TXN_TYPE_MOST, &value)) {
        row->txn.type = (uint8_t)value;
        row->type_ok = true;
    }
    if (key == TXN_SUBTYPE && viva_parse_value_u64(reader, kind, TXN_SUBTYPE_MOST, &value)) {
        row->txn.subtype = (uint16_t)value;
        row->subtype_ok = true;
    }
    if (key == TXN_AMOUNT) row->amount_ok = kind != JP_NULL && balance_cents(reader, kind, &row->txn.amount_cents);
    if (key == TXN_TARGET && !balance_cents(reader, kind, &row->txn.balance_after_cents)) row->bad = true;
}

static void txn_start(viva_parse_walker *walker) {
    memset(&walker->txn, 0, sizeof walker->txn);
}

static int txn_field(viva_parse_walker *walker, uint8_t key, jpull_kind_t kind) {
    viva_parse_txn_row *row = &walker->txn;
    const viva_parse_reader *reader = &walker->reader;
    core_str_t text;
    if (key == TXN_ID) row->id_ok = viva_parse_value_string(reader, kind, &text) && viva_parse_uuid(text, row->txn.txn_id);
    if (key == TXN_CREATED) {
        row->created_ok = viva_parse_value_string(reader, kind, &text) && viva_parse_time_utc(text, &row->txn.created_utc);
    }
    if (key == TXN_USER) take_txn_text(reader, kind, row->txn.text, &row->txn.text_len);
    if (key == TXN_COUNTER) take_txn_text(reader, kind, row->counter, &row->counter_len);
    take_txn_numbers(reader, row, key, kind);
    return VIVA_PARSE_TAKE_SKIP;
}

static bool txn_ok(const viva_parse_txn_row *row, bool repeated) {
    if (repeated || row->bad || !row->id_ok || !row->created_ok || !row->wallet_ok) return false;
    return row->txn.wallet != 0 && row->type_ok && row->subtype_ok && row->amount_ok;
}

static void txn_end(viva_parse_walker *walker, bool repeated) {
    viva_parse_txn_row *row = &walker->txn;
    if (!txn_ok(row, repeated)) {
        viva_parse_count_skip(walker);
        return;
    }
    if (row->txn.text_len == 0) {
        memcpy(row->txn.text, row->counter, sizeof row->txn.text);
        row->txn.text_len = row->counter_len;
    }
    if (viva_parse_emitted(walker, !walker->failed && viva_parse_emit_bank_wallet_put_txn(walker->out, &row->txn))) {
        viva_parse_count_put(walker, 1);
    }
}

static const viva_parse_rows txn_rows = {txn_keys, TXN_KEYS, txn_start, txn_field, txn_end};

int viva_parse_txns(viva_parse_walker *walker) {
    int read = viva_parse_rows_read(walker, &txn_rows);
    if (read == VIVA_PARSE_ENDED && walker->done.rows < VIVA_PARSE_TXN_PAGE_ROWS) {
        walker->done.flags |= VIVA_DONE_LIST_COMPLETE;
    }
    return read;
}
