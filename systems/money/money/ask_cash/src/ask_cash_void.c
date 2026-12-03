#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argtext/argtext.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static const char *const ask_cash_void_names[] = {"entry_id", "reason", "before_count"};

static const args_field ask_cash_entry_field = {.name = "entry_id", .missing = "entry_id: required.",
                                                .wrong = "entry_id: give a whole number from 1 to 6144.", .bad = NULL,
                                                .low = 1, .high = MONEY_ENTRIES_CAP};

static const args_field ask_cash_reason_field = {
    .name = "reason", .missing = "reason: required.",
    .wrong = "reason: give 1 to 52 bytes of text without line breaks (about 26 Cyrillic or 52 Latin letters).",
    .bad = NULL, .low = 1, .high = MONEY_REASON_MAX};

static const args_field ask_cash_void_before = {.name = "before_count", .missing = NULL,
                                                .wrong = "before_count: give true or false.", .bad = NULL, .low = 0,
                                                .high = 0};

void ask_cash_void(ask_cash_run *run) {
    money_ledger_void request = {.entry = 0};
    core_str_t reason = {NULL, 0};
    bool before_count = false;
    (void)ask_cash_keys(run, ask_cash_void_names, 3);
    (void)ask_cash_entry_id(run, &ask_cash_entry_field, &request.entry);
    (void)argtext_printable(run->reader, &ask_cash_reason_field, &reason);
    ask_cash_flag(run, &ask_cash_void_before, &before_count);
    if (args_failing(run->reader)) {
        ask_cash_refuse(run);
        return;
    }
    request.flags = before_count ? LEDGER_SHARED_FLAG_BEFORE_COUNT : 0u;
    ask_cash_send_void(run, &request, reason);
}
