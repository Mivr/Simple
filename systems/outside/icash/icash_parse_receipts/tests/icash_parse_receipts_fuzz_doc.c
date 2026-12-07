#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_fuzz.h"

enum { LIST_MOST = 24, PAGE_LEAST = 65, PAGE_MOST = 90, LONG_LEAST = 132, LONG_MOST = 160 };
enum { DOC_MODES = 4, OP_KEYS = 8, PAYMENT_KEYS = 2, LINE_KEYS = 4, PARTS_MOST = 6 };

typedef struct doc_writer {
    unsigned char *body;
    uint32_t room;
    uint32_t used;
    uint64_t state;
    uint32_t next_id;
    bool clean;
} doc_writer;

static const char *const values[] = {
    "1", "0", "3", "4", "null", "'4'", "'NORMAL'", "'DELETED'", "'POS_OPEN'", "'TEMP'", "'Sell'", "'ReturnClient'",
    "'Revision'", "'2025-12-05 21:00:00'", "'0000-00-00 00:00:00'", "'2025-03-30 03:30:00'", "'2025-12-05T21:00'",
    "'6.500000'", "-0.005", "'1e3'", "'9999999999999.999999'", "'-12.50000'", "2147483647", "4294967296", "-1",
    "1.5", "''", "{}", "[1]", "true", "'x'", "'TIP-1'", "'9001'", "'1,2'", "'Бира'", "'a\\u0000b'",
};

static const char *const op_keys[OP_KEYS] = {
    "OperationID", "OperationStatus", "OperationType", "OperationCompleteDate", "OperationPosCompleteDate",
    "OperationCreateDate", "OperationCashRegisterID", "OperationPayedSum",
};

static const char *const op_values[OP_KEYS] = {
    "", "'NORMAL'", "'Sell'", "'2025-12-05 21:00:00'", "'2025-12-05 20:59:00'", "'2025-12-05 20:40:00'", "4",
    "'4.00000'",
};

static const char *const statuses[] = {"'NORMAL'", "'POS_OPEN'", "'DELETED'"};

static const char *const payment_keys[PAYMENT_KEYS] = {"PaymentPayTypeID", "PaymentSum"};

static const char *const line_keys[LINE_KEYS] = {
    "OperationSaleItemStatus", "SaleItemInventoryID", "OperationSaleItemPMUQuantity", "OperationSaleItemPrice"};

static uint32_t draw(doc_writer *writer, uint32_t below) {
    writer->state ^= writer->state << 13;
    writer->state ^= writer->state >> 7;
    writer->state ^= writer->state << 17;
    return below == 0 ? 0 : (uint32_t)(writer->state % below);
}

static void put(doc_writer *writer, const char *text) {
    for (const char *cursor = text; *cursor != 0 && writer->used < writer->room; cursor++) {
        writer->body[writer->used++] = *cursor == '\'' ? '"' : (unsigned char)*cursor;
    }
}

static void put_id(doc_writer *writer) {
    char number[16];
    writer->next_id += draw(writer, 6) == 0 ? 0u : 1u + draw(writer, 3);
    snprintf(number, sizeof number, "%u", (unsigned)writer->next_id);
    put(writer, number);
}

static void put_value(doc_writer *writer, bool identity) {
    if (identity && draw(writer, 4) != 0) put_id(writer);
    else put(writer, values[draw(writer, sizeof values / sizeof values[0])]);
}

static void put_key(doc_writer *writer, const char *key, bool first) {
    put(writer, first ? "'" : ",'");
    put(writer, key);
    put(writer, "':");
}

static void put_clean(doc_writer *writer, const char *status) {
    uint32_t keys = (status == statuses[1] ? 0x27u : 0x0Fu) | (draw(writer, 4) == 0 ? 0xFFu : 0xC0u & draw(writer, 256));
    put(writer, "{");
    for (uint32_t index = 0; index < OP_KEYS; index++) {
        if ((keys & (1u << index)) == 0) continue;
        put_key(writer, op_keys[index], index == 0);
        if (index == 0) put_id(writer);
        else if (draw(writer, 60) == 0) put_value(writer, false);
        else put(writer, index == 1 ? status : op_values[index]);
    }
    put(writer, "}");
}

static void put_object(doc_writer *writer, const char *const *keys, uint32_t count, bool identity) {
    bool first = true;
    put(writer, "{");
    for (uint32_t index = 0; index < count; index++) {
        uint32_t times = draw(writer, 12) == 0 ? 0u : draw(writer, 30) == 0 ? 2u : 1u;
        for (uint32_t turn = 0; turn < times; turn++) {
            put_key(writer, keys[index], first);
            first = false;
            put_value(writer, identity && index == 0);
        }
    }
    put(writer, "}");
}

static void put_row(doc_writer *writer, const char *status) {
    if (writer->clean) {
        put_clean(writer, status);
        return;
    }
    if (draw(writer, 24) == 0) {
        put(writer, values[draw(writer, sizeof values / sizeof values[0])]);
        return;
    }
    put_object(writer, op_keys, OP_KEYS, true);
}

static void put_total(doc_writer *writer, uint32_t rows) {
    char number[24];
    uint32_t mode = draw(writer, 6);
    if (mode == 0) return;
    snprintf(number, sizeof number, mode == 1 ? "'%u'," : "%u,", (unsigned)(mode < 4 ? rows : draw(writer, 300)));
    put(writer, "'TotalRecords':");
    put(writer, mode == 5 ? "null," : number);
}

static void put_head(doc_writer *writer) {
    static const char *const heads[] = {"1", "1", "1", "'1'", "0", "2"};
    static const char *const messages[] = {"'Session expired'", "'Access denied!'", "'Bad signature or nonce'",
                                           "'No.\\u0001'", "null"};
    put(writer, "{'status':");
    put(writer, heads[draw(writer, 6)]);
    put(writer, ",'error_message':");
    put(writer, messages[draw(writer, 5)]);
    put(writer, ",'data':{");
}

static void put_rows(doc_writer *writer, const char *status, uint32_t least, uint32_t most) {
    uint32_t rows = least + draw(writer, most - least);
    put_total(writer, rows);
    put(writer, "'Data':[");
    for (uint32_t index = 0; index < rows; index++) {
        if (index > 0) put(writer, draw(writer, 200) == 0 ? " ,\n" : ",");
        put_row(writer, status);
    }
}

static void put_list(doc_writer *writer) {
    const char *status = statuses[draw(writer, 3)];
    writer->clean = draw(writer, 2) == 0;
    put_head(writer);
    put_rows(writer, status, 0, LIST_MOST);
    put(writer, draw(writer, 40) == 0 ? "]}" : "]}}");
}

static void put_parts(doc_writer *writer, const char *key, const char *const *keys, uint32_t count) {
    uint32_t parts = draw(writer, PARTS_MOST);
    put(writer, ",'");
    put(writer, key);
    put(writer, "':[");
    for (uint32_t index = 0; index < parts; index++) {
        if (index > 0) put(writer, ",");
        put_object(writer, keys, count, false);
    }
    put(writer, "]");
}

static void put_receipt(doc_writer *writer) {
    put_head(writer);
    put(writer, "'OperationCurrencyCode':'EUR'");
    for (uint32_t index = 0; index < OP_KEYS; index++) {
        if (draw(writer, 10) == 0) continue;
        put_key(writer, op_keys[index], false);
        if (draw(writer, 5) == 0) put_value(writer, index == 0);
        else put(writer, op_values[index][0] == 0 ? "5021" : op_values[index]);
    }
    if (draw(writer, 6) != 0) put_parts(writer, "OperationPayments", payment_keys, PAYMENT_KEYS);
    if (draw(writer, 6) != 0) put_parts(writer, "OperationSaleItems", line_keys, LINE_KEYS);
    put(writer, "}}");
}

static doc_writer writer_for(const uint8_t *data, uint32_t size, unsigned char *body, uint32_t room) {
    doc_writer writer = {.body = body, .room = room, .used = 0, .state = 0x9E3779B97F4A7C15u, .next_id = 0, .clean = false};
    for (uint32_t index = 0; index < size && index < 8; index++) writer.state ^= (uint64_t)data[index] << (8u * index);
    if (writer.state == 0) writer.state = 1;
    return writer;
}

uint32_t fuzz_document(const uint8_t *data, uint32_t size, unsigned char *body, uint32_t room) {
    doc_writer writer = writer_for(data, size, body, room);
    uint32_t mode = size == 0 ? 0 : data[0] % DOC_MODES;
    if (mode == 0) {
        uint32_t length = size < room ? size : room;
        if (length > 0) memcpy(body, data, length);
        return length;
    }
    if (mode == 3) put_receipt(&writer);
    else put_list(&writer);
    return writer.used;
}

uint32_t fuzz_page(const uint8_t *data, uint32_t size, uint16_t operation, unsigned char *body) {
    doc_writer writer = writer_for(data, size, body, FUZZ_BODY_BYTES);
    uint32_t status = operation == ICASH_OP_COMPLETED ? 0u : operation == ICASH_OP_OPEN ? 1u : 2u;
    writer.clean = draw(&writer, 4) != 0;
    put(&writer, "{'status':1,'data':{");
    if (draw(&writer, 8) == 0) put_rows(&writer, statuses[status], LONG_LEAST, LONG_MOST);
    else put_rows(&writer, statuses[status], PAGE_LEAST, PAGE_MOST);
    put(&writer, "]}}");
    return writer.used;
}
