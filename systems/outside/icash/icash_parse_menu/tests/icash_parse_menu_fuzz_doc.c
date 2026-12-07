#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_fuzz.h"

enum { ROWS_MOST = 140, DOC_MODES = 4, ITEM_KEYS = 10, GROUP_KEYS = 14 };

typedef struct doc_writer {
    unsigned char *body;
    uint32_t room;
    uint32_t used;
    uint64_t state;
    uint32_t next_id;
    bool clean;
} doc_writer;

static const char *const values[] = {
    "1", "0", "41", "null", "'41'", "'Normal'", "'Deleted'", "'Archived'", "'6.500000'", "-0.005", "'1e3'",
    "'99999999.99'", "'3,7'", "' 3 , 7'", "'1,2,3,4,5'", "'Бира, Наливна'", "'А,Б,В,Г,Д'", "'Лимо\\u0000нада'",
    "'Безалкохолни напитки и сокове от плодове'", "2147483647", "2147483648", "4294967296", "-1", "1.5", "''", "{}",
    "[1]", "true", "'x'", "'2147483647'", "'created'", "'updated'", "-2147483648", "'007'",
};

static const char *const item_keys[ITEM_KEYS] = {
    "SaleItemID", "SaleItemStatus", "SaleItemForbidSales", "SaleItemSellPrice", "SaleItemTaxGroupID",
    "SaleItemPrimaryMeasureUnitID", "SaleItemInventoryID", "SaleItemGroupID", "SaleItemGroupName", "SaleItemName",
};

static const char *const group_keys[GROUP_KEYS] = {
    "SaleItemGroupID", "SaleItemGroupName", "SaleItemGroupStandID", "StandName", "SaleItemGroupComment",
    "SaleItemGroupImage", "SaleItemGroupOrder", "SaleItemGroupBulmarCreditSmetka",
    "SaleItemGroupBulmarCreditSubSmetka", "SaleItemGroupBulmarDebitSmetka", "SaleItemGroupBulmarDebitSubSmetka",
    "SaleItemGroupCreateUserID", "SaleItemGroupCreateDate", "SaleItemGroupColor",
};

static const char *const item_values[ITEM_KEYS] = {
    "", "'Normal'", "0", "'6.500000'", "2", "1", "'1041'", "'3,7'", "'Бира, Наливна'", "'Лимонада'",
};

static const char *const group_values[GROUP_KEYS] = {
    "", "'Напитки'", "null", "null", "''", "null", "1", "''", "''", "''", "''", "7", "'2025-03-14 19:05:00'", "",
};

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

static void put_value(doc_writer *writer, bool identity) {
    char number[16];
    if (identity && draw(writer, 4) != 0) {
        writer->next_id += draw(writer, 6) == 0 ? 0u : 1u + draw(writer, 3);
        snprintf(number, sizeof number, "%u", (unsigned)writer->next_id);
        put(writer, number);
        return;
    }
    put(writer, values[draw(writer, sizeof values / sizeof values[0])]);
}

static void put_key(doc_writer *writer, const char *key, bool first) {
    put(writer, first ? "'" : ",'");
    put(writer, key);
    put(writer, "':");
}

static void put_clean(doc_writer *writer, const char *const *keys, const char *const *good, uint32_t count) {
    put(writer, "{");
    for (uint32_t index = 0; index < count; index++) {
        if (good[index][0] == 0 && index > 0) continue;
        put_key(writer, keys[index], index == 0);
        if (index == 0 || draw(writer, 40) == 0) put_value(writer, index == 0);
        else put(writer, good[index]);
    }
    put(writer, "}");
}

static void put_row(doc_writer *writer, const char *const *keys, uint32_t count) {
    bool first = true;
    if (writer->clean) {
        put_clean(writer, keys, count == ITEM_KEYS ? item_values : group_values, count);
        return;
    }
    if (draw(writer, 24) == 0) {
        put(writer, values[draw(writer, sizeof values / sizeof values[0])]);
        return;
    }
    put(writer, "{");
    for (uint32_t index = 0; index < count; index++) {
        uint32_t times = draw(writer, 12) == 0 ? 0u : draw(writer, 30) == 0 ? 2u : 1u;
        for (uint32_t turn = 0; turn < times; turn++) {
            put_key(writer, keys[index], first);
            first = false;
            put_value(writer, index == 0);
        }
    }
    put(writer, "}");
}

static void put_total(doc_writer *writer, uint32_t rows) {
    char number[24];
    uint32_t mode = draw(writer, 6);
    if (mode == 0) return;
    snprintf(number, sizeof number, mode == 1 ? "'%u'," : "%u,", (unsigned)(mode < 4 ? rows : draw(writer, 300)));
    put(writer, "'TotalRecords':");
    put(writer, mode == 5 ? "null," : number);
}

static void put_list(doc_writer *writer, bool items) {
    static const char *const statuses[] = {"1", "1", "1", "'1'", "0", "2"};
    uint32_t rows = draw(writer, ROWS_MOST);
    writer->clean = draw(writer, 2) == 0;
    put(writer, "{'status':");
    put(writer, statuses[draw(writer, 6)]);
    put(writer, ",'error_message':'sort must be in list: x','data':{");
    put_total(writer, rows);
    put(writer, "'Data':[");
    for (uint32_t index = 0; index < rows; index++) {
        if (index > 0) put(writer, ",");
        put_row(writer, items ? item_keys : group_keys, items ? ITEM_KEYS : GROUP_KEYS);
    }
    put(writer, draw(writer, 40) == 0 ? "]}" : "]}}");
}

static void put_write(doc_writer *writer) {
    static const char *const messages[] = {"'Session expired'", "'Access denied!'", "'Bad signature or nonce'",
                                           "'No.\\u0001'", "null"};
    put(writer, "{'status':");
    put(writer, draw(writer, 3) == 0 ? "0" : "1");
    put(writer, ",'error_message':");
    put(writer, messages[draw(writer, 5)]);
    put(writer, ",'data':{'SaleItemID':");
    put_value(writer, false);
    put(writer, ",'SaleItemGroupID':");
    put_value(writer, false);
    put(writer, ",'mode':");
    put_value(writer, false);
    put(writer, "}}");
}

uint32_t menu_fuzz_document(const uint8_t *data, uint32_t size, unsigned char *body, uint32_t room) {
    doc_writer writer = {.body = body, .room = room, .used = 0, .state = 0x9E3779B97F4A7C15u, .next_id = 0, .clean = false};
    uint32_t mode = size == 0 ? 0 : data[0] % DOC_MODES;
    for (uint32_t index = 0; index < size && index < 8; index++) writer.state ^= (uint64_t)data[index] << (8u * index);
    if (writer.state == 0) writer.state = 1;
    if (mode == 0) {
        uint32_t length = size < room ? size : room;
        if (length > 0) memcpy(body, data, length);
        return length;
    }
    if (mode == 3) put_write(&writer);
    else put_list(&writer, mode == 1);
    return writer.used;
}
