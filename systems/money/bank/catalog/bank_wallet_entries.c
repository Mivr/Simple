#include "systems/money/bank/catalog/bank_catalog.h"

static const ev_field bank_wallet_put_balance_fields[] = {
    {.name = "wallet", .scalar = EV_U64, .offset = offsetof(bank_wallet_balance, wallet), .count = 1},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_balance, amount_cents), .count = 1},
    {.name = "available_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_balance, available_cents), .count = 1},
    {.name = "overdraft_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_balance, overdraft_cents), .count = 1},
    {.name = "changed_utc", .scalar = EV_I64, .offset = offsetof(bank_wallet_balance, changed_utc), .count = 1},
    {.name = "currency", .scalar = EV_U16, .offset = offsetof(bank_wallet_balance, currency), .count = 1},
    {.name = "primary", .scalar = EV_U8, .offset = offsetof(bank_wallet_balance, primary), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_wallet_balance, reserved), .count = 5},
};

static const ev_field bank_wallet_put_beneficiary_fields[] = {
    {.name = "account", .scalar = EV_U8, .offset = offsetof(bank_wallet_beneficiary, account), .count = BANK_ID_BYTES},
    {.name = "prev_account", .scalar = EV_U8, .offset = offsetof(bank_wallet_beneficiary, prev_account), .count = BANK_ID_BYTES},
    {.name = "iban", .scalar = EV_CHAR, .offset = offsetof(bank_wallet_beneficiary, iban), .count = BANK_IBAN_MAX},
    {.name = "iban_len", .scalar = EV_U8, .offset = offsetof(bank_wallet_beneficiary, iban_len), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(bank_wallet_beneficiary, flags), .count = 1},
    {.name = "currency", .scalar = EV_U16, .offset = offsetof(bank_wallet_beneficiary, currency), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_wallet_beneficiary, reserved), .count = 2},
};

static const ev_field bank_wallet_put_beneficiary_name_fields[] = {
    {.name = "account", .scalar = EV_U8, .offset = offsetof(bank_wallet_name, account), .count = BANK_ID_BYTES},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(bank_wallet_name, field), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(bank_wallet_name, flags), .count = 1},
    {.name = "len", .scalar = EV_U8, .offset = offsetof(bank_wallet_name, len), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_wallet_name, reserved), .count = 1},
    {.name = "text", .scalar = EV_CHAR, .offset = offsetof(bank_wallet_name, text), .count = BANK_NAME_MAX},
};

static const ev_field bank_wallet_put_txn_fields[] = {
    {.name = "txn_id", .scalar = EV_U8, .offset = offsetof(bank_wallet_txn, txn_id), .count = BANK_ID_BYTES},
    {.name = "created_utc", .scalar = EV_I64, .offset = offsetof(bank_wallet_txn, created_utc), .count = 1},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_txn, amount_cents), .count = 1},
    {.name = "balance_after_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_txn, balance_after_cents), .count = 1},
    {.name = "wallet", .scalar = EV_U64, .offset = offsetof(bank_wallet_txn, wallet), .count = 1},
    {.name = "subtype", .scalar = EV_U16, .offset = offsetof(bank_wallet_txn, subtype), .count = 1},
    {.name = "type", .scalar = EV_U8, .offset = offsetof(bank_wallet_txn, type), .count = 1},
    {.name = "text_len", .scalar = EV_U8, .offset = offsetof(bank_wallet_txn, text_len), .count = 1},
    {.name = "text", .scalar = EV_CHAR, .offset = offsetof(bank_wallet_txn, text), .count = BANK_TXN_TEXT_MAX},
};

static const ev_field bank_wallet_balance_set_fields[] = {
    {.name = "wallet", .scalar = EV_U64, .offset = offsetof(bank_wallet_balance, wallet), .count = 1},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_balance, amount_cents), .count = 1,
     .bounded = true, .low = -BANK_BALANCE_MAX_CENTS, .high = BANK_BALANCE_MAX_CENTS},
    {.name = "available_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_balance, available_cents), .count = 1,
     .bounded = true, .low = -BANK_BALANCE_MAX_CENTS, .high = BANK_BALANCE_MAX_CENTS},
    {.name = "overdraft_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_balance, overdraft_cents), .count = 1,
     .bounded = true, .low = -BANK_BALANCE_MAX_CENTS, .high = BANK_BALANCE_MAX_CENTS},
    {.name = "changed_utc", .scalar = EV_I64, .offset = offsetof(bank_wallet_balance, changed_utc), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "currency", .scalar = EV_U16, .offset = offsetof(bank_wallet_balance, currency), .count = 1,
     .bounded = true, .low = 1, .high = BANK_CURRENCY_MAX},
    {.name = "primary", .scalar = EV_U8, .offset = offsetof(bank_wallet_balance, primary), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_wallet_balance, reserved), .count = 5},
};

static const ev_field bank_wallet_beneficiary_set_fields[] = {
    {.name = "account", .scalar = EV_U8, .offset = offsetof(bank_wallet_beneficiary, account), .count = BANK_ID_BYTES},
    {.name = "prev_account", .scalar = EV_U8, .offset = offsetof(bank_wallet_beneficiary, prev_account), .count = BANK_ID_BYTES},
    {.name = "iban", .scalar = EV_CHAR, .offset = offsetof(bank_wallet_beneficiary, iban), .count = BANK_IBAN_MAX},
    {.name = "iban_len", .scalar = EV_U8, .offset = offsetof(bank_wallet_beneficiary, iban_len), .count = 1,
     .bounded = true, .low = BANK_IBAN_MIN, .high = BANK_IBAN_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(bank_wallet_beneficiary, flags), .count = 1,
     .bounded = true, .low = 0, .high = BANK_BENEFICIARY_FACT_FLAGS},
    {.name = "currency", .scalar = EV_U16, .offset = offsetof(bank_wallet_beneficiary, currency), .count = 1,
     .bounded = true, .low = 0, .high = BANK_CURRENCY_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_wallet_beneficiary, reserved), .count = 2},
};

static const ev_field bank_wallet_beneficiary_named_fields[] = {
    {.name = "account", .scalar = EV_U8, .offset = offsetof(bank_wallet_name, account), .count = BANK_ID_BYTES},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(bank_wallet_name, field), .count = 1,
     .bounded = true, .low = BANK_NAME_BENEFICIARY, .high = BANK_NAME_FRIENDLY},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(bank_wallet_name, flags), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "len", .scalar = EV_U8, .offset = offsetof(bank_wallet_name, len), .count = 1, .bounded = true, .low = 0, .high = BANK_NAME_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_wallet_name, reserved), .count = 1},
    {.name = "text", .scalar = EV_CHAR, .offset = offsetof(bank_wallet_name, text), .count = BANK_NAME_MAX},
};

static const ev_field bank_wallet_txn_set_fields[] = {
    {.name = "txn_id", .scalar = EV_U8, .offset = offsetof(bank_wallet_txn, txn_id), .count = BANK_ID_BYTES},
    {.name = "created_utc", .scalar = EV_I64, .offset = offsetof(bank_wallet_txn, created_utc), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_txn, amount_cents), .count = 1,
     .bounded = true, .low = -BANK_BALANCE_MAX_CENTS, .high = BANK_BALANCE_MAX_CENTS},
    {.name = "balance_after_cents", .scalar = EV_I64, .offset = offsetof(bank_wallet_txn, balance_after_cents), .count = 1,
     .bounded = true, .low = -BANK_BALANCE_MAX_CENTS, .high = BANK_BALANCE_MAX_CENTS},
    {.name = "wallet", .scalar = EV_U64, .offset = offsetof(bank_wallet_txn, wallet), .count = 1},
    {.name = "subtype", .scalar = EV_U16, .offset = offsetof(bank_wallet_txn, subtype), .count = 1},
    {.name = "type", .scalar = EV_U8, .offset = offsetof(bank_wallet_txn, type), .count = 1},
    {.name = "text_len", .scalar = EV_U8, .offset = offsetof(bank_wallet_txn, text_len), .count = 1,
     .bounded = true, .low = 0, .high = BANK_TXN_TEXT_MAX},
    {.name = "text", .scalar = EV_CHAR, .offset = offsetof(bank_wallet_txn, text), .count = BANK_TXN_TEXT_MAX},
};

static const ev_field bank_wallet_rejected_fields[] = {
    {.name = "record", .scalar = EV_U8, .offset = offsetof(bank_wallet_rejected, record), .count = BANK_ID_BYTES},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(bank_wallet_rejected, command), .count = 1,
     .bounded = true, .low = 1, .high = BANK_WALLET_COMMANDS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(bank_wallet_rejected, reason), .count = 1,
     .bounded = true, .low = 1, .high = BANK_WALLET_REJECT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_wallet_rejected, reserved), .count = 1},
    {.name = "reserved2", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(bank_wallet_rejected, reserved2), .count = 1},
};

const ev_entry bank_wallet_put_balance_entry = {
    .name = "bank.wallet_put_balance", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_wallet_balance),
    .fields = bank_wallet_put_balance_fields,
    .field_count = sizeof bank_wallet_put_balance_fields / sizeof bank_wallet_put_balance_fields[0]};

const ev_entry bank_wallet_put_beneficiary_entry = {
    .name = "bank.wallet_put_beneficiary", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_wallet_beneficiary),
    .fields = bank_wallet_put_beneficiary_fields,
    .field_count = sizeof bank_wallet_put_beneficiary_fields / sizeof bank_wallet_put_beneficiary_fields[0]};

const ev_entry bank_wallet_put_beneficiary_name_entry = {
    .name = "bank.wallet_put_beneficiary_name", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_wallet_name),
    .fields = bank_wallet_put_beneficiary_name_fields,
    .field_count = sizeof bank_wallet_put_beneficiary_name_fields / sizeof bank_wallet_put_beneficiary_name_fields[0]};

const ev_entry bank_wallet_put_txn_entry = {
    .name = "bank.wallet_put_txn", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_wallet_txn),
    .fields = bank_wallet_put_txn_fields,
    .field_count = sizeof bank_wallet_put_txn_fields / sizeof bank_wallet_put_txn_fields[0]};

const ev_entry bank_wallet_balance_set_entry = {
    .name = "bank.wallet_balance_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_wallet_balance),
    .fields = bank_wallet_balance_set_fields,
    .field_count = sizeof bank_wallet_balance_set_fields / sizeof bank_wallet_balance_set_fields[0]};

const ev_entry bank_wallet_beneficiary_set_entry = {
    .name = "bank.wallet_beneficiary_set", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_wallet_beneficiary),
    .fields = bank_wallet_beneficiary_set_fields,
    .field_count = sizeof bank_wallet_beneficiary_set_fields / sizeof bank_wallet_beneficiary_set_fields[0]};

const ev_entry bank_wallet_beneficiary_named_entry = {
    .name = "bank.wallet_beneficiary_named", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_wallet_name),
    .fields = bank_wallet_beneficiary_named_fields,
    .field_count = sizeof bank_wallet_beneficiary_named_fields / sizeof bank_wallet_beneficiary_named_fields[0]};

const ev_entry bank_wallet_txn_set_entry = {
    .name = "bank.wallet_txn_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_wallet_txn),
    .fields = bank_wallet_txn_set_fields,
    .field_count = sizeof bank_wallet_txn_set_fields / sizeof bank_wallet_txn_set_fields[0]};

const ev_entry bank_wallet_rejected_entry = {
    .name = "bank.wallet_rejected", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_wallet_rejected),
    .fields = bank_wallet_rejected_fields,
    .field_count = sizeof bank_wallet_rejected_fields / sizeof bank_wallet_rejected_fields[0]};
