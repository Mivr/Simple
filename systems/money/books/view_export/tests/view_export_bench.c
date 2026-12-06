#include "systems/money/books/view_export/tests/view_export_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 16777216, STEP_BYTES = 65536, SENT_BYTES = 8192, MICROSECONDS = 1000000 };

const char export_not_available[] = "the month-end tools are not available.\n";

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(view_export_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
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
    {.module = &view_export_module},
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
                            .module = "books.view_export", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = EXPORT_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool export_open(void) {
    memset(&book_live, 0, sizeof book_live);
    memset(&matches_live, 0, sizeof matches_live);
    memset(&fiscal_live, 0, sizeof fiscal_live);
    memset(&months_live, 0, sizeof months_live);
    memset(&ledger_live, 0, sizeof ledger_live);
    memset(&invoices_live, 0, sizeof invoices_live);
    memset(&sales_live, 0, sizeof sales_live);
    memset(&venue_live, 0, sizeof venue_live);
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    return opened;
}

evtest_kit *export_kit(void) {
    return &kit;
}

bankbook_book *export_book(void) {
    return &book_live.book;
}

monthend_months *export_months(void) {
    return &months_live.months;
}

recon_matches *export_matches(void) {
    return &matches_live.matches;
}

fiscal_book *export_fiscal(void) {
    return &fiscal_live.book;
}

money_ledger_shared_ledger *export_ledger(void) {
    return &ledger_live.ledger;
}

money_invoices_slice *export_invoices(void) {
    return &invoices_live.invoices;
}

money_sales_shared_sales *export_sales(void) {
    return &sales_live.sales;
}

money_venue_venue *export_venue(void) {
    return &venue_live.venue;
}

int32_t export_day(const char *text) {
    int32_t day = 0;
    if (text == NULL || !eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int64_t export_utc(const char *day, int32_t second) {
    return eutime_local_to_utc(export_day(day), second, VIEW_EXPORT_UTC_OFFSET_S);
}

books_answered export_answered(uint16_t tool, uint8_t outcome) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = (call_request){.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool,
                                              .caller = CALL_CALLER_PERSON},
                                   .starts = 0x1112131415161718u, .address = {.system = EXPORT_SYSTEM, .slot = EXPORT_SLOT}};
    answered.outcome = outcome;
    return answered;
}

books_answered export_read(const char *month, uint8_t part, uint32_t offset) {
    books_answered answered = export_answered(VIEW_EXPORT_TOOL, BOOKS_OUTCOME_READ);
    answered.month_day = export_day(month);
    answered.month_given = 1;
    answered.part = part;
    answered.offset = offset;
    return answered;
}

books_answered export_refused(const char *month) {
    books_answered answered = export_answered(VIEW_EXPORT_TOOL, BOOKS_OUTCOME_REFUSED);
    answered.reason = BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    answered.month_day = export_day(month);
    answered.month_given = 1;
    answered.part = BOOKS_PART_CASH;
    return answered;
}

static evtest_rc publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = evtest_kit_preset(&kit, "books.book", &book_live.book, sizeof book_live.book);
    if (result == EVTEST_OK) result = evtest_kit_preset(&kit, "books.months", &months_live.months, sizeof months_live.months);
    if (result == EVTEST_OK) result = evtest_kit_preset(&kit, "books.matches", &matches_live.matches, sizeof matches_live.matches);
    if (result == EVTEST_OK) result = evtest_kit_preset(&kit, "books.fiscal", &fiscal_live.book, sizeof fiscal_live.book);
    if (result == EVTEST_OK) result = evtest_kit_preset(&kit, "money.ledger_shared", &ledger_live.ledger, sizeof ledger_live.ledger);
    if (result == EVTEST_OK) {
        result = evtest_kit_preset(&kit, "money.invoices", &invoices_live.invoices, sizeof invoices_live.invoices);
    }
    if (result == EVTEST_OK) result = evtest_kit_preset(&kit, "money.sales_shared", &sales_live.sales, sizeof sales_live.sales);
    if (result != EVTEST_OK) return result;
    return evtest_kit_preset(&kit, "money.venue", &venue_live.venue, sizeof venue_live.venue);
}

evtest_rc export_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes) {
    books_answered fixed = *answered;
    evtest_event event = {.kind = BOOKS_ANSWERED_EXPORT, .payload = sent, .time_us = (int64_t)1796112000 * MICROSECONDS};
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

bool export_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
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

uint32_t export_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool export_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != BOOKS_CALL_REPLY) return false;
    return export_render_payload(payload, head.len, text, is_error);
}

const char *export_text(const books_answered *answered, const char *tail, bool *is_error) {
    core_str_t text;
    if (export_deliver(answered, tail, (uint32_t)strlen(tail)) != EVTEST_OK || !export_rendered(&text, is_error)) {
        return "(no reply)";
    }
    return rendered;
}

const char *export_says(const books_answered *answered) {
    bool is_error = true;
    const char *text = export_text(answered, "", &is_error);
    return is_error ? "(an error)" : text;
}

bool export_error_is(const books_answered *answered, const char *tail, const char *expected) {
    bool is_error = false;
    const char *text = export_text(answered, tail, &is_error);
    return is_error && strcmp(text, expected) == 0;
}

bool export_broken_reply(const books_answered *answered, const char *tail) {
    return export_error_is(answered, tail, export_not_available);
}

const char *export_row(const char *text, size_t index) {
    static char row[EXPORT_ROW_MAX];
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

size_t export_rows(const char *text) {
    size_t count = 0;
    for (const char *cursor = text; *cursor != '\0'; cursor++) {
        if (*cursor == '\n') count++;
    }
    return count;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    export_capture *capture = out->host;
    capture->reserves++;
    if (len > sizeof capture->bytes) return NULL;
    capture->reserved_kind = kind;
    capture->reserved_bytes = len;
    return capture->bytes;
}

static void direct_commit(ev_out *out) {
    export_capture *capture = out->host;
    capture->commits++;
}

static bool direct_without_scratch;

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_without_scratch ? 0 : (uint32_t)sizeof scratch;
    return direct_without_scratch ? NULL : scratch;
}

static const void *direct_state(const export_direct *given, uint8_t index, const void *state) {
    return given->without == index + 1u ? NULL : state;
}

void export_direct_run(const books_answered *answered, const export_direct *given, export_capture *capture) {
    const ev_view_read reads[8] = {
        {.state = direct_state(given, 0, &months_live.months), .bytes = sizeof months_live.months},
        {.state = direct_state(given, 1, &book_live.book), .bytes = sizeof book_live.book},
        {.state = direct_state(given, 2, &matches_live.matches), .bytes = sizeof matches_live.matches},
        {.state = direct_state(given, 3, &fiscal_live.book), .bytes = sizeof fiscal_live.book},
        {.state = direct_state(given, 4, &ledger_live.ledger), .bytes = sizeof ledger_live.ledger},
        {.state = direct_state(given, 5, &invoices_live.invoices), .bytes = sizeof invoices_live.invoices},
        {.state = direct_state(given, 6, &sales_live.sales), .bytes = sizeof sales_live.sales},
        {.state = direct_state(given, 7, &venue_live.venue), .bytes = sizeof venue_live.venue}};
    ev_view view = {.tail = given->tail, .tail_bytes = given->tail_bytes, .reads = reads, .read_count = 8};
    ev_head head = {.len = (uint32_t)sizeof *answered + given->tail_bytes, .kind = BOOKS_ANSWERED_EXPORT, .seq = 1,
                    .time_us = (int64_t)1796112000 * MICROSECONDS};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = capture, .scratch = direct_scratch};
    memset(capture, 0, sizeof *capture);
    direct_without_scratch = given->without_scratch;
    view_export_module.handlers[0].handle(&view, &head, (const unsigned char *)answered, &out);
}
