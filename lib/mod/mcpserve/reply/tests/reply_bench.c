#include "lib/mod/mcpserve/reply/tests/reply_bench.h"

#include <string.h>

#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/mcpserve/reply/tests/reply_fixture.h"

enum { AREA_BYTES = 524288, JOURNAL_BYTES = 8388608, STEP_BYTES = 524288 };

const int64_t reply_bench_t0 = 1767225600000000;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(reply_scratch)];
static endpoints_state table_state;
static endpoints_state table_initial;
static reply_calls calls_state;
static evtest_kit kit;
static int64_t bench_now;
static bool storing;

static const ev_entry *const bench_entries[] = {
    &clock_tick_entry,      &http_received_entry,   &http_refused_entry,    &http_closed_entry,
    &http_send_entry,       &call_request_1_entry,  &call_request_2_entry,  &call_request_3_entry,
    &call_request_4_entry,  &call_request_5_entry,  &call_request_6_entry,  &call_request_7_entry,
    &call_request_8_entry,  &call_request_9_entry,  &call_request_10_entry, &call_request_11_entry,
    &call_request_12_entry, &call_request_13_entry, &call_request_14_entry, &call_request_15_entry,
    &call_request_16_entry, &call_asked_entry,      &call_reply_entry,      &declare_row_entry,
    &endpoints_verdict_entry, &caller_ask_entry,    &caller_known_entry,    &caller_gone_entry,
    &caller_refused_entry,  &mcpserve_pending_entry, &mcpserve_resumed_entry};

static const ev_catalog *const bench_libraries[] = {&clock_library,     &http_library,   &call_library,
                                                    &declare_library,   &endpoints_library, &caller_library,
                                                    &mcpserve_library};

static const ev_catalog bench_catalog = {
    .name = "bench.mcp", .scope = 1, .entries = bench_entries,
    .entry_count = sizeof bench_entries / sizeof bench_entries[0], .libraries = bench_libraries,
    .library_count = sizeof bench_libraries / sizeof bench_libraries[0]};

static const ev_selector table_selectors[] = {{.name = "endpoints.table", .offset = 0, .bytes = sizeof(endpoints_state)}};

static const ev_module table_module = {.name = "endpoints.table", .selectors = table_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(endpoints_state)};

static const ev_instance bench_instances[] = {
    {.module = &table_module, .state = &table_state, .initial = &table_initial, .state_bytes = sizeof table_state},
    {.module = &fixture_calls_module, .state = &calls_state, .state_bytes = sizeof calls_state},
    {.module = &reply_module},
    {.module = &fixture_refuser_module},
};

static const ev_subsystem bench_subsystem = {.name = "mcp", .catalog = &bench_catalog, .instances = bench_instances,
                                             .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {{BENCH_TICK, &clock_tick_entry}, {BENCH_REPLY, &call_reply_entry}};

bool reply_bench_open(void) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "mcpserve.reply",
                            .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = BENCH_FRONT};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    reply_menu_default(&table_initial);
    fixture_refuse(0);
    storing = false;
    bench_now = reply_bench_t0;
    if (evtest_kit_open(&kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&kit, 1, reply_bench_t0) == EVTEST_OK;
}

bool reply_bench_reset(void) {
    ev_started started = {1};
    if (evtest_kit_spoiled(&kit)) return reply_bench_open();
    fixture_refuse(0);
    storing = false;
    bench_now = reply_bench_t0;
    kit.journal_used = 0;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    return reply_bench_fold(EV_KIND_STARTED, &started, sizeof started) == EVTEST_OK;
}

evtest_kit *reply_bench_kit(void) {
    return &kit;
}

endpoints_state *reply_bench_table(void) {
    return &table_initial;
}

const reply_calls *reply_bench_calls(void) {
    return evtest_state(&kit.bench, "mcpserve.calls", NULL);
}

void reply_bench_refuse(uint32_t kinds) {
    fixture_refuse(kinds);
}

void reply_bench_store(bool stored) {
    storing = stored;
}

int64_t reply_bench_time(void) {
    return bench_now;
}

evtest_rc reply_bench_step_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = storing};
    bench_now = time_us;
    return evtest_kit_step(&kit, &event);
}

evtest_rc reply_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_now, .stored = false};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc reply_bench_tick(uint32_t missed, int64_t time_us) {
    clock_tick tick = {.missed = missed, .reserved = 0};
    return reply_bench_step_at(BENCH_TICK, &tick, sizeof tick, time_us);
}

evtest_rc bench_ticks(uint32_t count) {
    for (uint32_t tick = 0; tick < count; tick++) {
        evtest_rc result = reply_bench_tick(0, bench_now + BENCH_SECOND);
        if (result != EVTEST_OK || reply_bench_outputs() > 0u) return result;
    }
    return EVTEST_OK;
}

evtest_rc bench_closed(uint64_t conn) {
    http_closed closed = {conn, 0, HTTP_CLOSED_PEER_GONE, {0, 0, 0}};
    return reply_bench_fold(BENCH_CLOSED, &closed, sizeof closed);
}

evtest_rc reply_bench_send_last(uint64_t conn) {
    http_send send = {conn, 0, 0, 0, 1, {0, 0, 0}};
    return reply_bench_fold(BENCH_SEND, &send, sizeof send);
}

evtest_rc reply_bench_refused(uint64_t origin_seq, uint8_t reason) {
    ev_step_refused refused;
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refused, .payload = &refused, .time_us = bench_now,
                          .stored = true};
    memset(&refused, 0, sizeof refused);
    refused.origin_seq = origin_seq;
    refused.reason = reason;
    refused.origin_system = BENCH_FRONT;
    return evtest_kit_fold(&kit, &event);
}

evtest_rc reply_bench_envelope(uint64_t conn, uint16_t kind) {
    call_request request;
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){conn, 1, 0, CALL_CALLER_PERSON, 0};
    request.address = (call_address){1, 1};
    return reply_bench_fold(kind, &request, sizeof request);
}

evtest_rc reply_bench_ask(uint64_t conn) {
    caller_ask ask = {conn, 0, 0, 0, {0}};
    return reply_bench_fold(BENCH_ASK, &ask, sizeof ask);
}
