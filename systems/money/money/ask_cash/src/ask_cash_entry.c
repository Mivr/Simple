#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argnum/argnum.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static const char *const ask_cash_add_names[] = {"direction", "amount",       "counterparty",      "note",
                                                 "date",      "kind",         "category",          "till",
                                                 "replaces_entry_id", "before_count"};

static const args_field ask_cash_replaces_field = {
    .name = "replaces_entry_id", .missing = NULL, .wrong = "replaces_entry_id: give a whole number from 1 to 6144.",
    .bad = NULL, .low = 1, .high = MONEY_ENTRIES_CAP};

static const char ask_cash_amount_rule[] =
    "amount: give euro as a number from 0.01 to 20000 with at most two decimals, for example 45.50.";
static const char ask_cash_counterparty_rule[] =
    "counterparty: give 1 to 32 bytes of text without line breaks (about 16 Cyrillic or 32 Latin letters).";
static const char ask_cash_note_rule[] = "note: give 1 to 768 bytes of text without line breaks.";

static const args_field ask_cash_entry_before = {.name = "before_count", .missing = NULL,
                                                 .wrong = "before_count: give true or false.", .bad = NULL, .low = 0,
                                                 .high = 0};

static void ask_cash_copy_texts(const ask_cash_run *run, uint32_t replaces, ask_cash_draft *draft) {
    core_str_t counterparty = money_ledger_shared_counterparty(run->ledger, replaces);
    core_str_t note = money_ledger_shared_note(run->ledger, replaces);
    if (counterparty.len > MONEY_COUNTERPARTY_MAX) counterparty.len = MONEY_COUNTERPARTY_MAX;
    draft->counterparty = counterparty;
    if (!money_ledger_shared_note_complete(run->ledger, replaces) || note.len > MONEY_NOTE_MAX) return;
    draft->note = note;
}

static void ask_cash_copy_replaced(const ask_cash_run *run, uint32_t replaces, ask_cash_draft *draft) {
    const money_ledger_shared_record *old = money_ledger_shared_entry(run->ledger, replaces);
    draft->request.replaces = replaces;
    draft->request.night = old->night;
    draft->request.direction = old->direction;
    draft->request.amount_cents = old->amount_cents;
    draft->request.kind = old->kind;
    draft->request.category = old->category;
    draft->request.till = old->till;
    draft->has_night = true;
    draft->has_kind = true;
    draft->has_category = true;
    ask_cash_copy_texts(run, replaces, draft);
}

static const char *ask_cash_needed(bool replacing, const char *missing) {
    return replacing ? NULL : missing;
}

static void ask_cash_amount(const ask_cash_run *run, ask_cash_draft *draft, bool replacing) {
    args_field field = {.name = "amount", .missing = ask_cash_needed(replacing, "amount: required."),
                        .wrong = ask_cash_amount_rule, .bad = NULL, .low = 1, .high = MONEY_ENTRY_MAX_CENTS};
    int64_t cents = 0;
    if (argnum_euro_7(run->reader, &field, &cents) == ARGS_GIVEN) draft->request.amount_cents = (int32_t)cents;
}

static void ask_cash_texts(const ask_cash_run *run, ask_cash_draft *draft, bool replacing) {
    args_field counterparty = {.name = "counterparty",
                               .missing = ask_cash_needed(replacing, "counterparty: required."),
                               .wrong = ask_cash_counterparty_rule, .bad = NULL, .low = 1,
                               .high = MONEY_COUNTERPARTY_MAX};
    args_field note = {.name = "note", .missing = ask_cash_needed(replacing, "note: required."),
                       .wrong = ask_cash_note_rule, .bad = NULL, .low = 1, .high = MONEY_NOTE_MAX};
    (void)argtext_printable(run->reader, &counterparty, &draft->counterparty);
    (void)argtext_printable(run->reader, &note, &draft->note);
}

static void ask_cash_direction_needed(const ask_cash_run *run, ask_cash_draft *draft, bool replacing) {
    if (ask_cash_direction(run, &draft->request.direction) != ARGS_ABSENT || replacing) return;
    args_fail(run->reader, "direction: required.");
}

static void ask_cash_fields(const ask_cash_run *run, ask_cash_draft *draft) {
    bool replacing = draft->request.replaces != 0u;
    ask_cash_direction_needed(run, draft, replacing);
    ask_cash_amount(run, draft, replacing);
    ask_cash_texts(run, draft, replacing);
    if (ask_cash_write_date(run, NULL, &draft->request.night) == ARGS_GIVEN) draft->has_night = true;
    if (ask_cash_kind(run, &draft->request.kind) == ARGS_GIVEN) draft->has_kind = true;
    if (ask_cash_category(run, &draft->request.category) == ARGS_GIVEN) draft->has_category = true;
    (void)ask_cash_till_word(run, &draft->request.till);
    ask_cash_flag(run, &ask_cash_entry_before, &draft->before_count);
}

void ask_cash_add(ask_cash_run *run) {
    ask_cash_draft draft;
    uint32_t replaces = 0;
    memset(&draft, 0, sizeof draft);
    (void)ask_cash_keys(run, ask_cash_add_names, 10);
    if (ask_cash_entry_id(run, &ask_cash_replaces_field, &replaces) == ARGS_GIVEN) {
        ask_cash_copy_replaced(run, replaces, &draft);
    }
    ask_cash_fields(run, &draft);
    if (!args_failing(run->reader)) ask_cash_combination(run, &draft);
    if (args_failing(run->reader)) {
        ask_cash_refuse(run);
        return;
    }
    ask_cash_send_add(run, &draft);
}
