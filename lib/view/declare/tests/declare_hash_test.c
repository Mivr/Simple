#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"

static const unsigned char empty_sha256[DECLARE_HASH_BYTES] = {
    0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14, 0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
    0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c, 0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55};
static const unsigned char abc_sha256[DECLARE_HASH_BYTES] = {
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
    0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};

static void t_hash_is_sha256_of_the_wire(ctest_t *test) {
    static const unsigned char abc[] = {'a', 'b', 'c'};
    unsigned char hash[DECLARE_HASH_BYTES];
    declare_wire_hash(abc, sizeof abc, hash);
    CHECK_EQ_MEM(test, hash, sizeof hash, abc_sha256, sizeof abc_sha256);
    declare_wire_hash(abc, 0, hash);
    CHECK_EQ_MEM(test, hash, sizeof hash, empty_sha256, sizeof empty_sha256);
}

static void t_hash_of_no_wire_is_the_empty_hash(ctest_t *test) {
    unsigned char hash[DECLARE_HASH_BYTES];
    memset(hash, 0x11, sizeof hash);
    declare_wire_hash(NULL, 99, hash);
    CHECK_EQ_MEM(test, hash, sizeof hash, empty_sha256, sizeof empty_sha256);
    declare_wire_hash(NULL, 0, NULL);
    CHECK(test, true);
}

static void t_hash_changes_with_any_byte_of_a_row(ctest_t *test) {
    static const declare_tool tool = {.name = "go", .title = "Go", .description = "Runs.", .schema = "{}"};
    static const declare_table table = {.tools = &tool, .tool_count = 1};
    unsigned char wire[32];
    unsigned char first[DECLARE_HASH_BYTES];
    unsigned char changed[DECLARE_HASH_BYTES];
    uint32_t bytes = declare_wire_write(&table, (declare_ref){.row_kind = DECLARE_TOOL, .row = 0}, wire, sizeof wire);
    CHECK_EQ_U64(test, bytes, 27);
    declare_wire_hash(wire, bytes, first);
    for (uint32_t place = 0; place < bytes; place++) {
        wire[place] ^= 1;
        declare_wire_hash(wire, bytes, changed);
        wire[place] ^= 1;
        CHECK(test, memcmp(first, changed, sizeof first) != 0);
    }
}

CTEST_SUITE("declare_hash", {"hash_is_sha256_of_the_wire", t_hash_is_sha256_of_the_wire},
            {"hash_of_no_wire_is_the_empty_hash", t_hash_of_no_wire_is_the_empty_hash},
            {"hash_changes_with_any_byte_of_a_row", t_hash_changes_with_any_byte_of_a_row})
