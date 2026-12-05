#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/foreign/money_foreign.h"

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 16777216,
    STEP_BYTES = 65536,
    SENT_BYTES = 8192,
    MICROSECONDS = 1000000,
    COPY_BYTES = 4096,
    SECONDS_A_DAY = 86400,
    NOON_S = 43200,
    PERSON = 41,
    EVENT_STARTS_AFTER_S = 36000,
    EVENT_HOURS_S = 21600,
    RECEIPT_AT_S = 39600,
    EVENT_MARK = 0x4D,
    POSITION = 1,
    POS_BASE = 10,
    FIRST_SEQ = 100
};

const char vp_not_available[] = "the month-end tools are not available.\n";

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(view_pnl_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static monthend_state months_live;
static bankbook_state book_live;
static recon_state matches_live;
static fiscal_state fiscal_live;
static money_ledger_shared_state ledger_live;
static money_invoices_state invoices_live;
static money_sales_shared_state sales_live;
static money_venue_state venue_live;
static money_bank_state bank_live;
static monthend_state months_standin_state;
static bankbook_state book_standin_state;
static recon_state matches_standin_state;
static fiscal_state fiscal_standin_state;
static evtest_kit kit;
static bool opened;
static uint64_t next_seq;
static int64_t fold_time_s;

static const ev_selector months_selectors[] = {{.name = "books.months", .bytes = sizeof(monthend_months)}};
static const ev_selector book_selectors[] = {{.name = "books.book", .bytes = sizeof(bankbook_book)}};
static const ev_selector matches_selectors[] = {{.name = "books.matches", .bytes = sizeof(recon_matches)}};
static const ev_selector fiscal_selectors[] = {{.name = "books.fiscal", .bytes = sizeof(fiscal_book)}};
static const ev_selector ledger_selectors[] = {{.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};
static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector sales_selectors[] = {{.name = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)}};
static const ev_selector venue_selectors[] = {{.name = "money.venue", .bytes = sizeof(money_venue_venue)}};
static const ev_selector bank_selectors[] = {{.name = "money.bank", .bytes = sizeof(money_bank_bank)}};

static const ev_module months_standin = {.name = "books.monthend", .selectors = months_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(monthend_state)};
static const ev_module book_standin = {.name = "books.bankbook", .selectors = book_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(bankbook_state)};
static const ev_module matches_standin = {.name = "books.recon", .selectors = matches_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(recon_state)};
static const ev_module fiscal_standin = {.name = "books.fiscal", .selectors = fiscal_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(fiscal_state)};
static const ev_module ledger_standin = {.name = "money.ledger_shared", .selectors = ledger_selectors,
                                         .selector_count = 1, .state_bytes = sizeof(money_ledger_shared_state)};
static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors,
                                           .selector_count = 1, .state_bytes = sizeof(money_invoices_state)};
static const ev_module sales_standin = {.name = "money.sales_shared", .selectors = sales_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_sales_shared_state)};
static const ev_module venue_standin = {.name = "money.venue", .selectors = venue_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_venue_state)};
static const ev_module bank_standin = {.name = "money.bank", .selectors = bank_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(money_bank_state)};

static const ev_instance instances[] = {
    {.module = &view_pnl_module},
    {.module = &months_standin, .state = &months_standin_state, .state_bytes = sizeof months_standin_state},
    {.module = &book_standin, .state = &book_standin_state, .state_bytes = sizeof book_standin_state},
    {.module = &matches_standin, .state = &matches_standin_state, .state_bytes = sizeof matches_standin_state},
    {.module = &fiscal_standin, .state = &fiscal_standin_state, .state_bytes = sizeof fiscal_standin_state},
};

static const ev_instance shared[] = {
    {.module = &ledger_standin, .state = &ledger_live, .state_bytes = sizeof ledger_live},
    {.module = &invoices_standin, .state = &invoices_live, .state_bytes = sizeof invoices_live},
    {.module = &sales_standin, .state = &sales_live, .state_bytes = sizeof sales_live},
    {.module = &venue_standin, .state = &venue_live, .state_bytes = sizeof venue_live},
    {.module = &bank_standin, .state = &bank_live, .state_bytes = sizeof bank_live},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 5};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 5,
                            .module = "books.view_pnl", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = VP_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool vp_open(void) {
    memset(&months_live, 0, sizeof months_live);
    memset(&book_live, 0, sizeof book_live);
    memset(&matches_live, 0, sizeof matches_live);
    memset(&fiscal_live, 0, sizeof fiscal_live);
    memset(&ledger_live, 0, sizeof ledger_live);
    memset(&invoices_live, 0, sizeof invoices_live);
    memset(&sales_live, 0, sizeof sales_live);
    memset(&venue_live, 0, sizeof venue_live);
    memset(&bank_live, 0, sizeof bank_live);
    next_seq = FIRST_SEQ;
    fold_time_s = 1793966400;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *vp_kit(void) {
    return &kit;
}

monthend_months *vp_months(void) {
    return &months_live.months;
}

bankbook_book *vp_book(void) {
    return &book_live.book;
}

recon_matches *vp_matches(void) {
    return &matches_live.matches;
}

fiscal_book *vp_fiscal(void) {
    return &fiscal_live.book;
}

money_ledger_shared_ledger *vp_ledger(void) {
    return &ledger_live.ledger;
}

money_invoices_slice *vp_invoices(void) {
    return &invoices_live.invoices;
}

money_sales_shared_sales *vp_sales(void) {
    return &sales_live.sales;
}

money_venue_venue *vp_venue(void) {
    return &venue_live.venue;
}

money_bank_bank *vp_bank(void) {
    return &bank_live.bank;
}

int32_t vp_day(const char *text) {
    int32_t day = 0;
    if (text == NULL || !eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

monthcheck_inputs vp_inputs(void) {
    return (monthcheck_inputs){.bank = vp_book(), .months = vp_months(), .recon = vp_matches(), .fiscal = vp_fiscal(),
                               .ledger = vp_ledger(), .invoices = vp_invoices(), .sales = vp_sales(),
                               .venue = vp_venue()};
}

static bool fold_into(const ev_module *module, void *state, uint16_t kind, const void *payload, uint32_t length) {
    static _Alignas(8) unsigned char copy[COPY_BYTES];
    ev_head head = {.len = length, .kind = kind, .seq = next_seq++, .time_us = fold_time_s * MICROSECONDS};
    if (length > sizeof copy) return false;
    memcpy(copy, payload, length);
    for (uint16_t index = 0; index < module->selector_count; index++) {
        const ev_selector *selector = &module->selectors[index];
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind != kind || length < selector->folds[fold].least) continue;
            selector->folds[fold].fold((unsigned char *)state + selector->offset, &head, copy);
            return true;
        }
    }
    return false;
}

bool vp_class(const char *eik, uint8_t class_kind) {
    books_monthend_class_set entry;
    memset(&entry, 0, sizeof entry);
    memcpy(entry.eik, eik, strlen(eik));
    entry.supplier_class = class_kind;
    entry.person = PERSON;
    return fold_into(&monthend_module, &months_live, BOOKS_MONTHEND_CLASS_SET, &entry, sizeof entry);
}

bool vp_close(const char *month, int64_t decided_s, bool with_figures) {
    books_monthend_closed closing;
    monthcheck_inputs inputs = vp_inputs();
    memset(&closing, 0, sizeof closing);
    closing.month_day = vp_day(month);
    closing.person = PERSON;
    if (with_figures && !monthcheck_figures(&inputs, closing.month_day, &closing.figures)) return false;
    fold_time_s = decided_s;
    return fold_into(&monthend_module, &months_live, BOOKS_MONTHEND_CLOSED, &closing, sizeof closing) &&
           monthend_month_closed(vp_months(), closing.month_day);
}

static void put_supplier(money_invoices_slice *slice, money_invoices_record *record, const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    if (length == 0) return;
    memcpy(slice->pool + slice->text_used, text, length);
    record->text[MONEY_INVOICES_SLOT_SUPPLIER] = (money_invoices_text){
        .offset = slice->text_used, .length = (uint16_t)length, .capacity = (uint16_t)length};
    slice->text_used += (uint32_t)length;
}

uint32_t vp_invoice(const vp_invoice_seed *seed) {
    money_invoices_slice *slice = vp_invoices();
    money_invoices_record *record;
    if (slice->n_records >= MONEY_INVOICES_CAP) return 0;
    record = &slice->records[slice->n_records];
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_READ;
    record->kind = seed->kind;
    record->currency = seed->currency;
    record->net_cents = seed->net_cents;
    record->gross_cents = seed->gross_cents;
    record->tax_day = vp_day(seed->tax_day);
    record->issued_day = vp_day(seed->issued_day);
    record->seen_utc = (int64_t)(record->issued_day != 0 ? record->issued_day : vp_day("2026-11-20")) * SECONDS_A_DAY + NOON_S;
    if (seed->eik != NULL) memcpy(record->eik, seed->eik, strlen(seed->eik));
    put_supplier(slice, record, seed->supplier);
    slice->n_records++;
    return slice->n_records;
}

static uint32_t open_match(recon_matches *matches, int32_t month) {
    recon_match *held = &matches->matches[matches->n_matches];
    memset(held, 0, sizeof *held);
    held->flags = RECON_MATCH_BALANCED;
    held->month_day = month;
    matches->n_matches++;
    return matches->n_matches;
}

static void add_member(recon_matches *matches, uint32_t match, const recon_member *given) {
    recon_member *member = &matches->members[matches->n_members];
    recon_match *owner = &matches->matches[match - 1u];
    *member = *given;
    member->match = match;
    matches->n_members++;
    if (owner->first == 0) owner->first = matches->n_members;
    if (owner->last != 0) matches->members[owner->last - 1u].next = matches->n_members;
    owner->last = matches->n_members;
    owner->n_members++;
}

uint32_t vp_reason(const char *month, uint8_t reason, uint8_t undocumented, int64_t cents) {
    recon_matches *matches = vp_matches();
    uint32_t match = open_match(matches, vp_day(month));
    recon_member given = {.kind = BOOKS_MEMBER_REASON, .reason = reason, .undocumented = undocumented,
                          .amount_cents = cents};
    add_member(matches, match, &given);
    return match;
}

uint32_t vp_invoice_member(const char *month, uint32_t invoice, int64_t cents) {
    recon_matches *matches = vp_matches();
    uint32_t match = open_match(matches, vp_day(month));
    recon_member given = {.kind = BOOKS_MEMBER_INVOICE, .ref = invoice, .amount_cents = cents};
    add_member(matches, match, &given);
    return match;
}

static void put_text(char *field, size_t capacity, uint8_t *length, const char *text) {
    size_t size = strlen(text) < capacity ? strlen(text) : capacity;
    memset(field, 0, capacity);
    memcpy(field, text, size);
    *length = (uint8_t)size;
}

uint8_t vp_device(uint8_t register_kind, uint8_t mirror, const char *from) {
    books_fiscal_device_set device;
    char serial[] = "DT000770";
    char label[] = "till0";
    memset(&device, 0, sizeof device);
    device.device = (uint8_t)(vp_fiscal()->n_devices + 1u);
    serial[sizeof serial - 2u] = (char)('0' + device.device);
    label[sizeof label - 2u] = (char)('0' + device.device);
    device.register_kind = register_kind;
    device.mirror = mirror;
    device.pos_register = mirror == BOOKS_MIRROR_POS ? (uint16_t)(device.device + POS_BASE) : 0;
    device.vendor = mirror == BOOKS_MIRROR_POS ? BOOKS_VENDOR_DAISY : BOOKS_VENDOR_DATECS;
    device.from_day = vp_day(from);
    put_text(device.label, sizeof device.label, &device.label_len, label);
    put_text(device.serial, sizeof device.serial, &device.serial_len, serial);
    put_text(device.memory, sizeof device.memory, &device.memory_len, "50000101");
    if (!fold_into(&fiscal_module, &fiscal_live, BOOKS_FISCAL_DEVICE_SET, &device, sizeof device)) return 0;
    return vp_fiscal()->n_devices == device.device ? device.device : 0;
}

bool vp_report(const vp_report_seed *seed) {
    books_fiscal_report_set report;
    uint32_t rejected = vp_fiscal()->n_rejected;
    memset(&report, 0, sizeof report);
    report.device = seed->device;
    report.kind = seed->kind;
    report.currency = FISCAL_EURO;
    report.month_day = vp_day(seed->month);
    report.file = seed->source == BOOKS_REPORT_PRINTED ? 7u : 0u;
    report.source = seed->source;
    memcpy(report.amounts, seed->amounts, sizeof report.amounts);
    if (seed->kind == BOOKS_REPORT_VAT) report.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
    if (!fold_into(&fiscal_module, &fiscal_live, BOOKS_FISCAL_REPORT_SET, &report, sizeof report)) return false;
    return vp_fiscal()->n_rejected == rejected;
}

bool vp_receipt(const char *night, uint8_t reg, int32_t cash, int32_t card) {
    money_sales_receipt receipt;
    const money_sales_shared_sales *sales = vp_sales();
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = sales->kept_next + sales->n_kept + 1u;
    receipt.night = vp_day(night);
    receipt.complete_utc = eutime_night_start_utc(receipt.night, MONTHCHECK_UTC_OFFSET_S) + RECEIPT_AT_S;
    receipt.cash_cents = cash;
    receipt.card_cents = card;
    receipt.reg = reg;
    receipt.status = MONEY_RECEIPT_COMPLETE;
    receipt.kind = MONEY_RECEIPT_SALE;
    if (!fold_into(&money_sales_shared_module, &sales_live, MONEY_SALES_RECEIPT_SET, &receipt, sizeof receipt)) return false;
    return money_sales_shared_receipt(sales, receipt.receipt) != NULL;
}

static void event_id(int32_t night, uint8_t identity[MONEY_VENUE_ID_BYTES]) {
    memset(identity, 0, MONEY_VENUE_ID_BYTES);
    memcpy(identity, &night, sizeof night);
    identity[MONEY_VENUE_ID_BYTES - 1u] = EVENT_MARK;
}

static bool ensure_event(int32_t night) {
    calendar_event_set core;
    memset(&core, 0, sizeof core);
    event_id(night, core.event_id);
    if (money_venue_event_of(vp_venue(), core.event_id) != NULL) return true;
    core.start_utc = eutime_night_start_utc(night, MONTHCHECK_UTC_OFFSET_S) + EVENT_STARTS_AFTER_S;
    core.end_utc = core.start_utc + EVENT_HOURS_S;
    core.brand = 1;
    core.status = 1;
    core.kind = 1;
    return fold_into(&money_venue_module, &venue_live, MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core) &&
           money_venue_event_of(vp_venue(), core.event_id) != NULL;
}

bool vp_shift(const char *night, uint32_t person, int32_t pay) {
    staff_shift_row row;
    int32_t day = vp_day(night);
    if (!ensure_event(day)) return false;
    memset(&row, 0, sizeof row);
    event_id(day, row.event);
    row.position = POSITION;
    row.slot = 1;
    row.flags = STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED;
    row.person = person;
    row.pay_cents = pay;
    return fold_into(&money_venue_module, &venue_live, MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

bool vp_bank_night(const char *night, int64_t amount_cents, int64_t other_cents) {
    money_bank_bank *bank = vp_bank();
    money_bank_night *held;
    if (bank->n_nights >= MONEY_BANK_NIGHTS_CAP) return false;
    held = &bank->night[bank->n_nights];
    memset(held, 0, sizeof *held);
    held->night = vp_day(night);
    held->amount_cents = amount_cents;
    held->other_cents = other_cents;
    bank->n_nights++;
    return true;
}

books_answered vp_answered(uint16_t tool, uint8_t outcome) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = (call_request){.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                              .caller = CALL_CALLER_PERSON},
                                   .starts = 0x1112131415161718u, .address = {.system = VP_SYSTEM, .slot = VP_SLOT}};
    answered.outcome = outcome;
    return answered;
}

books_answered vp_pnl(const char *month, uint8_t view) {
    books_answered answered = vp_answered(VIEW_PNL_TOOL_PNL, BOOKS_OUTCOME_READ);
    answered.month_day = vp_day(month);
    answered.month_given = 1;
    answered.view = view;
    return answered;
}

books_answered vp_class_answer(uint8_t outcome, uint8_t class_kind) {
    books_answered answered = vp_answered(VIEW_PNL_TOOL_CLASS, outcome);
    answered.supplier_class = class_kind;
    return answered;
}

static evtest_rc publish_one(const char *name, void *state, uint32_t bytes) {
    return evtest_kit_preset(&kit, name, state, bytes);
}

static evtest_rc publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = publish_one("books.months", &months_live.months, (uint32_t)sizeof months_live.months);
    if (result == EVTEST_OK) result = publish_one("books.book", &book_live.book, (uint32_t)sizeof book_live.book);
    if (result == EVTEST_OK) result = publish_one("books.matches", &matches_live.matches, (uint32_t)sizeof matches_live.matches);
    if (result == EVTEST_OK) result = publish_one("books.fiscal", &fiscal_live.book, (uint32_t)sizeof fiscal_live.book);
    if (result == EVTEST_OK) result = publish_one("money.ledger_shared", &ledger_live.ledger, (uint32_t)sizeof ledger_live.ledger);
    if (result == EVTEST_OK) result = publish_one("money.invoices", &invoices_live.invoices, (uint32_t)sizeof invoices_live.invoices);
    if (result == EVTEST_OK) result = publish_one("money.sales_shared", &sales_live.sales, (uint32_t)sizeof sales_live.sales);
    if (result == EVTEST_OK) result = publish_one("money.venue", &venue_live.venue, (uint32_t)sizeof venue_live.venue);
    if (result == EVTEST_OK) result = publish_one("money.bank", &bank_live.bank, (uint32_t)sizeof bank_live.bank);
    return result;
}

evtest_rc vp_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes, bool stored) {
    books_answered fixed = *answered;
    evtest_event event = {.kind = BOOKS_ANSWERED_PNL, .payload = sent, .time_us = (int64_t)1796112000 * MICROSECONDS,
                          .stored = stored};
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

bool vp_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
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

uint32_t vp_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool vp_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != BOOKS_CALL_REPLY) return false;
    return vp_render_payload(payload, head.len, text, is_error);
}

bool vp_overflowed(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != BOOKS_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.overflow != 0u;
}

const char *vp_text(const books_answered *answered, const char *tail, bool *is_error) {
    core_str_t text;
    uint32_t length = tail == NULL ? 0u : (uint32_t)strlen(tail);
    if (vp_deliver(answered, tail, length, false) != EVTEST_OK || !vp_rendered(&text, is_error)) return "(no reply)";
    return rendered;
}

const char *vp_says(const books_answered *answered, const char *tail) {
    bool is_error = true;
    return vp_text(answered, tail, &is_error);
}

bool vp_error_is(const books_answered *answered, const char *tail, const char *expected) {
    bool is_error = false;
    const char *text = vp_text(answered, tail, &is_error);
    return is_error && strcmp(text, expected) == 0;
}

bool vp_broken_reply(const books_answered *answered, const char *tail, bool stored) {
    core_str_t text;
    bool is_error = false;
    uint32_t length = tail == NULL ? 0u : (uint32_t)strlen(tail);
    if (vp_deliver(answered, tail, length, stored) != EVTEST_OK || !vp_rendered(&text, &is_error)) return false;
    return is_error && strcmp(rendered, vp_not_available) == 0;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    vp_capture *capture = out->host;
    capture->reserves++;
    if (len > sizeof capture->bytes) return NULL;
    capture->reserved_kind = kind;
    capture->reserved_bytes = len;
    return capture->bytes;
}

static void direct_commit(ev_out *out) {
    vp_capture *capture = out->host;
    capture->commits++;
}

static bool direct_without_scratch;

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_without_scratch ? 0 : (uint32_t)sizeof scratch;
    return direct_without_scratch ? NULL : scratch;
}

void vp_direct_run(const books_answered *answered, const vp_direct *given, vp_capture *capture) {
    ev_view_read reads[VP_READS] = {
        {.state = &months_live.months, .bytes = sizeof months_live.months},
        {.state = &book_live.book, .bytes = sizeof book_live.book},
        {.state = &matches_live.matches, .bytes = sizeof matches_live.matches},
        {.state = &fiscal_live.book, .bytes = sizeof fiscal_live.book},
        {.state = &ledger_live.ledger, .bytes = sizeof ledger_live.ledger},
        {.state = &invoices_live.invoices, .bytes = sizeof invoices_live.invoices},
        {.state = &sales_live.sales, .bytes = sizeof sales_live.sales},
        {.state = &venue_live.venue, .bytes = sizeof venue_live.venue},
        {.state = &bank_live.bank, .bytes = sizeof bank_live.bank}};
    ev_view view = {.tail = given->tail, .tail_bytes = given->tail_bytes, .reads = reads, .read_count = VP_READS};
    ev_head head = {.len = (uint32_t)sizeof *answered + given->tail_bytes, .kind = BOOKS_ANSWERED_PNL, .seq = 1};
    ev_out out;
    memset(capture, 0, sizeof *capture);
    direct_without_scratch = given->without_scratch;
    out = (ev_out){.reserve = direct_reserve, .commit = direct_commit, .host = capture, .scratch = direct_scratch};
    for (size_t place = 0; place < VP_READS; place++) {
        if (given->without[place]) reads[place].state = NULL;
    }
    view_pnl_module.handlers[0].handle(&view, &head, (const unsigned char *)answered, &out);
}
