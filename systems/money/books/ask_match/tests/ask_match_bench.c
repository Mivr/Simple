#include "systems/money/books/ask_match/tests/ask_match_bench.h"

#include <stddef.h>
#include <string.h>

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 12582912,
    SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16,
    EXPECTED_BYTES = 8192
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(ask_match_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static bankbook_state book_live;
static recon_state matches_live;
static money_ledger_shared_state ledger_live;
static money_invoices_state invoices_live;
static money_bank_state bank_live;
static money_venue_state venue_live;
static bankbook_book book_image;
static recon_matches matches_image;
static money_ledger_shared_ledger ledger_image;
static money_invoices_slice invoices_image;
static money_bank_bank bank_image;
static money_venue_venue venue_image;
static evtest_kit kit;
static bool images_dirty = true;
static int64_t ask_time_us = ASK_BENCH_TIME_US;

static const ev_selector book_selectors[] = {{.name = "books.book", .bytes = sizeof(bankbook_book)}};
static const ev_selector matches_selectors[] = {{.name = "books.matches", .bytes = sizeof(recon_matches)}};
static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};
static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector bank_selectors[] = {{.name = "money.bank", .bytes = sizeof(money_bank_bank)}};
static const ev_selector venue_selectors[] = {{.name = "money.venue", .bytes = sizeof(money_venue_venue)}};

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
static const ev_module venue_standin = {.name = "money.venue", .selectors = venue_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_venue_state)};

static const ev_instance instances[] = {
    {.module = &ask_match_module},
    {.module = &book_standin, .state = &book_live, .state_bytes = sizeof book_live},
    {.module = &matches_standin, .state = &matches_live, .state_bytes = sizeof matches_live},
};

static const ev_instance shared[] = {
    {.module = &ledger_standin, .state = &ledger_live, .state_bytes = sizeof ledger_live},
    {.module = &invoices_standin, .state = &invoices_live, .state_bytes = sizeof invoices_live},
    {.module = &bank_standin, .state = &bank_live, .state_bytes = sizeof bank_live},
    {.module = &venue_standin, .state = &venue_live, .state_bytes = sizeof venue_live},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 3};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 4,
                            .module = "books.ask_match", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = ASK_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool ask_match_ask_bench_start(void) {
    static bool opened;
    memset(&book_image, 0, sizeof book_image);
    memset(&matches_image, 0, sizeof matches_image);
    memset(&ledger_image, 0, sizeof ledger_image);
    memset(&invoices_image, 0, sizeof invoices_image);
    memset(&bank_image, 0, sizeof bank_image);
    memset(&venue_image, 0, sizeof venue_image);
    images_dirty = true;
    ask_time_us = ASK_BENCH_TIME_US;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *ask_match_ask_bench_kit(void) {
    return &kit;
}

ask_bench_images ask_match_ask_bench_world(void) {
    ask_bench_images images = {&book_image, &matches_image, &ledger_image, &invoices_image, &bank_image, &venue_image};
    images_dirty = true;
    return images;
}

void ask_bench_account(uint8_t account, const char *label) {
    books_bankbook_account_set *held = &book_image.accounts[account - 1u];
    size_t length = strlen(label);
    memset(held, 0, sizeof *held);
    held->account = account;
    held->kind = BOOKS_ACCOUNT_BANK;
    held->label_len = (uint8_t)length;
    memcpy(held->label, label, length);
    if (book_image.n_accounts < account) book_image.n_accounts = account;
    images_dirty = true;
}

void ask_bench_counts(uint32_t lines, uint32_t statements, uint32_t entries, uint32_t invoices) {
    book_image.n_lines = lines;
    book_image.n_statements = statements;
    ledger_image.n_entries = entries;
    invoices_image.n_records = invoices;
    images_dirty = true;
}

void ask_bench_requests(uint32_t requests, uint32_t matches) {
    bank_image.n_requests = requests;
    matches_image.n_matches = matches;
    images_dirty = true;
}

void ask_bench_person(uint32_t person, const char *email, bool active) {
    money_venue_person *held = &venue_image.people.person[person - 1u];
    size_t length = strlen(email);
    memset(held, 0, sizeof *held);
    held->number = person;
    held->active = active ? 1u : 0u;
    memcpy(held->email, email, length < sizeof held->email ? length : sizeof held->email);
    if (venue_image.people.n_people < person) venue_image.people.n_people = person;
    images_dirty = true;
}

void ask_bench_link(uint32_t invoice, uint32_t request) {
    invoices_image.records[invoice - 1u].paid_by = INVOICES_PAID_BY_REQUEST;
    invoices_image.records[invoice - 1u].paid_ref = request;
    images_dirty = true;
}

call_request ask_match_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x1112131415161718u, .address = {.system = ASK_BENCH_SYSTEM, .slot = ASK_BENCH_SLOT},
                         .args_bytes = args_bytes};
    return call;
}

void ask_match_ask_bench_time(int64_t time_us) {
    ask_time_us = time_us;
}

static bool preset_one(const char *selector, const void *image, uint32_t bytes) {
    return evtest_kit_preset(&kit, selector, image, bytes) == EVTEST_OK;
}

static bool preset(void) {
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    if (!images_dirty) return true;
    if (!preset_one("books.book", &book_image, sizeof book_image)) return false;
    if (!preset_one("books.matches", &matches_image, sizeof matches_image)) return false;
    if (!preset_one("money.ledger_shared", &ledger_image, sizeof ledger_image)) return false;
    if (!preset_one("money.invoices", &invoices_image, sizeof invoices_image)) return false;
    if (!preset_one("money.bank", &bank_image, sizeof bank_image)) return false;
    if (!preset_one("money.venue", &venue_image, sizeof venue_image)) return false;
    images_dirty = false;
    return true;
}

evtest_rc ask_match_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = BOOKS_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = ask_time_us};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    if (!preset()) return EVTEST_MEMORY;
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc ask_match_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = ask_match_ask_bench_call(tool, length);
    return ask_match_ask_bench_send(&call, arguments, length);
}

uint32_t ask_match_ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool ask_match_ask_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *kind = head.kind;
    *bytes = head.len;
    return true;
}

bool ask_bench_only(uint16_t kind, const ask_bench_record *record) {
    evtest_expect want = {.kind = kind, .len = record->fixed_bytes + record->tail_bytes, .payload = expected};
    if (record->fixed_bytes + record->tail_bytes > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, record->fixed, record->fixed_bytes);
    if (record->tail_bytes > 0u) memcpy(expected + record->fixed_bytes, record->tail, record->tail_bytes);
    return evtest_only_output(&kit.bench, &want);
}
