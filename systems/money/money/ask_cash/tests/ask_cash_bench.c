#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 4194304,
    SENT_BYTES = CALL_REQUEST_BYTES + CASH_BENCH_TAIL_MAX + 16,
    EXPECTED_BYTES = 8192,
    REPEAT_BYTES = 16384,
    HOUR_SECONDS = 3600,
    MINUTE_SECONDS = 60,
    MICROSECONDS = 1000000
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(ask_cash_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static char repeated[REPEAT_BYTES];
static money_ledger_shared_state ledger_live;
static money_sales_shared_state sales_live;
static money_ledger_shared_ledger ledger_seed;
static money_sales_shared_sales sales_seed;
static evtest_kit kit;
static int64_t now_us;

static const ev_instance shared[] = {
    {.module = &money_ledger_shared_module, .state = &ledger_live, .state_bytes = sizeof ledger_live},
    {.module = &money_sales_shared_module, .state = &sales_live, .state_bytes = sizeof sales_live},
};

static const ev_instance instances[] = {
    {.module = &ask_cash_module},
};

static const ev_subsystem subsystem = {.name = "money", .catalog = &money_catalog, .instances = instances,
                                       .instance_count = 1};

static const char internal_failure[] = "the cash ledger is not available.";

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "money.ask_cash", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = CASH_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool cash_bench_start(void) {
    static bool opened;
    memset(&ledger_seed, 0, sizeof ledger_seed);
    memset(&sales_seed, 0, sizeof sales_seed);
    cash_bench_now(cash_bench_local("2026-12-06", 18, 0));
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

static void clear_ledger_head(money_ledger_shared_ledger *ledger) {
    memset(ledger->entries, 0, CASH_BENCH_HEAD * sizeof ledger->entries[0]);
    memset(ledger->counts, 0, CASH_BENCH_HEAD * sizeof ledger->counts[0]);
    memset(ledger->voids, 0, CASH_BENCH_HEAD * sizeof ledger->voids[0]);
    memset(ledger->order, 0, 2u * CASH_BENCH_HEAD * sizeof ledger->order[0]);
    memset(ledger->entry_text, 0, CASH_BENCH_HEAD * sizeof ledger->entry_text[0]);
    memset(ledger->count_text, 0, CASH_BENCH_HEAD * sizeof ledger->count_text[0]);
    memset(ledger->void_text, 0, CASH_BENCH_HEAD * sizeof ledger->void_text[0]);
    memset(&ledger->n_entries, 0, offsetof(money_ledger_shared_ledger, pool) - offsetof(money_ledger_shared_ledger, n_entries));
    memset(ledger->pool, 0, CASH_BENCH_POOL_HEAD);
}

static void clear_sales_head(money_sales_shared_sales *sales) {
    memset(sales->nights, 0, CASH_BENCH_HEAD * sizeof sales->nights[0]);
    memset(sales->kept, 0, CASH_BENCH_HEAD * sizeof sales->kept[0]);
    memset(&sales->taken_up_to_utc, 0, sizeof *sales - offsetof(money_sales_shared_sales, taken_up_to_utc));
}

bool cash_bench_restart(void) {
    static bool cleared;
    if (!cleared) {
        cleared = cash_bench_start();
        return cleared;
    }
    clear_ledger_head(&ledger_seed);
    clear_sales_head(&sales_seed);
    cash_bench_now(cash_bench_local("2026-12-06", 18, 0));
    return !evtest_kit_spoiled(&kit);
}

evtest_kit *cash_bench_kit(void) {
    return &kit;
}

int32_t cash_bench_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t cash_bench_local(const char *date, int32_t hour, int32_t minute) {
    int32_t second = hour * HOUR_SECONDS + minute * MINUTE_SECONDS;
    return eutime_local_to_utc(cash_bench_day(date), second, CASH_BENCH_UTC_OFFSET);
}

void cash_bench_now(int64_t utc) {
    now_us = utc * MICROSECONDS;
}

int64_t cash_bench_now_us(void) {
    return now_us;
}

money_ledger_shared_ledger *cash_bench_ledger(void) {
    return &ledger_seed;
}

money_sales_shared_sales *cash_bench_sales(void) {
    return &sales_seed;
}

const char *cash_bench_repeat(const char *piece, uint32_t times) {
    size_t length = strlen(piece);
    size_t used = 0;
    for (uint32_t index = 0; index < times && used + length < sizeof repeated; index++) {
        memcpy(repeated + used, piece, length);
        used += length;
    }
    repeated[used] = '\0';
    return repeated;
}

call_request cash_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x1112131415161718u, .address = {.system = 2, .slot = 3}, .args_bytes = args_bytes};
    return call;
}

static bool preset(void) {
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    if (evtest_kit_preset(&kit, "money.ledger_shared", &ledger_seed, sizeof ledger_seed) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "money.sales_shared", &sales_seed, sizeof sales_seed) == EVTEST_OK;
}

evtest_rc cash_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = MONEY_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = now_us, .stored = stored};
    if (tail_bytes > CASH_BENCH_TAIL_MAX) return EVTEST_ARG;
    if (!preset()) return EVTEST_MEMORY;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc cash_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = cash_bench_call(tool, length);
    return cash_bench_send(&call, arguments, length, false);
}

uint32_t cash_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool cash_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *kind = head.kind;
    *bytes = head.len;
    return true;
}

static uint32_t line_length(const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    if (length > 0 && text[length - 1u] == '\n') length--;
    return (uint32_t)length;
}

typedef struct expectation {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const char *first;
    const char *second;
} expectation;

static bool only_output(const expectation *wanted) {
    uint32_t first_bytes = line_length(wanted->first);
    uint32_t second_bytes = line_length(wanted->second);
    uint32_t fixed_bytes = wanted->fixed_bytes;
    evtest_expect want = {.kind = wanted->kind, .len = fixed_bytes + first_bytes + second_bytes, .payload = expected};
    if (want.len > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, wanted->fixed, fixed_bytes);
    if (first_bytes > 0) memcpy(expected + fixed_bytes, wanted->first, first_bytes);
    if (second_bytes > 0) memcpy(expected + fixed_bytes + first_bytes, wanted->second, second_bytes);
    return evtest_only_output(&kit.bench, &want);
}

static bool books_is(uint16_t tool, const char *arguments, const money_answered_cash_books *answered, const char *text) {
    money_answered_cash_books fixed = *answered;
    fixed.call = cash_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)line_length(text);
    if (cash_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return only_output(&(expectation){MONEY_ANSWERED_CASH_BOOKS, &fixed, sizeof fixed, text, NULL});
}

static bool write_is(uint16_t tool, const char *arguments, const money_answered_cash_write *answered, const char *text) {
    money_answered_cash_write fixed = *answered;
    fixed.call = cash_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)line_length(text);
    if (cash_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return only_output(&(expectation){MONEY_ANSWERED_CASH_WRITE, &fixed, sizeof fixed, text, NULL});
}

bool cash_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    money_answered_cash_books books = {.outcome = MONEY_BOOKS_BAD_ARGUMENTS};
    money_answered_cash_write write = {.outcome = MONEY_WRITE_BAD_ARGUMENTS};
    if (tool >= ASK_CASH_FIRST_WRITE) return write_is(tool, arguments, &write, text);
    return books_is(tool, arguments, &books, text);
}

bool cash_bench_broken(uint16_t tool, const char *arguments) {
    money_answered_cash_books books = {.outcome = MONEY_BOOKS_BROKEN};
    money_answered_cash_write write = {.outcome = MONEY_WRITE_BROKEN};
    if (tool >= ASK_CASH_FIRST_WRITE) return write_is(tool, arguments, &write, internal_failure);
    return books_is(tool, arguments, &books, internal_failure);
}

bool cash_bench_read_is(uint16_t tool, const char *arguments, const money_answered_cash_books *answered) {
    money_answered_cash_books fixed = *answered;
    fixed.outcome = MONEY_BOOKS_READ;
    return books_is(tool, arguments, &fixed, "");
}

bool cash_bench_not_booked(const char *arguments, const money_answered_cash_write *answered, const char *text) {
    money_answered_cash_write fixed = *answered;
    fixed.outcome = MONEY_WRITE_NOT_BOOKED;
    return write_is(MONEY_TOOL_BOOK_TILL_CASH, arguments, &fixed, text);
}

cash_bench_added cash_bench_entry_of(int32_t night, uint8_t direction, int32_t amount_cents) {
    uint8_t kind = direction == LEDGER_SHARED_OUT ? LEDGER_SHARED_KIND_EXPENSE : LEDGER_SHARED_KIND_INCOME;
    cash_bench_added added = {.request = {.night = night, .amount_cents = amount_cents, .direction = direction,
                                          .kind = kind, .category = LEDGER_SHARED_CATEGORY_OPERATIONS}};
    return added;
}

bool cash_bench_adds(uint16_t tool, const char *arguments, const cash_bench_added *added) {
    money_ledger_add fixed = added->request;
    fixed.call = cash_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.counterparty_bytes = (uint16_t)line_length(added->counterparty);
    fixed.note_bytes = (uint16_t)line_length(added->note);
    if (cash_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return only_output(&(expectation){MONEY_LEDGER_ADD, &fixed, sizeof fixed, added->counterparty, added->note});
}

bool cash_bench_voids(const char *arguments, const money_ledger_void *request, const char *reason) {
    money_ledger_void fixed = *request;
    fixed.call = cash_bench_call(MONEY_TOOL_VOID_CASH_ENTRY, (uint32_t)strlen(arguments));
    fixed.reason_bytes = (uint8_t)line_length(reason);
    if (cash_bench_ask(MONEY_TOOL_VOID_CASH_ENTRY, arguments) != EVTEST_OK) return false;
    return only_output(&(expectation){MONEY_LEDGER_VOID, &fixed, sizeof fixed, reason, NULL});
}

bool cash_bench_counts(const char *arguments, const money_ledger_count *request, const char *note) {
    money_ledger_count fixed = *request;
    fixed.call = cash_bench_call(MONEY_TOOL_RECORD_CASH_COUNT, (uint32_t)strlen(arguments));
    fixed.note_bytes = (uint16_t)line_length(note);
    if (cash_bench_ask(MONEY_TOOL_RECORD_CASH_COUNT, arguments) != EVTEST_OK) return false;
    return only_output(&(expectation){MONEY_LEDGER_COUNT, &fixed, sizeof fixed, note, NULL});
}
