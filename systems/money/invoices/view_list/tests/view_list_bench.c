#include "systems/money/invoices/view_list/tests/view_list_bench.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/evcat/evcat.h"

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 16777216,
    SENT_BYTES = 88 + VLB_TEXT_MAX + 16,
    MICROSECONDS = 1000000,
    FOLD_BYTES = 1024,
    LINE_BYTES = 8192,
    WORD_BYTES = 64
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(view_list_scratch)];
static char rendered[ROWS_TEXT_MAX + 1];
static char line_text[LINE_BYTES];
static money_invoices_state invoices_instance;
static money_ledger_shared_state ledger_instance;
static money_bank_state bank_instance;
static money_venue_state venue_instance;
static money_invoices_slice staged_invoices;
static money_ledger_shared_ledger staged_ledger;
static money_bank_bank staged_bank;
static money_venue_venue staged_venue;
static int64_t now_us;
static bool holding;
static evtest_kit kit;

static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .offset = 0, .bytes = sizeof(money_ledger_shared_ledger)},
};
static const ev_module ledger_stand_in = {.name = "money.ledger_shared", .selectors = ledger_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(money_ledger_shared_state)};
static const ev_selector bank_selectors[] = {{.name = "money.bank", .offset = 0, .bytes = sizeof(money_bank_bank)}};
static const ev_module bank_stand_in = {.name = "money.bank", .selectors = bank_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_bank_state)};
static const ev_selector venue_selectors[] = {{.name = "money.venue", .offset = 0, .bytes = sizeof(money_venue_venue)}};
static const ev_module venue_stand_in = {.name = "money.venue", .selectors = venue_selectors, .selector_count = 1,
                                         .state_bytes = sizeof(money_venue_state)};

static const ev_instance shared[] = {
    {.module = &money_invoices_module, .state = &invoices_instance, .state_bytes = sizeof invoices_instance},
    {.module = &ledger_stand_in, .state = &ledger_instance, .state_bytes = sizeof ledger_instance},
    {.module = &bank_stand_in, .state = &bank_instance, .state_bytes = sizeof bank_instance},
    {.module = &venue_stand_in, .state = &venue_instance, .state_bytes = sizeof venue_instance},
};

static const ev_instance instances[] = {{.module = &view_list_module}};

static const ev_subsystem subsystem = {.name = "invoices", .catalog = &invoices_catalog, .instances = instances,
                                       .instance_count = 1};

static void clear_staged(void) {
    memset(&staged_invoices, 0, sizeof staged_invoices);
    memset(&staged_ledger, 0, sizeof staged_ledger);
    memset(&staged_bank, 0, sizeof staged_bank);
    memset(&staged_venue, 0, sizeof staged_venue);
    now_us = 0;
}

bool vlb_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 4,
                            .module = "invoices.view_list", .area = area, .area_bytes = sizeof area,
                            .system_number = 2, .scratch = scratch, .scratch_bytes = sizeof scratch};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    clear_staged();
    holding = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool vlb_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = vlb_open();
        return opened;
    }
    clear_staged();
    holding = false;
    return true;
}

evtest_kit *vlb_kit(void) {
    return &kit;
}

money_invoices_slice *vlb_invoices(void) {
    return &staged_invoices;
}

money_ledger_shared_ledger *vlb_ledger(void) {
    return &staged_ledger;
}

money_bank_bank *vlb_bank(void) {
    return &staged_bank;
}

money_venue_venue *vlb_venue(void) {
    return &staged_venue;
}

static evtest_rc publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = evtest_kit_preset(&kit, "money.invoices", &staged_invoices, sizeof staged_invoices);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.ledger_shared", &staged_ledger, sizeof staged_ledger);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.bank", &staged_bank, sizeof staged_bank);
    if (result != EVTEST_OK) return result;
    return evtest_kit_preset(&kit, "money.venue", &staged_venue, sizeof staged_venue);
}

int64_t vlb_time_us(void) {
    return now_us;
}

void vlb_hold(bool hold) {
    holding = hold;
}

void vlb_set_now(int64_t seconds) {
    now_us = seconds * MICROSECONDS;
}

void vlb_set_time_us(int64_t time_us) {
    now_us = time_us;
}

int32_t vlb_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t vlb_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(vlb_day(date), hour * VLB_HOUR_S + minute * VLB_MINUTE_S, MONEY_INVOICES_UTC_OFFSET_S);
}

invoices_answered_list vlb_answered(uint16_t tool, uint8_t outcome) {
    invoices_answered_list answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u,
                                                           .tool = tool, .caller = CALL_CALLER_PERSON},
                                                .starts = 0x0102030405060708u, .address = {.system = 2, .slot = 4}},
                                       .outcome = outcome};
    return answered;
}

invoices_answered_list vlb_list(uint8_t status, const char *from_date, const char *to_date, uint32_t offset) {
    invoices_answered_list answered = vlb_answered(VIEW_LIST_TOOL_LIST, INVOICES_OUTCOME_READ);
    answered.status = status;
    answered.from_day = from_date == NULL ? 0 : vlb_day(from_date);
    answered.to_day = to_date == NULL ? 0 : vlb_day(to_date);
    answered.offset = offset;
    return answered;
}

invoices_answered_list vlb_get_invoice(uint32_t invoice) {
    invoices_answered_list answered = vlb_answered(VIEW_LIST_TOOL_GET, INVOICES_OUTCOME_READ);
    answered.invoice = invoice;
    return answered;
}

invoices_answered_list vlb_get_md5(uint32_t invoice, uint8_t last_byte) {
    invoices_answered_list answered = vlb_get_invoice(invoice);
    answered.by_md5 = 1;
    memset(answered.checksum, 0, sizeof answered.checksum);
    answered.checksum[INVOICES_CHECKSUM_BYTES - 1u] = last_byte;
    return answered;
}

invoices_answered_list vlb_done(uint16_t tool, uint32_t invoice) {
    invoices_answered_list answered = vlb_answered(tool, INVOICES_OUTCOME_DONE);
    answered.invoice = invoice;
    answered.result = INVOICES_RESULT_DONE;
    return answered;
}

invoices_answered_list vlb_refused(uint16_t tool, uint32_t invoice, uint8_t reason) {
    invoices_answered_list answered = vlb_answered(tool, INVOICES_OUTCOME_REFUSED);
    answered.invoice = invoice;
    answered.refusal = reason;
    return answered;
}

evtest_rc vlb_deliver_bytes(const invoices_answered_list *answered, const unsigned char *tail, uint32_t length) {
    evtest_event event = {.kind = INVOICES_ANSWERED_LIST, .len = sizeof *answered + length, .payload = sent,
                          .time_us = now_us, .stored = true};
    evtest_rc result = holding ? EVTEST_OK : publish();
    if (result != EVTEST_OK || length > VLB_TEXT_MAX) return result != EVTEST_OK ? result : EVTEST_ARG;
    memset(sent, 0, sizeof sent);
    memcpy(sent, answered, sizeof *answered);
    if (length > 0) memcpy(sent + sizeof *answered, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc vlb_deliver(const invoices_answered_list *answered, const char *text, const char *supplier) {
    invoices_answered_list fixed = *answered;
    static unsigned char tail[VLB_TEXT_MAX];
    size_t text_bytes = text == NULL ? 0u : strlen(text);
    size_t supplier_bytes = supplier == NULL ? 0u : strlen(supplier);
    if (text_bytes + supplier_bytes > sizeof tail) return EVTEST_ARG;
    fixed.text_bytes = (uint16_t)text_bytes;
    fixed.supplier_bytes = (uint16_t)supplier_bytes;
    if (text_bytes > 0u) memcpy(tail, text, text_bytes);
    if (supplier_bytes > 0u) memcpy(tail + text_bytes, supplier, supplier_bytes);
    return vlb_deliver_bytes(&fixed, tail, (uint32_t)(text_bytes + supplier_bytes));
}

static bool render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x1122334455667788u || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool vlb_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != INVOICES_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

const char *vlb_run(const invoices_answered_list *answered, const char *text, bool *is_error) {
    core_str_t shown;
    *is_error = false;
    if (vlb_deliver(answered, text, NULL) != EVTEST_OK || !vlb_rendered(&shown, is_error)) return "(no reply)";
    return rendered;
}

const char *vlb_ok(const invoices_answered_list *answered) {
    bool is_error = false;
    const char *text = vlb_run(answered, "", &is_error);
    return is_error ? "(error)" : text;
}

const char *vlb_listed(const invoices_answered_list *answered, const char *supplier) {
    core_str_t shown;
    bool is_error = false;
    if (vlb_deliver(answered, "", supplier) != EVTEST_OK || !vlb_rendered(&shown, &is_error)) return "(no reply)";
    return is_error ? "(error)" : rendered;
}

const char *vlb_error(const invoices_answered_list *answered) {
    bool is_error = false;
    const char *text = vlb_run(answered, "", &is_error);
    return is_error ? text : "(not an error)";
}

const char *vlb_text(void) {
    return rendered;
}

size_t vlb_text_bytes(void) {
    return strlen(rendered);
}

bool vlb_is_error(void) {
    core_str_t text;
    bool is_error = false;
    return vlb_rendered(&text, &is_error) && is_error;
}

bool vlb_has(const char *part) {
    if (strstr(rendered, part) == NULL && getenv("VLB_DEBUG") != NULL) (void)fprintf(stderr, "---\n%s---\n", rendered);
    return strstr(rendered, part) != NULL;
}

bool vlb_starts(const char *prefix) {
    return strncmp(rendered, prefix, strlen(prefix)) == 0;
}

const char *vlb_line(size_t line) {
    size_t position = 0;
    size_t written = 0;
    while (line > 0 && rendered[position] != 0) {
        if (rendered[position++] == '\n') line--;
    }
    while (rendered[position] != 0 && rendered[position] != '\n' && written + 1u < sizeof line_text) {
        line_text[written++] = rendered[position++];
    }
    line_text[written] = 0;
    return line_text;
}

size_t vlb_lines(void) {
    size_t lines = 0;
    for (size_t position = 0; rendered[position] != 0; position++) {
        if (rendered[position] == '\n') lines++;
    }
    return lines;
}

bool vlb_payload_is(const unsigned char *payload, uint32_t bytes, const vlb_reply *reply, core_str_t text) {
    core_str_t shown;
    bool is_error = false;
    if (!render_payload(payload, bytes, &shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != text.len) return false;
    return text.len == 0u || memcmp(shown.ptr, text.ptr, text.len) == 0;
}

bool vlb_reply_is(const invoices_answered_list *answered, const char *text, const vlb_reply *reply) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (vlb_deliver(answered, text, NULL) != EVTEST_OK || !vlb_rendered(&shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    vlb_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    vlb_direct_run *run = out->host;
    run->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    vlb_direct_run *run = out->host;
    *bytes = run->with_scratch ? (uint32_t)sizeof scratch : 0u;
    if (!run->with_scratch) return NULL;
    memset(scratch, 0, sizeof scratch);
    return scratch;
}

void vlb_direct(const invoices_answered_list *answered, const char *tail, uint32_t tail_bytes, vlb_direct_run *run) {
    ev_view_read reads[4] = {{.state = &staged_invoices, .bytes = sizeof staged_invoices},
                             {.state = &staged_ledger, .bytes = sizeof staged_ledger},
                             {.state = &staged_bank, .bytes = sizeof staged_bank},
                             {.state = &staged_venue, .bytes = sizeof staged_venue}};
    uint32_t read_count = 4u - (run->reads_missing > 4u ? 4u : run->reads_missing);
    uint32_t reads_missing = run->reads_missing;
    bool with_scratch = run->with_scratch;
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = reads, .read_count = read_count};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run, .scratch = direct_scratch};
    unsigned char payload[sizeof *answered];
    ev_head head = {.len = (uint32_t)sizeof *answered + tail_bytes, .kind = INVOICES_ANSWERED_LIST, .seq = 1, .time_us = now_us};
    memcpy(payload, answered, sizeof payload);
    memset(run, 0, sizeof *run);
    run->reads_missing = reads_missing;
    run->with_scratch = with_scratch;
    view_list_module.handlers[0].handle(&view, &head, payload, &out);
}

bool vlb_direct_text(const vlb_direct_run *run, core_str_t *text, bool *is_error) {
    return run->reserves == 1u && run->commits == 1u && run->reserved_kind == INVOICES_CALL_REPLY &&
           render_payload(run->bytes, run->reserved_bytes, text, is_error);
}
