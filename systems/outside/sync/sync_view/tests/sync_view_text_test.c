#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

enum { ALL_BYTES = 256 };

static unsigned char every_byte[ALL_BYTES * 2];

static bool rendered_is_every_byte(bool is_error) {
    core_str_t text;
    bool shown_error = !is_error;
    if (!sync_view_bench_rendered(&text, &shown_error) || shown_error != is_error || text.len != ALL_BYTES) return false;
    return memcmp(text.ptr, every_byte, ALL_BYTES) == 0;
}

static void t_user_texts_are_written_as_synctool_wrote_them(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_NOW, SYNC_OUTCOME_BAD_ARGUMENTS, 0);
    for (uint32_t value = 0; value < ALL_BYTES; value++) every_byte[value] = (unsigned char)value;
    CHECK(test, sync_view_bench_open());
    CHECK_EQ_I64(test, sync_view_bench_deliver_bytes(&answered, every_byte, ALL_BYTES), EVTEST_OK);
    CHECK(test, rendered_is_every_byte(true));
}

static void t_the_longest_text_the_catalog_allows_is_carried(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_BAD_ARGUMENTS, 0);
    for (uint32_t value = 0; value < ALL_BYTES; value++) every_byte[value] = (unsigned char)(value % 7u + 'a');
    CHECK(test, sync_view_bench_open());
    CHECK_EQ_I64(test, sync_view_bench_deliver_bytes(&answered, every_byte, SYNC_ANSWERED_TEXT_MAX), EVTEST_OK);
    CHECK(test, rendered_is_every_byte(true));
}

static void t_a_text_past_the_catalog_is_not_delivered(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_BAD_ARGUMENTS, 0);
    CHECK(test, sync_view_bench_open());
    memset(every_byte, 'x', sizeof every_byte);
    CHECK(test, sync_view_bench_deliver_bytes(&answered, every_byte, SYNC_ANSWERED_TEXT_MAX + 1u) != EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(sync_view_bench_get()), 0u);
}

CTEST_SUITE("sync_view_text",
            {"user_texts_are_written_as_synctool_wrote_them", t_user_texts_are_written_as_synctool_wrote_them},
            {"the_longest_text_the_catalog_allows_is_carried", t_the_longest_text_the_catalog_allows_is_carried},
            {"a_text_past_the_catalog_is_not_delivered", t_a_text_past_the_catalog_is_not_delivered})
