#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_kit.h"
#include "lib/fmt/cred/cred.h"

static const char cannot_read[] = "cannot read the credentials file";
static const char too_large[] = "the credentials file is larger than 16384 bytes";
static const char short_tail[] = " is shorter than the echo check's minimum; answers are not searched for it\n";

static char expected[1024];

static const char *short_line(const char *name) {
    core_buf_t built;
    if (!core_buf_init(&built, expected, sizeof expected)) {
        return "";
    }
    core_buf_put_str(&built, kit_view("the secret "));
    core_buf_put_str(&built, kit_view(name));
    core_buf_put_str(&built, kit_view(short_tail));
    return core_buf_cstr(&built);
}

static void t_a_file_is_loaded_and_its_values_are_views_into_the_store(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("# invented\nEXAMPLE_LOCAL=fake-local-value\nEXAMPLE_KEY=fake-key-value\n"
                                "EXAMPLE_KEY_HOSTS=api.example.com\n"), SECRETS_OK);
    CHECK(test, kit_is(kit_local("EXAMPLE_LOCAL"), "fake-local-value"));
    CHECK(test, kit_is(kit_for_host("EXAMPLE_KEY", "api.example.com"), "fake-key-value"));
    CHECK(test, kit_local("EXAMPLE_LOCAL").ptr >= kit_store()->bytes);
    CHECK(test, kit_local("EXAMPLE_LOCAL").ptr < kit_store()->bytes + CREDFILE_BYTES);
    CHECK_EQ_U64(test, core_buf_len(kit_why()), 0);
    CHECK(test, !core_buf_overflow(kit_why()));
}

static void t_an_unreadable_file_is_refused_with_the_credfile_text(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("EXAMPLE_KEY=fake\n"), SECRETS_OK);
    CHECK_EQ_I64(test, kit_load_named(kit_view("missing")), SECRETS_E_FILE);
    CHECK(test, kit_why_is(cannot_read) && kit_store_zero());
    CHECK_EQ_I64(test, kit_load_named(kit_view("a/b")), SECRETS_E_FILE);
    CHECK(test, kit_why_is(cannot_read) && kit_store_zero());
    CHECK_EQ_I64(test, kit_load_named(kit_view("")), SECRETS_E_FILE);
    CHECK(test, kit_why_is(cannot_read) && kit_store_zero());
}

static void t_a_file_over_16384_bytes_is_refused_and_one_of_16384_is_read(ctest_t *test) {
    char *room = kit_room();
    memset(room, '#', KIT_ROOM);
    memcpy(room, "EXAMPLE_KEY=fake-big-value\n", 27);
    CHECK_EQ_I64(test, kit_load_bytes(room, CREDFILE_BYTES), SECRETS_OK);
    CHECK(test, kit_is(kit_local("EXAMPLE_KEY"), "fake-big-value"));
    CHECK_EQ_I64(test, kit_load_bytes(room, CREDFILE_BYTES + 1u), SECRETS_E_FILE);
    CHECK(test, kit_why_is(too_large) && kit_store_zero());
}

static void t_a_refused_file_gives_the_credfile_text_and_holds_nothing(ctest_t *test) {
    static const char *const rows[][2] = {
        {"A=fake-a-1\nB=fake-b-1\r\n", "the credentials file is invalid at line 2: the line holds a carriage return; lines "
                                       "end with LF alone"},
        {"A=fake-a-1\nA=fake-a-2\n", "the credentials file is invalid at line 2: the key A is given twice"},
        {"A=fake-a-1\nE=\n", "the credentials file is invalid at line 2: the value of E is empty"},
        {"A=fake-a-1\nB_HOSTS=b.example\n", "the credentials file is invalid at line 2: B_HOSTS binds a name that is not a "
                                            "secret of the file"},
        {"A=fake-a-1\nA_HOSTS=fake-a.example,fake-a.example\n", "the credentials file is invalid at line 2: A_HOSTS names "
                                                                 "a host twice"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_I64(test, kit_load(rows[index][0]), SECRETS_E_FILE);
        CHECK(test, kit_why_is(rows[index][1]));
        CHECK(test, kit_why_hides("fake") && kit_store_zero());
    }
}

static void t_bad_arguments_are_refused_and_still_forget_the_store(ctest_t *test) {
    static const ports_kfs_ops_t no_read;
    ports_kfs_t blind = {&no_read, NULL};
    ports_kfs_t none = {NULL, NULL};
    core_str_t name = kit_view(kit_file_name);
    CHECK_EQ_I64(test, secrets_load(NULL, kit_dir(), name, kit_why()), SECRETS_E_ARG);
    CHECK_EQ_I64(test, kit_load("EXAMPLE_KEY=fake-arg-value\n"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_load(kit_store(), kit_dir(), name, NULL), SECRETS_E_ARG);
    CHECK(test, kit_store_zero());
    CHECK_EQ_I64(test, kit_load("EXAMPLE_KEY=fake-arg-value\n"), SECRETS_OK);
    CHECK_EQ_I64(test, secrets_load(kit_store(), none, name, kit_why()), SECRETS_E_ARG);
    CHECK(test, kit_store_zero());
    CHECK_EQ_I64(test, secrets_load(kit_store(), blind, name, kit_why()), SECRETS_E_ARG);
    CHECK_EQ_I64(test, secrets_load(kit_store(), kit_dir(), (core_str_t){NULL, 3}, kit_why()), SECRETS_E_ARG);
    CHECK(test, kit_store_zero() && core_buf_len(kit_why()) == 0);
}

static void t_short_secret_loads_and_is_named(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("EXAMPLE_WAREHOUSE=4711\nEXAMPLE_WAREHOUSE_HOSTS=pos.example.com\n"), SECRETS_OK);
    CHECK(test, kit_is(kit_for_host("EXAMPLE_WAREHOUSE", "pos.example.com"), "4711"));
    CHECK(test, kit_why_is(short_line("EXAMPLE_WAREHOUSE")));
    CHECK(test, kit_why_hides("4711") && kit_why_hides("4") && kit_why_hides("7"));
    CHECK(test, kit_why_printable());
}

static secrets_rc load_one(const char *value) {
    char *room = kit_room();
    size_t len = strlen(value);
    memcpy(room, "S=", 2);
    memcpy(room + 2, value, len);
    memcpy(room + 2 + len, "\nS_HOSTS=s.example\n", 19);
    return kit_load_bytes(room, len + 21u);
}

static bool named_at(size_t len, char byte) {
    char value[CRED_ECHO_DIGITS_MIN + 1] = {0};
    memset(value, byte, len);
    return load_one(value) == SECRETS_OK && kit_why_is(short_line("S"));
}

static bool quiet_at(size_t len, char byte) {
    char value[CRED_ECHO_DIGITS_MIN + 1] = {0};
    memset(value, byte, len);
    return load_one(value) == SECRETS_OK && core_buf_len(kit_why()) == 0;
}

static void t_short_means_below_the_echo_minimum_of_its_alphabet(ctest_t *test) {
    CHECK(test, named_at(CRED_ECHO_MIN - 1u, 'x') && quiet_at(CRED_ECHO_MIN, 'x'));
    CHECK(test, named_at(CRED_ECHO_HEX_MIN - 1u, 'f') && quiet_at(CRED_ECHO_HEX_MIN, 'f'));
    CHECK(test, named_at(CRED_ECHO_HEX_MIN - 1u, 'B') && quiet_at(CRED_ECHO_HEX_MIN, 'B'));
    CHECK(test, named_at(CRED_ECHO_DIGITS_MIN - 1u, '7') && quiet_at(CRED_ECHO_DIGITS_MIN, '7'));
    CHECK(test, named_at(1, 'x'));
    CHECK_EQ_I64(test, load_one("123456789a"), SECRETS_OK);
    CHECK_EQ_U64(test, core_buf_len(kit_why()), 0);
    CHECK_EQ_I64(test, load_one("12345678g"), SECRETS_OK);
    CHECK_EQ_U64(test, core_buf_len(kit_why()), 0);
}

static void t_a_value_never_sent_is_not_named_however_short(ctest_t *test) {
    CHECK_EQ_I64(test, kit_load("ACCESS_MODE=log\nEXAMPLE_REGISTERS=1\nA=12\nA_HOSTS=a.example\n"), SECRETS_OK);
    CHECK(test, kit_why_is(short_line("A")));
}

static void t_each_short_secret_gets_one_line_in_file_order(ctest_t *test) {
    static char both[2 * sizeof expected];
    CHECK_EQ_I64(test, kit_load("B_HOSTS=b.example\nA=fake\nB=4711\nA_HOSTS=a.example\nC=long-enough\n"
                                "C_HOSTS=c.example\n"), SECRETS_OK);
    strcpy(both, short_line("A"));
    strcat(both, short_line("B"));
    CHECK(test, kit_why_is(both));
}

static void t_a_short_why_overflows_and_the_file_stays_loaded(ctest_t *test) {
    CHECK(test, kit_write("A=fake\nA_HOSTS=a.example\n", 25));
    CHECK(test, kit_reset_why(40));
    CHECK_EQ_I64(test, secrets_load(kit_store(), kit_dir(), kit_view(kit_file_name), kit_why()), SECRETS_OK);
    CHECK(test, core_buf_overflow(kit_why()) && core_buf_len(kit_why()) == 0);
    CHECK(test, kit_is(kit_for_host("A", "a.example"), "fake"));
}

static const char *const club_sent[] = {"VIVA_MERCHANT_ID", "VIVA_API_KEY",  "VIVA_ACCOUNT_CLIENT_ID",
                                        "VIVA_ACCOUNT_CLIENT_SECRET", "ICASH_KEY", "ICASH_SECRET",
                                        "ICASH_WAREHOUSE", "ICASH_USER", "D1_TOKEN", "D1_MANAGE_KEY", "D1_ACCOUNT",
                                        "D1_DATABASE"};

static const char *const club_kept[] = {
    "ACCESS_ISSUER",        "ACCESS_AUDIENCE",      "ACCESS_READER_CLIENT_ID", "ACCESS_MODE",     "VIVA_TILL_TERMINALS",
    "VIVA_SALES_FROM",      "ICASH_BAR_REGISTERS",  "ICASH_DOOR_REGISTERS",    "ICASH_CARD_PAY_TYPES",
    "ICASH_CASH_PAY_TYPES", "ICASH_TIP_ITEMS",      "ICASH_RECEIPTS_FROM",     "D1_BRAND_1", "D1_BRAND_2", "D1_BRAND_3",
    "D1_BRAND_4",           "D1_BRAND_5",           "D1_BRAND_6",              "D1_BRAND_7", "D1_BRAND_8"};

static void put_line(core_buf_t *built, const char *key, const char *tail) {
    core_buf_put_str(built, kit_view(key));
    core_buf_put_str(built, kit_view(tail));
}

static size_t club_file(size_t extra) {
    core_buf_t built;
    if (!core_buf_init(&built, kit_room(), KIT_ROOM)) {
        return 0;
    }
    for (size_t index = 0; index < sizeof club_sent / sizeof club_sent[0]; index++) {
        put_line(&built, club_sent[index], "=fake-club-value-0123\n");
        put_line(&built, club_sent[index], "_HOSTS=api.example.com\n");
    }
    for (size_t index = 0; index < sizeof club_kept / sizeof club_kept[0]; index++) {
        put_line(&built, club_kept[index], "=fake-club-kept\n");
    }
    for (size_t index = 0; index < extra; index++) {
        core_buf_put_str(&built, kit_view("EXTRA_"));
        core_buf_put_u64(&built, index);
        core_buf_put_str(&built, kit_view("=fake-extra\n"));
    }
    return core_buf_overflow(&built) ? 0 : core_buf_len(&built);
}

static void t_the_club_file_holds_44_keys_with_4_to_spare(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof club_sent / sizeof club_sent[0] + sizeof club_kept / sizeof club_kept[0], 32);
    CHECK_EQ_I64(test, kit_load_bytes(kit_room(), club_file(0)), SECRETS_OK);
    CHECK_EQ_U64(test, kit_store()->index.count, 44);
    CHECK(test, kit_is(kit_for_host("D1_DATABASE", "api.example.com"), "fake-club-value-0123"));
    CHECK(test, kit_is(kit_local("ACCESS_MODE"), "fake-club-kept"));
    CHECK_EQ_I64(test, kit_load_bytes(kit_room(), club_file(4)), SECRETS_OK);
    CHECK_EQ_U64(test, kit_store()->index.count, SECRETS_KEYS);
    CHECK_EQ_I64(test, kit_load_bytes(kit_room(), club_file(5)), SECRETS_E_FILE);
    CHECK(test, kit_why_is("the credentials file is invalid at line 49: it has more than 48 keys"));
}

static void t_the_store_size_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(secrets), 52352);
    CHECK_EQ_U64(test, sizeof(secrets_slot), 4422);
    CHECK_EQ_U64(test, sizeof(credfile), 592);
}

CTEST_SUITE("secrets_load",
            {"a_file_is_loaded_and_its_values_are_views_into_the_store",
             t_a_file_is_loaded_and_its_values_are_views_into_the_store},
            {"an_unreadable_file_is_refused_with_the_credfile_text", t_an_unreadable_file_is_refused_with_the_credfile_text},
            {"a_file_over_16384_bytes_is_refused_and_one_of_16384_is_read",
             t_a_file_over_16384_bytes_is_refused_and_one_of_16384_is_read},
            {"a_refused_file_gives_the_credfile_text_and_holds_nothing",
             t_a_refused_file_gives_the_credfile_text_and_holds_nothing},
            {"bad_arguments_are_refused_and_still_forget_the_store", t_bad_arguments_are_refused_and_still_forget_the_store},
            {"short_secret_loads_and_is_named", t_short_secret_loads_and_is_named},
            {"short_means_below_the_echo_minimum_of_its_alphabet", t_short_means_below_the_echo_minimum_of_its_alphabet},
            {"a_value_never_sent_is_not_named_however_short", t_a_value_never_sent_is_not_named_however_short},
            {"each_short_secret_gets_one_line_in_file_order", t_each_short_secret_gets_one_line_in_file_order},
            {"a_short_why_overflows_and_the_file_stays_loaded",
             t_a_short_why_overflows_and_the_file_stays_loaded},
            {"the_club_file_holds_44_keys_with_4_to_spare", t_the_club_file_holds_44_keys_with_4_to_spare},
            {"the_store_size_is_pinned", t_the_store_size_is_pinned})
