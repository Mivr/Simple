#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { TEMPLATE_ROOM = 2048, TAKEN_ROOM = 128 };

static const char manage_uuid[] = "3f2a6c1e-8d4b-4e7a-9c5d-1a2b3c4d5e6f";
static const char vector_uuid[] = "2b7e1516-28ae-4d2a-9f15-88094f3c4a01";
static const char vector_key[] = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
static const char invented_key[] = "a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90";

static char g_template_room[TEMPLATE_ROOM];
static core_buf_t g_template;
static cred_writer g_writer;
static credfx_filled g_filled;
static char g_taken_value[TAKEN_ROOM];

static core_str_t view(const char *text) {
    return credfx_view(text);
}

static void start_writer(void) {
    (void)core_buf_init(&g_template, g_template_room, sizeof g_template_room);
    memset(&g_writer, 0, sizeof g_writer);
    g_writer.out = &g_template;
}

static bool written_whole(void) {
    return !core_buf_overflow(&g_template) && g_writer.depth == 0 && cred_check(core_buf_str(&g_template)) == CRED_OK;
}

static void close_times(int times) {
    for (int count = 0; count < times; count++) {
        cred_close(&g_writer);
    }
}

static void write_viva_basic(void) {
    start_writer();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_literal(&g_writer, view("Basic "));
    cred_open(&g_writer, CRED_BASE64, 0);
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_name(&g_writer, CRED_SECRET, view("VIVA_CLIENT_ID"));
    cred_put_literal(&g_writer, view(":"));
    cred_put_name(&g_writer, CRED_SECRET, view("VIVA_CLIENT_SECRET"));
    close_times(3);
}

static cred_rc fill_viva_basic(const char *client, const char *secret, const char *host) {
    credfx_secret secrets[] = {{"VIVA_CLIENT_ID", client, "accounts.example", false},
                               {"VIVA_CLIENT_SECRET", secret, "accounts.example", false}};
    credfx_store store = {secrets, 2, host};
    write_viva_basic();
    return credfx_fill(&g_filled, core_buf_str(&g_template), &store);
}

static void t_viva_basic_equals_the_old_builder_vectors(ctest_t *test) {
    CHECK(test, fill_viva_basic("example-merchant", "example-key", "accounts.example") == CRED_OK);
    CHECK(test, written_whole());
    CHECK(test, credfx_output_is(&g_filled, "Basic ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ=="));
    CHECK(test, fill_viva_basic("fake-client-7", "n0t-a-real-s3cret", "accounts.example") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Basic ZmFrZS1jbGllbnQtNzpuMHQtYS1yZWFsLXMzY3JldA=="));
}

static void t_viva_basic_pads_each_remainder_as_the_old_builder(ctest_t *test) {
    CHECK(test, fill_viva_basic("a", "b", "accounts.example") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Basic YTpi"));
    CHECK(test, fill_viva_basic("ab", "c", "accounts.example") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Basic YWI6Yw=="));
    CHECK(test, fill_viva_basic("abc", "d", "accounts.example") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Basic YWJjOmQ="));
}

static void t_viva_basic_for_another_host_is_no_secret(ctest_t *test) {
    CHECK(test, fill_viva_basic("fake-client-7", "n0t-a-real-s3cret", "elsewhere.example") == CRED_NO_SECRET);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 0);
    CHECK(test, credfx_zero_after(g_filled.storage, 0, sizeof g_filled.storage));
}

static void write_bearer(uint8_t kind, const char *name) {
    start_writer();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_literal(&g_writer, view("Bearer "));
    cred_put_name(&g_writer, kind, view(name));
    cred_close(&g_writer);
}

static void write_rule(const char *name) {
    start_writer();
    cred_put_name(&g_writer, CRED_TAKEN, view(name));
}

static bool capture_into_taken(const char *rule, const char *body) {
    cred_captured captured;
    write_rule(rule);
    if (cred_capture(core_buf_str(&g_template), view(body), &captured) != CRED_OK || captured.count != 1) {
        return false;
    }
    if (captured.values[0].len >= sizeof g_taken_value) {
        return false;
    }
    memset(g_taken_value, 0, sizeof g_taken_value);
    memcpy(g_taken_value, captured.values[0].ptr, captured.values[0].len);
    return core_str_eq(captured.names[0], view(rule));
}

static void t_viva_token_is_captured_then_sent_as_bearer(ctest_t *test) {
    static const char body[] = "{\"access_token\":\"eyJ.fake-token_1\",\"expires_in\":3600,\"token_type\":\"Bearer\"}";
    credfx_secret secrets[] = {{"access_token", g_taken_value, "api.example", true}};
    credfx_store store = {secrets, 1, "api.example"};
    CHECK(test, capture_into_taken("access_token", body));
    CHECK_EQ_STR(test, g_taken_value, "eyJ.fake-token_1");
    write_bearer(CRED_TAKEN, "access_token");
    CHECK(test, written_whole());
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Bearer eyJ.fake-token_1"));
    store.host = "other.example";
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_NO_SECRET);
}

static void write_icash_signature(const char *nonce) {
    start_writer();
    cred_open(&g_writer, CRED_HEX_UPPER, 0);
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    cred_put_name(&g_writer, CRED_SECRET, view("ICASH_SECRET"));
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_literal(&g_writer, view(nonce));
    cred_put_name(&g_writer, CRED_SECRET, view("ICASH_WAREHOUSE"));
    cred_put_name(&g_writer, CRED_SECRET, view("ICASH_KEY"));
    close_times(3);
}

static cred_rc fill_icash(const char *secret, const char *nonce, const char *warehouse, const char *key) {
    credfx_secret secrets[] = {{"ICASH_SECRET", secret, "pos.example", false},
                               {"ICASH_WAREHOUSE", warehouse, "pos.example", false},
                               {"ICASH_KEY", key, "pos.example", false}};
    credfx_store store = {secrets, 3, "pos.example"};
    write_icash_signature(nonce);
    return credfx_fill(&g_filled, core_buf_str(&g_template), &store);
}

static void t_icash_signature_equals_icash_sign_vectors(ctest_t *test) {
    CHECK(test, fill_icash("s3cret", "1764964800", "4711", "k3y") == CRED_OK);
    CHECK(test, written_whole());
    CHECK(test, credfx_output_is(&g_filled, "AA8BF8891293D62535A8B39B3327EE7643E8CC60CEB0657F5F07D5EA8E72EE8A"));
    CHECK(test, fill_icash("inv3nted-icash-secret", "1764000123", "wh-42", "api-key-fake") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "7EEA50027B0E1AA63A7746DEE30534D23167883625889F1DDD6EA0C4D130AD96"));
}

static void t_icash_session_is_captured_then_sent_as_taken(ctest_t *test) {
    static const char body[] = "{\"status\":\"ok\",\"data\":{\"ses\":\"nested0\"},\"ses\":\"Ab12Cd34Ef\"}";
    credfx_secret secrets[] = {{"ses", g_taken_value, "pos.example", true}};
    credfx_store store = {secrets, 1, "pos.example"};
    CHECK(test, capture_into_taken("ses", body));
    CHECK_EQ_STR(test, g_taken_value, "Ab12Cd34Ef");
    start_writer();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_literal(&g_writer, view("ses="));
    cred_put_name(&g_writer, CRED_TAKEN, view("ses"));
    cred_close(&g_writer);
    CHECK(test, written_whole());
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "ses=Ab12Cd34Ef"));
}

static void t_d1_bearer_is_the_configured_token(ctest_t *test) {
    credfx_secret secrets[] = {{"D1_TOKEN", "fake-d1-token-0123456789", "db.example", false}};
    credfx_store store = {secrets, 1, "db.example"};
    write_bearer(CRED_SECRET, "D1_TOKEN");
    CHECK(test, written_whole());
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Bearer fake-d1-token-0123456789"));
    store.host = "api.example";
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_NO_SECRET);
}

static void write_manage_token(const char *uuid, bool table_order) {
    cred_open(&g_writer, CRED_JSON_STRING, 0);
    if (table_order) {
        cred_open(&g_writer, CRED_TRUNCATE, 18);
        cred_open(&g_writer, CRED_BASE64URL, 0);
    } else {
        cred_open(&g_writer, CRED_BASE64URL, 0);
        cred_open(&g_writer, CRED_TRUNCATE, 18);
    }
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    cred_open(&g_writer, CRED_HEX_DECODE, 0);
    cred_put_name(&g_writer, CRED_SECRET, view("D1_MANAGE_KEY"));
    cred_close(&g_writer);
    cred_put_literal(&g_writer, view(uuid));
    close_times(4);
}

static cred_rc fill_manage(const char *key, const char *uuid, bool table_order) {
    credfx_secret secrets[] = {{"D1_MANAGE_KEY", key, "db.example", false}};
    credfx_store store = {secrets, 1, "db.example"};
    start_writer();
    write_manage_token(uuid, table_order);
    return credfx_fill(&g_filled, core_buf_str(&g_template), &store);
}

static void t_d1_manage_token_with_truncate_inside_equals_d1wire(ctest_t *test) {
    CHECK(test, fill_manage(vector_key, vector_uuid, false) == CRED_OK);
    CHECK(test, written_whole());
    CHECK(test, credfx_output_is(&g_filled, "\"DtMWltMUzRDvkL4Eyy2s7RA7\""));
    CHECK(test, fill_manage(invented_key, manage_uuid, false) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "\"yvtiU1fh53LHMSp0F2FtnWfo\""));
}

static void t_d1_manage_token_as_the_table_writes_it_is_an_18_symbol_prefix(ctest_t *test) {
    CHECK(test, fill_manage(vector_key, vector_uuid, true) == CRED_OK);
    CHECK(test, written_whole());
    CHECK(test, credfx_output_is(&g_filled, "\"DtMWltMUzRDvkL4Eyy\""));
    CHECK(test, fill_manage(invented_key, manage_uuid, true) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "\"yvtiU1fh53LHMSp0F2\""));
}

static void t_d1_manage_token_sits_in_a_body_run(ctest_t *test) {
    credfx_secret secrets[] = {{"D1_MANAGE_KEY", vector_key, "db.example", false}};
    credfx_store store = {secrets, 1, "db.example"};
    start_writer();
    cred_put_literal(&g_writer, view("{\"params\":[\"x\","));
    write_manage_token(vector_uuid, false);
    cred_put_literal(&g_writer, view(",\"en\"]}"));
    CHECK(test, written_whole());
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "{\"params\":[\"x\",\"DtMWltMUzRDvkL4Eyy2s7RA7\",\"en\"]}"));
}

static void t_d1_manage_key_that_is_not_hex_is_malformed(ctest_t *test) {
    CHECK(test, fill_manage("zz112233445566778899aabbccddeeff00112233445566778899aabbccddeeff", vector_uuid, false) ==
                    CRED_MALFORMED);
    CHECK(test, fill_manage("0011223", vector_uuid, false) == CRED_MALFORMED);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 0);
    CHECK(test, credfx_zero_after(g_filled.storage, 0, sizeof g_filled.storage));
}

CTEST_SUITE("cred_forms", {"viva_basic_equals_the_old_builder_vectors", t_viva_basic_equals_the_old_builder_vectors},
            {"viva_basic_pads_each_remainder_as_the_old_builder", t_viva_basic_pads_each_remainder_as_the_old_builder},
            {"viva_basic_for_another_host_is_no_secret", t_viva_basic_for_another_host_is_no_secret},
            {"viva_token_is_captured_then_sent_as_bearer", t_viva_token_is_captured_then_sent_as_bearer},
            {"icash_signature_equals_icash_sign_vectors", t_icash_signature_equals_icash_sign_vectors},
            {"icash_session_is_captured_then_sent_as_taken", t_icash_session_is_captured_then_sent_as_taken},
            {"d1_bearer_is_the_configured_token", t_d1_bearer_is_the_configured_token},
            {"d1_manage_token_with_truncate_inside_equals_d1wire", t_d1_manage_token_with_truncate_inside_equals_d1wire},
            {"d1_manage_token_as_the_table_writes_it_is_an_18_symbol_prefix",
             t_d1_manage_token_as_the_table_writes_it_is_an_18_symbol_prefix},
            {"d1_manage_token_sits_in_a_body_run", t_d1_manage_token_sits_in_a_body_run},
            {"d1_manage_key_that_is_not_hex_is_malformed", t_d1_manage_key_that_is_not_hex_is_malformed})
