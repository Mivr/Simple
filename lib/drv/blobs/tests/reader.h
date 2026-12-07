#ifndef LIB_DRV_BLOBS_TESTS_READER_H
#define LIB_DRV_BLOBS_TESTS_READER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/blobs/tests/fixture.h"

enum {
    READER_STORED = EV_SCOPE_KINDS + 0,
    READER_ASK = EV_SCOPE_KINDS + 1,
    READER_SEEN = EV_SCOPE_KINDS + 2,
    READER_UNUSED_PART = EV_SCOPE_KINDS + 3,
    READER_UNUSED_CLOSE = EV_SCOPE_KINDS + 4,
    READER_HASHES = 3,
    READER_SAMPLE = 16,
    READER_BLOB_BYTES = 64,
    READER_SEED = 5
};

typedef struct reader_book {
    uint64_t refused;
    uint64_t reason;
    uint64_t seen;
    uint64_t stored;
    uint16_t kind;
    uint16_t emit_kind;
    uint32_t reserved;
} reader_book;

typedef struct reader_outlet {
    uint32_t records;
    uint32_t hits;
    unsigned char third[READER_SAMPLE];
    unsigned char samples[READER_HASHES][READER_SAMPLE];
} reader_outlet;

extern reader_outlet reader_seen;
extern uint32_t reader_window_calls;
extern unsigned char reader_contents[READER_HASHES][READER_BLOB_BYTES];
extern unsigned char reader_hashes[READER_HASHES][IO_HASH_BYTES];

bool reader_open(void);
bool reader_put_three(void);
bool reader_ask(uint32_t reads);
const reader_book *reader_kept_book(void);

#endif
