#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

static bench_record records[BENCH_RECORDS_CAP];
static uint32_t record_count;

static const uint16_t command_kinds[] = {
    OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT,
    OUTSIDE_FOREIGN_MONEY_SALES_PUT_TAKEN_UP_TO,
    ICASH_LISTED,
};

void receipts_bench_clear(void) {
    record_count = 0;
}

void bench_keep_outputs(void) {
    const evtest *bench = &receipts_bench_kit()->bench;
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

uint32_t receipts_bench_records(void) {
    return record_count;
}

const bench_record *bench_record_at(uint32_t index) {
    return index < record_count ? &records[index] : NULL;
}

uint32_t receipts_bench_find(uint16_t kind, uint32_t nth) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < record_count; index++) {
        if (records[index].kind != kind) continue;
        if (seen == nth) return index;
        seen++;
    }
    return BENCH_NO_INDEX;
}

bool receipts_bench_output(uint16_t kind, void *into, uint32_t length) {
    uint32_t index = receipts_bench_find(kind, 0);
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

uint32_t receipts_bench_count(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < record_count; index++) {
        if (is_command(records[index].kind)) count++;
    }
    return count;
}

uint16_t bench_command_kind(uint32_t index) {
    const bench_record *record = command_at(index);
    return record == NULL ? EV_NO_KIND : record->kind;
}

bool receipts_bench_command_is(uint32_t index, uint16_t kind, const void *payload, uint32_t length) {
    const bench_record *record = command_at(index);
    if (record == NULL || record->kind != kind || record->len != length || length > BENCH_RECORD_BYTES) return false;
    return memcmp(record->bytes, payload, length) == 0;
}

bool receipts_bench_step_outputs(const uint16_t *kinds, uint32_t count) {
    const evtest *bench = &receipts_bench_kit()->bench;
    if (evtest_output_count(bench) != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head = {0};
        const unsigned char *payload = NULL;
        if (!evtest_output(bench, index, &head, &payload) || head.kind != kinds[index]) return false;
    }
    return true;
}

uint32_t receipts_bench_count_of(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < record_count; index++) count += records[index].kind == kind ? 1u : 0u;
    return count;
}

bool bench_nth_is(uint16_t kind, uint32_t nth, const void *payload, uint32_t length) {
    uint32_t index = receipts_bench_find(kind, nth);
    if (index == BENCH_NO_INDEX || records[index].len != length || length > BENCH_RECORD_BYTES) return false;
    return memcmp(records[index].bytes, payload, length) == 0;
}

money_sales_receipt receipts_bench_receipt(uint32_t receipt, int64_t night_utc, bench_sort sort) {
    money_sales_receipt put;
    memset(&put, 0, sizeof put);
    put.receipt = receipt;
    put.night = eutime_night(night_utc, ICASH_PARSE_RECEIPTS_UTC_OFFSET_S);
    put.status = sort.status;
    put.kind = sort.kind;
    put.reg = sort.reg;
    return put;
}

icash_listed receipts_bench_listed(bench_chunk chunk, uint32_t first, uint8_t count) {
    icash_listed listed;
    memset(&listed, 0, sizeof listed);
    listed.listing = chunk.listing;
    listed.count = count;
    listed.flags = chunk.flags;
    listed.prev_id = chunk.prev_id;
    for (uint8_t slot = 0; slot < count && slot < ICASH_LISTED_IDS; slot++) listed.ids[slot] = first + slot;
    return listed;
}
