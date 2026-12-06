#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/rest.h"

enum { ENTRY_HEAD_BYTES = 40 };

typedef struct entry_head {
    uint16_t kind;
    uint16_t selector;
    uint32_t len;
    int64_t time_us;
    uint8_t stored;
    uint8_t reserved[7];
    uint64_t seq;
    uint64_t cause;
} entry_head;

_Static_assert(sizeof(entry_head) == ENTRY_HEAD_BYTES, "the journal entry head of the README is 40 bytes");

static uint32_t entry_bytes(uint32_t len) {
    return ENTRY_HEAD_BYTES + (len + 7u) / 8u * 8u;
}

static bool entry_is(const entry_head *entry, const unsigned char *payload, const rest_record *record) {
    bool received = record->type == RAWFILE_RECEIVED;
    if (entry->kind != record->head.kind || entry->len != record->head.len) return false;
    if (entry->seq != record->head.seq || entry->cause != record->head.cause) return false;
    if (entry->time_us != record->head.time_us || entry->stored != (received ? 1u : 0u)) return false;
    return entry->len == 0 || memcmp(payload, record->payload, entry->len) == 0;
}

bool rest_journal_is(const evtest_kit *kit, const rest_record *records, uint32_t count) {
    uint32_t offset = 0;
    uint32_t index = 0;
    while (offset < kit->journal_used) {
        entry_head entry;
        if (kit->journal_used - offset < ENTRY_HEAD_BYTES || index >= count) return false;
        memcpy(&entry, kit->extra.journal + offset, sizeof entry);
        if (entry.len > REST_PAYLOAD_CAP || entry_bytes(entry.len) > kit->journal_used - offset) return false;
        if (!entry_is(&entry, kit->extra.journal + offset + ENTRY_HEAD_BYTES, &records[index])) return false;
        offset += entry_bytes(entry.len);
        index++;
    }
    return index == count;
}

bool rest_outputs_are(const evtest *bench, const rest_record *records, uint32_t count) {
    if (evtest_output_count(bench) != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(bench, index, &head, &payload)) return false;
        if (memcmp(&head, &records[index].head, sizeof head) != 0) return false;
        if (head.len > 0 && memcmp(payload, records[index].payload, head.len) != 0) return false;
    }
    return true;
}
