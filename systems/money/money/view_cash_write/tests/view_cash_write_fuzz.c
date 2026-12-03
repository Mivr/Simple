#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/view_cash_write/tests/view_cash_write_bench.h"
#include "systems/money/money/view_cash_write/tests/view_cash_write_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FACT_BYTES = 2048, KIT_EVERY = 16, TAIL_CAP = 1200, EXTREMES = 10, ORDINARY = 8 };

static const int32_t narrow[] = {INT32_MIN, -1, 0, 1, 10956, 10957, 20790, 20793, 20794, 47481, 47482, INT32_MAX};
static const int64_t moments[] = {INT64_MIN, -1, 0, 1, 1767225600, 1774400000, 1782000000, 1796000000, 4102444800};
static const char *const dates[] = {"2026-12-01", "2026-12-03", "2026-12-04", "2026-12-05", "2026-12-06", "2026-03-29",
                                    "2026-10-25", "2000-01-01", "2099-12-31"};

static _Alignas(8) unsigned char fact[FACT_BYTES];
static unsigned char tail[TAIL_CAP];
static cwm_expect want;

static const money_answered_cash_write *current;

static void require(bool holds, const char *what) {
    if (holds) return;
    (void)fprintf(stderr, "mismatch: %s (tool %u outcome %u reason %u subject %u night %d)\n", what,
                  current == NULL ? 0u : (unsigned)current->call.ticket.tool,
                  current == NULL ? 0u : (unsigned)current->outcome, current == NULL ? 0u : (unsigned)current->reason,
                  current == NULL ? 0u : (unsigned)current->subject, current == NULL ? 0 : (int)current->night);
    abort();
}

static uint64_t next_random(uint64_t *state) {
    uint64_t mixed = (*state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

static uint64_t pick_of(uint64_t *state, uint64_t count) {
    return next_random(state) % count;
}

static void fold(const ev_module *module, void *target, uint16_t kind, uint32_t length) {
    const ev_selector *selector = &module->selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = 1000000};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(target, &head, fact);
    }
}

static void fold_at(uint64_t *state, uint16_t kind, uint32_t length) {
    const ev_selector *selector = &money_ledger_shared_module.selectors[0];
    int64_t utc = moments[2 + pick_of(state, 7)];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = utc * 1000000};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(cwb_staged(), &head, fact);
    }
}

static void extreme_entry(uint64_t *state) {
    money_ledger_shared_ledger *ledger = cwb_staged();
    money_ledger_entry_added fixed = {
        .entry = ledger->n_entries + 1u, .night = narrow[pick_of(state, sizeof narrow / sizeof narrow[0])],
        .amount_cents = narrow[pick_of(state, sizeof narrow / sizeof narrow[0])],
        .recorded_by = (uint32_t)pick_of(state, 6), .import_key = (uint32_t)pick_of(state, 3),
        .direction = (uint8_t)pick_of(state, 4), .kind = (uint8_t)pick_of(state, 8), .category = (uint8_t)pick_of(state, 12),
        .till = (uint8_t)pick_of(state, 5), .counterparty_bytes = (uint16_t)pick_of(state, 40),
        .note_bytes = (uint16_t)pick_of(state, 900), .flags = (uint8_t)next_random(state),
        .text_missing = (uint8_t)pick_of(state, 2)};
    memset(fact, 'e', sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fold_at(state, MONEY_LEDGER_ENTRY_ADDED, (uint32_t)sizeof fixed + (uint32_t)pick_of(state, 300));
}

static void extreme_count(uint64_t *state) {
    money_ledger_shared_ledger *ledger = cwb_staged();
    money_ledger_count_recorded fixed = {
        .count = ledger->n_counts + 1u, .night = narrow[pick_of(state, sizeof narrow / sizeof narrow[0])],
        .counted_cents = narrow[pick_of(state, sizeof narrow / sizeof narrow[0])], .recorded_by = (uint32_t)pick_of(state, 6),
        .book_cents = moments[pick_of(state, sizeof moments / sizeof moments[0])], .import_key = (uint32_t)pick_of(state, 3),
        .correction_entry = (uint32_t)pick_of(state, ledger->n_entries + 3u), .coins_cents = narrow[pick_of(state, 12)],
        .note_bytes = (uint16_t)pick_of(state, 900), .flags = (uint8_t)next_random(state), .text_missing = (uint8_t)pick_of(state, 2)};
    for (size_t slot = 0; slot < MONEY_DENOMINATIONS; slot++) fixed.pieces[slot] = (uint16_t)pick_of(state, 10001);
    memset(fact, 'c', sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fold_at(state, MONEY_LEDGER_COUNT_RECORDED, (uint32_t)sizeof fixed + (uint32_t)pick_of(state, 300));
}

static void extreme_void(uint64_t *state) {
    money_ledger_shared_ledger *ledger = cwb_staged();
    money_ledger_entry_voided fixed = {.entry = (uint32_t)pick_of(state, ledger->n_entries + 3u),
                                       .voided_by = (uint32_t)pick_of(state, 6), .number = (uint16_t)(ledger->n_voids + 1u),
                                       .flags = (uint8_t)pick_of(state, 4), .reason_bytes = (uint8_t)pick_of(state, 60)};
    memset(fact, 'v', sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fold_at(state, MONEY_LEDGER_ENTRY_VOIDED, (uint32_t)sizeof fixed + fixed.reason_bytes);
}

static void extreme_sales(uint64_t *state) {
    money_sales_receipt receipt = {.receipt = (uint32_t)next_random(state), .night = 20790,
                                   .complete_utc = moments[pick_of(state, sizeof moments / sizeof moments[0])],
                                   .cash_cents = (int32_t)next_random(state), .reg = (uint8_t)pick_of(state, 4),
                                   .status = (uint8_t)pick_of(state, 4), .kind = (uint8_t)pick_of(state, 3)};
    money_sales_mark mark = {.up_to_utc = moments[pick_of(state, sizeof moments / sizeof moments[0])]};
    memset(fact, 0, sizeof fact);
    if (pick_of(state, 2) == 0u) {
        memcpy(fact, &mark, sizeof mark);
        fold(&money_sales_shared_module, cwb_staged_sales(), MONEY_SALES_TAKEN_UP_TO, sizeof mark);
        return;
    }
    memcpy(fact, &receipt, sizeof receipt);
    fold(&money_sales_shared_module, cwb_staged_sales(), MONEY_SALES_RECEIPT_SET, sizeof receipt);
}

static void stage_extremes(uint64_t *state) {
    for (size_t round = 0; round < EXTREMES; round++) {
        uint64_t choice = pick_of(state, 8);
        if (choice < 3u) extreme_entry(state);
        else if (choice < 5u) extreme_count(state);
        else if (choice < 7u) extreme_void(state);
        else extreme_sales(state);
    }
}

static void ordinary_entry(uint64_t *state) {
    static const char *const texts[] = {NULL, "", "Shop", "Door till", "\xD0\x96\xD0\x96", "POS cash"};
    cwb_entry entry = cwb_plain(dates[pick_of(state, 5)], pick_of(state, 2) == 0u ? LEDGER_SHARED_IN : LEDGER_SHARED_OUT,
                                (int32_t)(1 + pick_of(state, 3000000)));
    entry.person = (uint32_t)(1 + pick_of(state, 5));
    entry.utc = moments[2 + pick_of(state, 7)];
    entry.flags = pick_of(state, 4) == 0u ? LEDGER_SHARED_FLAG_BEFORE_COUNT : 0u;
    entry.text_missing = (uint8_t)(pick_of(state, 6) == 0u);
    entry.counterparty = texts[pick_of(state, 6)];
    entry.note = texts[pick_of(state, 6)];
    if (pick_of(state, 4) == 0u && entry.direction == LEDGER_SHARED_IN) entry.till = (uint8_t)(1 + pick_of(state, 3));
    (void)cwb_stage_entry(&entry);
}

static void stage_void(uint64_t *state, uint32_t entries) {
    uint32_t entry = (uint32_t)(1 + pick_of(state, entries));
    uint32_t person = (uint32_t)pick_of(state, 6);
    (void)cwb_stage_void(entry, person, moments[2 + pick_of(state, 7)], "wrong amount");
}

static void stage_ordinary(uint64_t *state) {
    for (size_t round = 0; round < ORDINARY; round++) {
        uint64_t choice = pick_of(state, 7);
        uint32_t entries = cwb_staged()->n_entries;
        if (choice < 4u) ordinary_entry(state);
        else if (choice < 5u && entries > 0u) stage_void(state, entries);
        else if (choice < 6u) (void)cwb_stage_count(dates[pick_of(state, 5)], (int32_t)pick_of(state, 4000000), pick_of(state, 2) == 0u);
        else extreme_sales(state);
    }
}

static money_ledger_shared_ledger templates[3];
static bool templates_built;

static void build_templates(void) {
    require(cwb_prepare(), "template prepare");
    for (size_t index = 0; index < LEDGER_SHARED_ENTRIES_CAP; index++) {
        cwb_entry entry = cwb_plain("2026-12-02", LEDGER_SHARED_IN, 1);
        (void)cwb_stage_entry(&entry);
    }
    memcpy(&templates[0], cwb_staged(), sizeof templates[0]);
    require(cwb_prepare(), "template prepare");
    for (size_t index = 0; index < LEDGER_SHARED_COUNTS_CAP; index++) (void)cwb_stage_count("2026-12-06", 0, false);
    memcpy(&templates[1], cwb_staged(), sizeof templates[1]);
    require(cwb_prepare(), "template prepare");
    for (size_t index = 0; index < LEDGER_SHARED_VOIDS_CAP + 4u; index++) {
        cwb_entry entry = cwb_plain("2026-12-02", LEDGER_SHARED_IN, 1);
        (void)cwb_stage_entry(&entry);
    }
    for (uint32_t entry = 1; entry <= LEDGER_SHARED_VOIDS_CAP; entry++) (void)cwb_stage_void(entry, 1, moments[3], "x");
    memcpy(&templates[2], cwb_staged(), sizeof templates[2]);
    templates_built = true;
}

static void stage_fill(uint64_t *state) {
    uint64_t choice = pick_of(state, 96);
    if (choice > 2u) return;
    if (!templates_built) build_templates();
    require(cwb_prepare(), "prepare");
    memcpy(cwb_staged(), &templates[choice], sizeof templates[choice]);
}

static void stage_people(uint64_t *state) {
    money_venue_venue *venue = cwb_staged_venue();
    if (pick_of(state, 4) != 0u) return;
    memset(venue->people.person[0].name, 0, sizeof venue->people.person[0].name);
    venue->people.person[1].active = 0;
}

static void stage_all(uint64_t *state) {
    require(cwb_prepare(), "prepare");
    stage_fill(state);
    stage_extremes(state);
    stage_ordinary(state);
    stage_people(state);
}

static uint32_t some_number(uint64_t *state, uint32_t held) {
    uint64_t choice = pick_of(state, 6);
    if (choice == 0u) return 0;
    if (choice == 1u) return UINT32_MAX;
    if (choice == 2u) return held + 1u;
    return (uint32_t)(1 + pick_of(state, held > 0u ? held : 1u));
}

static void make_answer(uint64_t *state, money_answered_cash_write *answered) {
    static const uint8_t outcomes[] = {1, 1, 2, 2, 2, 3, 4, 5, 0, 6};
    const money_ledger_shared_ledger *ledger = cwb_staged();
    uint16_t tool = pick_of(state, 8) == 0u ? (uint16_t)pick_of(state, 14) : (uint16_t)(7 + pick_of(state, 4));
    *answered = cwb_answered(tool, outcomes[pick_of(state, sizeof outcomes)]);
    answered->reason = pick_of(state, 3) == 0u ? (uint8_t)pick_of(state, 20) : (uint8_t)(1 + pick_of(state, 15));
    answered->subject = some_number(state, tool == MONEY_TOOL_RECORD_CASH_COUNT ? ledger->n_counts : ledger->n_entries);
    answered->replaces = some_number(state, ledger->n_entries);
    answered->night = pick_of(state, 3) == 0u ? narrow[pick_of(state, sizeof narrow / sizeof narrow[0])] : cwb_day(dates[pick_of(state, 9)]);
    answered->counted_cents = pick_of(state, 3) == 0u ? narrow[pick_of(state, sizeof narrow / sizeof narrow[0])] : (int32_t)pick_of(state, 3000000);
    answered->flags = pick_of(state, 3) == 0u ? (uint8_t)next_random(state) : (uint8_t)pick_of(state, 4);
}

static uint32_t make_tail(uint64_t *state, money_answered_cash_write *answered) {
    uint32_t length = 0;
    bool texted = answered->outcome == MONEY_WRITE_BAD_ARGUMENTS || answered->outcome == MONEY_WRITE_BROKEN ||
                  answered->outcome == MONEY_WRITE_NOT_BOOKED;
    if (texted && pick_of(state, 8) != 0u) length = (uint32_t)pick_of(state, TAIL_CAP);
    for (uint32_t index = 0; index < length; index++) tail[index] = (uint8_t)next_random(state);
    answered->text_bytes = (uint16_t)length;
    if (pick_of(state, 24) == 0u) answered->text_bytes = (uint16_t)pick_of(state, TAIL_CAP);
    return length;
}

static cwm_input input_of(const money_answered_cash_write *answered, uint32_t length, bool held) {
    cwm_input input = {.answered = answered, .tail = tail, .tail_bytes = length, .ledger = cwb_staged(),
                       .sales = cwb_staged_sales(), .venue = cwb_staged_venue(), .state_held = held};
    return input;
}

static bool moved_follows(core_str_t shown, const cwm_expect *expected) {
    const char *line_end = strchr(shown.ptr + expected->length, '\n');
    if (line_end == NULL) return false;
    return strncmp(line_end + 1, expected->moved, strlen(expected->moved)) == 0;
}

static void same_text(core_str_t shown, bool is_error, const cwm_expect *expected) {
    require(is_error == expected->is_error, "is_error");
    if (expected->whole) {
        require(shown.len == expected->length, "whole length");
        require(expected->length == 0u || memcmp(shown.ptr, expected->text, shown.len) == 0, "whole bytes");
        return;
    }
    require(shown.len >= expected->length, "head length");
    require(memcmp(shown.ptr, expected->text, expected->length) == 0, "head bytes");
    require(strncmp(shown.ptr + expected->length, expected->entry_prefix, strlen(expected->entry_prefix)) == 0, "line prefix");
    require(moved_follows(shown, expected), "counts that moved");
    require(strstr(shown.ptr, expected->balance_line) != NULL, "balance line");
}

static void run_direct(const money_answered_cash_write *answered, uint32_t length, uint64_t *state) {
    uint64_t pick = pick_of(state, 32);
    cwb_direct_spec spec = {.answered = answered, .tail = tail, .tail_bytes = length, .reads = pick == 1u ? 2u : 3u,
                            .with_scratch = pick != 0u, .ledger = cwb_staged(), .sales = cwb_staged_sales(),
                            .venue = cwb_staged_venue()};
    cwm_input input = input_of(answered, length, spec.with_scratch && spec.reads == 3u);
    const cwb_direct_run *run = cwb_direct(&spec);
    core_str_t shown;
    bool is_error = false;
    cwm_reply(&input, &want);
    require(cwb_direct_text(run, &shown, &is_error), "reply rendered");
    same_text(shown, is_error, &want);
}

static void run_kit(const money_answered_cash_write *answered, uint32_t length) {
    core_str_t shown;
    bool is_error = false;
    cwm_input input = input_of(answered, length, true);
    require(cwb_kit_reset() && cwb_publish(), "kit publish");
    if (answered->text_bytes != length) return;
    require(cwb_answer_bytes(answered, tail, length) == EVTEST_OK, "kit deliver");
    require(cwb_rendered(&shown, &is_error), "kit reply");
    cwm_reply(&input, &want);
    same_text(shown, is_error, &want);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint64_t state = 0xCBF29CE484222325u ^ size;
    money_answered_cash_write answered;
    uint32_t length = 0;
    for (size_t index = 0; index < size; index++) state = (state ^ data[index]) * 0x100000001B3u;
    stage_all(&state);
    make_answer(&state, &answered);
    length = make_tail(&state, &answered);
    current = &answered;
    if (pick_of(&state, KIT_EVERY) == 0u) run_kit(&answered, length);
    else run_direct(&answered, length, &state);
    return 0;
}
