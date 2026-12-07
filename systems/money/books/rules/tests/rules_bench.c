#include <string.h>

#include "systems/money/books/rules/tests/rules_bench.h"

enum { AREA_BYTES = 65536, STEP_BYTES = 16384, JOURNAL_BYTES = 12582912 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static bankbook_state book_state;
static recon_state matches_state;
static money_ledger_shared_state ledger_state;
static money_invoices_state invoices_state;
static money_bank_state bank_state;
static evtest_kit kit;

static const ev_selector book_selectors[] = {{.name = "books.book", .bytes = sizeof(bankbook_book)}};
static const ev_selector matches_selectors[] = {{.name = "books.matches", .bytes = sizeof(recon_matches)}};
static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};
static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector bank_selectors[] = {{.name = "money.bank", .bytes = sizeof(money_bank_bank)}};

static const ev_module book_standin = {.name = "books.bankbook", .selectors = book_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(bankbook_state)};
static const ev_module matches_standin = {.name = "books.recon", .selectors = matches_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(recon_state)};
static const ev_module ledger_standin = {.name = "money.ledger_shared", .selectors = ledger_selectors,
                                         .selector_count = 1, .state_bytes = sizeof(money_ledger_shared_state)};
static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors,
                                           .selector_count = 1, .state_bytes = sizeof(money_invoices_state)};
static const ev_module bank_standin = {.name = "money.bank", .selectors = bank_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(money_bank_state)};

static const ev_instance instances[] = {
    {.module = &rules_module},
    {.module = &book_standin, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &matches_standin, .state = &matches_state, .state_bytes = sizeof matches_state},
};

static const ev_instance shared[] = {
    {.module = &ledger_standin, .state = &ledger_state, .state_bytes = sizeof ledger_state},
    {.module = &invoices_standin, .state = &invoices_state, .state_bytes = sizeof invoices_state},
    {.module = &bank_standin, .state = &bank_state, .state_bytes = sizeof bank_state},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 3};

static const ev_kind_ref inputs[] = {{BOOKS_SUGGEST, &books_suggest_entry}};

static bool bench_preset(void) {
    if (evtest_kit_preset(&kit, "books.book", rules_world_book(), sizeof(bankbook_book)) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "books.matches", world_matches(), sizeof(recon_matches)) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "money.ledger_shared", world_ledger(), sizeof(money_ledger_shared_ledger)) !=
        EVTEST_OK) {
        return false;
    }
    if (evtest_kit_preset(&kit, "money.invoices", world_invoices(), sizeof(money_invoices_slice)) != EVTEST_OK) {
        return false;
    }
    return evtest_kit_preset(&kit, "money.bank", world_bank(), sizeof(money_bank_bank)) == EVTEST_OK;
}

bool rules_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 3,
                            .module = "books.rules", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = 1};
    if (evtest_kit_open(&kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return bench_preset();
}

evtest_kit *rules_bench_kit(void) {
    return &kit;
}

books_suggest rules_bench_request(const rules_range *range, uint32_t offset) {
    books_suggest request;
    memset(&request, 0, sizeof request);
    request.call.ticket.conn = 41;
    request.call.ticket.person = WORLD_PERSON;
    request.call.ticket.tool = BENCH_TOOL;
    request.call.ticket.caller = CALL_CALLER_PERSON;
    request.call.starts = 3;
    request.call.address.system = BENCH_SYSTEM;
    request.call.address.slot = BENCH_SLOT;
    request.from_day = range->from_day;
    request.to_day = range->to_day;
    request.offset = offset;
    request.account = range->account;
    request.source = range->source;
    request.month_given = 1;
    return request;
}

evtest_rc bench_suggest(const books_suggest *request) {
    evtest_event event = {.kind = BOOKS_SUGGEST, .len = sizeof *request, .payload = request,
                          .time_us = BENCH_TIME_US, .stored = true};
    return evtest_kit_step(&kit, &event);
}

uint32_t rules_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t rules_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return BENCH_NO_KIND;
    return head.kind;
}

books_answered rules_bench_answer(void) {
    books_answered answered;
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t outputs = rules_bench_outputs();
    memset(&answered, 0xFF, sizeof answered);
    if (outputs == 0 || !evtest_output(&kit.bench, outputs - 1u, &head, &payload)) return answered;
    if (head.kind != BOOKS_ANSWERED_MATCH || head.len != sizeof answered) return answered;
    memcpy(&answered, payload, sizeof answered);
    return answered;
}
