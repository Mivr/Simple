#include "systems/money/invoices/view_files/tests/view_files_bench.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/evcat/evcat.h"

enum {
    AREA_BYTES = 65536,
    JOURNAL_BYTES = 16777216,
    SENT_BYTES = 88 + VFB_TEXT_MAX + 16,
    MICROSECONDS = 1000000,
    FOLD_BYTES = 1024,
    LINE_BYTES = 8192,
    WORD_BYTES = 64
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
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

static const ev_instance instances[] = {{.module = &view_files_module}};

static const ev_subsystem subsystem = {.name = "invoices", .catalog = &invoices_catalog, .instances = instances,
                                       .instance_count = 1};

static void clear_staged(void) {
    memset(&staged_invoices, 0, sizeof staged_invoices);
    memset(&staged_ledger, 0, sizeof staged_ledger);
    memset(&staged_bank, 0, sizeof staged_bank);
    memset(&staged_venue, 0, sizeof staged_venue);
    now_us = 0;
}

bool vfb_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 4,
                            .module = "invoices.view_files", .area = area, .area_bytes = sizeof area,
                            .system_number = 2};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    clear_staged();
    holding = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool vfb_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = vfb_open();
        return opened;
    }
    clear_staged();
    holding = false;
    return true;
}

evtest_kit *vfb_kit(void) {
    return &kit;
}

money_invoices_slice *vfb_invoices(void) {
    return &staged_invoices;
}

money_ledger_shared_ledger *vfb_ledger(void) {
    return &staged_ledger;
}

money_bank_bank *vfb_bank(void) {
    return &staged_bank;
}

money_venue_venue *vfb_venue(void) {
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

int64_t vfb_time_us(void) {
    return now_us;
}

void vfb_hold(bool hold) {
    holding = hold;
}

void vfb_set_now(int64_t seconds) {
    now_us = seconds * MICROSECONDS;
}

void vfb_set_time_us(int64_t time_us) {
    now_us = time_us;
}

int32_t vfb_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t vfb_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(vfb_day(date), hour * VFB_HOUR_S + minute * VFB_MINUTE_S, MONEY_INVOICES_UTC_OFFSET_S);
}

invoices_answered_files vfb_answered(uint16_t tool, uint8_t outcome) {
    invoices_answered_files answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u,
                                                            .tool = tool, .caller = CALL_CALLER_PERSON},
                                                 .starts = 0x0102030405060708u, .address = {.system = 2, .slot = 4}},
                                        .outcome = outcome};
    return answered;
}

invoices_answered_files vfb_waiting(bool include_unreadable, uint32_t offset) {
    invoices_answered_files answered = vfb_answered(VIEW_FILES_TOOL_LIST_FILES, INVOICES_OUTCOME_READ);
    answered.include_unreadable = include_unreadable ? 1u : 0u;
    answered.offset = offset;
    return answered;
}

invoices_answered_files vfb_done(uint16_t tool, uint32_t invoice, uint8_t result) {
    invoices_answered_files answered = vfb_answered(tool, INVOICES_OUTCOME_DONE);
    answered.invoice = invoice;
    answered.result = result;
    if (tool == VIEW_FILES_TOOL_SUBMIT_READING) answered.reading_state = INVOICES_READ;
    return answered;
}

invoices_answered_files vfb_refused(uint16_t tool, uint32_t invoice, uint8_t reason) {
    invoices_answered_files answered = vfb_answered(tool, INVOICES_OUTCOME_REFUSED);
    answered.invoice = invoice;
    answered.refusal = reason;
    return answered;
}

evtest_rc vfb_deliver_bytes(const invoices_answered_files *answered, const unsigned char *tail, uint32_t length) {
    evtest_event event = {.kind = INVOICES_ANSWERED_FILES, .len = sizeof *answered + length, .payload = sent,
                          .time_us = now_us, .stored = true};
    evtest_rc result = holding ? EVTEST_OK : publish();
    if (result != EVTEST_OK || length > VFB_TEXT_MAX) return result != EVTEST_OK ? result : EVTEST_ARG;
    memset(sent, 0, sizeof sent);
    memcpy(sent, answered, sizeof *answered);
    if (length > 0) memcpy(sent + sizeof *answered, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

static size_t put_part(unsigned char *target, size_t used, const char *part) {
    size_t length = part == NULL ? 0u : strlen(part);
    if (length > 0u) memcpy(target + used, part, length);
    return length;
}

evtest_rc vfb_deliver(const invoices_answered_files *answered, const vfb_tail *given) {
    invoices_answered_files fixed = *answered;
    static unsigned char tail[VFB_TEXT_MAX];
    size_t text_bytes = given->text == NULL ? 0u : strlen(given->text);
    size_t path_bytes = given->path == NULL ? 0u : strlen(given->path);
    size_t drive_bytes = given->drive_id == NULL ? 0u : strlen(given->drive_id);
    if (text_bytes + path_bytes + drive_bytes > sizeof tail) return EVTEST_ARG;
    fixed.text_bytes = (uint16_t)text_bytes;
    fixed.path_len = (uint16_t)path_bytes;
    fixed.drive_id_len = (uint16_t)drive_bytes;
    (void)put_part(tail, 0, given->text);
    (void)put_part(tail, text_bytes, given->path);
    (void)put_part(tail, text_bytes + path_bytes, given->drive_id);
    return vfb_deliver_bytes(&fixed, tail, (uint32_t)(text_bytes + path_bytes + drive_bytes));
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

bool vfb_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != INVOICES_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

const char *vfb_run(const invoices_answered_files *answered, const vfb_tail *tail, bool *is_error) {
    core_str_t shown;
    *is_error = false;
    if (vfb_deliver(answered, tail) != EVTEST_OK || !vfb_rendered(&shown, is_error)) return "(no reply)";
    return rendered;
}

const char *vfb_ok_with(const invoices_answered_files *answered, const vfb_tail *tail) {
    bool is_error = false;
    const char *text = vfb_run(answered, tail, &is_error);
    return is_error ? "(error)" : text;
}

const char *vfb_error_with(const invoices_answered_files *answered, const vfb_tail *tail) {
    bool is_error = false;
    const char *text = vfb_run(answered, tail, &is_error);
    return is_error ? text : "(not an error)";
}

const char *vfb_ok(const invoices_answered_files *answered) {
    vfb_tail none = {0};
    return vfb_ok_with(answered, &none);
}

const char *vfb_error(const invoices_answered_files *answered) {
    vfb_tail none = {0};
    return vfb_error_with(answered, &none);
}

const char *vfb_text(void) {
    return rendered;
}

size_t vfb_text_bytes(void) {
    return strlen(rendered);
}

bool vfb_is_error(void) {
    core_str_t text;
    bool is_error = false;
    return vfb_rendered(&text, &is_error) && is_error;
}

bool vfb_has(const char *part) {
    if (strstr(rendered, part) == NULL && getenv("VFB_DEBUG") != NULL) (void)fprintf(stderr, "---\n%s---\n", rendered);
    return strstr(rendered, part) != NULL;
}

bool vfb_starts(const char *prefix) {
    return strncmp(rendered, prefix, strlen(prefix)) == 0;
}

const char *vfb_line(size_t line) {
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

size_t vfb_lines(void) {
    size_t lines = 0;
    for (size_t position = 0; rendered[position] != 0; position++) {
        if (rendered[position] == '\n') lines++;
    }
    return lines;
}

bool vfb_payload_is(const unsigned char *payload, uint32_t bytes, const vfb_reply *reply, core_str_t text) {
    core_str_t shown;
    bool is_error = false;
    if (!render_payload(payload, bytes, &shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != text.len) return false;
    return text.len == 0u || memcmp(shown.ptr, text.ptr, text.len) == 0;
}

bool vfb_reply_is(const invoices_answered_files *answered, const vfb_tail *tail, const vfb_reply *reply) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (vfb_deliver(answered, tail) != EVTEST_OK || !vfb_rendered(&shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    vfb_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    vfb_direct_run *run = out->host;
    run->commits++;
}

void vfb_direct(const invoices_answered_files *answered, const char *tail, uint32_t tail_bytes, vfb_direct_run *run) {
    ev_view_read reads[4] = {{.state = &staged_invoices, .bytes = sizeof staged_invoices},
                             {.state = &staged_ledger, .bytes = sizeof staged_ledger},
                             {.state = &staged_bank, .bytes = sizeof staged_bank},
                             {.state = &staged_venue, .bytes = sizeof staged_venue}};
    uint32_t read_count = 4u - (run->reads_missing > 4u ? 4u : run->reads_missing);
    uint32_t reads_missing = run->reads_missing;
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = reads, .read_count = read_count};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run};
    unsigned char payload[sizeof *answered];
    ev_head head = {.len = (uint32_t)sizeof *answered + tail_bytes, .kind = INVOICES_ANSWERED_FILES, .seq = 1, .time_us = now_us};
    memcpy(payload, answered, sizeof payload);
    memset(run, 0, sizeof *run);
    run->reads_missing = reads_missing;
    view_files_module.handlers[0].handle(&view, &head, payload, &out);
}

bool vfb_direct_text(const vfb_direct_run *run, core_str_t *text, bool *is_error) {
    return run->reserves == 1u && run->commits == 1u && run->reserved_kind == INVOICES_CALL_REPLY &&
           render_payload(run->bytes, run->reserved_bytes, text, is_error);
}
