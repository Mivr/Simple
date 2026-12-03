#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { PAYLOAD_CAP = MONEY_ANSWERED_MONEY_BYTES + MONEY_ANSWERED_TEXT_MAX + 16 };

static unsigned char payload[PAYLOAD_CAP];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static call_request call_low(void) {
    return (call_request){.ticket = {.conn = 1, .person = 2, .tool = 0, .caller = CALL_CALLER_PERSON}, .starts = 3,
                          .address = {.system = 1, .slot = 1}, .args_bytes = 0};
}

static call_request call_high(void) {
    return (call_request){.ticket = {.conn = UINT64_MAX, .person = UINT32_MAX, .tool = CALL_TOOL_MAX,
                                     .caller = CALL_CALLER_LOGGED},
                          .starts = UINT64_MAX, .address = {.system = CALL_SYSTEM_MAX, .slot = CALL_SLOT_MAX},
                          .args_bytes = CALL_ARGS_MAX};
}

static money_answered_money money_low(void) {
    return (money_answered_money){.call = call_low(), .outcome = MONEY_OUTCOME_READ};
}

static money_answered_cash_books books_low(void) {
    return (money_answered_cash_books){.call = call_low(), .outcome = MONEY_BOOKS_READ};
}

static void t_answered_entries_follow_the_call_prefix(ctest_t *test) {
    static const char *const names[] = {"call.ticket.conn", "call.ticket.person", "call.ticket.tool",
                                        "call.ticket.caller", "call.ticket.reserved", "call.starts",
                                        "call.address.system", "call.address.slot", "call.args_bytes"};
    static const uint32_t offsets[] = {0, 8, 12, 14, 15, 16, 24, 26, 28};
    const ev_entry *const entries[] = {&money_answered_money_entry, &money_answered_cash_books_entry,
                                       &money_answered_cash_write_entry};
    for (size_t entry = 0; entry < 3; entry++) {
        CHECK(test, entries[entry]->field_count > 9);
        for (uint16_t index = 0; index < 9 && index < entries[entry]->field_count; index++) {
            CHECK_EQ_STR(test, entries[entry]->fields[index].name, names[index]);
            CHECK_EQ_U64(test, entries[entry]->fields[index].offset, offsets[index]);
        }
        CHECK_EQ_I64(test, entries[entry]->border, EV_INTERNAL);
        CHECK_EQ_I64(test, entries[entry]->tail, EV_TAIL_TEXT);
        CHECK_EQ_U64(test, entries[entry]->tail_max_bytes, MONEY_ANSWERED_TEXT_MAX);
    }
}

static void t_answered_money_rows_equal_the_struct(ctest_t *test) {
    static const char *const names[] = {"replaced_made_utc", "replaced_expected_cents", "night", "first_night",
                                        "last_night", "offset", "text_bytes", "outcome", "reason", "replaced",
                                        "replaced_source", "reserved"};
    static const uint32_t offsets[] = {32, 40, 48, 52, 56, 60, 62, 64, 65, 66, 67, 68};
    const ev_entry *entry = &money_answered_money_entry;
    CHECK_EQ_U64(test, entry->field_count, 21);
    for (uint16_t index = 0; index < 12 && index + 9 < entry->field_count; index++) {
        CHECK_EQ_STR(test, entry->fields[index + 9].name, names[index]);
        CHECK_EQ_U64(test, entry->fields[index + 9].offset, offsets[index]);
    }
    CHECK_EQ_I64(test, entry->fields[15].role, EV_TAIL_PART);
    CHECK_EQ_I64(test, entry->fields[20].role, EV_RESERVED);
    CHECK_EQ_U64(test, entry->fixed_bytes, MONEY_ANSWERED_MONEY_BYTES);
}

static void t_answered_money_edges_and_one_past(ctest_t *test) {
    money_answered_money record = money_low();
    const ev_entry *entry = &money_answered_money_entry;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record = (money_answered_money){.call = call_high(), .replaced_made_utc = INT64_MIN, .night = INT32_MIN,
                                    .first_night = MONEY_NIGHT_MAX, .last_night = MONEY_NIGHT_MAX,
                                    .offset = MONEY_LIST_OFFSET_MAX, .text_bytes = MONEY_ANSWERED_TEXT_MAX,
                                    .outcome = MONEY_OUTCOME_BROKEN, .reason = 0xFF, .replaced = 1,
                                    .replaced_source = 0xFF};
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 4096), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 4095), EVCAT_TAIL_MISMATCH);
    record.offset = MONEY_LIST_OFFSET_MAX + 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 4096), EVCAT_OUT_OF_RANGE);
    record = money_low();
    record.outcome = MONEY_OUTCOME_BROKEN + 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = money_low();
    record.replaced = 2;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = money_low();
    record.first_night = -1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = money_low();
    record.reserved[3] = 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_answered_cash_books_edges_and_one_past(ctest_t *test) {
    money_answered_cash_books record = books_low();
    const ev_entry *entry = &money_answered_cash_books_entry;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record = (money_answered_cash_books){.call = call_high(), .first_night = MONEY_NIGHT_MAX,
                                         .last_night = MONEY_NIGHT_MAX, .night = MONEY_NIGHT_MAX,
                                         .offset = MONEY_LEDGER_OFFSET_MAX, .text_bytes = MONEY_ANSWERED_TEXT_MAX,
                                         .outcome = MONEY_BOOKS_BROKEN, .kind = MONEY_LEDGER_KINDS,
                                         .category = MONEY_LEDGER_CATEGORIES, .direction = MONEY_LEDGER_OUT,
                                         .night_given = 1};
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 4096), EVCAT_VALID);
    record.offset = MONEY_LEDGER_OFFSET_MAX + 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 4096), EVCAT_OUT_OF_RANGE);
    record = books_low();
    record.kind = MONEY_LEDGER_KINDS + 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = books_low();
    record.direction = MONEY_LEDGER_OUT + 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = books_low();
    record.outcome = 0;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = books_low();
    record.reserved = 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_answered_cash_write_bounds_only_its_outcome_and_text(ctest_t *test) {
    money_answered_cash_write record = {.call = call_low(), .subject = UINT32_MAX, .replaces = UINT32_MAX,
                                        .night = INT32_MIN, .counted_cents = INT32_MIN,
                                        .outcome = MONEY_WRITE_CHANGED, .reason = 0xFF, .flags = 0xFF};
    const ev_entry *entry = &money_answered_cash_write_entry;
    CHECK_EQ_U64(test, entry->field_count, 18);
    for (uint16_t index = 9; index < entry->field_count; index++)
        CHECK_EQ_I64(test, entry->fields[index].bounded, index == 13 || index == 14);
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.outcome = MONEY_WRITE_BROKEN;
    record.text_bytes = MONEY_ANSWERED_TEXT_MAX;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 4096), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 4097), EVCAT_LONG);
    record.outcome = MONEY_WRITE_BROKEN + 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 4096), EVCAT_OUT_OF_RANGE);
    record.outcome = MONEY_WRITE_NOT_BOOKED;
    record.reserved[2] = 1;
    CHECK_EQ_I64(test, judge(entry, &record, sizeof record, sizeof record + 4096), EVCAT_NOT_ZERO);
}

static void t_a_bad_call_prefix_is_refused_in_every_answer(ctest_t *test) {
    money_answered_money money = money_low();
    money_answered_cash_books books = books_low();
    money.call.address.system = 0;
    books.call.ticket.tool = CALL_TOOL_MAX + 1;
    CHECK_EQ_I64(test, judge(&money_answered_money_entry, &money, sizeof money, sizeof money), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge(&money_answered_cash_books_entry, &books, sizeof books, sizeof books), EVCAT_OUT_OF_RANGE);
    money = money_low();
    money.call.ticket.reserved = 1;
    CHECK_EQ_I64(test, judge(&money_answered_money_entry, &money, sizeof money, sizeof money), EVCAT_NOT_ZERO);
}

CTEST_SUITE("money_answered",
            {"answered_entries_follow_the_call_prefix", t_answered_entries_follow_the_call_prefix},
            {"answered_money_rows_equal_the_struct", t_answered_money_rows_equal_the_struct},
            {"answered_money_edges_and_one_past", t_answered_money_edges_and_one_past},
            {"answered_cash_books_edges_and_one_past", t_answered_cash_books_edges_and_one_past},
            {"answered_cash_write_bounds_only_its_outcome_and_text",
             t_answered_cash_write_bounds_only_its_outcome_and_text},
            {"a_bad_call_prefix_is_refused_in_every_answer", t_a_bad_call_prefix_is_refused_in_every_answer})
