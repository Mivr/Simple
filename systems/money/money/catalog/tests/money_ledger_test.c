#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { PAYLOAD_CAP = MONEY_LEDGER_COUNT_BYTES + MONEY_ENTRY_TEXT_MAX + 16, PREFIX_FIELDS = 9 };

static unsigned char payload[PAYLOAD_CAP];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static call_request call_low(uint16_t tool) {
    return (call_request){.ticket = {.conn = 1, .person = 2, .tool = tool, .caller = 1}, .starts = 3,
                          .address = {.system = 2, .slot = 1}, .args_bytes = 64};
}

static void check_tail_names(ctest_t *test, const ev_entry *entry, const char *const *names, uint16_t count) {
    CHECK_EQ_U64(test, entry->field_count, PREFIX_FIELDS + count);
    CHECK_EQ_STR(test, entry->fields[PREFIX_FIELDS - 1].name, "call.args_bytes");
    for (uint16_t index = 0; index < count && PREFIX_FIELDS + index < entry->field_count; index++)
        CHECK_EQ_STR(test, entry->fields[PREFIX_FIELDS + index].name, names[index]);
}

static void t_ledger_add_carries_counterparty_then_note_in_its_tail(ctest_t *test) {
    static const char *const names[] = {"night", "amount_cents", "replaces", "direction", "kind", "category",
                                        "till", "counterparty_bytes", "note_bytes", "flags", "reserved"};
    check_tail_names(test, &money_ledger_add_entry, names, 11);
    CHECK_EQ_I64(test, money_ledger_add_entry.fields[16].role, EV_TAIL_PART);
    CHECK_EQ_I64(test, money_ledger_add_entry.fields[17].role, EV_TAIL_PART);
    CHECK_EQ_U64(test, money_ledger_add_entry.fields[16].offset, 48);
    CHECK_EQ_U64(test, money_ledger_add_entry.fields[17].offset, 50);
    CHECK_EQ_I64(test, money_ledger_add_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, money_ledger_add_entry.tail_max_bytes, MONEY_COUNTERPARTY_MAX + MONEY_NOTE_MAX);
    for (uint16_t index = 9; index < 16; index++) CHECK(test, !money_ledger_add_entry.fields[index].bounded);
}

static void t_a_full_counterparty_and_note_fit_one_add(ctest_t *test) {
    money_ledger_add record = {.call = call_low(MONEY_TOOL_ADD_CASH_ENTRY), .night = -1, .amount_cents = INT32_MIN,
                               .direction = 0xFF, .kind = 0, .category = 0xFF, .till = 9, .flags = 0xFF,
                               .counterparty_bytes = MONEY_COUNTERPARTY_MAX, .note_bytes = MONEY_NOTE_MAX};
    uint32_t full = sizeof record + MONEY_ENTRY_TEXT_MAX;
    CHECK_EQ_I64(test, judge(&money_ledger_add_entry, &record, sizeof record, full), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&money_ledger_add_entry, &record, sizeof record, full + 1), EVCAT_LONG);
    record.note_bytes = MONEY_NOTE_MAX + 1;
    record.counterparty_bytes = MONEY_COUNTERPARTY_MAX - 1;
    CHECK_EQ_I64(test, judge(&money_ledger_add_entry, &record, sizeof record, full), EVCAT_OUT_OF_RANGE);
    record.note_bytes = 0;
    record.counterparty_bytes = MONEY_COUNTERPARTY_MAX + 1;
    CHECK_EQ_I64(test, judge(&money_ledger_add_entry, &record, sizeof record, sizeof record + 33), EVCAT_OUT_OF_RANGE);
    record.counterparty_bytes = 8;
    CHECK_EQ_I64(test, judge(&money_ledger_add_entry, &record, sizeof record, sizeof record + 7), EVCAT_TAIL_MISMATCH);
    record.reserved[2] = 1;
    CHECK_EQ_I64(test, judge(&money_ledger_add_entry, &record, sizeof record, sizeof record + 8), EVCAT_NOT_ZERO);
}

static void t_ledger_void_carries_its_reason_in_its_tail(ctest_t *test) {
    static const char *const names[] = {"entry", "flags", "reason_bytes", "reserved"};
    money_ledger_void record = {.call = call_low(MONEY_TOOL_VOID_CASH_ENTRY), .entry = UINT32_MAX, .flags = 0xFF,
                                .reason_bytes = MONEY_REASON_MAX};
    check_tail_names(test, &money_ledger_void_entry, names, 4);
    CHECK_EQ_I64(test, money_ledger_void_entry.fields[11].role, EV_TAIL_PART);
    CHECK_EQ_I64(test, judge(&money_ledger_void_entry, &record, sizeof record, sizeof record + 52), EVCAT_VALID);
    record.reason_bytes = MONEY_REASON_MAX + 1;
    CHECK_EQ_I64(test, judge(&money_ledger_void_entry, &record, sizeof record, sizeof record + 53), EVCAT_LONG);
    record.reason_bytes = 0;
    CHECK_EQ_I64(test, judge(&money_ledger_void_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.reserved[0] = 1;
    CHECK_EQ_I64(test, judge(&money_ledger_void_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_ledger_count_carries_pieces_and_its_note(ctest_t *test) {
    static const char *const names[] = {"night", "counted_cents", "coins_cents", "pieces", "note_bytes", "flags",
                                        "reserved"};
    money_ledger_count record = {.call = call_low(MONEY_TOOL_RECORD_CASH_COUNT), .counted_cents = -1,
                                 .coins_cents = INT32_MAX, .flags = 0xFF, .note_bytes = MONEY_NOTE_MAX};
    check_tail_names(test, &money_ledger_count_entry, names, 7);
    CHECK_EQ_U64(test, money_ledger_count_entry.fields[12].count, MONEY_DENOMINATIONS);
    CHECK(test, !money_ledger_count_entry.fields[12].bounded);
    memset(record.pieces, 0xFF, sizeof record.pieces);
    CHECK_EQ_I64(test, judge(&money_ledger_count_entry, &record, sizeof record, sizeof record + 768), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&money_ledger_count_entry, &record, sizeof record, sizeof record + 769), EVCAT_LONG);
    record.reserved[6] = 1;
    CHECK_EQ_I64(test, judge(&money_ledger_count_entry, &record, sizeof record, sizeof record + 768), EVCAT_NOT_ZERO);
}

static bool has_field(const ev_entry *entry, const char *name) {
    for (uint16_t field = 0; field < entry->field_count; field++)
        if (strcmp(entry->fields[field].name, name) == 0) return true;
    return false;
}

static void t_requests_have_no_id_person_or_time_of_their_own(ctest_t *test) {
    const ev_entry *const entries[] = {&money_ledger_add_entry, &money_ledger_void_entry, &money_ledger_count_entry,
                                       &money_forecast_put_entry};
    static const char *const gone[] = {"entry_id", "recorded_by", "recorded_utc", "voided_by", "voided_utc",
                                       "counted_utc", "made_utc", "import_key", "source"};
    for (size_t index = 0; index < 4; index++) {
        CHECK_EQ_I64(test, entries[index]->border, EV_INTERNAL);
        for (size_t name = 0; name < sizeof gone / sizeof gone[0]; name++)
            CHECK(test, !has_field(entries[index], gone[name]));
    }
}

CTEST_SUITE("money_ledger",
            {"ledger_add_carries_counterparty_then_note_in_its_tail",
             t_ledger_add_carries_counterparty_then_note_in_its_tail},
            {"a_full_counterparty_and_note_fit_one_add", t_a_full_counterparty_and_note_fit_one_add},
            {"ledger_void_carries_its_reason_in_its_tail", t_ledger_void_carries_its_reason_in_its_tail},
            {"ledger_count_carries_pieces_and_its_note", t_ledger_count_carries_pieces_and_its_note},
            {"requests_have_no_id_person_or_time_of_their_own", t_requests_have_no_id_person_or_time_of_their_own})
