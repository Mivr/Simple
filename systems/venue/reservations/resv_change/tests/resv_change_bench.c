#include <stdio.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"

enum { AREA_BYTES = 65536, STEP_BYTES = 16384, JOURNAL_BYTES = 4194304, MICROSECONDS = 1000000, ARRIVAL_DEFAULT = 1290 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[BENCH_TEXT_MAX];
static resv_state book_state;
static venue_calendar_state calendar_state;
static venue_calendar_state calendar_image;
static evtest_kit kit;
static bool refusing;
static int64_t step_time_us = (int64_t)BENCH_NOW * MICROSECONDS;

static void refuser_on_requested(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, RESERVATIONS_PUT, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = RESERVATIONS_REQUESTED, .least = sizeof(reservations_requested), .entry = &reservations_requested_entry,
     .handle = refuser_on_requested},
};

static const ev_module refuser_module = {.name = "reservations.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance instances[] = {
    {.module = &resv_module, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &resv_change_module},
    {.module = &refuser_module},
};

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_module calendar_module = {.name = "venue.calendar", .selectors = calendar_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(venue_calendar_state)};

static const ev_instance shared[] = {
    {.module = &calendar_module, .state = &calendar_state, .state_bytes = sizeof calendar_state},
};

static const ev_subsystem subsystem = {.name = "reservations", .catalog = &reservations_catalog, .instances = instances,
                                       .instance_count = 3};

static const ev_kind_ref inputs[] = {
    {RESERVATIONS_BOOK, &reservations_book_entry},     {RESERVATIONS_UPDATE, &reservations_update_entry},
    {RESERVATIONS_CANCEL, &reservations_cancel_entry}, {RESERVATIONS_REINSTATE, &reservations_reinstate_entry},
    {RESERVATIONS_APPLY, &reservations_apply_entry},   {RESERVATIONS_FAIL, &reservations_fail_entry},
};

bool resv_change_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "reservations.change", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    refusing = false;
    step_time_us = resv_change_bench_seconds(BENCH_NOW);
    memset(&calendar_image, 0, sizeof calendar_image);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *resv_change_bench_kit(void) {
    return &kit;
}

const resv_book *resv_change_bench_book(void) {
    return &book_state.book;
}

const venue_calendar_calendar *resv_change_bench_calendar(void) {
    return &calendar_state.calendar;
}

void resv_change_bench_refusing(bool value) {
    refusing = value;
}

void resv_change_bench_set_time(int64_t time_us) {
    step_time_us = time_us;
}

int64_t resv_change_bench_seconds(int64_t seconds) {
    return seconds * MICROSECONDS;
}

void resv_change_bench_id(uint8_t identity[16], uint32_t number) {
    static const uint8_t base[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0x4d, 0x2a,
                                     0x9f, 0x15, 0x88, 0x09, 0x4f, 0x3c, 0x00, 0x00};
    memcpy(identity, base, sizeof base);
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

void resv_change_bench_event_id(uint8_t identity[16], uint32_t number) {
    memset(identity, 0, 16);
    identity[0] = 0x6f;
    identity[6] = 0x4c;
    identity[8] = 0x8e;
    identity[15] = (uint8_t)number;
}

void bench_table(char table[16], const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    memset(table, 0, 16);
    if (length > 0) memcpy(table, text, length < 16 ? length : 16);
}

bool resv_change_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = resv_change_bench_seconds(BENCH_NOW), .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

static bool place_event(const calendar_event_set *core) {
    venue_calendar_calendar *image = &calendar_image.calendar;
    if (image->n_events >= VENUE_CALENDAR_EVENTS_CAP) return false;
    image->events[image->n_events].core = *core;
    image->events[image->n_events].used = 1;
    image->n_events++;
    return evtest_kit_preset(&kit, "venue.calendar", image, sizeof *image) == EVTEST_OK;
}

bool bench_add_event(unsigned number, int64_t start, int64_t end) {
    calendar_event_set core = {.start_utc = start, .end_utc = end, .brand = 1, .status = 1, .kind = 1};
    resv_change_bench_event_id(core.event_id, number);
    return place_event(&core);
}

bool bench_add_draft_event(unsigned number) {
    calendar_event_set core = {.start_utc = BENCH_EVENT_START, .end_utc = BENCH_EVENT_END, .brand = 0};
    resv_change_bench_event_id(core.event_id, number);
    return place_event(&core);
}

static reservations_core core_of(unsigned reservation, unsigned event, const char *table, uint8_t status) {
    reservations_core core;
    memset(&core, 0, sizeof core);
    resv_change_bench_id(core.reservation, reservation);
    resv_change_bench_event_id(core.event, event);
    bench_table(core.table, table);
    core.created_utc = BENCH_NOW - 7200;
    core.updated_utc = BENCH_NOW - 3600;
    core.arrival_min = ARRIVAL_DEFAULT;
    core.party = 4;
    core.status = status;
    core.lang[0] = 'e';
    core.lang[1] = 'n';
    return core;
}

bool bench_seed_with_status(unsigned reservation, unsigned event, uint8_t status) {
    reservations_core core = core_of(reservation, event, "booth-1", status);
    return resv_change_bench_fold_stored(RESERVATIONS_SET, &core, sizeof core);
}

bool resv_change_bench_seed_row(uint32_t reservation, uint32_t event, const char *table) {
    reservations_core core = core_of(reservation, event, table, RESERVATIONS_STATUS_ACTIVE);
    return resv_change_bench_fold_stored(RESERVATIONS_SET, &core, sizeof core);
}

bool bench_seed_cancelled(unsigned reservation, unsigned event, const char *table) {
    reservations_core core = core_of(reservation, event, table, RESERVATIONS_STATUS_CANCELLED);
    return resv_change_bench_fold_stored(RESERVATIONS_SET, &core, sizeof core);
}

bool bench_open_night(void) {
    return resv_change_bench_open() && bench_add_event(1, BENCH_EVENT_START, BENCH_EVENT_END) && resv_change_bench_seed_row(1, 1, "booth-1");
}

bool bench_seed_many(unsigned first, unsigned last) {
    for (unsigned reservation = first; reservation <= last; reservation++) {
        char table[16];
        (void)snprintf(table, sizeof table, "seat-%u", reservation);
        if (!resv_change_bench_seed_row(reservation, 1, table)) return false;
    }
    return true;
}

call_request resv_change_bench_call(uint16_t tool) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = BENCH_PERSON, .tool = tool,
                                .caller = CALL_CALLER_PERSON};
    return call;
}

evtest_rc bench_send_payload(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    uint32_t tail_bytes = tail == NULL ? 0u : (uint32_t)strlen(tail);
    evtest_event event = {.kind = kind, .len = fixed_bytes + tail_bytes, .payload = sent, .time_us = step_time_us,
                          .stored = true};
    if (fixed_bytes + tail_bytes > sizeof sent) return EVTEST_ARG;
    memset(sent, 0, sizeof sent);
    memcpy(sent, fixed, fixed_bytes);
    if (tail_bytes > 0) memcpy(sent + fixed_bytes, tail, tail_bytes);
    return evtest_kit_step(&kit, &event);
}

static void target_id(uint8_t identity[16], unsigned number) {
    if (number == 0) memset(identity, 0, 16);
    else resv_change_bench_id(identity, number);
}

static uint16_t length_of(const char *text) {
    return text == NULL ? 0u : (uint16_t)strlen(text);
}

static const char *book_tail(const bench_booking *booking) {
    static char tail[BENCH_TEXT_MAX];
    (void)snprintf(tail, sizeof tail, "%s%s%s%s", booking->name == NULL ? "" : booking->name,
                   booking->phone == NULL ? "" : booking->phone, booking->email == NULL ? "" : booking->email,
                   booking->notes == NULL ? "" : booking->notes);
    return tail;
}

evtest_rc bench_book_request(const bench_booking *booking) {
    reservations_book request = {.call = resv_change_bench_call(RESERVATIONS_TOOL_BOOK), .party = booking->party,
                                 .arrival_min = booking->arrival == 0 ? ARRIVAL_DEFAULT : booking->arrival,
                                 .name_bytes = length_of(booking->name), .phone_bytes = length_of(booking->phone),
                                 .email_bytes = length_of(booking->email), .notes_bytes = length_of(booking->notes)};
    const char *lang = booking->lang == NULL ? "en" : booking->lang;
    resv_change_bench_event_id(request.event, booking->event);
    bench_table(request.table, booking->table);
    memcpy(request.lang, lang, sizeof request.lang);
    return bench_send_payload(RESERVATIONS_BOOK, &request, sizeof request, book_tail(booking));
}

evtest_rc bench_update_request(const bench_update *update) {
    reservations_update request = {.call = resv_change_bench_call(RESERVATIONS_TOOL_UPDATE), .party = update->party,
                                   .arrival_min = update->arrival, .fields = update->fields,
                                   .notes_bytes = length_of(update->notes)};
    target_id(request.reservation, update->reservation);
    bench_table(request.table, update->table);
    return bench_send_payload(RESERVATIONS_UPDATE, &request, sizeof request, update->notes);
}

evtest_rc bench_cancel_identity(const uint8_t identity[16], const char *reason) {
    reservations_cancel request = {.call = resv_change_bench_call(RESERVATIONS_TOOL_CANCEL), .reason_bytes = length_of(reason)};
    memcpy(request.reservation, identity, sizeof request.reservation);
    return bench_send_payload(RESERVATIONS_CANCEL, &request, sizeof request, reason);
}

evtest_rc bench_cancel_request(unsigned reservation, const char *reason) {
    reservations_cancel request = {.call = resv_change_bench_call(RESERVATIONS_TOOL_CANCEL), .reason_bytes = length_of(reason)};
    target_id(request.reservation, reservation);
    return bench_send_payload(RESERVATIONS_CANCEL, &request, sizeof request, reason);
}

evtest_rc bench_reinstate_request(unsigned reservation) {
    reservations_reinstate request = {.call = resv_change_bench_call(RESERVATIONS_TOOL_REINSTATE)};
    target_id(request.reservation, reservation);
    return bench_send_payload(RESERVATIONS_REINSTATE, &request, sizeof request, NULL);
}

static evtest_rc send_outcome(uint16_t kind, uint32_t change, const char *reason) {
    reservations_outcome outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    if (reason != NULL) memcpy(outcome.reason, reason, strlen(reason));
    return bench_send_payload(kind, &outcome, sizeof outcome, NULL);
}

evtest_rc resv_change_bench_apply(uint32_t change) {
    return send_outcome(RESERVATIONS_APPLY, change, NULL);
}

evtest_rc resv_change_bench_fail(uint32_t change, const char *reason) {
    return send_outcome(RESERVATIONS_FAIL, change, reason);
}

const resv_record *bench_mirror_identity(const uint8_t identity[16]) {
    for (size_t index = 0; index < RESV_RECORDS_CAP; index++) {
        const resv_record *record = &resv_change_bench_book()->records[index];
        if (record->flags != 0 && memcmp(record->core.reservation, identity, 16) == 0) return record;
    }
    return NULL;
}

const resv_record *resv_change_bench_mirror(uint32_t reservation) {
    uint8_t identity[16];
    resv_change_bench_id(identity, reservation);
    return bench_mirror_identity(identity);
}

static bool raw_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&kit.bench, index, head, payload);
}

uint32_t resv_change_bench_wakes(void) {
    uint32_t wakes = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; raw_output(index, &head, &payload); index++) {
        if (head.kind == RESERVATIONS_CLOCK_WAKE) wakes++;
    }
    return wakes;
}

uint32_t resv_change_bench_outputs(void) {
    return evtest_output_count(&kit.bench) - resv_change_bench_wakes();
}

static const unsigned char *output_of(uint32_t index, ev_head *head) {
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    for (uint32_t raw = 0; raw_output(raw, head, &payload); raw++) {
        if (head->kind == RESERVATIONS_CLOCK_WAKE) continue;
        if (seen == index) return payload;
        seen++;
    }
    return NULL;
}

uint16_t resv_change_bench_kind(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? EV_NO_KIND : head.kind;
}

reservations_requested bench_requested(uint32_t index) {
    ev_head head;
    reservations_requested requested;
    const unsigned char *payload = output_of(index, &head);
    memset(&requested, 0xEE, sizeof requested);
    if (payload != NULL && head.kind == RESERVATIONS_REQUESTED) memcpy(&requested, payload, sizeof requested);
    return requested;
}

reservations_answered bench_answered(uint32_t index) {
    ev_head head;
    reservations_answered answered;
    const unsigned char *payload = output_of(index, &head);
    memset(&answered, 0xEE, sizeof answered);
    if (payload != NULL && head.kind == RESERVATIONS_ANSWERED) memcpy(&answered, payload, sizeof answered);
    return answered;
}

reservations_rejected resv_change_bench_rejected(uint32_t index) {
    ev_head head;
    reservations_rejected rejected;
    const unsigned char *payload = output_of(index, &head);
    memset(&rejected, 0xEE, sizeof rejected);
    if (payload != NULL && head.kind == RESERVATIONS_REJECTED) memcpy(&rejected, payload, sizeof rejected);
    return rejected;
}

uint32_t bench_forgotten(uint32_t index) {
    ev_head head;
    reservations_forgotten forgotten = {.change = UINT32_MAX};
    const unsigned char *payload = output_of(index, &head);
    if (payload != NULL && head.kind == RESERVATIONS_CHANGE_FORGOTTEN) memcpy(&forgotten, payload, sizeof forgotten);
    return forgotten.change;
}

uint32_t bench_tail_bytes(uint32_t index) {
    ev_head head;
    const unsigned char *payload = output_of(index, &head);
    return payload == NULL ? 0u : head.len;
}

const unsigned char *bench_tail(uint32_t index) {
    ev_head head;
    const unsigned char *payload = output_of(index, &head);
    return payload == NULL ? NULL : payload + sizeof(reservations_requested);
}

uint32_t bench_last_change(void) {
    return resv_change_bench_book()->last_change;
}

uint8_t resv_change_bench_reason(void) {
    uint32_t last = resv_change_bench_outputs();
    reservations_answered answered;
    if (last == 0) return BENCH_NO_OUTPUT;
    answered = bench_answered(last - 1u);
    return answered.outcome == RESERVATIONS_OUTCOME_REFUSED ? answered.reason : 0;
}
