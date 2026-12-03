#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { LOG_MAX = 512, SEEN_MAX = 64, SEEN_BYTES = 320, AREA_BYTES = 65536, JOURNAL_BYTES = 8388608, SENT_BYTES = 9216, EVENT_MARK = 0xE7, BRAND = 1 };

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

bool bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "staff.contracts", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    memset(&calendar_image, 0, sizeof calendar_image);
    memset(&people_image, 0, sizeof people_image);
    memset(&money_state, 0, sizeof money_state);
    logged_count = 0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool bench_reset(void) {
    static bool opened;
    if (!opened) {
        opened = bench_open();
        return opened;
    }
    kit.journal_used = 0;
    memset(&calendar_image, 0, sizeof calendar_image);
    memset(&people_image, 0, sizeof people_image);
    memset(&money_state, 0, sizeof money_state);
    logged_count = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *bench_kit(void) {
    return &kit;
}

const contracts_book *bench_book(void) {
    return &contracts_instance_state.book;
}

contracts_book *bench_book_to_change(void) {
    return &contracts_instance_state.book;
}

shifts_reader bench_reader(void) {
    shifts_reader reader = {.roster = &shifts_instance_state.roster, .calendar = &calendar_state.calendar};
    return reader;
}

contracts_world bench_world(void) {
    static shifts_reader reader;
    contracts_world world;
    reader = bench_reader();
    world.book = &contracts_instance_state.book;
    world.reader = &reader;
    return world;
}

venue_money_money *bench_money_to_change(void) {
    return &money_state.money;
}

int64_t bench_seconds(int64_t seconds) {
    return seconds * 1000000;
}

int32_t bench_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int32_t bench_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int64_t bench_at(const char *day, int hour, int minute) {
    return eutime_local_to_utc(bench_day(day), hour * BENCH_HOUR + minute * 60, CONTRACTS_UTC_OFFSET_S);
}

static void log_fact(uint16_t kind, const void *payload, uint32_t bytes) {
    if (logged_count >= LOG_MAX || kind == STAFF_ANSWERED_RECORDS) return;
    logged[logged_count].kind = kind;
    logged[logged_count].len = bytes < SEEN_BYTES ? bytes : SEEN_BYTES;
    memcpy(logged[logged_count].bytes, payload, logged[logged_count].len);
    logged_count++;
}

bool bench_fold_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = time_us, .stored = true};
    log_fact(kind, payload, bytes);
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    return bench_fold_at(kind, payload, bytes, bench_seconds(BENCH_NOW));
}

bool bench_fold_planned(const staff_planned *planned, const staff_schedule_row *rows) {
    uint32_t tail_bytes = (uint32_t)planned->row_count * sizeof rows[0];
    memset(sent, 0, sizeof sent);
    memcpy(sent, planned, sizeof *planned);
    memcpy(sent + sizeof *planned, rows, tail_bytes);
    return bench_fold(STAFF_CONTRACTS_PLANNED_SET, sent, (uint32_t)sizeof *planned + tail_bytes);
}

void bench_event_id(uint8_t identity[STAFF_ID_BYTES], unsigned number) {
    memset(identity, 0, STAFF_ID_BYTES);
    identity[0] = EVENT_MARK;
    identity[1] = (uint8_t)number;
    identity[2] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

static venue_calendar_entry *calendar_slot(unsigned number) {
    uint8_t identity[STAFF_ID_BYTES];
    venue_calendar_calendar *image = &calendar_image.calendar;
    bench_event_id(identity, number);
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
    bench_event_id(entry->core.event_id, number);
    return true;
}

bool bench_commit_calendar(void) {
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
    bench_event_id(identity, event);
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
    bench_event_id(row.event, event);
    row.slot = next_slot(event, who->position);
    return bench_commit_calendar() && bench_fold(STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

bool bench_shift(const bench_shift_spec *spec) {
    int64_t start_utc = bench_at(spec->night, spec->start_hour, spec->start_minute);
    return bench_shift_at(spec->event, start_utc, start_utc + (int64_t)spec->minutes * 60, spec);
}

static bool scene_positions(void) {
    staff_position bar = {.position = BENCH_BAR, .pay_cents = 5000, .name = "Bar"};
    staff_position door = {.position = BENCH_DOOR, .pay_cents = 5000, .name = "Door"};
    staff_position booth = {.position = BENCH_DJ, .pay_cents = 5000, .name = "Booth"};
    return bench_fold(STAFF_SHIFTS_POSITION_SET, &bar, sizeof bar) &&
           bench_fold(STAFF_SHIFTS_POSITION_SET, &door, sizeof door) &&
           bench_fold(STAFF_SHIFTS_POSITION_SET, &booth, sizeof booth);
}

bool bench_scene(void) {
    static const char *const names[] = {"Ana Sample", "Ben Sample", "Cai Sample", "Dia Sample", "Eva Sample"};
    venue_people_people *image = &people_image.people;
    if (!bench_reset() || !scene_positions()) return false;
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        venue_people_person *person = &image->person[image->n_people++];
        person->number = index + 1u;
        person->active = 1;
        memcpy(person->name, names[index], strlen(names[index]));
    }
    return bench_commit_people() && bench_commit_calendar();
}

call_request bench_call(uint16_t tool) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = BENCH_DECIDER, .tool = tool,
                                .caller = CALL_CALLER_PERSON};
    return call;
}

staff_put_contract bench_request_of(const staff_contract *contract) {
    staff_put_contract request = {.call = bench_call(STAFF_TOOL_SET_CONTRACT), .contract = contract->contract,
                                  .kind = contract->kind, .reference_months = contract->reference_months,
                                  .person = contract->person, .start_day = contract->start_day,
                                  .end_day = contract->end_day, .daily_minutes = contract->daily_minutes,
                                  .break_minutes = contract->break_minutes, .flags = contract->flags,
                                  .register_day = contract->register_day, .medical_day = contract->medical_day,
                                  .period_start_day = contract->period_start_day, .position = contract->position};
    memcpy(request.reserved, contract->reserved, sizeof request.reserved);
    return request;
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
        log_fact(seen[seen_count].kind, seen[seen_count].bytes, seen[seen_count].len);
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
        if (!bench_fold_at(seen[index].kind, seen[index].bytes, seen[index].len, event->time_us)) return EVTEST_INVALID;
    }
    return EVTEST_OK;
}

static uint32_t fixed_bytes_of(uint16_t kind) {
    if (kind == STAFF_CONTRACTS_PUT) return sizeof(staff_put_contract);
    return kind == STAFF_CONTRACTS_PUT_ROLE ? sizeof(staff_put_role) : sizeof(staff_approve);
}

static evtest_rc deliver(uint16_t kind, uint32_t len, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = sent, .time_us = time_us, .stored = true};
    evtest_rc result = evtest_kit_step(&kit, &event);
    if (result == EVTEST_INVALID) return direct_step(&event, fixed_bytes_of(kind));
    keep_kit_outputs();
    return result;
}

evtest_rc bench_send_raw(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const void *tail, uint32_t tail_bytes) {
    memset(sent, 0, sizeof sent);
    memcpy(sent, fixed, fixed_bytes);
    if (tail_bytes > 0) memcpy(sent + fixed_bytes, tail, tail_bytes);
    return deliver(kind, fixed_bytes + tail_bytes, bench_seconds(BENCH_NOW));
}

evtest_rc bench_send_put(const staff_contract *contract) {
    staff_put_contract request = bench_request_of(contract);
    return bench_send_raw(STAFF_CONTRACTS_PUT, &request, sizeof request, NULL, 0);
}

evtest_rc bench_send_role(uint8_t position, uint8_t role) {
    staff_put_role request = {.call = bench_call(STAFF_TOOL_SET_ROLE), .position = position, .role = role};
    return bench_send_raw(STAFF_CONTRACTS_PUT_ROLE, &request, sizeof request, NULL, 0);
}

evtest_rc bench_send_approve(const bench_approval *approval) {
    uint32_t tail_bytes = (uint32_t)approval->request.row_count * (uint32_t)sizeof(staff_schedule_row);
    memset(sent, 0, sizeof sent);
    memcpy(sent, &approval->request, sizeof approval->request);
    if (tail_bytes > 0) memcpy(sent + sizeof approval->request, approval->rows, tail_bytes);
    return deliver(STAFF_CONTRACTS_APPROVE, (uint32_t)sizeof approval->request + tail_bytes,
                   approval->time_unknown ? INT64_MIN : bench_seconds(approval->decided_s));
}

uint32_t bench_count(void) {
    return seen_count;
}

static const unsigned char *payload_at(uint32_t index, uint16_t kind) {
    if (index >= seen_count || seen[index].kind != kind) return NULL;
    return seen[index].bytes;
}

uint16_t bench_kind(uint32_t index) {
    return index < seen_count ? seen[index].kind : EV_NO_KIND;
}

staff_answered_records bench_answered(uint32_t index) {
    staff_answered_records answered;
    const unsigned char *payload = payload_at(index, STAFF_ANSWERED_RECORDS);
    memset(&answered, 0, sizeof answered);
    if (payload != NULL) memcpy(&answered, payload, sizeof answered);
    return answered;
}

staff_contract_refusal bench_refusal(uint32_t index) {
    staff_contract_refusal refusal;
    const unsigned char *payload = payload_at(index, STAFF_CONTRACTS_REJECTED);
    memset(&refusal, 0, sizeof refusal);
    if (payload != NULL) memcpy(&refusal, payload, sizeof refusal);
    return refusal;
}

staff_contract bench_contract_at(uint32_t index) {
    staff_contract contract;
    const unsigned char *payload = payload_at(index, STAFF_CONTRACTS_CONTRACT_SET);
    memset(&contract, 0, sizeof contract);
    if (payload != NULL) memcpy(&contract, payload, sizeof contract);
    return contract;
}

staff_approval bench_approved_at(uint32_t index) {
    staff_approval approval;
    const unsigned char *payload = payload_at(index, STAFF_CONTRACTS_APPROVED);
    memset(&approval, 0, sizeof approval);
    if (payload != NULL) memcpy(&approval, payload, sizeof approval);
    return approval;
}

staff_planned bench_planned_at(uint32_t index) {
    staff_planned planned;
    const unsigned char *payload = payload_at(index, STAFF_CONTRACTS_PLANNED_SET);
    memset(&planned, 0, sizeof planned);
    if (payload != NULL) memcpy(&planned, payload, sizeof planned);
    return planned;
}

uint8_t bench_outcome(void) {
    uint32_t count = bench_count();
    if (count == 0) return 0;
    return bench_answered(count - 1u).outcome;
}

uint8_t bench_reason(void) {
    uint32_t count = bench_count();
    if (count == 0) return 0;
    return bench_kind(count - 1u) == STAFF_ANSWERED_RECORDS ? bench_answered(count - 1u).reason : 0xFF;
}

static uint8_t verdict(evtest_rc sent_ok) {
    if (sent_ok != EVTEST_OK) return 0xFE;
    if (bench_outcome() == STAFF_OUTCOME_REFUSED) return bench_reason();
    return bench_outcome() == STAFF_OUTCOME_UNCHANGED ? BENCH_NOTHING : BENCH_ACCEPTED;
}

uint8_t bench_put_verdict(const staff_contract *contract) {
    return verdict(bench_send_put(contract));
}

uint8_t bench_role_verdict(uint8_t position, uint8_t role) {
    return verdict(bench_send_role(position, role));
}

bool bench_put(const staff_contract *contract) {
    return bench_put_verdict(contract) == BENCH_ACCEPTED;
}

bool bench_role(uint8_t position, uint8_t role) {
    return bench_role_verdict(position, role) == BENCH_ACCEPTED;
}

staff_contract bench_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes) {
    staff_contract contract = {.kind = kind, .person = person, .start_day = bench_day(start_day),
                               .daily_minutes = daily_minutes};
    if (kind == STAFF_KIND_PART_TIME || kind == STAFF_KIND_FULL_TIME) {
        contract.register_day = contract.start_day;
        contract.medical_day = contract.start_day;
        contract.break_minutes = BENCH_BREAK;
    }
    return contract;
}

staff_contract bench_summarised(uint32_t person, const char *start_day, const char *period_month) {
    staff_contract contract = bench_contract(person, STAFF_KIND_PART_TIME, start_day, BENCH_PART_DAILY);
    contract.reference_months = 1;
    contract.period_start_day = bench_month(period_month);
    contract.flags = CONTRACTS_NIGHT_WORKER;
    return contract;
}

size_t bench_findings(const char *from_day, const char *to_day, contracts_finding *out) {
    contracts_world world = bench_world();
    contracts_range range = {bench_day(from_day), bench_day(to_day)};
    contracts_found found = {.items = out, .cap = BENCH_FINDINGS_CAP};
    size_t written = contracts_findings(&world, &range, &found);
    return written == found.matched ? written : 0;
}

size_t bench_count_rule(const contracts_finding *found, size_t count, uint8_t rule) {
    size_t total = 0;
    for (size_t index = 0; index < count; index++) {
        if (found[index].rule == rule) total++;
    }
    return total;
}

const contracts_finding *bench_rule(const contracts_finding *found, size_t count, uint8_t rule) {
    for (size_t index = 0; index < count; index++) {
        if (found[index].rule == rule) return &found[index];
    }
    return NULL;
}

staff_schedule_row bench_row(int64_t start_utc, int32_t minutes, uint32_t person, uint8_t position, uint8_t slot) {
    staff_schedule_row row = {.start_utc = start_utc, .end_utc = start_utc + (int64_t)minutes * 60,
                              .person = person, .position = position, .slot = slot};
    return row;
}

uint8_t bench_late_of(int32_t month_day, int64_t decided_s) {
    return eutime_local_day(decided_s, CONTRACTS_UTC_OFFSET_S) >= month_day ? 1u : 0u;
}

static uint64_t mix(uint64_t hash, uint64_t value, int bytes) {
    for (int index = 0; index < bytes; index++) hash = (hash ^ (uint8_t)(value >> (8 * index))) * 1099511628211u;
    return hash;
}

uint64_t bench_hash(const staff_schedule_row *rows, uint16_t count) {
    uint64_t hash = 14695981039346656037u;
    for (uint16_t index = 0; index < count; index++) {
        hash = mix(hash, (uint64_t)rows[index].start_utc, 8);
        hash = mix(hash, (uint64_t)rows[index].end_utc, 8);
        hash = mix(hash, rows[index].person, 4);
        hash = mix(hash, rows[index].position, 1);
        hash = mix(hash, rows[index].slot, 1);
    }
    return hash;
}

bench_approval bench_approval_of(int32_t month_day, const staff_schedule_row *rows, uint16_t count) {
    bench_approval approval = {.rows = rows, .decided_s = BENCH_NOW};
    approval.request = (staff_approve){.call = bench_call(STAFF_TOOL_APPROVE_SCHEDULE),
                                       .hash = bench_hash(rows, count), .month_day = month_day,
                                       .shifts = count, .row_count = count};
    approval.request.late = bench_late_of(month_day, approval.decided_s);
    return approval;
}

uint8_t bench_stage_and_approve(int32_t month_day, const staff_schedule_row *rows, uint16_t count, int64_t decided_s) {
    bench_approval approval = bench_approval_of(month_day, rows, count);
    approval.decided_s = decided_s;
    approval.request.late = bench_late_of(month_day, decided_s);
    return verdict(bench_send_approve(&approval));
}

static venue_money_night *night_slot(int32_t night) {
    venue_money_money *money = &money_state.money;
    uint32_t place = 0;
    while (place < money->n_nights && money->night[place].night < night) place++;
    if (place < money->n_nights && money->night[place].night == night) return &money->night[place];
    memmove(&money->night[place + 1], &money->night[place], (money->n_nights - place) * sizeof money->night[0]);
    memset(&money->night[place], 0, sizeof money->night[0]);
    money->night[place].night = night;
    money->n_nights++;
    return &money->night[place];
}

bool bench_receipts(int32_t night, uint8_t reg, int hour, unsigned count, int32_t cents_each) {
    venue_money_night *slot = night_slot(night);
    venue_money_hour *bucket = &slot->hours[reg][hour];
    bucket->receipts = (uint16_t)(bucket->receipts + count);
    bucket->cents += (int32_t)count * cents_each;
    return true;
}

bool bench_unmirrored_device(uint8_t reg, int32_t from_day) {
    venue_money_money *money = &money_state.money;
    venue_money_device *device = &money->device[money->n_devices];
    memset(device, 0, sizeof *device);
    device->device = (uint8_t)(money->n_devices + 1u);
    device->register_kind = reg;
    device->mirror = BOOKS_MIRROR_NONE;
    device->from_day = from_day;
    money->n_devices++;
    return true;
}

bool bench_fold_into(contracts_book *state, uint16_t kind, const void *payload, uint32_t bytes) {
    const ev_selector *selector = &contracts_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = bench_seconds(BENCH_NOW)};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != kind || bytes < selector->folds[index].least) continue;
        selector->folds[index].fold(state, &head, payload);
        return true;
    }
    return false;
}

uint32_t bench_logged(void) {
    return logged_count;
}

bool bench_replay_into(contracts_book *state, bool twice) {
    memset(state, 0, sizeof *state);
    for (uint32_t index = 0; index < logged_count; index++) {
        if (!bench_fold_into(state, logged[index].kind, logged[index].bytes, logged[index].len)) continue;
        if (twice && logged[index].kind != STAFF_CONTRACTS_REJECTED) {
            (void)bench_fold_into(state, logged[index].kind, logged[index].bytes, logged[index].len);
        }
    }
    return true;
}
