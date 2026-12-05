#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { SENT_BYTES = STAFF_ANSWERED_REPORT_BYTES + VR_TEXT_MAX + 16, SYSTEM_NUMBER = 1, STAFF_SLOT = 4, ROW_BYTES = 4096, SECONDS = 1000000 };

static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static char row_text[ROW_BYTES];
static vr_direct_run direct_state;

static staff_answered_report answered_of(uint16_t tool) {
    staff_answered_report answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u,
                                                         .tool = tool, .caller = CALL_CALLER_PERSON},
                                              .starts = 0x0102030405060708u,
                                              .address = {.system = SYSTEM_NUMBER, .slot = STAFF_SLOT}},
                                      .outcome = STAFF_OUTCOME_READ};
    return answered;
}

staff_answered_report vr_report(const char *month, const char *to_month, uint32_t person) {
    staff_answered_report answered = answered_of(STAFF_TOOL_GET_LABOUR_REPORT);
    int32_t last = to_month != NULL ? vr_month(to_month) : vr_month(month != NULL ? month : "1970-01");
    answered.person = person;
    if (month == NULL) return answered;
    answered.from_day = vr_month(month);
    answered.to_day = eutime_month_next(last) - 1;
    return answered;
}

staff_answered_report vr_coverage_night(const char *date) {
    staff_answered_report answered = answered_of(STAFF_TOOL_GET_STAFF_COVERAGE);
    answered.from_day = vr_day(date);
    return answered;
}

staff_answered_report vr_coverage_range(const char *from, const char *last) {
    staff_answered_report answered = answered_of(STAFF_TOOL_GET_STAFF_COVERAGE);
    answered.from_day = vr_day(from);
    answered.to_day = vr_day(last);
    return answered;
}

staff_answered_report vr_coverage_default(void) {
    return answered_of(STAFF_TOOL_GET_STAFF_COVERAGE);
}

evtest_rc vr_deliver_bytes(const staff_answered_report *answered, const unsigned char *tail, uint32_t length) {
    staff_answered_report fixed = *answered;
    evtest_event event = {.kind = STAFF_ANSWERED_REPORT, .len = STAFF_ANSWERED_REPORT_BYTES + length, .payload = sent,
                          .time_us = 0, .stored = true};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (length > 0) memcpy(sent + sizeof fixed, tail, length);
    event.time_us = vr_now() * SECONDS;
    return evtest_kit_deliver(vr_kit(), &event);
}

evtest_rc vr_deliver(const staff_answered_report *answered, const char *tail) {
    return vr_deliver_bytes(answered, (const unsigned char *)tail, (uint32_t)strlen(tail));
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

bool vr_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(vr_get()) != 1u) return false;
    if (!evtest_output(vr_get(), 0, &head, &payload) || head.kind != STAFF_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

const char *vr_say(const staff_answered_report *answered, bool *is_error) {
    core_str_t text;
    if (!vr_publish() || vr_deliver(answered, "") != EVTEST_OK) return "(not delivered)";
    return vr_rendered(&text, is_error) ? rendered : "(no reply)";
}

const char *vr_text(const staff_answered_report *answered) {
    bool is_error = false;
    const char *text = vr_say(answered, &is_error);
    return is_error ? "(error)" : text;
}

const char *vr_row(const char *text, size_t row) {
    size_t position = 0;
    size_t written;
    while (row > 0 && text[position] != 0) {
        if (text[position++] == '\n') row--;
    }
    for (written = 0; text[position] != 0 && text[position] != '\n' && written + 1u < sizeof row_text; written++) {
        row_text[written] = text[position++];
    }
    row_text[written] = 0;
    return row_text;
}

size_t vr_rows(const char *text) {
    size_t rows = 0;
    for (size_t position = 0; text[position] != 0; position++) {
        if (text[position] == '\n') rows++;
    }
    return rows;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    vr_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    vr_direct_run *run = out->host;
    run->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    static _Alignas(8) unsigned char memory[sizeof(view_report_scratch)];
    (void)out;
    *bytes = sizeof memory;
    memset(memory, 0, sizeof memory);
    return memory;
}

static void *no_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

const vr_direct_run *vr_direct(const staff_answered_report *answered, const char *tail, uint32_t flags) {
    return vr_direct_bytes(answered, (const unsigned char *)tail, (uint32_t)strlen(tail), flags);
}

const vr_direct_run *vr_direct_bytes(const staff_answered_report *answered, const unsigned char *tail, uint32_t tail_bytes, uint32_t flags) {
    vr_direct_run *run = &direct_state;
    contracts_world world = vr_world();
    ev_view_read reads[] = {{.state = world.book, .bytes = sizeof(contracts_book)},
                            {.state = world.reader->roster, .bytes = sizeof(shifts_roster)},
                            {.state = world.reader->calendar, .bytes = sizeof(venue_calendar_calendar)},
                            {.state = (flags & VR_DIRECT_NO_PEOPLE) != 0 ? NULL : vr_people(), .bytes = sizeof(venue_people_people)},
                            {.state = vr_money(), .bytes = sizeof(venue_money_money)}};
    ev_view view = {.tail = tail, .tail_bytes = tail_bytes, .reads = reads,
                    .read_count = (flags & VR_DIRECT_NO_MONEY) != 0 ? 4u : 5u};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run,
                  .scratch = (flags & VR_DIRECT_NO_SCRATCH) != 0 ? no_scratch : direct_scratch};
    ev_head head = {.len = STAFF_ANSWERED_REPORT_BYTES + tail_bytes, .kind = STAFF_ANSWERED_REPORT, .seq = 1,
                    .time_us = vr_now() * SECONDS};
    unsigned char payload[STAFF_ANSWERED_REPORT_BYTES];
    staff_answered_report fixed = *answered;
    if ((flags & VR_DIRECT_RAW) == 0) fixed.text_bytes = (uint16_t)tail_bytes;
    memcpy(payload, &fixed, sizeof payload);
    memset(run, 0, sizeof *run);
    view_report_module.handlers[0].handle(&view, &head, payload, &out);
    return run;
}

bool vr_direct_text(const vr_direct_run *run, core_str_t *text, bool *is_error) {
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
