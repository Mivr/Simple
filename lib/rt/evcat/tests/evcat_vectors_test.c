#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evcat/tests/kit.h"
#include "lib/rt/evdecl/evdecl.h"

enum { TEXT_CAP = 1024, HEX_CAP = 2 * EVCAT_HASH_BYTES + 1 };

static const char COUNTS_ADD_TEXT[] = "entry counts.add\n"
                                      "field ticket u64 0 8 plain\n"
                                      "field counter u32 8 4 plain\n"
                                      "field amount i32 12 4 plain\n"
                                      "field label_bytes u16 16 2 part\n"
                                      "field reserved u8[6] 18 6 reserved\n"
                                      "tail text 32\n";

static const char PROBE_NESTED_TEXT[] = "entry probe.nested\n"
                                        "field call.scope u32 0 4 plain\n"
                                        "field call.kind u16 4 2 plain\n"
                                        "field call.reserved u16 6 2 reserved\n"
                                        "field name char[16] 8 16 plain\n"
                                        "field count u32 24 4 count\n"
                                        "field reserved u32 28 4 reserved\n"
                                        "tail records 64 8\n"
                                        "record value i64 0 8 plain\n";

typedef struct entry_vector {
    const ev_entry *entry;
    const char *hash;
} entry_vector;

static const entry_vector ENTRY_VECTORS[] = {
    {&ev_rt_step_refused_entry, "3b65ec69931ebb5f72ff3d928d4285f469b06ef02f06d8d762763ce83f290772"},
    {&ev_rt_started_entry, "2e489677a752d444c545ab05c14dea6a9fba765ec051720ee623cb688a0adc5e"},
    {&evcat_counts_add_entry, "2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63"},
    {&evcat_counts_added_entry, "4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2"},
    {&evcat_counts_refused_entry, "4a8d03e211073fe79c8654829e5d1e141906da60edbd21375c797a50058659a3"},
    {&evcat_roll_present_entry, "991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83"},
    {&evcat_desk_ask_entry, "67bc7c7a9002a2b808dd1cdc718b8262295a456bfb4f49a5af99d441e93bdb1b"},
    {&evcat_desk_waiting_entry, "c8917c5286ac9eecf22a0f97fcf0a4f1a737bd3032a938ee0e32ec7cbdf633e1"},
    {&evcat_desk_answer_entry, "6979e5a72dee58bdcf11c3acba34a139e54abf45cc3efd7b75054677902d5f02"},
    {&probe_nested_entry, "78943704ef089d2a9926e231a2e5dd607d8f83e4e39706d6e96a394045bd7c8a"},
};

typedef struct head_vector {
    const ev_catalog *catalog;
    uint16_t length;
    const char *head;
} head_vector;

static const head_vector HEAD_VECTORS[] = {
    {&ev_rt_catalog, 2, "9ddab19f7daf5b225aecf11596feb1e3554f5110987be66c3ddcefc38aabaecf"},
    {&evcat_counts_catalog, 0, "40519ee37f65621cbe750abc45ec7a97a0109606d080bd8378e9b469967f128b"},
    {&evcat_counts_catalog, 4, "ac585859fe1f175e5a3577948c386853d94f043dab16d9568d58e4a72db23156"},
    {&evcat_desk_catalog, 4, "097f85c15312ac62bf1266a0f66db726d2f3700c96ed8449c0605c907c65fd46"},
    {&evcat_kiosk_foreign_catalog, 3, "d310f87e184606706fb9e48654806fecfea0ccf81fff91ad1dd1865ffb89e634"},
    {&evcat_roll_library, 1, "ab4c676b8b295fb4d01d96cf03a2390f975944b4c6a7950389a44e20fc9b4b78"},
};

static void to_hex(const uint8_t hash[EVCAT_HASH_BYTES], char hex[HEX_CAP]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < EVCAT_HASH_BYTES; index++) {
        hex[2 * index] = digits[hash[index] >> 4];
        hex[2 * index + 1] = digits[hash[index] & 0x0F];
    }
    hex[2 * EVCAT_HASH_BYTES] = '\0';
}

static void check_hash(ctest_t *test, const ev_entry *entry, const char *want) {
    uint8_t hash[EVCAT_HASH_BYTES];
    char hex[HEX_CAP];
    CHECK(test, evcat_entry_hash(entry, hash));
    to_hex(hash, hex);
    CHECK_EQ_STR(test, hex, want);
}

static void t_canonical_counts_add_is_the_vector(ctest_t *test) {
    static char text[TEXT_CAP];
    size_t len = evcat_canonical(&evcat_counts_add_entry, text, sizeof text);
    CHECK_EQ_U64(test, len, strlen(COUNTS_ADD_TEXT));
    CHECK_EQ_STR(test, text, COUNTS_ADD_TEXT);
    check_hash(test, &evcat_counts_add_entry, "2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63");
}

static void t_canonical_probe_nested_is_the_vector(ctest_t *test) {
    static char text[TEXT_CAP];
    size_t len = evcat_canonical(&probe_nested_entry, text, sizeof text);
    CHECK_EQ_U64(test, len, strlen(PROBE_NESTED_TEXT));
    CHECK_EQ_STR(test, text, PROBE_NESTED_TEXT);
    check_hash(test, &probe_nested_entry, "78943704ef089d2a9926e231a2e5dd607d8f83e4e39706d6e96a394045bd7c8a");
}

static void t_canonical_needs_room_for_text_and_terminator(ctest_t *test) {
    static char text[TEXT_CAP];
    size_t len = strlen(COUNTS_ADD_TEXT);
    CHECK_EQ_U64(test, evcat_canonical(&evcat_counts_add_entry, text, len), 0);
    CHECK_EQ_STR(test, text, "");
    CHECK_EQ_U64(test, evcat_canonical(&evcat_counts_add_entry, text, len + 1), len);
    CHECK_EQ_U64(test, evcat_canonical(&evcat_counts_add_entry, text, 0), 0);
    CHECK_EQ_U64(test, evcat_canonical(&evcat_counts_add_entry, NULL, TEXT_CAP), 0);
}

static void t_canonical_refuses_entry_failing_check(ctest_t *test) {
    static char text[TEXT_CAP];
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    uint8_t hash[EVCAT_HASH_BYTES];
    copy->entry.fixed_bytes = 23;
    CHECK_EQ_U64(test, evcat_canonical(&copy->entry, text, sizeof text), 0);
    CHECK(test, !evcat_entry_hash(&copy->entry, hash));
    CHECK(test, !evcat_entry_hash(NULL, hash));
    CHECK(test, !evcat_entry_hash(&evcat_counts_add_entry, NULL));
}

static void t_every_entry_hash_is_the_designs(ctest_t *test) {
    for (size_t index = 0; index < sizeof ENTRY_VECTORS / sizeof ENTRY_VECTORS[0]; index++) {
        check_hash(test, ENTRY_VECTORS[index].entry, ENTRY_VECTORS[index].hash);
    }
}

static void t_ranges_border_and_use_change_no_hash(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[1].low = 7;
    copy->fields[1].high = 9;
    copy->fields[0].bounded = true;
    copy->fields[0].high = 5;
    copy->fields[2].bounded = false;
    copy->entry.border = EV_INTERNAL;
    copy->entry.use = EV_RECORDED_ONLY;
    check_hash(test, &copy->entry, "2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63");
}

static void t_role_change_changes_hash(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_refused_entry);
    uint8_t before[EVCAT_HASH_BYTES];
    uint8_t after[EVCAT_HASH_BYTES];
    CHECK(test, evcat_entry_hash(&evcat_counts_refused_entry, before));
    copy->fields[3].role = EV_PLAIN;
    CHECK(test, evcat_entry_hash(&copy->entry, after));
    CHECK(test, memcmp(before, after, sizeof before) != 0);
}

static void t_every_chain_head_is_the_designs(ctest_t *test) {
    for (size_t index = 0; index < sizeof HEAD_VECTORS / sizeof HEAD_VECTORS[0]; index++) {
        uint8_t head[EVCAT_HASH_BYTES];
        char hex[HEX_CAP];
        CHECK(test, evcat_head(HEAD_VECTORS[index].catalog, HEAD_VECTORS[index].length, head));
        to_hex(head, hex);
        CHECK_EQ_STR(test, hex, HEAD_VECTORS[index].head);
    }
}

static void t_head_past_entry_count_is_refused(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, !evcat_head(&evcat_counts_catalog, 5, head));
    CHECK(test, !evcat_head(NULL, 0, head));
    CHECK(test, !evcat_head(&evcat_counts_catalog, 1, NULL));
    CHECK(test, evcat_head(&evcat_counts_catalog, 1, head));
}

static void t_payload_max_is_fixed_plus_tail(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    CHECK_EQ_U64(test, evcat_payload_max(&evcat_counts_add_entry), 56);
    CHECK_EQ_U64(test, evcat_payload_max(&probe_nested_entry), 96);
    CHECK_EQ_U64(test, evcat_payload_max(&evcat_counts_added_entry), 24);
    CHECK_EQ_U64(test, evcat_payload_max(NULL), 0);
    copy->entry.fixed_bytes = UINT32_MAX;
    CHECK_EQ_U64(test, evcat_payload_max(&copy->entry), UINT32_MAX);
}

CTEST_SUITE("evcat_vectors",
            {"canonical_counts_add_is_the_vector", t_canonical_counts_add_is_the_vector},
            {"canonical_probe_nested_is_the_vector", t_canonical_probe_nested_is_the_vector},
            {"canonical_needs_room_for_text_and_terminator", t_canonical_needs_room_for_text_and_terminator},
            {"canonical_refuses_entry_failing_check", t_canonical_refuses_entry_failing_check},
            {"every_entry_hash_is_the_designs", t_every_entry_hash_is_the_designs},
            {"ranges_border_and_use_change_no_hash", t_ranges_border_and_use_change_no_hash},
            {"role_change_changes_hash", t_role_change_changes_hash},
            {"every_chain_head_is_the_designs", t_every_chain_head_is_the_designs},
            {"head_past_entry_count_is_refused", t_head_past_entry_count_is_refused},
            {"payload_max_is_fixed_plus_tail", t_payload_max_is_fixed_plus_tail})
