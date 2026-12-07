#include <stdio.h>
#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz.h"

enum { ROW_ROOM = 384, CREATED_UTC = 1795860000 - 7200, BALANCE_AFTER = 100000 };

static const char *const texts[MODEL_TEXTS] = {"null", "'Short'", "'A text longer than twenty bytes'", "'Tab\\there'"};
static const char *const kept[MODEL_TEXTS] = {"", "Short", "A text longer than t", "Tab here"};

static void put_cents(char *room, size_t size, int32_t cents) {
    int32_t magnitude = cents < 0 ? -cents : cents;
    (void)snprintf(room, size, "%s%d.%02d", cents < 0 ? "-" : "", (int)(magnitude / 100), (int)(magnitude % 100));
}

static void put_row(const model_row *row) {
    char line[ROW_ROOM], amount[24];
    const char *txn_id = fx_numbered_uuid("5e6f7a8b-9c0d-4e1f-a2b3-", row->number);
    put_cents(amount, sizeof amount, row->cents);
    if (row->shape == MODEL_BIG_AMOUNT) (void)snprintf(amount, sizeof amount, "20000000.01");
    (void)snprintf(line, sizeof line,
                   "{'accountTransactionId':'%s','created':'2026-11-28T10:00:00.1234567+02:00'%s%u%s,"
                   "'subTypeId':5,'amount':%s,'targetAmount':1000.00,'userDescription':%s%s}",
                   row->shape == MODEL_BAD_ID ? "x" : txn_id, row->shape == MODEL_NO_WALLET ? ",'other':" : ",'walletId':",
                   (unsigned)row->wallet, row->shape == MODEL_REPEATED ? ",'typeId':3,'typeId':3" : ",'typeId':3",
                   amount, texts[row->text], ",'currencyCode':'978'");
    fx_put(row->shape == MODEL_NOT_OBJECT ? "7" : line);
}

core_str_t model_page_body(model_page *page) {
    viva_parse_fx_reset();
    if (page->envelope == MODEL_ENVELOPE_OBJECT) fx_put("{'items':");
    fx_put("[");
    for (uint32_t index = 0; index < page->count; index++) {
        if (index > 0) fx_put(",");
        page->starts[index] = (uint32_t)fx_doc().len;
        put_row(&page->rows[index]);
    }
    if (page->envelope != MODEL_ENVELOPE_CUT) fx_put("]");
    if (page->envelope == MODEL_ENVELOPE_OBJECT) fx_put("}");
    return fx_doc();
}

static void expect_txn(const model_row *row, bank_wallet_txn *txn) {
    memset(txn, 0, sizeof *txn);
    viva_parse_fx_id(fx_numbered_uuid("5e6f7a8b-9c0d-4e1f-a2b3-", row->number), txn->txn_id);
    txn->created_utc = CREATED_UTC;
    txn->amount_cents = row->cents;
    txn->balance_after_cents = BALANCE_AFTER;
    txn->wallet = row->wallet;
    txn->subtype = 5;
    txn->type = 3;
    txn->text_len = (uint8_t)strlen(kept[row->text]);
    memcpy(txn->text, kept[row->text], txn->text_len);
}

static void refused(model_result *expected, uint8_t outcome) {
    memset(expected, 0, sizeof *expected);
    expected->outcome = outcome;
    expected->done.from_utc = BENCH_WINTER_FROM;
    expected->done.to_utc = BENCH_WINTER_TO;
    expected->done.answer = VIVA_ANSWER_MALFORMED;
}

static uint8_t page_outcome(const model_page *page) {
    if (page->envelope != MODEL_ENVELOPE_GOOD) return OUTCALL_OUTCOME_BAD_ANSWER;
    if (page->count > VIVA_PARSE_ROWS_MAX) return OUTCALL_OUTCOME_TOO_LARGE;
    if (!page->blob && page->count > VIVA_PARSE_SLICE_ROWS) return OUTCALL_OUTCOME_BAD_ANSWER;
    return OUTCALL_OUTCOME_OK;
}

void model_page_expect(const model_page *page, model_result *expected) {
    refused(expected, page_outcome(page));
    if (expected->outcome != OUTCALL_OUTCOME_OK) return;
    for (uint32_t index = 0; index < page->count; index++) {
        if (page->rows[index].shape == MODEL_VALID) expect_txn(&page->rows[index], &expected->puts[expected->put_count++]);
    }
    expected->done.rows = page->count;
    expected->done.put = expected->put_count;
    expected->done.skipped = page->count - expected->put_count;
    expected->done.answer = VIVA_ANSWER_DATA;
    expected->done.flags = page->count < VIVA_PARSE_TXN_PAGE_ROWS ? VIVA_DONE_LIST_COMPLETE : 0;
    expected->commands = expected->put_count;
}
