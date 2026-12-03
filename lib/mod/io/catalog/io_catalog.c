#include "lib/mod/io/catalog/io_catalog.h"

static const ev_field io_line_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(io_line, starts), .count = 1},
    {.name = "bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(io_line, bytes), .count = 1,
     .bounded = true, .low = 0, .high = IO_LINE_MAX},
    {.name = "stream", .scalar = EV_U8, .offset = offsetof(io_line, stream), .count = 1,
     .bounded = true, .low = IO_STREAM_OUT, .high = IO_STREAM_ERROR},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(io_line, reserved), .count = IO_LINE_RESERVED_BYTES},
};

static const ev_field io_blob_part_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(io_blob_part, starts), .count = 1},
    {.name = "stream", .scalar = EV_U64, .offset = offsetof(io_blob_part, stream), .count = 1},
    {.name = "index", .scalar = EV_U32, .offset = offsetof(io_blob_part, index), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(io_blob_part, bytes), .count = 1,
     .bounded = true, .low = 1, .high = IO_BLOB_PART_MAX},
};

static const ev_field io_blob_close_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(io_blob_close, starts), .count = 1},
    {.name = "stream", .scalar = EV_U64, .offset = offsetof(io_blob_close, stream), .count = 1},
    {.name = "parts", .scalar = EV_U32, .offset = offsetof(io_blob_close, parts), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(io_blob_close, reserved), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(io_blob_close, bytes), .count = 1},
};

static const ev_field io_blob_stored_fields[] = {
    {.name = "stream", .scalar = EV_U64, .offset = offsetof(io_blob_stored, stream), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(io_blob_stored, bytes), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(io_blob_stored, system), .count = 1,
     .bounded = true, .low = 1, .high = IO_SYSTEM_MAX},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(io_blob_stored, source), .count = 1,
     .bounded = true, .low = IO_SOURCE_DRIVER, .high = IO_SOURCE_PARTS},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(io_blob_stored, outcome), .count = 1,
     .bounded = true, .low = IO_STORED_OK, .high = IO_STORED_EXPIRED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(io_blob_stored, reserved),
     .count = IO_STORED_RESERVED_BYTES},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(io_blob_stored, hash), .count = IO_HASH_BYTES},
};

const ev_entry io_line_entry = {
    .name = "io.line", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(io_line),
    .fields = io_line_fields, .field_count = sizeof io_line_fields / sizeof io_line_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = IO_LINE_MAX};

const ev_entry io_blob_part_entry = {
    .name = "io.blob_part", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(io_blob_part),
    .fields = io_blob_part_fields, .field_count = sizeof io_blob_part_fields / sizeof io_blob_part_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = IO_BLOB_PART_MAX};

const ev_entry io_blob_close_entry = {
    .name = "io.blob_close", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(io_blob_close),
    .fields = io_blob_close_fields, .field_count = sizeof io_blob_close_fields / sizeof io_blob_close_fields[0]};

const ev_entry io_blob_stored_entry = {
    .name = "io.blob_stored", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(io_blob_stored),
    .fields = io_blob_stored_fields, .field_count = sizeof io_blob_stored_fields / sizeof io_blob_stored_fields[0]};

static const ev_entry *const io_entries[] = {&io_line_entry, &io_blob_part_entry, &io_blob_close_entry, &io_blob_stored_entry};

const ev_catalog io_library = {
    .name = "io",
    .scope = EV_SCOPE_LIBRARY,
    .entries = io_entries,
    .entry_count = sizeof io_entries / sizeof io_entries[0],
};
