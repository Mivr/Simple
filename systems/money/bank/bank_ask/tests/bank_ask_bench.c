#include "systems/money/bank/bank_ask/tests/bank_ask_bench.h"

#include <string.h>

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 33554432,
    SENT_BYTES = CALL_REQUEST_BYTES + BENCH_TAIL_MAX + 16,
    EXPECTED_BYTES = sizeof(bank_answered_requests) + BANK_ANSWERED_TEXT_MAX + 16
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(bank_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static money_bank_state bank_state;
static money_invoices_state invoices_state;
static money_ledger_shared_state ledger_state;
static wallet_state wallet_instance_state;
static evtest_kit kit;

static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};
static const ev_selector wallet_selectors[] = {{.name = "bank.wallet", .bytes = sizeof(wallet_book)}};

static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors,
                                           .selector_count = 1, .state_bytes = sizeof(money_invoices_state)};
static const ev_module ledger_standin = {.name = "money.ledger_shared", .selectors = ledger_selectors,
                                         .selector_count = 1, .state_bytes = sizeof(money_ledger_shared_state)};
static const ev_module wallet_standin = {.name = "bank.wallet", .selectors = wallet_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(wallet_state)};

static const ev_instance shared[] = {
    {.module = &money_bank_module, .state = &bank_state, .state_bytes = sizeof bank_state},
    {.module = &invoices_standin, .state = &invoices_state, .state_bytes = sizeof invoices_state},
    {.module = &ledger_standin, .state = &ledger_state, .state_bytes = sizeof ledger_state},
};

static const ev_instance instances[] = {
    {.module = &bank_ask_module},
    {.module = &wallet_standin, .state = &wallet_instance_state, .state_bytes = sizeof wallet_instance_state},
};

static const ev_subsystem subsystem = {.name = "bank", .catalog = &bank_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {BANK_CALL_ASKED, &call_asked_entry},
};

static const char internal_failure[] = "the bank tools are not available.";

static bool bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .foreign = &money_foreign,
                            .shared = shared, .shared_count = 3, .module = "bank.ask", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool bank_ask_bench_preset(void) {
    if (evtest_kit_preset(&kit, "money.bank", bank_ask_bench_bank(), sizeof(money_bank_bank)) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "money.invoices", bank_ask_bench_invoices(), sizeof(money_invoices_slice)) != EVTEST_OK) {
        return false;
    }
    if (evtest_kit_preset(&kit, "money.ledger_shared", bank_ask_bench_ledger(), sizeof(money_ledger_shared_ledger)) !=
        EVTEST_OK) {
        return false;
    }
    return evtest_kit_preset(&kit, "bank.wallet", bench_wallet(), sizeof(wallet_book)) == EVTEST_OK;
}

bool bank_ask_bench_reset(void) {
    static bool opened;
    memset(bank_ask_bench_bank(), 0, sizeof(money_bank_bank));
    memset(bank_ask_bench_invoices(), 0, sizeof(money_invoices_slice));
    memset(bank_ask_bench_ledger(), 0, sizeof(money_ledger_shared_ledger));
    memset(bench_wallet(), 0, sizeof(wallet_book));
    bench_set_now(bench_local_us("2026-11-30", 14, 30));
    if (!opened || evtest_kit_spoiled(&kit)) opened = bench_open();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return bank_ask_bench_preset();
}

evtest_kit *bank_ask_bench_kit(void) {
    return &kit;
}

call_request bank_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = BENCH_PERSON, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT},
                         .args_bytes = args_bytes};
    return call;
}

evtest_rc bank_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = BANK_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = bank_ask_bench_now(), .stored = false};
    if (tail_bytes > BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc bank_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = bank_ask_bench_call(tool, length);
    return bank_ask_bench_send(&call, arguments, length);
}

uint32_t bank_ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t bank_ask_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

static bool bench_only(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    evtest_expect want = {.kind = kind, .len = fixed_bytes + length, .payload = expected};
    memset(expected, 0, sizeof expected);
    memcpy(expected, fixed, fixed_bytes);
    memcpy(expected + fixed_bytes, text, length);
    return evtest_only_output(&kit.bench, &want);
}

static bool bench_card_text(uint16_t tool, const char *arguments, const bank_answered_card *answered,
                            const char *text) {
    bank_answered_card fixed = *answered;
    if (bank_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    fixed.call = bank_ask_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)strlen(text);
    return bench_only(BANK_ANSWERED_CARD, &fixed, sizeof fixed, text);
}

bool bench_requests_is(uint16_t tool, const char *arguments, const bank_answered_requests *answered, const char *text) {
    bank_answered_requests fixed = *answered;
    if (bank_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    fixed.call = bank_ask_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)strlen(text);
    return bench_only(BANK_ANSWERED_REQUESTS, &fixed, sizeof fixed, text);
}

bool bench_card_is(uint16_t tool, const char *arguments, const bank_answered_card *answered) {
    return bench_card_text(tool, arguments, answered, "");
}

static bool bench_closing(uint16_t tool, const char *arguments, uint8_t outcome, const char *text) {
    bank_answered_card card;
    bank_answered_requests requests;
    memset(&card, 0, sizeof card);
    memset(&requests, 0, sizeof requests);
    card.outcome = outcome;
    requests.outcome = outcome;
    if (tool < BANK_ASK_TOOL_REQUEST_PAYMENT || tool >= BANK_TOOLS) return bench_card_text(tool, arguments, &card, text);
    return bench_requests_is(tool, arguments, &requests, text);
}

bool bank_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    return bench_closing(tool, arguments, BANK_OUTCOME_BAD_ARGUMENTS, text);
}

bool bank_ask_bench_broken(uint16_t tool, const char *arguments) {
    return bench_closing(tool, arguments, BANK_OUTCOME_BROKEN, internal_failure);
}

bool bench_request_is(const char *arguments, const bank_payreq_request *request, const char *reason) {
    bank_payreq_request fixed = *request;
    if (bank_ask_bench_ask(BANK_ASK_TOOL_REQUEST_PAYMENT, arguments) != EVTEST_OK) return false;
    fixed.call = bank_ask_bench_call(BANK_ASK_TOOL_REQUEST_PAYMENT, (uint32_t)strlen(arguments));
    fixed.reason_len = (uint16_t)strlen(reason);
    return bench_only(BANK_PAYREQ_REQUEST, &fixed, sizeof fixed, reason);
}

bool bench_mark_is(const char *arguments, uint32_t request, int32_t paid_day) {
    bank_payreq_mark_paid paid;
    memset(&paid, 0, sizeof paid);
    if (bank_ask_bench_ask(BANK_ASK_TOOL_MARK_PAID, arguments) != EVTEST_OK) return false;
    paid.call = bank_ask_bench_call(BANK_ASK_TOOL_MARK_PAID, (uint32_t)strlen(arguments));
    paid.request = request;
    paid.paid_day = paid_day;
    return bench_only(BANK_PAYREQ_MARK_PAID, &paid, sizeof paid, "");
}

bool bench_cancel_is(const char *arguments, uint32_t request) {
    bank_payreq_cancel cancel;
    memset(&cancel, 0, sizeof cancel);
    if (bank_ask_bench_ask(BANK_ASK_TOOL_CANCEL_REQUEST, arguments) != EVTEST_OK) return false;
    cancel.call = bank_ask_bench_call(BANK_ASK_TOOL_CANCEL_REQUEST, (uint32_t)strlen(arguments));
    cancel.request = request;
    return bench_only(BANK_PAYREQ_CANCEL, &cancel, sizeof cancel, "");
}
