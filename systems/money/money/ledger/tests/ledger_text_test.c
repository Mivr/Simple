#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT };

static char note[BENCH_RECORD_BYTES];
static char other[BENCH_RECORD_BYTES];
static money_ledger_shared_ledger preset;
static money_ledger_shared_ledger before;

static const char mixed_note[] =
    "\xd0\x9f\xd0\xbb\xd0\xb0\xd1\x89\xd0\xb0\xd0\xbd\xd0\xb5 \xd0\xbd\xd0\xb0 \xd0\xb4\xd0\xbe\xd1\x81\xd1\x82"
    "\xd0\xb0\xd0\xb2\xd1\x87\xd0\xb8\xd0\xba: two crates of tonic water, one of soda, \xd0\xbb\xd0\xb5\xd0\xb4 "
    "\xd0\xb8 \xd0\xbb\xd0\xb8\xd0\xbc\xd0\xbe\xd0\xbd\xd0\xb8 for the bar, paid from the drawer";

static void copy_text(char *out, const char *text) {
    memset(out, 0, BENCH_RECORD_BYTES);
    memcpy(out, text, strlen(text));
}

static void t_a_768_byte_cyrillic_note_round_trips_in_one_request(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, 4000, NIGHT);
    CHECK(test, bench_open());
    copy_text(note, bench_repeat("\xd0\x96", 384));
    CHECK_EQ_U64(test, strlen(note), LEDGER_SHARED_NOTE_MAX);
    entry.note = note;
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK(test, money_ledger_shared_note_complete(bench_ledger(), 1));
    CHECK(test, ledger_bench_text_is(money_ledger_shared_note(bench_ledger(), 1), note));
    CHECK_EQ_U64(test, bench_ledger()->pool_used, strlen("Invented Supplier") + LEDGER_SHARED_NOTE_MAX);
    copy_text(other, bench_repeat("\xd0\x96", 385));
    entry.note = other;
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_FIELD);
}

static void t_a_mixed_note_is_stored_whole(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, 4000, NIGHT);
    bench_count count = bench_counting(NIGHT, 0, false);
    CHECK(test, bench_open());
    entry.note = mixed_note;
    count.note = mixed_note;
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK(test, ledger_bench_text_is(money_ledger_shared_note(bench_ledger(), 1), mixed_note));
    CHECK_EQ_U64(test, bench_record_count(&count), 1);
    CHECK(test, ledger_bench_text_is(money_ledger_shared_count_note(bench_ledger(), 1), mixed_note));
    CHECK(test, money_ledger_shared_count_note_complete(bench_ledger(), 1));
}

static void t_cyrillic_counterparty_and_reason_round_trip_at_their_limits(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, 3000, NIGHT);
    bench_void voiding;
    CHECK(test, bench_open());
    copy_text(note, bench_repeat("\xd0\x94", 16));
    entry.counterparty = note;
    entry.note = "";
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK(test, ledger_bench_text_is(money_ledger_shared_counterparty(bench_ledger(), 1), note));
    copy_text(other, bench_repeat("\xd0\x91", 26));
    CHECK_EQ_U64(test, strlen(other), LEDGER_SHARED_REASON_MAX);
    voiding = bench_voiding(1, other);
    CHECK_EQ_I64(test, bench_send_void(&voiding), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_answered().outcome, MONEY_WRITE_CHANGED);
    CHECK(test, ledger_bench_text_is(money_ledger_shared_void_reason(bench_ledger(), 1), other));
    CHECK_EQ_U64(test, bench_ledger()->pool_used, LEDGER_SHARED_COUNTERPARTY_MAX + LEDGER_SHARED_REASON_MAX);
}

static void t_a_note_that_is_not_utf8_is_missing_and_the_line_stands(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, 4000, NIGHT);
    bench_count count = bench_counting(NIGHT, 0, false);
    CHECK(test, bench_open());
    entry.note = "half a letter \xd0";
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK_EQ_U64(test, bench_added_at(0).text_missing, 1);
    CHECK_EQ_U64(test, bench_added_at(0).note_bytes, 0);
    CHECK(test, money_ledger_shared_note_missing(bench_ledger(), 1));
    CHECK_EQ_U64(test, money_ledger_shared_note(bench_ledger(), 1).len, 0);
    CHECK(test, ledger_bench_text_is(money_ledger_shared_counterparty(bench_ledger(), 1), "Invented Supplier"));
    count.note = "\xff\xfe";
    CHECK_EQ_U64(test, bench_record_count(&count), 1);
    CHECK_EQ_U64(test, bench_counted().text_missing, 1);
    CHECK(test, money_ledger_shared_count_note_missing(bench_ledger(), 1));
    CHECK_EQ_U64(test, bench_ledger()->pool_used, strlen("Invented Supplier"));
}

static void t_texts_past_their_limits_or_not_printable_are_bad_fields(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, 4000, NIGHT);
    bench_void voiding = bench_voiding(1, "");
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 1);
    entry.counterparty = bench_repeat("C", LEDGER_SHARED_COUNTERPARTY_MAX + 1u);
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_FIELD);
    entry.counterparty = "Tab\tSupplier";
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_FIELD);
    entry.counterparty = "Del\x7fSupplier";
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, bench_void_refusal(&voiding), LEDGER_REASON_BAD_FIELD);
    voiding.reason = "line\nbreak";
    CHECK_EQ_U64(test, bench_void_refusal(&voiding), LEDGER_REASON_BAD_FIELD);
    entry.counterparty = "";
    entry.note = "a note may hold\na line break";
    CHECK_EQ_U64(test, bench_add(&entry), 2);
    CHECK_EQ_U64(test, bench_ledger()->n_rejected, 5);
}

static void t_tails_the_catalog_bounds_are_bad_fields_when_sent_directly(ctest_t *test) {
    static bench_record record;
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, 4000, NIGHT);
    bench_void voiding = bench_voiding(1, "");
    CHECK(test, ledger_bench_open_direct());
    bench_entry_record(&entry, &record);
    record.length += 1u;
    CHECK_EQ_I64(test, ledger_bench_send(&record), EVTEST_OK);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_FIELD);
    record.length -= 2u;
    CHECK_EQ_I64(test, ledger_bench_send(&record), EVTEST_OK);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_FIELD);
    voiding.reason = bench_repeat("r", LEDGER_SHARED_REASON_MAX + 1u);
    CHECK_EQ_U64(test, bench_void_refusal(&voiding), LEDGER_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 0);
}

static void t_texts_that_do_not_fit_are_refused_before_anything_is_emitted(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, 4000, NIGHT);
    CHECK(test, bench_open());
    bench_fill(&preset, 0, 0);
    preset.pool_used = LEDGER_SHARED_TEXT_POOL - 100u;
    CHECK(test, ledger_bench_preset(&preset));
    before = *bench_ledger();
    entry.counterparty = "CCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCC";
    copy_text(note, bench_repeat("n", 69));
    entry.note = note;
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_TEXTS_FULL);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 2);
    CHECK_EQ_U64(test, ledger_bench_kind(0), MONEY_LEDGER_REJECTED);
    CHECK_EQ_U64(test, ledger_bench_kind(1), MONEY_ANSWERED_CASH_WRITE);
    before.n_rejected++;
    CHECK_EQ_MEM(test, bench_ledger(), sizeof before, &before, sizeof before);
    note[68] = 0;
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK_EQ_U64(test, bench_ledger()->pool_used, LEDGER_SHARED_TEXT_POOL);
}

CTEST_SUITE("ledger_text",
    {"a_768_byte_cyrillic_note_round_trips_in_one_request", t_a_768_byte_cyrillic_note_round_trips_in_one_request},
    {"a_mixed_note_is_stored_whole", t_a_mixed_note_is_stored_whole},
    {"cyrillic_counterparty_and_reason_round_trip_at_their_limits",
     t_cyrillic_counterparty_and_reason_round_trip_at_their_limits},
    {"a_note_that_is_not_utf8_is_missing_and_the_line_stands", t_a_note_that_is_not_utf8_is_missing_and_the_line_stands},
    {"texts_past_their_limits_or_not_printable_are_bad_fields",
     t_texts_past_their_limits_or_not_printable_are_bad_fields},
    {"tails_the_catalog_bounds_are_bad_fields_when_sent_directly", t_tails_the_catalog_bounds_are_bad_fields_when_sent_directly},
    {"texts_that_do_not_fit_are_refused_before_anything_is_emitted",
     t_texts_that_do_not_fit_are_refused_before_anything_is_emitted})
