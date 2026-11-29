#include <string.h>

#include "systems/club/icash/joint/tests/icjoint.h"

enum { PAGE_ROWS = 100, MONEY_ROOM = 32, NAMES_LONG = 11, NAMES_OPEN = 10, NAMES_RECEIPT = 5 };

static const char *const k_completed[] = {
    "api_key", "nonce", "signature", "ses",  "OperationStatus", "OperationType", "OperationCompleteDateFrom",
    "sort",    "order", "offset",    "count"};
static const char *const k_deleted[] = {
    "api_key", "nonce", "signature", "ses",  "OperationStatus", "OperationType", "OperationCreateDateFrom",
    "sort",    "order", "offset",    "count"};
static const char *const k_open[] = {"api_key",       "nonce", "signature", "ses",    "OperationStatus",
                                     "OperationType", "sort",  "order",     "offset", "count"};
static const char *const k_receipt[] = {"api_key", "nonce", "signature", "ses", "OperationID"};
static const char *const k_statuses[] = {"NORMAL", "POS_OPEN", "DELETED"};

static size_t g_order[IJ_RECEIPTS_CAP];

static void key(json_writer_t *writer, const char *name) { json_w_key(writer, core_str_from_cstr(name)); }

static void text_member(json_writer_t *writer, const char *name, const char *value) {
    key(writer, name);
    json_w_string(writer, core_str_from_cstr(value));
}

static void time_member(json_writer_t *writer, const char *name, int64_t utc) {
    char text[IJ_LOCAL_TEXT + 1];
    if (utc <= 0) {
        text_member(writer, name, "0000-00-00 00:00:00");
        return;
    }
    (void)ij_local_text(utc, text);
    text_member(writer, name, text);
}

static void money_member(json_writer_t *writer, const char *name, int64_t value, size_t decimals) {
    char text[MONEY_ROOM];
    ij_money_text(value, decimals, text, sizeof text);
    text_member(writer, name, text);
}

static int64_t paid_cents(const ij_receipt_t *receipt) {
    int64_t total = 0;
    for (uint8_t index = 0; index < receipt->n_pays; index++) total += receipt->pays[index].cents;
    return total;
}

static void head_members(json_writer_t *writer, const ij_receipt_t *receipt) {
    key(writer, "OperationID");
    json_w_u64(writer, receipt->ident);
    text_member(writer, "OperationStatus", k_statuses[receipt->status]);
    text_member(writer, "OperationType", receipt->refund ? "ReturnClient" : "Sell");
    time_member(writer, "OperationCompleteDate", receipt->complete_utc);
    time_member(writer, "OperationCreateDate", receipt->create_utc);
    key(writer, "OperationCashRegisterID");
    json_w_u64(writer, receipt->register_id);
}

static void write_row(json_writer_t *writer, const ij_receipt_t *receipt) {
    json_w_begin_object(writer);
    head_members(writer, receipt);
    money_member(writer, "OperationPayedSum", paid_cents(receipt), 2);
    json_w_end_object(writer);
}

static bool listed(ij_method_t method, const ij_receipt_t *receipt, const char *from) {
    char text[IJ_LOCAL_TEXT + 1];
    if (method == IJ_M_OPEN) return receipt->status == IJ_OP_OPEN;
    if (method == IJ_M_DELETED && receipt->status != IJ_OP_DELETED) return false;
    if (method == IJ_M_COMPLETED && receipt->status != IJ_OP_NORMAL) return false;
    (void)ij_local_text(method == IJ_M_COMPLETED ? receipt->complete_utc : receipt->create_utc, text);
    return strcmp(text, from) >= 0;
}

static bool before(ij_method_t method, const ij_receipt_t *left, const ij_receipt_t *right) {
    if (method == IJ_M_COMPLETED && left->complete_utc != right->complete_utc) {
        return left->complete_utc < right->complete_utc;
    }
    return left->ident < right->ident;
}

static size_t order_rows(ij_method_t method, const char *from) {
    size_t count = 0;
    for (size_t index = 0; index < ij_pos.n_receipts; index++) {
        size_t slot = count;
        if (!listed(method, &ij_pos.receipts[index], from)) continue;
        while (slot > 0 && before(method, &ij_pos.receipts[index], &ij_pos.receipts[g_order[slot - 1]])) {
            g_order[slot] = g_order[slot - 1];
            slot--;
        }
        g_order[slot] = index;
        count++;
    }
    return count;
}

static bool list_form_ok(ij_method_t method, const ij_form_t *form, const char **from) {
    static const char *const sorts[] = {"", "", "", "OperationCompleteDate", "OperationID", "OperationID"};
    int64_t count = 0;
    *from = method == IJ_M_COMPLETED ? ij_form_value(form, "OperationCompleteDateFrom")
                                     : ij_form_value(form, "OperationCreateDateFrom");
    if (method == IJ_M_OPEN) *from = "";
    if (method == IJ_M_OPEN ? !ij_form_names(form, k_open, NAMES_OPEN)
                            : !ij_form_names(form, method == IJ_M_COMPLETED ? k_completed : k_deleted, NAMES_LONG)) {
        return false;
    }
    if (strcmp(ij_form_value(form, "OperationType"), "Sell,ReturnClient") != 0) return false;
    if (strcmp(ij_form_value(form, "sort"), sorts[method]) != 0 || strcmp(ij_form_value(form, "order"), "ASC") != 0) {
        return false;
    }
    return strlen(*from) == (method == IJ_M_OPEN ? 0u : (size_t)IJ_LOCAL_TEXT) &&
           ij_form_number(form, "count", &count) && count == PAGE_ROWS;
}

bool ij_serve_list(ij_method_t method, const ij_form_t *form, core_buf_t *out) {
    json_writer_t writer;
    const char *from = NULL;
    int64_t offset = 0;
    size_t total;
    if (!list_form_ok(method, form, &from) || !ij_form_number(form, "offset", &offset)) return false;
    total = order_rows(method, from);
    ij_answer_data_open(&writer, out);
    json_w_begin_object(&writer);
    key(&writer, "TotalRecords");
    json_w_u64(&writer, total);
    key(&writer, "Data");
    json_w_begin_array(&writer);
    for (size_t index = (size_t)offset; index < total && index < (size_t)offset + PAGE_ROWS; index++) {
        write_row(&writer, &ij_pos.receipts[g_order[index]]);
    }
    json_w_end_array(&writer);
    json_w_end_object(&writer);
    return ij_answer_data_close(&writer);
}

static void payments(json_writer_t *writer, const ij_receipt_t *receipt) {
    key(writer, "OperationPayments");
    json_w_begin_array(writer);
    for (uint8_t index = 0; index < receipt->n_pays; index++) {
        json_w_begin_object(writer);
        key(writer, "PaymentPayTypeID");
        json_w_u64(writer, receipt->pays[index].pay_type);
        money_member(writer, "PaymentSum", (int64_t)receipt->pays[index].cents * 1000, 5);
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
}

static void lines(json_writer_t *writer, const ij_receipt_t *receipt) {
    key(writer, "OperationSaleItems");
    json_w_begin_array(writer);
    for (uint8_t index = 0; index < receipt->n_lines; index++) {
        const ij_line_t *line = &receipt->lines[index];
        json_w_begin_object(writer);
        text_member(writer, "OperationSaleItemStatus", line->deleted ? "DELETED" : "NORMAL");
        text_member(writer, "SaleItemInventoryID", line->inv);
        money_member(writer, "OperationSaleItemPMUQuantity", line->quantity5, 5);
        money_member(writer, "OperationSaleItemPrice", line->price5, 5);
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
}

bool ij_serve_receipt(const ij_form_t *form, core_buf_t *out) {
    json_writer_t writer;
    int64_t ident = 0;
    const ij_receipt_t *receipt;
    if (!ij_form_names(form, k_receipt, NAMES_RECEIPT) || !ij_form_number(form, "OperationID", &ident)) return false;
    receipt = ij_receipt_of((uint32_t)ident);
    if (receipt == NULL) return false;
    ij_answer_data_open(&writer, out);
    json_w_begin_object(&writer);
    head_members(&writer, receipt);
    time_member(&writer, "OperationPosCompleteDate", receipt->complete_utc);
    payments(&writer, receipt);
    lines(&writer, receipt);
    json_w_end_object(&writer);
    return ij_answer_data_close(&writer);
}
