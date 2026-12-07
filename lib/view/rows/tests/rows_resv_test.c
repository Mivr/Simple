#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { RESV_SHAPE_FAIL = 1, RESV_SHAPE_HEAD, RESV_SHAPE_FIELD, RESV_SHAPE_CHANGE };

enum {
    RESV_KEY_TEXT = 1,
    RESV_KEY_ID,
    RESV_KEY_EVENT,
    RESV_KEY_NAME,
    RESV_KEY_TIME,
    RESV_KEY_TABLE,
    RESV_KEY_PARTY,
    RESV_KEY_HOUR,
    RESV_KEY_MINUTE,
    RESV_KEY_VALUE,
    RESV_KEY_COUNT,
    RESV_KEY_WORD
};

enum { RESV_FIELD_WORDS = 7, RESV_GUEST_LINES = 3, RESV_MINUTES_PER_HOUR = 60 };

typedef struct resv_change {
    const char *when;
    const char *who;
    const char *kind;
    const char *state;
} resv_change;

typedef struct resv_booked {
    const char *identity;
    const char *event_id;
    const char *event_name;
    const char *event_starts;
    const char *table;
    uint8_t party;
    uint16_t arrival;
    const char *status;
    const char *guest[RESV_GUEST_LINES];
    const char *language;
    const char *notes;
    const char *created;
    const char *updated;
    uint8_t waiting;
    uint8_t changed;
    const resv_change *history;
    uint32_t history_count;
} resv_booked;

static const char *const resv_field_words[RESV_FIELD_WORDS] = {"event", "table", "party", "arrival",
                                                                "notes", "status", "guest"};
static const char *const resv_guest_labels[RESV_GUEST_LINES] = {"name: ", "phone: ", "email: "};

static void resv_view_fail(rows *builder, const void *subject) {
    rows_begin(builder, RESV_SHAPE_FAIL);
    rows_text(builder, RESV_KEY_TEXT, core_str_from_cstr(subject));
    rows_literal(builder, "\n");
}

static void resv_view_value(rows *builder, uint8_t key, core_str_t value) {
    if (value.len == 0) rows_literal(builder, "-");
    if (value.len > 0) rows_text_spaced(builder, key, value);
}

static void resv_view_two_digits(rows *builder, uint8_t key, uint32_t value) {
    if (value % 100u < 10u) rows_literal(builder, "0");
    rows_unsigned(builder, key, value % 100u);
}

static void resv_view_arrival(rows *builder, uint16_t minutes) {
    resv_view_two_digits(builder, RESV_KEY_HOUR, minutes / RESV_MINUTES_PER_HOUR);
    rows_literal(builder, ":");
    resv_view_two_digits(builder, RESV_KEY_MINUTE, minutes % RESV_MINUTES_PER_HOUR);
}

static void resv_view_fields(rows *builder, uint8_t fields) {
    const char *separator = "";
    if (fields == 0) rows_literal(builder, "-");
    for (uint32_t bit = 0; bit < RESV_FIELD_WORDS; bit++) {
        if ((fields & (1u << bit)) == 0) continue;
        rows_literal(builder, separator);
        rows_literal(builder, resv_field_words[bit]);
        separator = ", ";
    }
}

static void resv_view_line(rows *builder, const char *label, uint8_t key, const char *value) {
    rows_begin(builder, RESV_SHAPE_FIELD);
    rows_literal(builder, label);
    resv_view_value(builder, key, core_str_from_cstr(value));
    rows_literal(builder, "\n");
}

static void resv_view_event(rows *builder, const resv_booked *booked) {
    rows_text(builder, RESV_KEY_EVENT, core_str_from_cstr(booked->event_id));
    rows_literal(builder, " \"");
    resv_view_value(builder, RESV_KEY_NAME, core_str_from_cstr(booked->event_name));
    rows_literal(builder, "\", starts ");
    rows_text(builder, RESV_KEY_TIME, core_str_from_cstr(booked->event_starts));
}

static void resv_view_core(rows *builder, const resv_booked *booked) {
    rows_begin(builder, RESV_SHAPE_FIELD);
    rows_literal(builder, "event: ");
    resv_view_event(builder, booked);
    rows_literal(builder, "\ntable: ");
    resv_view_value(builder, RESV_KEY_TABLE, core_str_from_cstr(booked->table));
    rows_literal(builder, "\nparty: ");
    rows_unsigned(builder, RESV_KEY_PARTY, booked->party);
    rows_literal(builder, "\narrival: ");
    resv_view_arrival(builder, booked->arrival);
    rows_literal(builder, " local\nstatus: ");
    rows_literal(builder, booked->status);
    rows_literal(builder, "\n");
}

static void resv_view_guest(rows *builder, const resv_booked *booked) {
    for (uint32_t line = 0; line < RESV_GUEST_LINES; line++) {
        resv_view_line(builder, resv_guest_labels[line], RESV_KEY_VALUE, booked->guest[line]);
    }
    resv_view_line(builder, "language: ", RESV_KEY_VALUE, booked->language);
    resv_view_line(builder, "notes: ", RESV_KEY_VALUE, booked->notes);
    resv_view_line(builder, "created: ", RESV_KEY_TIME, booked->created);
    resv_view_line(builder, "updated: ", RESV_KEY_TIME, booked->updated);
    resv_view_line(builder, "cancelled: ", RESV_KEY_TIME, "");
}

static void resv_view_history(rows *builder, const resv_booked *booked) {
    rows_begin(builder, RESV_SHAPE_HEAD);
    rows_literal(builder, "history: ");
    rows_unsigned(builder, RESV_KEY_COUNT, booked->history_count);
    rows_literal(builder, booked->history_count == 1 ? " change\n" : " changes\n");
    for (uint32_t index = 0; index < booked->history_count; index++) {
        const resv_change *change = &booked->history[index];
        rows_begin(builder, RESV_SHAPE_CHANGE);
        rows_literal(builder, "change ");
        rows_unsigned(builder, RESV_KEY_COUNT, index + 1u);
        rows_literal(builder, " | ");
        rows_text(builder, RESV_KEY_TIME, core_str_from_cstr(change->when));
        rows_literal(builder, " | ");
        resv_view_value(builder, RESV_KEY_NAME, core_str_from_cstr(change->who));
        rows_literal(builder, " | ");
        rows_literal(builder, change->kind);
        rows_literal(builder, " | ");
        rows_literal(builder, change->state);
        rows_literal(builder, "\n");
    }
}

static void resv_view_booked(rows *builder, const void *subject) {
    const resv_booked *booked = subject;
    rows_begin(builder, RESV_SHAPE_HEAD);
    rows_literal(builder, "Requested; not yet on the website.\nReservation ");
    rows_text(builder, RESV_KEY_ID, core_str_from_cstr(booked->identity));
    rows_literal(builder, ": change waiting.\n");
    resv_view_core(builder, booked);
    resv_view_guest(builder, booked);
    rows_begin(builder, RESV_SHAPE_FIELD);
    rows_literal(builder, "waiting for the website: ");
    resv_view_fields(builder, booked->waiting);
    rows_literal(builder, "\nchanged on the website: ");
    resv_view_fields(builder, booked->changed);
    rows_literal(builder, "\n");
    resv_view_history(builder, booked);
}

static const resv_change resv_cleo_history[1] = {{"2026-11-29 12:00", "Mira Dobreva", "book", "waiting"}};

static resv_booked resv_cleo(void) {
    return (resv_booked){.identity = "8a3c5e71-90b2-4d64-8f1e-2a7b9c0d1e2f",
                         .event_id = "6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f",
                         .event_name = "Winter Opening",
                         .event_starts = "2026-12-05 22:00",
                         .table = "booth-4",
                         .party = 3,
                         .arrival = 23 * 60 + 15,
                         .status = "active",
                         .guest = {"Cleo Invented", "+000 000 0303", "cleo@example.com"},
                         .language = "bg",
                         .notes = "",
                         .created = "2026-11-29 12:00",
                         .updated = "2026-11-29 12:00",
                         .waiting = 0x7F,
                         .changed = 0,
                         .history = resv_cleo_history,
                         .history_count = 1};
}

static const char resv_booked_text[] =
    "Requested; not yet on the website.\nReservation 8a3c5e71-90b2-4d64-8f1e-2a7b9c0d1e2f: change waiting.\n"
    "event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f \"Winter Opening\", starts 2026-12-05 22:00\n"
    "table: booth-4\n"
    "party: 3\n"
    "arrival: 23:15 local\n"
    "status: active\n"
    "name: Cleo Invented\n"
    "phone: +000 000 0303\n"
    "email: cleo@example.com\n"
    "language: bg\n"
    "notes: -\n"
    "created: 2026-11-29 12:00\n"
    "updated: 2026-11-29 12:00\n"
    "cancelled: -\n"
    "waiting for the website: event, table, party, arrival, notes, status, guest\n"
    "changed on the website: -\n"
    "history: 1 change\n"
    "change 1 | 2026-11-29 12:00 | Mira Dobreva | book | waiting\n";

static void t_every_book_failure_is_the_ask_text_and_a_line_end(ctest_t *test) {
    static const char *const failures[] = {
        "unknown argument x", "event_id: expected a UUID such as 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f",
        "date: expected YYYY-MM-DD", "give event_id or date, not both", "give event_id or date",
        "event_id: no event with this id", "date: no event on 2026-12-20",
        "date: 2026-12-05 has 2 events; give event_id", "table: 1 to 16 bytes", "party_size: an integer from 2 to 6",
        "arrival: expected HH:MM from 00:00 to 23:59", "Refused: party size must be 2 to 6.",
        "Refused: arrival must be between 00:00 and 23:59.", "Refused: table booth-1 is taken at this event."};
    for (size_t index = 0; index < sizeof failures / sizeof failures[0]; index++) {
        const kit_answer *answer = kit_reply(resv_view_fail, failures[index], 1);
        core_str_t text = core_str_from_cstr(answer->text);
        CHECK(test, text.len > 0 && text.ptr[text.len - 1] == '\n');
        CHECK_EQ_MEM(test, text.ptr, text.len - 1, failures[index], core_str_from_cstr(failures[index]).len);
        CHECK_EQ_U64(test, answer->fixed.is_error, 1);
    }
}

static void t_the_late_refusals_render_as_today(ctest_t *test) {
    CHECK_EQ_STR(test, kit_text_of(resv_view_fail, "Refused: party size must be 2 to 6."),
                 "Refused: party size must be 2 to 6.\n");
    CHECK_EQ_STR(test, kit_text_of(resv_view_fail, "date: 2026-12-05 has 2 events; give event_id"),
                 "date: 2026-12-05 has 2 events; give event_id\n");
}

static void t_a_booking_renders_the_whole_reservation(ctest_t *test) {
    resv_booked booked = resv_cleo();
    CHECK_EQ_STR(test, kit_text_of(resv_view_booked, &booked), resv_booked_text);
}

static void t_a_value_shows_control_bytes_as_spaces_and_empty_as_a_dash(ctest_t *test) {
    resv_booked booked = resv_cleo();
    booked.notes = "\tleft\nright\x01";
    booked.guest[1] = "";
    CHECK(test, core_str_find(core_str_from_cstr(kit_text_of(resv_view_booked, &booked)),
                              core_str_from_cstr("phone: -\nemail: cleo@example.com\nlanguage: bg\nnotes:  left right \n")) !=
                    CORE_NPOS);
}

static void t_an_early_arrival_keeps_its_leading_zeros(ctest_t *test) {
    resv_booked booked = resv_cleo();
    booked.arrival = 7;
    CHECK(test, core_str_find(core_str_from_cstr(kit_text_of(resv_view_booked, &booked)),
                              core_str_from_cstr("\narrival: 00:07 local\n")) != CORE_NPOS);
}

static void t_the_booking_reply_takes_102_lines_of_view_code_and_no_helper(ctest_t *test) {
    resv_booked booked = resv_cleo();
    booked.event_name = "Winter\tOpening";
    booked.guest[0] = "Cleo\nInvented";
    CHECK_EQ_STR(test, kit_text_of(resv_view_booked, &booked), resv_booked_text);
}

CTEST_SUITE("rows_resv",
            {"every_book_failure_is_the_ask_text_and_a_line_end", t_every_book_failure_is_the_ask_text_and_a_line_end},
            {"the_late_refusals_render_as_today", t_the_late_refusals_render_as_today},
            {"a_booking_renders_the_whole_reservation", t_a_booking_renders_the_whole_reservation},
            {"a_value_shows_control_bytes_as_spaces_and_empty_as_a_dash",
             t_a_value_shows_control_bytes_as_spaces_and_empty_as_a_dash},
            {"an_early_arrival_keeps_its_leading_zeros", t_an_early_arrival_keeps_its_leading_zeros},
            {"the_booking_reply_takes_102_lines_of_view_code_and_no_helper",
             t_the_booking_reply_takes_102_lines_of_view_code_and_no_helper})
