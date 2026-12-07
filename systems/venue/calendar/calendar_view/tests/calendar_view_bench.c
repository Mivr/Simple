#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum {
    AREA_BYTES = 1048576,
    JOURNAL_BYTES = 262144,
    STEP_BYTES = 262144,
    SENT_BYTES = CALENDAR_ANSWERED_BYTES + CALENDAR_ANSWERED_TEXT_MAX + 16,
    MICROSECONDS = 1000000,
    EVENT_MARK = 0xe1,
    SERIES_MARK = 0x5e
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(calendar_view_scratch)];
static _Alignas(16) unsigned char direct_scratch_area[sizeof(calendar_view_scratch)];
static char rendered[ROWS_TEXT_MAX + 1];
static venue_calendar_state calendar_state;
static venue_calendar_calendar staged;
static int64_t now_us;
static evtest_kit kit;

static const ev_instance shared[] = {
    {.module = &venue_calendar_module, .state = &calendar_state, .state_bytes = sizeof calendar_state},
};

static const ev_instance instances[] = {{.module = &calendar_view_module}};

static const ev_subsystem subsystem = {.name = "calendar", .catalog = &calendar_catalog, .instances = instances,
                                       .instance_count = 1};

bool vb_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "calendar.view", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES};
    memset(&staged, 0, sizeof staged);
    now_us = 0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool vb_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = vb_open();
        return opened;
    }
    memset(&staged, 0, sizeof staged);
    now_us = 0;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return true;
}

const evtest *calendar_view_vb_get(void) {
    return &kit.bench;
}

venue_calendar_calendar *vb_staged(void) {
    return &staged;
}

evtest_rc calendar_view_vb_publish(void) {
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return evtest_kit_preset(&kit, "venue.calendar", &staged, sizeof staged);
}

void vb_set_now(int64_t seconds) {
    now_us = seconds * MICROSECONDS;
}

void vb_set_time_us(int64_t time_us) {
    now_us = time_us;
}

int32_t calendar_view_vb_day(const char *text) {
    int32_t day = 0;
    return eutime_day_from_text(core_str_from_cstr(text), &day) ? day : -1;
}

void vb_event_id(uint8_t identity[16], unsigned number) {
    memset(identity, 0, 16);
    identity[0] = EVENT_MARK;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

void vb_series_id(uint8_t identity[16], unsigned number) {
    memset(identity, 0, 16);
    identity[0] = SERIES_MARK;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

static void put_text(char *place, size_t capacity, const char *text) {
    size_t length = strlen(text);
    memset(place, 0, capacity);
    memcpy(place, text, length < capacity ? length : capacity);
}

bool vb_brand(uint8_t brand, const char *name, const char *url_base) {
    venue_calendar_brand *record;
    if (brand < 1 || brand > VENUE_CALENDAR_BRANDS_CAP) return false;
    record = &staged.brands[brand - 1u];
    record->brand = brand;
    put_text(record->name, sizeof record->name, name);
    put_text(record->url_base, sizeof record->url_base, url_base);
    return true;
}

venue_calendar_entry *vb_event(unsigned number, int64_t start_utc, int64_t end_utc, const char *name) {
    uint8_t identity[16];
    vb_event_id(identity, number);
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        venue_calendar_entry *entry = &staged.events[index];
        if (entry->used != 0) continue;
        memset(entry, 0, sizeof *entry);
        entry->used = 1;
        memcpy(entry->core.event_id, identity, sizeof identity);
        entry->core.start_utc = start_utc;
        entry->core.end_utc = end_utc;
        entry->core.brand = 1;
        entry->core.status = VENUE_CALENDAR_STATUS_PUBLISHED;
        entry->core.kind = 1;
        put_text(entry->name, sizeof entry->name, name);
        staged.n_events++;
        return entry;
    }
    return NULL;
}

bool vb_published(unsigned number, int64_t start_utc, int64_t end_utc, const char *name) {
    return vb_event(number, start_utc, end_utc, name) != NULL;
}

bool vb_series(unsigned number, const char *name) {
    for (size_t index = 0; index < VENUE_CALENDAR_SERIES_CAP; index++) {
        venue_calendar_series_entry *entry = &staged.series[index];
        uint8_t identity[16];
        vb_series_id(identity, number);
        if (entry->series_id[0] != 0) continue;
        memcpy(entry->series_id, identity, sizeof identity);
        put_text(entry->name, sizeof entry->name, name);
        staged.n_series++;
        return true;
    }
    return false;
}

bool vb_link(unsigned event, unsigned series) {
    uint8_t identity[16];
    vb_event_id(identity, event);
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        venue_calendar_entry *entry = &staged.events[index];
        if (entry->used == 0 || memcmp(entry->core.event_id, identity, sizeof identity) != 0) continue;
        vb_series_id(entry->series, series);
        return true;
    }
    return false;
}

bool vb_standard(void) {
    return vb_open() && vb_brand(1, "Party Hall", "https://events.example/e/") && vb_brand(2, "Garden Stage", "");
}

calendar_answered calendar_view_vb_answered(uint16_t tool, uint8_t outcome) {
    calendar_answered answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u, .tool = tool,
                                                     .caller = CALL_CALLER_PERSON},
                                          .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 1}},
                                 .outcome = outcome};
    return answered;
}

calendar_answered vb_upcoming(uint8_t limit, uint8_t brand) {
    calendar_answered answered = calendar_view_vb_answered(CALENDAR_VIEW_TOOL_UPCOMING, CALENDAR_OUTCOME_UPCOMING);
    answered.limit = limit;
    answered.brand = brand;
    return answered;
}

calendar_answered vb_find(const char *from_date, const char *to_date) {
    calendar_answered answered = calendar_view_vb_answered(CALENDAR_VIEW_TOOL_FIND, CALENDAR_OUTCOME_FOUND_RANGE);
    answered.first_night = calendar_view_vb_day(from_date);
    answered.last_night = calendar_view_vb_day(to_date);
    return answered;
}

calendar_answered vb_date(const char *date) {
    calendar_answered answered = vb_find(date, date);
    answered.outcome = CALENDAR_OUTCOME_FOUND;
    return answered;
}

calendar_answered vb_list_series(void) {
    return calendar_view_vb_answered(CALENDAR_VIEW_TOOL_SERIES, CALENDAR_OUTCOME_SERIES);
}

evtest_rc calendar_view_vb_deliver_bytes(const calendar_answered *answered, const unsigned char *tail, uint32_t length) {
    calendar_answered fixed = *answered;
    evtest_event event = {.kind = CALENDAR_ANSWERED, .len = CALENDAR_ANSWERED_BYTES + length, .payload = sent,
                          .time_us = now_us, .stored = true};
    if (length > VB_TEXT_MAX) return EVTEST_ARG;
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (length > 0) memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc calendar_view_vb_deliver(const calendar_answered *answered, const char *tail, bool stored) {
    uint32_t length = (uint32_t)strlen(tail);
    calendar_answered fixed = *answered;
    evtest_event event = {.kind = CALENDAR_ANSWERED, .len = CALENDAR_ANSWERED_BYTES + length, .payload = sent,
                          .time_us = now_us, .stored = stored};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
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

bool calendar_view_vb_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != CALENDAR_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

bool vb_shows(const calendar_answered *answered) {
    core_str_t text;
    bool is_error = false;
    if (calendar_view_vb_deliver(answered, "", false) != EVTEST_OK) return false;
    return calendar_view_vb_rendered(&text, &is_error);
}

bool vb_shows_stored(const calendar_answered *answered) {
    core_str_t text;
    bool is_error = false;
    if (calendar_view_vb_deliver(answered, "", true) != EVTEST_OK) return false;
    return calendar_view_vb_rendered(&text, &is_error);
}

const char *calendar_view_vb_text(void) {
    return rendered;
}

size_t vb_text_bytes(void) {
    return strlen(rendered);
}

bool vb_is_error(void) {
    core_str_t text;
    bool is_error = false;
    return calendar_view_vb_rendered(&text, &is_error) && is_error;
}

bool vb_text_is(const char *expected) {
    core_str_t text;
    bool is_error = false;
    if (!calendar_view_vb_rendered(&text, &is_error)) return false;
    return text.len == strlen(expected) && memcmp(text.ptr, expected, text.len) == 0;
}

bool vb_payload_is(const unsigned char *payload, uint32_t bytes, const vb_reply *reply, core_str_t text) {
    core_str_t shown;
    bool is_error = false;
    if (!render_payload(payload, bytes, &shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != text.len) return false;
    return text.len == 0u || memcmp(shown.ptr, text.ptr, text.len) == 0;
}

static bool reply_via(const calendar_answered *answered, const char *tail, const vb_reply *reply, bool stored) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (calendar_view_vb_deliver(answered, tail, stored) != EVTEST_OK || !calendar_view_vb_rendered(&shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

bool vb_reply_is(const calendar_answered *answered, const char *tail, const vb_reply *reply) {
    return reply_via(answered, tail, reply, false);
}

bool vb_stored_reply_is(const calendar_answered *answered, const char *tail, const vb_reply *reply) {
    return reply_via(answered, tail, reply, true);
}

size_t vb_lines(void) {
    size_t lines = 0;
    for (const char *cursor = rendered; *cursor != '\0'; cursor++) {
        if (*cursor == '\n') lines++;
    }
    return lines;
}

bool vb_has(const char *part) {
    return strstr(rendered, part) != NULL;
}

const char *vb_last_line(void) {
    size_t length = strlen(rendered);
    const char *cursor = rendered + (length > 0 ? length - 1 : 0);
    while (cursor > rendered && cursor[-1] != '\n') cursor--;
    return cursor;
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
    const vb_direct_run *run = out->host;
    *bytes = run->scratch_bytes;
    if (run->without_scratch) return NULL;
    return direct_scratch_area;
}

void calendar_view_vb_direct(const calendar_answered *answered, const char *tail, uint32_t tail_bytes, vb_direct_run *run) {
    ev_view_read read = {.state = &staged, .bytes = sizeof staged};
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = &read,
                    .read_count = run->without_state ? 0u : 1u};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run, .scratch = direct_scratch};
    unsigned char payload[CALENDAR_ANSWERED_BYTES];
    ev_head head = {.len = CALENDAR_ANSWERED_BYTES + tail_bytes, .kind = CALENDAR_ANSWERED, .seq = 1,
                    .time_us = now_us};
    bool without_state = run->without_state;
    bool without_scratch = run->without_scratch;
    uint32_t scratch_bytes = run->scratch_bytes;
    memcpy(payload, answered, sizeof payload);
    memset(run, 0, sizeof *run);
    run->without_state = without_state;
    run->without_scratch = without_scratch;
    run->scratch_bytes = scratch_bytes == 0u ? VB_SCRATCH_BYTES : scratch_bytes;
    calendar_view_module.handlers[0].handle(&view, &head, payload, &out);
}

bool calendar_view_vb_direct_text(const vb_direct_run *run, core_str_t *text, bool *is_error) {
    return run->reserves == 1u && run->commits == 1u && run->reserved_kind == CALENDAR_CALL_REPLY &&
           render_payload(run->bytes, run->reserved_bytes, text, is_error);
}
