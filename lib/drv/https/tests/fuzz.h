#ifndef LIB_DRV_HTTPS_TESTS_FUZZ_H
#define LIB_DRV_HTTPS_TESTS_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/https/tests/fixture.h"

enum {
    FZ_SECRETS = 5,
    FZ_BOUND_HOSTS = 3,
    FZ_NO_HOST = FZ_BOUND_HOSTS,
    FZ_EXPECTED = 64,
    FZ_TAKES_MOST = 48,
    FZ_FRAMING_BYTES = 26,
    FZ_BODY_MOST = 320,
    FZ_START_BY_MS = 5000,
    FZ_CREDENTIALS_BYTES = 1024
};

typedef enum fz_stage { FZ_CONNECT = 0, FZ_HANDSHAKE, FZ_WRITE, FZ_READ, FZ_ANSWER } fz_stage;

typedef enum fz_fill { FZ_FILL_OK = 0, FZ_FILL_FAILS, FZ_FILL_UNKNOWN, FZ_MALFORMED } fz_fill;

typedef struct fz_script {
    uint8_t stage;
    uint8_t outcome;
    uint8_t reported;
    uint8_t offset_choice;
    uint16_t status;
    uint16_t reserved;
    uint32_t offset_word;
    uint32_t retry_after_s;
    uint32_t advance_ms;
    size_t claimed_len;
    size_t body_len;
    unsigned char body[FZ_BODY_MOST + 64];
} fz_script;

typedef struct fz_seen {
    uint32_t calls;
    uint8_t stage;
    uint8_t outcome;
    uint16_t reserved;
    size_t wire_bytes;
    size_t sent;
    size_t delivered;
} fz_seen;

typedef struct fz_queued {
    uint64_t go_seq;
    uint64_t taken_ms;
    uint8_t subsystem;
    uint8_t host;
    uint8_t fill;
    uint8_t reserved[5];
} fz_queued;

typedef struct fz_expected {
    uint64_t go_seq;
    uint16_t outcomes;
    uint8_t subsystem;
    uint8_t exchanged;
    uint8_t held;
    uint8_t body_held;
    uint8_t arrived;
    uint8_t reserved;
} fz_expected;

typedef struct fz_model {
    uint8_t bound[FZ_SECRETS];
    uint8_t echoed;
    uint16_t reserved;
    uint32_t first;
    uint32_t count;
    uint32_t expected_count;
    uint64_t next_seq;
    fz_queued queue[HTTPS_QUEUE];
    fz_expected expected[FZ_EXPECTED];
} fz_model;

extern fz_script fz_next;
extern fz_seen fz_wire;
extern fz_model fz_state;
extern const char *const FZ_SECRET_NAMES[FZ_SECRETS];
extern const char *const FZ_SECRET_VALUES[FZ_SECRETS];

void fz_require(bool holds);
https_transport fz_transport(void);
uint64_t fz_now(void);

void fz_prepare(void);
void fz_begin(uint16_t bindings);
uint8_t fz_host_index(core_str_t host);
uint8_t fz_held(uint8_t host);
uint8_t fz_runs(const unsigned char *bytes, size_t len, uint8_t secrets_mask);
uint8_t fz_echoes(const unsigned char *bytes, size_t len);
void fz_expect(const fz_queued *entry, uint16_t outcomes, uint8_t exchanged, uint8_t body_held);
void fz_queue_push(const fz_queued *entry);
fz_queued fz_queue_pop(void);
void fz_end(void);

#endif
