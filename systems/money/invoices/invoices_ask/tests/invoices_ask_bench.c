#include "systems/money/invoices/invoices_ask/tests/invoices_ask_bench.h"

#include <stddef.h>
#include <string.h>

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 4194304,
    SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16,
    EXPECTED_BYTES = 8192,
    REPEAT_BYTES = 70000
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(invoices_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static char repeated[REPEAT_BYTES];
static money_invoices_state invoices_live;
static money_ledger_shared_state ledger_live;
static money_invoices_slice invoices_image;
static money_ledger_shared_ledger ledger_image;
static evtest_kit kit;
static bool images_dirty = true;

static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .offset = 0, .bytes = sizeof(money_ledger_shared_ledger)},
};

static const ev_module ledger_module = {.name = "money.ledger_shared", .selectors = ledger_selectors,
                                        .selector_count = 1, .state_bytes = sizeof(money_ledger_shared_state)};

static const ev_instance shared[] = {
    {.module = &money_invoices_module, .state = &invoices_live, .state_bytes = sizeof invoices_live},
    {.module = &ledger_module, .state = &ledger_live, .state_bytes = sizeof ledger_live},
};

static const ev_instance instances[] = {{.module = &invoices_ask_module}};

static const ev_subsystem subsystem = {.name = "invoices", .catalog = &invoices_catalog, .instances = instances,
                                       .instance_count = 1};

static const char internal_failure[] = "the invoice list is not available.";

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "invoices.ask", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = ASK_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool ask_bench_start(void) {
    static bool opened;
    memset(&invoices_image, 0, sizeof invoices_image);
    memset(&ledger_image, 0, sizeof ledger_image);
    images_dirty = true;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *invoices_ask_bench_kit(void) {
    return &kit;
}

money_invoices_slice *ask_bench_invoices(void) {
    images_dirty = true;
    return &invoices_image;
}

money_ledger_shared_ledger *ask_bench_ledger(void) {
    images_dirty = true;
    return &ledger_image;
}

void ask_bench_checksum_of(uint32_t invoice, uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    for (uint32_t index = 0; index < INVOICES_CHECKSUM_BYTES; index++) {
        checksum[index] = (uint8_t)(invoice * 7u + index * 13u + 1u);
    }
}

void ask_bench_invoices_held(uint32_t count) {
    money_invoices_slice *slice = ask_bench_invoices();
    uint32_t held = count < MONEY_INVOICES_CAP ? count : MONEY_INVOICES_CAP;
    for (uint32_t invoice = 1; invoice <= held; invoice++) {
        ask_bench_checksum_of(invoice, slice->records[invoice - 1u].checksum);
        slice->records[invoice - 1u].reader_state = INVOICES_NEW;
    }
    slice->n_records = count;
}

void ask_bench_entries_held(uint32_t count) {
    ask_bench_ledger()->n_entries = count;
}

const char *invoices_ask_bench_repeat(const char *piece, uint32_t times) {
    size_t length = strlen(piece);
    size_t used = 0;
    for (uint32_t index = 0; index < times && used + length < sizeof repeated; index++) {
        memcpy(repeated + used, piece, length);
        used += length;
    }
    repeated[used] = '\0';
    return repeated;
}

call_request invoices_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x1112131415161718u, .address = {.system = ASK_BENCH_SYSTEM, .slot = ASK_BENCH_SLOT},
                         .args_bytes = args_bytes};
    return call;
}

static bool preset(void) {
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    if (!images_dirty) return true;
    if (evtest_kit_preset(&kit, "money.invoices", &invoices_image, sizeof invoices_image) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "money.ledger_shared", &ledger_image, sizeof ledger_image) != EVTEST_OK) return false;
    images_dirty = false;
    return true;
}

evtest_rc invoices_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = INVOICES_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = 1780000000000000, .stored = stored};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    if (!preset()) return EVTEST_MEMORY;
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc invoices_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = invoices_ask_bench_call(tool, length);
    return invoices_ask_bench_send(&call, arguments, length, false);
}

uint32_t invoices_ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool ask_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *kind = head.kind;
    *bytes = head.len;
    return true;
}

static uint32_t part_length(const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    if (length > 0 && text[length - 1u] == '\n') length--;
    return (uint32_t)length;
}

bool invoices_ask_bench_only(const ask_bench_record *record) {
    uint32_t used = record->fixed_bytes;
    evtest_expect want = {.kind = record->kind, .payload = expected};
    if (used > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, record->fixed, used);
    for (uint32_t index = 0; index < ASK_BENCH_PARTS; index++) {
        uint32_t length = part_length(record->parts[index]);
        if (used + length > sizeof expected) return false;
        if (length > 0) memcpy(expected + used, record->parts[index], length);
        used += length;
    }
    want.len = used;
    return evtest_only_output(&kit.bench, &want);
}

bool ask_bench_record_is(uint16_t tool, const char *arguments, const ask_bench_record *record) {
    if (invoices_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return invoices_ask_bench_only(record);
}

static bool closing_is(uint16_t tool, const char *arguments, uint8_t outcome, const char *text) {
    call_request call = invoices_ask_bench_call(tool, (uint32_t)strlen(arguments));
    invoices_answered_files filed = {.call = call, .outcome = outcome, .text_bytes = (uint16_t)part_length(text)};
    invoices_answered_list listed = {.call = call, .outcome = outcome, .text_bytes = (uint16_t)part_length(text)};
    ask_bench_record record = {INVOICES_ANSWERED_FILES, &filed, sizeof filed, {text, NULL, NULL, NULL}};
    if (tool >= INVOICES_ASK_FIRST_LIST) record = (ask_bench_record){INVOICES_ANSWERED_LIST, &listed, sizeof listed, {text}};
    return ask_bench_record_is(tool, arguments, &record);
}

bool invoices_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    return closing_is(tool, arguments, INVOICES_OUTCOME_BAD_ARGUMENTS, text);
}

bool invoices_ask_bench_broken(uint16_t tool, const char *arguments) {
    return closing_is(tool, arguments, INVOICES_OUTCOME_BROKEN, internal_failure);
}
