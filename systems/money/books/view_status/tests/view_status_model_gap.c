#include "lib/fmt/euro/euro.h"
#include "systems/money/books/view_status/tests/view_status_model.h"

typedef struct currency_row {
    uint16_t number;
    const char *name;
} currency_row;

static const currency_row currency_rows[] = {{978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"},
                                             {985, "PLN"}, {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"},
                                             {949, "TRY"}};

static const char *currency_name(uint16_t number) {
    for (size_t place = 0; place < sizeof currency_rows / sizeof currency_rows[0]; place++) {
        if (currency_rows[place].number == number) return currency_rows[place].name;
    }
    return "";
}

static void model_money(model_buffer *buffer, int64_t cents, uint16_t currency) {
    int64_t euro = 0;
    view_status_model_cents(buffer, cents);
    model_text(buffer, " ");
    model_text(buffer, currency_name(currency));
    if (currency == 978u) return;
    if (!euro_from_cents(cents, currency, &euro)) {
        model_text(buffer, " (no euro value)");
        return;
    }
    model_text(buffer, " (");
    model_euro(buffer, euro);
    model_text(buffer, ")");
}

static uint16_t account_currency(const model_state *state, uint32_t subject) {
    const books_bankbook_account_set *held = bankbook_account(state->reads.bank, (uint8_t)subject);
    return held == NULL ? 978u : held->currency;
}

static void model_dated(model_buffer *buffer, const monthcheck_item *item, const char *before, const char *after) {
    model_text(buffer, before);
    view_status_model_date(buffer, item->day);
    model_text(buffer, after);
}

static void model_numbered(model_buffer *buffer, uint64_t number, const char *before, const char *after) {
    model_text(buffer, before);
    model_unsigned(buffer, number);
    model_text(buffer, after);
}

static void model_statement_gap(model_buffer *buffer, const model_frame *frame, const monthcheck_item *item) {
    model_account(buffer, frame->state, (uint8_t)item->subject);
    model_text(buffer, ": ");
    if (item->code == 1u) model_dated(buffer, item, "no statement from ", "; the reader submits it with books.submit_statement.");
    if (item->code == 2u) model_dated(buffer, item, "balance does not chain at ", "; see books.accounts.");
    if (item->code == 3u) model_numbered(buffer, item->count, "statement ", " incomplete; the reader submits its lines with books.submit_lines.");
    if (item->code == 4u) {
        model_numbered(buffer, item->count, "statement ", " has no file; use books.submit_statement with statement_id ");
        model_numbered(buffer, item->count, "", " and file_id.");
    }
    if (item->code != 5u) return;
    model_text(buffer, "closed with ");
    model_money(buffer, item->amount_cents, account_currency(frame->state, item->subject));
    model_text(buffer, ", not 0.00; see books.accounts.");
}

static void model_report_missing(model_buffer *buffer, const monthcheck_item *item) {
    uint32_t kind = item->count / 4u;
    model_text(buffer, kind == BOOKS_REPORT_VAT ? "no vat " : "no payments ");
    model_text(buffer, item->count % 4u == BOOKS_REPORT_ZSUM ? "Z sum yet." : "printed report yet.");
}

static void model_device_gap(model_buffer *buffer, const model_frame *frame, const monthcheck_item *item) {
    model_device(buffer, frame->state, (uint8_t)item->subject);
    model_text(buffer, ": ");
    if (item->code == 6u) model_report_missing(buffer, item);
    if (item->code == 7u) {
        model_text(buffer, item->count == BOOKS_REPORT_VAT ? "the vat report" : "the payments report");
        model_text(buffer, " has no scan; give file_id with submit_fiscal_report.");
    }
    if (item->code == 8u) model_text(buffer, "the groups' VAT does not add up to the total VAT.");
    if (item->code == 9u) model_numbered(buffer, item->count, "Z numbers do not continue from ", ".");
    if (item->code != 10u) return;
    model_text(buffer, "a printed report differs from the Z sum by ");
    model_euro(buffer, item->amount_cents);
    model_text(buffer, ".");
}

static void model_receipts_gap(model_buffer *buffer, const monthcheck_item *item) {
    model_text(buffer, item->subject == 1u ? "door" : item->subject == 2u ? "bar" : "other");
    model_text(buffer, ": the reports differ from the receipts by ");
    model_euro(buffer, item->amount_cents);
    model_text(buffer, "; see fiscal.");
}

static void model_money_gap(model_buffer *buffer, const monthcheck_item *item) {
    if (item->code == 12u) {
        model_numbered(buffer, item->count, "", " files not read yet; first ");
        model_numbered(buffer, item->subject, "", ". Use invoices.list_files.");
    } else if (item->code == 13u) {
        model_numbered(buffer, item->count, "", " invoices with fields to check; first ");
        model_numbered(buffer, item->subject, "", ". Use invoices.list_files.");
    } else if (item->code == 14u || item->code == 17u) {
        model_numbered(buffer, item->count, "", item->code == 14u ? " lines, " : " entries taken out, ");
        model_euro(buffer, item->amount_cents);
        model_text(buffer, item->code == 14u ? " unmatched; first line " : " not explained; first entry ");
        model_numbered(buffer, item->subject, "", item->code == 14u ? ". Use books.suggest." : ". Use books.suggest with source cash.");
    } else {
        model_numbered(buffer, item->count, "", " unbalanced matches; first match ");
        model_numbered(buffer, item->subject, "", ". Dissolve it with books.unmatch or complete it with books.match.");
    }
}

static void model_shift_gap(model_buffer *buffer, const model_frame *frame, const monthcheck_item *item) {
    if (item->code == 16u) {
        model_dated(buffer, item, "No count on or after ", "; use cash.count.");
    } else if (item->code == 18u) {
        model_dated(buffer, item, "Night ", " has receipts and no shift with a person.");
    } else if (item->code == 19u) {
        model_numbered(buffer, item->count, "", " shifts without fixed times; first on night ");
        model_dated(buffer, item, "", ". Use shifts.list.");
    } else {
        model_text(buffer, "A fiscal device outside the mirror was in use (");
        model_device(buffer, frame->state, (uint8_t)item->subject);
        model_text(buffer, "); check its nights, then waive with a note.");
    }
}

static void model_not_set_up(model_buffer *buffer, const monthcheck_item *item) {
    const char *missing[] = {"No bank account is registered for ", "No fiscal device is registered for ", "No shift with a person is recorded for "};
    const char *remedy[] = {"; use books.set_account.", "; use monthend.set_device.", "; use shifts.assign."};
    model_text(buffer, missing[item->code - 22u]);
    model_month(buffer, item->day);
    model_text(buffer, remedy[item->code - 22u]);
}

static bool is_money_code(uint8_t code) {
    return code == 12u || code == 13u || code == 14u || code == 15u || code == 17u;
}

static void model_known_gap(model_buffer *buffer, const model_frame *frame, const monthcheck_item *item) {
    if (item->code == 11u) model_receipts_gap(buffer, item);
    else if (is_money_code(item->code)) model_money_gap(buffer, item);
    else model_shift_gap(buffer, frame, item);
}

void model_gap(model_buffer *buffer, const model_frame *frame, const monthcheck_item *item) {
    uint8_t code = item->code;
    if (code == 0u || code == 21u) return;
    model_text(buffer, " ");
    if (code >= 22u && code <= 24u) model_not_set_up(buffer, item);
    else if (code <= 5u) model_statement_gap(buffer, frame, item);
    else if (code <= 10u) model_device_gap(buffer, frame, item);
    else model_known_gap(buffer, frame, item);
}
