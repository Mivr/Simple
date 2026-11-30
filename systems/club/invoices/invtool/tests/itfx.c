#include "systems/club/invoices/invtool/tests/itfx.h"

#include <stdio.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/notify/alerts/alerts.h"

enum {
    MEMORY_BYTES = 16777216,
    ARENA_BYTES = 262144,
    LOG_RING = 1024,
    FACTS_CAP = 8,
    LINE_CAP = 8192,
    ARGS_CAP = 2048,
    MODULES = 7
};

const char itfx_iban[] = "BG31XMPL96611012345678";
const char itfx_iban_other[] = "BG70XMPL96611087654321";

static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static hub_sink_t g_sink;
static club_sink_t g_real_sink;
static club_call_t g_call;
static invtool_ctx_t g_ctx;
static char g_text[ITFX_TEXT_CAP];
static core_buf_t g_buffer;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static ev_t g_log[LOG_RING];
static size_t g_log_size;
static ev_t g_facts[FACTS_CAP];
static uint32_t g_submits;
static uint32_t g_fail_at;
static uint16_t g_forge_command;
static uint8_t g_forge_reason;
static uint16_t g_silent_command;
static uint32_t g_refuse_part;
static uint8_t g_refuse_reason;
static uint32_t g_parts_seen;
static uint8_t g_missing_slice = ITFX_NO_SLICE;
static char g_line[LINE_CAP];
static char g_args[ARGS_CAP];
static const club_module_t *const g_modules[MODULES] = {&people_module, &sales_module,  &cardpay_module,
                                                        &alerts_module, &payreq_module, &ledger_module,
                                                        &invoices_module};

static bool keep_facts(void *ctx, const ev_t *facts, size_t count) {
    size_t position;
    (void)ctx;
    for (position = 0; position < count; position++) g_log[(g_log_size++) % LOG_RING] = facts[position];
    return true;
}

static void drop_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    (void)signal;
}

static club_submit_rc_t forge(ev_t *facts, size_t cap, size_t *n_facts, uint16_t command, uint8_t reason) {
    invoices_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = command;
    rejected.reason = reason;
    if (cap == 0 || !ev_put(&facts[0], hub_type(&g_hub, INVOICES_REJECTED), &rejected, sizeof rejected)) {
        return CLUB_SUBMIT_FAILED;
    }
    *n_facts = 1;
    return CLUB_SUBMIT_OK;
}

static bool part_refused(uint16_t type) {
    if (type != INVOICES_PUT_TEXT) return false;
    g_parts_seen++;
    return g_refuse_part != 0 && g_parts_seen == g_refuse_part;
}

static club_submit_rc_t fake_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    uint16_t type = command == NULL ? 0 : command->h.type;
    (void)ctx;
    *n_facts = 0;
    g_submits++;
    if (g_submits == g_fail_at) return CLUB_SUBMIT_FAILED;
    if (type != 0 && type == g_silent_command) return CLUB_SUBMIT_OK;
    if (type != 0 && type == g_forge_command) return forge(facts, cap, n_facts, type, g_forge_reason);
    if (part_refused(type)) return forge(facts, cap, n_facts, type, g_refuse_reason);
    return g_real_sink.submit(g_real_sink.ctx, command, facts, cap, n_facts);
}

static const void *slice_of(void *ctx, uint8_t slice) {
    (void)ctx;
    if (slice == g_missing_slice) return NULL;
    return hub_slice(&g_hub, slice);
}

static club_env_t env_of(void) {
    club_env_t env;
    env.slices.ctx = NULL;
    env.slices.slice = slice_of;
    env.sink.ctx = NULL;
    env.sink.submit = fake_submit;
    env.call = &g_call;
    return env;
}

invtool_ctx_t *itfx_ctx(void) {
    return &g_ctx;
}

bool itfx_bind_without(uint8_t slice) {
    club_env_t env;
    bool bound;
    g_missing_slice = slice;
    env = env_of();
    bound = invtool_toolset.bind(&g_ctx, &env);
    g_missing_slice = ITFX_NO_SLICE;
    return bound;
}

static bool add_person(const char *email, const char *name) {
    club_env_t env = env_of();
    ev_t command;
    size_t n_facts = 0, position;
    memset(&command, 0, sizeof command);
    if (!people_make_add(&command, core_str_from_cstr(email), core_str_from_cstr(name))) return false;
    if (club_submit(&env, &command, g_facts, FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return false;
    for (position = 0; position < n_facts; position++) {
        if (g_facts[position].h.type == PEOPLE_REJECTED) return false;
    }
    return true;
}

static void reset_fakes(void) {
    g_log_size = 0;
    g_submits = 0;
    g_fail_at = 0;
    g_forge_command = 0;
    g_silent_command = 0;
    g_refuse_part = 0;
    g_parts_seen = 0;
}

bool itfx_open(int64_t now_utc) {
    club_env_t env;
    g_sink.hub = &g_hub;
    g_sink.out.ctx = NULL;
    g_sink.out.facts = keep_facts;
    g_sink.out.signal = drop_signal;
    g_real_sink = hub_sink(&g_sink);
    g_call.person = ITFX_ANA;
    g_call.now_utc = now_utc;
    reset_fakes();
    if (hub_open(&g_hub, g_modules, MODULES, g_memory, sizeof g_memory, NULL) != HUB_OK) return false;
    env = env_of();
    if (!invtool_toolset.bind(&g_ctx, &env)) return false;
    if (!add_person("ana@example.test", "Ana Petrova") || !add_person("boris@example.test", "Boris Kolev") ||
        !add_person("vera@example.test", "Вера Иванова")) {
        return false;
    }
    reset_fakes();
    return true;
}

void itfx_set_now(int64_t now_utc) {
    g_call.now_utc = now_utc;
}

void itfx_set_caller(uint32_t person) {
    g_call.person = person;
}

int32_t itfx_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t itfx_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(itfx_day(date), hour * 3600 + minute * 60, CLUB_UTC_OFFSET_S);
}

static const mcp_tool_t *tool_named(const char *name) {
    size_t position;
    for (position = 0; position < invtool_toolset.n_tools; position++) {
        const mcp_tool_t *tool = &invtool_toolset.tools[position];
        if (core_str_eq(tool->name, core_str_from_cstr(name))) return tool;
    }
    return NULL;
}

const char *itfx_call(const char *tool, const char *arguments, bool *is_error) {
    const mcp_tool_t *found = tool_named(tool);
    const json_value_t *args = NULL;
    core_arena_t arena;
    *is_error = false;
    if (!core_buf_init(&g_buffer, g_text, sizeof g_text)) return "(no buffer)";
    if (found == NULL || !core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory)) return "(no such tool)";
    if (arguments != NULL && json_parse(&arena, core_str_from_cstr(arguments), NULL, &args, NULL) != JSON_OK) {
        return "(arguments are not JSON)";
    }
    if (!found->call(&g_ctx, args, &g_buffer, is_error)) return "(the tool failed)";
    return core_buf_cstr(&g_buffer);
}

const char *itfx_ok(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = itfx_call(tool, arguments, &is_error);
    return is_error ? "(error)" : text;
}

const char *itfx_error(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = itfx_call(tool, arguments, &is_error);
    return is_error ? text : "(not an error)";
}

size_t itfx_text_len(void) {
    return core_buf_len(&g_buffer);
}

const char *itfx_line(const char *text, size_t line) {
    size_t position = 0, written;
    while (line > 0 && text[position] != 0) {
        if (text[position++] == '\n') line--;
    }
    for (written = 0; text[position] != 0 && text[position] != '\n' && written + 1u < sizeof g_line; written++) {
        g_line[written] = text[position++];
    }
    g_line[written] = 0;
    return g_line;
}

size_t itfx_lines(const char *text) {
    size_t position, lines = 0;
    for (position = 0; text[position] != 0; position++) {
        if (text[position] == '\n') lines++;
    }
    return lines;
}

bool itfx_starts(const char *text, const char *prefix) {
    return strncmp(text, prefix, strlen(prefix)) == 0;
}

uint32_t itfx_file(const char *arguments) {
    bool is_error = false;
    (void)itfx_call("submit_invoice_file", arguments, &is_error);
    return is_error ? 0 : g_ctx.invoices->n_records;
}

uint32_t itfx_filler(uint32_t seed) {
    int written = snprintf(g_args, sizeof g_args,
                           "{\"drive_file_id\":\"1Fill%08X\",\"path\":\"inbox/filler_%u.pdf\",\"md5\":\"%032X\","
                           "\"size_bytes\":%u,\"mime_type\":\"application/pdf\"}",
                           (unsigned)seed, (unsigned)seed, (unsigned)seed, (unsigned)(1000u + seed));
    if (written <= 0 || (size_t)written >= sizeof g_args) return 0;
    return itfx_file(g_args);
}

bool itfx_fillers(size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (itfx_filler(0x10000000u + (uint32_t)g_ctx.invoices->n_records) == 0) return false;
    }
    return true;
}

uint32_t itfx_invoice(uint32_t seed, const char *eik, const char *issue_date, const char *gross,
                      const char *extra) {
    uint32_t invoice = itfx_filler(seed);
    bool is_error = false, own_currency = strstr(extra, "\"currency\"") != NULL;
    int written;
    if (invoice == 0) return 0;
    written = snprintf(g_args, sizeof g_args,
                       "{\"invoice_id\":%u,\"outcome\":\"read\",\"supplier_name\":\"Supplier %u\","
                       "\"supplier_eik\":\"%s\",\"invoice_number\":\"N%u\",\"issue_date\":\"%s\","
                       "\"gross\":%s%s%s%s}",
                       (unsigned)invoice, (unsigned)seed, eik, (unsigned)seed, issue_date, gross,
                       own_currency ? "" : ",\"currency\":\"EUR\"", extra[0] == 0 ? "" : ",", extra);
    if (written <= 0 || (size_t)written >= sizeof g_args) return 0;
    if (!itfx_starts(itfx_call("submit_invoice_reading", g_args, &is_error), "Recorded")) return 0;
    return is_error ? 0 : invoice;
}

static bool replay(uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    memset(&fact, 0, sizeof fact);
    return ev_put(&fact, hub_type(&g_hub, type), payload, bytes) && hub_replay(&g_hub, &fact) == HUB_OK;
}

bool itfx_bulk_files(size_t count) {
    invoices_file_t file;
    size_t position;
    for (position = 0; position < count; position++) {
        memset(&file, 0, sizeof file);
        file.invoice = g_ctx.invoices->n_records + 1u;
        file.size = 1;
        file.seen_utc = itfx_local("2026-11-01", 12, 0);
        file.checksum[0] = 0xEE;
        memcpy(file.checksum + 1, &file.invoice, sizeof file.invoice);
        file.mime = INVOICES_MIME_PDF;
        if (!replay(INVOICES_FILE_ADDED, &file, sizeof file) || g_ctx.invoices->n_records != file.invoice) return false;
    }
    return true;
}

uint32_t itfx_cash(int32_t night, int32_t cents, uint8_t direction, uint8_t kind, const char *counterparty) {
    ledger_entry_t entry;
    size_t length = strlen(counterparty);
    memset(&entry, 0, sizeof entry);
    entry.entry = g_ctx.ledger->n_entries + 1u;
    entry.night = night;
    entry.amount_cents = cents;
    entry.recorded_by = ITFX_BORIS;
    entry.recorded_utc = itfx_local("2026-11-01", 12, 0);
    entry.direction = direction;
    entry.kind = kind;
    entry.category = ledger_default_category(kind);
    memcpy(entry.counterparty, counterparty, length < LEDGER_COUNTERPARTY_MAX ? length : LEDGER_COUNTERPARTY_MAX);
    if (!replay(LEDGER_ENTRY_ADDED, &entry, sizeof entry) || g_ctx.ledger->n_entries != entry.entry) return 0;
    return entry.entry;
}

bool itfx_cash_fillers(size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (itfx_cash(itfx_day("2026-10-01"), 100 + (int32_t)position, LEDGER_IN, LEDGER_KIND_INCOME, "Bar") == 0) {
            return false;
        }
    }
    return true;
}

bool itfx_void_cash(uint32_t entry) {
    ledger_void_t voiding;
    memset(&voiding, 0, sizeof voiding);
    voiding.entry = entry;
    voiding.voided_by = ITFX_BORIS;
    voiding.voided_utc = itfx_local("2026-12-01", 12, 0);
    voiding.number = (uint16_t)(g_ctx.ledger->n_voids + 1u);
    voiding.reason_len = 5;
    memcpy(voiding.reason, "wrong", 5);
    return replay(LEDGER_ENTRY_VOIDED, &voiding, sizeof voiding) &&
           (ledger_entry(g_ctx.ledger, entry)->flags & LEDGER_FLAG_VOIDED) != 0;
}

static const payreq_slice_t *requests(void) {
    return hub_slice(&g_hub, PAYREQ_SLICE);
}

uint32_t itfx_request(int32_t cents, int32_t due_day) {
    payreq_request_t request;
    memset(&request, 0, sizeof request);
    request.request = requests()->n_requests + 1u;
    request.requested_by = ITFX_BORIS;
    request.requested_utc = itfx_local("2026-11-01", 12, 0);
    request.amount_cents = cents;
    request.due_day = due_day;
    request.reason_len = 4;
    request.iban_len = (uint8_t)strlen(itfx_iban);
    memcpy(request.iban, itfx_iban, strlen(itfx_iban));
    if (!replay(PAYREQ_ADDED, &request, sizeof request) || requests()->n_requests != request.request) return 0;
    return request.request;
}

bool itfx_requests(size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (itfx_request(1000, itfx_day("2026-12-31")) == 0) return false;
    }
    return true;
}

bool itfx_pay_request(uint32_t request) {
    payreq_paid_t paid;
    memset(&paid, 0, sizeof paid);
    paid.request = request;
    paid.marked_by = ITFX_BORIS;
    paid.marked_utc = itfx_local("2026-12-02", 12, 0);
    paid.paid_day = itfx_day("2026-12-02");
    paid.paid_by = PAYREQ_PAID_BY_PERSON;
    return replay(PAYREQ_PAYMENT_MARKED, &paid, sizeof paid) &&
           payreq_status(requests(), request, NULL) == PAYREQ_PAID;
}

bool itfx_cancel_request(uint32_t request) {
    payreq_cancel_t cancel;
    memset(&cancel, 0, sizeof cancel);
    cancel.request = request;
    cancel.cancelled_by = ITFX_BORIS;
    cancel.cancelled_utc = itfx_local("2026-12-02", 12, 0);
    return replay(PAYREQ_CANCEL_RECORDED, &cancel, sizeof cancel) &&
           payreq_status(requests(), request, NULL) == PAYREQ_CANCELLED;
}

bool itfx_link(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    invoices_payment_t payment;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.reference = reference;
    payment.person = ITFX_BORIS;
    payment.paid_by = paid_by;
    payment.decided_utc = itfx_local("2026-12-02", 12, 0);
    return replay(INVOICES_PAYMENT_SET, &payment, sizeof payment) &&
           invoices_record(g_ctx.invoices, invoice)->paid_by == paid_by;
}

void itfx_fail_submit(uint32_t nth) {
    g_fail_at = nth == 0 ? 0 : g_submits + nth;
}

void itfx_forge_rejection(uint16_t command, uint8_t reason) {
    g_forge_command = command;
    g_forge_reason = reason;
}

void itfx_forge_silence(uint16_t command) {
    g_silent_command = command;
}

void itfx_refuse_part(uint32_t part, uint8_t reason) {
    g_refuse_part = part;
    g_refuse_reason = reason;
    g_parts_seen = 0;
}

uint32_t itfx_submits(void) {
    return g_submits;
}

size_t itfx_log_size(void) {
    return g_log_size;
}

uint16_t itfx_log_type(size_t position) {
    if (position >= g_log_size || g_log_size - position > LOG_RING) return 0;
    return g_log[position % LOG_RING].h.type;
}
