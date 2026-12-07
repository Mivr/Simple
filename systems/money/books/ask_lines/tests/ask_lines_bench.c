#include "systems/money/books/ask_lines/tests/ask_lines_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 12582912,
    STEP_BYTES = 65536,
    SENT_BYTES = CALL_REQUEST_BYTES + BENCH_TAIL_MAX + 16,
    EXPECTED_BYTES = 20480
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(ask_lines_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static bankbook_state book_live;
static money_invoices_state invoices_live;
static bankbook_book book_image;
static money_invoices_slice invoices_image;
static evtest_kit kit;
static bool images_dirty = true;

static const ev_selector book_selectors[] = {{.name = "books.book", .bytes = sizeof(bankbook_book)}};
static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};

static const ev_module book_standin = {.name = "books.bankbook", .selectors = book_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(bankbook_state)};
static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors,
                                           .selector_count = 1, .state_bytes = sizeof(money_invoices_state)};

static const ev_instance instances[] = {
    {.module = &ask_lines_module},
    {.module = &book_standin, .state = &book_live, .state_bytes = sizeof book_live},
};

static const ev_instance shared[] = {
    {.module = &invoices_standin, .state = &invoices_live, .state_bytes = sizeof invoices_live},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 2};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "books.ask_lines", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool ask_lines_bench_start(void) {
    static bool opened;
    memset(&book_image, 0, sizeof book_image);
    memset(&invoices_image, 0, sizeof invoices_image);
    images_dirty = true;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *ask_lines_bench_kit(void) {
    return &kit;
}

bankbook_book *ask_lines_bench_book(void) {
    images_dirty = true;
    return &book_image;
}

money_invoices_slice *ask_lines_bench_invoices(void) {
    images_dirty = true;
    return &invoices_image;
}

bankbook_book *bench_book_aside(void) {
    return &book_image;
}

money_invoices_slice *bench_invoices_aside(void) {
    return &invoices_image;
}

int32_t ask_lines_bench_day(const char *text) {
    int32_t day = 0;
    if (text == NULL || !eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

uint8_t ask_lines_bench_account(const bench_account_seed *seed) {
    bankbook_book *book = ask_lines_bench_book();
    books_bankbook_account_set *held = NULL;
    size_t label = strlen(seed->label), iban = seed->iban == NULL ? 0 : strlen(seed->iban);
    if (book->n_accounts >= BOOKS_ACCOUNTS_MAX || label > BOOKS_LABEL_MAX || iban > BOOKS_IBAN_MAX) return 0;
    held = &book->accounts[book->n_accounts];
    memset(held, 0, sizeof *held);
    held->account = (uint8_t)(book->n_accounts + 1u);
    held->kind = seed->kind;
    held->currency = seed->currency;
    held->opened_day = seed->opened_day;
    held->label_len = (uint8_t)label;
    memcpy(held->label, seed->label, label);
    held->iban_len = (uint8_t)iban;
    if (iban > 0) memcpy(held->iban, seed->iban, iban);
    book->n_accounts++;
    return held->account;
}

uint16_t ask_lines_bench_statement(uint8_t account, const char *from, const char *until) {
    bankbook_book *book = ask_lines_bench_book();
    books_bankbook_statement_set *held = NULL;
    if (book->n_statements >= BOOKS_STATEMENTS_MAX) return 0;
    held = &book->statements[book->n_statements];
    memset(held, 0, sizeof *held);
    held->statement = (uint16_t)(book->n_statements + 1u);
    held->account = account;
    held->source = BOOKS_STATEMENT_TYPED;
    held->from_day = ask_lines_bench_day(from);
    held->to_day = ask_lines_bench_day(until);
    book->n_statements++;
    return held->statement;
}

void ask_lines_bench_files(uint32_t count) {
    ask_lines_bench_invoices()->n_records = count;
}

call_request ask_lines_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x1112131415161718u, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT},
                         .args_bytes = args_bytes};
    return call;
}

static bool preset(void) {
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    if (!images_dirty) return true;
    if (evtest_kit_preset(&kit, "books.book", &book_image, sizeof book_image) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "money.invoices", &invoices_image, sizeof invoices_image) != EVTEST_OK) return false;
    images_dirty = false;
    return true;
}

evtest_rc ask_lines_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, int64_t time_us) {
    evtest_event event = {.kind = BOOKS_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = time_us, .stored = false};
    if (tail_bytes > BENCH_TAIL_MAX) return EVTEST_ARG;
    if (!preset()) return EVTEST_MEMORY;
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc ask_lines_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = ask_lines_bench_call(tool, length);
    return ask_lines_bench_send(&call, arguments, length, BENCH_TIME_US);
}

uint32_t ask_lines_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool ask_lines_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *kind = head.kind;
    *bytes = head.len;
    return true;
}

static uint32_t text_length(const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    if (length > 0 && text[length - 1u] == '\n') length--;
    return (uint32_t)length;
}

bool bench_only(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    uint32_t length = text_length(tail);
    evtest_expect want = {.kind = kind, .payload = expected, .len = fixed_bytes + length};
    if (fixed_bytes + length > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, fixed, fixed_bytes);
    if (length > 0) memcpy(expected + fixed_bytes, tail, length);
    return evtest_only_output(&kit.bench, &want);
}

bool ask_lines_bench_answered(uint16_t tool, const char *arguments, const books_answered *answered, const char *text) {
    books_answered fixed = *answered;
    fixed.call = ask_lines_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)text_length(text);
    if (ask_lines_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return bench_only(BOOKS_ANSWERED_LINES, &fixed, sizeof fixed, text);
}

bool ask_lines_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_BAD_ARGUMENTS};
    return ask_lines_bench_answered(tool, arguments, &answered, text);
}

bool ask_lines_bench_broken(uint16_t tool, const char *arguments) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_BROKEN};
    return ask_lines_bench_answered(tool, arguments, &answered, "the bank books are not available.");
}
