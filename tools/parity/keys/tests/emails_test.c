#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/keys/emails.h"
#include "tools/parity/keys/tests/keyfx.h"

static keyfx_row_t g_rows[KEYFX_ROWS_MAX];

static bool token_carries(const keyfx_row_t *row, core_str_t email) {
    core_str_t claim = keyfx_claim(row, "email");
    return row != NULL && claim.ptr != NULL && core_str_eq(claim, email);
}

static void t_every_fixture_email_has_a_token(ctest_t *test) {
    core_str_t rest = keyfx_file(parity_emails, parity_emails_len);
    core_str_t line;
    core_str_t name;
    core_str_t email;
    size_t count = keyfx_rows(g_rows, KEYFX_ROWS_MAX);
    size_t listed = 0;
    while (keyfx_next_line(&rest, &line)) {
        CHECK(test, core_str_split_once(line, (core_str_t){" ", 1}, &name, &email));
        CHECK(test, token_carries(keyfx_row_by_name(g_rows, count, name), email));
        listed++;
    }
    CHECK_EQ_U64(test, listed, 23u);
}

static void t_callers_one_to_sixteen_are_listed(ctest_t *test) {
    char name[16];
    char email[32];
    size_t count = keyfx_rows(g_rows, KEYFX_ROWS_MAX);
    for (unsigned number = 1; number <= 16u; number++) {
        size_t name_length = (size_t)snprintf(name, sizeof name, "caller%02u", number);
        size_t email_length = (size_t)snprintf(email, sizeof email, "caller%02u@example.org", number);
        const keyfx_row_t *row = keyfx_row_by_name(g_rows, count, (core_str_t){name, name_length});
        CHECK(test, token_carries(row, (core_str_t){email, email_length}));
    }
}

static void t_the_longest_emails_have_the_lengths_the_cases_need(ctest_t *test) {
    static const struct {
        const char *name;
        size_t length;
    } wanted[] = {{"email_254", 254u}, {"email_255", 255u}, {"reader_54", 54u}, {"reader_55", 55u}};
    size_t count = keyfx_rows(g_rows, KEYFX_ROWS_MAX);
    for (size_t index = 0; index < sizeof wanted / sizeof wanted[0]; index++) {
        core_str_t claim = keyfx_claim(keyfx_row(g_rows, count, wanted[index].name), "email");
        CHECK(test, claim.ptr != NULL);
        CHECK_EQ_U64(test, claim.len, wanted[index].length);
    }
}

CTEST_SUITE("keys_emails", {"every_fixture_email_has_a_token", t_every_fixture_email_has_a_token},
            {"callers_one_to_sixteen_are_listed", t_callers_one_to_sixteen_are_listed},
            {"the_longest_emails_have_the_lengths_the_cases_need", t_the_longest_emails_have_the_lengths_the_cases_need})
