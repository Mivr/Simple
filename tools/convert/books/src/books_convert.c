#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/src/books_convert_internal.h"

enum { NONE = 0, NO_COMMAND = 0xFF };

static const char PAST[] = "bytes_past_the_old_payload";

static const books_convert_command INVOICES_REQUESTS[] = {
    {0x0E00, 1}, {0x0E01, 2}, {0x0E02, 3}, {0x0E03, 4}, {0x0E04, 5}, {0x0E05, 6},
};

static const books_convert_command BANKBOOK_REQUESTS[] = {
    {0x1000, 1}, {0x1001, 2}, {0x1002, 3}, {0x1003, 3}, {0x1004, 7},
};

static const books_convert_command RECON_REQUESTS[] = {
    {0x1010, 5},
    {0x1011, 6},
    {0x1012, 5},
};

static const books_convert_command FISCAL_REQUESTS[] = {
    {0x1020, 9},
    {0x1021, 10},
};

static const books_convert_command MONTHEND_REQUESTS[] = {
    {0x1030, 8}, {0x1031, 12}, {0x1032, 13}, {0x1033, 11},
};

enum { PART_BYTES = sizeof(textparts_part_t) };

static const books_convert_row ROWS[BOOKS_CONVERT_ROWS] = {
    {OLD_INVOICES_FILE_ADDED, sizeof(old_invoices_file_t), INVOICES_FILE_ADDED, BOOKS_CONVERT_HELD_FILE, NO_COMMAND, NULL, 0, false,
     books_convert_write_file},
    {OLD_INVOICES_READING_SET, sizeof(old_invoices_reading_t), INVOICES_READING_SET, BOOKS_CONVERT_HELD_READING, NO_COMMAND, NULL, 0,
     false, books_convert_write_reading},
    {OLD_INVOICES_CORRECTED, sizeof(old_invoices_reading_t), INVOICES_CORRECTED, BOOKS_CONVERT_HELD_CORRECTED, NO_COMMAND, NULL, 0,
     false, books_convert_write_corrected},
    {OLD_INVOICES_TEXT_SET, PART_BYTES, INVOICES_TEXT_SET, NONE, NO_COMMAND, NULL, 0, true, NULL},
    {OLD_INVOICES_MARKED, sizeof(old_invoices_mark_t), INVOICES_MARKED, BOOKS_CONVERT_HELD_MARKED, NO_COMMAND, NULL, 0, false,
     books_convert_write_mark},
    {OLD_INVOICES_PAYMENT_SET, sizeof(old_invoices_payment_t), INVOICES_PAYMENT_SET, BOOKS_CONVERT_HELD_PAYMENT, NO_COMMAND, NULL, 0,
     false, books_convert_write_payment},
    {OLD_INVOICES_REJECTED, sizeof(old_invoices_rejected_t), INVOICES_REJECTED, NONE, 8, INVOICES_REQUESTS, 6, false,
     books_convert_write_rejected},
    {OLD_BANKBOOK_ACCOUNT_SET, sizeof(old_bankbook_account_t), BOOKS_BANKBOOK_ACCOUNT_SET, NONE, NO_COMMAND, NULL, 0, false,
     books_convert_write_copy},
    {OLD_BANKBOOK_STATEMENT_SET, sizeof(old_bankbook_statement_t), BOOKS_BANKBOOK_STATEMENT_SET, NONE, NO_COMMAND, NULL, 0, false,
     books_convert_write_copy},
    {OLD_BANKBOOK_LINE_SET, sizeof(old_bankbook_line_t), BOOKS_BANKBOOK_LINE_SET, BOOKS_CONVERT_HELD_LINE, NO_COMMAND, NULL, 0, false,
     books_convert_write_line},
    {OLD_BANKBOOK_TEXT_SET, PART_BYTES, BOOKS_BANKBOOK_TEXT_SET, NONE, NO_COMMAND, NULL, 0, true, NULL},
    {OLD_BANKBOOK_REJECTED, sizeof(old_bankbook_rejected_t), BOOKS_BANKBOOK_REJECTED, NONE, 8, BANKBOOK_REQUESTS, 5, false,
     books_convert_write_rejected},
    {OLD_BANKBOOK_VOIDED, sizeof(old_bankbook_void_t), BOOKS_BANKBOOK_VOIDED, NONE, NO_COMMAND, NULL, 0, false,
     books_convert_write_voided},
    {OLD_RECON_MEMBER_ADDED, sizeof(old_recon_member_t), BOOKS_RECON_MEMBER_ADDED, BOOKS_CONVERT_HELD_MEMBER, NO_COMMAND, NULL, 0,
     false, books_convert_write_member},
    {OLD_RECON_DISSOLVED, sizeof(old_recon_dissolve_t), BOOKS_RECON_DISSOLVED, BOOKS_CONVERT_HELD_DISSOLVE, NO_COMMAND, NULL, 0,
     false, books_convert_write_dissolve},
    {OLD_RECON_TEXT_SET, PART_BYTES, BOOKS_RECON_TEXT_SET, NONE, NO_COMMAND, NULL, 0, true, NULL},
    {OLD_RECON_REJECTED, sizeof(old_recon_rejected_t), BOOKS_RECON_REJECTED, NONE, 8, RECON_REQUESTS, 3, false,
     books_convert_write_rejected},
    {OLD_FISCAL_DEVICE_SET, sizeof(old_fiscal_device_t), BOOKS_FISCAL_DEVICE_SET, NONE, NO_COMMAND, NULL, 0, false,
     books_convert_write_copy},
    {OLD_FISCAL_REPORT_SET, sizeof(old_fiscal_report_t), BOOKS_FISCAL_REPORT_SET, NONE, NO_COMMAND, NULL, 0, false,
     books_convert_write_copy},
    {OLD_FISCAL_REJECTED, sizeof(old_fiscal_rejected_t), BOOKS_FISCAL_REJECTED, NONE, 4, FISCAL_REQUESTS, 2, false,
     books_convert_write_rejected},
    {OLD_MONTHEND_MARKED, sizeof(old_monthend_mark_t), BOOKS_MONTHEND_MARKED, NONE, NO_COMMAND, NULL, 0, false,
     books_convert_write_month_mark},
    {OLD_MONTHEND_CLOSED, sizeof(old_monthend_close_t), BOOKS_MONTHEND_CLOSED, NONE, NO_COMMAND, NULL, 0, false,
     books_convert_write_closed},
    {OLD_MONTHEND_REOPENED, sizeof(old_monthend_reopen_t), BOOKS_MONTHEND_REOPENED, NONE, NO_COMMAND, NULL, 0, false,
     books_convert_write_reopened},
    {OLD_MONTHEND_CLASS_SET, sizeof(old_monthend_class_t), BOOKS_MONTHEND_CLASS_SET, NONE, NO_COMMAND, NULL, 0, false,
     books_convert_write_copy},
    {OLD_MONTHEND_REJECTED, sizeof(old_monthend_rejected_t), BOOKS_MONTHEND_REJECTED, NONE, 4, MONTHEND_REQUESTS, 4, false,
     books_convert_write_rejected},
};

const books_convert_row *books_convert_rows(uint32_t *count) {
    *count = BOOKS_CONVERT_ROWS;
    return ROWS;
}

const books_convert_row *books_convert_row_of(uint16_t type) {
    for (uint32_t index = 0; index < BOOKS_CONVERT_ROWS; index++) {
        if (ROWS[index].old_type == type) return &ROWS[index];
    }
    return NULL;
}

bool books_convert_claims(uint16_t type) {
    return books_convert_row_of(type) != NULL;
}

void books_convert_reset(books_convert *books) {
    if (books != NULL) memset(books, 0, sizeof *books);
}

static convert_rc begin_one(books_convert *books, const convert_old *record, const books_convert_row *row, convert *frame) {
    if (row->held != NONE) return books_convert_begin(books, record, row, frame);
    if (row->text) return books_convert_lone(books, record, frame);
    return row->write(books, row, record->payload, frame);
}

static convert_rc map_record(void *context, const convert_old *record, convert *frame) {
    books_convert *books = context;
    const books_convert_row *row = books_convert_row_of(record->type);
    convert_rc result;
    if (row == NULL || record->version != BOOKS_CONVERT_OLD_VERSION) return CONVERT_UNMAPPED;
    if (!books_convert_zero(record->payload + row->old_bytes, CONVERT_OLD_PAYLOAD_BYTES - row->old_bytes)) {
        return books_convert_stop(frame, row->new_kind, PAST, record->type);
    }
    if (books_convert_keeps(books, record)) return books_convert_take(books, record, frame);
    result = books_convert_flush(books, frame);
    if (result != CONVERT_OK) return result;
    return begin_one(books, record, row, frame);
}

static convert_rc map_flush(void *context, convert *frame) {
    return books_convert_flush(context, frame);
}

convert_mapping books_convert_mapping(books_convert *books) {
    convert_mapping mapping = {books_convert_claims, map_record, map_flush, NULL, books};
    return mapping;
}
