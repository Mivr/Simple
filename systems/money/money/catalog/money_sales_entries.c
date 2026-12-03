#include "systems/money/money/catalog/money_catalog.h"

static const ev_field money_sales_put_receipt_fields[] = {
    {.name = "receipt", .scalar = EV_U32, .offset = offsetof(money_sales_receipt, receipt), .count = 1},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, night), .count = 1},
    {.name = "complete_utc", .scalar = EV_I64, .offset = offsetof(money_sales_receipt, complete_utc), .count = 1},
    {.name = "cash_cents", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, cash_cents), .count = 1},
    {.name = "card_cents", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, card_cents), .count = 1},
    {.name = "other_cents", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, other_cents), .count = 1},
    {.name = "tip_cents", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, tip_cents), .count = 1},
    {.name = "reg", .scalar = EV_U8, .offset = offsetof(money_sales_receipt, reg), .count = 1},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(money_sales_receipt, status), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(money_sales_receipt, kind), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_sales_receipt, reserved), .count = 5},
};

static const ev_field money_sales_receipt_set_fields[] = {
    {.name = "receipt", .scalar = EV_U32, .offset = offsetof(money_sales_receipt, receipt), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, night), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "complete_utc", .scalar = EV_I64, .offset = offsetof(money_sales_receipt, complete_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "cash_cents", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, cash_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_RECEIPT_MAX_CENTS},
    {.name = "card_cents", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, card_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_RECEIPT_MAX_CENTS},
    {.name = "other_cents", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, other_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_RECEIPT_MAX_CENTS},
    {.name = "tip_cents", .scalar = EV_I32, .offset = offsetof(money_sales_receipt, tip_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_RECEIPT_MAX_CENTS},
    {.name = "reg", .scalar = EV_U8, .offset = offsetof(money_sales_receipt, reg), .count = 1,
     .bounded = true, .low = MONEY_REG_DOOR, .high = MONEY_REG_OTHER},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(money_sales_receipt, status), .count = 1,
     .bounded = true, .low = MONEY_RECEIPT_OPEN, .high = MONEY_RECEIPT_VOID},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(money_sales_receipt, kind), .count = 1,
     .bounded = true, .low = MONEY_RECEIPT_SALE, .high = MONEY_RECEIPT_REFUND},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_sales_receipt, reserved), .count = 5},
};

static const ev_field money_sales_night_totals_fields[] = {
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_sales_night_totals, night), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(money_sales_night_totals, reserved), .count = 1},
    {.name = "bar_cents", .scalar = EV_I64, .offset = offsetof(money_sales_night_totals, bar_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_NIGHT_MAX_CENTS},
    {.name = "door_cents", .scalar = EV_I64, .offset = offsetof(money_sales_night_totals, door_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_NIGHT_MAX_CENTS},
};

static const ev_field money_sales_put_taken_up_to_fields[] = {
    {.name = "up_to_utc", .scalar = EV_I64, .offset = offsetof(money_sales_mark, up_to_utc), .count = 1},
};

static const ev_field money_sales_taken_up_to_fields[] = {
    {.name = "up_to_utc", .scalar = EV_I64, .offset = offsetof(money_sales_mark, up_to_utc), .count = 1,
     .bounded = true, .low = 1, .high = (MONEY_NIGHT_MAX + 1LL) * MONEY_DAY_SECONDS + MONEY_NIGHT_START_UTC_S - 1},
};

static const ev_field money_sales_rejected_fields[] = {
    {.name = "receipt", .scalar = EV_U32, .offset = offsetof(money_sales_rejected, receipt), .count = 1},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_sales_rejected, night), .count = 1},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(money_sales_rejected, command), .count = 1,
     .bounded = true, .low = MONEY_SALES_COMMAND_RECEIPT, .high = MONEY_SALES_COMMAND_TAKEN_UP_TO},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(money_sales_rejected, reason), .count = 1,
     .bounded = true, .low = MONEY_SALES_REJECT_BAD_FIELD, .high = MONEY_SALES_REJECT_FULL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_sales_rejected, reserved), .count = 5},
};

static const ev_field money_sales_night_figures_fields[] = {
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_sales_night_figures, night), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(money_sales_night_figures, source), .count = 1,
     .bounded = true, .low = MONEY_SOURCE_NONE, .high = MONEY_SOURCE_TOTALS},
    {.name = "final", .scalar = EV_U8, .offset = offsetof(money_sales_night_figures, final), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "hours", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(money_sales_night_figures, hours), .count = 1,
     .bounded = true, .low = MONEY_FIGURE_HOURS, .high = MONEY_FIGURE_HOURS},
};

static const ev_field money_sales_hour_fields[] = {
    {.name = "receipts", .scalar = EV_U16, .offset = offsetof(money_sales_hour, receipts), .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(money_sales_hour, reserved), .count = 1},
    {.name = "cents", .scalar = EV_I32, .offset = offsetof(money_sales_hour, cents), .count = 1},
};

const ev_entry money_sales_put_receipt_entry = {
    .name = "money.sales_put_receipt", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_sales_receipt),
    .fields = money_sales_put_receipt_fields,
    .field_count = sizeof money_sales_put_receipt_fields / sizeof money_sales_put_receipt_fields[0]};

const ev_entry money_sales_put_taken_up_to_entry = {
    .name = "money.sales_put_taken_up_to", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_sales_mark),
    .fields = money_sales_put_taken_up_to_fields,
    .field_count = sizeof money_sales_put_taken_up_to_fields / sizeof money_sales_put_taken_up_to_fields[0]};

const ev_entry money_sales_receipt_set_entry = {
    .name = "money.sales_receipt_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_sales_receipt),
    .fields = money_sales_receipt_set_fields,
    .field_count = sizeof money_sales_receipt_set_fields / sizeof money_sales_receipt_set_fields[0]};

const ev_entry money_sales_night_totals_set_entry = {
    .name = "money.sales_night_totals_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_sales_night_totals), .fields = money_sales_night_totals_fields,
    .field_count = sizeof money_sales_night_totals_fields / sizeof money_sales_night_totals_fields[0]};

const ev_entry money_sales_night_totals_dropped_entry = {
    .name = "money.sales_night_totals_dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_sales_night_totals), .fields = money_sales_night_totals_fields,
    .field_count = sizeof money_sales_night_totals_fields / sizeof money_sales_night_totals_fields[0]};

const ev_entry money_sales_taken_up_to_entry = {
    .name = "money.sales_taken_up_to", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_sales_mark),
    .fields = money_sales_taken_up_to_fields,
    .field_count = sizeof money_sales_taken_up_to_fields / sizeof money_sales_taken_up_to_fields[0]};

const ev_entry money_sales_rejected_entry = {
    .name = "money.sales_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_sales_rejected),
    .fields = money_sales_rejected_fields,
    .field_count = sizeof money_sales_rejected_fields / sizeof money_sales_rejected_fields[0]};

const ev_entry money_sales_night_figures_entry = {
    .name = "money.sales_night_figures", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_sales_night_figures), .fields = money_sales_night_figures_fields,
    .field_count = sizeof money_sales_night_figures_fields / sizeof money_sales_night_figures_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = MONEY_FIGURE_HOURS * sizeof(money_sales_hour),
    .tail_record_bytes = sizeof(money_sales_hour), .tail_fields = money_sales_hour_fields,
    .tail_field_count = sizeof money_sales_hour_fields / sizeof money_sales_hour_fields[0]};
