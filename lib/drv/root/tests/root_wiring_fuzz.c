#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

enum {
    FUZZ_SYSTEMS = 2,
    FUZZ_SCOPES = 3,
    FUZZ_BINDINGS_MOST = 32,
    FUZZ_DRIVERS = 8,
    FUZZ_SYSTEM_CHOICES = 3,
    FUZZ_LINE_BYTES = 128,
    FUZZ_FULL_FLAG = 0x80,
    FUZZ_COUNT_MASK = 0x0F,
    TICK_ONE = EV_SCOPE_KINDS,
    WAKE_ONE = EV_SCOPE_KINDS + 1,
    TICK_TWO = 2 * EV_SCOPE_KINDS,
    WAKE_TWO = 2 * EV_SCOPE_KINDS + 1,
    FRONT_RECEIVED = EV_SCOPE_KINDS + 2,
    FRONT_REFUSED = EV_SCOPE_KINDS + 3,
    FRONT_CLOSED = EV_SCOPE_KINDS + 4,
    FRONT_SEND = EV_SCOPE_KINDS + 5,
    FRONT_LINE = EV_SCOPE_KINDS + 6,
    FRONT_ISSUER = EV_SCOPE_KINDS + 7,
    FRONT_REQUEST = EV_SCOPE_KINDS + 8,
    FRONT_ANSWERED = EV_SCOPE_KINDS + 9,
    FRONT_PART = EV_SCOPE_KINDS + 10,
    FRONT_CLOSE = EV_SCOPE_KINDS + 11,
    FRONT_STORED = EV_SCOPE_KINDS + 12,
    DIAL_REQUEST = 2 * EV_SCOPE_KINDS + 2,
    DIAL_ANSWERED = 2 * EV_SCOPE_KINDS + 3,
    DIAL_STORED = 2 * EV_SCOPE_KINDS + 4,
    DIAL_CLOSE = 2 * EV_SCOPE_KINDS + 5,
    BACK_LINE = EV_SCOPE_KINDS + 2,
    BACK_PART = EV_SCOPE_KINDS + 3,
    BACK_STORED = EV_SCOPE_KINDS + 4,
    BACK_REQUEST = EV_SCOPE_KINDS + 5,
    BACK_ANSWERED = EV_SCOPE_KINDS + 6,
    BINDING_BYTES = 4
};

typedef enum {
    TAG_NONE = 0,
    TAG_REFUSAL,
    TAG_STARTED,
    TAG_TICK,
    TAG_WAKE,
    TAG_RECEIVED,
    TAG_REFUSED,
    TAG_CLOSED,
    TAG_SEND,
    TAG_LINE,
    TAG_ISSUER,
    TAG_REQUEST,
    TAG_ANSWERED,
    TAG_PART,
    TAG_CLOSE,
    TAG_STORED
} fuzz_tag;

typedef struct fuzz_model {
    drv_binding bindings[FUZZ_BINDINGS_MOST];
    drvclock_binding rows[FUZZ_BINDINGS_MOST];
    https_kinds calls[HTTPS_SYSTEMS];
    blobs_kinds stores[BLOBS_KINDS];
    uint16_t binding_count;
    uint16_t row_count;
    uint16_t call_count;
    uint16_t store_count;
    int32_t code;
    char line[FUZZ_LINE_BYTES];
} fuzz_model;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const uint8_t FRONT_TAGS[] = {TAG_TICK,   TAG_WAKE,    TAG_RECEIVED, TAG_REFUSED, TAG_CLOSED,
                                     TAG_SEND,   TAG_LINE,    TAG_ISSUER,   TAG_REQUEST, TAG_ANSWERED,
                                     TAG_PART,   TAG_CLOSE,   TAG_STORED};
static const uint8_t DIAL_TAGS[] = {TAG_TICK, TAG_WAKE, TAG_REQUEST, TAG_ANSWERED, TAG_STORED, TAG_CLOSE};
static const uint8_t BACK_TAGS[] = {TAG_TICK, TAG_WAKE, TAG_LINE, TAG_PART, TAG_STORED, TAG_REQUEST, TAG_ANSWERED};
static const uint8_t BARE_TAGS[] = {TAG_REQUEST, TAG_ANSWERED};
static const uint8_t *const TAGS[FUZZ_SYSTEMS][FUZZ_SCOPES] = {{NULL, FRONT_TAGS, DIAL_TAGS},
                                                               {NULL, BACK_TAGS, BARE_TAGS}};
static const uint16_t TAG_COUNTS[FUZZ_SYSTEMS][FUZZ_SCOPES] = {{0, sizeof FRONT_TAGS, sizeof DIAL_TAGS},
                                                               {0, sizeof BACK_TAGS, sizeof BARE_TAGS}};
static const uint32_t SOCKET_TAGS = 1u << TAG_SEND | 1u << TAG_RECEIVED | 1u << TAG_REFUSED | 1u << TAG_REFUSAL;
static const uint32_t DRIVEN_TAGS = 1u << TAG_LINE | 1u << TAG_WAKE | 1u << TAG_SEND | 1u << TAG_RECEIVED |
                                    1u << TAG_REFUSED | 1u << TAG_REFUSAL | 1u << TAG_REQUEST | 1u << TAG_PART |
                                    1u << TAG_CLOSE;
static const uint32_t FRONT_INPUT_TAGS = 1u << TAG_RECEIVED | 1u << TAG_REFUSED | 1u << TAG_CLOSED;
static const uint16_t KINDS[] = {EV_KIND_STEP_REFUSED, EV_KIND_STARTED, 2, TICK_ONE, WAKE_ONE, FRONT_RECEIVED,
                                 FRONT_REFUSED, FRONT_CLOSED, FRONT_SEND, FRONT_LINE, FRONT_ISSUER, FRONT_REQUEST,
                                 FRONT_ANSWERED, FRONT_PART, FRONT_CLOSE, FRONT_STORED, EV_SCOPE_KINDS + 13,
                                 TICK_TWO, WAKE_TWO, DIAL_REQUEST, DIAL_ANSWERED, DIAL_STORED, DIAL_CLOSE,
                                 3 * EV_SCOPE_KINDS};
static const root_binding FULL[] = {
    {.system = 0, .kind = FRONT_SEND, .driver = ROOT_DRIVER_SOCKET}, {.system = 0, .kind = TICK_ONE, .driver = ROOT_DRIVER_CLOCK},
    {.system = 0, .kind = WAKE_ONE, .driver = ROOT_DRIVER_CLOCK},    {.system = 0, .kind = TICK_TWO, .driver = ROOT_DRIVER_CLOCK},
    {.system = 0, .kind = WAKE_TWO, .driver = ROOT_DRIVER_CLOCK},    {.system = 1, .kind = TICK_ONE, .driver = ROOT_DRIVER_CLOCK},
    {.system = 1, .kind = WAKE_ONE, .driver = ROOT_DRIVER_CLOCK},    {.system = 1, .kind = BACK_LINE, .driver = ROOT_DRIVER_CONSOLE},
    {.system = 0, .kind = 0, .driver = ROOT_DRIVER_SOCKET},          {.system = 0, .kind = 0, .driver = ROOT_DRIVER_CLOCK},
    {.system = 0, .kind = DIAL_REQUEST, .reply = DIAL_ANSWERED, .driver = ROOT_DRIVER_HTTPS},
    {.system = 1, .kind = BACK_REQUEST, .reply = BACK_ANSWERED, .driver = ROOT_DRIVER_HTTPS},
    {.system = 0, .kind = FRONT_REQUEST, .reply = FRONT_ANSWERED, .driver = ROOT_DRIVER_HTTPS},
    {.system = 0, .kind = FRONT_PART, .reply = FRONT_STORED, .driver = ROOT_DRIVER_BLOBS}};

static const ev_entry *const desk_entries[] = {
    &clock_tick_entry,      &clock_wake_entry,       &http_received_entry, &http_refused_entry,  &http_closed_entry,
    &http_send_entry,       &io_line_entry,          &signin_issuer_entry, &outcall_request_entry,
    &outcall_answered_entry, &io_blob_part_entry,    &io_blob_close_entry, &io_blob_stored_entry};
static const ev_entry *const dial_entries[] = {&clock_tick_entry,       &clock_wake_entry,     &outcall_request_entry,
                                               &outcall_answered_entry, &io_blob_stored_entry, &io_blob_close_entry};
static const ev_entry *const pace_entries[] = {&clock_tick_entry,     &clock_wake_entry,      &io_line_entry,
                                               &io_blob_part_entry,   &io_blob_stored_entry,  &outcall_request_entry,
                                               &outcall_answered_entry};
static const ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries, .entry_count = 13};
static const ev_catalog dial_catalog = {.name = "front.dial", .scope = 2, .entries = dial_entries, .entry_count = 6};
static const ev_entry *const bare_entries[] = {&outcall_request_entry, &outcall_answered_entry};
static const ev_catalog pace_catalog = {.name = "back.pace", .scope = 1, .entries = pace_entries, .entry_count = 7};
static const ev_subsystem front_parts[] = {{.name = "desk", .catalog = &desk_catalog},
                                           {.name = "dial", .catalog = &dial_catalog}};
static const ev_catalog bare_catalog = {.name = "back.bare", .scope = 2, .entries = bare_entries, .entry_count = 2};
static const ev_subsystem back_parts[] = {{.name = "pace", .catalog = &pace_catalog},
                                          {.name = "bare", .catalog = &bare_catalog}};
static const ev_kind_ref front_inputs[] = {{.kind = FRONT_RECEIVED, .entry = &http_received_entry},
                                           {.kind = FRONT_REFUSED, .entry = &http_refused_entry},
                                           {.kind = FRONT_CLOSED, .entry = &http_closed_entry}};
static const ev_kind_ref front_outlets[] = {{.kind = WAKE_ONE, .entry = &clock_wake_entry},
                                            {.kind = FRONT_SEND, .entry = &http_send_entry},
                                            {.kind = WAKE_TWO, .entry = &clock_wake_entry}};
static const ev_kind_ref back_outlets[] = {{.kind = BACK_LINE, .entry = &io_line_entry},
                                           {.kind = WAKE_ONE, .entry = &clock_wake_entry}};
static const ev_system front_system = {.name = "front", .subsystems = front_parts, .subsystem_count = 2,
                                       .inputs = front_inputs, .input_count = 3, .outlets = front_outlets,
                                       .outlet_count = 3};
static const ev_system back_system = {.name = "back", .subsystems = back_parts, .subsystem_count = 2,
                                      .outlets = back_outlets, .outlet_count = 2};
static const ev_system *const systems[FUZZ_SYSTEMS] = {&front_system, &back_system};
static const ev_application application = {.name = "wiredemo", .systems = systems, .system_count = FUZZ_SYSTEMS};
static const evhost_config hosting = {.application = &application};

static root_memory memory;
static root_world world;
static root_binding given[FUZZ_BINDINGS_MOST];
static root_config config = {.host = &hosting, .program = "wire", .bindings = given};
static fuzz_model model;
static char said[FUZZ_LINE_BYTES];
static uint32_t said_count;

static void require(bool holds) {
    if (!holds) abort();
}

static void say(void *context, const root_said *line) {
    (void)context;
    require(line->error && line->line.len < sizeof said);
    memset(said, 0, sizeof said);
    memcpy(said, line->line.ptr, line->line.len);
    said_count++;
}

static uint8_t tag_of(uint16_t system, uint16_t kind) {
    uint16_t index = kind % EV_SCOPE_KINDS;
    uint16_t scope = kind / EV_SCOPE_KINDS;
    if (kind == EV_KIND_STEP_REFUSED) return TAG_REFUSAL;
    if (kind == EV_KIND_STARTED) return TAG_STARTED;
    if (scope >= FUZZ_SCOPES || index >= TAG_COUNTS[system][scope]) return TAG_NONE;
    return TAGS[system][scope][index];
}

static bool tag_in(uint8_t tag, uint32_t set) {
    return ((set >> tag) & 1u) != 0;
}

static bool model_bind(const root_binding *binding, uint8_t slot) {
    model.bindings[model.binding_count] = (drv_binding){.system = binding->system, .kind = binding->kind, .driver = slot};
    model.binding_count++;
    return true;
}

static drvclock_binding *model_row(const root_binding *binding) {
    drvclock_binding *row;
    for (uint16_t index = 0; index < model.row_count; index++) {
        row = &model.rows[index];
        uint16_t kind = row->tick_kind != 0 ? row->tick_kind : row->wake_kind;
        if (row->system == binding->system && kind / EV_SCOPE_KINDS == binding->kind / EV_SCOPE_KINDS) return row;
    }
    row = &model.rows[model.row_count];
    *row = (drvclock_binding){.system = binding->system};
    model.row_count++;
    return row;
}

static bool model_clock(const root_binding *binding, uint8_t tag) {
    drvclock_binding *row;
    if (tag == TAG_REFUSAL) return model_bind(binding, ROOT_SLOT_CLOCK);
    if (tag != TAG_TICK && tag != TAG_WAKE) return false;
    row = model_row(binding);
    if (tag == TAG_TICK && row->tick_kind == 0) {
        row->tick_kind = binding->kind;
        return true;
    }
    if (tag == TAG_TICK || row->wake_kind != 0) return false;
    row->wake_kind = binding->kind;
    return model_bind(binding, ROOT_SLOT_CLOCK);
}

static bool model_drop(const root_binding *binding, uint8_t tag) {
    bool front_input = binding->system == 0 && tag_in(tag, FRONT_INPUT_TAGS);
    if (tag == TAG_NONE || tag_in(tag, DRIVEN_TAGS) || front_input) return false;
    return model_bind(binding, ROOT_SLOT_DROP);
}

static bool model_socket(const root_binding *binding, uint8_t tag) {
    if (binding->system != 0 || !tag_in(tag, SOCKET_TAGS)) return false;
    return model_bind(binding, ROOT_SLOT_SOCKET);
}

static bool model_console(const root_binding *binding, uint8_t tag) {
    if (tag != TAG_LINE) return false;
    return model_bind(binding, ROOT_SLOT_CONSOLE);
}

static uint16_t model_kind(const root_binding *binding, uint8_t tag) {
    uint16_t scope = binding->kind / EV_SCOPE_KINDS;
    if (scope >= FUZZ_SCOPES) return EVHOST_NONE;
    for (uint16_t index = 0; index < TAG_COUNTS[binding->system][scope]; index++) {
        if (TAGS[binding->system][scope][index] == tag) return (uint16_t)(scope * EV_SCOPE_KINDS + index);
    }
    return EVHOST_NONE;
}

static bool model_reply_is(const root_binding *binding, uint8_t tag) {
    if (binding->reply / EV_SCOPE_KINDS != binding->kind / EV_SCOPE_KINDS) return false;
    return tag_of(binding->system, binding->reply) == tag;
}

static bool model_keep(blobs_kinds row) {
    for (uint16_t index = 0; index < model.store_count; index++) {
        blobs_kinds *known = &model.stores[index];
        if (known->system != row.system || known->stored_kind != row.stored_kind) continue;
        if (!row.stored_only) *known = row;
        return true;
    }
    if (model.store_count == BLOBS_KINDS) return false;
    model.stores[model.store_count] = row;
    model.store_count++;
    return true;
}

static bool model_call(const root_binding *binding, uint8_t tag) {
    uint16_t stored = model_kind(binding, TAG_STORED);
    if (tag != TAG_REQUEST || !model_reply_is(binding, TAG_ANSWERED)) return false;
    if (model.call_count == HTTPS_SYSTEMS || stored == EVHOST_NONE) return false;
    if (!model_keep((blobs_kinds){.system = binding->system, .stored_kind = stored, .stored_only = true})) return false;
    model.calls[model.call_count] = (https_kinds){.system = binding->system, .answered_kind = binding->reply,
                                                  .stored_kind = stored};
    model.call_count++;
    return model_bind(binding, ROOT_SLOT_HTTPS);
}

static bool model_store(const root_binding *binding, uint8_t tag) {
    blobs_kinds row = {.system = binding->system, .part_kind = model_kind(binding, TAG_PART),
                       .close_kind = model_kind(binding, TAG_CLOSE), .stored_kind = model_kind(binding, TAG_STORED)};
    if (tag != TAG_PART && tag != TAG_CLOSE) return false;
    if (!model_reply_is(binding, TAG_STORED)) return false;
    if (row.part_kind == EVHOST_NONE || row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;
    if (!model_keep(row)) return false;
    return model_bind(binding, ROOT_SLOT_BLOBS);
}

typedef bool (*model_fn)(const root_binding *binding, uint8_t tag);

static const model_fn MODEL_BY_DRIVER[FUZZ_DRIVERS] = {
    [ROOT_DRIVER_SOCKET] = model_socket, [ROOT_DRIVER_HTTPS] = model_call, [ROOT_DRIVER_BLOBS] = model_store,
    [ROOT_DRIVER_CONSOLE] = model_console, [ROOT_DRIVER_CLOCK] = model_clock, [ROOT_DRIVER_DROP] = model_drop};

static bool model_one(const root_binding *binding) {
    model_fn fit;
    if (binding->system >= FUZZ_SYSTEMS) return false;
    fit = MODEL_BY_DRIVER[binding->driver];
    if (fit == NULL) return false;
    return fit(binding, tag_of(binding->system, binding->kind));
}

static void model_misfit(uint16_t system, uint16_t kind) {
    int written = snprintf(model.line, sizeof model.line, "wire: the binding %u %u does not fit the application",
                           (unsigned)system, (unsigned)kind);
    require(written > 0);
    model.code = ROOT_EXIT_FAILED;
}

static bool model_ticking(uint16_t system) {
    for (uint16_t index = 0; index < model.row_count; index++) {
        if (model.rows[index].system == system && model.rows[index].tick_kind != 0) return true;
    }
    return false;
}

static bool model_after(void) {
    for (uint16_t index = 0; index < model.row_count; index++) {
        if (model.rows[index].tick_kind != 0) continue;
        model_misfit(model.rows[index].system, model.rows[index].wake_kind);
        return false;
    }
    for (uint16_t index = 0; index < model.binding_count; index++) {
        const drv_binding *binding = &model.bindings[index];
        if (binding->driver != ROOT_SLOT_CLOCK || binding->kind != 0 || model_ticking(binding->system)) continue;
        model_misfit(binding->system, 0);
        return false;
    }
    return true;
}

static bool model_bound(uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < model.binding_count; index++) {
        if (model.bindings[index].system == system && model.bindings[index].kind == kind) return true;
    }
    return false;
}

static void model_outlets(void) {
    for (uint16_t system = 0; system < FUZZ_SYSTEMS; system++) {
        for (uint16_t outlet = 0; outlet < systems[system]->outlet_count; outlet++) {
            uint16_t kind = systems[system]->outlets[outlet].kind;
            if (model_bound(system, kind)) continue;
            int written = snprintf(model.line, sizeof model.line, "wire: the outlet %s %u has no driver",
                                   systems[system]->name, (unsigned)kind);
            require(written > 0);
            model.code = ROOT_EXIT_FAILED;
            return;
        }
    }
}

static void model_run(void) {
    memset(&model, 0, sizeof model);
    model.code = ROOT_GOING;
    for (uint16_t index = 0; index < config.binding_count; index++) {
        if (model_one(&given[index])) continue;
        model_misfit(given[index].system, given[index].kind);
        return;
    }
    if (model_after()) model_outlets();
}

static void take_bindings(const uint8_t *data, size_t size) {
    uint16_t count = 0;
    if ((data[0] & FUZZ_FULL_FLAG) != 0) {
        memcpy(given, FULL, sizeof FULL);
        count = sizeof FULL / sizeof FULL[0];
    }
    for (size_t at_byte = 1; at_byte + BINDING_BYTES <= size && at_byte / BINDING_BYTES < (data[0] & FUZZ_COUNT_MASK);
         at_byte += BINDING_BYTES) {
        given[count] = (root_binding){.system = (uint16_t)(data[at_byte] % FUZZ_SYSTEM_CHOICES),
                                      .kind = KINDS[data[at_byte + 1u] % (sizeof KINDS / sizeof KINDS[0])],
                                      .reply = KINDS[data[at_byte + 3u] % (sizeof KINDS / sizeof KINDS[0])],
                                      .driver = (uint8_t)(data[at_byte + 2u] % FUZZ_DRIVERS)};
        count++;
    }
    config.binding_count = count;
}

static int32_t run_root(void) {
    root_job job = {.world = &world, .memory = &memory, .config = &config};
    int32_t code;
    memset(&memory.wiring, 0, sizeof memory.wiring);
    memset(said, 0, sizeof said);
    said_count = 0;
    code = root_wire(&job);
    if (code == ROOT_GOING) code = root_outlets_bound(&job);
    return code;
}

static void compare(int32_t code) {
    const root_wiring *wiring = &memory.wiring;
    require(code == model.code);
    require(said_count == (code == ROOT_GOING ? 0u : 1u));
    require(strcmp(said, model.line) == 0);
    require(wiring->binding_count == model.binding_count && wiring->tick_count == model.row_count);
    require(memcmp(wiring->bindings, model.bindings, model.binding_count * sizeof model.bindings[0]) == 0);
    require(memcmp(wiring->clocks, model.rows, model.row_count * sizeof model.rows[0]) == 0);
    require(wiring->call_count == model.call_count && wiring->store_count == model.store_count);
    require(memcmp(wiring->calls, model.calls, model.call_count * sizeof model.calls[0]) == 0);
    require(memcmp(wiring->stores, model.stores, model.store_count * sizeof model.stores[0]) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    world.say = say;
    memset(given, 0, sizeof given);
    take_bindings(data, size);
    model_run();
    compare(run_root());
    return 0;
}
