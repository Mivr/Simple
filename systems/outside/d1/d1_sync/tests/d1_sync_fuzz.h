#ifndef SYSTEMS_OUTSIDE_D1_D1_SYNC_TESTS_D1_SYNC_FUZZ_H
#define SYSTEMS_OUTSIDE_D1_D1_SYNC_TESTS_D1_SYNC_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { FUZZ_PAYLOAD_BYTES = 128 };

typedef struct fuzz_record {
    const unsigned char *payload;
    uint32_t length;
    int64_t time_us;
    uint64_t seq;
} fuzz_record;

bool d1_sync_fuzz_known(uint16_t operation);
bool fuzz_change_op(uint16_t operation);
uint8_t fuzz_stream_of(uint16_t operation);
uint32_t d1_sync_fuzz_left_after(const d1_sync_sync *sync, uint32_t count, uint32_t step_s);
void fuzz_set(d1_sync_sync *sync, uint32_t count, uint32_t seconds);
int64_t fuzz_retry(uint8_t rounds);
int64_t fuzz_wait(uint8_t streak, uint32_t retry_after_s);
void fuzz_end_model(d1_sync_sync *expected, const d1_ended *ended);
bool d1_sync_fuzz_fold_holds(const d1_sync_sync *before, const d1_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record);
bool d1_sync_fuzz_outputs_hold(const d1_sync_sync *sync, uint16_t kind, const fuzz_record *record);
void d1_sync_fuzz_tie(const d1_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie);
void d1_sync_fuzz_host_world(uint8_t choice);
bool fuzz_host_waiting(void);
uint32_t fuzz_wakes(clock_wake *first);
const outside_venue_venue *fuzz_host_venue(void);
bool d1_sync_fuzz_host_deliver(const d1_sync_sync *sync, uint16_t kind, const fuzz_record *record, bool stored);
uint32_t d1_sync_fuzz_outputs(void);
uint16_t d1_sync_fuzz_output_kind(uint32_t index);
bool d1_sync_fuzz_output_at(uint32_t index, ev_head *head, const unsigned char **payload);
bool d1_sync_fuzz_output(uint16_t kind, void *into, uint32_t length);
bool d1_sync_fuzz_kinds(const uint16_t *kinds, uint32_t count);

#endif
