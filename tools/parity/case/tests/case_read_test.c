#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/tests/casekit.h"

static const char every_kind[] = "# an invented case\n"
                                 "case people-basic\n"
                                 "at 1767225600\n"
                                 "initialize\n"
                                 "tools/list token:reader@example.com\n"
                                 "call token:a@example.com people.list {}\n"
                                 "capture P_ID \"person \" \":\"\n"
                                 "\n"
                                 "call - list_people {\"person\":$P_ID}\n"
                                 "ticks 3\n"
                                 "answer icash items.pull 200 bodies/items.json\n"
                                 "at +10\n"
                                 "crash\n"
                                 "call raw:garbage people.add {\"name\":\"X $$ $5\"}";

static void t_reads_every_step_kind(ctest_t *test) {
    static const uint32_t kinds[] = {CASE_INITIALIZE, CASE_TOOLS_LIST, CASE_CALL,  CASE_CAPTURE, CASE_CALL,
                                     CASE_TICKS,      CASE_ANSWER,     CASE_CRASH, CASE_CALL};
    static const uint32_t lines[] = {4, 5, 6, 7, 9, 10, 11, 13, 14};
    CHECK_EQ_I64(test, casekit_read(every_kind), CASE_OK);
    CHECK_EQ_STR(test, casekit_why(), "");
    CHECK_EQ_U64(test, casekit_file()->step_count, 9);
    CHECK(test, casekit_text_is(casekit_file()->case_id, "people-basic"));
    for (uint32_t index = 0; index < 9u; index++) {
        CHECK_EQ_U64(test, casekit_step(index)->kind, kinds[index]);
        CHECK_EQ_U64(test, casekit_step(index)->line, lines[index]);
    }
}

static void t_each_step_keeps_its_time(ctest_t *test) {
    static const int64_t times[] = {1767225600, 1767225600, 1767225600, 1767225600, 1767225600,
                                    1767225600, 1767225603, 1767225613, 1767225613};
    CHECK_EQ_I64(test, casekit_read(every_kind), CASE_OK);
    for (uint32_t index = 0; index < 9u; index++) {
        CHECK_EQ_I64(test, casekit_step(index)->time, times[index]);
    }
    CHECK_EQ_U64(test, casekit_step(5)->ticks, 3);
    CHECK_EQ_I64(test, casekit_read("case c\nat 5\nat 2\ncrash\nat 253402300799\ncrash\n"), CASE_OK);
    CHECK_EQ_I64(test, casekit_step(0)->time, 2);
    CHECK_EQ_I64(test, casekit_step(1)->time, 253402300799);
}

static void t_an_answer_names_service_operation_status_and_body(ctest_t *test) {
    const case_step *step = casekit_step(6);
    CHECK_EQ_I64(test, casekit_read(every_kind), CASE_OK);
    CHECK(test, casekit_text_is(step->answer.service, "icash"));
    CHECK(test, casekit_text_is(step->answer.operation, "items.pull"));
    CHECK_EQ_U64(test, step->answer.status, 200);
    CHECK(test, casekit_text_is(step->answer.body, "bodies/items.json"));
    CHECK_EQ_I64(test, casekit_read("case c\nat 1\nanswer d1 9-pull 599 -\nanswer a.b c 100 x/y.z\n"), CASE_OK);
    CHECK_EQ_U64(test, casekit_step(0)->answer.status, 599);
    CHECK_EQ_U64(test, casekit_step(0)->answer.body.len, 0);
    CHECK(test, casekit_text_is(casekit_step(1)->answer.body, "x/y.z"));
}

static void t_a_call_names_its_credential_and_form(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_read(every_kind), CASE_OK);
    CHECK_EQ_U64(test, casekit_step(2)->call.credential, CASE_AS_TOKEN);
    CHECK(test, casekit_text_is(casekit_step(2)->call.who, "a@example.com"));
    CHECK_EQ_U64(test, casekit_step(2)->call.form, CASE_FORM_ACTION);
    CHECK(test, casekit_text_is(casekit_step(2)->call.family, "people"));
    CHECK(test, casekit_text_is(casekit_step(2)->call.action, "list"));
    CHECK(test, casekit_text_is(casekit_step(2)->call.arguments, "{}"));
    CHECK_EQ_U64(test, casekit_step(4)->call.credential, CASE_AS_NONE);
    CHECK_EQ_U64(test, casekit_step(4)->call.who.len, 0);
    CHECK_EQ_U64(test, casekit_step(4)->call.form, CASE_FORM_OLD_TOOL);
    CHECK(test, casekit_text_is(casekit_step(4)->call.tool, "list_people"));
    CHECK(test, casekit_text_is(casekit_step(4)->call.arguments, "{\"person\":$P_ID}"));
    CHECK_EQ_U64(test, casekit_step(8)->call.credential, CASE_AS_RAW);
    CHECK(test, casekit_text_is(casekit_step(8)->call.who, "garbage"));
    CHECK(test, casekit_text_is(casekit_step(8)->call.arguments, "{\"name\":\"X $$ $5\"}"));
    CHECK_EQ_U64(test, casekit_step(1)->call.credential, CASE_AS_TOKEN);
    CHECK(test, casekit_text_is(casekit_step(1)->call.who, "reader@example.com"));
    CHECK_EQ_U64(test, casekit_step(0)->call.credential, CASE_AS_NONE);
}

static void t_quoted_credentials_hold_any_byte(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_read("case c\nat 1\ncall raw:\"a b\\\\\\\"\\n\\r\\t\\x00\\xFf\" x {}\n"
                                    "call raw:\"\" x {}\ncall token:\"\xd0\x98\xd0\xb2@example.com\" x {}\n"
                                    "call token:\xc3\xa9@example.com x \t[1, 2] \n"),
                 CASE_OK);
    CHECK_EQ_MEM(test, case_text(casekit_file(), casekit_step(0)->call.who).ptr, 10, "a b\\\"\n\r\t\0\xff", 10);
    CHECK_EQ_U64(test, casekit_step(0)->call.who.len, 10);
    CHECK_EQ_U64(test, casekit_step(1)->call.credential, CASE_AS_RAW);
    CHECK_EQ_U64(test, casekit_step(1)->call.who.len, 0);
    CHECK(test, casekit_text_is(casekit_step(2)->call.who, "\xd0\x98\xd0\xb2@example.com"));
    CHECK(test, casekit_text_is(casekit_step(2)->call.arguments, "{}"));
    CHECK(test, casekit_text_is(casekit_step(3)->call.who, "\xc3\xa9@example.com"));
    CHECK(test, casekit_text_is(casekit_step(3)->call.arguments, "\t[1, 2] "));
}

static void t_a_capture_names_its_slot_and_texts(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_read("case c\nat 1\ninitialize\ncapture A \"\" x\ncapture B \"\\n\" \" \"\n"
                                    "capture A y z\ncall - x {\"a\":$A,\"b\":$B}\n"),
                 CASE_OK);
    CHECK_EQ_U64(test, casekit_file()->capture_count, 2);
    CHECK_EQ_U64(test, casekit_step(1)->capture.slot, 0);
    CHECK_EQ_U64(test, casekit_step(1)->capture.before.len, 0);
    CHECK(test, casekit_text_is(casekit_step(1)->capture.after, "x"));
    CHECK_EQ_U64(test, casekit_step(2)->capture.slot, 1);
    CHECK(test, casekit_text_is(casekit_step(2)->capture.before, "\n"));
    CHECK(test, casekit_text_is(casekit_step(2)->capture.after, " "));
    CHECK_EQ_U64(test, casekit_step(3)->capture.slot, 0);
    CHECK(test, casekit_text_is(casekit_file()->capture_name[1], "B"));
}

static void t_comments_and_blank_lines_are_not_steps(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_read("\n# lead\ncase c\n#\n\nat 1\n# call - x {}\ncrash\n\n"), CASE_OK);
    CHECK_EQ_U64(test, casekit_file()->step_count, 1);
    CHECK_EQ_U64(test, casekit_step(0)->line, 8);
}

static void t_the_largest_case_is_read(ctest_t *test) {
    char *room = casekit_room();
    uint32_t used = 0;
    const char lead[] = "case big\nat 1\n";
    memcpy(room, lead, sizeof lead - 1u);
    used = (uint32_t)(sizeof lead - 1u);
    for (uint32_t index = 0; index < CASE_STEPS; index++) {
        memcpy(room + used, "crash\n", 6);
        used += 6u;
    }
    memset(room + used, '#', CASE_BYTES - used);
    CHECK_EQ_I64(test, casekit_read_bytes(room, CASE_BYTES), CASE_OK);
    CHECK_EQ_U64(test, casekit_file()->step_count, CASE_STEPS);
    CHECK_EQ_U64(test, casekit_step(CASE_STEPS - 1u)->line, CASE_STEPS + 2u);
}

CTEST_SUITE("case_read",
            {"reads_every_step_kind", t_reads_every_step_kind},
            {"each_step_keeps_its_time", t_each_step_keeps_its_time},
            {"an_answer_names_service_operation_status_and_body", t_an_answer_names_service_operation_status_and_body},
            {"a_call_names_its_credential_and_form", t_a_call_names_its_credential_and_form},
            {"quoted_credentials_hold_any_byte", t_quoted_credentials_hold_any_byte},
            {"a_capture_names_its_slot_and_texts", t_a_capture_names_its_slot_and_texts},
            {"comments_and_blank_lines_are_not_steps", t_comments_and_blank_lines_are_not_steps},
            {"the_largest_case_is_read", t_the_largest_case_is_read})
