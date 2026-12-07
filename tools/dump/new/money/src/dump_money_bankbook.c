#include "systems/money/books/bankbook/bankbook.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static void print_account(dump_new_writer *writer, const books_bankbook_account_set *account, uint32_t number) {
    dump_new_begin(writer, "books.account");
    dump_new_unsigned(writer, "id", number);
    dump_new_unsigned(writer, "kind", account->kind);
    dump_new_unsigned(writer, "currency", account->currency);
    dump_new_signed(writer, "opened_day", account->opened_day);
    dump_new_signed(writer, "closed_day", account->closed_day);
    dump_new_string(writer, "iban", dump_money_bounded(account->iban, account->iban_len, BOOKS_IBAN_MAX));
    dump_new_string(writer, "label", dump_money_bounded(account->label, account->label_len, BOOKS_LABEL_MAX));
    dump_new_end(writer);
}

static void print_statement(dump_new_writer *writer, const books_bankbook_statement_set *statement, uint32_t number) {
    dump_new_begin(writer, "books.statement");
    dump_new_unsigned(writer, "id", number);
    dump_new_unsigned(writer, "account", statement->account);
    dump_new_unsigned(writer, "source", statement->source);
    dump_new_signed(writer, "from_day", statement->from_day);
    dump_new_signed(writer, "to_day", statement->to_day);
    dump_new_unsigned(writer, "file", statement->file);
    dump_new_signed(writer, "opening", statement->opening_cents);
    dump_new_signed(writer, "closing", statement->closing_cents);
    dump_new_unsigned(writer, "lines", statement->n_lines);
    dump_new_unsigned(writer, "source_file", statement->source_file);
    dump_new_hex(writer, "checksum", statement->checksum, BOOKS_CHECKSUM_BYTES);
    dump_new_unsigned(writer, "void_reason", statement->void_reason);
    dump_new_end(writer);
}

static void line_fields(dump_new_writer *writer, const books_bankbook_line_set *line) {
    dump_new_unsigned(writer, "statement", line->statement);
    dump_new_unsigned(writer, "account", line->account);
    dump_new_unsigned(writer, "kind", line->kind);
    dump_new_signed(writer, "booked_day", line->booked_day);
    dump_new_signed(writer, "value_day", line->value_day);
    dump_new_signed(writer, "amount", line->amount_cents);
    dump_new_signed(writer, "balance", line->balance_cents);
    dump_new_hex(writer, "bank_ref", line->bank_ref, BOOKS_REF_BYTES);
    dump_new_unsigned(writer, "rows", line->rows);
    dump_new_unsigned(writer, "flags", line->flags);
    dump_new_unsigned(writer, "seq", line->seq);
    dump_new_unsigned(writer, "subtype", line->subtype);
    dump_new_unsigned(writer, "void_reason", line->void_reason);
}

static void print_line(dump_new_writer *writer, const bankbook_book *book, uint32_t number) {
    const books_bankbook_line_set *line = bankbook_line_of(book, number);
    if (line == NULL) return;
    dump_new_begin(writer, "books.line");
    dump_new_unsigned(writer, "id", number);
    line_fields(writer, line);
    dump_new_string(writer, "name", bankbook_text(book, number, BOOKS_TEXT_NAME));
    dump_new_string(writer, "reference", bankbook_text(book, number, BOOKS_TEXT_REFERENCE));
    dump_new_string(writer, "party_account", bankbook_text(book, number, BOOKS_TEXT_PARTY_ACCOUNT));
    dump_new_end(writer);
}

static void print_lists(dump_new_writer *writer, const bankbook_book *book) {
    size_t accounts = dump_money_clamp(book->n_accounts, BOOKS_ACCOUNTS_MAX);
    size_t statements = dump_money_clamp(book->n_statements, BOOKS_STATEMENTS_MAX);
    size_t lines = dump_money_clamp(book->n_lines, BOOKS_LINES_MAX);
    for (uint32_t number = 1; number <= accounts; number++) print_account(writer, &book->accounts[number - 1u], number);
    for (uint32_t number = 1; number <= statements; number++) print_statement(writer, &book->statements[number - 1u], number);
    for (uint32_t number = 1; number <= lines && dump_new_status(writer) == DUMP_NEW_OK; number++) print_line(writer, book, number);
}

void dump_money_bankbook(dump_new_writer *writer) {
    const bankbook_book *book = dump_new_state_of(writer, "books.book", sizeof(bankbook_book));
    if (book == NULL) return;
    print_lists(writer, book);
    dump_new_begin(writer, "books.bank_counts");
    dump_new_unsigned(writer, "accounts", book->n_accounts);
    dump_new_unsigned(writer, "statements", book->n_statements);
    dump_new_unsigned(writer, "lines", book->n_lines);
    dump_new_unsigned(writer, "rejected", book->n_rejected);
    dump_new_unsigned(writer, "refused", book->n_refused);
    dump_new_end(writer);
}
