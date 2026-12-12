#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { ROOM = CRED_BODY_MAX + 64 };

static char g_room[ROOM];
static core_buf_t g_out;
static cred_writer g_writer;
static credfx_template g_built;
static char g_long_text[CRED_BODY_MAX + 2];
static credfx_filled g_filled;

static core_str_t view(const char *text) {
    return credfx_view(text);
}

static void start(void) {
    (void)core_buf_init(&g_out, g_room, sizeof g_room);
    memset(&g_writer, 0, sizeof g_writer);
    g_writer.out = &g_out;
}

static bool equals_built(void) {
    core_str_t written = core_buf_str(&g_out);
    return !core_buf_overflow(&g_out) && g_writer.depth == 0 && core_str_eq(written, credfx_str(&g_built));
}

static bool failed(void) {
    return core_buf_overflow(&g_out);
}

static void t_the_viva_basic_form_is_written_as_the_wire_says(ctest_t *test) {
    start();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_literal(&g_writer, view("Basic "));
    cred_open(&g_writer, CRED_BASE64, 0);
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_name(&g_writer, CRED_SECRET, view("VIVA_CLIENT_ID"));
    cred_put_literal(&g_writer, view(":"));
    cred_put_name(&g_writer, CRED_SECRET, view("VIVA_CLIENT_SECRET"));
    cred_close(&g_writer);
    cred_close(&g_writer);
    cred_close(&g_writer);
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, "Basic ");
    credfx_op(&g_built, CRED_BASE64, 1, 0);
    credfx_op(&g_built, CRED_GROUP, 3, 0);
    credfx_text(&g_built, CRED_SECRET, "VIVA_CLIENT_ID");
    credfx_text(&g_built, CRED_LITERAL, ":");
    credfx_text(&g_built, CRED_SECRET, "VIVA_CLIENT_SECRET");
    CHECK(test, equals_built());
}

static void t_open_holds_the_offset_of_each_open_operation(ctest_t *test) {
    start();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_literal(&g_writer, view("Basic "));
    cred_open(&g_writer, CRED_BASE64, 0);
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_name(&g_writer, CRED_SECRET, view("VIVA_CLIENT_ID"));
    CHECK_EQ_U64(test, g_writer.depth, 3);
    CHECK_EQ_U64(test, g_writer.segments, 5);
    CHECK_EQ_U64(test, g_writer.open[1], 14);
    CHECK_EQ_U64(test, g_writer.open[2], 18);
    CHECK_EQ_U64(test, g_room[19], 0);
    cred_close(&g_writer);
    CHECK_EQ_U64(test, g_room[19], 1);
    CHECK_EQ_U64(test, g_writer.open[2], 0);
    cred_close(&g_writer);
    cred_close(&g_writer);
    CHECK_EQ_U64(test, g_room[1], 2);
}

static void t_five_nested_operations_and_a_run_are_written(ctest_t *test) {
    start();
    cred_put_literal(&g_writer, view("{\"t\":"));
    cred_open(&g_writer, CRED_JSON_STRING, 0);
    cred_open(&g_writer, CRED_BASE64URL, 0);
    cred_open(&g_writer, CRED_TRUNCATE, 18);
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    cred_open(&g_writer, CRED_HEX_DECODE, 0);
    cred_put_name(&g_writer, CRED_SECRET, view("D1_MANAGE_KEY"));
    cred_close(&g_writer);
    cred_put_literal(&g_writer, view("uuid"));
    for (int count = 0; count < 4; count++) {
        cred_close(&g_writer);
    }
    cred_put_literal(&g_writer, view("}"));
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_LITERAL, "{\"t\":");
    credfx_op(&g_built, CRED_JSON_STRING, 1, 0);
    credfx_op(&g_built, CRED_BASE64URL, 1, 0);
    credfx_op(&g_built, CRED_TRUNCATE, 1, 18);
    credfx_op(&g_built, CRED_HMAC_SHA256, 2, 0);
    credfx_op(&g_built, CRED_HEX_DECODE, 1, 0);
    credfx_text(&g_built, CRED_SECRET, "D1_MANAGE_KEY");
    credfx_text(&g_built, CRED_LITERAL, "uuid");
    credfx_text(&g_built, CRED_LITERAL, "}");
    CHECK(test, equals_built());
    CHECK(test, cred_check(core_buf_str(&g_out)) == CRED_OK);
}

static void t_a_ninth_open_operation_fails_the_writer(ctest_t *test) {
    start();
    for (int count = 0; count < CRED_DEPTH; count++) {
        cred_open(&g_writer, CRED_GROUP, 0);
    }
    CHECK(test, !failed() && g_writer.depth == CRED_DEPTH);
    CHECK(test, g_writer.open[CRED_DEPTH - 1] == 4 * (CRED_DEPTH - 1));
    cred_open(&g_writer, CRED_GROUP, 0);
    CHECK(test, failed());
    CHECK_EQ_U64(test, g_writer.depth, 0xFF);
}

static void write_d1_inside(uint8_t outer, uint8_t inner) {
    start();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_open(&g_writer, outer, 0);
    cred_open(&g_writer, inner, 0);
    cred_open(&g_writer, CRED_JSON_STRING, 0);
    cred_open(&g_writer, CRED_BASE64URL, 0);
    cred_open(&g_writer, CRED_TRUNCATE, 18);
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    cred_open(&g_writer, CRED_HEX_DECODE, 0);
}

static void t_the_d1_form_inside_a_group_and_two_encoders_is_depth_8(ctest_t *test) {
    credfx_secret secrets[] = {
        {"D1_MANAGE_KEY", "a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90", "db.example", false}};
    credfx_store store = {secrets, 1, "db.example"};
    write_d1_inside(CRED_PERCENT, CRED_JSON_STRING);
    CHECK(test, !failed() && g_writer.depth == CRED_DEPTH);
    cred_put_name(&g_writer, CRED_SECRET, view("D1_MANAGE_KEY"));
    cred_close(&g_writer);
    cred_put_literal(&g_writer, view("3f2a6c1e-8d4b-4e7a-9c5d-1a2b3c4d5e6f"));
    for (int count = 0; count < CRED_DEPTH - 2; count++) {
        cred_close(&g_writer);
    }
    cred_put_literal(&g_writer, view("!"));
    cred_close(&g_writer);
    CHECK(test, !failed() && g_writer.depth == 0 && cred_check(core_buf_str(&g_out)) == CRED_OK);
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_out), &store) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "%22%5C%22yvtiU1fh53LHMSp0F2FtnWfo%5C%22%22!"));
    write_d1_inside(CRED_PERCENT, CRED_JSON_STRING);
    cred_open(&g_writer, CRED_GROUP, 0);
    CHECK(test, failed());
}

static void t_a_33rd_segment_fails_the_writer(ctest_t *test) {
    start();
    for (int count = 0; count < CRED_SEGMENTS; count++) {
        cred_put_literal(&g_writer, view("s"));
    }
    CHECK(test, !failed());
    CHECK(test, cred_check(core_buf_str(&g_out)) == CRED_OK);
    cred_put_name(&g_writer, CRED_TAKEN, view("ses"));
    CHECK(test, failed());
}

static void t_bad_leaves_fail_the_writer(ctest_t *test) {
    core_str_t broken = {NULL, 3};
    memset(g_long_text, 'L', sizeof g_long_text);
    g_long_text[CRED_BODY_MAX] = '\0';
    start();
    cred_put_literal(&g_writer, view(g_long_text));
    CHECK(test, !failed() && cred_check(core_buf_str(&g_out)) == CRED_OK);
    g_long_text[CRED_BODY_MAX] = 'L';
    g_long_text[CRED_BODY_MAX + 1] = '\0';
    start();
    cred_put_literal(&g_writer, view(g_long_text));
    CHECK(test, failed());
    start();
    cred_put_literal(&g_writer, broken);
    CHECK(test, failed());
    start();
    cred_put_name(&g_writer, CRED_LITERAL, view("NAME"));
    CHECK(test, failed());
    start();
    cred_put_name(&g_writer, CRED_SECRET, view("bad name"));
    CHECK(test, failed());
    start();
    cred_put_name(&g_writer, CRED_TAKEN, view(""));
    CHECK(test, failed());
    start();
    cred_put_name(&g_writer, CRED_TAKEN, view("a.b.c"));
    CHECK(test, failed());
}

static void t_bad_operations_fail_the_writer(ctest_t *test) {
    static const uint8_t kinds[] = {CRED_LITERAL, CRED_SECRET, CRED_TAKEN, 0, CRED_PLAIN_NUMBER, CRED_PLAIN_TEXT,
                                    CRED_IDENTITY, CRED_IDENTITY + 1};
    for (size_t index = 0; index < sizeof kinds; index++) {
        start();
        cred_open(&g_writer, kinds[index], 0);
        CHECK(test, failed());
    }
    start();
    cred_open(&g_writer, CRED_BASE64, 1);
    CHECK(test, failed());
    start();
    cred_open(&g_writer, CRED_TRUNCATE, 0);
    CHECK(test, failed());
    start();
    cred_open(&g_writer, CRED_TRUNCATE, CRED_BODY_MAX + 1);
    CHECK(test, failed());
    start();
    cred_open(&g_writer, CRED_TRUNCATE, CRED_BODY_MAX);
    CHECK(test, !failed());
}

static void t_capture_rules_are_written_as_the_wire_says(ctest_t *test) {
    static const char text_payload[] = {8, 0, 0, 0, 's', 't', 'a', 't', 'u', 's'};
    static const char number_payload[] = {(char)0x80, 0x51, 0x01, 0, 'd', 'a', 't', 'a', '.', 'n'};
    start();
    cred_put_name(&g_writer, CRED_TAKEN, view("data.session_id"));
    cred_put_plain(&g_writer, CRED_PLAIN_TEXT, 8, view("status"));
    cred_put_plain(&g_writer, CRED_PLAIN_NUMBER, 86400, view("data.n"));
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_TAKEN, "data.session_id");
    credfx_raw(&g_built, CRED_PLAIN_TEXT, (core_str_t){text_payload, sizeof text_payload});
    credfx_raw(&g_built, CRED_PLAIN_NUMBER, (core_str_t){number_payload, sizeof number_payload});
    CHECK(test, equals_built());
    CHECK(test, g_writer.segments == 3);
    CHECK(test, cred_check(core_buf_str(&g_out)) == CRED_MALFORMED);
}

static void t_bad_plain_rules_fail_the_writer(ctest_t *test) {
    start();
    cred_put_plain(&g_writer, CRED_PLAIN_TEXT, 0, view("status"));
    CHECK(test, failed());
    start();
    cred_put_plain(&g_writer, CRED_PLAIN_TEXT, CRED_PLAIN_TEXT_MAX + 1, view("status"));
    CHECK(test, failed());
    start();
    cred_put_plain(&g_writer, CRED_TAKEN, 8, view("status"));
    CHECK(test, failed());
    start();
    cred_put_plain(&g_writer, CRED_PLAIN_NUMBER, 8, view("a.b.c"));
    CHECK(test, failed());
    start();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_plain(&g_writer, CRED_PLAIN_NUMBER, 8, view("status"));
    CHECK(test, failed());
}

static void t_a_close_that_does_not_match_fails_the_writer(ctest_t *test) {
    start();
    cred_close(&g_writer);
    CHECK(test, failed());
    start();
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    cred_put_literal(&g_writer, view("key"));
    cred_close(&g_writer);
    CHECK(test, failed());
    start();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_close(&g_writer);
    CHECK(test, failed());
    start();
    cred_open(&g_writer, CRED_BASE64, 0);
    cred_close(&g_writer);
    CHECK(test, failed());
}

static void t_an_extra_operand_fails_the_writer(ctest_t *test) {
    start();
    cred_open(&g_writer, CRED_BASE64, 0);
    cred_put_literal(&g_writer, view("one"));
    CHECK(test, !failed());
    cred_put_literal(&g_writer, view("two"));
    CHECK(test, failed());
    start();
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    cred_put_literal(&g_writer, view("key"));
    cred_put_literal(&g_writer, view("message"));
    cred_open(&g_writer, CRED_GROUP, 0);
    CHECK(test, failed());
}

static void t_a_failed_writer_stays_failed(ctest_t *test) {
    start();
    cred_close(&g_writer);
    CHECK(test, failed());
    CHECK_EQ_U64(test, g_writer.depth, 0xFF);
    cred_put_literal(&g_writer, view("later"));
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_close(&g_writer);
    CHECK_EQ_U64(test, core_buf_len(&g_out), 0);
    CHECK(test, failed());
}

static void t_null_writers_are_ignored(ctest_t *test) {
    cred_writer empty;
    memset(&empty, 0, sizeof empty);
    cred_put_literal(NULL, view("x"));
    cred_put_name(NULL, CRED_SECRET, view("X"));
    cred_put_plain(NULL, CRED_PLAIN_TEXT, 8, view("status"));
    cred_open(NULL, CRED_GROUP, 0);
    cred_close(NULL);
    cred_put_literal(&empty, view("x"));
    cred_open(&empty, CRED_GROUP, 0);
    cred_close(&empty);
    CHECK_EQ_U64(test, empty.depth, 0);
}

static void t_a_buffer_holding_other_bytes_fails_the_writer(ctest_t *test) {
    start();
    core_buf_put_str(&g_out, view("GET"));
    cred_put_literal(&g_writer, view("x"));
    CHECK(test, failed());
}

static void t_a_full_buffer_overflows(ctest_t *test) {
    char tiny[8];
    (void)core_buf_init(&g_out, tiny, sizeof tiny);
    memset(&g_writer, 0, sizeof g_writer);
    g_writer.out = &g_out;
    cred_put_literal(&g_writer, view("abcd"));
    CHECK(test, failed());
}

CTEST_SUITE("cred_writer",
            {"the_viva_basic_form_is_written_as_the_wire_says", t_the_viva_basic_form_is_written_as_the_wire_says},
            {"open_holds_the_offset_of_each_open_operation", t_open_holds_the_offset_of_each_open_operation},
            {"five_nested_operations_and_a_run_are_written", t_five_nested_operations_and_a_run_are_written},
            {"a_ninth_open_operation_fails_the_writer", t_a_ninth_open_operation_fails_the_writer},
            {"the_d1_form_inside_a_group_and_two_encoders_is_depth_8",
             t_the_d1_form_inside_a_group_and_two_encoders_is_depth_8},
            {"capture_rules_are_written_as_the_wire_says", t_capture_rules_are_written_as_the_wire_says},
            {"bad_plain_rules_fail_the_writer", t_bad_plain_rules_fail_the_writer},
            {"a_33rd_segment_fails_the_writer", t_a_33rd_segment_fails_the_writer},
            {"bad_leaves_fail_the_writer", t_bad_leaves_fail_the_writer},
            {"bad_operations_fail_the_writer", t_bad_operations_fail_the_writer},
            {"a_close_that_does_not_match_fails_the_writer", t_a_close_that_does_not_match_fails_the_writer},
            {"an_extra_operand_fails_the_writer", t_an_extra_operand_fails_the_writer},
            {"a_failed_writer_stays_failed", t_a_failed_writer_stays_failed},
            {"null_writers_are_ignored", t_null_writers_are_ignored},
            {"a_buffer_holding_other_bytes_fails_the_writer", t_a_buffer_holding_other_bytes_fails_the_writer},
            {"a_full_buffer_overflows", t_a_full_buffer_overflows})
