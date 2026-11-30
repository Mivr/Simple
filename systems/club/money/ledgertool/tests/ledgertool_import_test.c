#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

enum { UNKNOWN_PERSON = 9 };

static bool imported_note(uint8_t field, int32_t night, uint32_t key, const char *note) {
    core_str_t text = core_str_from_cstr(note);
    textparts_part_t part;
    size_t at;
    for (at = 0; at < textparts_count(text); at++) {
        if (!textparts_make(text, at, &part)) return false;
        memset(part.owner, 0, sizeof part.owner);
        memcpy(part.owner, &night, sizeof night);
        memcpy(part.owner + 4, &key, sizeof key);
        part.field = field;
        if (!ltfx_raw(LEDGER_PUT_TEXT, &part, sizeof part)) return false;
    }
    return true;
}

static ledger_entry_t imported(const char *date, uint8_t direction, uint8_t kind, uint8_t category, int32_t cents) {
    ledger_entry_t entry = ltfx_entry(date, direction, kind, category, cents);
    entry.recorded_by = 0;
    entry.recorded_utc = 0;
    entry.import_key = 0;
    entry.flags = 0;
    entry.note_len = 0;
    memset(entry.counterparty, 0, sizeof entry.counterparty);
    return entry;
}

static bool put_entry(ledger_entry_t entry, uint32_t key, const char *counterparty, const char *note) {
    entry.import_key = key;
    entry.note_len = note == NULL ? 0 : (uint16_t)strlen(note);
    memcpy(entry.counterparty, counterparty, strlen(counterparty));
    if (!ltfx_raw(LEDGER_PUT_IMPORTED_ENTRY, &entry, sizeof entry)) return false;
    return note == NULL || imported_note(LEDGER_TEXT_IMPORTED_ENTRY_NOTE, entry.night, key, note);
}

static bool put_count(const char *date, uint32_t key, int32_t counted, const char *note) {
    ledger_count_t count;
    memset(&count, 0, sizeof count);
    count.night = ltfx_night(date);
    count.counted_cents = counted;
    count.import_key = key;
    count.flags = LEDGER_COUNT_SETTLE;
    count.note_len = note == NULL ? 0 : (uint16_t)strlen(note);
    if (!ltfx_raw(LEDGER_PUT_IMPORTED_COUNT, &count, sizeof count)) return false;
    return note == NULL || imported_note(LEDGER_TEXT_IMPORTED_COUNT_NOTE, count.night, key, note);
}

static bool put_materials(void) {
    ledger_entry_t entry = imported("2026-09-02", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_MATERIALS, 1200);
    entry.flags = LEDGER_FLAG_PROVISIONAL;
    return put_entry(entry, 2, "Hardware Shop", "tape and cable ties");
}

static bool open_imported(void) {
    return ltfx_open(ltfx_local("2026-12-06", 18, 0)) &&
           put_entry(imported("2026-09-01", LEDGER_IN, LEDGER_KIND_OPENING, LEDGER_CATEGORY_OPERATIONS, 80000), 0,
                     "Owner", NULL) &&
           put_entry(imported("2026-09-02", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 2000), 1,
                     "Door", NULL) &&
           put_materials() && put_count("2026-09-03", 1, 80700, "counted twice");
}

static void t_the_import_lands_with_a_correction(ctest_t *t) {
    CHECK(t, open_imported());
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_entries, 4);
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_counts, 1);
    CHECK_EQ_I64(t, ledger_balance(ltfx_ctx()->ledger), 80700);
}

static void t_imported_lines_say_where_they_came_from(ctest_t *t) {
    CHECK(t, open_imported());
    CHECK_EQ_STR(t, ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-09-01\",\"to_date\":\"2026-09-03\"}"),
                 "5 lines in the cash ledger from 2026-09-01 to 2026-09-03. Amounts in EUR. Book balance before "
                 "2026-09-01: 0.00.\n"
                 "2026-09-01 entry 1: in 800.00 | opening/operations | Owner | balance 800.00 | imported (opening "
                 "balance)\n"
                 "2026-09-02 entry 2: in 20.00 | income/operations | Door | balance 820.00 | imported (row 2026-09-02 "
                 "#1)\n"
                 "2026-09-02 entry 3: out 12.00 | expense/materials | Hardware Shop | balance 808.00 | imported (row "
                 "2026-09-02 #2) | provisional | note: tape and cable ties\n"
                 "2026-09-03 count 1: counted 807.00 | book 808.00 | difference -1.00 (within 10.00: till change) | "
                 "imported (row 2026-09-03 #1) | difference booked as entry 4 | note: counted twice\n"
                 "2026-09-03 entry 4: out 1.00 | correction/count_reconciliation | (none) | balance 807.00 | imported "
                 "| correction of count 1\n"
                 "Book balance after 2026-09-03: 807.00.\n");
}

static void t_the_balance_of_an_imported_count_says_imported(ctest_t *t) {
    CHECK(t, open_imported());
    CHECK_EQ_STR(t, ltfx_ok("get_cash_balance", "{\"date\":\"2026-09-03\"}"),
                 "Book balance after night 2026-09-03 (Thu): 807.00 EUR.\n"
                 "Last count: count 1 of 2026-09-03, counted 807.00 EUR, imported; the book said 808.00 before it; "
                 "difference -1.00 EUR (within 10.00: till change). Booked as correction entry 4.\n"
                 "Since then: in 0.00 EUR in 0 entries, out 0.00 EUR in 0 entries.\n");
}

static void t_the_counts_list_shows_the_imported_count(ctest_t *t) {
    CHECK(t, open_imported());
    CHECK_EQ_STR(t, ltfx_ok("list_cash_counts", "{\"from_date\":\"2026-09-01\",\"to_date\":\"2026-09-30\"}"),
                 "1 count from 2026-09-01 to 2026-09-30. Amounts in EUR.\n"
                 "2026-09-03 count 1: counted 807.00 | book 808.00 | difference -1.00 (within 10.00: till change) | "
                 "imported (row 2026-09-03 #1) | difference booked as entry 4 | note: counted twice | since the start: "
                 "in 820.00, out 12.00 in 3 entries\n");
}

static void t_a_date_before_every_line_has_no_count(ctest_t *t) {
    CHECK(t, open_imported());
    CHECK_EQ_STR(t, ltfx_ok("get_cash_balance", "{\"date\":\"2026-08-31\"}"),
                 "Book balance after night 2026-08-31 (Mon): 0.00 EUR.\nLast count: none.\n");
}

static void t_an_empty_ledger_says_so(ctest_t *t) {
    CHECK(t, ltfx_open(ltfx_local("2026-12-06", 18, 0)));
    CHECK_EQ_STR(t, ltfx_ok("get_cash_balance", "{}"), "The cash ledger is empty: no entries and no counts.\n");
    CHECK_EQ_STR(t, ltfx_ok("get_cash_balance", "{\"date\":\"2026-12-01\"}"),
                 "The cash ledger is empty: no entries and no counts.\n");
    CHECK_EQ_STR(t, ltfx_ok("list_cash_counts", "{}"), "No counts from 2025-12-06 to 2026-12-06.\n");
    CHECK_EQ_STR(t, ltfx_ok("list_cash_ledger", "{}"),
                 "No lines in the cash ledger from 2026-11-30 to 2026-12-06. Book balance after 2026-12-06: 0.00 "
                 "EUR.\n");
    CHECK_EQ_STR(t, ltfx_ok("get_cash_summary", "{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-01\"}"),
                 "Cash ledger from 2026-12-01 to 2026-12-01 (1 night). Amounts in EUR.\n"
                 "Book balance before 2026-12-01: 0.00; after 2026-12-01: 0.00; change +0.00.\n"
                 "In 0.00 in 0 entries; out 0.00 in 0 entries.\n"
                 "Counts: none.\n");
}

static void t_a_caller_unknown_to_people_is_shown_by_number(ctest_t *t) {
    CHECK(t, ltfx_open(ltfx_local("2026-12-06", 18, 0)));
    ltfx_set_caller(UNKNOWN_PERSON);
    CHECK_EQ_STR(t, ltfx_ok("add_cash_entry", "{\"direction\":\"in\",\"amount\":1,\"counterparty\":\"Door\","
                                              "\"note\":\"x\"}"),
                 "Added entry 1.\n"
                 "2026-12-06 entry 1: in 1.00 | income/operations | Door | balance 1.00 | by person 9 2026-12-06 "
                 "18:00 | note: x\n"
                 "Book balance now: 1.00 EUR.\n");
}

CTEST_SUITE("ledgertool_import",
            {"the_import_lands_with_a_correction", t_the_import_lands_with_a_correction},
            {"imported_lines_say_where_they_came_from", t_imported_lines_say_where_they_came_from},
            {"the_balance_of_an_imported_count_says_imported", t_the_balance_of_an_imported_count_says_imported},
            {"the_counts_list_shows_the_imported_count", t_the_counts_list_shows_the_imported_count},
            {"a_date_before_every_line_has_no_count", t_a_date_before_every_line_has_no_count},
            {"an_empty_ledger_says_so", t_an_empty_ledger_says_so},
            {"a_caller_unknown_to_people_is_shown_by_number", t_a_caller_unknown_to_people_is_shown_by_number})
