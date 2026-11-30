#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT };

static lgfx_store_t g_store;
static char g_note[LGFX_NOTE_BYTES];
static char g_other[LGFX_NOTE_BYTES];

static const char k_short_note[] = "lemons and limes for the bar";
static const char k_mixed_note[] =
    "\xd0\x9f\xd0\xbb\xd0\xb0\xd1\x89\xd0\xb0\xd0\xbd\xd0\xb5 \xd0\xbd\xd0\xb0 \xd0\xb4\xd0\xbe\xd1\x81\xd1\x82"
    "\xd0\xb0\xd0\xb2\xd1\x87\xd0\xb8\xd0\xba: two crates of tonic water, one of soda, \xd0\xbb\xd0\xb5\xd0\xb4 "
    "\xd0\xb8 \xd0\xbb\xd0\xb8\xd0\xbc\xd0\xbe\xd0\xbd\xd0\xb8 for the bar, paid from the drawer";

static uint32_t entry_with_note_len(size_t note_len) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, 1850, NIGHT);
    entry.note_len = (uint16_t)note_len;
    return lgfx_add(&g_store, &entry);
}

static uint8_t put_part(const uint8_t owner[TEXTPARTS_OWNER_BYTES], uint8_t field, const char *text, size_t part) {
    textparts_part_t made = lgfx_part(owner, field, text, part);
    unsigned facts = lgfx_send(&g_store, LEDGER_PUT_TEXT, &made, sizeof made);
    if (facts == 0) return LGFX_NO_FACT;
    return lgfx_fact(0)->h.type == LEDGER_TEXT_SET ? 0 : lgfx_reason(lgfx_fact(0));
}

static uint8_t put_raw(const textparts_part_t *part) {
    if (lgfx_send(&g_store, LEDGER_PUT_TEXT, part, sizeof *part) == 0) return LGFX_NO_FACT;
    return lgfx_fact(0)->h.type == LEDGER_TEXT_SET ? 0 : lgfx_reason(lgfx_fact(0));
}

static void copy_note(char *out, const char *text) {
    memset(out, 0, LGFX_NOTE_BYTES);
    memcpy(out, text, strlen(text));
}

static void t_a_note_arrives_in_parts_and_is_shown_once_complete(ctest_t *t) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    size_t parts, part;
    lgfx_reset(&g_store);
    copy_note(g_note, lgfx_repeat("cash for the lemon stall, ", 5));
    parts = textparts_count(lgfx_str(g_note));
    CHECK_EQ_U64(t, parts, 3);
    CHECK_EQ_U64(t, entry_with_note_len(strlen(g_note)), 1);
    lgfx_owner_id(owner, 1);
    for (part = 0; part < parts; part++) {
        CHECK(t, !ledger_note_complete(&g_store.texts, 1));
        CHECK_EQ_U64(t, ledger_note(&g_store.texts, 1).len, 0);
        CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, part), 0);
        CHECK_EQ_U64(t, lgfx_text_set(lgfx_fact(0)).field, LEDGER_TEXT_ENTRY_NOTE);
        CHECK_EQ_MEM(t, lgfx_text_set(lgfx_fact(0)).owner, 16, owner, 16);
    }
    CHECK(t, ledger_note_complete(&g_store.texts, 1));
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 1), g_note));
    CHECK(t, lgfx_str_is(ledger_counterparty(&g_store.texts, 1), "Lemon Stall"));
}

static void t_a_768_byte_cyrillic_note_round_trips_in_its_parts(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, 4000, NIGHT);
    lgfx_reset(&g_store);
    copy_note(g_note, lgfx_repeat("\xd0\x96", 384));
    CHECK_EQ_U64(t, strlen(g_note), LEDGER_NOTE_MAX);
    CHECK_EQ_U64(t, textparts_count(lgfx_str(g_note)), 15);
    CHECK_EQ_U64(t, lgfx_add_noted(&g_store, &entry, g_note), 1);
    CHECK(t, ledger_note_complete(&g_store.texts, 1));
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 1), g_note));
    CHECK_EQ_U64(t, g_store.texts.used, strlen("Lemon Stall") + LEDGER_NOTE_MAX);
}

static void t_a_mixed_note_is_cut_on_character_boundaries(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, 4000, NIGHT);
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    size_t part, parts = textparts_count(lgfx_str(k_mixed_note));
    lgfx_reset(&g_store);
    CHECK(t, parts >= 3);
    entry.note_len = (uint16_t)strlen(k_mixed_note);
    CHECK_EQ_U64(t, lgfx_add(&g_store, &entry), 1);
    lgfx_owner_id(owner, 1);
    for (part = 0; part < parts; part++) {
        textparts_part_t made = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_mixed_note, part);
        CHECK(t, textparts_part_ok(&made));
        CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_mixed_note, part), 0);
    }
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 1), k_mixed_note));
}

static void t_parts_out_of_order_are_refused(ctest_t *t) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    lgfx_reset(&g_store);
    copy_note(g_note, lgfx_repeat("cash for the lemon stall, ", 5));
    CHECK_EQ_U64(t, entry_with_note_len(strlen(g_note)), 1);
    lgfx_owner_id(owner, 1);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 1), LEDGER_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 0), 0);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 2), LEDGER_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 0), 0);
    CHECK(t, !ledger_note_complete(&g_store.texts, 1));
}

static void t_a_part_beyond_note_len_or_a_short_last_part_is_refused(ctest_t *t) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    lgfx_reset(&g_store);
    copy_note(g_note, lgfx_repeat("cash for the lemon stall, ", 4));
    CHECK_EQ_U64(t, entry_with_note_len(60), 1);
    CHECK_EQ_U64(t, entry_with_note_len(strlen(g_note) + 1), 2);
    lgfx_owner_id(owner, 1);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 0), 0);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 1), LEDGER_REJECT_TEXT_ORDER);
    lgfx_owner_id(owner, 2);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 0), 0);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 1), LEDGER_REJECT_TEXT_ORDER);
    CHECK(t, !ledger_note_complete(&g_store.texts, 2));
}

static void t_a_part_without_a_note_or_for_an_unknown_owner_is_refused(ctest_t *t) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    ledger_rejected_t rejected;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, entry_with_note_len(0), 1);
    lgfx_owner_id(owner, 1);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_short_note, 0), LEDGER_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_COUNT_NOTE, k_short_note, 0), LEDGER_REJECT_UNKNOWN);
    lgfx_owner_id(owner, 5);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_short_note, 0), LEDGER_REJECT_UNKNOWN);
    rejected = lgfx_rejected(lgfx_fact(0));
    CHECK_EQ_U64(t, rejected.id, 5);
    CHECK_EQ_U64(t, rejected.field, LEDGER_TEXT_ENTRY_NOTE);
    CHECK_EQ_U64(t, rejected.command, LEDGER_PUT_TEXT);
    lgfx_owner_import(owner, NIGHT, 4);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_IMPORTED_ENTRY_NOTE, k_short_note, 0), LEDGER_REJECT_UNKNOWN);
    CHECK_EQ_U64(t, lgfx_rejected(lgfx_fact(0)).import_key, 4);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_IMPORTED_COUNT_NOTE, k_short_note, 0), LEDGER_REJECT_UNKNOWN);
}

static void t_malformed_parts_fields_and_owners_are_bad_fields(ctest_t *t) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    textparts_part_t part;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, entry_with_note_len(strlen(k_short_note)), 1);
    lgfx_owner_id(owner, 1);
    CHECK_EQ_U64(t, put_part(owner, 0, k_short_note, 0), LEDGER_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, put_part(owner, 5, k_short_note, 0), LEDGER_REJECT_BAD_FIELD);
    part = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_short_note, 0);
    part.text[40] = 'x';
    CHECK_EQ_U64(t, put_raw(&part), LEDGER_REJECT_BAD_FIELD);
    part = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_short_note, 0);
    part.text[0] = (char)0xFF;
    CHECK_EQ_U64(t, put_raw(&part), LEDGER_REJECT_BAD_FIELD);
    part = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_short_note, 0);
    part.part = 1;
    CHECK_EQ_U64(t, put_raw(&part), LEDGER_REJECT_BAD_FIELD);
    part = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_short_note, 0);
    part.owner[8] = 1;
    CHECK_EQ_U64(t, put_raw(&part), LEDGER_REJECT_BAD_FIELD);
    lgfx_owner_id(owner, 0);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_short_note, 0), LEDGER_REJECT_BAD_FIELD);
    lgfx_owner_import(owner, NIGHT, 1);
    owner[12] = 1;
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_IMPORTED_ENTRY_NOTE, k_short_note, 0), LEDGER_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, g_store.texts.n_refused, 0);
}

static void t_part_zero_restarts_an_incomplete_note(ctest_t *t) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    size_t part;
    lgfx_reset(&g_store);
    copy_note(g_note, lgfx_repeat("cash for the lemon stall, ", 5));
    copy_note(g_other, lgfx_repeat("paid the van to the market ", 5));
    g_other[strlen(g_note)] = 0;
    CHECK_EQ_U64(t, strlen(g_other), strlen(g_note));
    CHECK_EQ_U64(t, entry_with_note_len(strlen(g_note)), 1);
    lgfx_owner_id(owner, 1);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 0), 0);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 1), 0);
    for (part = 0; part < 3; part++) CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_other, part), 0);
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 1), g_other));
}

static void t_a_complete_note_again_is_nothing_and_changed_is_text_done(ctest_t *t) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    lgfx_reset(&g_store);
    copy_note(g_note, lgfx_repeat("cash for the lemon stall, ", 5));
    copy_note(g_other, g_note);
    g_other[60] = 'X';
    CHECK_EQ_U64(t, entry_with_note_len(strlen(g_note)), 1);
    lgfx_owner_id(owner, 1);
    CHECK_EQ_U64(t, lgfx_send_note(&g_store, owner, LEDGER_TEXT_ENTRY_NOTE, g_note), 3);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 1), LGFX_NO_FACT);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, 0), LGFX_NO_FACT);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_other, 1), LEDGER_REJECT_TEXT_DONE);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_short_note, 0), LEDGER_REJECT_TEXT_DONE);
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 1), g_note));
}

static bool import_noted_pair(void) {
    ledger_entry_t entry = lgfx_imported(LEDGER_OUT, 1200, NIGHT, 3);
    ledger_count_t count = lgfx_imported_count(NIGHT, 4, 0);
    lgfx_reset(&g_store);
    entry.note_len = (uint16_t)strlen(k_short_note);
    count.note_len = (uint16_t)strlen(k_mixed_note);
    return lgfx_import(&g_store, &entry) == 1 && lgfx_record(&g_store, &count) == 1;
}

static void t_imported_owners_resolve_to_entry_and_count_ids(ctest_t *t) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES], expected[TEXTPARTS_OWNER_BYTES];
    CHECK(t, import_noted_pair());
    lgfx_owner_import(owner, NIGHT, 3);
    CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_IMPORTED_ENTRY_NOTE, k_short_note, 0), 0);
    lgfx_owner_id(expected, 1);
    CHECK_EQ_U64(t, lgfx_text_set(lgfx_fact(0)).field, LEDGER_TEXT_ENTRY_NOTE);
    CHECK_EQ_MEM(t, lgfx_text_set(lgfx_fact(0)).owner, 16, expected, 16);
    lgfx_owner_import(owner, NIGHT, 4);
    CHECK_EQ_U64(t, lgfx_send_note(&g_store, owner, LEDGER_TEXT_IMPORTED_COUNT_NOTE, k_mixed_note),
                 textparts_count(lgfx_str(k_mixed_note)));
    CHECK_EQ_U64(t, lgfx_text_set(lgfx_fact(0)).field, LEDGER_TEXT_COUNT_NOTE);
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 1), k_short_note));
    CHECK(t, lgfx_str_is(ledger_count_note(&g_store.texts, 1), k_mixed_note));
    CHECK(t, ledger_count_note_complete(&g_store.texts, 1));
}

static void t_a_note_whose_parts_never_complete_stays_incomplete(ctest_t *t) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 2500, NIGHT);
    size_t part, parts;
    lgfx_reset(&g_store);
    copy_note(g_note, lgfx_repeat("\xd0\x96 and change, ", 12));
    parts = textparts_count(lgfx_str(g_note));
    CHECK(t, parts >= 3);
    CHECK_EQ_U64(t, entry_with_note_len(strlen(g_note)), 1);
    lgfx_owner_id(owner, 1);
    for (part = 0; part + 1 < parts; part++) CHECK_EQ_U64(t, put_part(owner, LEDGER_TEXT_ENTRY_NOTE, g_note, part), 0);
    CHECK_EQ_U64(t, lgfx_add_noted(&g_store, &entry, k_short_note), 2);
    CHECK(t, !ledger_note_complete(&g_store.texts, 1));
    CHECK_EQ_U64(t, ledger_note(&g_store.texts, 1).len, 0);
    CHECK(t, lgfx_str_is(ledger_counterparty(&g_store.texts, 1), "Lemon Stall"));
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 2), k_short_note));
    CHECK_EQ_U64(t, g_store.texts.entries[0].state.next_part, parts - 1);
}

static void t_cyrillic_counterparty_and_reason_round_trip_at_their_limits(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, 3000, NIGHT);
    ledger_void_t voiding;
    lgfx_reset(&g_store);
    copy_note(g_note, lgfx_repeat("\xd0\x94", 16));
    memcpy(entry.counterparty, g_note, LEDGER_COUNTERPARTY_MAX);
    CHECK_EQ_U64(t, lgfx_add(&g_store, &entry), 1);
    CHECK(t, lgfx_str_is(ledger_counterparty(&g_store.texts, 1), g_note));
    copy_note(g_other, lgfx_repeat("\xd0\x91", 26));
    voiding = lgfx_voiding(1, g_other);
    CHECK_EQ_U64(t, voiding.reason_len, LEDGER_REASON_MAX);
    CHECK_EQ_U64(t, lgfx_send(&g_store, LEDGER_VOID_ENTRY, &voiding, sizeof voiding), 1);
    CHECK(t, lgfx_str_is(ledger_void_reason(&g_store.ledger, &g_store.texts, 1), g_other));
    CHECK_EQ_U64(t, g_store.texts.used, LEDGER_COUNTERPARTY_MAX + LEDGER_REASON_MAX);
}

CTEST_SUITE("ledger_text",
    {"a_note_arrives_in_parts_and_is_shown_once_complete", t_a_note_arrives_in_parts_and_is_shown_once_complete},
    {"a_768_byte_cyrillic_note_round_trips_in_its_parts", t_a_768_byte_cyrillic_note_round_trips_in_its_parts},
    {"a_mixed_note_is_cut_on_character_boundaries", t_a_mixed_note_is_cut_on_character_boundaries},
    {"parts_out_of_order_are_refused", t_parts_out_of_order_are_refused},
    {"a_part_beyond_note_len_or_a_short_last_part_is_refused",
     t_a_part_beyond_note_len_or_a_short_last_part_is_refused},
    {"a_part_without_a_note_or_for_an_unknown_owner_is_refused",
     t_a_part_without_a_note_or_for_an_unknown_owner_is_refused},
    {"malformed_parts_fields_and_owners_are_bad_fields", t_malformed_parts_fields_and_owners_are_bad_fields},
    {"part_zero_restarts_an_incomplete_note", t_part_zero_restarts_an_incomplete_note},
    {"a_complete_note_again_is_nothing_and_changed_is_text_done",
     t_a_complete_note_again_is_nothing_and_changed_is_text_done},
    {"imported_owners_resolve_to_entry_and_count_ids", t_imported_owners_resolve_to_entry_and_count_ids},
    {"a_note_whose_parts_never_complete_stays_incomplete", t_a_note_whose_parts_never_complete_stays_incomplete},
    {"cyrillic_counterparty_and_reason_round_trip_at_their_limits",
     t_cyrillic_counterparty_and_reason_round_trip_at_their_limits})
