#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/tests/money_kit.h"

enum { NIGHT = 20100, ENTRY = 1, COUNT = 1, STAMP = 1736600000, CLERK = 9, NOW = 1736700000 };

static const char NOTE[] = "Float topped up before the doors opened, counted twice by the duty manager on shift.";
static const char PAYEE[] = "Corner Supplies";

static old_ledger_entry_t entry_of(uint16_t note_len) {
    old_ledger_entry_t old;
    memset(&old, 0, sizeof old);
    old.entry = ENTRY;
    old.night = NIGHT;
    old.amount_cents = 4520;
    old.recorded_by = CLERK;
    old.recorded_utc = STAMP;
    old.direction = MONEY_LEDGER_OUT;
    old.kind = 2;
    old.category = 2;
    old.note_len = note_len;
    memcpy(old.counterparty, PAYEE, sizeof PAYEE - 1u);
    return old;
}

static old_ledger_count_t count_of(uint16_t note_len) {
    old_ledger_count_t old;
    memset(&old, 0, sizeof old);
    old.count = COUNT;
    old.night = NIGHT;
    old.counted_cents = 98765;
    old.recorded_by = CLERK;
    old.counted_utc = STAMP + 60;
    old.book_cents = 98000;
    old.coins_cents = 765;
    for (uint32_t index = 0; index < OLD_LEDGER_DENOMINATIONS; index++) old.pieces[index] = (uint16_t)(index + 1u);
    old.note_len = note_len;
    return old;
}

static convert_rc run(uint32_t parts) {
    convert_report report;
    old_ledger_entry_t old = entry_of(sizeof NOTE - 1u);
    kit_text text = {OLD_LEDGER_TEXT_SET, 0, ENTRY, OLD_LEDGER_TEXT_ENTRY_NOTE, NOTE, parts};
    if (!convert_money_kit_reset()) return CONVERT_ARG;
    convert_money_kit_log(OLD_LEDGER_ENTRY_ADDED, 0, &old, sizeof old);
    kit_log_text(&text);
    return convert_money_kit_convert(&report);
}

static void t_entry_added_moves_its_texts_to_the_tail(ctest_t *test) {
    old_ledger_entry_t old = entry_of(0);
    money_ledger_entry_added event;
    int found = kit_one(OLD_LEDGER_ENTRY_ADDED, &old, sizeof old, MONEY_LEDGER_ENTRY_ADDED);
    CHECK(test, found >= 0);
    if (found < 0) return;
    memcpy(&event, convert_money_kit_records[found].copy, sizeof event);
    CHECK_EQ_U64(test, convert_money_kit_records[found].bytes, sizeof event + sizeof PAYEE - 1u);
    CHECK_EQ_I64(test, convert_money_kit_records[found].head.time_us, (int64_t)STAMP * 1000000);
    CHECK_EQ_U64(test, event.entry, ENTRY);
    CHECK_EQ_I64(test, event.amount_cents, 4520);
    CHECK_EQ_U64(test, event.recorded_by, CLERK);
    CHECK_EQ_U64(test, event.direction, MONEY_LEDGER_OUT);
    CHECK_EQ_U64(test, event.counterparty_bytes, sizeof PAYEE - 1u);
    CHECK_EQ_U64(test, event.note_bytes, 0);
    CHECK_EQ_U64(test, event.text_missing, 0);
    CHECK_EQ_MEM(test, convert_money_kit_records[found].copy + sizeof event, sizeof PAYEE - 1u, PAYEE, sizeof PAYEE - 1u);
}

static void t_text_set_parts_join_the_note(ctest_t *test) {
    money_ledger_entry_added event;
    const money_ledger_shared_ledger *ledger;
    core_str_t note;
    CHECK_EQ_I64(test, run(255), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    CHECK_EQ_I64(test, convert_money_kit_count(MONEY_LEDGER_ENTRY_ADDED), 1);
    memcpy(&event, convert_money_kit_payload(MONEY_LEDGER_ENTRY_ADDED, 0), sizeof event);
    CHECK_EQ_U64(test, event.note_bytes, sizeof NOTE - 1u);
    CHECK_EQ_U64(test, event.text_missing, 0);
    ledger = convert_money_kit_state("money.ledger_shared");
    CHECK(test, ledger != NULL);
    if (ledger == NULL) return;
    note = money_ledger_shared_note(ledger, ENTRY);
    CHECK_EQ_MEM(test, note.ptr, note.len, NOTE, sizeof NOTE - 1u);
    note = money_ledger_shared_counterparty(ledger, ENTRY);
    CHECK_EQ_MEM(test, note.ptr, note.len, PAYEE, sizeof PAYEE - 1u);
}

static void t_a_cut_note_keeps_text_missing(ctest_t *test) {
    money_ledger_entry_added event;
    const money_ledger_shared_ledger *ledger;
    CHECK_EQ_I64(test, run(1), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    memcpy(&event, convert_money_kit_payload(MONEY_LEDGER_ENTRY_ADDED, 0), sizeof event);
    CHECK_EQ_U64(test, event.note_bytes, 0);
    CHECK_EQ_U64(test, event.text_missing, 1);
    ledger = convert_money_kit_state("money.ledger_shared");
    CHECK(test, ledger != NULL && money_ledger_shared_note_missing(ledger, ENTRY));
}

static void t_a_whole_note_short_of_note_len_is_missing(ctest_t *test) {
    convert_report report;
    money_ledger_entry_added event;
    old_ledger_entry_t old = entry_of(sizeof NOTE);
    kit_text text = {OLD_LEDGER_TEXT_SET, 0, ENTRY, OLD_LEDGER_TEXT_ENTRY_NOTE, NOTE, 255};
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_log(OLD_LEDGER_ENTRY_ADDED, 0, &old, sizeof old);
    kit_log_text(&text);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    memcpy(&event, convert_money_kit_payload(MONEY_LEDGER_ENTRY_ADDED, 0), sizeof event);
    CHECK_EQ_U64(test, event.note_bytes, 0);
    CHECK_EQ_U64(test, event.text_missing, 1);
}

static void t_entry_voided_carries_its_reason(ctest_t *test) {
    old_ledger_void_t old;
    money_ledger_entry_voided event;
    int found;
    memset(&old, 0, sizeof old);
    old.entry = ENTRY;
    old.voided_by = CLERK;
    old.voided_utc = STAMP + 5;
    old.number = 1;
    old.reason_len = 11;
    memcpy(old.reason, "wrong night", 11);
    found = kit_one(OLD_LEDGER_ENTRY_VOIDED, &old, sizeof old, MONEY_LEDGER_ENTRY_VOIDED);
    CHECK(test, found >= 0);
    if (found < 0) return;
    memcpy(&event, convert_money_kit_records[found].copy, sizeof event);
    CHECK_EQ_U64(test, convert_money_kit_records[found].bytes, sizeof event + 11u);
    CHECK_EQ_I64(test, convert_money_kit_records[found].head.time_us, (int64_t)(STAMP + 5) * 1000000);
    CHECK_EQ_U64(test, event.entry, ENTRY);
    CHECK_EQ_U64(test, event.voided_by, CLERK);
    CHECK_EQ_U64(test, event.number, 1);
    CHECK_EQ_U64(test, event.reason_bytes, 11);
    CHECK_EQ_MEM(test, convert_money_kit_records[found].copy + sizeof event, 11, "wrong night", 11);
}

static void t_count_recorded_joins_its_note(ctest_t *test) {
    old_ledger_count_t old = count_of(sizeof NOTE - 1u);
    kit_text text = {OLD_LEDGER_TEXT_SET, 0, COUNT, OLD_LEDGER_TEXT_COUNT_NOTE, NOTE, 255};
    money_ledger_count_recorded event;
    convert_report report;
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_log(OLD_LEDGER_COUNT_RECORDED, 0, &old, sizeof old);
    kit_log_text(&text);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0 && convert_money_kit_find(MONEY_LEDGER_COUNT_RECORDED, 0) >= 0);
    memcpy(&event, convert_money_kit_payload(MONEY_LEDGER_COUNT_RECORDED, 0), sizeof event);
    CHECK_EQ_I64(test, convert_money_kit_records[convert_money_kit_find(MONEY_LEDGER_COUNT_RECORDED, 0)].head.time_us, (int64_t)(STAMP + 60) * 1000000);
    CHECK_EQ_I64(test, event.counted_cents, 98765);
    CHECK_EQ_I64(test, event.book_cents, 98000);
    CHECK_EQ_I64(test, event.coins_cents, 765);
    CHECK_EQ_U64(test, event.pieces[8], 9);
    CHECK_EQ_U64(test, event.note_bytes, sizeof NOTE - 1u);
    CHECK_EQ_MEM(test, convert_money_kit_payload(MONEY_LEDGER_COUNT_RECORDED, 0) + sizeof event, sizeof NOTE - 1u, NOTE, sizeof NOTE - 1u);
}

static void t_ledger_rejected_maps_each_command(ctest_t *test) {
    for (uint16_t command = 0; command < 6; command++) {
        old_ledger_rejected_t old = {ENTRY, NIGHT, (uint16_t)(OLD_LEDGER_ADD_ENTRY + command), 4, 1, 77};
        money_ledger_rejected event;
        int found = kit_one(OLD_LEDGER_REJECTED, &old, sizeof old, MONEY_LEDGER_REJECTED);
        CHECK(test, found >= 0);
        if (found < 0) return;
        memcpy(&event, convert_money_kit_records[found].copy, sizeof event);
        CHECK_EQ_U64(test, event.command, command + 1u);
        CHECK_EQ_U64(test, event.subject, ENTRY);
        CHECK_EQ_U64(test, event.reason, 4);
        CHECK_EQ_U64(test, event.field, 1);
        CHECK_EQ_U64(test, event.import_key, 77);
    }
}

static void t_a_rejection_waits_behind_the_held_entry(ctest_t *test) {
    old_ledger_entry_t old = entry_of(sizeof NOTE - 1u);
    old_ledger_rejected_t rejected = {ENTRY, NIGHT, OLD_LEDGER_ADD_ENTRY + 1u, 15, 1, 0};
    kit_text text = {OLD_LEDGER_TEXT_SET, 0, ENTRY, OLD_LEDGER_TEXT_ENTRY_NOTE, NOTE, 255};
    convert_report report;
    money_ledger_entry_added added;
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_log(OLD_LEDGER_ENTRY_ADDED, 0, &old, sizeof old);
    convert_money_kit_log(OLD_LEDGER_REJECTED, 0, &rejected, sizeof rejected);
    kit_log_text(&text);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    CHECK(test, convert_money_kit_find(MONEY_LEDGER_ENTRY_ADDED, 0) < convert_money_kit_find(MONEY_LEDGER_REJECTED, 0));
    memcpy(&added, convert_money_kit_payload(MONEY_LEDGER_ENTRY_ADDED, 0), sizeof added);
    CHECK_EQ_U64(test, added.note_bytes, sizeof NOTE - 1u);
}

static void t_a_note_in_a_later_group_stops(ctest_t *test) {
    old_ledger_entry_t old = entry_of(sizeof NOTE - 1u);
    kit_text text = {OLD_LEDGER_TEXT_SET, 0, ENTRY, OLD_LEDGER_TEXT_ENTRY_NOTE, NOTE, 255};
    convert_report report;
    uint32_t corr;
    CHECK(test, convert_money_kit_reset());
    corr = convert_money_kit_log_called(CLERK, NOW);
    convert_money_kit_log(OLD_LEDGER_ENTRY_ADDED, corr, &old, sizeof old);
    text.corr = convert_money_kit_log_called(CLERK, NOW + 1);
    kit_log_text(&text);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.kind, MONEY_LEDGER_ENTRY_ADDED);
    CHECK_EQ_STR(test, report.field, "text_without_record");
    CHECK_EQ_U64(test, report.value, ENTRY);
}

static void t_bytes_after_the_counterparty_stop(ctest_t *test) {
    old_ledger_entry_t old = entry_of(0);
    convert_report report;
    old.counterparty[sizeof old.counterparty - 1u] = 'x';
    old.counterparty[sizeof PAYEE] = 0;
    old.counterparty[sizeof PAYEE + 2u] = 'y';
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_log(OLD_LEDGER_ENTRY_ADDED, 0, &old, sizeof old);
    CHECK_EQ_I64(test, convert_money_kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "counterparty");
    CHECK_EQ_U64(test, report.value, sizeof PAYEE - 1u);
}


static old_ledger_entry_t correction_of(uint8_t flags) {
    old_ledger_entry_t old = entry_of(0);
    memset(old.counterparty, 0, sizeof old.counterparty);
    old.entry = ENTRY + 1u;
    old.kind = OLD_LEDGER_KIND_CORRECTION;
    old.category = 10;
    old.flags = flags;
    return old;
}

static convert_rc run_count_then_correction(uint8_t flags, convert_report *report) {
    old_ledger_entry_t first = entry_of(0);
    old_ledger_count_t count = count_of(sizeof NOTE - 1u);
    old_ledger_entry_t correction = correction_of(flags);
    kit_text text = {OLD_LEDGER_TEXT_SET, 0, COUNT, OLD_LEDGER_TEXT_COUNT_NOTE, NOTE, 255};
    count.correction_entry = ENTRY + 1u;
    if (!convert_money_kit_reset()) return CONVERT_ARG;
    convert_money_kit_log(OLD_LEDGER_ENTRY_ADDED, 0, &first, sizeof first);
    convert_money_kit_log(OLD_LEDGER_COUNT_RECORDED, 0, &count, sizeof count);
    convert_money_kit_log(OLD_LEDGER_ENTRY_ADDED, 0, &correction, sizeof correction);
    kit_log_text(&text);
    return convert_money_kit_convert(report);
}

static void t_a_count_note_after_its_correction_entry_joins(ctest_t *test) {
    money_ledger_count_recorded event;
    money_ledger_entry_added added;
    convert_report report;
    int count_at;
    CHECK_EQ_I64(test, run_count_then_correction(4, &report), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    count_at = convert_money_kit_find(MONEY_LEDGER_COUNT_RECORDED, 0);
    CHECK(test, count_at > convert_money_kit_find(MONEY_LEDGER_ENTRY_ADDED, 0));
    CHECK(test, convert_money_kit_find(MONEY_LEDGER_ENTRY_ADDED, count_at) > count_at);
    memcpy(&event, convert_money_kit_payload(MONEY_LEDGER_COUNT_RECORDED, 0), sizeof event);
    CHECK_EQ_U64(test, event.note_bytes, sizeof NOTE - 1u);
    CHECK_EQ_U64(test, event.text_missing, 0);
    CHECK_EQ_MEM(test, convert_money_kit_payload(MONEY_LEDGER_COUNT_RECORDED, 0) + sizeof event, sizeof NOTE - 1u, NOTE, sizeof NOTE - 1u);
    memcpy(&added, convert_money_kit_payload(MONEY_LEDGER_ENTRY_ADDED, 1), sizeof added);
    CHECK_EQ_U64(test, added.entry, 2);
    CHECK_EQ_U64(test, added.kind, 5);
    CHECK_EQ_U64(test, added.note_bytes, 0);
}

static void t_an_entry_not_from_the_count_before_its_note_stops(ctest_t *test) {
    convert_report report;
    CHECK_EQ_I64(test, run_count_then_correction(0, &report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "text_without_record");
    CHECK_EQ_U64(test, report.value, COUNT);
}

CTEST_SUITE("money_convert_ledger", {"entry_added_moves_its_texts_to_the_tail", t_entry_added_moves_its_texts_to_the_tail},
            {"text_set_parts_join_the_note", t_text_set_parts_join_the_note},
            {"a_cut_note_keeps_text_missing", t_a_cut_note_keeps_text_missing},
            {"a_whole_note_short_of_note_len_is_missing", t_a_whole_note_short_of_note_len_is_missing},
            {"entry_voided_carries_its_reason", t_entry_voided_carries_its_reason},
            {"count_recorded_joins_its_note", t_count_recorded_joins_its_note},
            {"ledger_rejected_maps_each_command", t_ledger_rejected_maps_each_command},
            {"a_rejection_waits_behind_the_held_entry", t_a_rejection_waits_behind_the_held_entry},
            {"a_note_in_a_later_group_stops", t_a_note_in_a_later_group_stops},
            {"bytes_after_the_counterparty_stop", t_bytes_after_the_counterparty_stop},
            {"a_count_note_after_its_correction_entry_joins", t_a_count_note_after_its_correction_entry_joins},
            {"an_entry_not_from_the_count_before_its_note_stops", t_an_entry_not_from_the_count_before_its_note_stops})
