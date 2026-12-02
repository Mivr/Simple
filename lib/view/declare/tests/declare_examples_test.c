#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/view/declare/declare.h"
#include "lib/view/declare/tests/examples.h"
#include "lib/view/declare/tests/kit.h"

enum { JOINED_BYTES = 16384 };

static unsigned char joined[JOINED_BYTES];

static const unsigned char people_today[DECLARE_HASH_BYTES] = {
    0xba, 0x0b, 0xbb, 0x18, 0x49, 0xfc, 0x3b, 0x87, 0x1c, 0x4b, 0x90, 0x4b, 0x52, 0xb4, 0x3e, 0x81,
    0xff, 0xe7, 0xc7, 0xdc, 0xcb, 0xa3, 0xb4, 0x4b, 0x8b, 0xe5, 0x16, 0x0b, 0x9c, 0xed, 0x42, 0xc0};
static const unsigned char reservations_today[DECLARE_HASH_BYTES] = {
    0x58, 0xfe, 0x2b, 0xbb, 0x5e, 0x4b, 0xe6, 0xde, 0xbf, 0xe5, 0x57, 0x6e, 0x9f, 0x29, 0x01, 0xc0,
    0x99, 0x2a, 0x0d, 0xcb, 0x4a, 0x99, 0x5d, 0x19, 0x22, 0xd7, 0x77, 0xb0, 0x43, 0x1f, 0xc7, 0xa1};
static const unsigned char front_pinned[DECLARE_HASH_BYTES] = {
    0x92, 0xb7, 0x9b, 0xe5, 0x5b, 0x54, 0x73, 0xba, 0x47, 0xdc, 0xf9, 0x5b, 0x73, 0xad, 0x21, 0x9c,
    0x9b, 0x11, 0x48, 0xbe, 0x38, 0x46, 0xa6, 0xce, 0xc1, 0x2e, 0x5c, 0xf5, 0x28, 0xa9, 0xed, 0x69};

static size_t join_rows(const declare_table *table) {
    size_t used = 0;
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_ENDPOINT; row_kind++) {
        for (uint16_t row = 0; row <= DECLARE_ROW_MAX; row++) {
            uint32_t bytes = declare_wire_write(table, kit_ref(row_kind, row), joined + used,
                                                (uint32_t)(sizeof joined - used));
            if (bytes == 0) break;
            used += bytes;
        }
    }
    return used;
}

static void check_table(ctest_t *test, const declare_table *table, const unsigned char *expected, size_t bytes) {
    unsigned char hash[DECLARE_HASH_BYTES];
    size_t used = join_rows(table);
    CHECK_EQ_U64(test, declare_table_check(table), DECLARE_FINE);
    CHECK_EQ_U64(test, used, bytes);
    declare_wire_hash(joined, (uint32_t)used, hash);
    CHECK_EQ_MEM(test, hash, sizeof hash, expected, DECLARE_HASH_BYTES);
}

static void t_people_rows_carry_todays_texts(ctest_t *test) {
    check_table(test, &examples_people_table, people_today, 2651);
}

static void t_reservations_rows_carry_todays_texts(ctest_t *test) {
    check_table(test, &examples_reservations_table, reservations_today, 6282);
}

static void t_front_rows_are_pinned(ctest_t *test) {
    check_table(test, &examples_front_table, front_pinned, 1670);
}

static void check_all_round_trip(ctest_t *test, const declare_table *table) {
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_ENDPOINT; row_kind++) {
        uint16_t count = row_kind == DECLARE_TOOL     ? table->tool_count
                         : row_kind == DECLARE_FAMILY ? table->family_count
                         : row_kind == DECLARE_ACTION ? table->action_count
                         : row_kind == DECLARE_SERVER ? (table->server != NULL)
                                                      : table->endpoint_count;
        for (uint16_t row = 0; row < count; row++) CHECK(test, kit_round_trip(table, kit_ref(row_kind, row)));
    }
}

static void t_every_example_row_round_trips(ctest_t *test) {
    check_all_round_trip(test, &examples_people_table);
    check_all_round_trip(test, &examples_reservations_table);
    check_all_round_trip(test, &examples_front_table);
}

static void t_book_reservation_row_is_todays(ctest_t *test) {
    declare_view view;
    bool intact = false;
    uint32_t bytes = kit_write_guarded(&examples_reservations_table, kit_ref(DECLARE_TOOL, 5), DECLARE_WIRE_MAX, &intact);
    CHECK(test, intact);
    CHECK(test, declare_wire_read(kit_wire(), bytes, DECLARE_TOOL, &view));
    CHECK_EQ_MEM(test, view.texts[0].ptr, view.texts[0].len, "book_reservation", 16);
    CHECK_EQ_MEM(test, view.texts[1].ptr, view.texts[1].len, "Book a table", 12);
    CHECK_EQ_U64(test, view.texts[2].len, strlen(examples_reservations_table.tools[5].description));
    CHECK_EQ_U64(test, view.texts[3].len, strlen(examples_reservations_table.tools[5].schema));
    CHECK_EQ_U64(test, view.annotations, 0);
}

static void t_endpoint_row_of_section_five_is_written(ctest_t *test) {
    static const unsigned char expected[] = {4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, '/', 'm', 'c', 'p'};
    bool intact = false;
    uint32_t bytes = kit_write_guarded(&examples_front_table, kit_ref(DECLARE_ENDPOINT, 0), DECLARE_WIRE_MAX, &intact);
    CHECK(test, intact);
    CHECK_EQ_MEM(test, kit_wire(), bytes, expected, sizeof expected);
}

static void t_annotations_are_the_mcp_flags(ctest_t *test) {
    CHECK_EQ_U64(test, DECLARE_READ_ONLY, MCP_TOOL_READ_ONLY);
    CHECK_EQ_U64(test, DECLARE_DESTRUCTIVE, MCP_TOOL_DESTRUCTIVE);
    CHECK_EQ_U64(test, DECLARE_IDEMPOTENT, MCP_TOOL_IDEMPOTENT);
}

CTEST_SUITE("declare_examples", {"people_rows_carry_todays_texts", t_people_rows_carry_todays_texts},
            {"reservations_rows_carry_todays_texts", t_reservations_rows_carry_todays_texts},
            {"front_rows_are_pinned", t_front_rows_are_pinned},
            {"every_example_row_round_trips", t_every_example_row_round_trips},
            {"book_reservation_row_is_todays", t_book_reservation_row_is_todays},
            {"endpoint_row_of_section_five_is_written", t_endpoint_row_of_section_five_is_written},
            {"annotations_are_the_mcp_flags", t_annotations_are_the_mcp_flags})
