#include "systems/money/books/view_status/tests/view_status_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 16777216, STEP_BYTES = 65536, SENT_BYTES = 8192, MICROSECONDS = 1000000 };

const char status_not_available[] = "the month-end tools are not available.\n";

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(view_status_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static unsigned char injected[ROWS_TAIL_MAX];
static bankbook_state book_live;
static recon_state matches_live;
static fiscal_state fiscal_live;
static monthend_state months_live;
static money_ledger_shared_state ledger_live;
static money_invoices_state invoices_live;
static money_sales_shared_state sales_live;
static money_venue_state venue_live;
static bankbook_state book_standin_state;
static recon_state matches_standin_state;
static fiscal_state fiscal_standin_state;
static money_ledger_shared_state ledger_standin_state;
static money_invoices_state invoices_standin_state;
static money_sales_shared_state sales_standin_state;
static money_venue_state venue_standin_state;
static monthend_state months_standin_state;
static evtest_kit kit;
static bool opened;
static int64_t clock_us;
static monthcheck_list last_list;

static const ev_selector book_selectors[] = {{.name = "books.book", .bytes = sizeof(bankbook_book)}};
static const ev_selector months_selectors[] = {{.name = "books.months", .bytes = sizeof(monthend_months)}};
static const ev_selector matches_selectors[] = {{.name = "books.matches", .bytes = sizeof(recon_matches)}};
static const ev_selector fiscal_selectors[] = {{.name = "books.fiscal", .bytes = sizeof(fiscal_book)}};
static const ev_selector ledger_selectors[] = {{.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};
static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector sales_selectors[] = {{.name = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)}};
static const ev_selector venue_selectors[] = {{.name = "money.venue", .bytes = sizeof(money_venue_venue)}};

static const ev_module book_standin = {.name = "books.bankbook", .selectors = book_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(bankbook_state)};
static const ev_module months_standin = {.name = "books.monthend", .selectors = months_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(monthend_state)};
static const ev_module matches_standin = {.name = "books.recon", .selectors = matches_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(recon_state)};
static const ev_module fiscal_standin = {.name = "books.fiscal", .selectors = fiscal_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(fiscal_state)};
static const ev_module ledger_standin = {.name = "money.ledger_shared", .selectors = ledger_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(money_ledger_shared_state)};
static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors, .selector_count = 1,
                                           .state_bytes = sizeof(money_invoices_state)};
static const ev_module sales_standin = {.name = "money.sales_shared", .selectors = sales_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_sales_shared_state)};
static const ev_module venue_standin = {.name = "money.venue", .selectors = venue_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_venue_state)};

static const ev_instance instances[] = {
    {.module = &view_status_module},
    {.module = &book_standin, .state = &book_standin_state, .state_bytes = sizeof book_standin_state},
    {.module = &months_standin, .state = &months_standin_state, .state_bytes = sizeof months_standin_state},
    {.module = &matches_standin, .state = &matches_standin_state, .state_bytes = sizeof matches_standin_state},
    {.module = &fiscal_standin, .state = &fiscal_standin_state, .state_bytes = sizeof fiscal_standin_state},
};

static const ev_instance shared[] = {
    {.module = &ledger_standin, .state = &ledger_standin_state, .state_bytes = sizeof ledger_standin_state},
    {.module = &invoices_standin, .state = &invoices_standin_state, .state_bytes = sizeof invoices_standin_state},
    {.module = &sales_standin, .state = &sales_standin_state, .state_bytes = sizeof sales_standin_state},
    {.module = &venue_standin, .state = &venue_standin_state, .state_bytes = sizeof venue_standin_state},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 5};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 4,
                            .module = "books.view_status", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = STATUS_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static uint32_t clamped(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static void clear_book(bankbook_book *book) {
    memset(book->accounts, 0, sizeof book->accounts);
    memset(book->statements, 0, sizeof book->statements);
    memset(book->lines, 0, clamped(book->n_lines, BOOKS_LINES_MAX) * sizeof book->lines[0]);
    memset(book->pool, 0, clamped(book->pool_used, BANKBOOK_POOL_BYTES));
    memset(&book->n_accounts, 0, sizeof *book - offsetof(bankbook_book, n_accounts));
}

static void clear_matches(recon_matches *matches) {
    memset(matches->matches, 0, clamped(matches->n_matches, RECON_MATCHES_CAP) * sizeof matches->matches[0]);
    memset(matches->members, 0, clamped(matches->n_members, RECON_MEMBERS_CAP) * sizeof matches->members[0]);
    memset(matches->line_allocated, 0, sizeof matches->line_allocated);
    memset(matches->cash_allocated, 0, sizeof matches->cash_allocated);
    memset(matches->line_unbalanced, 0, sizeof matches->line_unbalanced);
    memset(matches->cash_unbalanced, 0, sizeof matches->cash_unbalanced);
    matches->n_matches = 0;
    matches->n_members = 0;
}

static void clear_ledger(money_ledger_shared_ledger *ledger) {
    uint32_t entries = clamped(ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    memset(ledger->entries, 0, entries * sizeof ledger->entries[0]);
    memset(ledger->entry_text, 0, entries * sizeof ledger->entry_text[0]);
    memset(ledger->pool, 0, clamped(ledger->pool_used, LEDGER_SHARED_TEXT_POOL));
    ledger->n_entries = 0;
    ledger->pool_used = 0;
}

bool status_open(void) {
    clear_book(&book_live.book);
    clear_matches(&matches_live.matches);
    clear_ledger(&ledger_live.ledger);
    memset(&months_live, 0, sizeof months_live);
    memset(&fiscal_live, 0, sizeof fiscal_live);
    memset(&venue_live, 0, sizeof venue_live);
    clock_us = (int64_t)1796112000 * MICROSECONDS;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *status_kit(void) {
    return &kit;
}

bankbook_book *status_book(void) {
    return &book_live.book;
}

monthend_months *status_months(void) {
    return &months_live.months;
}

recon_matches *status_matches(void) {
    return &matches_live.matches;
}

fiscal_book *status_fiscal(void) {
    return &fiscal_live.book;
}

money_ledger_shared_ledger *status_ledger(void) {
    return &ledger_live.ledger;
}

money_invoices_slice *status_invoices(void) {
    return &invoices_live.invoices;
}

money_sales_shared_sales *status_sales(void) {
    return &sales_live.sales;
}

money_venue_venue *status_venue(void) {
    return &venue_live.venue;
}

int32_t status_day(const char *text) {
    int32_t day = 0;
    if (text == NULL || !eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int64_t status_utc(const char *day, int32_t second) {
    return eutime_local_to_utc(status_day(day), second, VIEW_STATUS_UTC_OFFSET_S);
}

void status_set_time(int64_t time_us) {
    clock_us = time_us;
}

void status_set_now(const char *day, int32_t second) {
    clock_us = status_utc(day, second) * MICROSECONDS;
}

uint8_t status_account(const status_account_seed *seed) {
    bankbook_book *book = status_book();
    books_bankbook_account_set *held;
    size_t label = strlen(seed->label);
    if (book->n_accounts >= BOOKS_ACCOUNTS_MAX || label > BOOKS_LABEL_MAX) return 0;
    held = &book->accounts[book->n_accounts];
    memset(held, 0, sizeof *held);
    held->account = (uint8_t)(book->n_accounts + 1u);
    held->currency = seed->currency == 0u ? (uint16_t)STATUS_EUR : seed->currency;
    held->opened_day = status_day(seed->opened);
    held->closed_day = status_day(seed->closed);
    held->label_len = (uint8_t)label;
    memcpy(held->label, seed->label, label);
    book->n_accounts++;
    return held->account;
}

uint16_t status_statement(const status_statement_seed *seed) {
    bankbook_book *book = status_book();
    books_bankbook_statement_set *held;
    if (book->n_statements >= BOOKS_STATEMENTS_MAX) return 0;
    held = &book->statements[book->n_statements];
    memset(held, 0, sizeof *held);
    held->statement = (uint16_t)(book->n_statements + 1u);
    held->account = seed->account;
    held->source = BOOKS_STATEMENT_TYPED;
    held->from_day = status_day(seed->from);
    held->to_day = status_day(seed->until);
    held->opening_cents = seed->opening_cents;
    held->closing_cents = seed->closing_cents;
    held->n_lines = seed->n_lines;
    held->file = seed->file;
    book->n_statements++;
    return held->statement;
}

uint8_t status_device(const status_device_seed *seed) {
    fiscal_book *book = status_fiscal();
    books_fiscal_device_set *held;
    size_t label = strlen(seed->label);
    if (book->n_devices >= FISCAL_DEVICES_CAP || label > BOOKS_DEVICE_LABEL_MAX) return 0;
    held = &book->devices[book->n_devices];
    memset(held, 0, sizeof *held);
    held->device = (uint8_t)(book->n_devices + 1u);
    held->register_kind = seed->register_kind;
    held->mirror = seed->mirror;
    held->from_day = status_day(seed->from);
    held->label_len = (uint8_t)label;
    memcpy(held->label, seed->label, label);
    book->n_devices++;
    return held->device;
}

void status_person(uint32_t number, const char *name) {
    money_venue_people *people = &status_venue()->people;
    money_venue_person *held = &people->person[number - 1u];
    memset(held, 0, sizeof *held);
    held->number = number;
    held->active = 1;
    memcpy(held->name, name, strlen(name));
    if (people->n_people < number) people->n_people = number;
}

void status_mark(const status_mark_seed *seed) {
    monthend_months *months = status_months();
    monthend_mark_row *held = &months->marks[months->n_marks];
    memset(held, 0, sizeof *held);
    held->month_day = status_day(seed->month);
    held->item = seed->item;
    held->action = seed->action;
    held->subject = seed->subject;
    held->report = seed->report;
    held->person = seed->person;
    held->decided_utc = seed->decided_utc;
    if (seed->note != NULL) memcpy(held->note, seed->note, strlen(seed->note));
    months->n_marks++;
}

void status_closed(const status_close_seed *seed) {
    monthend_months *months = status_months();
    monthend_month_row *held = &months->months[months->n_months];
    memset(held, 0, sizeof *held);
    held->month_day = status_day(seed->month);
    held->state = MONTHEND_STATE_CLOSED;
    held->closes = seed->closes;
    held->reopens = seed->reopens;
    held->closed_by = seed->person;
    held->closed_utc = seed->closed_utc;
    held->figures = seed->figures;
    months->n_months++;
}

books_answered status_answered(uint16_t tool, uint8_t outcome) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = (call_request){.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                              .caller = CALL_CALLER_PERSON},
                                   .starts = 0x1112131415161718u, .address = {.system = STATUS_SYSTEM, .slot = STATUS_SLOT}};
    answered.outcome = outcome;
    return answered;
}

books_answered status_read(const char *month) {
    books_answered answered = status_answered(VIEW_STATUS_TOOL_STATUS, BOOKS_OUTCOME_READ);
    answered.month_day = status_day(month);
    return answered;
}

books_answered status_confirm(const char *month, uint8_t item, uint8_t mark, uint8_t outcome) {
    books_answered answered = status_answered(VIEW_STATUS_TOOL_CONFIRM, outcome);
    answered.month_day = status_day(month);
    answered.checklist_item = item;
    answered.mark = mark;
    return answered;
}

static evtest_rc publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = evtest_kit_preset(&kit, "books.book", &book_live.book, sizeof book_live.book);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "books.months", &months_live.months, sizeof months_live.months);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "books.matches", &matches_live.matches, sizeof matches_live.matches);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "books.fiscal", &fiscal_live.book, sizeof fiscal_live.book);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.ledger_shared", &ledger_live.ledger, sizeof ledger_live.ledger);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.invoices", &invoices_live.invoices, sizeof invoices_live.invoices);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.sales_shared", &sales_live.sales, sizeof sales_live.sales);
    if (result != EVTEST_OK) return result;
    return evtest_kit_preset(&kit, "money.venue", &venue_live.venue, sizeof venue_live.venue);
}

evtest_rc status_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes, bool stored) {
    books_answered fixed = *answered;
    evtest_event event = {.kind = BOOKS_ANSWERED_STATUS, .payload = sent, .time_us = clock_us, .stored = stored};
    evtest_rc result;
    if (tail_bytes > SENT_BYTES - sizeof fixed) return EVTEST_ARG;
    fixed.text_bytes = (uint16_t)tail_bytes;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (tail_bytes > 0) memcpy(sent + sizeof fixed, tail, tail_bytes);
    event.len = (uint32_t)sizeof fixed + tail_bytes;
    result = publish();
    if (result != EVTEST_OK) return result;
    return evtest_kit_deliver(&kit, &event);
}

bool status_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x2233445566778899u || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

uint32_t status_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool status_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != BOOKS_CALL_REPLY) return false;
    return status_render_payload(payload, head.len, text, is_error);
}

const char *status_text(const books_answered *answered, const char *tail, bool *is_error) {
    core_str_t text;
    if (status_deliver(answered, tail, (uint32_t)strlen(tail), false) != EVTEST_OK || !status_rendered(&text, is_error)) {
        return "(no reply)";
    }
    return rendered;
}

const char *status_says(const books_answered *answered, const char *tail) {
    bool is_error = true;
    return status_text(answered, tail, &is_error);
}

bool status_error_is(const books_answered *answered, const char *tail, const char *expected) {
    bool is_error = false;
    const char *text = status_text(answered, tail, &is_error);
    return is_error && strcmp(text, expected) == 0;
}

bool status_broken_reply(const books_answered *answered, const char *tail, bool stored) {
    core_str_t text;
    bool is_error = false;
    if (status_deliver(answered, tail, (uint32_t)strlen(tail), stored) != EVTEST_OK || !status_rendered(&text, &is_error)) {
        return false;
    }
    return is_error && strcmp(rendered, status_not_available) == 0;
}

const char *status_row(const char *text, size_t index) {
    static char row[STATUS_TAIL_MAX];
    const char *cursor = text;
    size_t length;
    for (size_t skipped = 0; skipped < index && cursor != NULL; skipped++) {
        cursor = strchr(cursor, '\n');
        if (cursor != NULL) cursor++;
    }
    if (cursor == NULL) return "";
    length = strcspn(cursor, "\n");
    if (length >= sizeof row) length = sizeof row - 1u;
    memcpy(row, cursor, length);
    row[length] = 0;
    return row;
}

size_t status_rows(const char *text) {
    size_t count = 0;
    for (const char *cursor = text; *cursor != '\0'; cursor++) {
        if (*cursor == '\n') count++;
    }
    return count;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    status_capture *capture = out->host;
    capture->reserves++;
    if (len > sizeof capture->bytes) return NULL;
    capture->reserved_kind = kind;
    capture->reserved_bytes = len;
    return capture->bytes;
}

static void direct_commit(ev_out *out) {
    status_capture *capture = out->host;
    capture->commits++;
}

static bool direct_without_scratch;

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_without_scratch ? 0 : (uint32_t)sizeof scratch;
    return direct_without_scratch ? NULL : scratch;
}

void status_direct_run(const books_answered *answered, const status_direct *given, status_capture *capture) {
    const ev_view_read reads[8] = {
        {.state = given->without_book ? NULL : &book_live.book, .bytes = sizeof book_live.book},
        {.state = given->without_months ? NULL : &months_live.months, .bytes = sizeof months_live.months},
        {.state = &matches_live.matches, .bytes = sizeof matches_live.matches},
        {.state = given->without_fiscal ? NULL : &fiscal_live.book, .bytes = sizeof fiscal_live.book},
        {.state = &ledger_live.ledger, .bytes = sizeof ledger_live.ledger},
        {.state = &invoices_live.invoices, .bytes = sizeof invoices_live.invoices},
        {.state = &sales_live.sales, .bytes = sizeof sales_live.sales},
        {.state = given->without_venue ? NULL : &venue_live.venue, .bytes = sizeof venue_live.venue}};
    ev_view view = {.tail = given->tail, .tail_bytes = given->tail_bytes, .reads = reads, .read_count = 8};
    ev_head head = {.len = (uint32_t)sizeof *answered + given->tail_bytes, .kind = BOOKS_ANSWERED_STATUS, .seq = 1,
                    .time_us = given->time_us != 0 ? given->time_us : clock_us};
    memset(capture, 0, sizeof *capture);
    direct_without_scratch = given->without_scratch;
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = capture, .scratch = direct_scratch};
    view_status_module.handlers[0].handle(&view, &head, (const unsigned char *)answered, &out);
}

monthcheck_inputs status_inputs(void) {
    return (monthcheck_inputs){.bank = status_book(), .months = status_months(), .recon = status_matches(),
                               .fiscal = status_fiscal(), .ledger = status_ledger(), .invoices = status_invoices(),
                               .sales = status_sales(), .venue = status_venue()};
}

bool status_listed(const char *month) {
    monthcheck_inputs inputs = status_inputs();
    int32_t today = eutime_local_day(clock_us / MICROSECONDS, VIEW_STATUS_UTC_OFFSET_S);
    return monthcheck_check(&inputs, status_day(month), today, &last_list);
}

const monthcheck_list *status_list(void) {
    return &last_list;
}

static void status_inject_fill(rows_fill_fn fill, const view_status_subject *subject) {
    rows_reply reply = {.fill = fill, .subject = subject};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, 0x2233445566778899u, &fixed);
    core_buf_t buffer;
    memset(injected, 0, sizeof injected);
    if (bytes > sizeof injected) return;
    rows_fill(&reply, injected, bytes);
    (void)core_buf_init(&buffer, rendered, ROWS_TEXT_MAX);
    (void)rows_render(injected, bytes, &buffer);
    rendered[core_buf_len(&buffer)] = 0;
}

const char *status_inject(const books_answered *answered, const monthcheck_list *list, const char *tail) {
    static view_status_scratch held;
    view_status_subject subject = {.answered = answered, .reads = status_inputs(), .scratch = &held, .listed = 1,
                                   .figured = 1, .text = core_str_from_cstr(tail),
                                   .today = eutime_local_day(clock_us / MICROSECONDS, VIEW_STATUS_UTC_OFFSET_S)};
    held.list = *list;
    status_inject_fill(answered->call.ticket.tool == VIEW_STATUS_TOOL_STATUS ? view_status_fill_status : view_status_fill_confirm,
                       &subject);
    return rendered;
}
