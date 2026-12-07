#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/counts_lock.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/roll_lock.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evcat/tests/kit.h"
#include "lib/rt/evdecl/evdecl.h"

enum { ROLL_LINES = 5, TEXT_CAP = 2048, LONG_LINE = 200 };

static const char ROLL_ENTRY[] = "0 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83";
static const char ROLL_HEAD[] = "head 1 ab4c676b8b295fb4d01d96cf03a2390f975944b4c6a7950389a44e20fc9b4b78";

typedef struct lock_lines {
    const char *lines[ROLL_LINES + 2];
    size_t count;
} lock_lines;

static char text[TEXT_CAP];

static lock_lines roll_lines(void) {
    lock_lines lines = {{"lock 1 roll library", ROLL_ENTRY, "range field system 1 16", "range field label_bytes 0 32",
                         ROLL_HEAD, NULL, NULL},
                        ROLL_LINES};
    return lines;
}

static size_t join(const lock_lines *lines) {
    size_t used = 0;
    for (size_t index = 0; index < lines->count; index++) {
        size_t len = strlen(lines->lines[index]);
        memcpy(text + used, lines->lines[index], len);
        text[used + len] = '\n';
        used += len + 1;
    }
    return used;
}

static void drop_line(lock_lines *lines, size_t position) {
    for (size_t index = position; index + 1 < lines->count; index++) lines->lines[index] = lines->lines[index + 1];
    lines->count--;
}

static void put_line(lock_lines *lines, size_t position, const char *line) {
    for (size_t index = lines->count; index > position; index--) lines->lines[index] = lines->lines[index - 1];
    lines->lines[position] = line;
    lines->count++;
}

typedef struct lock_want {
    evcat_lock_rc result;
    uint32_t line;
} lock_want;

static void expect(ctest_t *test, const ev_catalog *catalog, size_t len, lock_want want) {
    evcat_lock_report report;
    CHECK_EQ_I64(test, evcat_lock_check(catalog, evcat_kit_text(text), len, &report), want.result);
    CHECK_EQ_I64(test, report.result, want.result);
    CHECK_EQ_U64(test, report.line, want.line);
}

static lock_want syntax_at(uint32_t line) {
    lock_want want = {EVCAT_LOCK_SYNTAX, line};
    return want;
}

static void expect_report(ctest_t *test, const lock_lines *lines, evcat_lock_rc want, evcat_lock_report *report) {
    size_t len = join(lines);
    evcat_lock_rc result = evcat_lock_check(&evcat_roll_library, evcat_kit_text(text), len, report);
    CHECK_EQ_I64(test, result, want);
    CHECK_EQ_I64(test, report->result, want);
}

static void t_lock_ok_has_empty_expected(ctest_t *test) {
    lock_lines lines = roll_lines();
    evcat_lock_report report;
    const evcat_lock_rc want = EVCAT_LOCK_OK;
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
    CHECK_EQ_U64(test, join(&lines), roll_lock_len);
    CHECK(test, memcmp(text, roll_lock, roll_lock_len) == 0);
}

static void t_lock_arg_for_null_catalog_text_or_report(ctest_t *test) {
    evcat_lock_report report;
    CHECK_EQ_I64(test, evcat_lock_check(NULL, roll_lock, roll_lock_len, &report), EVCAT_LOCK_ARG);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, evcat_lock_check(&evcat_roll_library, NULL, 0, &report), EVCAT_LOCK_ARG);
    CHECK_EQ_I64(test, evcat_lock_check(&evcat_roll_library, roll_lock, roll_lock_len, NULL), EVCAT_LOCK_ARG);
}

static void t_lock_syntax_for_catalog_failing_check(ctest_t *test) {
    kit_catalog *copy = kit_catalog_copy(0, &evcat_roll_library);
    copy->catalog.name = "Roll";
    expect(test, &copy->catalog, join(&(lock_lines){{"lock 1 Roll library"}, 1}), syntax_at(0));
}

static void t_lock_syntax_for_missing_last_newline_or_head(ctest_t *test) {
    lock_lines lines = roll_lines();
    size_t len = join(&lines);
    expect(test, &evcat_roll_library, len - 1, syntax_at(5));
    drop_line(&lines, 4);
    expect(test, &evcat_roll_library, join(&lines), syntax_at(5));
    expect(test, &evcat_roll_library, 0, syntax_at(1));
}

static void t_lock_syntax_for_text_after_head(ctest_t *test) {
    lock_lines lines = roll_lines();
    put_line(&lines, 5, ROLL_HEAD);
    expect(test, &evcat_roll_library, join(&lines), syntax_at(6));
    lines = roll_lines();
    put_line(&lines, 5, "");
    expect(test, &evcat_roll_library, join(&lines), syntax_at(6));
}

static void t_lock_syntax_for_index_out_of_sequence(ctest_t *test) {
    lock_lines lines = roll_lines();
    lines.lines[1] = "1 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83";
    expect(test, &evcat_roll_library, join(&lines), syntax_at(2));
    lines.lines[1] = "00 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83";
    expect(test, &evcat_roll_library, join(&lines), syntax_at(2));
}

static void t_lock_syntax_for_broken_lines(ctest_t *test) {
    static const char *const broken[] = {
        "0 roll.present 991FD5D5D7E8C2538A64043AA4260277F9ED2C8C0E18076E7238834EDBFCDA83",
        "0  roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83",
        "0 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda8",
        "0 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83 ",
        "0 Roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83",
        "range field system 1 16",
        "",
        "entry roll.present",
    };
    for (size_t index = 0; index < sizeof broken / sizeof broken[0]; index++) {
        lock_lines lines = roll_lines();
        lines.lines[1] = broken[index];
        expect(test, &evcat_roll_library, join(&lines), syntax_at(2));
    }
}

static void t_lock_syntax_for_broken_range_and_head_lines(ctest_t *test) {
    static const char *const broken[] = {"range field system 01 16", "range field system -0 16", "range field system 1",
                                         "range fields system 1 16", "range field system 1 99999999999999999999",
                                         "head 1", "head one ab4c", "range field system 1 16 17"};
    for (size_t index = 0; index < sizeof broken / sizeof broken[0]; index++) {
        lock_lines lines = roll_lines();
        lines.lines[2] = broken[index];
        expect(test, &evcat_roll_library, join(&lines), syntax_at(3));
    }
}

static void t_lock_syntax_for_broken_first_line_and_long_line(ctest_t *test) {
    static char long_line[LONG_LINE];
    static const char *const broken[] = {"lock 2 roll library", "lock 1 roll", "lock 1 roll libraries", "lock 1 roll 016",
                                         "Lock 1 roll library", "lock 1 roll library\r"};
    lock_lines lines = roll_lines();
    for (size_t index = 0; index < sizeof broken / sizeof broken[0]; index++) {
        lines.lines[0] = broken[index];
        expect(test, &evcat_roll_library, join(&lines), syntax_at(1));
    }
    memset(long_line, 'a', sizeof long_line - 1);
    lines = roll_lines();
    lines.lines[2] = long_line;
    expect(test, &evcat_roll_library, join(&lines), syntax_at(3));
}

static void t_lock_scope_names_the_right_first_line(ctest_t *test) {
    lock_lines lines = roll_lines();
    evcat_lock_report report;
    const evcat_lock_rc want = EVCAT_LOCK_SCOPE;
    lines.lines[0] = "lock 1 roll 16";
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, "lock 1 roll library");
    CHECK_EQ_U64(test, report.line, 1);
    lines.lines[0] = "lock 1 tally.counts 1";
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, "lock 1 roll library");
}

static void t_lock_entry_removed_past_catalog_or_unknown_name(ctest_t *test) {
    lock_lines lines = roll_lines();
    evcat_lock_report report;
    const evcat_lock_rc want = EVCAT_LOCK_ENTRY_REMOVED;
    put_line(&lines, 4, "1 roll.extra 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83");
    expect_report(test, &lines, want, &report);
    CHECK_EQ_U64(test, report.line, 5);
    CHECK_EQ_U64(test, report.entry, 1);
    CHECK_EQ_STR(test, report.expected, "");
    lines = roll_lines();
    lines.lines[1] = "0 roll.absent 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83";
    expect_report(test, &lines, want, &report);
    CHECK_EQ_U64(test, report.line, 2);
    CHECK_EQ_U64(test, report.entry, 0);
}

static void t_lock_entry_reordered(ctest_t *test) {
    static const char swapped[] = "lock 1 tally.counts 1\n"
                                  "0 counts.added 4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2\n";
    evcat_lock_report report;
    CHECK_EQ_I64(test, evcat_lock_check(&evcat_counts_catalog, evcat_kit_text(swapped), kit_len(swapped), &report),
                 EVCAT_LOCK_ENTRY_REORDERED);
    CHECK_EQ_U64(test, report.line, 2);
    CHECK_EQ_U64(test, report.entry, 0);
    CHECK_EQ_STR(test, report.expected, "");
}

static void t_lock_entry_changed_names_the_right_line(ctest_t *test) {
    lock_lines lines = roll_lines();
    evcat_lock_report report;
    const evcat_lock_rc want = EVCAT_LOCK_ENTRY_CHANGED;
    lines.lines[1] = "0 roll.present 0000000000000000000000000000000000000000000000000000000000000000";
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, ROLL_ENTRY);
    CHECK_EQ_U64(test, report.line, 2);
    CHECK_EQ_U64(test, report.entry, 0);
}

static void t_lock_range_changed(ctest_t *test) {
    lock_lines lines = roll_lines();
    evcat_lock_report report;
    const evcat_lock_rc want = EVCAT_LOCK_RANGE_CHANGED;
    lines.lines[2] = "range field system 1 17";
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, "range field system 1 16");
    CHECK_EQ_U64(test, report.line, 3);
    CHECK_EQ_U64(test, report.entry, 0);
    lines.lines[2] = "range record system 1 16";
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, "range field system 1 16");
}

static void t_lock_range_missing(ctest_t *test) {
    lock_lines lines = roll_lines();
    evcat_lock_report report;
    const evcat_lock_rc want = EVCAT_LOCK_RANGE_CHANGED;
    drop_line(&lines, 3);
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, "range field label_bytes 0 32");
    CHECK_EQ_U64(test, report.line, 4);
    CHECK_EQ_U64(test, report.entry, 0);
}

static void t_lock_range_one_too_many(ctest_t *test) {
    lock_lines lines = roll_lines();
    evcat_lock_report report;
    const evcat_lock_rc want = EVCAT_LOCK_RANGE_CHANGED;
    put_line(&lines, 4, "range field base 0 1");
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_U64(test, report.line, 5);
    CHECK_EQ_U64(test, report.entry, 0);
}

static void t_lock_range_missing_before_next_entry(ctest_t *test) {
    static const char missing[] = "lock 1 tally.counts 1\n"
                                  "0 counts.add 2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63\n"
                                  "range field counter 1 1000\n"
                                  "1 counts.added 4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2\n";
    evcat_lock_report report;
    CHECK_EQ_I64(test, evcat_lock_check(&evcat_counts_catalog, evcat_kit_text(missing), kit_len(missing), &report),
                 EVCAT_LOCK_RANGE_CHANGED);
    CHECK_EQ_STR(test, report.expected, "range field amount -1000 1000");
    CHECK_EQ_U64(test, report.line, 4);
    CHECK_EQ_U64(test, report.entry, 0);
}

static void t_lock_stale_for_missing_entry(ctest_t *test) {
    static const char stale[] = "lock 1 kiosk.foreign 15\n"
                                "0 counts.add 2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63\n"
                                "range field counter 1 1000\n"
                                "range field amount -1000 1000\n"
                                "range field label_bytes 0 32\n"
                                "head 1 0000000000000000000000000000000000000000000000000000000000000000\n";
    evcat_lock_report report;
    CHECK_EQ_I64(test, evcat_lock_check(&evcat_kiosk_foreign_catalog, evcat_kit_text(stale), kit_len(stale), &report),
                 EVCAT_LOCK_STALE);
    CHECK_EQ_STR(test, report.expected,
                 "1 counts.added 4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2");
    CHECK_EQ_U64(test, report.line, 6);
    CHECK_EQ_U64(test, report.entry, 1);
}

static void t_lock_stale_for_wrong_head(ctest_t *test) {
    static char wrong_head[] = "head 1 0000000000000000000000000000000000000000000000000000000000000000";
    static char wrong_count[] = "head 2 ab4c676b8b295fb4d01d96cf03a2390f975944b4c6a7950389a44e20fc9b4b78";
    lock_lines lines = roll_lines();
    evcat_lock_report report;
    const evcat_lock_rc want = EVCAT_LOCK_STALE;
    lines.lines[4] = wrong_head;
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, ROLL_HEAD);
    CHECK_EQ_U64(test, report.line, 5);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
    lines.lines[4] = wrong_count;
    expect_report(test, &lines, want, &report);
    CHECK_EQ_STR(test, report.expected, ROLL_HEAD);
}

static void t_lock_record_range_lines(ctest_t *test) {
    static const char probe[] = "lock 1 probe library\n"
                                "0 probe.nested 78943704ef089d2a9926e231a2e5dd607d8f83e4e39706d6e96a394045bd7c8a\n"
                                "range record value -3 3\n"
                                "head 1 ad7c491f65523c34ac060003dc164ab59320a4eeacd56469927c96e5483de14d\n";
    kit_entry *copy = kit_entry_copy(0, &probe_nested_entry);
    kit_catalog *library = kit_catalog_of("probe", EV_SCOPE_LIBRARY, &copy->entry);
    evcat_lock_report report;
    copy->tail_fields[0].bounded = true;
    copy->tail_fields[0].low = -3;
    copy->tail_fields[0].high = 3;
    CHECK_EQ_I64(test, evcat_lock_check(&library->catalog, evcat_kit_text(probe), kit_len(probe), &report), EVCAT_LOCK_OK);
    copy->fields[0].bounded = true;
    copy->fields[0].high = 9;
    CHECK_EQ_I64(test, evcat_lock_check(&library->catalog, evcat_kit_text(probe), kit_len(probe), &report),
                 EVCAT_LOCK_RANGE_CHANGED);
    CHECK_EQ_STR(test, report.expected, "range field call.scope 0 9");
}

CTEST_SUITE("evcat_lock_rc",
            {"lock_ok_has_empty_expected", t_lock_ok_has_empty_expected},
            {"lock_arg_for_null_catalog_text_or_report", t_lock_arg_for_null_catalog_text_or_report},
            {"lock_syntax_for_catalog_failing_check", t_lock_syntax_for_catalog_failing_check},
            {"lock_syntax_for_missing_last_newline_or_head", t_lock_syntax_for_missing_last_newline_or_head},
            {"lock_syntax_for_text_after_head", t_lock_syntax_for_text_after_head},
            {"lock_syntax_for_index_out_of_sequence", t_lock_syntax_for_index_out_of_sequence},
            {"lock_syntax_for_broken_lines", t_lock_syntax_for_broken_lines},
            {"lock_syntax_for_broken_range_and_head_lines", t_lock_syntax_for_broken_range_and_head_lines},
            {"lock_syntax_for_broken_first_line_and_long_line", t_lock_syntax_for_broken_first_line_and_long_line},
            {"lock_scope_names_the_right_first_line", t_lock_scope_names_the_right_first_line},
            {"lock_entry_removed_past_catalog_or_unknown_name", t_lock_entry_removed_past_catalog_or_unknown_name},
            {"lock_entry_reordered", t_lock_entry_reordered},
            {"lock_entry_changed_names_the_right_line", t_lock_entry_changed_names_the_right_line},
            {"lock_range_changed", t_lock_range_changed},
            {"lock_range_missing", t_lock_range_missing},
            {"lock_range_one_too_many", t_lock_range_one_too_many},
            {"lock_range_missing_before_next_entry", t_lock_range_missing_before_next_entry},
            {"lock_stale_for_missing_entry", t_lock_stale_for_missing_entry},
            {"lock_stale_for_wrong_head", t_lock_stale_for_wrong_head},
            {"lock_record_range_lines", t_lock_record_range_lines})
