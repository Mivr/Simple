#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/foreign/money_foreign.h"

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 16777216,
    SENT_BYTES = sizeof(bank_answered_requests) + RQB_TEXT_BYTES + 16,
    SHARED_COUNT = 3,
    READ_COUNT = 5,
    HOUR_SECONDS = 3600,
    MINUTE_SECONDS = 60,
    MICROSECONDS = 1000000
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(view_requests_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static money_bank_state bank_live;
static money_invoices_state invoices_live;
static money_venue_state venue_live;
static wallet_state wallet_live;
static payreq_reasons reasons_live;
static evtest_kit kit;
static bool opened;
static int64_t now_utc;
static size_t rendered_length;

static const ev_selector bank_selectors[] = {{.name = "money.bank", .bytes = sizeof(money_bank_bank)}};
static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector venue_selectors[] = {{.name = "money.venue", .bytes = sizeof(money_venue_venue)}};
static const ev_selector wallet_selectors[] = {{.name = "bank.wallet", .bytes = sizeof(wallet_book)}};
static const ev_selector reasons_selectors[] = {{.name = "bank.payreq_reasons", .bytes = sizeof(payreq_reasons)}};

static const ev_module bank_standin = {.name = "money.bank", .selectors = bank_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(money_bank_state)};
static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors, .selector_count = 1,
                                           .state_bytes = sizeof(money_invoices_state)};
static const ev_module venue_standin = {.name = "money.venue", .selectors = venue_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_venue_state)};
static const ev_module wallet_standin = {.name = "bank.wallet", .selectors = wallet_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(wallet_state)};
static const ev_module reasons_standin = {.name = "bank.reasons", .selectors = reasons_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(payreq_reasons)};

static const ev_instance shared[SHARED_COUNT] = {
    {.module = &bank_standin, .state = &bank_live, .state_bytes = sizeof bank_live},
    {.module = &invoices_standin, .state = &invoices_live, .state_bytes = sizeof invoices_live},
    {.module = &venue_standin, .state = &venue_live, .state_bytes = sizeof venue_live},
};

static const ev_instance instances[] = {
    {.module = &view_requests_module},
    {.module = &wallet_standin, .state = &wallet_live, .state_bytes = sizeof wallet_live},
    {.module = &reasons_standin, .state = &reasons_live, .state_bytes = sizeof reasons_live},
};

static const ev_subsystem subsystem = {.name = "bank", .catalog = &bank_catalog, .instances = instances, .instance_count = 3};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .foreign = &money_foreign, .shared = shared,
                            .shared_count = SHARED_COUNT, .module = "bank.view_requests", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = RQB_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static uint32_t clamped(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static void clear_bank(money_bank_bank *bank) {
    memset(bank->request, 0, clamped(bank->n_requests, MONEY_BANK_REQUESTS_CAP) * sizeof bank->request[0]);
    memset(bank->reasons, 0, clamped(bank->reasons_used, MONEY_BANK_REASON_POOL_BYTES));
    memset(&bank->taken_up_to_utc, 0, sizeof *bank - offsetof(money_bank_bank, taken_up_to_utc));
}

static void clear_invoices(money_invoices_slice *slice) {
    memset(slice->records, 0, clamped(slice->n_records, MONEY_INVOICES_CAP) * sizeof slice->records[0]);
    memset(&slice->n_records, 0, offsetof(money_invoices_slice, pool) - offsetof(money_invoices_slice, n_records));
}

static void clear_wallet(wallet_book *book) {
    memset(book->payees, 0, clamped(book->n_payees, WALLET_PAYEES_CAP) * sizeof book->payees[0]);
    memset(book->wallets, 0, sizeof book->wallets);
    memset(&book->newest_txn_utc, 0, sizeof *book - offsetof(wallet_book, newest_txn_utc));
    book->n_txns = 0;
}

bool rqb_open(void) {
    static bool first = true;
    if (first) {
        memset(&bank_live, 0, sizeof bank_live);
        memset(&invoices_live, 0, sizeof invoices_live);
        memset(&venue_live, 0, sizeof venue_live);
        memset(&wallet_live, 0, sizeof wallet_live);
        first = false;
    }
    clear_bank(&bank_live.bank);
    clear_invoices(&invoices_live.invoices);
    memset(&venue_live, 0, sizeof venue_live);
    clear_wallet(&wallet_live.book);
    memset(&reasons_live, 0, sizeof reasons_live);
    now_utc = rqb_local("2026-11-30", 14, 30);
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *rqb_kit(void) {
    return &kit;
}

money_bank_bank *rqb_bank(void) {
    return &bank_live.bank;
}

money_invoices_slice *rqb_invoices(void) {
    return &invoices_live.invoices;
}

money_venue_venue *rqb_venue(void) {
    return &venue_live.venue;
}

wallet_book *rqb_wallet(void) {
    return &wallet_live.book;
}

payreq_reasons *rqb_reasons(void) {
    return &reasons_live;
}

void rqb_set_now(int64_t utc) {
    now_utc = utc;
}

int64_t rqb_now(void) {
    return now_utc;
}

int32_t rqb_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t rqb_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(rqb_day(date), hour * HOUR_SECONDS + minute * MINUTE_SECONDS, RQB_UTC_OFFSET);
}

const char *rqb_line(const char *text, size_t index) {
    static char line[RQB_TEXT_BYTES];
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

size_t rqb_lines(const char *text) {
    size_t count = 0;
    for (const char *cursor = text; *cursor != '\0'; cursor++) {
        if (*cursor == '\n') count++;
    }
    return count;
}

bank_answered_requests rqb_answered(uint16_t tool, uint8_t outcome) {
    bank_answered_requests answered = {
        .call = {.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool, .caller = CALL_CALLER_PERSON},
                 .starts = 0x1112131415161718u, .address = {.system = RQB_SYSTEM, .slot = 3}},
        .outcome = outcome};
    return answered;
}

bank_answered_requests rqb_list(const char *status, uint32_t request, uint32_t offset) {
    static const char *const names[] = {"all", "open", "paid", "cancelled"};
    bank_answered_requests answered = rqb_answered(VIEW_REQUESTS_TOOL_LIST, BANK_OUTCOME_READ);
    answered.status = BANK_LIST_OPEN;
    for (uint8_t index = 0; index < 4; index++) {
        if (strcmp(status, names[index]) == 0) answered.status = index;
    }
    answered.request = request;
    answered.offset = offset;
    return answered;
}

bank_answered_requests rqb_done(uint16_t tool, uint32_t request) {
    bank_answered_requests answered = rqb_answered(tool, BANK_OUTCOME_DONE);
    answered.request = request;
    answered.paid_day = tool == VIEW_REQUESTS_TOOL_MARK_PAID ? rqb_day("2026-11-30") : 0;
    return answered;
}

bank_answered_requests rqb_refused(uint16_t tool, uint8_t refusal) {
    bank_answered_requests answered = rqb_answered(tool, BANK_OUTCOME_REFUSED);
    answered.refusal = refusal;
    return answered;
}

static evtest_rc rqb_publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = evtest_kit_preset(&kit, "money.bank", &bank_live.bank, sizeof bank_live.bank);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.invoices", &invoices_live.invoices, sizeof invoices_live.invoices);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.venue", &venue_live.venue, sizeof venue_live.venue);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "bank.wallet", &wallet_live.book, sizeof wallet_live.book);
    if (result != EVTEST_OK) return result;
    return evtest_kit_preset(&kit, "bank.payreq_reasons", &reasons_live, sizeof reasons_live);
}

evtest_rc rqb_deliver(const bank_answered_requests *answered, const char *tail, bool stored) {
    uint32_t length = (uint32_t)strlen(tail);
    bank_answered_requests fixed = *answered;
    evtest_event event = {.kind = BANK_ANSWERED_REQUESTS, .len = (uint32_t)sizeof fixed + length, .payload = sent,
                          .time_us = now_utc * MICROSECONDS, .stored = stored};
    evtest_rc result = rqb_publish();
    if (result != EVTEST_OK) return result;
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

bool rqb_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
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

bool rqb_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != BANK_CALL_REPLY) return false;
    return rqb_render_payload(payload, head.len, text, is_error);
}

size_t rqb_text_length(void) {
    return rendered_length;
}

const char *rqb_text(const bank_answered_requests *answered, const char *tail, bool *is_error) {
    core_str_t text;
    if (rqb_deliver(answered, tail, false) != EVTEST_OK || !rqb_rendered(&text, is_error)) return "(no reply)";
    return rendered;
}

bool rqb_says(const bank_answered_requests *answered, const char *tail, const char *expected) {
    bool is_error = true;
    const char *text = rqb_text(answered, tail, &is_error);
    return !is_error && strcmp(text, expected) == 0;
}

bool rqb_errors(const bank_answered_requests *answered, const char *tail, const char *expected) {
    bool is_error = false;
    const char *text = rqb_text(answered, tail, &is_error);
    return is_error && strcmp(text, expected) == 0;
}

bool rqb_broken_reply(const bank_answered_requests *answered, const char *tail, bool stored) {
    core_str_t text;
    bool is_error = false;
    if (rqb_deliver(answered, tail, stored) != EVTEST_OK || !rqb_rendered(&text, &is_error)) return false;
    return is_error && strcmp(rendered, "the bank tools are not available.\n") == 0;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    rqb_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    rqb_book *book = out->host;
    book->commits++;
}

static bool direct_without_scratch;

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_without_scratch ? 0 : (uint32_t)sizeof scratch;
    return direct_without_scratch ? NULL : scratch;
}

void rqb_direct_run(const bank_answered_requests *answered, const rqb_direct *given, rqb_book *book) {
    const ev_view_read reads[READ_COUNT] = {
        {.state = given->without_bank ? NULL : &bank_live.bank, .bytes = sizeof bank_live.bank},
        {.state = given->without_invoices ? NULL : &invoices_live.invoices, .bytes = sizeof invoices_live.invoices},
        {.state = given->without_venue ? NULL : &venue_live.venue, .bytes = sizeof venue_live.venue},
        {.state = given->without_wallet ? NULL : &wallet_live.book, .bytes = sizeof wallet_live.book},
        {.state = given->without_reasons ? NULL : &reasons_live, .bytes = sizeof reasons_live}};
    ev_view view = {.tail = (const unsigned char *)given->tail, .tail_bytes = given->tail_bytes, .reads = reads,
                    .read_count = READ_COUNT};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[sizeof(bank_answered_requests)];
    ev_head head = {.len = (uint32_t)sizeof payload + given->tail_bytes, .kind = BANK_ANSWERED_REQUESTS, .seq = 1,
                    .time_us = given->time_us};
    memcpy(payload, answered, sizeof payload);
    memset(book, 0, sizeof *book);
    direct_without_scratch = given->without_scratch;
    view_requests_module.handlers[0].handle(&view, &head, payload, &out);
}
