#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

static bench_record records[BENCH_RECORDS_CAP];
static uint32_t record_count;

static const uint16_t command_kinds[] = {
    OUTSIDE_FOREIGN_POS_PUT_GROUP,         OUTSIDE_FOREIGN_POS_PUT_ITEM,     OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME,
    OUTSIDE_FOREIGN_POS_PULL_COMPLETE,     OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME,
    OUTSIDE_FOREIGN_POS_PUT_CATEGORY,      OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE,
};

void menu_bench_clear(void) {
    record_count = 0;
}

void menu_bench_keep_outputs(void) {
    const evtest *bench = &menu_bench_kit()->bench;
    for (uint32_t index = 0; index < evtest_output_count(bench) && record_count < BENCH_RECORDS_CAP; index++) {
        ev_head head = {0};
        const unsigned char *payload = NULL;
        bench_record *record = &records[record_count];
        if (!evtest_output(bench, index, &head, &payload) || payload == NULL) continue;
        memset(record, 0, sizeof *record);
        record->seq = head.seq;
        record->kind = head.kind;
        record->len = head.len;
        memcpy(record->bytes, payload, head.len < BENCH_RECORD_BYTES ? head.len : BENCH_RECORD_BYTES);
        record_count++;
    }
}

uint32_t bench_records(void) {
    return record_count;
}

const bench_record *menu_bench_record_at(uint32_t index) {
    return index < record_count ? &records[index] : NULL;
}

uint32_t bench_find(uint16_t kind, uint32_t nth) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < record_count; index++) {
        if (records[index].kind != kind) continue;
        if (seen == nth) return index;
        seen++;
    }
    return BENCH_NO_INDEX;
}

bool menu_bench_output(uint16_t kind, void *into, uint32_t length) {
    uint32_t index = bench_find(kind, 0);
    if (index == BENCH_NO_INDEX || records[index].len != length || length > BENCH_RECORD_BYTES) return false;
    memcpy(into, records[index].bytes, length);
    return true;
}

static bool is_command(uint16_t kind) {
    for (uint32_t index = 0; index < sizeof command_kinds / sizeof command_kinds[0]; index++) {
        if (command_kinds[index] == kind) return true;
    }
    return false;
}

static const bench_record *command_at(uint32_t nth) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < record_count; index++) {
        if (!is_command(records[index].kind)) continue;
        if (seen == nth) return &records[index];
        seen++;
    }
    return NULL;
}

uint32_t menu_bench_count(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < record_count; index++) {
        if (is_command(records[index].kind)) count++;
    }
    return count;
}

uint16_t menu_bench_command_kind(uint32_t index) {
    const bench_record *record = command_at(index);
    return record == NULL ? EV_NO_KIND : record->kind;
}

bool bench_command(uint32_t index, uint16_t kind, void *into, uint32_t length) {
    const bench_record *record = command_at(index);
    if (record == NULL || record->kind != kind || record->len != length || length > BENCH_RECORD_BYTES) return false;
    memcpy(into, record->bytes, length);
    return true;
}

bool bench_command_is(uint32_t index, uint16_t kind, const void *payload, uint32_t length) {
    const bench_record *record = command_at(index);
    if (record == NULL || record->kind != kind || record->len != length || length > BENCH_RECORD_BYTES) return false;
    return memcmp(record->bytes, payload, length) == 0;
}

bool menu_bench_step_outputs(const uint16_t *kinds, uint32_t count) {
    const evtest *bench = &menu_bench_kit()->bench;
    if (evtest_output_count(bench) != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head = {0};
        const unsigned char *payload = NULL;
        if (!evtest_output(bench, index, &head, &payload) || head.kind != kinds[index]) return false;
    }
    return true;
}

bool bench_refusal_is(uint32_t call, const char *reason) {
    icash_refusal_text text, expected;
    uint32_t position = bench_find(ICASH_REFUSAL_TEXT, 0);
    memset(&expected, 0, sizeof expected);
    expected.call = call;
    strncpy(expected.reason, reason, sizeof expected.reason);
    if (position == BENCH_NO_INDEX || bench_find(ICASH_REFUSAL_TEXT, 1) != BENCH_NO_INDEX) return false;
    if (position + 1u != bench_find(ICASH_OUTCALL_RESULT, 0) || !menu_bench_output(ICASH_REFUSAL_TEXT, &text, sizeof text)) return false;
    return memcmp(&text, &expected, sizeof text) == 0;
}

pos_put_item menu_bench_put_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, const char *inv) {
    pos_put_item put;
    memset(&put, 0, sizeof put);
    put.pos_id = pos_id;
    put.prev_pos_id = prev_pos_id;
    put.price_cents = price_cents;
    put.tax_group = 2;
    put.unit = 1;
    strncpy(put.inv, inv, sizeof put.inv - 1u);
    return put;
}

pos_put_name menu_bench_put_name(uint32_t pos_id, const char *name, uint8_t flags) {
    pos_put_name put;
    memset(&put, 0, sizeof put);
    put.pos_id = pos_id;
    put.flags = flags;
    strncpy(put.name, name, sizeof put.name);
    return put;
}

pos_group menu_bench_put_group(uint32_t group, const char *name, uint8_t flags) {
    pos_group put;
    memset(&put, 0, sizeof put);
    put.group = group;
    put.flags = flags;
    strncpy(put.name, name, sizeof put.name);
    return put;
}

pos_put_category bench_put_category(uint32_t group, uint32_t prev_group, int32_t order, uint8_t flags) {
    pos_put_category put;
    memset(&put, 0, sizeof put);
    put.group = group;
    put.prev_group = prev_group;
    put.order = order;
    put.flags = flags;
    return put;
}

bool bench_listed_at(uint32_t index, const pos_group *name, const pos_put_category *put) {
    return bench_command_is(index, OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, name, sizeof *name) &&
           bench_command_is(index + 1u, OUTSIDE_FOREIGN_POS_PUT_CATEGORY, put, sizeof *put);
}
