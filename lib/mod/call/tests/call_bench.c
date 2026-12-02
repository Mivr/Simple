#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/call/tests/call_bench.h"

enum { BENCH_MAX_PAYLOAD = CALL_REQUEST_BYTES + CALL_ARGS_MAX + 8 };

static const ev_entry *const bench_foreign_entries[] = {
    &call_request_1_entry,  &call_request_2_entry,  &call_request_3_entry,  &call_request_4_entry,
    &call_request_5_entry,  &call_request_6_entry,  &call_request_7_entry,  &call_request_8_entry,
    &call_request_9_entry,  &call_request_10_entry, &call_request_11_entry, &call_request_12_entry,
    &call_request_13_entry, &call_request_14_entry, &call_request_15_entry, &call_request_16_entry,
};

const ev_catalog call_bench_foreign = {
    .name = "demo.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = bench_foreign_entries,
    .entry_count = sizeof bench_foreign_entries / sizeof bench_foreign_entries[0],
};

static const ev_entry *const bench_entries[] = {&call_asked_entry, &call_reply_entry};
static const ev_catalog *const bench_libraries[] = {&call_library};

static const ev_catalog bench_catalogs[EV_SCOPE_LAST_SUBSYSTEM] = {
    {.name = "demo.ring", .scope = 1, .entries = bench_entries, .entry_count = 2, .libraries = bench_libraries,
     .library_count = 1},
    {.name = "demo.ring", .scope = 2, .entries = bench_entries, .entry_count = 2, .libraries = bench_libraries,
     .library_count = 1},
    {.name = "demo.ring", .scope = 3, .entries = bench_entries, .entry_count = 2, .libraries = bench_libraries,
     .library_count = 1},
    {.name = "demo.ring", .scope = 4, .entries = bench_entries, .entry_count = 2, .libraries = bench_libraries,
     .library_count = 1},
    {.name = "demo.ring", .scope = 5, .entries = bench_entries, .entry_count = 2, .libraries = bench_libraries,
     .library_count = 1},
};

static const ev_module *const bench_modules[CALL_UNWRAP_COUNT] = {
    &call_module,           &call_unwrap_2_module,  &call_unwrap_3_module,  &call_unwrap_4_module,
    &call_unwrap_5_module,  &call_unwrap_6_module,  &call_unwrap_7_module,  &call_unwrap_8_module,
    &call_unwrap_9_module,  &call_unwrap_10_module, &call_unwrap_11_module, &call_unwrap_12_module,
    &call_unwrap_13_module, &call_unwrap_14_module, &call_unwrap_15_module, &call_unwrap_16_module,
};

static _Alignas(8) unsigned char bench_area[CALL_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[CALL_BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_sent[BENCH_MAX_PAYLOAD];
static _Alignas(8) unsigned char bench_expected[BENCH_MAX_PAYLOAD];
static call_state bench_states[CALL_UNWRAP_COUNT];
static ev_instance bench_instance;
static ev_subsystem bench_subsystem;
static ev_kind_ref bench_inputs[1];
static evtest_kit bench_kit;
static uint16_t bench_scope;
static uint16_t bench_number;

const ev_module *call_bench_module(uint16_t number) {
    if (number < 1 || number > CALL_UNWRAP_COUNT) return NULL;
    return bench_modules[number - 1];
}

uint16_t call_bench_request_kind(uint16_t number) {
    return (uint16_t)(EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + number - 1);
}

uint16_t call_bench_asked_kind(uint16_t scope) {
    return (uint16_t)(scope * EV_SCOPE_KINDS);
}

uint16_t call_bench_reply_kind(uint16_t scope) {
    return (uint16_t)(scope * EV_SCOPE_KINDS + CALL_BENCH_REPLY_INDEX);
}

evtest_kit *call_bench_kit(void) {
    return &bench_kit;
}

static bool open_with(uint16_t number, uint16_t system, uint16_t scope, const evtest_kit_config *extra) {
    evtest_config config = {.system_name = "demo", .foreign = &call_bench_foreign, .area = bench_area,
                            .area_bytes = sizeof bench_area, .system_number = system};
    const ev_module *module = call_bench_module(number);
    if (module == NULL || scope < 1 || scope > EV_SCOPE_LAST_SUBSYSTEM) return false;
    memset(&bench_states[number - 1], 0, sizeof bench_states[0]);
    bench_instance = (ev_instance){.module = module, .state = &bench_states[number - 1],
                                   .state_bytes = sizeof bench_states[0]};
    bench_subsystem = (ev_subsystem){.name = "ring", .catalog = &bench_catalogs[scope - 1],
                                     .instances = &bench_instance, .instance_count = 1};
    config.subsystem = &bench_subsystem;
    config.module = module->name;
    bench_scope = scope;
    bench_number = number;
    return evtest_kit_open(&bench_kit, &config, extra, NULL) == EVTEST_OK;
}

bool call_bench_open(uint16_t number, uint16_t system, uint16_t scope) {
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal};
    return open_with(number, system, scope, &extra);
}

bool call_bench_open_stepping(uint16_t number, uint16_t system, uint16_t scope) {
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .inputs = bench_inputs, .input_count = 1};
    bench_inputs[0] = (ev_kind_ref){.kind = call_bench_request_kind(number),
                                    .entry = bench_foreign_entries[(number - 1) % CALL_UNWRAP_COUNT]};
    return open_with(number, system, scope, &extra);
}

call_request call_bench_envelope(uint16_t system, uint16_t slot, uint64_t starts) {
    call_request request = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u, .tool = 7,
                                       .caller = CALL_CALLER_PERSON, .reserved = 0},
                            .starts = starts, .address = {.system = system, .slot = slot}, .args_bytes = 0};
    return request;
}

evtest_event call_bench_event(const call_request *request, const void *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = call_bench_request_kind(bench_number), .len = CALL_REQUEST_BYTES + tail_bytes,
                          .payload = bench_sent, .time_us = CALL_BENCH_TIME, .stored = false};
    memset(bench_sent, 0, CALL_REQUEST_BYTES);
    memcpy(bench_sent, request, sizeof *request);
    if (tail_bytes > 0) memcpy(bench_sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return event;
}

evtest_rc call_bench_send(const call_request *request, const void *tail, uint32_t tail_bytes) {
    evtest_event event = call_bench_event(request, tail, tail_bytes);
    return evtest_kit_deliver(&bench_kit, &event);
}

evtest_rc call_bench_send_stored(const call_request *request, const void *tail, uint32_t tail_bytes) {
    evtest_event event = call_bench_event(request, tail, tail_bytes);
    event.stored = true;
    return evtest_kit_deliver(&bench_kit, &event);
}

bool call_bench_is_asked(const call_request *request, const void *tail, uint32_t tail_bytes) {
    evtest_expect expected = {.kind = call_bench_asked_kind(bench_scope), .len = CALL_REQUEST_BYTES + tail_bytes,
                              .payload = bench_expected};
    memset(bench_expected, 0, CALL_REQUEST_BYTES);
    memcpy(bench_expected, request, sizeof *request);
    if (tail_bytes > 0) memcpy(bench_expected + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_only_output(&bench_kit.bench, &expected);
}

bool call_bench_silent(void) {
    return evtest_output_count(&bench_kit.bench) == 0;
}

evtest_rc call_bench_fold_started(uint64_t starts) {
    ev_started started = {.starts = starts};
    evtest_event event = {.kind = EV_KIND_STARTED, .len = sizeof started, .payload = &started, .time_us = 1,
                          .stored = true};
    return evtest_kit_fold(&bench_kit, &event);
}

uint64_t call_bench_starts(void) {
    const call_starts *held = evtest_state(&bench_kit.bench, "call.starts", NULL);
    return held == NULL ? UINT64_MAX : held->value;
}

void call_bench_fill(unsigned char *bytes, uint32_t length, unsigned char seed) {
    for (uint32_t index = 0; index < length; index++) bytes[index] = (unsigned char)(seed + index * 7u);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    call_bench_book *held = out->host;
    held->reserves++;
    if (held->refuse || len > sizeof held->bytes) return NULL;
    held->reserved_kind = kind;
    held->reserved_bytes = len;
    return held->bytes;
}

static void direct_commit(ev_out *out) {
    call_bench_book *held = out->host;
    held->commits++;
}

void call_bench_run_direct(const call_bench_scene *scene, uint16_t number, const call_request *request,
                           call_bench_book *book) {
    call_starts own = {.value = scene->own_starts};
    ev_view_read read = {.state = &own, .bytes = scene->starts_part ? sizeof own : sizeof own + 1u};
    ev_view view = {.reads = &read, .read_count = 1, .tail = scene->tail, .tail_bytes = scene->tail_bytes,
                    .system = scene->system, .base = (uint16_t)(scene->scope * EV_SCOPE_KINDS + scene->base_shift)};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = 0, .seq = 1, .time_us = 1};
    memcpy(payload, request, sizeof payload);
    call_bench_module(number)->handlers[0].handle(&view, &head, payload, &out);
}
