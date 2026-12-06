#ifndef DLOG_H
#define DLOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/ev/ev.h"

static const uint64_t DLOG_MAGIC = 0x31474F4C44u;

enum { DLOG_HDR_BYTES = 32, DLOG_REC_BYTES = 104 };

typedef enum dlog_rc_t { DLOG_OK = 0, DLOG_ARG, DLOG_IO, DLOG_CORRUPT, DLOG_SEQ } dlog_rc_t;

typedef struct dlog_t {
    ports_kfs_t fs_;
    core_str_t name_;
    uint64_t next_seq_;
    uint64_t bytes_;
    bool open_;
} dlog_t;

_Static_assert(sizeof(ev_t) == 96, "a record starts with the 96 bytes of an ev_t");
_Static_assert(DLOG_REC_BYTES == sizeof(ev_t) + 8u, "a record is an ev_t followed by an 8-byte trailer");
_Static_assert(DLOG_HDR_BYTES >= 5, "the header holds the 5-byte magic");

typedef bool (*dlog_visit_fn)(void *ctx, const ev_t *e);

dlog_rc_t dlog_open(dlog_t *l, ports_kfs_t fs, core_str_t name, uint64_t first_seq, void *io, size_t io_cap,
                    dlog_visit_fn fn, void *ctx, uint64_t *n_events, uint64_t *torn_bytes);

dlog_rc_t dlog_append(dlog_t *l, const ev_t *e);

dlog_rc_t dlog_append_batch(dlog_t *l, const ev_t *events, size_t n, void *io, size_t io_cap);

uint64_t dlog_next_seq(const dlog_t *l);
uint64_t dlog_bytes(const dlog_t *l);
#endif
