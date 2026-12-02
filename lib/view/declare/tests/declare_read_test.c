#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"

enum { HEADER = 16 };

static const unsigned char tool_wire[] = {2, 0, 2, 0, 5, 0, 2, 0, 0, 0, 0, 0, 6, 0, 0, 0,
                                          'g', 'o', 'G', 'o', 'R', 'u', 'n', 's', '.', '{', '}'};
static const unsigned char server_wire[] = {3, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0, 0, 1, 0, 0,
                                            's', 'r', 'v', '1', 'r', 'R', 'd'};
static const unsigned char endpoint_wire[] = {4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 2, 0, 0, 1, 1, '/', 'm', 'c', 'p'};
static const unsigned char header_only[HEADER] = {0};

static unsigned char exact[64];

static const unsigned char *edited(const unsigned char *wire, size_t bytes, size_t place, unsigned char value) {
    memcpy(exact, wire, bytes);
    if (place < bytes) exact[place] = value;
    return exact;
}

static bool view_is_empty(const declare_view *view) {
    static const declare_view empty = {0};
    return memcmp(view, &empty, sizeof empty) == 0;
}

static bool text_is(core_str_t text, const char *expected) {
    return text.len == strlen(expected) && memcmp(text.ptr, expected, text.len) == 0;
}

static void t_read_gives_tool_texts_into_the_wire(ctest_t *test) {
    declare_view view;
    CHECK(test, declare_wire_read(tool_wire, sizeof tool_wire, DECLARE_TOOL, &view));
    CHECK(test, text_is(view.texts[0], "go"));
    CHECK(test, text_is(view.texts[1], "Go"));
    CHECK(test, text_is(view.texts[2], "Runs."));
    CHECK(test, text_is(view.texts[3], "{}"));
    CHECK(test, view.texts[0].ptr == (const char *)tool_wire + HEADER);
    CHECK(test, view.texts[4].ptr == NULL);
    CHECK_EQ_U64(test, view.texts[4].len, 0);
    CHECK_EQ_U64(test, view.annotations, DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT);
}

static void t_read_gives_server_texts_and_directory(ctest_t *test) {
    declare_view view;
    CHECK(test, declare_wire_read(server_wire, sizeof server_wire, DECLARE_SERVER, &view));
    CHECK(test, text_is(view.texts[0], "srv"));
    CHECK(test, text_is(view.texts[1], "1"));
    CHECK_EQ_U64(test, view.texts[2].len, 0);
    CHECK(test, text_is(view.texts[3], "r"));
    CHECK(test, text_is(view.texts[4], "Rd"));
    CHECK_EQ_U64(test, view.has_directory, 1);
}

static void t_read_gives_endpoint_path_and_fields(ctest_t *test) {
    declare_view view;
    CHECK(test, declare_wire_read(endpoint_wire, sizeof endpoint_wire, DECLARE_ENDPOINT, &view));
    CHECK(test, text_is(view.texts[0], "/mcp"));
    CHECK_EQ_U64(test, view.order, 0x0203);
    CHECK_EQ_U64(test, view.verbs, 1);
    CHECK_EQ_U64(test, view.serve, 1);
    CHECK_EQ_U64(test, view.reserved, 0);
}

static void t_read_refuses_fewer_than_sixteen_bytes(ctest_t *test) {
    declare_view view;
    for (uint32_t bytes = 0; bytes < HEADER; bytes++) {
        CHECK(test, !declare_wire_read(header_only, bytes, DECLARE_ACTION, &view));
        CHECK(test, view_is_empty(&view));
    }
    CHECK(test, declare_wire_read(header_only, HEADER, DECLARE_ACTION, &view));
}

static void t_read_refuses_lengths_that_do_not_add_up(ctest_t *test) {
    declare_view view;
    CHECK(test, !declare_wire_read(tool_wire, sizeof tool_wire - 1, DECLARE_TOOL, &view));
    CHECK(test, view_is_empty(&view));
    CHECK(test, !declare_wire_read(edited(tool_wire, sizeof tool_wire, 0, 3), sizeof tool_wire, DECLARE_TOOL, &view));
    CHECK(test, !declare_wire_read(edited(tool_wire, sizeof tool_wire, 6, 1), sizeof tool_wire, DECLARE_TOOL, &view));
    CHECK(test, !declare_wire_read(edited(tool_wire, sizeof tool_wire, 1, 1), sizeof tool_wire, DECLARE_TOOL, &view));
    CHECK(test, !declare_wire_read(tool_wire, UINT32_MAX, DECLARE_TOOL, &view));
}

static void t_read_refuses_a_length_past_its_cap_even_when_the_sum_holds(ctest_t *test) {
    static unsigned char long_name[HEADER + ENDPOINTS_NAME_MAX + 1];
    declare_view view;
    memset(long_name, 'n', sizeof long_name);
    memset(long_name, 0, HEADER);
    long_name[0] = ENDPOINTS_NAME_MAX + 1;
    CHECK(test, !declare_wire_read(long_name, sizeof long_name, DECLARE_TOOL, &view));
    long_name[0] = ENDPOINTS_NAME_MAX;
    long_name[2] = 1;
    CHECK(test, declare_wire_read(long_name, sizeof long_name, DECLARE_TOOL, &view));
    CHECK(test, !declare_wire_read(long_name, sizeof long_name, DECLARE_ENDPOINT, &view));
}

static void t_read_refuses_an_unknown_kind(ctest_t *test) {
    static const uint8_t unknown[] = {0, 6, 7, 128, 255};
    declare_view view;
    for (size_t index = 0; index < sizeof unknown; index++) {
        CHECK(test, !declare_wire_read(header_only, HEADER, unknown[index], &view));
    }
}

static void t_read_refuses_a_string_the_kind_does_not_have(ctest_t *test) {
    static const unsigned char extra[] = {1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 'a', 'b'};
    declare_view view;
    CHECK(test, !declare_wire_read(extra, sizeof extra, DECLARE_TOOL, &view));
    CHECK(test, !declare_wire_read(extra, sizeof extra, DECLARE_FAMILY, &view));
    CHECK(test, !declare_wire_read(extra, sizeof extra, DECLARE_ACTION, &view));
    CHECK(test, !declare_wire_read(extra, sizeof extra, DECLARE_ENDPOINT, &view));
    CHECK(test, declare_wire_read(extra, sizeof extra, DECLARE_SERVER, &view));
}

static void check_field_owner(ctest_t *test, size_t place, uint8_t owner, unsigned char value) {
    const unsigned char *wire = edited(header_only, HEADER, place, value);
    declare_view view;
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_ENDPOINT; row_kind++) {
        bool owns = row_kind == owner || (place <= 11 && owner == DECLARE_FAMILY && row_kind == DECLARE_ENDPOINT);
        CHECK_EQ_U64(test, declare_wire_read(wire, HEADER, row_kind, &view), owns);
    }
}

static void t_read_refuses_a_field_the_kind_does_not_have(ctest_t *test) {
    check_field_owner(test, 10, DECLARE_FAMILY, 1);
    check_field_owner(test, 11, DECLARE_FAMILY, 1);
    check_field_owner(test, 12, DECLARE_TOOL, 4);
    check_field_owner(test, 13, DECLARE_SERVER, 1);
    check_field_owner(test, 14, DECLARE_ENDPOINT, 0x80);
    check_field_owner(test, 15, DECLARE_ENDPOINT, 0xFF);
}

static void t_read_refuses_unknown_annotation_and_directory_bits(ctest_t *test) {
    static const unsigned char refused[] = {3, 5, 7, 8, 9, 0xF6, 0xFF};
    declare_view view;
    for (size_t index = 0; index < sizeof refused; index++) {
        CHECK(test, !declare_wire_read(edited(header_only, HEADER, 12, refused[index]), HEADER, DECLARE_TOOL, &view));
    }
    CHECK(test, declare_wire_read(edited(header_only, HEADER, 12, 6), HEADER, DECLARE_TOOL, &view));
    CHECK(test, !declare_wire_read(edited(header_only, HEADER, 13, 2), HEADER, DECLARE_SERVER, &view));
}

static void t_read_refuses_a_nul_or_invalid_utf8_in_a_string(ctest_t *test) {
    static const unsigned char refused[] = {0x00, 0x80, 0xC0, 0xF5, 0xFF};
    declare_view view;
    for (size_t index = 0; index < sizeof refused; index++) {
        for (size_t place = HEADER; place < sizeof tool_wire; place++) {
            const unsigned char *wire = edited(tool_wire, sizeof tool_wire, place, refused[index]);
            CHECK(test, !declare_wire_read(wire, sizeof tool_wire, DECLARE_TOOL, &view));
        }
    }
}

static void t_read_refuses_null_wire_and_survives_null_view(ctest_t *test) {
    declare_view view;
    CHECK(test, !declare_wire_read(NULL, HEADER, DECLARE_TOOL, &view));
    CHECK(test, view_is_empty(&view));
    CHECK(test, !declare_wire_read(tool_wire, sizeof tool_wire, DECLARE_TOOL, NULL));
}

CTEST_SUITE("declare_read",
            {"read_gives_tool_texts_into_the_wire", t_read_gives_tool_texts_into_the_wire},
            {"read_gives_server_texts_and_directory", t_read_gives_server_texts_and_directory},
            {"read_gives_endpoint_path_and_fields", t_read_gives_endpoint_path_and_fields},
            {"read_refuses_fewer_than_sixteen_bytes", t_read_refuses_fewer_than_sixteen_bytes},
            {"read_refuses_lengths_that_do_not_add_up", t_read_refuses_lengths_that_do_not_add_up},
            {"read_refuses_a_length_past_its_cap_even_when_the_sum_holds",
             t_read_refuses_a_length_past_its_cap_even_when_the_sum_holds},
            {"read_refuses_an_unknown_kind", t_read_refuses_an_unknown_kind},
            {"read_refuses_a_string_the_kind_does_not_have", t_read_refuses_a_string_the_kind_does_not_have},
            {"read_refuses_a_field_the_kind_does_not_have", t_read_refuses_a_field_the_kind_does_not_have},
            {"read_refuses_unknown_annotation_and_directory_bits", t_read_refuses_unknown_annotation_and_directory_bits},
            {"read_refuses_a_nul_or_invalid_utf8_in_a_string", t_read_refuses_a_nul_or_invalid_utf8_in_a_string},
            {"read_refuses_null_wire_and_survives_null_view", t_read_refuses_null_wire_and_survives_null_view})
