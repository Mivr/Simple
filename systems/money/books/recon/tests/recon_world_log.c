#include <string.h>

#include "systems/money/books/recon/tests/recon_world.h"

enum { LOG_BYTES = 262144, LOG_ENTRIES = 4096 };

typedef struct log_entry {
    uint32_t start;
    uint32_t length;
    uint16_t kind;
    uint16_t reserved;
} log_entry;

static _Alignas(8) unsigned char log_bytes[LOG_BYTES];
static log_entry entries[LOG_ENTRIES];
static uint32_t entry_count;
static uint32_t bytes_used;
static bool logging;

void world_log_start(void) {
    entry_count = 0;
    bytes_used = 0;
    logging = true;
}

void world_log_stop(void) {
    logging = false;
}

static uint32_t aligned(uint32_t length) {
    return (length + 7u) & ~7u;
}

void world_log_put(uint16_t kind, const void *fixed, uint32_t fixed_len, ev_bytes tail) {
    uint32_t length = fixed_len + tail.len;
    if (!logging || entry_count >= LOG_ENTRIES || LOG_BYTES - bytes_used < aligned(length)) return;
    memcpy(log_bytes + bytes_used, fixed, fixed_len);
    if (tail.len > 0) memcpy(log_bytes + bytes_used + fixed_len, tail.bytes, tail.len);
    entries[entry_count] = (log_entry){.start = bytes_used, .length = length, .kind = kind, .reserved = 0};
    entry_count++;
    bytes_used += aligned(length);
}

uint32_t world_log_count(void) {
    return entry_count;
}

bool world_log_entry(uint32_t index, ev_head *head, const unsigned char **payload) {
    if (index >= entry_count) return false;
    memset(head, 0, sizeof *head);
    head->kind = entries[index].kind;
    head->len = entries[index].length;
    head->seq = index + 1u;
    *payload = log_bytes + entries[index].start;
    return true;
}
