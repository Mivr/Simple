#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_TESTS_ICASH_SYNC_FUZZ_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_TESTS_ICASH_SYNC_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { FUZZ_PAYLOAD_BYTES = 80 };

typedef struct fuzz_record {
    const unsigned char *payload;
    uint32_t length;
    int64_t time_us;
    uint64_t seq;
} fuzz_record;

bool icash_sync_fuzz_known(uint16_t operation);
uint32_t icash_sync_fuzz_left_after(const icash_sync_sync *sync, uint32_t count, uint32_t step_s);
bool icash_sync_fuzz_fold_holds(const icash_sync_sync *before, const icash_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record);
bool icash_sync_fuzz_outputs_hold(const icash_sync_sync *sync, uint16_t kind, const fuzz_record *record);
void icash_sync_fuzz_tie(const icash_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie);
void icash_sync_fuzz_host_world(uint8_t choice);
bool icash_sync_fuzz_host_deliver(const icash_sync_sync *sync, uint16_t kind, const fuzz_record *record, bool stored);
uint32_t icash_sync_fuzz_outputs(void);
uint16_t icash_sync_fuzz_output_kind(uint32_t index);
bool icash_sync_fuzz_output_at(uint32_t index, ev_head *head, const unsigned char **payload);
bool icash_sync_fuzz_output(uint16_t kind, void *into, uint32_t length);
bool icash_sync_fuzz_kinds(const uint16_t *kinds, uint32_t count);
uint32_t fuzz_wakes(clock_wake *first);
const outside_money_money *fuzz_host_money(void);
const outside_venue_venue *fuzz_host_venue(void);
bool fuzz_queue_holds(const icash_sync_sync *before, const icash_sync_sync *after, const uint32_t *ids, uint32_t count);

#endif
