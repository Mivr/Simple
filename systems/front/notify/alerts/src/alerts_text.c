#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/front/notify/alerts/src/alerts_glue.h"

enum { ALERTS_CONTROL_LAST = 0x1F, ALERTS_DELETE = 0x7F };

typedef struct alerts_kind_row {
    uint16_t kind;
    const char *words;
    const char *subject_words;
} alerts_kind_row;

static const alerts_kind_row alerts_kind_rows[] = {
    {NOTIFY_KIND_PAYMENT_OVERDUE, "payment overdue", "payment request"},
    {NOTIFY_KIND_CARD_GAP, "card income gap", "night"},
    {NOTIFY_KIND_ADAPTER_FAILING, "adapter failing", "adapter"},
    {NOTIFY_KIND_INVOICE_UNPAID, "invoice unpaid", "invoice"},
    {NOTIFY_KIND_STATEMENT_MISSING, "statement missing", "account"},
    {NOTIFY_KIND_FISCAL_MISSING, "fiscal reports missing", "device"},
    {NOTIFY_KIND_UNMATCHED, "unmatched money", "month"},
    {NOTIFY_KIND_MONTH_OPEN, "month not closed", "month"},
    {NOTIFY_KIND_CLOSED_CHANGED, "closed month changed", "month"},
    {NOTIFY_KIND_LABOUR_FINDING, "labour rule broken", "person"},
    {NOTIFY_KIND_SCHEDULE_UNAPPROVED, "schedule not approved", "month"},
    {NOTIFY_KIND_COVERAGE, "staffing rule failed", "night"},
};

static const alerts_kind_row *alerts_kind_row_of(uint16_t kind) {
    for (size_t place = 0; place < sizeof alerts_kind_rows / sizeof alerts_kind_rows[0]; place++) {
        if (alerts_kind_rows[place].kind == kind) return &alerts_kind_rows[place];
    }
    return NULL;
}

bool alerts_kind_known(uint16_t kind) {
    return alerts_kind_row_of(kind) != NULL;
}

core_str_t alerts_kind_words(uint16_t kind) {
    const alerts_kind_row *row = alerts_kind_row_of(kind);
    return row == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(row->words);
}

core_str_t alerts_subject_words(uint16_t kind) {
    const alerts_kind_row *row = alerts_kind_row_of(kind);
    return row == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(row->subject_words);
}

bool alerts_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (bytes[place] != 0u) return false;
    }
    return true;
}

bool alerts_title_ok(core_str_t title) {
    const unsigned char *bytes = (const unsigned char *)title.ptr;
    size_t place = 0;
    while (place < title.len) {
        size_t length;
        if (bytes[place] <= ALERTS_CONTROL_LAST || bytes[place] == ALERTS_DELETE) return false;
        length = json_utf8_seq_len(bytes + place, title.len - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

uint8_t alerts_fields_problem(const alerts_fields *fields) {
    if (!alerts_kind_known(fields->kind) || fields->night < 0) return NOTIFY_REJECT_BAD_FIELD;
    if (alerts_all_zero(fields->subject, NOTIFY_SUBJECT_BYTES)) return NOTIFY_REJECT_BAD_FIELD;
    if (fields->title.len < 1u || fields->title.len > NOTIFY_TITLE_MAX) return NOTIFY_REJECT_BAD_FIELD;
    return alerts_title_ok(fields->title) ? 0u : NOTIFY_REJECT_BAD_FIELD;
}

bool alerts_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

core_str_t alerts_view_text(const ev_view *view, uint32_t declared) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != declared || (tail == NULL && tail_bytes != 0u)) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)tail, tail_bytes};
}

int64_t alerts_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / ALERTS_MICROSECONDS;
}
