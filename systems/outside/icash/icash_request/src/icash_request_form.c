#include <string.h>

#include "lib/fmt/pct/pct.h"
#include "systems/outside/icash/icash_request/src/icash_request_part.h"

enum { CENTS_PER_EURO = 100, DECIMAL = 10 };

static const char sell_types[] = "Sell,ReturnClient";

static void put_name(core_buf_t *form, const char *name) {
    core_buf_put_char(form, '&');
    core_buf_put_str(form, core_str_from_cstr(name));
    core_buf_put_char(form, '=');
}

static void mark_overflow(core_buf_t *form) {
    core_buf_put(form, NULL, 1);
}

void icash_request_form_text(core_buf_t *form, const char *name, core_str_t value) {
    put_name(form, name);
    if (url_pct_encode(form, value) != URL_OK) mark_overflow(form);
}

void icash_request_form_literal(core_buf_t *form, const char *name, const char *value) {
    icash_request_form_text(form, name, core_str_from_cstr(value));
}

void icash_request_form_number(core_buf_t *form, const char *name, uint64_t value) {
    put_name(form, name);
    core_buf_put_u64(form, value);
}

void icash_request_form_signed(core_buf_t *form, const char *name, int64_t value) {
    put_name(form, name);
    if (value < 0) core_buf_put_char(form, '-');
    core_buf_put_u64(form, value < 0 ? 0u - (uint64_t)value : (uint64_t)value);
}

void icash_request_form_cents(core_buf_t *form, const char *name, int32_t cents) {
    uint64_t magnitude = cents < 0 ? 0u - (uint64_t)(int64_t)cents : (uint64_t)cents;
    put_name(form, name);
    if (cents < 0) core_buf_put_char(form, '-');
    core_buf_put_u64(form, magnitude / CENTS_PER_EURO);
    core_buf_put_char(form, '.');
    core_buf_put_char(form, (char)('0' + magnitude % CENTS_PER_EURO / DECIMAL));
    core_buf_put_char(form, (char)('0' + magnitude % DECIMAL));
}

static void page_tail(core_buf_t *form, const char *sort, const icash_arg *arg) {
    if (sort != NULL) {
        icash_request_form_literal(form, "sort", sort);
        icash_request_form_literal(form, "order", "ASC");
    }
    icash_request_form_number(form, "offset", arg->offset);
    icash_request_form_number(form, "count", ICASH_REQUEST_PAGE_ROWS);
}

static void operations_head(core_buf_t *form, const char *status) {
    icash_request_form_literal(form, "OperationStatus", status);
    icash_request_form_literal(form, "OperationType", sell_types);
}

static int64_t from_of(const icash_request_work *work) {
    if (work->arg.from_utc > 0) return work->arg.from_utc;
    if (work->operation == ICASH_OP_DELETED) return work->arg.now_utc - ICASH_REQUEST_DELETED_WINDOW_S;
    return work->arg.now_utc - ICASH_REQUEST_DEFAULT_HISTORY_S;
}

static bool dated(icash_request_work *work, const char *status, const char *from_name, const char *sort) {
    char from[ICASH_REQUEST_LOCAL_TEXT_BYTES];
    if (icash_request_local_text(from_of(work), from) != sizeof from) return false;
    operations_head(&work->fields, status);
    icash_request_form_text(&work->fields, from_name, (core_str_t){from, sizeof from});
    page_tail(&work->fields, sort, &work->arg);
    return true;
}

static bool listing(icash_request_work *work) {
    bool sorted = (work->arg.flags & ICASH_ARG_SORT_OFF) == 0;
    switch (work->operation) {
    case ICASH_OP_ITEMS: page_tail(&work->fields, sorted ? "SaleItemID" : NULL, &work->arg); return true;
    case ICASH_OP_COMPLETED:
        return dated(work, "NORMAL", "OperationCompleteDateFrom", "OperationCompleteDate");
    case ICASH_OP_DELETED: return dated(work, "DELETED", "OperationCreateDateFrom", "OperationID");
    case ICASH_OP_OPEN:
        operations_head(&work->fields, "POS_OPEN");
        page_tail(&work->fields, "OperationID", &work->arg);
        return true;
    default: page_tail(&work->fields, "SaleItemGroupID", &work->arg); return true;
    }
}

static bool fields_of(icash_request_work *work, const outside_money_money *money) {
    if (work->operation == ICASH_OP_LOGIN) return true;
    if (icash_request_is_list(work->operation)) return listing(work);
    if (work->operation == ICASH_OP_RECEIPT) {
        icash_request_form_number(&work->fields, "OperationID", work->arg.item_id);
        return true;
    }
    if (work->operation == ICASH_OP_ADD || work->operation == ICASH_OP_UPDATE) {
        return icash_request_push_fields(work, money);
    }
    return icash_request_group_fields(work, money);
}

bool icash_request_fields_write(icash_request_work *work, const outside_money_money *money) {
    if (!core_buf_init(&work->fields, work->fields_room, sizeof work->fields_room)) return false;
    return fields_of(work, money) && !core_buf_overflow(&work->fields);
}
