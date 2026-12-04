#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

static bool shown_as_labourtool_wrote_it(uint16_t tool, unsigned byte) {
    staff_answered_records answered = rb_answered(tool, STAFF_OUTCOME_BAD_ARGUMENTS);
    unsigned char tail[5] = {'a', 'b', (unsigned char)byte, 'c', 'd'};
    unsigned char wanted[6] = {'a', 'b', (unsigned char)byte, 'c', 'd', '\n'};
    core_str_t shown;
    bool is_error = false;
    if (byte < 0x20u || byte == 0x7Fu) wanted[2] = '?';
    if (rb_deliver_bytes(&answered, tail, sizeof tail, 1) != EVTEST_OK || !rb_rendered(&shown, &is_error)) return false;
    return is_error && shown.len == sizeof wanted && memcmp(shown.ptr, wanted, sizeof wanted) == 0;
}

static bool every_byte_for(uint16_t tool) {
    for (unsigned byte = 0; byte < 256u; byte++) {
        if (!shown_as_labourtool_wrote_it(tool, byte)) return false;
    }
    return true;
}

static void t_the_list_tool_writes_every_byte_as_the_old_tool(ctest_t *test) {
    CHECK(test, rb_scene() && every_byte_for(STAFF_TOOL_LIST_CONTRACTS));
}

static void t_the_role_tool_writes_every_byte_as_the_old_tool(ctest_t *test) {
    CHECK(test, rb_scene() && every_byte_for(STAFF_TOOL_SET_ROLE));
}

static void t_the_approve_tool_writes_every_byte_as_the_old_tool(ctest_t *test) {
    CHECK(test, rb_scene() && every_byte_for(STAFF_TOOL_APPROVE_SCHEDULE));
}

static void t_the_export_tool_writes_every_byte_as_the_old_tool(ctest_t *test) {
    CHECK(test, rb_scene() && every_byte_for(STAFF_TOOL_EXPORT_SCHEDULE));
}

CTEST_SUITE("view_records_bytes",
            {"the_list_tool_writes_every_byte_as_the_old_tool", t_the_list_tool_writes_every_byte_as_the_old_tool},
            {"the_role_tool_writes_every_byte_as_the_old_tool", t_the_role_tool_writes_every_byte_as_the_old_tool},
            {"the_approve_tool_writes_every_byte_as_the_old_tool", t_the_approve_tool_writes_every_byte_as_the_old_tool},
            {"the_export_tool_writes_every_byte_as_the_old_tool", t_the_export_tool_writes_every_byte_as_the_old_tool})
