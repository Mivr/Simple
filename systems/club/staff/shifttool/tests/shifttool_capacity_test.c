#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static const char k_warning[] =
    "Warning: the shift store is full (704 events); events that start now keep following their series defaults.\n";

static bool put_shift(const char *text, uint8_t position) {
    shifts_put_t put;
    memset(&put, 0, sizeof put);
    put.position = position;
    return club_id_from_uuid_text(put.event, text, strlen(text)) && stfx_submit(SHIFTS_ADD, &put, sizeof put);
}

static bool put_note(const char *text, uint8_t slot) {
    shifts_note_t note;
    memset(&note, 0, sizeof note);
    note.position = STFX_DOOR;
    note.slot = slot;
    memcpy(note.text, "invented note", 13);
    return club_id_from_uuid_text(note.event, text, strlen(text)) && stfx_submit(SHIFTS_PUT_NOTE, &note, sizeof note);
}

static bool full_store(void) {
    char text[40];
    int n;
    if (!stfx_scene()) return false;
    for (n = 0; n < SHIFTS_EVENTS_CAP; n++) {
        snprintf(text, sizeof text, "c3000000-0000-4000-8000-00000000%04x", n);
        if (!stfx_event(text, "2027-02-01", 22, 0, 60, "", NULL) || !put_shift(text, STFX_DOOR)) return false;
        if (!stfx_drop_event(text)) return false;
    }
    return shifts_store_full(stfx_staff());
}

static void t_a_full_store_refuses_new_events_and_warns(ctest_t *t) {
    bool is_error = false;
    const char *text;
    CHECK(t, full_store());
    CHECK_EQ_STR(t, stfx_call("add_shift", "{\"date\":\"2026-12-06\",\"position\":\"door\"}", &is_error),
                 "Refused: the shift store is full (704 events).\n");
    CHECK(t, is_error);
    text = stfx_call("list_shifts", "{\"date\":\"2026-12-06\"}", &is_error);
    CHECK(t, !is_error);
    CHECK(t, strlen(text) > sizeof k_warning && !strcmp(text + strlen(text) - (sizeof k_warning - 1u), k_warning));
    stfx_set_caller(STFX_ALEX);
    text = stfx_call("my_shifts", NULL, &is_error);
    CHECK_EQ_STR(t, text, "0 upcoming shifts for Alex Example (#1).\nWarning: the shift store is full (704 events); "
                          "events that start now keep following their series defaults.\n");
}

static bool full_notes(void) {
    char text[40], date[16];
    int n, slot;
    if (!stfx_scene()) return false;
    for (n = 0; n < SHIFTS_NOTES_CAP / SHIFTS_PER_EVENT; n++) {
        snprintf(text, sizeof text, "d4000000-0000-4000-8000-0000000000%02d", n);
        snprintf(date, sizeof date, "2027-03-%02d", n % 28 + 1);
        if (!stfx_event(text, date, 22 - n / 28, 0, 60, "Note Night", NULL)) return false;
        for (slot = 1; slot <= SHIFTS_PER_EVENT; slot++) {
            if (!put_shift(text, STFX_DOOR) || !put_note(text, (uint8_t)slot)) return false;
        }
    }
    return stfx_staff()->n_notes == SHIFTS_NOTES_CAP;
}

static void t_a_full_note_store_refuses_a_new_note_before_any_change(ctest_t *t) {
    bool is_error = false;
    size_t mark;
    CHECK(t, full_notes());
    mark = stfx_log_len();
    CHECK_EQ_STR(t,
                 stfx_call("assign_shift",
                           "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"person\":1,"
                           "\"note\":\"one more\"}",
                           &is_error),
                 "Refused: the note store is full (512 notes); clear notes with an empty note.\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, stfx_call("add_shift", "{\"date\":\"2026-12-06\",\"position\":\"door\",\"note\":\"x\"}", &is_error),
                 "Refused: the note store is full (512 notes); clear notes with an empty note.\n");
    CHECK_EQ_U64(t, stfx_log_len(), mark);
    CHECK(t, strstr(stfx_call("assign_shift",
                              "{\"event_id\":\"d4000000-0000-4000-8000-000000000000\",\"position\":\"door\",\"slot\":3,"
                              "\"person\":1,\"note\":\"changed note\"}",
                              &is_error),
                    "Assigned Alex Example (#1) to door 3.\nNote set.\n") != NULL);
    CHECK(t, !is_error);
}

static void t_a_sixty_fifth_series_with_defaults_is_refused(ctest_t *t) {
    static const shifts_line_t line[] = {{STFX_DJ, 1, 0, 0}};
    bool is_error = false;
    char text[40];
    int n;
    CHECK(t, stfx_scene());
    CHECK(t, stfx_defaults(STFX_QUIET, line, 1));
    for (n = 0; n < SHIFTS_SERIES_CAP - 2; n++) {
        snprintf(text, sizeof text, "e5000000-0000-4000-8000-0000000000%02d", n);
        CHECK(t, stfx_series(text, "Invented Series") && stfx_defaults(text, line, 1));
    }
    CHECK(t, stfx_drop_series("e5000000-0000-4000-8000-000000000000"));
    CHECK(t, stfx_series("e5000000-0000-4000-8000-000000000099", "One Too Many"));
    CHECK_EQ_STR(t,
                 stfx_call("set_default_shifts",
                           "{\"series_id\":\"e5000000-0000-4000-8000-000000000099\",\"shifts\":[{\"position\":\"dj\"}]}",
                           &is_error),
                 "Refused: 64 series have default shifts already; clear one with an empty list.\n");
    CHECK(t, is_error);
}

CTEST_SUITE("shifttool_capacity",
            {"a_full_store_refuses_new_events_and_warns", t_a_full_store_refuses_new_events_and_warns},
            {"a_full_note_store_refuses_a_new_note_before_any_change",
             t_a_full_note_store_refuses_a_new_note_before_any_change},
            {"a_sixty_fifth_series_with_defaults_is_refused", t_a_sixty_fifth_series_with_defaults_is_refused})
