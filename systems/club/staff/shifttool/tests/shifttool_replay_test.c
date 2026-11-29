#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

enum { OLD_FACTS = 9, OLD_REFUSED_REPEAT = 6, FACT_BYTES = 72 };

typedef struct {
    uint16_t type;
    size_t bytes;
    unsigned char payload[FACT_BYTES];
} old_fact_t;

static old_fact_t g_old[OLD_FACTS];
static shifts_slice_t g_before;
static shifts_slice_t g_folded;
static char g_arguments[512];

static const char k_note[] = "spare key at the door";

static void put_fact(size_t item, uint16_t type, const void *payload, size_t bytes) {
    g_old[item].type = type;
    g_old[item].bytes = bytes;
    memcpy(g_old[item].payload, payload, bytes);
}

static bool row_set(const char *event, shifts_row_t row, shifts_row_set_t *set) {
    memset(set, 0, sizeof *set);
    set->row = row;
    return club_id_from_uuid_text(set->event, event, strlen(event));
}

static shifts_row_t row(uint8_t position, uint8_t flags, uint32_t person, int16_t start, int16_t end, int32_t pay) {
    shifts_row_t made;
    memset(&made, 0, sizeof made);
    made.position = position;
    made.slot = 1;
    made.flags = flags;
    made.person = person;
    made.start_offset = start;
    made.end_offset = end;
    made.pay_cents = pay;
    return made;
}

static bool old_sunday(void) {
    static const uint8_t door_flags = SHIFTS_ROW_ADDED | SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED;
    shifts_row_set_t set;
    shifts_note_t note;
    shifts_key_t key;
    if (!row_set(STFX_SUN, row(STFX_DOOR, door_flags, 0, 225, 420, 8000), &set)) return false;
    put_fact(0, SHIFTS_ROW_SET, &set, sizeof set);
    memset(&note, 0, sizeof note);
    memcpy(note.event, set.event, CLUB_ID_BYTES);
    note.position = STFX_DOOR;
    note.slot = 1;
    memcpy(note.text, k_note, sizeof k_note - 1u);
    put_fact(1, SHIFTS_NOTE_SET, &note, sizeof note);
    set.row.person = STFX_ALEX;
    put_fact(2, SHIFTS_ROW_SET, &set, sizeof set);
    set.row.person = 0;
    put_fact(3, SHIFTS_ROW_SET, &set, sizeof set);
    memset(&key, 0, sizeof key);
    memcpy(key.event, set.event, CLUB_ID_BYTES);
    key.position = STFX_DOOR;
    key.slot = 1;
    put_fact(4, SHIFTS_ROW_DROPPED, &key, sizeof key);
    return true;
}

static bool old_friday(void) {
    shifts_row_set_t set;
    shifts_rejected_t twice;
    if (!row_set(STFX_FRI, row(STFX_BARMAN, 0, STFX_ALEX, -60, 60, SHIFTS_NO_PAY), &set)) return false;
    put_fact(5, SHIFTS_ROW_SET, &set, sizeof set);
    memset(&twice, 0, sizeof twice);
    memcpy(twice.id, set.event, CLUB_ID_BYTES);
    twice.command = SHIFTS_ASSIGN;
    twice.reason = SHIFTS_REJECT_TWICE;
    twice.position = STFX_BARMAN;
    twice.slot = 1;
    twice.person = STFX_ALEX;
    put_fact(OLD_REFUSED_REPEAT, SHIFTS_REJECTED, &twice, sizeof twice);
    put_fact(7, SHIFTS_REJECTED, &twice, sizeof twice);
    set.row.person = 0;
    put_fact(8, SHIFTS_ROW_SET, &set, sizeof set);
    return true;
}

static void call(const char *tool, const char *event, const char *rest) {
    bool is_error = false;
    strcpy(g_arguments, "{\"event_id\":\"");
    strcat(g_arguments, event);
    strcat(g_arguments, "\",");
    strcat(g_arguments, rest);
    stfx_call(tool, g_arguments, &is_error);
}

static void verification_calls(void) {
    call("add_shift", STFX_SUN,
         "\"position\":\"door\",\"start_time\":\"21:45\",\"end_time\":\"05:00\",\"pay_cents\":8000,"
         "\"note\":\"spare key at the door\"}");
    call("assign_shift", STFX_SUN, "\"position\":\"door\",\"person\":1}");
    call("assign_shift", STFX_SUN, "\"position\":\"door\",\"person\":1}");
    call("assign_shift", STFX_SUN, "\"position\":\"barman\",\"person\":1}");
    call("unassign_shift", STFX_SUN, "\"person\":\"alex@example.com\"}");
    call("unassign_shift", STFX_SUN, "\"position\":\"door\",\"slot\":1}");
    call("remove_shift", STFX_SUN, "\"position\":\"door\",\"slot\":1}");
    call("assign_shift", STFX_FRI, "\"position\":\"barman\",\"person\":1}");
    call("assign_shift", STFX_FRI, "\"position\":\"barman\",\"person\":1}");
    call("assign_shift", STFX_FRI, "\"position\":\"host\",\"person\":1}");
    call("unassign_shift", STFX_FRI, "\"person\":1}");
}

static bool logged_as_old(size_t logged, size_t item) {
    unsigned char got[FACT_BYTES];
    memset(got, 0, sizeof got);
    if (stfx_log_type(logged) != g_old[item].type) return false;
    return stfx_log_get(logged, got, g_old[item].bytes) && memcmp(got, g_old[item].payload, g_old[item].bytes) == 0;
}

static bool logged_as_old_except(size_t mark, size_t skipped) {
    size_t item, logged = mark;
    for (item = 0; item < OLD_FACTS; item++) {
        if (item == skipped) continue;
        if (!logged_as_old(logged, item)) return false;
        logged++;
    }
    return stfx_log_len() == logged;
}

static const ev_type_t *row_of(uint16_t type) {
    size_t item;
    for (item = 0; item < shifts_n_types; item++) {
        if (shifts_types[item].id == type) return &shifts_types[item];
    }
    return NULL;
}

static bool fold_old(void) {
    ev_t fact;
    size_t item;
    for (item = 0; item < OLD_FACTS; item++) {
        memset(&fact, 0, sizeof fact);
        if (!ev_put(&fact, row_of(g_old[item].type), g_old[item].payload, g_old[item].bytes)) return false;
        shifts_fold(&g_folded, &fact);
    }
    return true;
}

static void t_the_new_code_writes_the_old_facts_less_the_refused_repeat(ctest_t *t) {
    size_t mark;
    CHECK(t, stfx_scene() && old_sunday() && old_friday());
    mark = stfx_log_len();
    verification_calls();
    CHECK_EQ_U64(t, stfx_log_len(), mark + OLD_FACTS - 1u);
    CHECK(t, logged_as_old_except(mark, OLD_REFUSED_REPEAT));
}

static void t_the_old_log_folds_to_the_slice_the_new_code_holds(ctest_t *t) {
    CHECK(t, stfx_scene() && old_sunday() && old_friday());
    g_before = *stfx_staff();
    verification_calls();
    g_folded = g_before;
    CHECK(t, fold_old());
    CHECK_EQ_U64(t, g_folded.n_unapplied, 0);
    CHECK_EQ_U64(t, g_folded.n_rejected, stfx_staff()->n_rejected + 1u);
    g_folded.n_rejected = stfx_staff()->n_rejected;
    CHECK_EQ_MEM(t, &g_folded, sizeof g_folded, stfx_staff(), sizeof *stfx_staff());
}

CTEST_SUITE("shifttool_replay",
            {"the_new_code_writes_the_old_facts_less_the_refused_repeat",
             t_the_new_code_writes_the_old_facts_less_the_refused_repeat},
            {"the_old_log_folds_to_the_slice_the_new_code_holds", t_the_old_log_folds_to_the_slice_the_new_code_holds})
