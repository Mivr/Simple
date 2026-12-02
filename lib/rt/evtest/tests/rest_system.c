#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/rest.h"

enum { REST_PARTS = 4, REST_INBOX_BYTES = 64, REST_INBOX_INPUTS = 8, REST_HOST_COPY = 1 };

rest_states rest_copies[REST_COPIES];

static _Alignas(8) unsigned char rest_area[REST_AREA_BYTES];
static _Alignas(8) unsigned char rest_scratch[REST_SCRATCH_BYTES];
static _Alignas(8) unsigned char rest_journal[REST_JOURNAL_BYTES];
static ev_instance rest_tables[REST_COPIES][REST_PARTS];
static ev_subsystem rest_subsystems[REST_COPIES];
static ev_kind_ref tower_inputs[REST_PARTS];
static ev_kind_ref tower_outlets[REST_PARTS];
static ev_route tower_routes[1];
static ev_system tower_system;
static const ev_system *tower_systems[2];
static ev_application tower_application;

static const ev_instance dock_instances[] = {
    {.module = &dock_sender_module, .state = &rest_copies[REST_HOST_COPY].dock, .state_bytes = sizeof(dock_book)},
};

static const ev_subsystem dock_subsystems[] = {
    {.name = "dock", .catalog = &far_dock_catalog, .instances = dock_instances, .instance_count = 1},
};

static const ev_kind_ref dock_inputs[] = {{.kind = DOCK_PUSH, .entry = &dock_push_entry}};

static const ev_system far_system = {.name = "far", .subsystems = dock_subsystems, .subsystem_count = 1,
                                     .inputs = dock_inputs, .input_count = 1, .step_bytes = REST_STEP_BYTES,
                                     .inbox_bytes = REST_INBOX_BYTES, .inbox_inputs = REST_INBOX_INPUTS};

void rest_reset(void) {
    memset(rest_copies, 0, sizeof rest_copies);
    memset(&rest_knob, 0, sizeof rest_knob);
}

static ev_instance part_of(uint32_t part, uint32_t copy) {
    rest_states *states = &rest_copies[copy];
    ev_instance instances[REST_PARTS] = {
        {.module = &rest_greeter_module, .state = &states->hellos, .state_bytes = sizeof(rest_hellos)},
        {.module = &rest_idle_module},
        {.module = &rest_waiter_module, .state = &states->wait, .state_bytes = sizeof(wait_book)},
        {.module = &rest_taker_module, .state = &states->taken, .state_bytes = sizeof(rest_taken)},
    };
    return instances[part];
}

const ev_subsystem *rest_subsystem(uint32_t parts, uint32_t copy) {
    uint32_t place = copy % REST_COPIES;
    uint16_t count = 0;
    for (uint32_t part = 0; part < REST_PARTS; part++) {
        if ((parts & (1u << part)) == 0) continue;
        rest_tables[place][count] = part_of(part, place);
        count++;
    }
    rest_subsystems[place] = (ev_subsystem){.name = "rest", .catalog = &tower_rest_catalog,
                                            .instances = rest_tables[place], .instance_count = count};
    return &rest_subsystems[place];
}

bool rest_open(evtest_kit *kit, const char *module, uint32_t parts) {
    evtest_config config = {.system_name = "tower", .subsystem = rest_subsystem(parts, 0),
                            .foreign = &tower_foreign_catalog, .module = module, .area = rest_area,
                            .area_bytes = sizeof rest_area, .scratch = rest_scratch,
                            .scratch_bytes = sizeof rest_scratch};
    evtest_kit_config extra = {.journal = rest_journal, .journal_bytes = sizeof rest_journal,
                               .step_bytes = REST_STEP_BYTES, .inputs = rest_kit_inputs,
                               .input_count = rest_kit_input_count};
    return evtest_kit_open(kit, &config, &extra, NULL) == EVTEST_OK;
}

static uint16_t add_ref(ev_kind_ref *refs, uint16_t count, uint16_t kind, const ev_entry *entry) {
    refs[count] = (ev_kind_ref){.kind = kind, .entry = entry};
    return (uint16_t)(count + 1u);
}

static void tower_lists(uint32_t parts) {
    uint16_t inputs = 0;
    uint16_t outlets = 0;
    if ((parts & REST_GREETER) != 0) inputs = add_ref(tower_inputs, inputs, REST_KNOCK, &rest_knock_entry);
    if ((parts & REST_WAITER) != 0) {
        inputs = add_ref(tower_inputs, inputs, WAIT_ASK, &wait_ask_entry);
        inputs = add_ref(tower_inputs, inputs, WAIT_ANSWER, &wait_answer_entry);
        inputs = add_ref(tower_inputs, inputs, WAIT_TICK, &wait_tick_entry);
        outlets = add_ref(tower_outlets, outlets, WAIT_REQUEST, &wait_request_entry);
        outlets = add_ref(tower_outlets, outlets, WAIT_SETTLED, &wait_settled_entry);
    }
    tower_system.inputs = tower_inputs;
    tower_system.input_count = inputs;
    tower_system.outlets = tower_outlets;
    tower_system.outlet_count = outlets;
    tower_system.inbox_bytes = inputs > 0 ? REST_INBOX_BYTES : 0;
    tower_system.inbox_inputs = inputs > 0 ? REST_INBOX_INPUTS : 0;
}

const ev_application *rest_application(uint32_t parts) {
    bool routed = (parts & REST_TAKER) != 0;
    tower_system = (ev_system){.name = "tower", .subsystems = rest_subsystem(parts, REST_HOST_COPY),
                               .subsystem_count = 1, .foreign = &tower_foreign_catalog,
                               .step_bytes = REST_STEP_BYTES};
    tower_lists(parts);
    tower_routes[0] = (ev_route){.from = FAR, .from_kind = DOCK_SENT, .into = TOWER, .into_kind = REST_SENT,
                                 .entry = &dock_sent_entry};
    tower_systems[TOWER] = &tower_system;
    tower_systems[FAR] = &far_system;
    tower_application = (ev_application){.name = "rest", .systems = tower_systems, .system_count = 2,
                                         .routes = routed ? tower_routes : NULL, .route_count = routed ? 1 : 0};
    return &tower_application;
}

evtest_event rest_event(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = time_us, .stored = false};
    return event;
}

evtest_rc rest_step_note(evtest_kit *kit, uint16_t kind, uint64_t value, int64_t time_us) {
    rest_note note = {.value = value};
    evtest_event event = rest_event(kind, &note, sizeof note, time_us);
    return evtest_kit_step(kit, &event);
}

evtest_rc rest_step_answer(evtest_kit *kit, uint64_t ticket, uint64_t value, int64_t time_us) {
    wait_answer answer = {.ticket = ticket, .value = value};
    evtest_event event = rest_event(WAIT_ANSWER, &answer, sizeof answer, time_us);
    return evtest_kit_step(kit, &event);
}

const wait_book *rest_wait_of(const evtest *bench) {
    uint32_t bytes = 0;
    const wait_book *book = evtest_state(bench, "rest.wait", &bytes);
    return bytes == sizeof(wait_book) ? book : NULL;
}

bool rest_states_same(void) {
    const rest_states *kit_states = &rest_copies[0];
    const rest_states *host_states = &rest_copies[REST_HOST_COPY];
    if (memcmp(&kit_states->hellos, &host_states->hellos, sizeof kit_states->hellos) != 0) return false;
    if (memcmp(&kit_states->wait, &host_states->wait, sizeof kit_states->wait) != 0) return false;
    return memcmp(&kit_states->taken, &host_states->taken, sizeof kit_states->taken) == 0;
}
