#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/src/view_export_glue.h"

static const books_bankbook_statement_set *view_export_put_statements(rows *builder, const bankbook_book *book,
                                                                      const bankbook_range *range) {
    uint16_t statements[VIEW_EXPORT_STATEMENTS];
    const books_bankbook_statement_set *last = NULL;
    const char *separator = " | statements ";
    size_t count = bankbook_statements_of(book, range, statements, VIEW_EXPORT_STATEMENTS);
    for (size_t place = 0; place < count && place < VIEW_EXPORT_STATEMENTS; place++) {
        const books_bankbook_statement_set *held = bankbook_statement(book, statements[place]);
        if (held == NULL || held->void_reason != 0u) continue;
        rows_literal(builder, separator);
        rows_unsigned(builder, VIEW_EXPORT_KEY_NUMBER, held->statement);
        separator = ", ";
        if (last == NULL || held->to_day >= last->to_day) last = held;
    }
    return last;
}

static void view_export_put_closing(rows *builder, const books_bankbook_statement_set *last, uint16_t currency) {
    if (last == NULL) {
        rows_literal(builder, " | statements none | no closing\n");
        return;
    }
    rows_literal(builder, " | closing ");
    words_put_money_blank_code(builder, VIEW_EXPORT_KEY_AMOUNT, last->closing_cents, currency);
    rows_literal(builder, " on ");
    words_put_date(builder, VIEW_EXPORT_KEY_DATE, last->to_day);
    rows_literal(builder, "\n");
}

static void view_export_put_account_line(rows *builder, const view_export_inputs *reads, const bankbook_range *range) {
    const books_bankbook_account_set *account = bankbook_account(reads->book, range->account);
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    rows_literal(builder, "Account ");
    rows_unsigned(builder, VIEW_EXPORT_KEY_NUMBER, range->account);
    rows_literal(builder, " ");
    view_export_put_account(builder, reads->book, range->account);
    rows_literal(builder, " | ");
    rows_text(builder, VIEW_EXPORT_KEY_TEXT, words_currency_code(account->currency));
    rows_literal(builder, " | IBAN ");
    if (account->iban_len == 0u) rows_literal(builder, "none");
    rows_text(builder, VIEW_EXPORT_KEY_TEXT, (core_str_t){account->iban, account->iban_len < BOOKS_IBAN_MAX ? account->iban_len : 0u});
    view_export_put_closing(builder, view_export_put_statements(builder, reads->book, range), account->currency);
}

void view_export_put_accounts(rows *builder, const view_export_inputs *reads, int32_t month) {
    bankbook_range range = {.from_day = month, .to_day = eutime_month_next(month) - 1};
    for (uint32_t account = 1; bankbook_account(reads->book, account) != NULL; account++) {
        range.account = (uint8_t)account;
        if (bankbook_active(reads->book, &range)) view_export_put_account_line(builder, reads, &range);
    }
}

static void view_export_put_device_line(rows *builder, const view_export_inputs *reads, uint8_t device, int32_t month) {
    const books_fiscal_device_set *record = fiscal_device(reads->fiscal, device);
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    rows_literal(builder, "Device ");
    rows_unsigned(builder, VIEW_EXPORT_KEY_NUMBER, device);
    rows_literal(builder, " ");
    view_export_put_device(builder, reads->fiscal, device);
    rows_literal(builder, " | ");
    rows_literal(builder, books_labels_vendor_word(record->vendor));
    rows_literal(builder, " | ");
    rows_literal(builder, books_labels_register_word(record->register_kind));
    rows_literal(builder, record->mirror == BOOKS_MIRROR_POS ? " | pos " : " | not mirrored");
    if (record->mirror == BOOKS_MIRROR_POS) rows_unsigned(builder, VIEW_EXPORT_KEY_NUMBER, record->pos_register);
    rows_literal(builder, " | ");
    view_export_put_both_held(builder, reads, device, month);
    rows_literal(builder, "\n");
}

void view_export_put_devices(rows *builder, const view_export_inputs *reads, int32_t month) {
    for (uint32_t device = 1; device <= UINT8_MAX && fiscal_device(reads->fiscal, (uint8_t)device) != NULL; device++) {
        if (fiscal_active(reads->fiscal, (uint8_t)device, month)) view_export_put_device_line(builder, reads, (uint8_t)device, month);
    }
}
