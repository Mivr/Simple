#ifndef TOOLS_CONVERT_MONEY_SRC_MONEY_CONVERT_INTERNAL_H
#define TOOLS_CONVERT_MONEY_SRC_MONEY_CONVERT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "tools/convert/money/money_convert.h"
#include "tools/convert/money/old/old_bank.h"
#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/old/old_pos.h"

enum { MONEY_CONVERT_OLD_VERSION = 1, MONEY_CONVERT_NO_COMMAND = 0xFFFF };

typedef struct money_convert_row {
    uint16_t old_type;
    uint16_t old_bytes;
    uint16_t copy_kind;
    uint16_t command_at;
    uint16_t first_command;
    uint16_t commands;
} money_convert_row;

typedef struct money_convert_out {
    uint16_t kind;
    uint32_t bytes;
    convert_time time;
    int64_t when;
    uint32_t text_bytes;
} money_convert_out;

_Static_assert(sizeof(money_convert) % 8u == 0, "the context keeps its alignment");
_Static_assert(MONEY_CONVERT_TEXT_BYTES >= BANK_REASON_MAX, "a reason fits a stage");
_Static_assert(MONEY_CONVERT_PAYLOAD_BYTES >= MONEY_FIGURES_BYTES + MONEY_FIGURE_HOURS * MONEY_HOUR_BYTES,
               "the night figures fit the payload");
_Static_assert(MONEY_CONVERT_PAYLOAD_BYTES >= MONEY_ENTRY_ADDED_BYTES + MONEY_COUNTERPARTY_MAX + MONEY_NOTE_MAX,
               "an entry with its texts fits the payload");

const money_convert_row *money_convert_row_of(uint16_t type);
convert_rc money_convert_one(money_convert *money, const convert_old *record, convert *frame);

bool money_convert_zero(const unsigned char *bytes, uint32_t count);
convert_rc money_convert_stop(convert *frame, uint16_t kind, const char *field, uint64_t value);
convert_rc money_convert_emit(money_convert *money, convert *frame, const money_convert_out *out);
convert_rc money_convert_rules(money_convert *money, convert *frame, uint16_t kind, uint32_t bytes);

convert_rc money_convert_rejected(money_convert *money, const convert_old *record, convert *frame);
convert_rc money_convert_forecast(money_convert *money, const convert_old *record, convert *frame);
convert_rc money_convert_ledger(money_convert *money, const convert_old *record, convert *frame);
convert_rc money_convert_payreq(money_convert *money, const convert_old *record, convert *frame);

bool money_convert_part_of(const convert_old *record, textparts_part_t *part, uint32_t *owner);
void money_convert_stage_open(money_convert_stage *stage, uint32_t owner, uint8_t field, uint16_t capacity);
bool money_convert_stage_owns(const money_convert_stage *stage, uint32_t owner, uint8_t field);
convert_rc money_convert_stage_apply(money_convert_stage *stage, const textparts_part_t *part, convert *frame, uint16_t kind);
bool money_convert_stage_complete(const money_convert_stage *stage);
bool money_convert_stage_repeats(const money_convert_stage *stage, const textparts_part_t *part);

bool money_convert_keeps(const money_convert *money, const convert_old *record);
convert_rc money_convert_take(money_convert *money, const convert_old *record, convert *frame);
convert_rc money_convert_flush(money_convert *money, convert *frame);
void money_convert_keep_held(money_convert *money, const convert_old *record, money_convert_held held);
convert_rc money_convert_write_entry(money_convert *money, convert *frame);
convert_rc money_convert_write_count(money_convert *money, convert *frame);
convert_rc money_convert_write_request(money_convert *money, convert *frame);

convert_rc money_convert_figures(void *context, const evreplay *replay, convert *frame);

#endif
