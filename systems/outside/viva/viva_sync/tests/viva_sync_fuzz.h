#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_TESTS_VIVA_SYNC_FUZZ_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_TESTS_VIVA_SYNC_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { FUZZ_PAYLOAD_BYTES = 128 };

typedef struct fuzz_record {
    const unsigned char *payload;
    uint32_t length;
    int64_t time_us;
    uint64_t seq;
} fuzz_record;

bool fuzz_known(uint16_t operation);
uint32_t fuzz_next(uint32_t call);
uint32_t fuzz_left_after(const viva_sync_sync *sync, uint32_t count, uint32_t step_s);
bool fuzz_fold_holds(const viva_sync_sync *before, const viva_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record);
bool fuzz_book_holds(const viva_sync_sync *before, const viva_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record);
bool fuzz_outputs_hold(const viva_sync_sync *sync, uint16_t kind, const fuzz_record *record);
bool fuzz_calls_hold(const viva_sync_sync *before, const viva_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record);
bool fuzz_ours(uint16_t kind, const uint8_t *subject, int32_t *night);
bool fuzz_is_raised(const viva_sync_sync *sync, int32_t night);
void fuzz_subject(int32_t night, uint8_t *subject);
void fuzz_tie(const viva_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie);
void fuzz_host_world(uint8_t choice);
const viva_sync_world *fuzz_host_reads(int64_t now_utc);
bool fuzz_host_deliver(const viva_sync_sync *sync, uint16_t kind, const fuzz_record *record, bool stored);
uint32_t fuzz_outputs(void);
uint32_t fuzz_wakes(clock_wake *first);
uint16_t fuzz_output_kind(uint32_t index);
bool viva_sync_fuzz_output_at(uint32_t index, ev_head *head, const unsigned char **payload);
bool fuzz_output(uint16_t kind, void *into, uint32_t length);
bool fuzz_kinds(const uint16_t *kinds, uint32_t count);

#endif
