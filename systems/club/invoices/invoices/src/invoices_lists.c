#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

enum { ASCII_CASE_GAP = 'a' - 'A' };

typedef bool (*keep_fn)(const void *ctx, uint32_t invoice);

typedef struct {
    const invoices_slice_t *slice;
    bool include_unreadable;
} waiting_ctx_t;

typedef struct {
    const invoices_slice_t *slice;
    const invoices_texts_t *texts;
    const ledger_slice_t *ledger;
    const invoices_requests_t *requests;
    const invoices_filter_t *filter;
} list_ctx_t;

typedef struct {
    const invoices_slice_t *slice;
    uint8_t paid_by;
    uint32_t reference;
} link_ctx_t;

static size_t none(size_t *matched) {
    if (matched != NULL) *matched = 0;
    return 0;
}

static size_t collect(const invoices_slice_t *slice, keep_fn keep, const void *ctx, size_t skip, uint32_t *out,
                      size_t cap, size_t *matched) {
    size_t found = 0, written = 0;
    uint32_t invoice;
    for (invoice = 1; invoice <= invoices_used(slice); invoice++) {
        if (!keep(ctx, invoice)) continue;
        if (found >= skip && written < cap) out[written++] = invoice;
        found++;
    }
    if (matched != NULL) *matched = found;
    return written;
}

static bool keep_waiting(const void *ctx, uint32_t invoice) {
    const waiting_ctx_t *waiting = ctx;
    uint8_t state = invoices_state(waiting->slice, invoice);
    return state == INVOICES_NEW || (waiting->include_unreadable && state == INVOICES_UNREADABLE);
}

size_t invoices_waiting(const invoices_slice_t *slice, bool include_unreadable, size_t skip, uint32_t *out, size_t cap,
                        size_t *matched) {
    waiting_ctx_t waiting;
    if (slice == NULL || out == NULL) return none(matched);
    waiting.slice = slice;
    waiting.include_unreadable = include_unreadable;
    return collect(slice, keep_waiting, &waiting, skip, out, cap, matched);
}

static bool date_passes(const invoices_filter_t *filter, int32_t day) {
    return (filter->from_day == 0 || day >= filter->from_day) && (filter->to_day == 0 || day <= filter->to_day);
}

static bool all_digits(core_str_t text) {
    size_t position;
    for (position = 0; position < text.len; position++) {
        if (text.ptr[position] < '0' || text.ptr[position] > '9') return false;
    }
    return true;
}

static char lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter + ASCII_CASE_GAP) : letter;
}

static bool matches_at(core_str_t text, size_t offset, core_str_t part) {
    size_t position;
    for (position = 0; position < part.len; position++) {
        if (lower(text.ptr[offset + position]) != lower(part.ptr[position])) return false;
    }
    return true;
}

static bool contains_folded(core_str_t text, core_str_t part) {
    size_t offset;
    if (part.len > text.len) return false;
    for (offset = 0; offset + part.len <= text.len; offset++) {
        if (matches_at(text, offset, part)) return true;
    }
    return false;
}

static bool supplier_passes(const list_ctx_t *list, uint32_t invoice) {
    core_str_t wanted = list->filter->supplier;
    if (wanted.ptr == NULL || wanted.len == 0) return true;
    if (all_digits(wanted)) return core_str_eq(invoices_code(list->slice, invoice, INVOICES_FIELD_EIK), wanted);
    return contains_folded(invoices_text(list->texts, invoice, INVOICES_FIELD_SUPPLIER), wanted);
}

static bool status_passes(const list_ctx_t *list, uint32_t invoice) {
    uint8_t pay;
    switch (list->filter->status) {
    case INVOICES_LIST_ALL: return true;
    case INVOICES_LIST_PROBLEMS: return invoices_problems(list->slice, list->texts, invoice) != 0;
    default: break;
    }
    pay = invoices_pay_state(list->slice, list->ledger, list->requests, invoice);
    if (list->filter->status == INVOICES_LIST_PAID) return pay == INVOICES_PAY_PAID;
    return pay == INVOICES_PAY_UNPAID || pay == INVOICES_PAY_REQUESTED;
}

static bool keep_listed(const void *ctx, uint32_t invoice) {
    const list_ctx_t *list = ctx;
    if (!date_passes(list->filter, invoices_date(list->slice, invoice))) return false;
    return supplier_passes(list, invoice) && status_passes(list, invoice);
}

static bool filter_ok(const invoices_filter_t *filter) {
    if (filter == NULL || filter->status < INVOICES_LIST_UNPAID) return false;
    if (filter->status > INVOICES_LIST_PROBLEMS) return false;
    return filter->from_day == 0 || filter->to_day == 0 || filter->from_day <= filter->to_day;
}

size_t invoices_list(const invoices_slice_t *slice, const invoices_texts_t *texts, const ledger_slice_t *ledger,
                     const invoices_requests_t *requests, const invoices_filter_t *filter, size_t skip, uint32_t *out,
                     size_t cap, size_t *matched) {
    list_ctx_t list;
    if (slice == NULL || texts == NULL || out == NULL || !filter_ok(filter)) return none(matched);
    list.slice = slice;
    list.texts = texts;
    list.ledger = ledger;
    list.requests = requests;
    list.filter = filter;
    return collect(slice, keep_listed, &list, skip, out, cap, matched);
}

static bool keep_linked(const void *ctx, uint32_t invoice) {
    const link_ctx_t *link = ctx;
    const invoices_record_t *record = &link->slice->records[invoice - 1u];
    return record->paid_by == link->paid_by && record->paid_ref == link->reference;
}

static size_t linked_to(const invoices_slice_t *slice, uint8_t paid_by, uint32_t reference, uint32_t *out,
                        size_t cap) {
    link_ctx_t link;
    size_t matched = 0;
    if (slice == NULL || out == NULL || reference == 0) return 0;
    link.slice = slice;
    link.paid_by = paid_by;
    link.reference = reference;
    (void)collect(slice, keep_linked, &link, 0, out, cap, &matched);
    return matched;
}

size_t invoices_of_request(const invoices_slice_t *slice, uint32_t request, uint32_t *out, size_t cap) {
    return linked_to(slice, INVOICES_PAID_BY_REQUEST, request, out, cap);
}

size_t invoices_of_ledger_entry(const invoices_slice_t *slice, uint32_t entry, uint32_t *out, size_t cap) {
    return linked_to(slice, INVOICES_PAID_BY_LEDGER, entry, out, cap);
}

core_str_t invoices_text(const invoices_texts_t *texts, uint32_t invoice, uint8_t field) {
    const invoices_text_ref_t *ref = invoices_ref(texts, invoice, field);
    core_str_t text = {NULL, 0};
    if (ref == NULL || !invoices_ref_complete(ref) || ref->at > INVOICES_TEXT_POOL - (uint32_t)ref->received) {
        return text;
    }
    text.ptr = (const char *)(texts->pool + ref->at);
    text.len = ref->received;
    return text;
}

bool invoices_text_waiting(const invoices_texts_t *texts, uint32_t invoice, uint8_t field) {
    const invoices_text_ref_t *ref = invoices_ref(texts, invoice, field);
    return ref != NULL && ref->declared != 0 && !invoices_ref_complete(ref);
}

bool invoices_space(const invoices_slice_t *slice, const invoices_texts_t *texts, invoices_space_t *out) {
    uint32_t ibans;
    if (slice == NULL || texts == NULL || out == NULL) return false;
    ibans = slice->n_ibans < INVOICES_IBANS_CAP ? slice->n_ibans : INVOICES_IBANS_CAP;
    memset(out, 0, sizeof *out);
    out->records_free = INVOICES_CAP - invoices_used(slice);
    out->ibans_free = INVOICES_IBANS_CAP - ibans;
    out->text_free = invoices_pool_free(texts);
    return true;
}
