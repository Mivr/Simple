#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum {
    AREA_BYTES = 1048576,
    STEP_BYTES = 262144,
    JOURNAL_BYTES = 16777216,
    SENT_BYTES = RESERVATIONS_ANSWERED_BYTES + RESERVATIONS_ANSWERED_TEXT_MAX + 16,
    SCRAP_BYTES = 16384,
    SCRAPS = 8,
    MICROSECONDS = 1000000
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char scratch[sizeof(reservations_view_scratch)];
static char rendered[ROWS_TEXT_MAX + 1];
static char scraps[SCRAPS][SCRAP_BYTES];
static size_t next_scrap;
static resv_state book_state;
static venue_calendar_state calendar_shared;
static venue_people_state people_shared;
static venue_calendar_calendar calendar_staged;
static venue_people_people people_staged;
static bool dirty;
static evtest_kit kit;

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_module calendar_stand_in = {.name = "venue.calendar", .selectors = calendar_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(venue_calendar_state)};

static const ev_module people_stand_in = {.name = "venue.people", .selectors = people_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(venue_people_state)};

static const ev_instance shared[] = {
    {.module = &calendar_stand_in, .state = &calendar_shared, .state_bytes = sizeof calendar_shared},
    {.module = &people_stand_in, .state = &people_shared, .state_bytes = sizeof people_shared},
};

static const ev_instance instances[] = {
    {.module = &resv_module, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &reservations_view_module},
};

static const ev_subsystem subsystem = {
    .name = "reservations", .catalog = &reservations_catalog, .instances = instances, .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {RESERVATIONS_PUT, &reservations_put_entry},   {RESERVATIONS_PUT_CANCELLED, &reservations_put_cancelled_entry},
    {RESERVATIONS_DROP, &reservations_drop_entry}, {RESERVATIONS_APPLY, &reservations_apply_entry},
    {RESERVATIONS_FAIL, &reservations_fail_entry}, {RESERVATIONS_CLOCK_TICK, &clock_tick_entry},
};

bool reserve_view_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "reservations.view", .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    memset(&calendar_staged, 0, sizeof calendar_staged);
    memset(&people_staged, 0, sizeof people_staged);
    dirty = true;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

const evtest *reserve_view_bench_get(void) {
    return &kit.bench;
}

const resv_book *view_bench_book(void) {
    return &book_state.book;
}

evtest_rc view_bench_fold(uint16_t kind, const void *payload, uint32_t length, int64_t at_utc) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = at_utc * MICROSECONDS,
                          .stored = true};
    return evtest_kit_fold(&kit, &event);
}

void view_bench_event_id(uint8_t identity[16], unsigned number) {
    static const uint8_t base[16] = {0x6f, 0x1c, 0x2d, 0x3e, 0x4a, 0x5b, 0x4c, 0x6d,
                                     0x8e, 0x7f, 0x0a, 0x1b, 0x2c, 0x3d, 0x4e, 0x00};
    memcpy(identity, base, 16);
    identity[15] = (uint8_t)number;
}

void view_bench_resv_id(uint8_t identity[16], unsigned number) {
    static const uint8_t base[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0x4d, 0x2a,
                                     0x9f, 0x15, 0x88, 0x09, 0x4f, 0x3c, 0x00, 0x00};
    memcpy(identity, base, 16);
    identity[14] = (uint8_t)(0x4a + (number >> 8));
    identity[15] = (uint8_t)number;
}

static const char *uuid_text(const uint8_t identity[16]) {
    static const char digits[] = "0123456789abcdef";
    char *scrap = scraps[next_scrap];
    size_t length = 0;
    next_scrap = (next_scrap + 1) % SCRAPS;
    for (size_t index = 0; index < 16; index++) {
        if (index == 4 || index == 6 || index == 8 || index == 10) scrap[length++] = '-';
        scrap[length++] = digits[identity[index] >> 4];
        scrap[length++] = digits[identity[index] & 15u];
    }
    scrap[length] = '\0';
    return scrap;
}

const char *view_bench_resv_text(unsigned number) {
    uint8_t identity[16];
    view_bench_resv_id(identity, number);
    return uuid_text(identity);
}

const char *view_bench_event_text(unsigned number) {
    uint8_t identity[16];
    view_bench_event_id(identity, number);
    return uuid_text(identity);
}

const char *reserve_view_bench_repeat(const char *unit, size_t times) {
    char *scrap = scraps[next_scrap];
    size_t length = strlen(unit);
    size_t used = 0;
    next_scrap = (next_scrap + 1) % SCRAPS;
    for (size_t index = 0; index < times && used + length < SCRAP_BYTES; index++) {
        memcpy(scrap + used, unit, length);
        used += length;
    }
    scrap[used] = '\0';
    return scrap;
}

static venue_calendar_entry *staged_event(unsigned number) {
    uint8_t identity[16];
    view_bench_event_id(identity, number);
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        venue_calendar_entry *entry = &calendar_staged.events[index];
        if (entry->used == 0 || memcmp(entry->core.event_id, identity, 16) == 0) {
            entry->used = 1;
            memcpy(entry->core.event_id, identity, 16);
            return entry;
        }
    }
    return NULL;
}

bool view_bench_draft(unsigned number) {
    venue_calendar_entry *entry = staged_event(number);
    if (entry == NULL) return false;
    memcpy(entry->name, "Only A Name", 11);
    dirty = true;
    return true;
}

bool view_bench_event(unsigned number, int64_t start_utc, int64_t end_utc, const char *name) {
    venue_calendar_entry *entry = staged_event(number);
    if (entry == NULL) return false;
    entry->core.start_utc = start_utc;
    entry->core.end_utc = end_utc;
    entry->core.brand = 1;
    entry->core.status = 1;
    entry->core.kind = 1;
    memset(entry->name, 0, sizeof entry->name);
    memcpy(entry->name, name, strlen(name));
    calendar_staged.n_events++;
    dirty = true;
    return true;
}

static void stage_person(uint32_t number, const char *name, const char *email) {
    venue_people_person *record = &people_staged.person[number - 1u];
    record->number = number;
    record->active = 1;
    memcpy(record->name, name, strlen(name));
    memcpy(record->email, email, strlen(email));
    people_staged.n_people = number;
}

bool reserve_view_bench_person(uint32_t number, const char *name) {
    if (number < 1 || number > PEOPLE_CAP) return false;
    stage_person(number, name, "");
    dirty = true;
    return true;
}

bool view_bench_staff(void) {
    stage_person(VB_MIRA, "Mira Dobreva", "mira@example.com");
    stage_person(VB_TEO, "Teo Lazarov", "teo@example.com");
    stage_person(VB_DARA, "\xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0", "dara@example.com");
    dirty = true;
    return true;
}

bool reserve_view_bench_standard(void) {
    return reserve_view_bench_open() && view_bench_staff() &&
           view_bench_event(VB_WINTER, VB_OPENING, VB_OPENING + 6 * VB_HOUR, "Winter Opening") &&
           view_bench_event(VB_AFTER, VB_LATE, VB_LATE + 4 * VB_HOUR, "Late Set") &&
           view_bench_event(VB_GONE, VB_PAST, VB_PAST + 6 * VB_HOUR, "Autumn Close");
}

static bool publish(void) {
    if (!dirty) return true;
    dirty = false;
    return evtest_kit_preset(&kit, "venue.calendar", &calendar_staged, sizeof calendar_staged) == EVTEST_OK &&
           evtest_kit_preset(&kit, "venue.people", &people_staged, sizeof people_staged) == EVTEST_OK;
}

reservations_answered reserve_view_bench_answered(uint16_t tool, uint8_t outcome, uint32_t resv) {
    reservations_answered answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = VB_MIRA, .tool = tool,
                                                         .caller = CALL_CALLER_PERSON},
                                              .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 2}},
                                     .outcome = outcome};
    if (resv != 0) view_bench_resv_id(answered.reservation, resv);
    return answered;
}

evtest_rc view_bench_deliver(const reservations_answered *answered, const char *tail, bool stored) {
    uint32_t length = (uint32_t)strlen(tail);
    reservations_answered fixed = *answered;
    evtest_event event = {.kind = RESERVATIONS_ANSWERED, .len = RESERVATIONS_ANSWERED_BYTES + length, .payload = sent,
                          .time_us = 1000, .stored = stored};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, tail, length);
    if (!publish()) return EVTEST_MEMORY;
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

bool reserve_view_bench_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != RESERVATIONS_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

static bool reply_matches(const view_bench_reply *reply) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (!reserve_view_bench_rendered(&shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

bool reserve_view_bench_reply_is(const reservations_answered *answered, const char *tail, const view_bench_reply *reply) {
    return view_bench_deliver(answered, tail, false) == EVTEST_OK && reply_matches(reply);
}

bool reserve_view_bench_stored_reply_is(const reservations_answered *answered, const char *tail, const view_bench_reply *reply) {
    return view_bench_deliver(answered, tail, true) == EVTEST_OK && reply_matches(reply);
}

const char *view_bench_text(void) {
    return rendered;
}

bool view_bench_has(const char *part) {
    return strstr(rendered, part) != NULL;
}

bool view_bench_starts(const char *part) {
    return strncmp(rendered, part, strlen(part)) == 0;
}

size_t view_bench_lines_with(const char *part) {
    const char *cursor = rendered;
    size_t count = 0;
    while ((cursor = strstr(cursor, part)) != NULL) {
        count++;
        cursor += strlen(part);
    }
    return count;
}

bool view_bench_has_each(const char *const *parts) {
    for (size_t index = 0; parts[index] != NULL; index++) {
        if (!view_bench_has(parts[index])) return false;
    }
    return true;
}

bool view_bench_shows(const reservations_answered *answered, bool *is_error) {
    core_str_t text;
    return view_bench_deliver(answered, "", false) == EVTEST_OK && reserve_view_bench_rendered(&text, is_error);
}

bool view_bench_get_of(unsigned resv) {
    reservations_answered answered = reserve_view_bench_answered(RESERVATIONS_TOOL_GET, RESERVATIONS_OUTCOME_READ, resv);
    bool is_error = true;
    return view_bench_shows(&answered, &is_error) && !is_error;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    view_bench_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    view_bench_direct_run *run = out->host;
    run->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    view_bench_direct_run *run = out->host;
    *bytes = run->with_scratch ? (uint32_t)sizeof scratch : 0;
    if (run->with_scratch) memset(scratch, 0, sizeof scratch);
    return run->with_scratch ? scratch : NULL;
}

bool reserve_view_bench_direct_is(const reservations_answered *answered, const char *tail, uint32_t tail_bytes,
                          view_bench_direct_run *run) {
    const ev_view_read reads[3] = {{.state = &book_state.book, .bytes = sizeof(resv_book)},
                                   {.state = &calendar_staged, .bytes = sizeof calendar_staged},
                                   {.state = &people_staged, .bytes = sizeof people_staged}};
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = reads, .read_count = run->reads};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run, .scratch = direct_scratch};
    unsigned char payload[RESERVATIONS_ANSWERED_BYTES];
    ev_head head = {.len = RESERVATIONS_ANSWERED_BYTES + tail_bytes, .kind = RESERVATIONS_ANSWERED, .seq = 1, .time_us = 1};
    memcpy(payload, answered, sizeof payload);
    run->reserves = 0;
    run->commits = 0;
    reservations_view_module.handlers[0].handle(&view, &head, payload, &out);
    return run->reserves == 1u && run->commits == 1u;
}

bool view_bench_direct_reply(const view_bench_direct_run *run, const view_bench_reply *reply) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (!render_payload(run->bytes, run->reserved_bytes, &shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

bool reserve_view_bench_direct_text(const view_bench_direct_run *run, core_str_t *text, bool *is_error) {
    return render_payload(run->bytes, run->reserved_bytes, text, is_error);
}

void view_bench_stored_people_count(uint32_t count) {
    people_staged.n_people = count;
}
