#include "systems/money/bank/view_card/tests/view_card_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/foreign/money_foreign.h"

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 4194304,
    SENT_BYTES = sizeof(bank_answered_card) + CARD_TEXT_BYTES + 16,
    REPEAT_BYTES = 32768,
    SHARED_COUNT = 3,
    HOUR_SECONDS = 3600,
    MINUTE_SECONDS = 60,
    MICROSECONDS = 1000000
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(view_card_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static char repeated[REPEAT_BYTES];
static money_bank_state bank_live;
static money_sales_shared_state sales_live;
static wallet_state wallet_live;
static evtest_kit kit;
static bool opened;
static int64_t now_utc;
static size_t rendered_length;

static const ev_selector bank_selectors[] = {{.name = "money.bank", .bytes = sizeof(money_bank_bank)}};
static const ev_selector sales_selectors[] = {{.name = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)}};
static const ev_selector wallet_selectors[] = {{.name = "bank.wallet", .bytes = sizeof(wallet_book)}};

static const ev_module bank_standin = {.name = "money.bank", .selectors = bank_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(money_bank_state)};
static const ev_module sales_standin = {.name = "money.sales_shared", .selectors = sales_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_sales_shared_state)};
static const ev_module wallet_standin = {.name = "bank.wallet", .selectors = wallet_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(wallet_state)};

static const ev_instance shared[2] = {
    {.module = &bank_standin, .state = &bank_live, .state_bytes = sizeof bank_live},
    {.module = &sales_standin, .state = &sales_live, .state_bytes = sizeof sales_live},
};

static const ev_instance instances[] = {
    {.module = &view_card_module},
    {.module = &wallet_standin, .state = &wallet_live, .state_bytes = sizeof wallet_live},
};

static const ev_subsystem subsystem = {.name = "bank", .catalog = &bank_catalog, .instances = instances, .instance_count = 2};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .foreign = &money_foreign, .shared = shared,
                            .shared_count = 2, .module = "bank.view_card", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = CARD_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static uint32_t clamped(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static void clear_bank(money_bank_bank *bank) {
    memset(bank->night, 0, clamped(bank->n_nights, MONEY_BANK_NIGHTS_CAP) * sizeof bank->night[0]);
    memset(bank->kept, 0, clamped(bank->n_kept, MONEY_BANK_KEPT_CAP) * sizeof bank->kept[0]);
    memset(bank->request, 0, clamped(bank->n_requests, MONEY_BANK_REQUESTS_CAP) * sizeof bank->request[0]);
    memset(&bank->taken_up_to_utc, 0, sizeof *bank - offsetof(money_bank_bank, taken_up_to_utc));
}

static void clear_sales(money_sales_shared_sales *sales) {
    memset(sales->nights, 0, clamped(sales->n_nights, MONEY_SALES_SHARED_NIGHTS_CAP) * sizeof sales->nights[0]);
    memset(sales->kept, 0, clamped(sales->n_kept, MONEY_SALES_SHARED_KEPT_CAP) * sizeof sales->kept[0]);
    memset(&sales->taken_up_to_utc, 0, sizeof *sales - offsetof(money_sales_shared_sales, taken_up_to_utc));
}

static void clear_wallet(wallet_book *book) {
    memset(book->wallets, 0, sizeof book->wallets);
    memset(book->payees, 0, clamped(book->n_payees, WALLET_PAYEES_CAP) * sizeof book->payees[0]);
    memset(book->txns, 0, clamped(book->n_txns, WALLET_TXNS_CAP) * sizeof book->txns[0]);
    memset(&book->newest_txn_utc, 0, sizeof *book - offsetof(wallet_book, newest_txn_utc));
}

bool card_open(void) {
    static bool first = true;
    if (first) {
        memset(&bank_live, 0, sizeof bank_live);
        memset(&sales_live, 0, sizeof sales_live);
        memset(&wallet_live, 0, sizeof wallet_live);
        first = false;
    }
    clear_bank(&bank_live.bank);
    clear_sales(&sales_live.sales);
    clear_wallet(&wallet_live.book);
    now_utc = card_local("2026-11-30", 14, 30);
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *card_kit(void) {
    return &kit;
}

money_bank_bank *card_bank(void) {
    return &bank_live.bank;
}

money_sales_shared_sales *card_sales(void) {
    return &sales_live.sales;
}

wallet_book *card_wallet(void) {
    return &wallet_live.book;
}

void card_set_now(int64_t utc) {
    now_utc = utc;
}

int64_t card_now(void) {
    return now_utc;
}

int32_t card_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t card_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(card_day(date), hour * HOUR_SECONDS + minute * MINUTE_SECONDS, CARD_UTC_OFFSET);
}

const char *card_repeat(const char *piece, uint32_t times) {
    size_t length = strlen(piece);
    size_t used = 0;
    for (uint32_t index = 0; index < times && used + length < sizeof repeated; index++) {
        memcpy(repeated + used, piece, length);
        used += length;
    }
    repeated[used] = '\0';
    return repeated;
}

const char *card_line(const char *text, size_t index) {
    static char line[CARD_TEXT_BYTES];
    const char *cursor = text;
    size_t length;
    for (size_t skipped = 0; skipped < index && cursor != NULL; skipped++) {
        cursor = strchr(cursor, '\n');
        if (cursor != NULL) cursor++;
    }
    if (cursor == NULL) return "";
    length = strcspn(cursor, "\n");
    if (length >= sizeof line) length = sizeof line - 1u;
    memcpy(line, cursor, length);
    line[length] = 0;
    return line;
}

size_t card_lines(const char *text) {
    size_t count = 0;
    for (const char *cursor = text; *cursor != '\0'; cursor++) {
        if (*cursor == '\n') count++;
    }
    return count;
}

bank_answered_card card_answered(uint16_t tool) {
    bank_answered_card answered = {
        .call = {.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool, .caller = CALL_CALLER_PERSON},
                 .starts = 0x1112131415161718u, .address = {.system = CARD_SYSTEM, .slot = 3}},
        .outcome = BANK_OUTCOME_READ};
    return answered;
}

bank_answered_card card_night(const char *date) {
    bank_answered_card answered = card_answered(VIEW_CARD_TOOL_CARD_INCOME);
    answered.night = card_day(date);
    return answered;
}

bank_answered_card card_range(const char *from, const char *until) {
    bank_answered_card answered = card_answered(VIEW_CARD_TOOL_CARD_INCOME);
    answered.from_day = card_day(from);
    answered.to_day = card_day(until);
    return answered;
}

bank_answered_card card_wallet_query(bool archived, const char *from, const char *until) {
    bank_answered_card answered = card_answered(VIEW_CARD_TOOL_WALLET);
    answered.include_archived = archived ? 1u : 0u;
    answered.from_day = from != NULL ? card_day(from) : BANK_DAY_MIN;
    answered.to_day = until != NULL ? card_day(until) : card_day("2026-11-30");
    if (from != NULL) answered.dates_given |= BANK_DATES_FROM;
    if (until != NULL) answered.dates_given |= BANK_DATES_TO;
    return answered;
}

static evtest_rc card_publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = evtest_kit_preset(&kit, "money.bank", &bank_live.bank, sizeof bank_live.bank);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.sales_shared", &sales_live.sales, sizeof sales_live.sales);
    if (result != EVTEST_OK) return result;
    return evtest_kit_preset(&kit, "bank.wallet", &wallet_live.book, sizeof wallet_live.book);
}

evtest_rc card_deliver(const bank_answered_card *answered, const char *tail, bool stored) {
    uint32_t length = (uint32_t)strlen(tail);
    bank_answered_card fixed = *answered;
    evtest_event event = {.kind = BANK_ANSWERED_CARD, .len = (uint32_t)sizeof fixed + length, .payload = sent,
                          .time_us = now_utc * MICROSECONDS, .stored = stored};
    evtest_rc result = card_publish();
    if (result != EVTEST_OK) return result;
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

bool card_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x2233445566778899u || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    rendered_length = text->len;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool card_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != BANK_CALL_REPLY) return false;
    return card_render_payload(payload, head.len, text, is_error);
}

size_t card_text_length(void) {
    return rendered_length;
}

bool card_has_bytes(const void *needle, size_t length) {
    if (length == 0 || length > rendered_length) return false;
    for (size_t start = 0; start + length <= rendered_length; start++) {
        if (memcmp(rendered + start, needle, length) == 0) return true;
    }
    return false;
}

const char *card_text(const bank_answered_card *answered, bool *is_error) {
    core_str_t text;
    if (card_deliver(answered, "", false) != EVTEST_OK || !card_rendered(&text, is_error)) return "(no reply)";
    return rendered;
}

bool card_says(const bank_answered_card *answered, const char *expected) {
    bool is_error = true;
    const char *text = card_text(answered, &is_error);
    return !is_error && strcmp(text, expected) == 0;
}

bool card_refuses(const bank_answered_card *answered, const char *tail, const char *expected) {
    bank_answered_card fixed = *answered;
    core_str_t text;
    bool is_error = false;
    fixed.outcome = BANK_OUTCOME_BAD_ARGUMENTS;
    if (card_deliver(&fixed, tail, false) != EVTEST_OK || !card_rendered(&text, &is_error)) return false;
    return is_error && strcmp(rendered, expected) == 0;
}

bool card_broken_reply(const bank_answered_card *answered, const char *tail, bool stored) {
    core_str_t text;
    bool is_error = false;
    if (card_deliver(answered, tail, stored) != EVTEST_OK || !card_rendered(&text, &is_error)) return false;
    return is_error && strcmp(rendered, "the bank tools are not available.\n") == 0;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    card_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    card_book *book = out->host;
    book->commits++;
}

static bool direct_without_scratch;

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_without_scratch ? 0 : (uint32_t)sizeof scratch;
    return direct_without_scratch ? NULL : scratch;
}

void card_direct_run(const bank_answered_card *answered, const card_direct *given, card_book *book) {
    const ev_view_read reads[SHARED_COUNT] = {
        {.state = given->without_bank ? NULL : &bank_live.bank, .bytes = sizeof bank_live.bank},
        {.state = given->without_sales ? NULL : &sales_live.sales, .bytes = sizeof sales_live.sales},
        {.state = given->without_wallet ? NULL : &wallet_live.book, .bytes = sizeof wallet_live.book}};
    ev_view view = {.tail = (const unsigned char *)given->tail, .tail_bytes = given->tail_bytes, .reads = reads,
                    .read_count = SHARED_COUNT};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[sizeof(bank_answered_card)];
    ev_head head = {.len = (uint32_t)sizeof payload + given->tail_bytes, .kind = BANK_ANSWERED_CARD, .seq = 1,
                    .time_us = given->time_us};
    memcpy(payload, answered, sizeof payload);
    memset(book, 0, sizeof *book);
    direct_without_scratch = given->without_scratch;
    view_card_module.handlers[0].handle(&view, &head, payload, &out);
}
