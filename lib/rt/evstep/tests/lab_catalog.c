#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/tests/lab.h"

static const ev_field go_fields[] = {
    {.name = "act", .scalar = EV_U16, .offset = offsetof(probe_go, act), .count = 1, .bounded = true, .low = 0,
     .high = ACT_HIGH},
    {.name = "arg", .scalar = EV_U16, .offset = offsetof(probe_go, arg), .count = 1},
    {.name = "script_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(probe_go, script_bytes),
     .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(probe_go, reserved), .count = 1},
};

static const ev_field first_fields[] = {
    {.name = "index", .scalar = EV_U32, .offset = offsetof(probe_first, index), .count = 1, .bounded = true,
     .low = 0, .high = INDEX_HIGH},
    {.name = "seen", .scalar = EV_U32, .offset = offsetof(probe_first, seen), .count = 1},
    {.name = "act", .scalar = EV_U16, .offset = offsetof(probe_first, act), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(probe_first, note_bytes),
     .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(probe_first, reserved),
     .count = 1},
};

static const ev_field second_fields[] = {
    {.name = "index", .scalar = EV_U32, .offset = offsetof(probe_second, index), .count = 1, .bounded = true,
     .low = 0, .high = INDEX_HIGH},
    {.name = "seen", .scalar = EV_U16, .offset = offsetof(probe_second, seen), .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(probe_second, reserved),
     .count = 1},
};

static const ev_field stray_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(probe_stray, value), .count = 1},
};

static const ev_field ping_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(echo_ping, starts), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(echo_ping, system), .count = 1, .bounded = true,
     .low = 1, .high = EV_MAX_SYSTEMS},
    {.name = "base", .scalar = EV_U16, .offset = offsetof(echo_ping, base), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(echo_ping, kind), .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(echo_ping, reserved), .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(desk_note, value), .count = 1},
};

const ev_entry probe_go_entry = {.name = "probe.go", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                 .fixed_bytes = sizeof(probe_go), .fields = go_fields, .field_count = 4,
                                 .tail = EV_TAIL_TEXT, .tail_max_bytes = GO_SCRIPT_MAX};

const ev_entry probe_first_entry = {.name = "probe.first", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(probe_first), .fields = first_fields, .field_count = 5,
                                    .tail = EV_TAIL_TEXT, .tail_max_bytes = FIRST_NOTE_MAX};

const ev_entry probe_second_entry = {.name = "probe.second", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(probe_second), .fields = second_fields,
                                     .field_count = 3};

const ev_entry probe_stray_entry = {.name = "probe.stray", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                    .fixed_bytes = sizeof(probe_stray), .fields = stray_fields, .field_count = 1};

const ev_entry echo_ping_entry = {.name = "echo.ping", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                  .fixed_bytes = sizeof(echo_ping), .fields = ping_fields, .field_count = 5};

const ev_entry desk_note_entry = {.name = "desk.note", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(desk_note), .fields = note_fields, .field_count = 1};

static const ev_entry *const echo_entries[] = {&echo_ping_entry};

const ev_catalog echo_library = {.name = "echo", .scope = EV_SCOPE_LIBRARY, .entries = echo_entries,
                                 .entry_count = 1};

static const ev_catalog *const listed_echo[] = {&echo_library};

static const ev_entry *const probe_entries[] = {
    &probe_go_entry, &probe_first_entry, &probe_second_entry, &probe_stray_entry, &echo_ping_entry};

const ev_catalog probe_catalog = {.name = "lab.probe", .scope = 1, .entries = probe_entries, .entry_count = 5,
                                  .libraries = listed_echo, .library_count = 1};

const ev_catalog mirror_catalog = {.name = "lab.mirror", .scope = 2, .entries = echo_entries, .entry_count = 1,
                                   .libraries = listed_echo, .library_count = 1};

static const ev_entry *const note_entries[] = {&desk_note_entry};

const ev_catalog lab_foreign_catalog = {.name = "lab.foreign", .scope = EV_SCOPE_FOREIGN, .entries = note_entries,
                                        .entry_count = 1};

const ev_catalog post_desk_catalog = {.name = "post.desk", .scope = 1, .entries = note_entries, .entry_count = 1};

const unsigned char lab_blob_hash[EV_BLOB_HASH_BYTES] = {
    0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xF0, 0x01,
    0x12, 0x23, 0x34, 0x45, 0x56, 0x67, 0x78, 0x89, 0x9A, 0xAB, 0xBC, 0xCD, 0xDE, 0xEF, 0xF1, 0x02};

const unsigned char lab_other_hash[EV_BLOB_HASH_BYTES] = {
    0x21, 0x32, 0x43, 0x54, 0x65, 0x76, 0x87, 0x98, 0xA9, 0xBA, 0xCB, 0xDC, 0xED, 0xFE, 0x0F, 0x10,
    0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x01, 0x12};
