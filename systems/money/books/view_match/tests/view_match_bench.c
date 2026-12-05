#include "systems/money/books/view_match/tests/view_match_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 16777216, STEP_BYTES = 65536, SENT_BYTES = 8192, MICROSECONDS = 1000000 };

const char vm_not_available[] = "the bank books are not available.\n";

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(view_match_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static bankbook_state book_live;
static recon_state matches_live;
static money_ledger_shared_state ledger_live;
static money_invoices_state invoices_live;
static money_bank_state bank_live;
static money_venue_state venue_live;
static bankbook_state book_standin_state;
static recon_state matches_standin_state;
static evtest_kit kit;
static bool opened;
static size_t rendered_length;

static const ev_selector book_selectors[] = {{.name = "books.book", .bytes = sizeof(bankbook_book)}};
static const ev_selector matches_selectors[] = {{.name = "books.matches", .bytes = sizeof(recon_matches)}};
static const ev_selector ledger_selectors[] = {{.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};

static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector bank_selectors[] = {{.name = "money.bank", .bytes = sizeof(money_bank_bank)}};
static const ev_selector venue_selectors[] = {{.name = "money.venue", .bytes = sizeof(money_venue_venue)}};

static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors,
                                           .selector_count = 1, .state_bytes = sizeof(money_invoices_state)};
static const ev_module bank_standin = {.name = "money.bank", .selectors = bank_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(money_bank_state)};
static const ev_module venue_standin = {.name = "money.venue", .selectors = venue_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_venue_state)};

static const ev_module book_standin = {.name = "books.bankbook", .selectors = book_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(bankbook_state)};
static const ev_module matches_standin = {.name = "books.recon", .selectors = matches_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(recon_state)};
static const ev_module ledger_standin = {.name = "money.ledger_shared", .selectors = ledger_selectors,
                                         .selector_count = 1, .state_bytes = sizeof(money_ledger_shared_state)};

static const ev_instance instances[] = {
    {.module = &view_match_module},
    {.module = &book_standin, .state = &book_standin_state, .state_bytes = sizeof book_standin_state},
    {.module = &matches_standin, .state = &matches_standin_state, .state_bytes = sizeof matches_standin_state},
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
                            .module = "books.view_match", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = VM_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void clear_book(bankbook_book *book) {
    memset(book->accounts, 0, sizeof book->accounts);
    memset(book->statements, 0, sizeof book->statements);
    memset(book->lines, 0, book->n_lines < BOOKS_LINES_MAX ? book->n_lines * sizeof book->lines[0] : sizeof book->lines);
    memset(book->pool, 0, book->pool_used < BANKBOOK_POOL_BYTES ? book->pool_used : BANKBOOK_POOL_BYTES);
    memset(&book->n_accounts, 0, sizeof *book - offsetof(bankbook_book, n_accounts));
}

static uint32_t clamped(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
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

bool vm_open(void) {
    clear_book(&book_live.book);
    clear_matches(&matches_live.matches);
    clear_ledger(&ledger_live.ledger);
    memset(&invoices_live.invoices, 0, sizeof invoices_live.invoices);
    memset(&bank_live.bank, 0, sizeof bank_live.bank);
    memset(&venue_live.venue, 0, sizeof venue_live.venue);
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *vm_kit(void) {
    return &kit;
}

bankbook_book *vm_book(void) {
    return &book_live.book;
}

recon_matches *vm_matches(void) {
    return &matches_live.matches;
}

money_ledger_shared_ledger *vm_ledger(void) {
    return &ledger_live.ledger;
}

money_invoices_slice *vm_invoices(void) {
    return &invoices_live.invoices;
}

money_bank_bank *vm_bank(void) {
    return &bank_live.bank;
}

money_venue_venue *vm_venue(void) {
    return &venue_live.venue;
}

int32_t vm_day(const char *text) {
    int32_t day = 0;
    if (text == NULL || !eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

uint8_t vm_account(const vm_account_seed *seed) {
    bankbook_book *book = vm_book();
    books_bankbook_account_set *held;
    size_t label = strlen(seed->label);
    size_t iban = seed->iban == NULL ? 0 : strlen(seed->iban);
    if (book->n_accounts >= BOOKS_ACCOUNTS_MAX || label > BOOKS_LABEL_MAX || iban > BOOKS_IBAN_MAX) return 0;
    held = &book->accounts[book->n_accounts];
    memset(held, 0, sizeof *held);
    held->account = (uint8_t)(book->n_accounts + 1u);
    held->kind = seed->kind;
    held->currency = seed->currency;
    held->opened_day = vm_day(seed->opened);
    held->closed_day = vm_day(seed->closed);
    held->label_len = (uint8_t)label;
    memcpy(held->label, seed->label, label);
    held->iban_len = (uint8_t)iban;
    if (iban > 0) memcpy(held->iban, seed->iban, iban);
    book->n_accounts++;
    return held->account;
}

uint16_t vm_statement(const vm_statement_seed *seed) {
    bankbook_book *book = vm_book();
    books_bankbook_statement_set *held;
    if (book->n_statements >= BOOKS_STATEMENTS_MAX) return 0;
    held = &book->statements[book->n_statements];
    memset(held, 0, sizeof *held);
    held->statement = (uint16_t)(book->n_statements + 1u);
    held->account = seed->account;
    held->source = BOOKS_STATEMENT_TYPED;
    held->from_day = vm_day(seed->from);
    held->to_day = vm_day(seed->until);
    held->opening_cents = seed->opening_cents;
    held->closing_cents = seed->closing_cents;
    held->n_lines = seed->n_lines;
    held->file = seed->file;
    book->n_statements++;
    return held->statement;
}

static uint32_t put_text(bankbook_book *book, bankbook_line *record, uint8_t field, const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    if (length == 0 || book->pool_used + length > BANKBOOK_POOL_BYTES) return 0;
    memcpy(book->pool + book->pool_used, text, length);
    record->text_at[field - 1u] = book->pool_used;
    book->pool_used += (uint32_t)length;
    return (uint32_t)length;
}

uint32_t vm_line(const vm_line_seed *seed) {
    bankbook_book *book = vm_book();
    bankbook_line *record;
    if (book->n_lines >= BOOKS_LINES_MAX) return 0;
    record = &book->lines[book->n_lines];
    memset(record, 0, sizeof *record);
    record->line.line = book->n_lines + 1u;
    record->line.statement = seed->statement;
    record->line.account = bankbook_statement(book, seed->statement)->account;
    record->line.kind = seed->kind;
    record->line.booked_day = vm_day(seed->booked);
    record->line.amount_cents = seed->amount_cents;
    record->line.seq = seed->seq;
    record->line.name_len = (uint8_t)put_text(book, record, BOOKS_TEXT_NAME, seed->name);
    record->line.reference_len = (uint8_t)put_text(book, record, BOOKS_TEXT_REFERENCE, seed->reference);
    record->line.party_account_len = (uint8_t)put_text(book, record, BOOKS_TEXT_PARTY_ACCOUNT, seed->party_account);
    book->n_lines++;
    return record->line.line;
}

uint32_t vm_entry(const vm_entry_seed *seed) {
    money_ledger_shared_ledger *ledger = vm_ledger();
    money_ledger_shared_record *record;
    size_t length = seed->counterparty == NULL ? 0 : strlen(seed->counterparty);
    if (ledger->n_entries >= LEDGER_SHARED_ENTRIES_CAP) return 0;
    record = &ledger->entries[ledger->n_entries];
    memset(record, 0, sizeof *record);
    record->night = vm_day(seed->night);
    record->direction = seed->direction;
    record->amount_cents = seed->amount_cents;
    record->category = seed->category;
    record->flags = seed->flags;
    ledger->entry_text[ledger->n_entries] = (money_ledger_shared_text){
        .offset = ledger->pool_used, .counterparty_len = (uint8_t)length, .state = LEDGER_SHARED_TEXT_STORED};
    if (length > 0) memcpy(ledger->pool + ledger->pool_used, seed->counterparty, length);
    ledger->pool_used += (uint32_t)length;
    ledger->n_entries++;
    return ledger->n_entries;
}

static uint32_t add_member(recon_matches *matches, uint32_t match, const recon_member *given) {
    recon_member *member = &matches->members[matches->n_members];
    recon_match *owner = &matches->matches[match - 1u];
    *member = *given;
    member->match = match;
    matches->n_members++;
    if (owner->first == 0) owner->first = matches->n_members;
    if (owner->last != 0) matches->members[owner->last - 1u].next = matches->n_members;
    owner->last = matches->n_members;
    owner->n_members++;
    return matches->n_members;
}

static uint32_t open_match(recon_matches *matches, bool balanced, int32_t month) {
    recon_match *held = &matches->matches[matches->n_matches];
    memset(held, 0, sizeof *held);
    held->flags = balanced ? RECON_MATCH_BALANCED : 0;
    held->month_day = month;
    matches->n_matches++;
    return matches->n_matches;
}

static void allocate_line(recon_matches *matches, uint32_t line, bool balanced) {
    int64_t euro = 0;
    if (!bankbook_line_euro(vm_book(), line, &euro)) return;
    matches->line_allocated[line - 1u] += euro;
    if (!balanced) matches->line_unbalanced[line - 1u] = 1;
}

uint32_t vm_match(const uint32_t *lines, uint32_t count, bool balanced) {
    recon_matches *matches = vm_matches();
    uint32_t match = open_match(matches, balanced, 0);
    for (uint32_t place = 0; place < count; place++) {
        recon_member given = {.ref = lines[place], .kind = BOOKS_MEMBER_LINE};
        bankbook_line_euro(vm_book(), lines[place], &given.amount_cents);
        add_member(matches, match, &given);
        allocate_line(matches, lines[place], balanced);
    }
    return match;
}

uint32_t vm_match_cash(uint32_t entry, bool balanced) {
    recon_matches *matches = vm_matches();
    const money_ledger_shared_record *held = money_ledger_shared_entry(vm_ledger(), entry);
    int64_t signed_cents = held->direction == LEDGER_SHARED_OUT ? -(int64_t)held->amount_cents : held->amount_cents;
    recon_member given = {.ref = entry, .kind = BOOKS_MEMBER_CASH, .amount_cents = signed_cents};
    uint32_t match = open_match(matches, balanced, 0);
    add_member(matches, match, &given);
    matches->cash_allocated[entry - 1u] += signed_cents;
    if (!balanced) matches->cash_unbalanced[entry - 1u] = 1;
    return match;
}

uint32_t vm_transfer(uint32_t line, int64_t cents, int32_t month) {
    recon_matches *matches = vm_matches();
    uint32_t match = open_match(matches, true, month);
    recon_member given = {.ref = line, .kind = BOOKS_MEMBER_LINE};
    recon_member reason = {.kind = BOOKS_MEMBER_REASON, .reason = BOOKS_REASON_OWN_TRANSFER, .amount_cents = cents};
    bankbook_line_euro(vm_book(), line, &given.amount_cents);
    add_member(matches, match, &given);
    add_member(matches, match, &reason);
    allocate_line(matches, line, true);
    return match;
}

books_answered vm_answered(uint16_t tool, uint8_t outcome) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = (call_request){.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                              .caller = CALL_CALLER_PERSON},
                                   .starts = 0x1112131415161718u, .address = {.system = VM_SYSTEM, .slot = VM_SLOT}};
    answered.outcome = outcome;
    return answered;
}

static evtest_rc publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = evtest_kit_preset(&kit, "books.book", &book_live.book, sizeof book_live.book);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "books.matches", &matches_live.matches, sizeof matches_live.matches);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.ledger_shared", &ledger_live.ledger, sizeof ledger_live.ledger);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.invoices", &invoices_live.invoices, sizeof invoices_live.invoices);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.bank", &bank_live.bank, sizeof bank_live.bank);
    if (result != EVTEST_OK) return result;
    return evtest_kit_preset(&kit, "money.venue", &venue_live.venue, sizeof venue_live.venue);
}

static evtest_rc deliver_kind(uint16_t kind, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = sent, .time_us = (int64_t)1796112000 * MICROSECONDS,
                          .stored = stored};
    evtest_rc result = publish();
    if (result != EVTEST_OK) return result;
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc vm_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes, bool stored) {
    books_answered fixed = *answered;
    if (tail_bytes > SENT_BYTES - sizeof fixed) return EVTEST_ARG;
    fixed.text_bytes = (uint16_t)tail_bytes;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (tail_bytes > 0) memcpy(sent + sizeof fixed, tail, tail_bytes);
    return deliver_kind(BOOKS_ANSWERED_MATCH, (uint32_t)sizeof fixed + tail_bytes, stored);
}

bool vm_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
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

uint32_t vm_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool vm_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != BOOKS_CALL_REPLY) return false;
    return vm_render_payload(payload, head.len, text, is_error);
}

const char *vm_text(const books_answered *answered, bool *is_error) {
    core_str_t text;
    if (vm_deliver(answered, "", 0, false) != EVTEST_OK || !vm_rendered(&text, is_error)) return "(no reply)";
    return rendered;
}

const char *vm_says(const books_answered *answered) {
    bool is_error = true;
    return vm_text(answered, &is_error);
}

bool vm_error_is(const books_answered *answered, const char *tail, const char *expected) {
    core_str_t text;
    bool is_error = false;
    if (vm_deliver(answered, tail, (uint32_t)strlen(tail), false) != EVTEST_OK || !vm_rendered(&text, &is_error)) return false;
    return is_error && strcmp(rendered, expected) == 0;
}

bool vm_broken_reply(const books_answered *answered, const char *tail, bool stored) {
    core_str_t text;
    bool is_error = false;
    if (vm_deliver(answered, tail, (uint32_t)strlen(tail), stored) != EVTEST_OK || !vm_rendered(&text, &is_error)) {
        return false;
    }
    return is_error && strcmp(rendered, vm_not_available) == 0;
}

const char *vm_row(const char *text, size_t index) {
    static char row[VM_TAIL_MAX];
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

size_t vm_rows(const char *text) {
    size_t count = 0;
    for (const char *cursor = text; *cursor != '\0'; cursor++) {
        if (*cursor == '\n') count++;
    }
    return count;
}

bool vm_has_bytes(const void *needle, size_t length) {
    if (length == 0 || length > rendered_length) return false;
    for (size_t start = 0; start + length <= rendered_length; start++) {
        if (memcmp(rendered + start, needle, length) == 0) return true;
    }
    return false;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    vm_capture *capture = out->host;
    capture->reserves++;
    if (len > sizeof capture->bytes) return NULL;
    capture->reserved_kind = kind;
    capture->reserved_bytes = len;
    return capture->bytes;
}

static void direct_commit(ev_out *out) {
    vm_capture *capture = out->host;
    capture->commits++;
}

static bool direct_without_scratch;

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_without_scratch ? 0 : (uint32_t)sizeof scratch;
    return direct_without_scratch ? NULL : scratch;
}

static ev_out direct_out(vm_capture *capture, const vm_direct *given) {
    memset(capture, 0, sizeof *capture);
    direct_without_scratch = given->without_scratch;
    return (ev_out){.reserve = direct_reserve, .commit = direct_commit, .host = capture, .scratch = direct_scratch};
}

typedef struct {
    uint16_t kind;
    const void *payload;
    uint32_t payload_bytes;
} direct_payload;

static void direct_call(const direct_payload *sent_event, const vm_direct *given, vm_capture *capture) {
    const ev_view_read reads[6] = {
        {.state = given->without_book ? NULL : &book_live.book, .bytes = sizeof book_live.book},
        {.state = given->without_matches ? NULL : &matches_live.matches, .bytes = sizeof matches_live.matches},
        {.state = given->without_ledger ? NULL : &ledger_live.ledger, .bytes = sizeof ledger_live.ledger},
        {.state = given->without_invoices ? NULL : &invoices_live.invoices, .bytes = sizeof invoices_live.invoices},
        {.state = given->without_bank ? NULL : &bank_live.bank, .bytes = sizeof bank_live.bank},
        {.state = given->without_venue ? NULL : &venue_live.venue, .bytes = sizeof venue_live.venue}};
    ev_view view = {.tail = given->tail, .tail_bytes = given->tail_bytes, .reads = reads, .read_count = 6};
    ev_out out = direct_out(capture, given);
    ev_head head = {.len = sent_event->payload_bytes + given->tail_bytes, .kind = sent_event->kind, .seq = 1};
    for (size_t place = 0; place < view_match_module.handler_count; place++) {
        if (view_match_module.handlers[place].kind != sent_event->kind) continue;
        view_match_module.handlers[place].handle(&view, &head, sent_event->payload, &out);
    }
}

void vm_direct_run(const books_answered *answered, const vm_direct *given, vm_capture *capture) {
    direct_payload sent_event = {BOOKS_ANSWERED_MATCH, answered, (uint32_t)sizeof *answered};
    direct_call(&sent_event, given, capture);
}

