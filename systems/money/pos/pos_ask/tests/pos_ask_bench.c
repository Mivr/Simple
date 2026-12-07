#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"

#include <string.h>

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 4194304, STEP_BYTES = 16384, SENT_BYTES = CALL_REQUEST_BYTES + 65488 };

enum { EXPECTED_BYTES = sizeof(pos_answered_products) + POS_ANSWERED_TEXT_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(pos_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static _Alignas(16) unsigned char direct_scratch_area[sizeof(pos_ask_scratch)];
static items_state menu_state;
static items_menu empty_menu;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &items_module, .state = &menu_state, .state_bytes = sizeof menu_state},
    {.module = &pos_ask_module},
};

static const ev_subsystem subsystem = {.name = "pos", .catalog = &pos_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {POS_PUT_ITEM, &pos_put_item_entry},
    {POS_PUT_ITEM_NAME, &pos_put_item_name_entry},
    {POS_PUT_GROUP, &pos_put_group_entry},
    {POS_PULL_COMPLETE, &pos_pull_complete_entry},
};

static const char internal_failure[] = "the catalog is not available";

bool pos_ask_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "pos.ask", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = ASK_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool pos_ask_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = pos_ask_bench_open();
        return opened;
    }
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return evtest_kit_preset(&kit, "pos.menu", &empty_menu, sizeof empty_menu) == EVTEST_OK;
}

evtest_kit *pos_ask_bench_kit(void) {
    return &kit;
}

const items_menu *ask_bench_menu(void) {
    return &menu_state.menu;
}

call_request pos_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = ASK_BENCH_SYSTEM, .slot = ASK_BENCH_SLOT},
                         .args_bytes = args_bytes};
    return call;
}

evtest_rc pos_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = POS_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = 1000, .stored = stored};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc pos_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = pos_ask_bench_call(tool, length);
    return pos_ask_bench_send(&call, arguments, length, false);
}

uint32_t pos_ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t pos_ask_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool pos_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *bytes = head.len;
    return true;
}

static bool only_record(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *text) {
    uint32_t length = text == NULL ? 0u : (uint32_t)strlen(text);
    evtest_expect want = {.kind = kind, .len = fixed_bytes + length, .payload = expected};
    if (fixed_bytes + length > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, fixed, fixed_bytes);
    if (length > 0u) memcpy(expected + fixed_bytes, text, length);
    return evtest_only_output(&kit.bench, &want);
}

bool ask_bench_products_is(uint16_t tool, const char *arguments, const pos_answered_products *answered,
                           const char *text) {
    pos_answered_products fixed = *answered;
    if (pos_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    fixed.call = pos_ask_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)(text == NULL ? 0u : strlen(text));
    return only_record(POS_ANSWERED_PRODUCTS, &fixed, sizeof fixed, text);
}

bool ask_bench_categories_is(uint16_t tool, const char *arguments, const pos_answered_categories *answered,
                             const char *text) {
    pos_answered_categories fixed = *answered;
    if (pos_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    fixed.call = pos_ask_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)(text == NULL ? 0u : strlen(text));
    return only_record(POS_ANSWERED_CATEGORIES, &fixed, sizeof fixed, text);
}

static bool answers_categories(uint16_t tool) {
    return tool == POS_TOOL_LIST_CATEGORIES || (tool >= POS_TOOL_ADD_CATEGORY && tool < POS_TOOLS);
}

static bool closed_with(uint16_t tool, const char *arguments, uint8_t outcome, const char *text) {
    pos_answered_products products = {.outcome = outcome};
    pos_answered_categories categories = {.outcome = outcome};
    if (answers_categories(tool)) return ask_bench_categories_is(tool, arguments, &categories, text);
    return ask_bench_products_is(tool, arguments, &products, text);
}

bool pos_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    return closed_with(tool, arguments, POS_OUTCOME_BAD_ARGUMENTS, text);
}

bool pos_ask_bench_broken(uint16_t tool, const char *arguments) {
    return closed_with(tool, arguments, POS_OUTCOME_BROKEN, internal_failure);
}

bool pos_ask_bench_request_is(uint16_t tool, const char *arguments, const ask_bench_request *request) {
    call_request call = pos_ask_bench_call(tool, (uint32_t)strlen(arguments));
    unsigned char copy[sizeof(pos_request_add)];
    if (request->bytes > sizeof copy || request->bytes < sizeof call) return false;
    if (pos_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    memcpy(copy, request->fixed, request->bytes);
    memcpy(copy, &call, sizeof call);
    return only_record(request->kind, copy, request->bytes, NULL);
}

bool ask_bench_change_is(uint16_t tool, const char *arguments, const pos_request_change *request) {
    ask_bench_request wanted = {.kind = POS_REQUEST_CHANGE, .fixed = request, .bytes = sizeof *request};
    return pos_ask_bench_request_is(tool, arguments, &wanted);
}

bool ask_bench_add_is(uint16_t tool, const char *arguments, const pos_request_add *request) {
    ask_bench_request wanted = {.kind = POS_REQUEST_ADD, .fixed = request, .bytes = sizeof *request};
    return pos_ask_bench_request_is(tool, arguments, &wanted);
}

bool ask_bench_category_add_is(uint16_t tool, const char *arguments, const pos_request_category_add *request) {
    ask_bench_request wanted = {.kind = POS_REQUEST_CATEGORY_ADD, .fixed = request, .bytes = sizeof *request};
    return pos_ask_bench_request_is(tool, arguments, &wanted);
}

bool ask_bench_category_change_is(uint16_t tool, const char *arguments, const pos_request_category_change *request) {
    ask_bench_request wanted = {.kind = POS_REQUEST_CATEGORY_CHANGE, .fixed = request, .bytes = sizeof *request};
    return pos_ask_bench_request_is(tool, arguments, &wanted);
}

bool ask_bench_discard_is(uint16_t tool, const char *arguments, const pos_request_category_discard *request) {
    ask_bench_request wanted = {.kind = POS_REQUEST_CATEGORY_DISCARD, .fixed = request, .bytes = sizeof *request};
    return pos_ask_bench_request_is(tool, arguments, &wanted);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    ask_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    ask_bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    const ask_bench_book *book = out->host;
    *bytes = book->scratch_bytes;
    if (book->scratch_bytes == 0u) return NULL;
    return direct_scratch_area;
}

void pos_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    const ev_view_read reads[1] = {{.state = scene->menu == NULL ? &empty_menu : scene->menu, .bytes = sizeof empty_menu}};
    ev_view view = {.reads = reads, .read_count = book->without_state ? 0u : 1u, .tail = scene->tail,
                    .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = POS_CALL_ASKED, .seq = 1, .time_us = 1};
    bool without_state = book->without_state;
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    book->without_state = without_state;
    book->scratch_bytes = scene->scratch_bytes;
    pos_ask_module.handlers[0].handle(&view, &head, payload, &out);
}
