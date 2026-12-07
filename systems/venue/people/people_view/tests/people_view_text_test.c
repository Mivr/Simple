#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_view/tests/people_view_bench.h"

enum { WINDOW = 63, EXPECTED_BYTES = 8192 };

static unsigned char expected[EXPECTED_BYTES];
static uint32_t expected_bytes;

static void expect_literal(const char *literal) {
    memcpy(expected + expected_bytes, literal, strlen(literal));
    expected_bytes += (uint32_t)strlen(literal);
}

static void expect_bytes(const unsigned char *bytes, uint32_t length) {
    memcpy(expected + expected_bytes, bytes, length);
    expected_bytes += length;
}

static bool rendered_is_expected(bool is_error) {
    core_str_t text;
    bool shown_error = !is_error;
    if (!view_bench_rendered(&text, &shown_error) || shown_error != is_error || text.len != expected_bytes) return false;
    return memcmp(text.ptr, expected, expected_bytes) == 0;
}

static void texts_of_window(uint32_t window, unsigned char *name, unsigned char *email) {
    for (uint32_t index = 0; index < WINDOW; index++) {
        name[index] = (unsigned char)(1u + (window * WINDOW + index) % 255u);
        email[index] = (unsigned char)(1u + (window * WINDOW + index + 100u) % 255u);
    }
    name[WINDOW] = 0;
    email[WINDOW] = 0;
}

static void t_user_texts_are_written_as_peopletool_wrote_them(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    unsigned char name[WINDOW + 1];
    unsigned char email[WINDOW + 1];
    CHECK(test, people_view_bench_open());
    expect_literal("People: 4 (4 active, 0 removed).\n");
    for (uint32_t window = 0; window < 4; window++) {
        char line[16];
        texts_of_window(window, name, email);
        view_bench_person(window + 1u, (const char *)name, (const char *)email, true);
        (void)snprintf(line, sizeof line, "person %u: ", (unsigned)(window + 1u));
        expect_literal(line);
        expect_bytes(name, WINDOW);
        expect_literal("; email ");
        expect_bytes(email, WINDOW);
        expect_literal("; active\n");
    }
    answered.include_removed = 1;
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    CHECK_EQ_I64(test, people_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, rendered_is_expected(false));
}

static void t_a_taken_email_is_written_byte_for_byte(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_REFUSED, 0);
    unsigned char email[256];
    for (uint32_t value = 0; value < 256u; value++) email[value] = (unsigned char)value;
    answered.reason = PEOPLE_REJECT_EMAIL_TAKEN;
    answered.holder = 7;
    CHECK(test, view_bench_seed_pair());
    expect_literal("Refused: the email ");
    expect_bytes(email, sizeof email);
    expect_literal(" already belongs to person 7.\n");
    CHECK_EQ_I64(test, view_bench_deliver_bytes(&answered, email, sizeof email), EVTEST_OK);
    CHECK(test, rendered_is_expected(true));
}

static void t_an_argument_error_is_written_byte_for_byte(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_ADD, PEOPLE_OUTCOME_BAD_ARGUMENTS, 0);
    unsigned char text[256];
    for (uint32_t value = 0; value < 256u; value++) text[value] = (unsigned char)value;
    CHECK(test, view_bench_seed_pair());
    expect_bytes(text, sizeof text);
    CHECK_EQ_I64(test, view_bench_deliver_bytes(&answered, text, sizeof text), EVTEST_OK);
    CHECK(test, rendered_is_expected(true));
}

static void t_the_longest_argument_error_is_written_whole(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_UPDATE, PEOPLE_OUTCOME_BAD_ARGUMENTS, 0);
    static unsigned char text[PEOPLE_ANSWERED_TEXT_MAX];
    memset(text, 'x', sizeof text);
    CHECK(test, view_bench_seed_pair());
    expect_bytes(text, sizeof text);
    CHECK_EQ_I64(test, view_bench_deliver_bytes(&answered, text, sizeof text), EVTEST_OK);
    CHECK(test, rendered_is_expected(true));
}

CTEST_SUITE("people_view_text",
            {"user_texts_are_written_as_peopletool_wrote_them", t_user_texts_are_written_as_peopletool_wrote_them},
            {"a_taken_email_is_written_byte_for_byte", t_a_taken_email_is_written_byte_for_byte},
            {"an_argument_error_is_written_byte_for_byte", t_an_argument_error_is_written_byte_for_byte},
            {"the_longest_argument_error_is_written_whole", t_the_longest_argument_error_is_written_whole})
