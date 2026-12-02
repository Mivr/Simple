#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/tests/chain.h"

static const ev_field go_fields[] = {
    {.name = "act", .scalar = EV_U16, .offset = offsetof(chain_go, act), .count = 1, .bounded = true, .low = 0,
     .high = CHAIN_ACT_HIGH},
    {.name = "arg", .scalar = EV_U16, .offset = offsetof(chain_go, arg), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(chain_go, reserved), .count = 1},
};

static const ev_field hop_fields[] = {
    {.name = "from", .scalar = EV_U32, .offset = offsetof(chain_hop, from), .count = 1, .bounded = true, .low = 1,
     .high = CHAIN_HIGH_FROM},
    {.name = "depth", .scalar = EV_U32, .offset = offsetof(chain_hop, depth), .count = 1, .bounded = true, .low = 1,
     .high = 3},
};

static const ev_field look_fields[] = {
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(chain_look, hash), .count = EV_BLOB_HASH_BYTES},
    {.name = "tail_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(chain_look, tail_bytes),
     .count = 1},
    {.name = "chain", .scalar = EV_U32, .offset = offsetof(chain_look, chain), .count = 1},
};

static const ev_field seen_fields[] = {
    {.name = "named_bytes", .scalar = EV_U32, .offset = offsetof(chain_seen, named_bytes), .count = 1},
    {.name = "other_bytes", .scalar = EV_U32, .offset = offsetof(chain_seen, other_bytes), .count = 1},
    {.name = "found", .scalar = EV_U32, .offset = offsetof(chain_seen, found), .count = 1},
    {.name = "last", .scalar = EV_U32, .offset = offsetof(chain_seen, last), .count = 1},
};

const ev_entry chain_go_entry = {.name = "chain.go", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                 .fixed_bytes = sizeof(chain_go), .fields = go_fields, .field_count = 3};

const ev_entry chain_ping_entry = {.name = "chain.ping", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(chain_go), .fields = go_fields, .field_count = 3};

const ev_entry chain_hop1_entry = {.name = "chain.hop1", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(chain_hop), .fields = hop_fields, .field_count = 2};

const ev_entry chain_hop2_entry = {.name = "chain.hop2", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(chain_hop), .fields = hop_fields, .field_count = 2};

const ev_entry chain_hop3_entry = {.name = "chain.hop3", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(chain_hop), .fields = hop_fields, .field_count = 2};

const ev_entry chain_look_entry = {.name = "chain.look", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(chain_look), .fields = look_fields, .field_count = 3,
                                   .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_LOOK_TAIL_MAX};

const ev_entry chain_more_entry = {.name = "chain.more", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(chain_look), .fields = look_fields, .field_count = 3,
                                   .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_LOOK_TAIL_MAX};

const ev_entry chain_seen_entry = {.name = "chain.seen", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(chain_seen), .fields = seen_fields, .field_count = 4};

static const ev_entry *const chain_entries[] = {&chain_go_entry,   &chain_ping_entry, &chain_hop1_entry,
                                                &chain_hop2_entry, &chain_hop3_entry, &chain_look_entry,
                                                &chain_more_entry, &chain_seen_entry};

const ev_catalog chain_catalog = {.name = "fixture.chain", .scope = 1, .entries = chain_entries, .entry_count = 8};

const ev_kind_ref chain_inputs[] = {
    {.kind = CHAIN_GO, .entry = &chain_go_entry},
    {.kind = CHAIN_PING, .entry = &chain_ping_entry},
    {.kind = CHAIN_LOOK, .entry = &chain_look_entry},
};

const uint16_t chain_input_count = 3;

const unsigned char chain_named_hash[EV_BLOB_HASH_BYTES] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
                                                            0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xF1, 0x02,
                                                            0x13, 0x24, 0x35, 0x46, 0x57, 0x68, 0x79, 0x8A,
                                                            0x9B, 0xAC, 0xBD, 0xCE, 0xDF, 0xE0, 0xF3, 0x04};

const unsigned char chain_other_hash[EV_BLOB_HASH_BYTES] = {0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6, 0x07, 0x18,
                                                            0x29, 0x3A, 0x4B, 0x5C, 0x6D, 0x7E, 0x8F, 0x90,
                                                            0xA3, 0xB4, 0xC5, 0xD6, 0xE7, 0xF8, 0x09, 0x1A,
                                                            0x2B, 0x3C, 0x4D, 0x5E, 0x6F, 0x70, 0x81, 0x92};
