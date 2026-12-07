#include <stdio.h>
#include <string.h>

#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { SENT_BYTES = STAFF_ANSWERED_SHIFTS_BYTES + VB_TEXT_MAX + 16, SYSTEM_NUMBER = 1, STAFF_SLOT = 4 };

static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];

staff_answered_shifts vb_answered(uint16_t tool, uint8_t outcome) {
    staff_answered_shifts answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u,
                                                         .tool = tool, .caller = CALL_CALLER_PERSON},
                                              .starts = 0x0102030405060708u,
                                              .address = {.system = SYSTEM_NUMBER, .slot = STAFF_SLOT}},
                                      .outcome = outcome};
    return answered;
}

void vb_on_event(staff_answered_shifts *answered, const char *event) {
    vb_id(answered->event, event);
}

void vb_on_series(staff_answered_shifts *answered, const char *series) {
    vb_id(answered->series, series);
}

void vb_on_shift(staff_answered_shifts *answered, uint8_t position, uint8_t slot, uint32_t person) {
    answered->position = position;
    answered->slot = slot;
    answered->person = person;
}

evtest_rc vb_deliver(const staff_answered_shifts *answered, const char *tail, int64_t now_utc, bool stored) {
    uint32_t length = (uint32_t)strlen(tail);
    staff_answered_shifts fixed = *answered;
    evtest_event event = {.kind = STAFF_ANSWERED_SHIFTS, .len = STAFF_ANSWERED_SHIFTS_BYTES + length, .payload = sent,
                          .time_us = now_utc * 1000000, .stored = stored};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(vb_kit(), &event);
}

evtest_rc vb_deliver_bytes(const staff_answered_shifts *answered, const unsigned char *tail, uint32_t length, int64_t now_utc) {
    staff_answered_shifts fixed = *answered;
    evtest_event event = {.kind = STAFF_ANSWERED_SHIFTS, .len = STAFF_ANSWERED_SHIFTS_BYTES + length, .payload = sent,
                          .time_us = now_utc * 1000000, .stored = true};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (length > 0) memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(vb_kit(), &event);
}

static bool render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x1122334455667788u || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool vb_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(vb_get()) != 1u) return false;
    if (!evtest_output(vb_get(), 0, &head, &payload) || head.kind != STAFF_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

const char *vb_text(bool *is_error) {
    core_str_t text;
    if (!vb_rendered(&text, is_error)) return NULL;
    return text.ptr;
}

static bool same_reply(const char *expected, bool want_error) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(expected);
    if (!vb_rendered(&shown, &is_error) || is_error != want_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

static int64_t scene_now(void) {
    return vb_local("2026-12-01", 12, 0);
}

bool vb_says_at(const staff_answered_shifts *answered, int64_t now_utc, const char *expected) {
    if (vb_deliver(answered, "", now_utc, false) != EVTEST_OK) return false;
    return same_reply(expected, answered->outcome == STAFF_OUTCOME_REFUSED);
}

bool vb_says(const staff_answered_shifts *answered, const char *tail, const char *expected) {
    if (vb_deliver(answered, tail, scene_now(), false) != EVTEST_OK) return false;
    return same_reply(expected, answered->outcome == STAFF_OUTCOME_REFUSED);
}

bool vb_says_error(const staff_answered_shifts *answered, const char *tail, const char *expected) {
    if (vb_deliver(answered, tail, scene_now(), true) != EVTEST_OK) return false;
    return same_reply(expected, true);
}

bool vb_says_stored(const staff_answered_shifts *answered, const char *expected) {
    if (vb_deliver(answered, "", scene_now(), true) != EVTEST_OK) return false;
    return same_reply(expected, false);
}

bool vb_starts_with(const staff_answered_shifts *answered, const char *expected) {
    core_str_t shown;
    bool is_error = false;
    size_t length = strlen(expected);
    if (vb_deliver(answered, "", scene_now(), false) != EVTEST_OK || !vb_rendered(&shown, &is_error)) return false;
    return shown.len >= length && memcmp(shown.ptr, expected, length) == 0;
}

bool vb_contains(const staff_answered_shifts *answered, const char *part) {
    core_str_t shown;
    bool is_error = false;
    if (vb_deliver(answered, "", scene_now(), false) != EVTEST_OK || !vb_rendered(&shown, &is_error)) return false;
    return strstr(shown.ptr, part) != NULL;
}

bool vb_stored_contains(const staff_answered_shifts *answered, const char *part) {
    core_str_t shown;
    bool is_error = false;
    if (vb_deliver(answered, "", scene_now(), true) != EVTEST_OK || !vb_rendered(&shown, &is_error)) return false;
    return strstr(shown.ptr, part) != NULL;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    vb_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    vb_direct_run *run = out->host;
    run->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    vb_direct_run *run = out->host;
    size_t size = 0;
    unsigned char *memory = vb_scratch(&size);
    *bytes = run->with_scratch ? (uint32_t)size : 0u;
    memset(memory, 0, size);
    return run->with_scratch ? memory : NULL;
}

static vb_direct_run direct_state;
static int64_t direct_now;
static bool direct_timed;

void vb_direct_time(int64_t now_utc) {
    direct_now = now_utc;
    direct_timed = true;
}

const vb_direct_run *vb_direct(const staff_answered_shifts *answered, const char *tail, uint32_t tail_bytes, bool with_scratch) {
    vb_direct_run *run = &direct_state;
    ev_view_read reads[] = {{.state = vb_roster(), .bytes = sizeof(shifts_roster)},
                            {.state = vb_calendar(), .bytes = sizeof(venue_calendar_calendar)},
                            {.state = vb_people(), .bytes = sizeof(venue_people_people)}};
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = reads, .read_count = 3};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run, .scratch = direct_scratch};
    ev_head head = {.len = STAFF_ANSWERED_SHIFTS_BYTES + tail_bytes, .kind = STAFF_ANSWERED_SHIFTS, .seq = 1,
                    .time_us = (direct_timed ? direct_now : scene_now()) * 1000000};
    unsigned char payload[STAFF_ANSWERED_SHIFTS_BYTES];
    memcpy(payload, answered, sizeof payload);
    memset(run, 0, sizeof *run);
    run->with_scratch = with_scratch;
    view_shifts_module.handlers[0].handle(&view, &head, payload, &out);
    return run;
}

bool vb_direct_text(const vb_direct_run *run, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (run->commits != 1u || run->reserved_kind != STAFF_CALL_REPLY || run->reserved_bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, run->bytes, sizeof fixed);
    if (fixed.bytes != run->reserved_bytes - CALL_REPLY_BYTES || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(run->bytes + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

static void identity_of(uint8_t identity[16], unsigned number) {
    memset(identity, 0, 16);
    identity[0] = 0xE7;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

bool vb_fill_entries(unsigned count) {
    for (unsigned number = 1; number <= count; number++) {
        staff_shift_row fact = {.position = VB_DOOR, .slot = 1, .flags = STAFF_ROW_ADDED, .pay_cents = SHIFTS_NO_PAY};
        identity_of(fact.event, number);
        vb_fold(STAFF_SHIFTS_ROW_SET, &fact, sizeof fact, 0);
    }
    return true;
}

bool vb_add_doors(const char *event, unsigned count) {
    for (unsigned slot = 1; slot <= count; slot++) {
        vb_row_spec row = {event, VB_DOOR, (uint8_t)slot, STAFF_ROW_ADDED, 0};
        if (!vb_row(&row)) return false;
    }
    return true;
}

bool vb_series_with_defaults(unsigned count) {
    static const shifts_line lines[12] = {{1, 1, 0, 0}, {2, 1, 0, 0}, {3, 1, 0, 0}, {4, 1, 0, 0}, {5, 1, 0, 0}, {1, 1, 0, 0},
                                          {2, 1, 0, 0}, {3, 1, 0, 0}, {4, 1, 0, 0}, {5, 1, 0, 0}, {1, 1, 0, 0}, {2, 1, 0, 0}};
    char series[40];
    char name[32];
    for (unsigned number = 0; number < count; number++) {
        (void)snprintf(series, sizeof series, "e5000000-0000-4000-8000-0000000000%02u", number);
        (void)snprintf(name, sizeof name, "Invented Series %02u", number);
        if (!view_shifts_vb_series(series, name) || !vb_defaults(series, lines, 12, vb_local("2026-12-01", 12, 0))) return false;
    }
    return true;
}
