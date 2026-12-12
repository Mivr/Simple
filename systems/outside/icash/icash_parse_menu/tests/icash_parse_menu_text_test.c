#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

static void t_a_reason_turns_control_bytes_into_spaces(ctest_t *test) {
    char reason[ICASH_REASON_BYTES];
    core_str_t raw = {"a\tb\x7f" "c\x01", 6};
    CHECK_EQ_U64(test, icash_parse_menu_reason(raw, reason), 6);
    CHECK(test, memcmp(reason, "a b c ", 7) == 0);
}

CTEST_SUITE("icash_parse_menu_text",
            {"a_reason_turns_control_bytes_into_spaces", t_a_reason_turns_control_bytes_into_spaces})
