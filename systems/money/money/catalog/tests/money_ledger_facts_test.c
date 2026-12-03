#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { PAYLOAD_CAP = MONEY_ENTRY_ADDED_BYTES + MONEY_ENTRY_TEXT_MAX + 16 };

static unsigned char payload[PAYLOAD_CAP];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static money_ledger_entry_added good_entry(void) {
    return (money_ledger_entry_added){.entry = 1, .night = MONEY_NIGHT_MIN, .amount_cents = 0,
                                      .direction = MONEY_LEDGER_IN, .kind = 1, .category = 1};
}

static money_ledger_count_recorded good_count(void) {
    return (money_ledger_count_recorded){.count = 1, .night = MONEY_NIGHT_MIN, .book_cents = INT64_MIN};
}

static evcat_validity judge_entry(money_ledger_entry_added record) {
    return judge(&money_ledger_entry_added_entry, &record, sizeof record, sizeof record);
}

static evcat_validity judge_count(money_ledger_count_recorded record) {
    return judge(&money_ledger_count_recorded_entry, &record, sizeof record, sizeof record);
}

static void t_entry_added_edges_are_valid_with_a_full_text(ctest_t *test) {
    money_ledger_entry_added record = good_entry();
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_VALID);
    record = (money_ledger_entry_added){.entry = MONEY_ENTRIES_CAP, .night = MONEY_NIGHT_MAX,
                                        .amount_cents = MONEY_ENTRY_MAX_CENTS, .recorded_by = UINT32_MAX,
                                        .import_key = UINT32_MAX, .replaces = MONEY_ENTRIES_CAP,
                                        .direction = MONEY_LEDGER_OUT, .kind = MONEY_LEDGER_KINDS,
                                        .category = MONEY_LEDGER_CATEGORIES, .till = MONEY_TILL_BOTH,
                                        .counterparty_bytes = MONEY_COUNTERPARTY_MAX, .note_bytes = MONEY_NOTE_MAX,
                                        .flags = MONEY_ENTRY_FLAGS_ALL, .text_missing = 1};
    CHECK_EQ_I64(test, judge(&money_ledger_entry_added_entry, &record, sizeof record, sizeof record + 800), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&money_ledger_entry_added_entry, &record, sizeof record, sizeof record + 799),
                 EVCAT_TAIL_MISMATCH);
    record.reserved[5] = 1;
    CHECK_EQ_I64(test, judge(&money_ledger_entry_added_entry, &record, sizeof record, sizeof record + 800),
                 EVCAT_NOT_ZERO);
}

static void t_entry_added_one_past_each_range_is_refused(ctest_t *test) {
    money_ledger_entry_added record = good_entry();
    record.entry = 0;
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_OUT_OF_RANGE);
    record = good_entry();
    record.amount_cents = -1;
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_OUT_OF_RANGE);
    record.amount_cents = MONEY_ENTRY_MAX_CENTS + 1;
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_OUT_OF_RANGE);
    record = good_entry();
    record.replaces = MONEY_ENTRIES_CAP + 1;
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_OUT_OF_RANGE);
    record = good_entry();
    record.direction = 0;
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_OUT_OF_RANGE);
    record = good_entry();
    record.category = MONEY_LEDGER_CATEGORIES + 1;
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_OUT_OF_RANGE);
    record = good_entry();
    record.till = MONEY_TILL_BOTH + 1;
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_OUT_OF_RANGE);
    record = good_entry();
    record.flags = MONEY_ENTRY_FLAGS_ALL + 1;
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_OUT_OF_RANGE);
    record = good_entry();
    record.text_missing = 2;
    CHECK_EQ_I64(test, judge_entry(record), EVCAT_OUT_OF_RANGE);
}

static void t_entry_voided_carries_a_reason_of_one_to_52_bytes(ctest_t *test) {
    money_ledger_entry_voided record = {.entry = MONEY_ENTRIES_CAP, .voided_by = 1, .number = MONEY_VOIDS_CAP,
                                        .flags = MONEY_VOID_FLAGS_ALL, .reason_bytes = MONEY_REASON_MAX};
    const ev_entry *entry = &money_ledger_entry_voided_entry;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 52), EVCAT_VALID);
    record.reason_bytes = 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 1), EVCAT_VALID);
    record.reason_bytes = 0;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.reason_bytes = 1;
    record.number = 0;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 1), EVCAT_OUT_OF_RANGE);
    record.number = 1;
    record.flags = MONEY_VOID_FLAGS_ALL + 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 1), EVCAT_OUT_OF_RANGE);
    record.flags = 0;
    record.reserved = 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 1), EVCAT_NOT_ZERO);
    for (uint16_t index = 0; index < entry->field_count; index++) CHECK(test, strcmp(entry->fields[index].name, "voided_utc") != 0);
}

static void t_count_recorded_edges_and_one_past(ctest_t *test) {
    money_ledger_count_recorded record = good_count();
    CHECK_EQ_I64(test, judge_count(record), EVCAT_VALID);
    record.count = MONEY_COUNTS_CAP;
    record.counted_cents = MONEY_COUNT_MAX_CENTS;
    record.coins_cents = MONEY_COUNT_MAX_CENTS;
    record.correction_entry = MONEY_ENTRIES_CAP;
    record.flags = MONEY_COUNT_FLAGS_ALL;
    for (size_t index = 0; index < MONEY_DENOMINATIONS; index++) record.pieces[index] = MONEY_PIECES_MAX;
    CHECK_EQ_I64(test, judge_count(record), EVCAT_VALID);
    record.pieces[MONEY_DENOMINATIONS - 1] = MONEY_PIECES_MAX + 1;
    CHECK_EQ_I64(test, judge_count(record), EVCAT_OUT_OF_RANGE);
    record = good_count();
    record.count = MONEY_COUNTS_CAP + 1;
    CHECK_EQ_I64(test, judge_count(record), EVCAT_OUT_OF_RANGE);
    record = good_count();
    record.counted_cents = -1;
    CHECK_EQ_I64(test, judge_count(record), EVCAT_OUT_OF_RANGE);
    record = good_count();
    record.correction_entry = MONEY_ENTRIES_CAP + 1;
    CHECK_EQ_I64(test, judge_count(record), EVCAT_OUT_OF_RANGE);
    record = good_count();
    record.note_bytes = MONEY_NOTE_MAX;
    CHECK_EQ_I64(test, judge(&money_ledger_count_recorded_entry, &record, sizeof record, sizeof record + 768), EVCAT_VALID);
}

static void t_ledger_rejected_keeps_the_old_commands_and_reasons(ctest_t *test) {
    money_ledger_rejected record = {.subject = UINT32_MAX, .night = INT32_MIN,
                                    .command = MONEY_LEDGER_COMMAND_PUT_IMPORTED_COUNT,
                                    .reason = MONEY_LEDGER_REJECT_TEXT_DONE, .field = MONEY_LEDGER_TEXT_FIELDS};
    CHECK_EQ_I64(test, judge(&money_ledger_rejected_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.field = MONEY_LEDGER_TEXT_FIELDS + 1;
    CHECK_EQ_I64(test, judge(&money_ledger_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.field = 0;
    record.reason = MONEY_LEDGER_REJECT_TEXT_DONE + 1;
    CHECK_EQ_I64(test, judge(&money_ledger_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.reason = MONEY_LEDGER_REJECT_BAD_FIELD;
    record.command = 0;
    CHECK_EQ_I64(test, judge(&money_ledger_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.command = MONEY_LEDGER_COMMAND_ADD_ENTRY;
    CHECK_EQ_I64(test, judge(&money_ledger_rejected_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    CHECK_EQ_U64(test, MONEY_LEDGER_COMMAND_VOID_ENTRY, 3);
    CHECK_EQ_U64(test, MONEY_LEDGER_COMMAND_RECORD_COUNT, 4);
}

CTEST_SUITE("money_ledger_facts",
            {"entry_added_edges_are_valid_with_a_full_text", t_entry_added_edges_are_valid_with_a_full_text},
            {"entry_added_one_past_each_range_is_refused", t_entry_added_one_past_each_range_is_refused},
            {"entry_voided_carries_a_reason_of_one_to_52_bytes", t_entry_voided_carries_a_reason_of_one_to_52_bytes},
            {"count_recorded_edges_and_one_past", t_count_recorded_edges_and_one_past},
            {"ledger_rejected_keeps_the_old_commands_and_reasons", t_ledger_rejected_keeps_the_old_commands_and_reasons})
