#include "tools/dump/old/src/dump_old_books.h"
#include "tools/dump/old/src/dump_old_walk.h"

static void print_account(dump_old_writer *writer, const bankbook_account_t *account, uint32_t number) {
    size_t iban = account->iban_len < BANKBOOK_IBAN_MAX ? account->iban_len : BANKBOOK_IBAN_MAX;
    size_t label = account->label_len < BANKBOOK_LABEL_MAX ? account->label_len : BANKBOOK_LABEL_MAX;
    dump_old_begin(writer, "books.account");
    dump_old_unsigned(writer, "id", number);
    dump_old_unsigned(writer, "kind", account->kind);
    dump_old_unsigned(writer, "currency", account->currency);
    dump_old_signed(writer, "opened_day", account->opened_day);
    dump_old_signed(writer, "closed_day", account->closed_day);
    dump_old_string(writer, "iban", (core_str_t){account->iban, iban});
    dump_old_string(writer, "label", (core_str_t){account->label, label});
    dump_old_end(writer);
}

static void print_statement(dump_old_writer *writer, const bankbook_statement_t *statement, uint32_t number) {
    dump_old_begin(writer, "books.statement");
    dump_old_unsigned(writer, "id", number);
    dump_old_unsigned(writer, "account", statement->account);
    dump_old_unsigned(writer, "source", statement->source);
    dump_old_signed(writer, "from_day", statement->from_day);
    dump_old_signed(writer, "to_day", statement->to_day);
    dump_old_unsigned(writer, "file", statement->file);
    dump_old_signed(writer, "opening", statement->opening_cents);
    dump_old_signed(writer, "closing", statement->closing_cents);
    dump_old_unsigned(writer, "lines", statement->n_lines);
    dump_old_unsigned(writer, "source_file", statement->source_file);
    dump_old_hex(writer, "checksum", statement->checksum, BANKBOOK_CHECKSUM_BYTES);
    dump_old_unsigned(writer, "void_reason", statement->void_reason);
    dump_old_end(writer);
}

static void line_fields(dump_old_writer *writer, const bankbook_line_t *line) {
    dump_old_unsigned(writer, "statement", line->statement);
    dump_old_unsigned(writer, "account", line->account);
    dump_old_unsigned(writer, "kind", line->kind);
    dump_old_signed(writer, "booked_day", line->booked_day);
    dump_old_signed(writer, "value_day", line->value_day);
    dump_old_signed(writer, "amount", line->amount_cents);
    dump_old_signed(writer, "balance", line->balance_cents);
    dump_old_hex(writer, "bank_ref", line->bank_ref, BANKBOOK_REF_BYTES);
    dump_old_unsigned(writer, "rows", line->rows);
    dump_old_unsigned(writer, "flags", line->flags);
    dump_old_unsigned(writer, "seq", line->seq);
    dump_old_unsigned(writer, "subtype", line->subtype);
    dump_old_unsigned(writer, "void_reason", line->void_reason);
}

static void print_line(dump_old_writer *writer, const bankbook_slice_t *slice, uint32_t number) {
    dump_old_begin(writer, "books.line");
    dump_old_unsigned(writer, "id", number);
    line_fields(writer, bankbook_line(slice, number));
    dump_old_string(writer, "name", bankbook_text(slice, number, BANKBOOK_TEXT_NAME));
    dump_old_string(writer, "reference", bankbook_text(slice, number, BANKBOOK_TEXT_REFERENCE));
    dump_old_string(writer, "party_account", bankbook_text(slice, number, BANKBOOK_TEXT_PARTY_ACCOUNT));
    dump_old_end(writer);
}

void dump_old_books_bank(dump_old_writer *writer, const bankbook_slice_t *slice) {
    size_t accounts = dump_old_clamp(slice->n_accounts, BANKBOOK_ACCOUNTS_CAP);
    size_t statements = dump_old_clamp(slice->n_statements, BANKBOOK_STATEMENTS_CAP);
    size_t lines = dump_old_clamp(slice->n_lines, BANKBOOK_LINES_CAP);
    for (uint32_t number = 1; number <= accounts; number++) print_account(writer, &slice->accounts[number - 1u], number);
    for (uint32_t number = 1; number <= statements; number++) print_statement(writer, &slice->statements[number - 1u], number);
    for (uint32_t number = 1; number <= lines && dump_old_status(writer) == DUMP_OLD_OK; number++) print_line(writer, slice, number);
    dump_old_begin(writer, "books.bank_counts");
    dump_old_unsigned(writer, "accounts", slice->n_accounts);
    dump_old_unsigned(writer, "statements", slice->n_statements);
    dump_old_unsigned(writer, "lines", slice->n_lines);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_unsigned(writer, "refused", slice->n_refused);
    dump_old_end(writer);
}
