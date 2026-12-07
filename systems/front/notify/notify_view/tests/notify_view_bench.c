#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { LINE_CAP = 4096, SCRAP_BYTES = 8192, SCRAPS = 4, SECONDS_HOUR = 3600, SECONDS_MINUTE = 60 };

static alerts_list list_state;
static front_people_people people_state;
static unsigned char rendered_bytes[ROWS_TEXT_MAX + 1];
static size_t rendered_length;
static char line_text[LINE_CAP];
static char scraps[SCRAPS][SCRAP_BYTES];
static size_t next_scrap;
static uint32_t bulk_subjects;
static const alerts_list *read_list = &list_state;
static const front_people_people *read_people = &people_state;

void view_bench_adopt(const alerts_list *list, const front_people_people *people) {
    read_list = list == NULL ? &list_state : list;
    read_people = people == NULL ? &people_state : people;
}

bool view_bench_open(void) {
    view_bench_adopt(NULL, NULL);
    memset(&list_state, 0, sizeof list_state);
    memset(&people_state, 0, sizeof people_state);
    bulk_subjects = VB_BULK_FIRST;
    return notify_view_bench_person(VB_ANA, "Ana Petrova") && notify_view_bench_person(VB_BORIS, "Boris Kolev") &&
           notify_view_bench_person(VB_VERA, "\xD0\x92\xD0\xB5\xD1\x80\xD0\xB0 \xD0\x98\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB0");
}

alerts_list *view_bench_list_mut(void) {
    return &list_state;
}

const alerts_list *notify_view_bench_list(void) {
    return &list_state;
}

front_people_people *view_bench_people_mut(void) {
    return &people_state;
}

bool notify_view_bench_person(uint32_t number, const char *name) {
    front_people_person *record;
    size_t length = strlen(name);
    if (number < 1 || number > PEOPLE_CAP || length > PEOPLE_NAME_MAX) return false;
    record = &people_state.person[number - 1u];
    memset(record, 0, sizeof *record);
    record->number = number;
    record->active = 1;
    memcpy(record->name, name, length);
    if (people_state.n_people < number) people_state.n_people = number;
    return true;
}

int32_t view_bench_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t view_bench_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(view_bench_day(date), hour * SECONDS_HOUR + minute * SECONDS_MINUTE, ALERTS_UTC_OFFSET_S);
}

view_bench_raise view_bench_numbered(uint16_t kind, uint32_t number, int64_t raised_utc, const char *title) {
    view_bench_raise raise;
    memset(&raise, 0, sizeof raise);
    raise.kind = kind;
    for (uint32_t place = 0; place < 4u; place++) raise.subject[place] = (uint8_t)(number >> (8u * place));
    raise.raised_utc = raised_utc;
    raise.title = title;
    return raise;
}

uint32_t view_bench_raise_one(const view_bench_raise *raise) {
    alerts_record *record;
    size_t length = strlen(raise->title);
    if (list_state.n_records >= NOTIFY_CAP || length > NOTIFY_TITLE_MAX) return 0;
    record = &list_state.records[list_state.n_records];
    memset(record, 0, sizeof *record);
    record->raised_utc = raise->raised_utc;
    record->amount_cents = raise->amount_cents;
    memcpy(record->subject, raise->subject, sizeof record->subject);
    memcpy(record->title, raise->title, length);
    record->night = raise->night;
    record->kind = raise->kind;
    record->state = ALERTS_STATE_OPEN;
    record->title_bytes = (uint8_t)length;
    list_state.n_open++;
    return ++list_state.n_records;
}

uint32_t view_bench_raise_many(size_t count, int64_t raised_utc) {
    uint32_t last = 0;
    for (size_t place = 0; place < count; place++) {
        view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, bulk_subjects++, raised_utc, "Raised in bulk");
        raise.amount_cents = 1000;
        last = view_bench_raise_one(&raise);
        if (last == 0) return 0;
    }
    return last;
}

static alerts_record *open_record(uint32_t notification) {
    if (notification == 0 || notification > list_state.n_records || notification > NOTIFY_CAP) return NULL;
    if (list_state.records[notification - 1u].state != ALERTS_STATE_OPEN) return NULL;
    return &list_state.records[notification - 1u];
}

bool view_bench_close_incomplete(uint32_t notification, uint32_t person, int64_t done_utc, uint16_t note_bytes) {
    alerts_record *record = open_record(notification);
    if (record == NULL) return false;
    record->state = ALERTS_STATE_DONE;
    record->done_by = person;
    record->done_utc = done_utc;
    record->note_bytes = note_bytes;
    record->note_at = ALERTS_NOTE_POOL;
    list_state.n_open--;
    return true;
}

bool view_bench_close(uint32_t notification, uint32_t person, int64_t done_utc, const char *note) {
    size_t length = note == NULL ? 0u : strlen(note);
    alerts_record *record = open_record(notification);
    if (record == NULL || length > NOTIFY_NOTE_MAX || length > ALERTS_NOTE_POOL - list_state.note_used) return false;
    record->state = ALERTS_STATE_DONE;
    record->done_by = person;
    record->done_utc = done_utc;
    list_state.n_open--;
    if (length == 0) return true;
    memcpy(list_state.pool + list_state.note_used, note, length);
    record->note_at = list_state.note_used;
    record->note_bytes = (uint16_t)length;
    list_state.note_used += (uint32_t)length;
    return true;
}

bool view_bench_close_reserving(uint32_t notification, uint16_t note_bytes) {
    alerts_record *record = open_record(notification);
    if (record == NULL || note_bytes > ALERTS_NOTE_POOL - list_state.note_used) return false;
    record->state = ALERTS_STATE_DONE;
    record->done_by = VB_BORIS;
    record->done_utc = view_bench_local("2026-12-01", 9, 0);
    list_state.n_open--;
    list_state.note_used += note_bytes;
    return true;
}

void view_bench_note_room(uint32_t room) {
    list_state.note_used = ALERTS_NOTE_POOL - room;
}

static notify_answered answered_of(uint16_t tool, uint8_t outcome) {
    notify_answered answered = {.call = {.ticket = {.conn = VB_CONN, .person = VB_ANA, .tool = tool, .caller = CALL_CALLER_PERSON},
                                         .starts = 0x0102030405060708u, .address = {.system = 4, .slot = 2}},
                                .outcome = outcome};
    return answered;
}

notify_answered view_bench_listing(uint8_t show, int32_t from_day, int32_t to_day, uint16_t offset) {
    notify_answered answered = answered_of(NOTIFY_VIEW_TOOL_LIST_NOTIFICATIONS, NOTIFY_OUTCOME_READ);
    answered.show = show;
    answered.from_day = from_day;
    answered.to_day = to_day;
    answered.offset = offset;
    return answered;
}

notify_answered view_bench_open_list(uint16_t offset) {
    return view_bench_listing(NOTIFY_SHOW_OPEN, 0, NOTIFY_VIEW_NO_UPPER_DAY, offset);
}

notify_answered view_bench_marked(uint8_t outcome, uint32_t notification, uint8_t note_given) {
    notify_answered answered = answered_of(NOTIFY_VIEW_TOOL_MARK_NOTIFICATION_DONE, outcome);
    answered.notification = notification;
    answered.note_given = note_given;
    return answered;
}

notify_answered view_bench_refusal(uint8_t reason, uint32_t notification) {
    notify_answered answered = view_bench_marked(NOTIFY_OUTCOME_REFUSED, notification, 0);
    answered.reason = reason;
    return answered;
}

static unsigned char *run_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    view_bench_run *run = out->host;
    run->reserves++;
    if (run->refuse || len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void run_commit(ev_out *out) {
    view_bench_run *run = out->host;
    run->commits++;
}

static void *run_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

bool view_bench_run_is(const notify_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_run *run) {
    const ev_view_read reads[2] = {{.state = read_list, .bytes = sizeof list_state},
                                   {.state = read_people, .bytes = sizeof people_state}};
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = reads, .read_count = run->reads};
    ev_out out = {.reserve = run_reserve, .commit = run_commit, .host = run, .scratch = run_scratch};
    unsigned char payload[NOTIFY_ANSWERED_BYTES];
    ev_head head = {.len = NOTIFY_ANSWERED_BYTES + tail_bytes, .kind = NOTIFY_ANSWERED, .seq = 1, .time_us = 1};
    memcpy(payload, answered, sizeof payload);
    run->reserves = 0;
    run->commits = 0;
    notify_view_module.handlers[0].handle(&view, &head, payload, &out);
    return run->reserves == 1u && run->commits == 1u;
}

bool view_bench_run_text(const view_bench_run *run, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (run->reserved_bytes < CALL_REPLY_BYTES || run->reserved_kind != MCP_CALL_REPLY) return false;
    memcpy(&fixed, run->bytes, sizeof fixed);
    if (fixed.conn != VB_CONN || fixed.overflow != 0u || fixed.bytes != run->reserved_bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, (char *)rendered_bytes, ROWS_TEXT_MAX)) return false;
    if (rows_render(run->bytes + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered_length = text->len;
    rendered_bytes[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool notify_view_bench_shows(const notify_answered *answered, core_str_t *text, bool *is_error) {
    static view_bench_run run;
    run.reads = 2;
    return view_bench_run_is(answered, "", 0, &run) && view_bench_run_text(&run, text, is_error);
}

bool notify_view_bench_says(const notify_answered *answered, const char *tail, const view_bench_reply *reply) {
    static view_bench_run run;
    core_str_t shown;
    core_str_t wanted = core_str_from_cstr(reply->text);
    bool is_error = false;
    run.reads = 2;
    if (!view_bench_run_is(answered, tail, (uint32_t)strlen(tail), &run)) return false;
    if (!view_bench_run_text(&run, &shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

const char *view_bench_ok(const notify_answered *answered) {
    core_str_t text;
    bool is_error = false;
    if (!notify_view_bench_shows(answered, &text, &is_error)) return "(no reply)";
    return is_error ? "(error)" : (const char *)rendered_bytes;
}

const char *view_bench_error(const notify_answered *answered) {
    core_str_t text;
    bool is_error = false;
    if (!notify_view_bench_shows(answered, &text, &is_error)) return "(no reply)";
    return is_error ? (const char *)rendered_bytes : "(not an error)";
}

size_t view_bench_text_len(void) {
    return rendered_length;
}

const char *view_bench_line(const char *text, size_t line) {
    size_t place = 0;
    size_t written;
    while (line > 0 && text[place] != 0) {
        if (text[place++] == '\n') line--;
    }
    for (written = 0; text[place] != 0 && text[place] != '\n' && written + 1u < sizeof line_text; written++) {
        line_text[written] = text[place++];
    }
    line_text[written] = 0;
    return line_text;
}

size_t view_bench_lines(const char *text) {
    size_t lines = 0;
    for (size_t place = 0; text[place] != 0; place++) {
        if (text[place] == '\n') lines++;
    }
    return lines;
}

const char *notify_view_bench_repeat(const char *unit, size_t times) {
    char *scrap = scraps[next_scrap];
    size_t length = strlen(unit);
    size_t used = 0;
    next_scrap = (next_scrap + 1u) % SCRAPS;
    for (size_t place = 0; place < times && used + length < SCRAP_BYTES; place++) {
        memcpy(scrap + used, unit, length);
        used += length;
    }
    scrap[used] = '\0';
    return scrap;
}
