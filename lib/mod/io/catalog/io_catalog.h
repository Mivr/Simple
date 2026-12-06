#ifndef LIB_MOD_IO_CATALOG_IO_CATALOG_H
#define LIB_MOD_IO_CATALOG_IO_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { IO_LINE_BYTES = 16, IO_BLOB_PART_BYTES = 24, IO_BLOB_CLOSE_BYTES = 32, IO_BLOB_STORED_BYTES = 56 };

enum { IO_LINE_MAX = 1024, IO_BLOB_PART_MAX = 65480, IO_HASH_BYTES = 32, IO_SYSTEM_MAX = 16 };

enum { IO_LINE_RESERVED_BYTES = 5, IO_STORED_RESERVED_BYTES = 4 };

enum { IO_STORED_OK = 0, IO_STORED_DISK, IO_STORED_LIMIT, IO_STORED_REFUSED, IO_STORED_EXPIRED };

enum { IO_STREAM_OUT = 1, IO_STREAM_ERROR = 2, IO_SOURCE_DRIVER = 1, IO_SOURCE_PARTS = 2 };

typedef struct io_line {
    uint64_t starts;
    uint16_t bytes;
    uint8_t stream;
    uint8_t reserved[IO_LINE_RESERVED_BYTES];
} io_line;

typedef struct io_blob_part {
    uint64_t starts;
    uint64_t stream;
    uint32_t index;
    uint32_t bytes;
} io_blob_part;

typedef struct io_blob_close {
    uint64_t starts;
    uint64_t stream;
    uint32_t parts;
    uint32_t reserved;
    uint64_t bytes;
} io_blob_close;

typedef struct io_blob_stored {
    uint64_t stream;
    uint64_t bytes;
    uint16_t system;
    uint8_t source;
    uint8_t outcome;
    uint8_t reserved[IO_STORED_RESERVED_BYTES];
    uint8_t hash[IO_HASH_BYTES];
} io_blob_stored;

_Static_assert(sizeof(io_line) == IO_LINE_BYTES, "io_line is 16 bytes");
_Static_assert(offsetof(io_line, starts) == 0, "io_line.starts is at 0");
_Static_assert(offsetof(io_line, bytes) == 8, "io_line.bytes is at 8");
_Static_assert(offsetof(io_line, stream) == 10, "io_line.stream is at 10");
_Static_assert(offsetof(io_line, reserved) == 11, "io_line.reserved is at 11");

_Static_assert(sizeof(io_blob_part) == IO_BLOB_PART_BYTES, "io_blob_part is 24 bytes");
_Static_assert(offsetof(io_blob_part, starts) == 0, "io_blob_part.starts is at 0");
_Static_assert(offsetof(io_blob_part, stream) == 8, "io_blob_part.stream is at 8");
_Static_assert(offsetof(io_blob_part, index) == 16, "io_blob_part.index is at 16");
_Static_assert(offsetof(io_blob_part, bytes) == 20, "io_blob_part.bytes is at 20");

_Static_assert(sizeof(io_blob_close) == IO_BLOB_CLOSE_BYTES, "io_blob_close is 32 bytes");
_Static_assert(offsetof(io_blob_close, starts) == 0, "io_blob_close.starts is at 0");
_Static_assert(offsetof(io_blob_close, stream) == 8, "io_blob_close.stream is at 8");
_Static_assert(offsetof(io_blob_close, parts) == 16, "io_blob_close.parts is at 16");
_Static_assert(offsetof(io_blob_close, reserved) == 20, "io_blob_close.reserved is at 20");
_Static_assert(offsetof(io_blob_close, bytes) == 24, "io_blob_close.bytes is at 24");

_Static_assert(sizeof(io_blob_stored) == IO_BLOB_STORED_BYTES, "io_blob_stored is 56 bytes");
_Static_assert(offsetof(io_blob_stored, stream) == 0, "io_blob_stored.stream is at 0");
_Static_assert(offsetof(io_blob_stored, bytes) == 8, "io_blob_stored.bytes is at 8");
_Static_assert(offsetof(io_blob_stored, system) == 16, "io_blob_stored.system is at 16");
_Static_assert(offsetof(io_blob_stored, source) == 18, "io_blob_stored.source is at 18");
_Static_assert(offsetof(io_blob_stored, outcome) == 19, "io_blob_stored.outcome is at 19");
_Static_assert(offsetof(io_blob_stored, reserved) == 20, "io_blob_stored.reserved is at 20");
_Static_assert(offsetof(io_blob_stored, hash) == 24, "io_blob_stored.hash is at 24");

extern const ev_entry io_line_entry;
extern const ev_entry io_blob_part_entry;
extern const ev_entry io_blob_close_entry;
extern const ev_entry io_blob_stored_entry;
extern const ev_catalog io_library;

#endif
