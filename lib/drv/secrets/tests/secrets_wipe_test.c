#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_kit.h"

static const char first_file[] = "ALPHA_KEY=fake-wipe-alpha-11\n"
                                 "ALPHA_KEY_HOSTS=api.example.com\n"
                                 "BETA_LOCAL=fake-wipe-beta-22\n"
                                 "GAMMA_PIN=4711\n"
                                 "GAMMA_PIN_HOSTS=pos.example.com\n";

static const char *const first_values[] = {"fake-wipe-alpha-11", "fake-wipe-beta-22", "4711"};

static const char second_file[] = "DELTA_KEY=fake-wipe-delta-33\nDELTA_KEY_HOSTS=api.example.com\n";

enum { FIRST_COUNT = sizeof first_values / sizeof first_values[0] };

static bool no_first_value_held(void) {
    for (size_t index = 0; index < FIRST_COUNT; index++) {
        if (kit_store_holds(first_values[index])) {
            return false;
        }
    }
    return true;
}

static bool no_first_value_in_why(void) {
    for (size_t index = 0; index < FIRST_COUNT; index++) {
        if (!kit_why_hides(first_values[index])) {
            return false;
        }
    }
    return kit_why_printable();
}

static bool first_file_loaded_with_a_session(void) {
    return kit_load(first_file) == SECRETS_OK && secrets_kit_take("data.session_id", "pos.example.com", "fake-wipe-session-44") ==
                                                     SECRETS_OK && kit_store_holds("fake-wipe-session-44");
}

static void t_nothing_is_given_before_a_load_or_after_a_forget(ctest_t *test) {
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com")) && kit_empty(kit_local("BETA_LOCAL")));
    CHECK(test, first_file_loaded_with_a_session());
    secrets_forget(kit_store());
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com")) && kit_empty(kit_local("BETA_LOCAL")));
    CHECK(test, kit_empty(kit_taken("data.session_id", "pos.example.com")));
    secrets_forget(NULL);
}

static void t_a_failed_load_leaves_no_secret_in_the_store(ctest_t *test) {
    CHECK(test, first_file_loaded_with_a_session());
    CHECK(test, kit_store_holds("fake-wipe-alpha-11"));
    CHECK_EQ_I64(test, kit_load_named(kit_view("missing")), SECRETS_E_FILE);
    CHECK(test, kit_store_zero() && no_first_value_held() && !kit_store_holds("fake-wipe-session-44"));
    CHECK(test, no_first_value_in_why());
}

static void t_a_refused_file_leaves_no_secret_in_the_store(ctest_t *test) {
    char *room = kit_room();
    size_t len = strlen(first_file);
    memcpy(room, first_file, len);
    memcpy(room + len, "lower=fake-wipe-tail-55\n", 24);
    CHECK(test, first_file_loaded_with_a_session());
    CHECK_EQ_I64(test, kit_load_bytes(room, len + 24u), SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 6: the line is not KEY=VALUE with KEY of A-Z, 0-9 "
                           "and _ starting with a letter"));
    CHECK(test, kit_store_zero() && no_first_value_held() && !kit_store_holds("fake-wipe-tail-55"));
    CHECK(test, no_first_value_in_why() && kit_why_hides("fake-wipe-tail-55"));
}

static void t_a_too_large_file_leaves_no_secret_in_the_store(ctest_t *test) {
    char *room = kit_room();
    memset(room, '#', KIT_ROOM);
    memcpy(room, first_file, strlen(first_file));
    CHECK(test, first_file_loaded_with_a_session());
    CHECK_EQ_I64(test, kit_load_bytes(room, CREDFILE_BYTES + 1u), SECRETS_E_FILE);
    CHECK(test, kit_store_zero() && no_first_value_in_why());
}

static void t_a_reload_leaves_no_secret_of_the_first_file(ctest_t *test) {
    CHECK(test, first_file_loaded_with_a_session());
    CHECK_EQ_I64(test, kit_load(second_file), SECRETS_OK);
    CHECK(test, no_first_value_held() && !kit_store_holds("fake-wipe-session-44"));
    CHECK(test, !kit_store_holds("ALPHA_KEY") && !kit_store_holds("pos.example.com"));
    CHECK(test, kit_is(kit_for_host("DELTA_KEY", "api.example.com"), "fake-wipe-delta-33"));
    CHECK(test, kit_empty(kit_for_host("ALPHA_KEY", "api.example.com")));
    CHECK(test, kit_empty(kit_taken("data.session_id", "pos.example.com")));
}

static void t_forget_at_shutdown_leaves_the_whole_store_zero(ctest_t *test) {
    CHECK(test, first_file_loaded_with_a_session());
    CHECK_EQ_I64(test, secrets_kit_take("access_token", "api.example.com", "fake-wipe-token-66"), SECRETS_OK);
    secrets_forget(kit_store());
    CHECK(test, kit_store_zero() && no_first_value_held());
    CHECK(test, !kit_store_holds("fake-wipe-session-44") && !kit_store_holds("fake-wipe-token-66"));
}

static void t_replacing_a_taken_value_zeroes_the_old_bytes(ctest_t *test) {
    const secrets_slot *slot = &kit_store()->slots[0];
    static const unsigned char zero[SECRETS_VALUE_MAX];
    CHECK(test, first_file_loaded_with_a_session());
    CHECK_EQ_I64(test, secrets_kit_take("data.session_id", "pos.example.com", "fake-new-77"), SECRETS_OK);
    CHECK(test, !kit_store_holds("fake-wipe-session-44") && !kit_store_holds("session-44"));
    CHECK(test, kit_is(kit_taken("data.session_id", "pos.example.com"), "fake-new-77"));
    CHECK_EQ_U64(test, slot->value_len, 11);
    CHECK_EQ_MEM(test, slot->value + 11, SECRETS_VALUE_MAX - 11u, zero, SECRETS_VALUE_MAX - 11u);
}

static void t_a_load_forgets_every_taken_value(ctest_t *test) {
    CHECK(test, first_file_loaded_with_a_session());
    CHECK_EQ_I64(test, kit_load(first_file), SECRETS_OK);
    CHECK(test, kit_empty(kit_taken("data.session_id", "pos.example.com")));
    CHECK(test, !kit_store_holds("fake-wipe-session-44"));
    CHECK(test, kit_is(kit_local("BETA_LOCAL"), "fake-wipe-beta-22"));
}

static void t_the_store_past_the_file_is_zero_after_a_load(ctest_t *test) {
    static const unsigned char zero[CREDFILE_BYTES];
    size_t len = strlen(second_file);
    CHECK(test, first_file_loaded_with_a_session());
    CHECK_EQ_I64(test, kit_load(second_file), SECRETS_OK);
    CHECK_EQ_MEM(test, kit_store()->bytes, len, second_file, len);
    CHECK_EQ_MEM(test, kit_store()->bytes + len, CREDFILE_BYTES - len, zero, CREDFILE_BYTES - len);
    for (size_t index = 0; index < SECRETS_TAKEN; index++) {
        const secrets_slot *slot = &kit_store()->slots[index];
        CHECK_EQ_MEM(test, slot, sizeof *slot, zero, sizeof *slot);
    }
}

static void t_no_returned_text_holds_a_value(ctest_t *test) {
    static const char *const refused[] = {
        "ALPHA_KEY=fake-text-a1\nALPHA_KEY=fake-text-a2\n", "ALPHA_KEY=fake-text-a1\nB=fake-text-b1\r\n",
        "ALPHA_KEY=fake-text-a1\nfake-text-line\n",         "ALPHA_KEY=fake-text-a1\nALPHA_KEY_HOSTS=fake-text.example,\n",
        "ALPHA_KEY_HOSTS=Fake-Text.example\nALPHA_KEY=fake-text-a1\n", "fake_text=fake-text-a1\n",
    };
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_I64(test, kit_load(refused[index]), SECRETS_E_FILE);
        CHECK(test, kit_why_hides("fake-text") && kit_why_hides("Fake-Text") && kit_why_printable());
        CHECK(test, kit_store_zero());
    }
    CHECK_EQ_I64(test, kit_load("A=fake-tx\nA_HOSTS=a.example\nB=1234\nB_HOSTS=b.example\n"), SECRETS_OK);
    CHECK(test, kit_why_hides("fake-tx") && kit_why_hides("1234") && kit_why_hides("123"));
}

CTEST_SUITE("secrets_wipe",
            {"nothing_is_given_before_a_load_or_after_a_forget", t_nothing_is_given_before_a_load_or_after_a_forget},
            {"a_failed_load_leaves_no_secret_in_the_store", t_a_failed_load_leaves_no_secret_in_the_store},
            {"a_refused_file_leaves_no_secret_in_the_store", t_a_refused_file_leaves_no_secret_in_the_store},
            {"a_too_large_file_leaves_no_secret_in_the_store", t_a_too_large_file_leaves_no_secret_in_the_store},
            {"a_reload_leaves_no_secret_of_the_first_file", t_a_reload_leaves_no_secret_of_the_first_file},
            {"forget_at_shutdown_leaves_the_whole_store_zero", t_forget_at_shutdown_leaves_the_whole_store_zero},
            {"replacing_a_taken_value_zeroes_the_old_bytes", t_replacing_a_taken_value_zeroes_the_old_bytes},
            {"a_load_forgets_every_taken_value", t_a_load_forgets_every_taken_value},
            {"the_store_past_the_file_is_zero_after_a_load", t_the_store_past_the_file_is_zero_after_a_load},
            {"no_returned_text_holds_a_value", t_no_returned_text_holds_a_value})
