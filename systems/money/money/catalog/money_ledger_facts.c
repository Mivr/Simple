#include "systems/money/money/catalog/money_catalog.h"

static const ev_field money_ledger_entry_added_fields[] = {
    {.name = "entry", .scalar = EV_U32, .offset = offsetof(money_ledger_entry_added, entry), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_ENTRIES_CAP},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_ledger_entry_added, night), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "amount_cents", .scalar = EV_I32, .offset = offsetof(money_ledger_entry_added, amount_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_ENTRY_MAX_CENTS},
    {.name = "recorded_by", .scalar = EV_U32, .offset = offsetof(money_ledger_entry_added, recorded_by), .count = 1},
    {.name = "import_key", .scalar = EV_U32, .offset = offsetof(money_ledger_entry_added, import_key), .count = 1},
    {.name = "replaces", .scalar = EV_U32, .offset = offsetof(money_ledger_entry_added, replaces), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_ENTRIES_CAP},
    {.name = "direction", .scalar = EV_U8, .offset = offsetof(money_ledger_entry_added, direction), .count = 1,
     .bounded = true, .low = MONEY_LEDGER_IN, .high = MONEY_LEDGER_OUT},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(money_ledger_entry_added, kind), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_LEDGER_KINDS},
    {.name = "category", .scalar = EV_U8, .offset = offsetof(money_ledger_entry_added, category), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_LEDGER_CATEGORIES},
    {.name = "till", .scalar = EV_U8, .offset = offsetof(money_ledger_entry_added, till), .count = 1,
     .bounded = true, .low = MONEY_TILL_NONE, .high = MONEY_TILL_BOTH},
    {.name = "counterparty_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(money_ledger_entry_added, counterparty_bytes), .count = 1, .bounded = true, .low = 0,
     .high = MONEY_COUNTERPARTY_MAX},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_ledger_entry_added, note_bytes),
     .count = 1, .bounded = true, .low = 0, .high = MONEY_NOTE_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(money_ledger_entry_added, flags), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_ENTRY_FLAGS_ALL},
    {.name = "text_missing", .scalar = EV_U8, .offset = offsetof(money_ledger_entry_added, text_missing), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_ledger_entry_added, reserved), .count = 6},
};

static const ev_field money_ledger_entry_voided_fields[] = {
    {.name = "entry", .scalar = EV_U32, .offset = offsetof(money_ledger_entry_voided, entry), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_ENTRIES_CAP},
    {.name = "voided_by", .scalar = EV_U32, .offset = offsetof(money_ledger_entry_voided, voided_by), .count = 1},
    {.name = "number", .scalar = EV_U16, .offset = offsetof(money_ledger_entry_voided, number), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_VOIDS_CAP},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(money_ledger_entry_voided, flags), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_VOID_FLAGS_ALL},
    {.name = "reason_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(money_ledger_entry_voided, reason_bytes),
     .count = 1, .bounded = true, .low = 1, .high = MONEY_REASON_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(money_ledger_entry_voided, reserved), .count = 1},
};

static const ev_field money_ledger_count_recorded_fields[] = {
    {.name = "count", .scalar = EV_U32, .offset = offsetof(money_ledger_count_recorded, count), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COUNTS_CAP},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_ledger_count_recorded, night), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "counted_cents", .scalar = EV_I32, .offset = offsetof(money_ledger_count_recorded, counted_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COUNT_MAX_CENTS},
    {.name = "recorded_by", .scalar = EV_U32, .offset = offsetof(money_ledger_count_recorded, recorded_by), .count = 1},
    {.name = "book_cents", .scalar = EV_I64, .offset = offsetof(money_ledger_count_recorded, book_cents), .count = 1},
    {.name = "import_key", .scalar = EV_U32, .offset = offsetof(money_ledger_count_recorded, import_key), .count = 1},
    {.name = "correction_entry", .scalar = EV_U32, .offset = offsetof(money_ledger_count_recorded, correction_entry),
     .count = 1, .bounded = true, .low = 0, .high = MONEY_ENTRIES_CAP},
    {.name = "coins_cents", .scalar = EV_I32, .offset = offsetof(money_ledger_count_recorded, coins_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COUNT_MAX_CENTS},
    {.name = "pieces", .scalar = EV_U16, .offset = offsetof(money_ledger_count_recorded, pieces), .count = MONEY_DENOMINATIONS,
     .bounded = true, .low = 0, .high = MONEY_PIECES_MAX},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_ledger_count_recorded, note_bytes),
     .count = 1, .bounded = true, .low = 0, .high = MONEY_NOTE_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(money_ledger_count_recorded, flags), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COUNT_FLAGS_ALL},
    {.name = "text_missing", .scalar = EV_U8, .offset = offsetof(money_ledger_count_recorded, text_missing), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_ledger_count_recorded, reserved), .count = 6},
};

static const ev_field money_ledger_rejected_fields[] = {
    {.name = "subject", .scalar = EV_U32, .offset = offsetof(money_ledger_rejected, subject), .count = 1},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_ledger_rejected, night), .count = 1},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(money_ledger_rejected, command), .count = 1,
     .bounded = true, .low = MONEY_LEDGER_COMMAND_ADD_ENTRY, .high = MONEY_LEDGER_COMMAND_PUT_IMPORTED_COUNT},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(money_ledger_rejected, reason), .count = 1,
     .bounded = true, .low = MONEY_LEDGER_REJECT_BAD_FIELD, .high = MONEY_LEDGER_REJECT_TEXT_DONE},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(money_ledger_rejected, field), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_LEDGER_TEXT_FIELDS},
    {.name = "import_key", .scalar = EV_U32, .offset = offsetof(money_ledger_rejected, import_key), .count = 1},
};

const ev_entry money_ledger_entry_added_entry = {
    .name = "money.ledger_entry_added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_ledger_entry_added), .fields = money_ledger_entry_added_fields,
    .field_count = sizeof money_ledger_entry_added_fields / sizeof money_ledger_entry_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_ENTRY_TEXT_MAX};

const ev_entry money_ledger_entry_voided_entry = {
    .name = "money.ledger_entry_voided", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_ledger_entry_voided), .fields = money_ledger_entry_voided_fields,
    .field_count = sizeof money_ledger_entry_voided_fields / sizeof money_ledger_entry_voided_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_REASON_MAX};

const ev_entry money_ledger_count_recorded_entry = {
    .name = "money.ledger_count_recorded", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_ledger_count_recorded), .fields = money_ledger_count_recorded_fields,
    .field_count = sizeof money_ledger_count_recorded_fields / sizeof money_ledger_count_recorded_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_NOTE_MAX};

const ev_entry money_ledger_rejected_entry = {
    .name = "money.ledger_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_ledger_rejected),
    .fields = money_ledger_rejected_fields,
    .field_count = sizeof money_ledger_rejected_fields / sizeof money_ledger_rejected_fields[0]};
