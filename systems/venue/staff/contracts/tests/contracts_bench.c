#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"
#include "systems/venue/staff/shifts/tests/shifts_calendar.h"

enum { LOG_MAX = 512, SEEN_MAX = 64, SEEN_BYTES = 320, AREA_BYTES = 65536, JOURNAL_BYTES = 8388608, SENT_BYTES = 9216, EVENT_MARK = 0xE7, BRAND = 1 };

static shifts_calendar_foreign calendar_foreign;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static shifts_state shifts_instance_state;
static contracts_state contracts_instance_state;
static venue_calendar_state calendar_state;
static venue_calendar_state calendar_image;
static venue_people_state people_state;
static venue_people_state people_image;
static venue_money_state money_state;
static evtest_kit kit;
static bench_output seen[SEEN_MAX];
static bench_output logged[LOG_MAX];
static uint32_t logged_count;
static uint32_t seen_count;
static bool direct_only;
static bool fast_fold;
static int64_t stored_time_us = 1830000000LL * 1000000LL;

static const ev_instance instances[] = {
    {.module = &shifts_module, .state = &shifts_instance_state, .state_bytes = sizeof shifts_instance_state},
    {.module = &contracts_module, .state = &contracts_instance_state, .state_bytes = sizeof contracts_instance_state},
};

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_module calendar_module = {.name = "venue.calendar", .selectors = calendar_selectors,
                                          .selector_count = 1, .state_bytes = sizeof(venue_calendar_state)};

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_module people_module = {.name = "venue.people", .selectors = people_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(venue_people_state)};

static const ev_instance shared[] = {
    {.module = &calendar_module, .state = &calendar_state, .state_bytes = sizeof calendar_state},
    {.module = &people_module, .state = &people_state, .state_bytes = sizeof people_state},
};

static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {STAFF_CONTRACTS_PUT, &staff_contracts_put_entry},
    {STAFF_CONTRACTS_PUT_ROLE, &staff_contracts_put_role_entry},
    {STAFF_CONTRACTS_APPROVE, &staff_contracts_approve_entry},
};

bool contracts_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "staff.contracts", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    memset(&calendar_image, 0, sizeof calendar_image);
    memset(&people_image, 0, sizeof people_image);
    memset(&money_state, 0, sizeof money_state);
    logged_count = 0;
    if (!shifts_calendar_foreign_open(&calendar_foreign, NULL)) return false;
    config.foreign = &calendar_foreign.catalog;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool contracts_bench_reset(void) {
    static bool opened;
    if (!opened) {
        opened = contracts_bench_open();
        return opened;
    }
    kit.journal_used = 0;
    memset(&calendar_image, 0, sizeof calendar_image);
    memset(&people_image, 0, sizeof people_image);
    memset(&money_state, 0, sizeof money_state);
    logged_count = 0;
    stored_time_us = contracts_bench_seconds(BENCH_NOW);
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *contracts_bench_kit(void) {
    return &kit;
}

const contracts_book *contracts_bench_book(void) {
    return &contracts_instance_state.book;
}

contracts_book *bench_book_to_change(void) {
    return &contracts_instance_state.book;
}

shifts_reader contracts_bench_reader(void) {
    shifts_reader reader = {.roster = &shifts_instance_state.roster, .calendar = &calendar_state.calendar};
    return reader;
}

contracts_world contracts_bench_world(void) {
    static shifts_reader reader;
    contracts_world world;
    reader = contracts_bench_reader();
    world.book = &contracts_instance_state.book;
    world.reader = &reader;
    return world;
}

venue_money_money *bench_money_to_change(void) {
    return &money_state.money;
}

int64_t contracts_bench_seconds(int64_t seconds) {
    return seconds * 1000000;
}

int32_t contracts_bench_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int32_t contracts_bench_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int64_t bench_at(const char *day, int hour, int minute) {
    return eutime_local_to_utc(contracts_bench_day(day), hour * BENCH_HOUR + minute * 60, CONTRACTS_UTC_OFFSET_S);
}

static void log_fact(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    if (logged_count >= LOG_MAX || kind == STAFF_ANSWERED_RECORDS) return;
    logged[logged_count].kind = kind;
    logged[logged_count].len = bytes < SEEN_BYTES ? bytes : SEEN_BYTES;
    logged[logged_count].time_us = time_us;
    memcpy(logged[logged_count].bytes, payload, logged[logged_count].len);
    logged_count++;
}

bool contracts_bench_fold_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = time_us, .stored = true};
    log_fact(kind, payload, bytes, time_us);
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool contracts_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    return contracts_bench_fold_at(kind, payload, bytes, contracts_bench_seconds(BENCH_NOW));
}

bool bench_fold_planned(const staff_planned *planned, const staff_schedule_row *rows) {
    uint32_t tail_bytes = (uint32_t)planned->row_count * sizeof rows[0];
    memset(sent, 0, sizeof sent);
    memcpy(sent, planned, sizeof *planned);
    memcpy(sent + sizeof *planned, rows, tail_bytes);
    return contracts_bench_fold(STAFF_CONTRACTS_PLANNED_SET, sent, (uint32_t)sizeof *planned + tail_bytes);
}

void contracts_bench_event_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number) {
    memset(identity, 0, STAFF_ID_BYTES);
    identity[0] = EVENT_MARK;
    identity[1] = (uint8_t)number;
    identity[2] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

static venue_calendar_entry *calendar_slot(unsigned number) {
    uint8_t identity[STAFF_ID_BYTES];
    venue_calendar_calendar *image = &calendar_image.calendar;
    contracts_bench_event_id(identity, number);
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (image->events[index].used != 0 && memcmp(image->events[index].core.event_id, identity, sizeof identity) == 0) {
            return &image->events[index];
        }
    }
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (image->events[index].used == 0) return &image->events[index];
    }
    return NULL;
}

static bool place_event(unsigned number, int64_t start, int64_t end) {
    venue_calendar_entry *entry = calendar_slot(number);
    if (entry == NULL) return false;
    if (entry->used == 0) calendar_image.calendar.n_events++;
    entry->used = 1;
    entry->core.start_utc = start;
    entry->core.end_utc = end;
    entry->core.brand = BRAND;
    entry->core.status = 1;
    entry->core.kind = 1;
    contracts_bench_event_id(entry->core.event_id, number);
    return true;
}

bool contracts_bench_commit_calendar(void) {
    return evtest_kit_preset(&kit, "venue.calendar", &calendar_image.calendar, sizeof calendar_image.calendar) ==
           EVTEST_OK;
}

bool bench_commit_people(void) {
    return evtest_kit_preset(&kit, "venue.people", &people_image.people, sizeof people_image.people) == EVTEST_OK;
}

static bool known_event(unsigned number) {
    venue_calendar_entry *entry = calendar_slot(number);
    return entry != NULL && entry->used != 0;
}

static uint8_t next_slot(unsigned event, uint8_t position) {
    uint8_t identity[STAFF_ID_BYTES];
    uint8_t taken = 0;
    contracts_bench_event_id(identity, event);
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &shifts_instance_state.roster.event[index];
        if (entry->state == SHIFTS_ENTRY_FREE || memcmp(entry->identity, identity, sizeof identity) != 0) continue;
        for (uint32_t row = 0; row < entry->n_rows && row < SHIFTS_PER_EVENT; row++) {
            if (entry->row[row].position == position) taken++;
        }
    }
    return (uint8_t)(taken + 1u);
}

bool bench_shift_at(unsigned event, int64_t start_utc, int64_t end_utc, const bench_shift_spec *who) {
    staff_shift_row row = {.position = who->position, .slot = 1, .person = who->person,
                           .flags = STAFF_ROW_ADDED | (who->fixed ? STAFF_ROW_TIMES_FIXED : 0),
                           .pay_cents = STAFF_PAY_NONE};
    if (!known_event(event) && !place_event(event, start_utc, end_utc)) return false;
    contracts_bench_event_id(row.event, event);
    row.slot = next_slot(event, who->position);
    return contracts_bench_commit_calendar() && contracts_bench_fold(STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

bool bench_shift(const bench_shift_spec *spec) {
    int64_t start_utc = bench_at(spec->night, spec->start_hour, spec->start_minute);
    return bench_shift_at(spec->event, start_utc, start_utc + (int64_t)spec->minutes * 60, spec);
}

static bool scene_positions(void) {
    staff_position bar = {.position = BENCH_BAR, .pay_cents = 5000, .name = "Bar"};
    staff_position door = {.position = BENCH_DOOR, .pay_cents = 5000, .name = "Door"};
    staff_position booth = {.position = BENCH_DJ, .pay_cents = 5000, .name = "Booth"};
    return contracts_bench_fold(STAFF_SHIFTS_POSITION_SET, &bar, sizeof bar) &&
           contracts_bench_fold(STAFF_SHIFTS_POSITION_SET, &door, sizeof door) &&
           contracts_bench_fold(STAFF_SHIFTS_POSITION_SET, &booth, sizeof booth);
}

bool bench_scene(void) {
    static const char *const names[] = {"Ana Sample", "Ben Sample", "Cai Sample", "Dia Sample", "Eva Sample"};
    venue_people_people *image = &people_image.people;
    if (!contracts_bench_reset() || !scene_positions()) return false;
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        venue_people_person *person = &image->person[image->n_people++];
        person->number = index + 1u;
        person->active = 1;
        memcpy(person->name, names[index], strlen(names[index]));
    }
    return bench_commit_people() && contracts_bench_commit_calendar();
}

call_request contracts_bench_call(uint16_t tool) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = BENCH_DECIDER, .tool = tool,
                                .caller = CALL_CALLER_PERSON};
    return call;
}

staff_put_contract bench_request_of(const staff_contract *contract) {
    staff_put_contract request = {.call = contracts_bench_call(STAFF_TOOL_SET_CONTRACT), .contract = contract->contract,
                                  .kind = contract->kind, .reference_months = contract->reference_months,
                                  .person = contract->person, .start_day = contract->start_day,
                                  .end_day = contract->end_day, .daily_minutes = contract->daily_minutes,
                                  .break_minutes = contract->break_minutes, .flags = contract->flags,
                                  .register_day = contract->register_day, .medical_day = contract->medical_day,
                                  .period_start_day = contract->period_start_day, .position = contract->position};
    memcpy(request.reserved, contract->reserved, sizeof request.reserved);
    return request;
}

static bool fold_head(contracts_book *state, const ev_head *head, const void *payload) {
    const ev_selector *selector = &contracts_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != head->kind || head->len < selector->folds[index].least) continue;
        selector->folds[index].fold(state, head, payload);
        return true;
    }
    return false;
}

static void keep_kit_outputs(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = evtest_output_count(&kit.bench);
    seen_count = 0;
    for (uint32_t index = 0; index < count && index < SEEN_MAX; index++) {
        if (!evtest_output(&kit.bench, index, &head, &payload)) continue;
        seen[seen_count].kind = head.kind;
        seen[seen_count].len = head.len < SEEN_BYTES ? head.len : SEEN_BYTES;
        memcpy(seen[seen_count].bytes, payload, seen[seen_count].len);
        seen[seen_count].time_us = head.time_us;
        log_fact(seen[seen_count].kind, seen[seen_count].bytes, seen[seen_count].len, head.time_us);
        seen_count++;
    }
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    (void)out;
    if (seen_count >= SEEN_MAX || length > SEEN_BYTES) return NULL;
    seen[seen_count].kind = kind;
    seen[seen_count].len = length;
    return seen[seen_count].bytes;
}

static void direct_commit(ev_out *out) {
    (void)out;
    seen_count++;
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint32_t index = 0; index < contracts_module.handler_count; index++) {
        if (contracts_module.handlers[index].kind == kind) return &contracts_module.handlers[index];
    }
    return NULL;
}

static evtest_rc direct_step(const evtest_event *event, uint32_t fixed_bytes) {
    ev_view_read reads[3] = {{.state = &contracts_instance_state.book, .bytes = sizeof(contracts_book)},
                             {.state = &shifts_instance_state.roster, .bytes = sizeof(shifts_roster)},
                             {.state = &people_state.people, .bytes = sizeof(venue_people_people)}};
    ev_view view = {.reads = reads, .read_count = 3, .tail = sent + fixed_bytes, .tail_bytes = event->len - fixed_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit};
    ev_head head = {.len = event->len, .kind = event->kind, .seq = 1, .time_us = event->time_us};
    const ev_handler *handler = handler_of(event->kind);
    seen_count = 0;
    if (handler == NULL) return EVTEST_NOT_HANDLED;
    handler->handle(&view, &head, sent, &out);
    for (uint32_t index = 0; index < seen_count; index++) {
        ev_head fact = {.len = seen[index].len, .kind = seen[index].kind, .seq = 1, .time_us = event->time_us};
        seen[index].time_us = event->time_us;
        if (fast_fold) {
            (void)fold_head(&contracts_instance_state.book, &fact, seen[index].bytes);
        } else if (!contracts_bench_fold_at(seen[index].kind, seen[index].bytes, seen[index].len, event->time_us)) {
            return EVTEST_INVALID;
        }
    }
    return EVTEST_OK;
}

static uint32_t fixed_bytes_of(uint16_t kind) {
    if (kind == STAFF_CONTRACTS_PUT) return sizeof(staff_put_contract);
    return kind == STAFF_CONTRACTS_PUT_ROLE ? sizeof(staff_put_role) : sizeof(staff_approve);
}

static evtest_rc deliver(uint16_t kind, uint32_t len, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = sent, .time_us = time_us, .stored = true};
    evtest_rc result = direct_only ? EVTEST_INVALID : evtest_kit_step(&kit, &event);
    if (result == EVTEST_INVALID) return direct_step(&event, fixed_bytes_of(kind));
    keep_kit_outputs();
    return result;
}

evtest_rc bench_send_put(const staff_contract *contract) {
    staff_put_contract request = bench_request_of(contract);
    bench_payload payload = {&request, sizeof request, NULL, 0};
    return bench_send_full(STAFF_CONTRACTS_PUT, &payload, contracts_bench_seconds(BENCH_NOW));
}

evtest_rc bench_send_role(uint8_t position, uint8_t role) {
    staff_put_role request = {.call = contracts_bench_call(STAFF_TOOL_SET_ROLE), .position = position, .role = role};
    bench_payload payload = {&request, sizeof request, NULL, 0};
    return bench_send_full(STAFF_CONTRACTS_PUT_ROLE, &payload, contracts_bench_seconds(BENCH_NOW));
}

evtest_rc bench_send_approve(const bench_approval *approval) {
    bench_payload payload = {&approval->request, sizeof approval->request, approval->rows,
                             (uint32_t)approval->request.row_count * (uint32_t)sizeof(staff_schedule_row)};
    return bench_send_full(STAFF_CONTRACTS_APPROVE, &payload,
                           approval->time_unknown ? INT64_MIN : contracts_bench_seconds(approval->decided_s));
}

bool bench_fold_into(contracts_book *state, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = stored_time_us};
    return fold_head(state, &head, payload);
}

void bench_set_stored_time(int64_t time_us) {
    stored_time_us = time_us;
}

uint32_t contracts_bench_logged(void) {
    return logged_count;
}

bool bench_replay_into(contracts_book *state, bool twice) {
    memset(state, 0, sizeof *state);
    for (uint32_t index = 0; index < logged_count; index++) {
        ev_head head = {.len = logged[index].len, .kind = logged[index].kind, .seq = 1, .time_us = logged[index].time_us};
        if (!fold_head(state, &head, logged[index].bytes)) continue;
        if (twice && logged[index].kind != STAFF_CONTRACTS_REJECTED) (void)fold_head(state, &head, logged[index].bytes);
    }
    return true;
}

void bench_set_direct(bool direct) {
    direct_only = direct;
    fast_fold = false;
}

void bench_set_fast(bool fast) {
    direct_only = fast;
    fast_fold = fast;
}

void bench_clear_book(void) {
    memset(&contracts_instance_state, 0, sizeof contracts_instance_state);
    stored_time_us = contracts_bench_seconds(BENCH_NOW);
    logged_count = 0;
    kit.journal_used = 0;
    seen_count = 0;
}

evtest_rc bench_send_full(uint16_t kind, const bench_payload *payload, int64_t time_us) {
    memset(sent, 0, sizeof sent);
    memcpy(sent, payload->fixed, payload->fixed_bytes);
    if (payload->tail_bytes > 0) memcpy(sent + payload->fixed_bytes, payload->tail, payload->tail_bytes);
    return deliver(kind, payload->fixed_bytes + payload->tail_bytes, time_us);
}

uint32_t bench_output_count(void) {
    return seen_count;
}

const bench_output *contracts_bench_output_at(uint32_t index) {
    return index < seen_count ? &seen[index] : NULL;
}

