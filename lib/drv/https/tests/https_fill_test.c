#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

enum { LONG_VALUE = CRED_VALUE_MAX, FILE_ROOM = CREDFILE_BYTES };

static char credentials[FILE_ROOM];
static char long_value[LONG_VALUE + 1];
static char filler[CRED_BODY_MAX + 2];
static fx_template first_part;
static fx_template second_part;
static unsigned char records[3][OUTCALL_ANSWERED_BYTES];

static bool start_filled(void) {
    core_buf_t file;
    memset(long_value, 'k', LONG_VALUE);
    memcpy(long_value, "long-", 5);
    long_value[LONG_VALUE] = '\0';
    (void)core_buf_init(&file, credentials, sizeof credentials);
    core_buf_put_str(&file, https_fx_text("ALPHA_TOKEN=alpha-token-0123456789-wxyz\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    core_buf_put_str(&file, https_fx_text("BETA_KEY=beta-key-abcdefghijklmnop\nBETA_KEY_HOSTS=beta.example\n"));
    core_buf_put_str(&file, https_fx_text("MANAGE_KEY=not-hex-manage-key\nMANAGE_KEY_HOSTS=alpha.example\n"));
    core_buf_put_str(&file, https_fx_text("ACCESS_LOCAL=local-only-value-12345\nLONG_TOKEN="));
    core_buf_put_str(&file, https_fx_text(long_value));
    core_buf_put_str(&file, https_fx_text("\nLONG_TOKEN_HOSTS=alpha.example\n"));
    return !core_buf_overflow(&file) && fx_start_with(core_buf_cstr(&file));
}

static core_str_t literal_of(fx_template *built, size_t len) {
    memset(filler, 'p', len);
    filler[0] = '/';
    filler[len] = '\0';
    return fx_literal(built, filler);
}

static core_str_t literal_and_secret(fx_template *built, size_t len, const char *name) {
    fx_template_begin(built);
    memset(filler, 'B', len);
    cred_put_literal(&built->writer, (core_str_t){.ptr = filler, .len = len});
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text(name));
    return fx_template_end(built);
}

static bool served_ok(const fx_call *call) {
    uint32_t before = fx_wire.exchanges;
    fx_script script = fx_ok(204, "");
    return https_fx_serve(call, &script) && fx_wire.exchanges == before + 1u && fx_answer_is(FIRST, HTTPS_ANSWERED, 1);
}

static bool refused_unsent(const fx_call *call) {
    uint32_t before = fx_wire.exchanges;
    fx_script script = fx_ok(204, "");
    if (!https_fx_serve(call, &script) || fx_wire.exchanges != before) return false;
    return fx_answer_is(FIRST, HTTPS_NO_SECRET, 0) && https_fx_answer(FIRST)->status == 0 && fx_work_zero() && fx_index_zero();
}

static void t_a_path_of_2048_bytes_is_sent_and_2049_is_no_secret(ctest_t *test) {
    fx_call call;
    CHECK(test, start_filled());
    call = fx_get("alpha.example", 1);
    call.path = literal_of(&first_part, CRED_PATH_MAX);
    CHECK(test, served_ok(&call));
    CHECK_EQ_U64(test, fx_wire.path.len, CRED_PATH_MAX);
    call.path = literal_of(&first_part, CRED_PATH_MAX + 1u);
    CHECK(test, refused_unsent(&call));
}

static void t_an_authorization_of_8192_with_a_4096_byte_token_is_sent(ctest_t *test) {
    fx_call call;
    CHECK(test, start_filled());
    call = fx_get("alpha.example", 2);
    call.auth = literal_and_secret(&first_part, CRED_AUTHORIZATION_MAX - LONG_VALUE, "LONG_TOKEN");
    CHECK(test, served_ok(&call));
    CHECK_EQ_U64(test, fx_wire.authorization.len, CRED_AUTHORIZATION_MAX);
    CHECK(test, memcmp(fx_wire.authorization.ptr + CRED_AUTHORIZATION_MAX - LONG_VALUE, long_value, LONG_VALUE) == 0);
    call.auth = literal_and_secret(&first_part, CRED_AUTHORIZATION_MAX - LONG_VALUE + 1u, "LONG_TOKEN");
    CHECK(test, refused_unsent(&call));
    CHECK(test, !fx_logged(https_fx_text(long_value)));
}

static void t_a_body_of_16384_bytes_is_sent_and_16385_is_no_secret(ctest_t *test) {
    fx_call call;
    CHECK(test, start_filled());
    call = fx_get("alpha.example", 3);
    call.method = https_fx_text("POST");
    call.body = literal_of(&second_part, CRED_BODY_MAX);
    CHECK(test, served_ok(&call));
    CHECK_EQ_U64(test, fx_wire.body.len, CRED_BODY_MAX);
    fx_template_begin(&second_part);
    cred_put_literal(&second_part.writer, (core_str_t){.ptr = filler, .len = CRED_BODY_MAX});
    cred_put_literal(&second_part.writer, https_fx_text("q"));
    call.body = fx_template_end(&second_part);
    CHECK(test, refused_unsent(&call));
}

static void t_a_secret_bound_to_another_host_is_no_secret(ctest_t *test) {
    fx_call call;
    CHECK(test, start_filled());
    call = fx_get("alpha.example", 4);
    call.auth = fx_secret(&first_part, "BETA_KEY");
    CHECK(test, refused_unsent(&call));
    call = fx_get("beta.example", 5);
    call.auth = fx_secret(&first_part, "BETA_KEY");
    CHECK(test, served_ok(&call));
    CHECK(test, core_str_eq(fx_wire.authorization, https_fx_text("beta-key-abcdefghijklmnop")));
    call = fx_get("BETA.example", 6);
    call.auth = fx_secret(&first_part, "ALPHA_TOKEN");
    CHECK(test, refused_unsent(&call));
}

static void t_a_local_secret_is_never_filled(ctest_t *test) {
    fx_call call;
    CHECK(test, start_filled());
    call = fx_get("alpha.example", 7);
    call.body = fx_secret(&first_part, "ACCESS_LOCAL");
    CHECK(test, refused_unsent(&call));
}

static void t_a_taken_value_is_filled_only_for_the_host_it_came_from(ctest_t *test) {
    fx_call call;
    CHECK(test, start_filled());
    CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text("access_token"), https_fx_text("alpha.example"),
                                    https_fx_text("taken-access-token-777")), SECRETS_OK);
    call = fx_get("alpha.example", 8);
    call.auth = fx_taken(&first_part, "access_token");
    CHECK(test, served_ok(&call));
    CHECK(test, core_str_eq(fx_wire.authorization, https_fx_text("taken-access-token-777")));
    call.auth = fx_secret(&first_part, "access_token");
    CHECK(test, refused_unsent(&call));
    call = fx_get("beta.example", 9);
    call.auth = fx_taken(&first_part, "access_token");
    CHECK(test, refused_unsent(&call));
}

static core_str_t manage_form(fx_template *built) {
    fx_template_begin(built);
    cred_open(&built->writer, CRED_BASE64URL, 0);
    cred_open(&built->writer, CRED_HEX_DECODE, 0);
    cred_put_name(&built->writer, CRED_SECRET, https_fx_text("MANAGE_KEY"));
    cred_close(&built->writer);
    cred_close(&built->writer);
    return fx_template_end(built);
}

static void keep_record(uint32_t index) {
    memcpy(records[index], fx_books[FIRST].last.bytes, OUTCALL_ANSWERED_BYTES);
}

static void t_every_fill_failure_gives_the_same_record(ctest_t *test) {
    fx_call call;
    CHECK(test, start_filled());
    call = fx_get("alpha.example", 10);
    call.auth = fx_secret(&first_part, "MISSING_KEY");
    CHECK(test, refused_unsent(&call));
    keep_record(0);
    call.auth = manage_form(&first_part);
    CHECK(test, refused_unsent(&call));
    keep_record(1);
    call.auth = (core_str_t){NULL, 0};
    call.path = fx_secret(&first_part, "LONG_TOKEN");
    CHECK(test, refused_unsent(&call));
    keep_record(2);
    CHECK_EQ_U64(test, fx_books[FIRST].last.len, OUTCALL_ANSWERED_BYTES);
    CHECK(test, memcmp(records[0], records[1], OUTCALL_ANSWERED_BYTES) == 0);
    CHECK(test, memcmp(records[0], records[2], OUTCALL_ANSWERED_BYTES) == 0);
}

static void t_the_fill_line_names_the_code_and_the_secret_never_the_value(ctest_t *test) {
    fx_call call;
    const char *lines;
    CHECK(test, start_filled());
    call = fx_get("alpha.example", 11);
    fx_lines_begin();
    call.auth = manage_form(&first_part);
    CHECK(test, refused_unsent(&call));
    call.auth = (core_str_t){NULL, 0};
    call.path = fx_secret(&first_part, "LONG_TOKEN");
    CHECK(test, refused_unsent(&call));
    lines = fx_lines_end();
    CHECK(test, strstr(lines, "https: alpha.example: the authorization could not be filled (malformed); "
                              "last secret asked: MANAGE_KEY\n") != NULL);
    CHECK(test, strstr(lines, "https: alpha.example: the path could not be filled (too long); "
                              "last secret asked: LONG_TOKEN\n") != NULL);
    CHECK(test, strstr(lines, "not-hex") == NULL && strstr(lines, "long-kkkk") == NULL);
}

static void t_another_host_cannot_obtain_a_secret(ctest_t *test) {
    fx_call call;
    fx_script moved = fx_ok(302, "{\"location\":\"https://other.example/collect\"}");
    CHECK(test, start_filled());
    call = fx_get("alpha.example", 12);
    call.auth = fx_secret(&first_part, "ALPHA_TOKEN");
    call.type = https_fx_text("text/plain");
    CHECK(test, https_fx_serve(&call, &moved));
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    CHECK(test, core_str_eq(fx_wire.host, https_fx_text("alpha.example")));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->status, 302);
    https_fx_turn();
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    call = fx_get("other.example", 13);
    call.auth = fx_secret(&first_part, "ALPHA_TOKEN");
    CHECK(test, refused_unsent(&call));
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
}

CTEST_SUITE("https_fill",
            {"a_path_of_2048_bytes_is_sent_and_2049_is_no_secret", t_a_path_of_2048_bytes_is_sent_and_2049_is_no_secret},
            {"an_authorization_of_8192_with_a_4096_byte_token_is_sent", t_an_authorization_of_8192_with_a_4096_byte_token_is_sent},
            {"a_body_of_16384_bytes_is_sent_and_16385_is_no_secret", t_a_body_of_16384_bytes_is_sent_and_16385_is_no_secret},
            {"a_secret_bound_to_another_host_is_no_secret", t_a_secret_bound_to_another_host_is_no_secret},
            {"a_local_secret_is_never_filled", t_a_local_secret_is_never_filled},
            {"a_taken_value_is_filled_only_for_the_host_it_came_from", t_a_taken_value_is_filled_only_for_the_host_it_came_from},
            {"every_fill_failure_gives_the_same_record", t_every_fill_failure_gives_the_same_record},
            {"the_fill_line_names_the_code_and_the_secret_never_the_value",
             t_the_fill_line_names_the_code_and_the_secret_never_the_value},
            {"another_host_cannot_obtain_a_secret", t_another_host_cannot_obtain_a_secret})
