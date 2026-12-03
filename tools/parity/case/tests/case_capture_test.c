#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/tests/casekit.h"

static case_values values;

static const char capturing[] = "case c\n"
                                "at 1\n"
                                "initialize\n"
                                "capture P_ID \"person \" \":\"\n"
                                "capture REF \"Added \" \".\"\n"
                                "capture NONE zzz y\n"
                                "call - x {\"p\":$P_ID,\"r\":\"$REF\",\"n\":\"$NONE\",\"d\":\"$$\",\"f\":\"$5 $x $\"}\n";

static const char reply[] = "Added R-12.\nperson 7: Ann; email a@example.com\nperson 8: Bob\n";

static bool take(uint32_t step_index, const char *text) {
    return case_capture_take(casekit_file(), step_index, core_str_from_cstr(text), &values);
}

static bool value_is(uint32_t slot, const char *expected) {
    return core_str_eq((core_str_t){values.value[slot], values.len[slot]}, core_str_from_cstr(expected));
}

static bool substituted(uint32_t step_index, const char *expected) {
    core_buf_t *out = casekit_out();
    bool done = case_substitute(casekit_file(), &values, casekit_step(step_index)->call.arguments, out);
    return done && strcmp(casekit_out_text(), expected) == 0;
}

static void t_captures_and_substitutes(ctest_t *test) {
    case_values_clear(&values);
    CHECK_EQ_I64(test, casekit_read(capturing), CASE_OK);
    CHECK(test, take(1, reply) && value_is(0, "7"));
    CHECK(test, take(2, reply) && value_is(1, "R-12"));
    CHECK(test, !take(3, reply) && value_is(2, ""));
    CHECK(test, substituted(4, "{\"p\":7,\"r\":\"R-12\",\"n\":\"\",\"d\":\"$\",\"f\":\"$5 $x $\"}"));
}

static const char *taken(uint32_t step_index, const char *text) {
    static char taken_text[CASE_CAPTURE_VALUE_MAX + 1];
    uint32_t slot = casekit_step(step_index)->capture.slot;
    if (!take(step_index, text)) {
        return values.len[slot] == 0 ? "(none)" : "(none, but a value is left)";
    }
    memcpy(taken_text, values.value[slot], values.len[slot]);
    taken_text[values.len[slot]] = '\0';
    return taken_text;
}

static void t_a_value_is_the_shortest_run_on_one_line(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_read("case c\nat 1\ninitialize\ncapture A \"person \" \":\"\n"
                                    "capture B \"person \" \": Bob;\"\ncapture C \"\" \" \"\ncapture D x \"\\n\"\n"),
                 CASE_OK);
    CHECK_EQ_STR(test, taken(1, "person x\nperson 9: B: C\n"), "9");
    CHECK_EQ_STR(test, taken(2, "person 7: Ann;\nperson 8: Bob;\n"), "8");
    CHECK_EQ_STR(test, taken(3, "42 rows\n"), "42");
    CHECK_EQ_STR(test, taken(3, " 42 rows\n"), " 42");
    CHECK_EQ_STR(test, taken(4, "ax12\n"), "12");
    CHECK_EQ_STR(test, taken(4, "x12"), "(none)");
    CHECK_EQ_STR(test, taken(4, "x\n12\n"), "(none)");
    CHECK_EQ_STR(test, taken(1, "person \n:"), "(none)");
    CHECK_EQ_STR(test, taken(1, "person :"), "(none)");
    CHECK_EQ_STR(test, taken(1, "person ::"), ":");
    CHECK_EQ_STR(test, taken(1, ""), "(none)");
    CHECK_EQ_STR(test, taken(1, "person "), "(none)");
}

static void t_a_value_is_at_most_256_bytes(ctest_t *test) {
    char *room = casekit_room();
    CHECK_EQ_I64(test, casekit_read("case c\nat 1\ninitialize\ncapture A a b\n"), CASE_OK);
    memset(room, 'v', 300);
    room[0] = 'a';
    room[257] = 'b';
    room[258] = '\0';
    CHECK(test, take(1, room));
    CHECK_EQ_U64(test, values.len[0], 256);
    room[257] = 'v';
    room[258] = 'b';
    room[259] = '\0';
    CHECK(test, !take(1, room));
    CHECK_EQ_U64(test, values.len[0], 0);
}

static void t_a_capture_again_replaces_the_value(ctest_t *test) {
    case_values_clear(&values);
    CHECK_EQ_I64(test, casekit_read("case c\nat 1\ninitialize\ncapture A x y\ncall - t {$A}\ncapture A x z\n"
                                    "call - t {$A}\n"),
                 CASE_OK);
    CHECK(test, take(1, "x1y") && substituted(2, "{1}"));
    CHECK(test, take(3, "x22z") && substituted(4, "{22}"));
    CHECK(test, !take(3, "none") && substituted(4, "{}"));
}

static void t_only_a_capture_step_takes_a_value(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_read(capturing), CASE_OK);
    CHECK(test, !take(0, reply) && !take(4, reply) && !take(5, reply) && !take(CASE_STEPS, reply));
    CHECK(test, !case_capture_take(NULL, 1, core_str_from_cstr(reply), &values));
    CHECK(test, !case_capture_take(casekit_file(), 1, core_str_from_cstr(reply), NULL));
    CHECK(test, !case_capture_take(casekit_file(), 1, (core_str_t){NULL, 4}, &values));
    casekit_file()->step[1].capture.slot = CASE_CAPTURES;
    CHECK(test, !take(1, reply));
}

static void t_a_substitution_that_does_not_fit_fails(ctest_t *test) {
    core_buf_t small;
    char memory[8];
    case_values_clear(&values);
    CHECK_EQ_I64(test, casekit_read(capturing), CASE_OK);
    CHECK(test, take(1, reply));
    CHECK(test, core_buf_init(&small, memory, sizeof memory));
    CHECK(test, !case_substitute(casekit_file(), &values, casekit_step(4)->call.arguments, &small));
    CHECK(test, !case_substitute(NULL, &values, casekit_step(4)->call.arguments, casekit_out()));
    CHECK(test, !case_substitute(casekit_file(), NULL, casekit_step(4)->call.arguments, casekit_out()));
    CHECK(test, !case_substitute(casekit_file(), &values, casekit_step(4)->call.arguments, NULL));
    casekit_file()->capture_count = 0;
    CHECK(test, !case_substitute(casekit_file(), &values, casekit_step(4)->call.arguments, casekit_out()));
}

static void t_a_span_outside_the_text_reads_nothing(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_read(capturing), CASE_OK);
    CHECK(test, case_text(casekit_file(), (case_span){casekit_file()->text_len, 0}).len == 0);
    CHECK(test, case_text(casekit_file(), (case_span){casekit_file()->text_len, 1}).ptr == NULL);
    CHECK(test, case_text(casekit_file(), (case_span){1, UINT32_MAX}).ptr == NULL);
    CHECK(test, case_text(NULL, (case_span){0, 0}).ptr == NULL);
    casekit_file()->text_len = CASE_BYTES + 1u;
    CHECK(test, case_text(casekit_file(), (case_span){0, 1}).ptr == NULL);
}

CTEST_SUITE("case_capture",
            {"captures_and_substitutes", t_captures_and_substitutes},
            {"a_value_is_the_shortest_run_on_one_line", t_a_value_is_the_shortest_run_on_one_line},
            {"a_value_is_at_most_256_bytes", t_a_value_is_at_most_256_bytes},
            {"a_capture_again_replaces_the_value", t_a_capture_again_replaces_the_value},
            {"only_a_capture_step_takes_a_value", t_only_a_capture_step_takes_a_value},
            {"a_substitution_that_does_not_fit_fails", t_a_substitution_that_does_not_fit_fails},
            {"a_span_outside_the_text_reads_nothing", t_a_span_outside_the_text_reads_nothing})
