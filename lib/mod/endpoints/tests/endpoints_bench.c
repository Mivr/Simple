#include "lib/mod/endpoints/tests/endpoints_bench.h"

#include <string.h>

#include "lib/view/declare/declare.h"

enum { BENCH_DIGEST_BYTES = 16, BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 2097152, BENCH_MARKS = ENDPOINTS_TEXT_MAX / 8 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_payload[DECLARE_ROW_BYTES + DECLARE_WIRE_MAX];
static endpoints_state bench_state;
static endpoints_state bench_initial;
static evtest_kit kit;
static char bench_hex[BENCH_DIGEST_BYTES * 2 + 1];
static uint8_t bench_marks[BENCH_MARKS];

static const ev_instance bench_instances[] = {
    {.module = &endpoints_module, .state = &bench_state, .initial = &bench_initial, .state_bytes = sizeof bench_state},
};

static const ev_entry *const bench_entries[] = {&declare_row_entry, &endpoints_verdict_entry};
static const ev_catalog *const bench_libraries[] = {&declare_library, &endpoints_library};

static const ev_catalog bench_catalog = {.name = "demo.table", .scope = 1, .entries = bench_entries, .entry_count = 2,
                                         .libraries = bench_libraries, .library_count = 2};

static const ev_subsystem bench_subsystem = {
    .name = "table", .catalog = &bench_catalog, .instances = bench_instances, .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {{.kind = BENCH_ROW_KIND, .entry = &declare_row_entry}};

call_address endpoints_bench_front(void) {
    return (call_address){.system = BENCH_FRONT_SYSTEM, .slot = BENCH_FRONT_SLOT};
}

bool endpoints_bench_open(call_address own, uint16_t system_number) {
    evtest_config config = {.system_name = "demo", .subsystem = &bench_subsystem, .module = "endpoints.table",
                            .area = bench_area, .area_bytes = sizeof bench_area, .system_number = system_number};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .inputs = bench_inputs,
                               .input_count = 1};
    memset(&bench_initial, 0, sizeof bench_initial);
    bench_initial.own = own;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool endpoints_bench_open_front(void) {
    return endpoints_bench_open(endpoints_bench_front(), BENCH_FRONT_SYSTEM);
}

evtest_kit *endpoints_bench_kit(void) {
    return &kit;
}

const endpoints_state *endpoints_bench_state(void) {
    return evtest_state(&kit.bench, "endpoints.table", NULL);
}

evtest_rc endpoints_bench_take(bench_how how, const bench_record *record, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = BENCH_ROW_KIND, .payload = bench_payload, .time_us = 1000, .stored = stored};
    if (tail_bytes > DECLARE_WIRE_MAX) return EVTEST_ARG;
    memcpy(bench_payload, &record->row, sizeof record->row);
    memcpy(bench_payload + sizeof record->row, record->wire, tail_bytes);
    event.len = (uint32_t)sizeof record->row + tail_bytes;
    if (how == BENCH_DELIVER) return evtest_kit_deliver(&kit, &event);
    if (how == BENCH_FOLD) return evtest_kit_fold(&kit, &event);
    return evtest_kit_step(&kit, &event);
}

evtest_rc endpoints_bench_send(bench_how how, const bench_record *record) {
    uint32_t tail = record->row.wire_bytes > DECLARE_WIRE_MAX ? DECLARE_WIRE_MAX : record->row.wire_bytes;
    return endpoints_bench_take(how, record, tail, how != BENCH_DELIVER);
}

uint32_t endpoints_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool endpoints_bench_verdict(uint32_t index, endpoints_verdict *verdict) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload) || payload == NULL) return false;
    if (head.kind != BENCH_VERDICT_KIND || head.len != sizeof *verdict) return false;
    memcpy(verdict, payload, sizeof *verdict);
    return true;
}

bool endpoints_bench_answers(const bench_record *record, uint8_t verdict, uint32_t generation) {
    endpoints_verdict expected;
    memset(&expected, 0, sizeof expected);
    expected.address = record->row.address;
    expected.row_kind = record->row.row_kind;
    expected.verdict = verdict;
    expected.row = record->row.row;
    expected.generation = generation;
    memcpy(expected.hash, record->row.hash, ENDPOINTS_HASH_BYTES);
    if (endpoints_bench_take(BENCH_DELIVER, record, record->row.wire_bytes, true) != EVTEST_OK) return false;
    return evtest_only_output(&kit.bench, &(evtest_expect){BENCH_VERDICT_KIND, sizeof expected, &expected});
}

bool endpoints_bench_decides(const bench_record *record, uint8_t verdict, uint32_t generation) {
    return endpoints_bench_answers(record, verdict, generation) && endpoints_bench_send(BENCH_FOLD, record) == EVTEST_OK;
}

const char *endpoints_bench_digest(const endpoints_state *state) {
    static const char digits[] = "0123456789abcdef";
    unsigned char hash[DECLARE_HASH_BYTES];
    declare_wire_hash((const unsigned char *)state, (uint32_t)sizeof *state, hash);
    for (uint32_t index = 0; index < BENCH_DIGEST_BYTES; index++) {
        bench_hex[2 * index] = digits[hash[index] >> 4];
        bench_hex[2 * index + 1] = digits[hash[index] & 15u];
    }
    bench_hex[2 * BENCH_DIGEST_BYTES] = '\0';
    return bench_hex;
}

static bool mark_span(endpoints_text span, uint32_t used) {
    if (span.bytes == 0) return true;
    if (span.start > used || span.bytes > used - span.start) return false;
    for (uint32_t place = span.start; place < span.start + span.bytes; place++) {
        if ((bench_marks[place / 8] >> (place % 8)) & 1u) return false;
        bench_marks[place / 8] = (uint8_t)(bench_marks[place / 8] | (1u << (place % 8)));
    }
    return true;
}

static uint32_t marks_set(uint32_t used) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < used; place++) count += (bench_marks[place / 8] >> (place % 8)) & 1u;
    return count;
}

static bool mark_spans(const endpoints_text *spans, uint8_t count, uint32_t used) {
    for (uint8_t index = 0; index < count; index++) {
        if (!mark_span(spans[index], used)) return false;
    }
    return true;
}

static bool mark_menu(const endpoints_menu *menu, uint32_t used) {
    endpoints_text spans[5] = {menu->server.name, menu->server.version, menu->server.instructions,
                               menu->server.service_email, menu->server.service_name};
    bool sound = mark_spans(spans, 5, used);
    for (uint16_t slot = 0; slot < ENDPOINTS_TOOLS_MAX && sound; slot++) {
        const endpoints_tool *tool = &menu->tools[slot];
        endpoints_text tool_spans[4] = {tool->name, tool->title, tool->description, tool->schema};
        sound = mark_spans(tool_spans, 4, used);
    }
    for (uint16_t slot = 0; slot < ENDPOINTS_FAMILIES_MAX && sound; slot++) {
        const endpoints_family *family = &menu->families[slot];
        endpoints_text family_spans[3] = {family->name, family->title, family->summary};
        sound = mark_spans(family_spans, 3, used);
    }
    for (uint16_t slot = 0; slot < ENDPOINTS_ACTIONS_MAX && sound; slot++) {
        const endpoints_action *action = &menu->actions[slot];
        endpoints_text action_spans[4] = {action->family, action->name, action->summary, action->tool};
        sound = mark_spans(action_spans, 4, used);
    }
    return sound;
}

bool endpoints_bench_texts_sound(const endpoints_state *state) {
    uint32_t used = state->texts.used;
    memset(bench_marks, 0, sizeof bench_marks);
    if (used > ENDPOINTS_TEXT_MAX || !mark_menu(&state->menu, used)) return false;
    return marks_set(used) == used;
}
