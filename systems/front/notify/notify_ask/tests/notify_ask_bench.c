#include "systems/front/notify/notify_ask/tests/notify_ask_bench.h"

#include <string.h>

#include "lib/rt/evcat/evcat.h"

enum { KINDS = 256, REFS = 512, INSTANCES = 8, STEP_BYTES = 1048576, SENT_BYTES = CALL_REQUEST_BYTES + 16 };

static alerts_state list_state;
static evplan plan;
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];
static bench_sink standard_sink;
static _Alignas(16) unsigned char scratch_area[sizeof(notify_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[BENCH_RECORD_BYTES];
static const char internal_failure[] = "notifications are not available.";

static const ev_instance notify_instances[] = {
    {.module = &alerts_module, .state = &list_state, .state_bytes = sizeof list_state},
    {.module = &notify_ask_module},
};

static const ev_subsystem subsystems[] = {
    {.name = "mcp", .catalog = &mcp_catalog},
    {.name = "notify", .catalog = &notify_catalog, .instances = notify_instances, .instance_count = 2},
};

static const ev_kind_ref inputs[] = {
    {MCP_CALL_REQUEST_4, &call_request_4_entry},
    {NOTIFY_RAISE, &notify_raise_entry},
};

static const ev_system front = {.name = "front", .subsystems = subsystems, .subsystem_count = 2, .inputs = inputs,
                                .input_count = 2, .step_bytes = STEP_BYTES, .inbox_bytes = STEP_BYTES,
                                .inbox_inputs = 4};

static const ev_system *const systems[] = {&front};

static const ev_application application = {.name = "bench", .systems = systems, .system_count = 1};

bool notify_ask_bench_open(void) {
    evwire_report report;
    evplan_args args = {.application = &application, .mode = EVWIRE_BENCH,
                        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    memset(&list_state, 0, sizeof list_state);
    if (plan.built) return true;
    return evplan_build(&plan, &args, &report) == EVPLAN_OK;
}

const evplan *ask_bench_plan(void) {
    return &plan;
}

const evplan_instance *ask_bench_instance(const char *name) {
    for (uint16_t number = 0; number < evplan_instance_count(&plan, 0); number++) {
        const evplan_instance *instance = evplan_instance_at(&plan, 0, number);
        if (instance != NULL && strcmp(instance->module->name, name) == 0) return instance;
    }
    return NULL;
}

alerts_list *ask_bench_list(void) {
    return &list_state.list;
}

bool notify_ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    const ev_selector *selector = &alerts_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = time_us};
    for (uint16_t row = 0; row < selector->fold_count; row++) {
        if (selector->folds[row].kind != kind || bytes < selector->folds[row].least) continue;
        selector->folds[row].fold((unsigned char *)&list_state + selector->offset, &head, payload);
        return true;
    }
    return false;
}

bool ask_bench_raise_many(uint32_t count) {
    unsigned char record[NOTIFY_OPENED_BYTES + 8];
    notify_opened opened = {.kind = NOTIFY_KIND_INVOICE_UNPAID, .title_bytes = 8, .night = 20787, .amount_cents = 999};
    for (uint32_t number = 1; number <= count; number++) {
        uint32_t before = list_state.list.n_records;
        memcpy(opened.subject, &number, sizeof number);
        memcpy(record, &opened, sizeof opened);
        memcpy(record + sizeof opened, "Invoice!", 8);
        if (!notify_ask_bench_fold(NOTIFY_OPENED, record, sizeof record, (int64_t)BENCH_NOW_S * 1000000)) return false;
        if (list_state.list.n_records != before + 1u) return false;
    }
    return true;
}

bool ask_bench_mark_done(uint32_t notification) {
    notify_done done = {.notification = notification, .person = BENCH_PERSON};
    uint32_t open = list_state.list.n_open;
    if (!notify_ask_bench_fold(NOTIFY_DONE, &done, sizeof done, (int64_t)BENCH_NOW_S * 1000000)) return false;
    return list_state.list.n_open + 1u == open;
}

call_request notify_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = BENCH_PERSON, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = BENCH_SYSTEM, .slot = MCP_SCOPE},
                         .args_bytes = args_bytes};
    return call;
}

bench_scene ask_bench_scene(const char *arguments) {
    return (bench_scene){.tail = (const unsigned char *)arguments, .time_us = (int64_t)BENCH_NOW_S * 1000000,
                         .tail_bytes = (uint32_t)strlen(arguments), .scratch_bytes = sizeof(notify_ask_scratch),
                         .system = BENCH_SYSTEM};
}

static const ev_emit *declared_emit(uint16_t kind) {
    const ev_handler *handler = &notify_ask_module.handlers[0];
    for (uint16_t row = 0; row < handler->emit_count; row++) {
        if (handler->emits[row].kind == kind) return &handler->emits[row];
    }
    return NULL;
}

static unsigned char *sink_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    bench_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (sink->refusing) return NULL;
    if (index >= BENCH_RECORDS || length > BENCH_RECORD_BYTES || declared_emit(kind) == NULL) {
        sink->invalid++;
        return NULL;
    }
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    memset(sink->bytes[index], 0, length);
    return sink->bytes[index];
}

static void sink_commit(ev_out *out) {
    bench_sink *sink = out->host;
    uint32_t index = sink->commits++;
    const ev_emit *emit = NULL;
    if (index >= BENCH_RECORDS || index + 1u != sink->reserves) {
        sink->invalid++;
        return;
    }
    emit = declared_emit(sink->kinds[index]);
    if (emit == NULL || evcat_layout(emit->entry, sink->bytes[index], sink->lengths[index]) != EVCAT_VALID ||
        evcat_values(emit->entry, sink->bytes[index], sink->lengths[index]) != EVCAT_VALID) {
        sink->invalid++;
    }
}

static void *sink_scratch(ev_out *out, uint32_t *bytes) {
    const bench_sink *sink = out->host;
    *bytes = sink->scratch_bytes;
    return sink->scratch_bytes == 0u ? NULL : scratch_area;
}

void ask_bench_run(const bench_scene *scene, const call_request *call, bench_sink *sink) {
    const evplan_instance *instance = ask_bench_instance("notify.ask");
    ev_view view = instance->view;
    ev_out out = {.reserve = sink_reserve, .commit = sink_commit, .scratch = sink_scratch, .host = sink};
    ev_head head = {.len = CALL_REQUEST_BYTES + scene->tail_bytes, .kind = MCP_CALL_REQUEST_4, .seq = 1,
                    .time_us = scene->time_us};
    memset(sink, 0, sizeof *sink);
    sink->scratch_bytes = scene->scratch_bytes;
    sink->refusing = scene->refusing;
    view.system = scene->system;
    view.tail = scene->tail;
    view.tail_bytes = scene->tail_bytes;
    if (scene->without_list) view.read_count = 0;
    memcpy(sent, call, sizeof *call);
    notify_ask_module.handlers[0].handle(&view, &head, sent, &out);
}

const bench_sink *notify_ask_bench_ask(uint16_t tool, const char *arguments) {
    bench_scene scene = ask_bench_scene(arguments);
    call_request call = notify_ask_bench_call(tool, scene.tail_bytes);
    ask_bench_run(&scene, &call, &standard_sink);
    return &standard_sink;
}

bool notify_ask_bench_answered_is(const bench_sink *sink, const notify_answered *answered, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    notify_answered fixed = *answered;
    if (sink->commits != 1u || sink->reserves != 1u || sink->invalid != 0u) return false;
    if (sink->kinds[0] != NOTIFY_ANSWERED || sink->lengths[0] != NOTIFY_ANSWERED_BYTES + length) return false;
    fixed.text_bytes = (uint16_t)length;
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    memcpy(expected + sizeof fixed, text, length);
    return memcmp(sink->bytes[0], expected, NOTIFY_ANSWERED_BYTES + length) == 0;
}

static notify_answered answer_of(uint16_t tool, const char *arguments, uint8_t outcome) {
    notify_answered answered = {.call = notify_ask_bench_call(tool, (uint32_t)strlen(arguments)), .outcome = outcome};
    return answered;
}

bool notify_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    notify_answered answered = answer_of(tool, arguments, NOTIFY_OUTCOME_BAD_ARGUMENTS);
    return notify_ask_bench_answered_is(notify_ask_bench_ask(tool, arguments), &answered, text);
}

bool notify_ask_bench_broken(uint16_t tool, const char *arguments) {
    notify_answered answered = answer_of(tool, arguments, NOTIFY_OUTCOME_REFUSED);
    return notify_ask_bench_answered_is(notify_ask_bench_ask(tool, arguments), &answered, internal_failure);
}

bool notify_ask_bench_read_is(const char *arguments, const notify_answered *wanted) {
    notify_answered answered = *wanted;
    answered.call = notify_ask_bench_call(NOTIFY_ASK_LIST, (uint32_t)strlen(arguments));
    answered.outcome = NOTIFY_OUTCOME_READ;
    return notify_ask_bench_answered_is(notify_ask_bench_ask(NOTIFY_ASK_LIST, arguments), &answered, "");
}

bool ask_bench_marked(const char *arguments, uint32_t notification, const char *note) {
    const bench_sink *sink = notify_ask_bench_ask(NOTIFY_ASK_MARK, arguments);
    uint32_t length = note == NULL ? 0u : (uint32_t)strlen(note);
    notify_mark_done request = {.call = notify_ask_bench_call(NOTIFY_ASK_MARK, (uint32_t)strlen(arguments)),
                                .notification = notification, .note_bytes = (uint16_t)length};
    if (sink->commits != 1u || sink->reserves != 1u || sink->invalid != 0u) return false;
    if (sink->kinds[0] != NOTIFY_MARK_DONE || sink->lengths[0] != NOTIFY_MARK_DONE_BYTES + length) return false;
    if (memcmp(sink->bytes[0], &request, sizeof request) != 0) return false;
    return length == 0u || memcmp(sink->bytes[0] + sizeof request, note, length) == 0;
}
