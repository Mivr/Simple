#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/tests/replay_host.h"
#include "lib/sim/simrng/simrng.h"

host_state host;
_Alignas(8) unsigned char host_area[KIT_SLOT_BYTES];
static _Alignas(8) evplan_kind kinds[KIT_KINDS];
static _Alignas(8) evplan_ref refs[KIT_REFS];
static _Alignas(8) evplan_instance instances[KIT_INSTANCES];
static _Alignas(8) unsigned char windows[EV_MAX_SYSTEMS * (uint32_t)KIT_WINDOW_BYTES];
static _Alignas(8) unsigned char spare[KIT_WINDOW_BYTES];
static _Alignas(8) unsigned char body[RAWFILE_MAX_BODY_BYTES];
static simrng_t rng;

host_setup kit_setup(const ev_application *application) {
    host_setup setup;
    memset(&setup, 0, sizeof setup);
    setup.application = application;
    setup.clock = 1700000000000000;
    setup.clock_step = 1000;
    setup.group_steps = 4;
    return setup;
}

host_setup *host_live_setup(void) {
    return &host.setup;
}

int64_t host_clock(void) {
    int64_t now = host.setup.clock;
    if (host.setup.time_unknown) return INT64_MIN;
    host.setup.clock += host.setup.clock_step;
    return now;
}

static bool recover_visit(void *context, const rawfile_record *record) {
    uint16_t system;
    ev_head head;
    (void)context;
    if (evlink_apply(&host.links, record) != EVLINK_OK) return false;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    system = (uint16_t)(record->system - 1u);
    if (system >= EV_MAX_SYSTEMS) return false;
    host.next_seq[system] = record->head.seq + 1u;
    head = record->head;
    evstep_fold(&host.plan, system, &head, record->payload);
    return true;
}

rawfile_open_args host_file_args(bool import) {
    rawfile_open_args args;
    memset(&args, 0, sizeof args);
    args.files = kit_port();
    args.random = simrng_port(&rng);
    args.name = evreplay_kit_name();
    args.guard = &host.guard;
    args.group_max = KIT_GROUP_BYTES;
    args.import = import;
    args.buffer = host_area;
    args.buffer_bytes = KIT_SLOT_BYTES;
    args.visit = import ? NULL : recover_visit;
    return args;
}

static bool build(const host_setup *setup) {
    evplan_args args;
    evwire_report report;
    evlink_args links = {&host.plan, &host.file, windows, KIT_WINDOW_BYTES, false};
    uint16_t system;
    memset(&host, 0, sizeof host);
    host.setup = *setup;
    for (system = 0; system < EV_MAX_SYSTEMS; system++) host.next_seq[system] = 1;
    for (system = 0; system < EV_MAX_SYSTEMS; system++) host.inbox_next[system] = true;
    args.application = setup->application;
    args.mode = EVWIRE_STRICT;
    args.tables = (evplan_tables){kinds, KIT_KINDS, refs, KIT_REFS, instances, KIT_INSTANCES};
    if (evplan_build(&host.plan, &args, &report) != EVPLAN_OK) return false;
    simrng_seed(&rng, 5);
    return evlink_init(&host.links, &links);
}

static bool refold(uint16_t system) {
    rawfile_cursor cursor;
    rawfile_record record;
    rawfile_rc result;
    evplan_clear_states(&host.plan, system);
    if (!rawfile_cursor_init(&cursor, spare, sizeof spare, RAWFILE_HEADER_BYTES)) return false;
    while ((result = rawfile_next(&host.file, &cursor, &record)) == RAWFILE_OK) {
        ev_head head = record.head;
        bool stream = record.type == RAWFILE_EVENT || record.type == RAWFILE_RECEIVED;
        if (stream && (uint32_t)record.system == (uint32_t)system + 1u) {
            evstep_fold(&host.plan, system, &head, record.payload);
        }
    }
    return result == RAWFILE_END;
}

bool host_commit_bytes(uint32_t bytes) {
    if (bytes == 0) return true;
    return rawfile_commit(&host.file, host_area, bytes, KIT_SLOT_BYTES) == RAWFILE_OK;
}

bool host_commit(void) {
    bool committed = host_commit_bytes(host.used);
    if (host.used > 0) memset(host_area, 0, host.used + RAWFILE_COMMIT_BYTES);
    host.used = 0;
    if (!committed) return false;
    if (!host.refused) return true;
    host.refused = false;
    return refold(host.refused_system);
}

bool host_step(const evstep_input *input) {
    evstep_engine engine = {.plan = &host.plan, .scratch = NULL, .scratch_bytes = 0, .check_states = true,
                            .blobs = host.setup.blobs, .blob_context = host.setup.blob_context, .pages = NULL,
                            .page_count = 0};
    evstep_area area = {host_area, host.used, KIT_SLOT_BYTES};
    evstep_result result;
    evstep_rc ran = evstep_run(&engine, input, &area, &result);
    if (ran != EVSTEP_DONE && ran != EVSTEP_REFUSED) return false;
    host.used = area.used;
    host.next_seq[input->system] = result.next_seq;
    host.last_start = result.start;
    if (ran == EVSTEP_REFUSED) {
        host.refused = true;
        host.refused_system = input->system;
    }
    return true;
}

bool host_fits(uint16_t system) {
    return KIT_GROUP_BYTES - host.used >= evplan_step_bytes(&host.plan, system);
}

static bool start_group(void) {
    uint16_t system;
    for (system = 0; system < evplan_system_count(&host.plan); system++) {
        ev_started started = {evlink_starts(&host.links)};
        evstep_input input = {system, false, NULL, {sizeof started, EV_KIND_STARTED, 0, 0, 0, 0}, NULL};
        input.head.seq = host.next_seq[system];
        input.head.time_us = host_clock();
        input.payload = (const unsigned char *)&started;
        if (!host_fits(system) && !host_commit()) return false;
        if (!host_step(&input)) return false;
        if (host.refused && !host_commit()) return false;
    }
    return host_commit();
}

static bool open_group(void) {
    uint32_t bytes = evlink_body(&host.links, body, sizeof body);
    ev_bytes data = {body, bytes, 0};
    if (bytes == 0) return false;
    host.used = rawfile_put_body(host_area, KIT_SLOT_BYTES, RAWFILE_OPEN, data);
    return host.used > 0 && host_commit();
}

static bool recover(const host_setup *setup) {
    rawfile_open_args args = host_file_args(false);
    rawfile_opened opened;
    if (!build(setup)) return false;
    if (rawfile_open(&host.file, &args, &opened) != RAWFILE_OK) return false;
    memset(host_area, 0, sizeof host_area);
    return true;
}

static bool begin(void) {
    if (evlink_begin(&host.links) != EVLINK_OK) return false;
    if (!open_group() || !start_group()) return false;
    host.last_system = (uint16_t)(evplan_system_count(&host.plan) - 1u);
    return true;
}

bool host_open(const host_setup *setup) {
    return recover(setup) && begin();
}

bool host_open_skipping(const host_setup *setup, uint16_t target) {
    evlink_delivery delivery;
    if (!recover(setup)) return false;
    if (evlink_peek(&host.links, target, &delivery) != EVLINK_OK) return false;
    evlink_take(&host.links, target);
    return begin();
}

void host_close(void) {
    rawfile_close(&host.file);
}

uint64_t host_next_seq(uint16_t system) {
    return system < EV_MAX_SYSTEMS ? host.next_seq[system] : 0;
}

uint64_t host_synced_end(void) {
    return rawfile_synced_end(&host.file);
}

evlink *host_links(void) {
    return &host.links;
}
