#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_direct.h"

enum { KINDS = 8192, REFS = 8192, INSTANCES = 16, STEP_BYTES = 65536, SINK_BYTES = 4096, SINK_EVENTS = 8,
       FILL_BYTE = 0xA5, NO_EMIT = -1 };

static const int64_t FOLD_TIME_US = 1790000000000000;

typedef struct direct_event {
    ev_head head;
    uint32_t offset;
    bool committed;
} direct_event;

static shifts_state shifts_instance_state;
static contracts_state contracts_instance_state;
static labourwatch_state watch_state;
static venue_calendar_state calendar_state;
static venue_people_state people_state;
static venue_money_state money_state;
static evplan plan;
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];
static const evplan_instance *watch_row;
static _Alignas(8) unsigned char sink_bytes[SINK_BYTES];
static _Alignas(8) unsigned char sink_scratch_room[sizeof(labourwatch_raises)];
static direct_event events[SINK_EVENTS];
static uint32_t event_count;
static uint32_t sink_used;
static bool sink_sound;
static const ev_handler *sink_row;
static uint16_t emit_counts[EV_MAX_EMITS];

static const ev_bind shifts_binds[] = {{SHIFTS_BIND_EVENT_SET, CALENDAR_EVENT_SET},
                                       {SHIFTS_BIND_EVENT_SERIES_SET, CALENDAR_EVENT_SERIES_SET}};

static const ev_bind watch_binds[] = {{LABOURWATCH_BIND_EVENT_SET, CALENDAR_EVENT_SET},
                                      {LABOURWATCH_BIND_EVENT_REMOVED, CALENDAR_EVENT_REMOVED},
                                      {LABOURWATCH_BIND_EVENT_SERIES_SET, CALENDAR_EVENT_SERIES_SET}};

static const ev_instance staff_instances[] = {
    {.module = &shifts_module, .state = &shifts_instance_state, .state_bytes = sizeof shifts_instance_state,
     .binds = shifts_binds, .bind_count = sizeof shifts_binds / sizeof shifts_binds[0]},
    {.module = &contracts_module, .state = &contracts_instance_state, .state_bytes = sizeof contracts_instance_state},
    {.module = &labourwatch_module, .state = &watch_state, .state_bytes = sizeof watch_state,
     .binds = watch_binds, .bind_count = sizeof watch_binds / sizeof watch_binds[0]},
};

static const ev_subsystem subsystems[] = {
    {.name = "calendar", .catalog = &calendar_catalog},
    {.name = "people", .catalog = &people_catalog},
    {.name = "reservations", .catalog = &reservations_catalog},
    {.name = "staff", .catalog = &staff_catalog, .instances = staff_instances, .instance_count = 3},
    {.name = "feedback", .catalog = &feedback_catalog},
};

static const ev_instance shared[] = {
    {.module = &venue_calendar_module, .state = &calendar_state, .state_bytes = sizeof calendar_state},
    {.module = &venue_people_module, .state = &people_state, .state_bytes = sizeof people_state},
    {.module = &venue_money_module, .state = &money_state, .state_bytes = sizeof money_state},
};

static const ev_kind_ref inputs[] = {{STAFF_CLOCK_TICK, &clock_tick_entry}};

static const ev_system venue = {.name = "venue", .subsystems = subsystems, .subsystem_count = 5,
                                .foreign = &venue_foreign, .shared = shared, .shared_count = 3, .inputs = inputs,
                                .input_count = 1, .step_bytes = STEP_BYTES};

static const ev_system *const systems[] = {&venue};

static const ev_application application = {.name = "venue_labourwatch", .systems = systems, .system_count = 1};

static int32_t emit_index(uint16_t kind) {
    for (uint16_t index = 0; sink_row != NULL && index < sink_row->emit_count; index++) {
        if (sink_row->emits[index].kind == kind) return index;
    }
    return NO_EMIT;
}

static bool sink_room(int32_t index, uint32_t aligned) {
    if (index == NO_EMIT || event_count >= SINK_EVENTS || aligned > SINK_BYTES - sink_used) return false;
    return emit_counts[index] < sink_row->emits[index].most;
}

static unsigned char *sink_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    int32_t index = emit_index(kind);
    uint32_t aligned = (len + 7u) & ~7u;
    (void)out;
    if (event_count > 0 && !events[event_count - 1u].committed) sink_sound = false;
    if (!sink_room(index, aligned)) {
        sink_sound = false;
        return NULL;
    }
    emit_counts[index]++;
    events[event_count] = (direct_event){.head = {.len = len, .kind = kind, .seq = event_count + 1u}, .offset = sink_used};
    memset(sink_bytes + sink_used, FILL_BYTE, aligned);
    sink_used += aligned;
    event_count++;
    return sink_bytes + events[event_count - 1u].offset;
}

static void sink_commit(ev_out *out) {
    direct_event *event = event_count == 0 ? NULL : &events[event_count - 1u];
    const ev_entry *entry;
    (void)out;
    if (event == NULL || event->committed) {
        sink_sound = false;
        return;
    }
    event->committed = true;
    entry = sink_row->emits[emit_index(event->head.kind)].entry;
    if (evcat_layout(entry, sink_bytes + event->offset, event->head.len) != EVCAT_VALID) sink_sound = false;
    if (evcat_values(entry, sink_bytes + event->offset, event->head.len) != EVCAT_VALID) sink_sound = false;
}

static void *sink_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    memset(sink_scratch_room, 0, sizeof sink_scratch_room);
    *bytes = sizeof sink_scratch_room;
    return sink_scratch_room;
}

static void sink_reset(const ev_handler *row) {
    sink_row = row;
    event_count = 0;
    sink_used = 0;
    sink_sound = true;
    memset(emit_counts, 0, sizeof emit_counts);
}

static const evplan_instance *find_watch(void) {
    for (uint16_t number = 0; number < evplan_instance_count(&plan, 0); number++) {
        const evplan_instance *row = evplan_instance_at(&plan, 0, number);
        if (row != NULL && row->module == &labourwatch_module) return row;
    }
    return NULL;
}

void labourwatch_direct_reset(void) {
    memset(&watch_state, 0, sizeof watch_state);
    sink_reset(NULL);
}

evplan_rc labourwatch_direct_open(evwire_report *report) {
    evplan_args args = {.application = &application, .mode = EVWIRE_BENCH,
                        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    evplan_rc result;
    memset(&shifts_instance_state, 0, sizeof shifts_instance_state);
    memset(&contracts_instance_state, 0, sizeof contracts_instance_state);
    memset(&calendar_state, 0, sizeof calendar_state);
    memset(&people_state, 0, sizeof people_state);
    memset(&money_state, 0, sizeof money_state);
    labourwatch_direct_reset();
    result = evplan_build(&plan, &args, report);
    watch_row = result == EVPLAN_OK ? find_watch() : NULL;
    return result;
}

const evplan_instance *direct_instance(void) {
    return watch_row;
}

labourwatch_raises *direct_raises(void) {
    return &watch_state.raises;
}

contracts_book *direct_book(void) {
    return &contracts_instance_state.book;
}

shifts_roster *direct_roster(void) {
    return &shifts_instance_state.roster;
}

venue_calendar_calendar *direct_calendar(void) {
    return &calendar_state.calendar;
}

venue_money_money *direct_money(void) {
    return &money_state.money;
}

venue_people_people *direct_people(void) {
    return &people_state.people;
}

static void *state_of(const ev_module *module) {
    if (module == &shifts_module) return &shifts_instance_state;
    if (module == &contracts_module) return &contracts_instance_state;
    return module == &labourwatch_module ? &watch_state : NULL;
}

static bool fold_with(const ev_module *module, const ev_head *head, const void *payload) {
    const ev_selector *selector = &module->selectors[0];
    void *state = state_of(module);
    for (uint16_t index = 0; state != NULL && index < selector->fold_count; index++) {
        if (selector->folds[index].kind != head->kind || head->len < selector->folds[index].least) continue;
        selector->folds[index].fold(state, head, payload);
        return true;
    }
    return false;
}

bool labourwatch_direct_fold(const ev_module *module, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = FOLD_TIME_US};
    return fold_with(module, &head, payload);
}

bool direct_fold_seq(uint16_t kind, const void *payload, uint32_t bytes, uint64_t seq) {
    ev_head head = {.len = bytes, .kind = kind, .seq = seq, .time_us = FOLD_TIME_US};
    return fold_with(&labourwatch_module, &head, payload);
}

static const ev_handler *handler_row(uint16_t kind) {
    for (uint16_t row = 0; row < labourwatch_module.handler_count; row++) {
        if (labourwatch_module.handlers[row].kind == kind) return &labourwatch_module.handlers[row];
    }
    return NULL;
}

bool labourwatch_direct_handle(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    const ev_handler *row = handler_row(kind);
    ev_out out = {.reserve = sink_reserve, .commit = sink_commit, .scratch = sink_scratch, .host = NULL};
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = time_us};
    ev_view view;
    sink_reset(row);
    if (row == NULL || watch_row == NULL || bytes < row->least || bytes < row->entry->fixed_bytes) return false;
    view = watch_row->view;
    view.tail = (const unsigned char *)payload + row->entry->fixed_bytes;
    view.tail_bytes = bytes - row->entry->fixed_bytes;
    row->handle(&view, &head, payload, &out);
    return true;
}

uint32_t labourwatch_direct_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (events[index].committed && events[index].head.kind == kind) found++;
    }
    return found;
}

uint32_t labourwatch_direct_total(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (events[index].committed && events[index].head.kind != STAFF_CLOCK_WAKE) found++;
    }
    return found;
}

bool direct_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (!events[index].committed || events[index].head.kind != kind) continue;
        if (found++ != nth) continue;
        *head = events[index].head;
        *payload = sink_bytes + events[index].offset;
        return true;
    }
    return false;
}

bool labourwatch_direct_sound(void) {
    return sink_sound && (event_count == 0 || events[event_count - 1u].committed);
}
