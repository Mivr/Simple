#include "systems/money/bank/catalog/bank_catalog.h"

static const ev_field bank_cardpay_put_sale_fields[] = {
    {.name = "sale_id", .scalar = EV_U8, .offset = offsetof(bank_cardpay_sale, sale_id), .count = BANK_ID_BYTES},
    {.name = "ins_utc", .scalar = EV_I64, .offset = offsetof(bank_cardpay_sale, ins_utc), .count = 1},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(bank_cardpay_sale, night), .count = 1},
    {.name = "amount_cents", .scalar = EV_I32, .offset = offsetof(bank_cardpay_sale, amount_cents), .count = 1},
    {.name = "tip_cents", .scalar = EV_I32, .offset = offsetof(bank_cardpay_sale, tip_cents), .count = 1},
    {.name = "commission_cents", .scalar = EV_I32, .offset = offsetof(bank_cardpay_sale, commission_cents), .count = 1},
    {.name = "terminal", .scalar = EV_U32, .offset = offsetof(bank_cardpay_sale, terminal), .count = 1},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(bank_cardpay_sale, status), .count = 1},
    {.name = "type", .scalar = EV_U8, .offset = offsetof(bank_cardpay_sale, type), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(bank_cardpay_sale, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_cardpay_sale, reserved), .count = 1},
};

static const ev_field bank_cardpay_put_taken_up_to_fields[] = {
    {.name = "up_to_utc", .scalar = EV_I64, .offset = offsetof(bank_cardpay_mark, up_to_utc), .count = 1},
};

static const ev_field bank_cardpay_sale_set_fields[] = {
    {.name = "sale_id", .scalar = EV_U8, .offset = offsetof(bank_cardpay_sale, sale_id), .count = BANK_ID_BYTES},
    {.name = "ins_utc", .scalar = EV_I64, .offset = offsetof(bank_cardpay_sale, ins_utc), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(bank_cardpay_sale, night), .count = 1,
     .bounded = true, .low = BANK_DAY_MIN, .high = BANK_DAY_MAX},
    {.name = "amount_cents", .scalar = EV_I32, .offset = offsetof(bank_cardpay_sale, amount_cents), .count = 1,
     .bounded = true, .low = -BANK_SALE_MAX_CENTS, .high = BANK_SALE_MAX_CENTS},
    {.name = "tip_cents", .scalar = EV_I32, .offset = offsetof(bank_cardpay_sale, tip_cents), .count = 1,
     .bounded = true, .low = 0, .high = BANK_SALE_MAX_CENTS},
    {.name = "commission_cents", .scalar = EV_I32, .offset = offsetof(bank_cardpay_sale, commission_cents), .count = 1,
     .bounded = true, .low = 0, .high = BANK_SALE_MAX_CENTS},
    {.name = "terminal", .scalar = EV_U32, .offset = offsetof(bank_cardpay_sale, terminal), .count = 1},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(bank_cardpay_sale, status), .count = 1,
     .bounded = true, .low = BANK_SALE_FINISHED, .high = BANK_SALE_OTHER},
    {.name = "type", .scalar = EV_U8, .offset = offsetof(bank_cardpay_sale, type), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(bank_cardpay_sale, flags), .count = 1,
     .bounded = true, .low = 0, .high = BANK_SALE_FLAGS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_cardpay_sale, reserved), .count = 1},
};

static const ev_field bank_cardpay_taken_up_to_fields[] = {
    {.name = "up_to_utc", .scalar = EV_I64, .offset = offsetof(bank_cardpay_mark, up_to_utc), .count = 1,
     .bounded = true, .low = 1, .high = (BANK_DAY_MAX + 1LL) * BANK_DAY_SECONDS + BANK_NIGHT_START_UTC_S - 1},
};

static const ev_field bank_cardpay_rejected_fields[] = {
    {.name = "sale", .scalar = EV_U8, .offset = offsetof(bank_cardpay_rejected, sale), .count = BANK_ID_BYTES},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(bank_cardpay_rejected, night), .count = 1},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(bank_cardpay_rejected, command), .count = 1,
     .bounded = true, .low = 1, .high = BANK_CARDPAY_COMMANDS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(bank_cardpay_rejected, reason), .count = 1,
     .bounded = true, .low = 1, .high = BANK_CARDPAY_REJECT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_cardpay_rejected, reserved), .count = 1},
};

const ev_entry bank_cardpay_put_sale_entry = {
    .name = "bank.cardpay_put_sale", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_cardpay_sale),
    .fields = bank_cardpay_put_sale_fields,
    .field_count = sizeof bank_cardpay_put_sale_fields / sizeof bank_cardpay_put_sale_fields[0]};

const ev_entry bank_cardpay_put_taken_up_to_entry = {
    .name = "bank.cardpay_put_taken_up_to", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_cardpay_mark),
    .fields = bank_cardpay_put_taken_up_to_fields,
    .field_count = sizeof bank_cardpay_put_taken_up_to_fields / sizeof bank_cardpay_put_taken_up_to_fields[0]};

const ev_entry bank_cardpay_sale_set_entry = {
    .name = "bank.cardpay_sale_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_cardpay_sale),
    .fields = bank_cardpay_sale_set_fields,
    .field_count = sizeof bank_cardpay_sale_set_fields / sizeof bank_cardpay_sale_set_fields[0]};

const ev_entry bank_cardpay_taken_up_to_entry = {
    .name = "bank.cardpay_taken_up_to", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_cardpay_mark),
    .fields = bank_cardpay_taken_up_to_fields,
    .field_count = sizeof bank_cardpay_taken_up_to_fields / sizeof bank_cardpay_taken_up_to_fields[0]};

const ev_entry bank_cardpay_rejected_entry = {
    .name = "bank.cardpay_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_cardpay_rejected),
    .fields = bank_cardpay_rejected_fields,
    .field_count = sizeof bank_cardpay_rejected_fields / sizeof bank_cardpay_rejected_fields[0]};
