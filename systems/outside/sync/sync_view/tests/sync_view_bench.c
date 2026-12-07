#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

#include <string.h>

#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

enum {
    AREA_BYTES = 262144,
    JOURNAL_BYTES = 4194304,
    SENT_BYTES = SYNC_ANSWERED_BYTES + VIEW_BENCH_TEXT_MAX + 16,
    INPUT_CAP = 64,
    OUTSIDE_NUMBER = 3
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static outside_status_state status_state;
static outside_venue_state venue_state;
static outside_money_state money_state;
static outside_status_status staged_status;
static outside_venue_venue staged_venue;
static outside_money_money staged_money;
static ev_kind_ref inputs[INPUT_CAP];
static uint16_t input_count;
static evtest_kit kit;
static bool opened;

static const ev_instance view_instances[] = {{.module = &sync_view_module}};

static const ev_subsystem subsystems[] = {
    {.name = "icash", .catalog = &icash_catalog},
    {.name = "d1", .catalog = &d1_catalog},
    {.name = "viva", .catalog = &viva_catalog},
    {.name = "sync", .catalog = &sync_catalog, .instances = view_instances, .instance_count = 1},
};

static const ev_instance shared[] = {
    {.module = &outside_status_module, .state = &status_state, .state_bytes = sizeof status_state},
    {.module = &outside_venue_module, .state = &venue_state, .state_bytes = sizeof venue_state},
    {.module = &outside_money_module, .state = &money_state, .state_bytes = sizeof money_state},
};

uint64_t sync_view_bench_conn(void) {
    return 0x1122334455667788u;
}

static void collect_inputs(const ev_module *module) {
    const ev_selector *selector = &module->selectors[0];
    for (uint16_t index = 0; index < selector->fold_count && input_count < INPUT_CAP; index++) {
        inputs[input_count++] = (ev_kind_ref){selector->folds[index].kind, selector->folds[index].entry};
    }
}

static void describe(void) {
    memset(&kit, 0, sizeof kit);
    input_count = 0;
    collect_inputs(&outside_venue_module);
    collect_inputs(&outside_money_module);
    kit.bench.config = (evtest_config){.system_name = "outside", .area = area, .area_bytes = sizeof area,
                                       .system_number = OUTSIDE_NUMBER, .module = "sync.view"};
    kit.bench.system = (ev_system){.name = "outside", .subsystems = subsystems,
                                   .subsystem_count = sizeof subsystems / sizeof subsystems[0], .foreign = &outside_foreign,
                                   .shared = shared, .shared_count = sizeof shared / sizeof shared[0],
                                   .inputs = inputs, .input_count = input_count, .step_bytes = AREA_BYTES};
    kit.bench.systems[0] = &kit.bench.system;
    kit.bench.application = (ev_application){.name = "bench", .systems = kit.bench.systems, .system_count = 1};
    kit.bench.instance = EVPLAN_NONE;
    kit.bench.next_seq = 1;
    kit.extra = (evtest_kit_config){.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                                    .input_count = input_count};
}

static bool seat(void) {
    uint16_t count = evplan_instance_count(&kit.bench.plan, 0);
    for (uint16_t number = 0; number < count; number++) {
        evplan_instance *found = evplan_instance_at(&kit.bench.plan, 0, number);
        if (found == NULL) return false;
        found->view.system = OUTSIDE_NUMBER;
        if (found->module == &sync_view_module) kit.bench.instance = number;
    }
    return kit.bench.instance != EVPLAN_NONE;
}

static bool build(void) {
    evplan_args args = {.application = &kit.bench.application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = kit.bench.kinds, .kind_cap = EVTEST_MAX_KINDS, .refs = kit.bench.refs,
                                   .ref_cap = EVTEST_MAX_REFS, .instances = kit.bench.instances,
                                   .instance_cap = EVTEST_MAX_INSTANCES}};
    describe();
    return evplan_build(&kit.bench.plan, &args, NULL) == EVPLAN_OK && seat();
}

void view_bench_clear(void) {
    memset(&staged_status, 0, sizeof staged_status);
    memset(&staged_venue, 0, sizeof staged_venue);
    memset(&staged_money, 0, sizeof staged_money);
}

bool sync_view_bench_open(void) {
    view_bench_clear();
    if (!opened) {
        opened = build();
        return opened;
    }
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest *sync_view_bench_get(void) {
    return &kit.bench;
}

outside_status_status *view_bench_status(void) {
    return &staged_status;
}

outside_venue_venue *view_bench_venue(void) {
    return &staged_venue;
}

outside_money_money *view_bench_money(void) {
    return &staged_money;
}

evtest_rc view_bench_publish_status(void) {
    return evtest_kit_preset(&kit, "outside.status", &staged_status, sizeof staged_status);
}

evtest_rc view_bench_publish_venue(void) {
    return evtest_kit_preset(&kit, "outside.venue", &staged_venue, sizeof staged_venue);
}

evtest_rc view_bench_publish_money(void) {
    return evtest_kit_preset(&kit, "outside.money", &staged_money, sizeof staged_money);
}

sync_answered view_bench_answered(uint16_t tool, uint8_t outcome, uint8_t systems) {
    sync_answered answered = {.call = {.ticket = {.conn = sync_view_bench_conn(), .person = 0x01020304u, .tool = tool,
                                                  .caller = CALL_CALLER_PERSON},
                                       .starts = 0x0102030405060708u, .address = {.system = 3, .slot = 4}},
                              .outcome = outcome, .systems = systems};
    return answered;
}

static evtest_rc deliver_sized(const sync_answered *answered, const unsigned char *text, uint32_t length, bool stored) {
    sync_answered fixed = *answered;
    evtest_event event = {.kind = SYNC_ANSWERED, .len = SYNC_ANSWERED_BYTES + length, .payload = sent, .time_us = 1000,
                          .stored = stored};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (length > 0) memcpy(sent + sizeof fixed, text, length);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc sync_view_bench_deliver_bytes(const sync_answered *answered, const unsigned char *text, uint32_t length) {
    return deliver_sized(answered, text, length, true);
}

evtest_rc sync_view_bench_deliver(const sync_answered *answered, const char *text, bool stored) {
    return deliver_sized(answered, (const unsigned char *)text, (uint32_t)strlen(text), stored);
}

static bool render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != sync_view_bench_conn() || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool sync_view_bench_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != SYNC_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

bool sync_view_bench_payload_sized(const unsigned char *payload, uint32_t bytes, const view_bench_reply *reply, core_str_t text) {
    core_str_t shown;
    bool is_error = false;
    if (!render_payload(payload, bytes, &shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != text.len) return false;
    return text.len == 0u || memcmp(shown.ptr, text.ptr, text.len) == 0;
}

bool sync_view_bench_only_reply(const view_bench_reply *reply) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (!sync_view_bench_rendered(&shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

bool sync_view_bench_reply_is(const sync_answered *answered, const char *tail, const view_bench_reply *reply) {
    if (sync_view_bench_deliver(answered, tail, false) != EVTEST_OK) return false;
    return sync_view_bench_only_reply(reply);
}

bool sync_view_bench_stored_reply_is(const sync_answered *answered, const char *tail, const view_bench_reply *reply) {
    if (sync_view_bench_deliver(answered, tail, true) != EVTEST_OK) return false;
    return sync_view_bench_only_reply(reply);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    view_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    view_bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

static void run_direct(const sync_answered *answered, const ev_view *view, view_bench_book *book) {
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[SYNC_ANSWERED_BYTES];
    ev_head head = {.len = SYNC_ANSWERED_BYTES + view->tail_bytes, .kind = SYNC_ANSWERED, .seq = 1, .time_us = 1};
    memcpy(payload, answered, sizeof payload);
    memset(book, 0, sizeof *book);
    sync_view_module.handlers[0].handle(view, &head, payload, &out);
}

void sync_view_bench_direct(const sync_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_book *book) {
    ev_view_read reads[] = {{.state = &staged_status, .bytes = sizeof staged_status},
                            {.state = &staged_venue, .bytes = sizeof staged_venue},
                            {.state = &staged_money, .bytes = sizeof staged_money}};
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = reads, .read_count = 3};
    run_direct(answered, &view, book);
}

void view_bench_direct_unread(const sync_answered *answered, view_bench_book *book) {
    ev_view view = {.tail = NULL, .tail_bytes = 0, .reads = NULL, .read_count = 0};
    run_direct(answered, &view, book);
}
