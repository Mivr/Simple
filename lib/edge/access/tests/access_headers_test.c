#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"

enum { HEADERS = 3, COMBINATIONS = 8, LINES_BYTES = 512 };

static const char *const names[HEADERS] = {"MCP-Protocol-Version:", "Mcp-Method:", "Mcp-Name:"};
static const char *const values[HEADERS] = {"2026-07-28", "tools/call", "people"};
static const uint8_t bits[HEADERS] = {HTTP_HEADER_VERSION, HTTP_HEADER_METHOD, HTTP_HEADER_NAME};

static char g_lines[LINES_BYTES];
static edgekit_outcome g_outcome;

static bool received_with(const char *lines) {
    edgekit_form form = edgekit_forms[EDGEKIT_FORM_POST];
    form.headers = lines;
    if (!edgekit_setup(EDGEKIT_NORMAL, EDGEKIT_MODE_ENFORCE) || !edgekit_build(&form, EDGEKIT_NONE)) {
        return false;
    }
    return edgekit_run(&g_outcome) == EDGE_RECEIVED && edgekit_valid(&g_outcome);
}

static const char *lines_of(unsigned int present, bool empty) {
    size_t used = 0;
    memset(g_lines, 0, sizeof g_lines);
    for (int index = 0; index < HEADERS; index++) {
        if ((present & bits[index]) != 0) {
            used += (size_t)snprintf(g_lines + used, sizeof g_lines - used, "%s%s%s\r\n", names[index], empty ? "" : " ",
                                     empty ? "" : values[index]);
        }
    }
    return g_lines;
}

static core_str_t part_of(int index) {
    const core_str_t parts[HEADERS] = {g_outcome.version, g_outcome.method, g_outcome.name};
    return parts[index];
}

static void check_parts(ctest_t *test, unsigned int present, bool empty) {
    CHECK_EQ_U64(test, g_outcome.received.headers, present);
    for (int index = 0; index < HEADERS; index++) {
        core_str_t part = part_of(index);
        bool filled = (present & bits[index]) != 0 && !empty;
        CHECK_EQ_U64(test, part.len, filled ? strlen(values[index]) : 0u);
        if (filled) {
            CHECK_EQ_MEM(test, part.ptr, part.len, values[index], strlen(values[index]));
        }
    }
}

static void t_headers_match_the_lines_present(ctest_t *test) {
    for (unsigned int present = 0; present < COMBINATIONS; present++) {
        for (int empty = 0; empty < 2; empty++) {
            CHECK(test, received_with(lines_of(present, empty != 0)));
            check_parts(test, present, empty != 0);
        }
    }
}

static void t_a_value_of_only_blanks_is_present_and_empty(ctest_t *test) {
    CHECK(test, received_with("Mcp-Name: \t  \r\n"));
    CHECK_EQ_U64(test, g_outcome.received.headers, HTTP_HEADER_NAME);
    CHECK_EQ_U64(test, g_outcome.name.len, 0);
    CHECK_EQ_U64(test, g_outcome.len, HTTP_RECEIVED_BYTES + 4u + 40u);
}

static void t_a_header_name_in_any_case_is_present(ctest_t *test) {
    CHECK(test, received_with("mcp-protocol-version:\r\nMCP-METHOD: ping\r\nmCp-nAmE:\r\n"));
    CHECK_EQ_U64(test, g_outcome.received.headers, HTTP_HEADER_VERSION | HTTP_HEADER_METHOD | HTTP_HEADER_NAME);
    CHECK_EQ_U64(test, g_outcome.version.len, 0);
    CHECK_EQ_MEM(test, g_outcome.method.ptr, g_outcome.method.len, "ping", 4);
    CHECK_EQ_U64(test, g_outcome.name.len, 0);
}

static void t_the_first_of_repeated_lines_decides(ctest_t *test) {
    CHECK(test, received_with("Mcp-Method:\r\nMcp-Method: ping\r\nMcp-Name: people\r\nMcp-Name:\r\n"));
    CHECK_EQ_U64(test, g_outcome.received.headers, HTTP_HEADER_METHOD | HTTP_HEADER_NAME);
    CHECK_EQ_U64(test, g_outcome.method.len, 0);
    CHECK_EQ_MEM(test, g_outcome.name.ptr, g_outcome.name.len, "people", 6);
}

static void t_other_headers_set_no_bit(ctest_t *test) {
    CHECK(test, received_with("Mcp-Session-Id:\r\nX-Mcp-Name: people\r\nMcp-Methods:\r\n"));
    CHECK_EQ_U64(test, g_outcome.received.headers, 0);
    CHECK_EQ_U64(test, g_outcome.len, HTTP_RECEIVED_BYTES + 4u + 40u);
}

CTEST_SUITE("access_headers", {"headers_match_the_lines_present", t_headers_match_the_lines_present},
            {"a_value_of_only_blanks_is_present_and_empty", t_a_value_of_only_blanks_is_present_and_empty},
            {"a_header_name_in_any_case_is_present", t_a_header_name_in_any_case_is_present},
            {"the_first_of_repeated_lines_decides", t_the_first_of_repeated_lines_decides},
            {"other_headers_set_no_bit", t_other_headers_set_no_bit})
