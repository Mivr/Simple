#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

static char doc[BENCH_DOC_BYTES];
static size_t doc_length;
static uint32_t rows;

void bench_doc_begin(void) {
    doc_length = 0;
    doc[0] = 0;
}

void bench_doc_put(const char *text) {
    size_t length = strlen(text);
    if (length > sizeof doc - 1u - doc_length) length = sizeof doc - 1u - doc_length;
    memcpy(doc + doc_length, text, length);
    doc_length += length;
    doc[doc_length] = 0;
}

const char *bench_doc(void) {
    return doc;
}

bench_row bench_normal_row(void) {
    bench_row row = {"'NORMAL'", "'Sell'", "'2025-12-05 21:00:00'", "'2025-12-05 20:40:00'", "4", "'4.00000'"};
    return row;
}

void bench_list_begin(void) {
    bench_doc_begin();
    rows = 0;
    bench_doc_put("{'status':1,'data':{'Data':[");
}

static void field(const char *key, const char *value) {
    if (value == NULL) return;
    bench_doc_put(",'");
    bench_doc_put(key);
    bench_doc_put("':");
    bench_doc_put(value);
}

void bench_list_add(uint32_t receipt, const bench_row *row) {
    char text[32];
    snprintf(text, sizeof text, "%s{'OperationID':%u", rows == 0 ? "" : ",", (unsigned)receipt);
    bench_doc_put(text);
    field("OperationStatus", row->status);
    field("OperationType", row->type);
    field("OperationCompleteDate", row->complete);
    field("OperationCreateDate", row->create);
    field("OperationCashRegisterID", row->reg);
    field("OperationPayedSum", row->payed);
    bench_doc_put("}");
    rows++;
}

void bench_list_many(uint32_t first, uint32_t count, const bench_row *row) {
    for (uint32_t index = 0; index < count; index++) bench_list_add(first + index, row);
}

const char *bench_list_end(const char *total) {
    bench_doc_put("]");
    if (total != NULL) {
        bench_doc_put(",'TotalRecords':");
        bench_doc_put(total);
    }
    bench_doc_put("}}");
    return doc;
}

bench_parsed bench_list_finish(uint16_t operation, const icash_arg *arg, const char *total) {
    return receipts_bench_parse(operation, arg, bench_list_end(total));
}

const char *bench_open_page(uint32_t first, uint32_t count, const char *total) {
    bench_row row = bench_normal_row();
    row.status = "'POS_OPEN'";
    bench_list_begin();
    bench_list_many(first, count, &row);
    return bench_list_end(total);
}
