#include <stdio.h>
#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { UUID_ROOM = 40, UUID_SLOTS = 8, HEX_DIGITS = 32, ROW_ROOM = 160 };

static char doc_room[BENCH_DOC_ROOM];
static size_t doc_used;
static char uuid_room[UUID_SLOTS][UUID_ROOM];
static uint32_t uuid_next;

void viva_parse_fx_reset(void) {
    doc_used = 0;
}

void fx_put(const char *text) {
    for (size_t index = 0; text[index] != '\0' && doc_used < sizeof doc_room; index++) {
        doc_room[doc_used++] = text[index] == '\'' ? '"' : text[index];
    }
}

core_str_t fx_doc(void) {
    return (core_str_t){doc_room, doc_used};
}

core_str_t fx_json(const char *text) {
    viva_parse_fx_reset();
    fx_put(text);
    return fx_doc();
}

static int hex_value(char digit) {
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
    if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
    return 0;
}

void viva_parse_fx_id(const char *uuid, uint8_t ident[16]) {
    size_t place = 0;
    memset(ident, 0, 16);
    for (size_t index = 0; uuid[index] != '\0' && place < HEX_DIGITS; index++) {
        if (uuid[index] == '-') continue;
        ident[place / 2] = (uint8_t)(ident[place / 2] | hex_value(uuid[index]) << (place % 2 == 0 ? 4 : 0));
        place++;
    }
}

const char *fx_numbered_uuid(const char *prefix, uint32_t number) {
    char *slot = uuid_room[uuid_next++ % UUID_SLOTS];
    (void)snprintf(slot, UUID_ROOM, "%s%012x", prefix, (unsigned)number);
    return slot;
}

void fx_sales_open(void) {
    fx_put("{'Transactions':[");
}

void fx_sales_close(void) {
    fx_put("],'ErrorCode':0,'ErrorText':null,'Success':true}");
}

void fx_txn(const char *txn_id, const char *wallet, const char *texts) {
    fx_put("{'accountTransactionId':'");
    fx_put(txn_id);
    fx_put("','created':'2026-11-28T10:00:00.1234567+02:00','walletId':");
    fx_put(wallet);
    fx_put(",'typeId':3,'subTypeId':5,'amount':-1.25,'targetAmount':1000.00");
    fx_put(texts);
    fx_put(",'currencyCode':'978','isAuthorization':false}");
}

core_str_t fx_txn_page(uint32_t rows) {
    viva_parse_fx_reset();
    fx_put("[");
    for (uint32_t index = 0; index < rows; index++) {
        if (index > 0) fx_put(",");
        fx_txn(fx_numbered_uuid("5e6f7a8b-9c0d-4e1f-a2b3-", index + 1u), "7", "");
    }
    fx_put("]");
    return fx_doc();
}

static void sale_row(uint32_t number) {
    fx_put("{'TransactionId':'");
    fx_put(fx_numbered_uuid("1f0e2d3c-4b5a-4968-8778-", number));
    fx_put("','InsDate':'2026-11-28T23:59:20.117+02:00','StatusId':'F',"
           "'TransactionType':{'TransactionTypeId':5,'Name':'CardCharge'},'Amount':3.0,'TipAmount':0.0,"
           "'Commission':0.03,'CurrencyCode':'978','SourceTerminalId':16000001,'ParentId':null}");
}

core_str_t fx_sales_page(uint32_t rows) {
    viva_parse_fx_reset();
    fx_sales_open();
    for (uint32_t index = 0; index < rows; index++) {
        if (index > 0) fx_put(",");
        sale_row(index + 1u);
    }
    fx_sales_close();
    return fx_doc();
}

core_str_t fx_payee_page(uint32_t rows) {
    char row[ROW_ROOM];
    viva_parse_fx_reset();
    fx_put("[");
    for (uint32_t index = 1; index <= rows; index++) {
        (void)snprintf(row, sizeof row, "%s{'BankAccountId':%u,'Iban':'BG39ZZZZ00001111111111'}", index == 1 ? "" : ",",
                       (unsigned)index);
        fx_put(row);
    }
    fx_put("]");
    return fx_doc();
}
