#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/caller/caller.h"
#include "lib/view/caller/tests/kit.h"

enum { NAME_ROOM = 80, SMALL_ROOM = 5, NAME_MOST = 64 };

static bool named(const char *email, bool reader, char *storage, size_t capacity) {
    core_buf_t name;
    if (!core_buf_init(&name, storage, capacity)) return false;
    return caller_name(caller_kit_text(email), reader, &name);
}

static void t_name_is_the_local_part(ctest_t *test) {
    char storage[NAME_ROOM];
    CHECK(test, named("Ada.Lovelace@club.example", false, storage, sizeof storage));
    CHECK_EQ_STR(test, storage, "Ada.Lovelace");
}

static void t_name_ends_at_the_last_at_sign(ctest_t *test) {
    char storage[NAME_ROOM];
    CHECK(test, named("odd@name@club.example", false, storage, sizeof storage));
    CHECK_EQ_STR(test, storage, "odd@name");
}

static void t_name_without_at_sign_is_the_whole_email(ctest_t *test) {
    char storage[NAME_ROOM];
    CHECK(test, named("plain", false, storage, sizeof storage));
    CHECK_EQ_STR(test, storage, "plain");
    CHECK(test, named("", false, storage, sizeof storage));
    CHECK_EQ_STR(test, storage, "");
    CHECK(test, named("@club.example", false, storage, sizeof storage));
    CHECK_EQ_STR(test, storage, "");
}

static void t_reader_is_named_invoice_reader(ctest_t *test) {
    char storage[NAME_ROOM];
    CHECK(test, named(kit_service_email, true, storage, sizeof storage));
    CHECK_EQ_STR(test, storage, "Invoice reader");
    CHECK(test, named(NULL, true, storage, sizeof storage));
    CHECK_EQ_STR(test, storage, "Invoice reader");
}

static void t_name_of_64_bytes_fits_and_65_does_not(ctest_t *test) {
    char email[NAME_MOST + 32];
    char storage[NAME_ROOM];
    memset(email, 'n', NAME_MOST);
    memcpy(email + NAME_MOST, "@club.example", 14);
    CHECK(test, named(email, false, storage, sizeof storage));
    CHECK_EQ_U64(test, strlen(storage), NAME_MOST);
    memset(email, 'n', NAME_MOST + 1);
    memcpy(email + NAME_MOST + 1, "@club.example", 14);
    memset(storage, 'x', sizeof storage);
    CHECK(test, !named(email, false, storage, sizeof storage));
    CHECK_EQ_STR(test, storage, "");
}

static void t_name_that_does_not_fit_the_buffer_writes_nothing_past_it(ctest_t *test) {
    char storage[SMALL_ROOM + 1];
    storage[SMALL_ROOM] = 'z';
    CHECK(test, !named("Ada.Lovelace@club.example", false, storage, SMALL_ROOM));
    CHECK_EQ_STR(test, storage, "");
    CHECK_EQ_U64(test, (unsigned char)storage[SMALL_ROOM], 'z');
    CHECK(test, named("Ada@club.example", false, storage, SMALL_ROOM));
    CHECK_EQ_STR(test, storage, "Ada");
}

static void t_name_appends_to_the_buffer(ctest_t *test) {
    char storage[NAME_ROOM];
    core_buf_t name;
    CHECK(test, core_buf_init(&name, storage, sizeof storage));
    core_buf_put_str(&name, caller_kit_text(kit_person_email));
    CHECK(test, caller_name(caller_kit_text(kit_person_email), false, &name));
    CHECK_EQ_STR(test, storage, "ada@club.exampleada");
}

static void t_name_refuses_a_missing_or_full_buffer(ctest_t *test) {
    char storage[SMALL_ROOM];
    core_buf_t name;
    CHECK(test, !caller_name(caller_kit_text(kit_person_email), false, NULL));
    CHECK(test, core_buf_init(&name, storage, sizeof storage));
    core_buf_put_str(&name, caller_kit_text("too long for it"));
    CHECK(test, !caller_name(caller_kit_text("a@club.example"), false, &name));
    CHECK(test, !caller_name((core_str_t){NULL, 4}, false, &name));
    CHECK(test, core_buf_init(&name, storage, sizeof storage));
    CHECK(test, !caller_name((core_str_t){NULL, 4}, false, &name));
    CHECK_EQ_STR(test, storage, "");
}

CTEST_SUITE("caller_name", {"name_is_the_local_part", t_name_is_the_local_part},
            {"name_ends_at_the_last_at_sign", t_name_ends_at_the_last_at_sign},
            {"name_without_at_sign_is_the_whole_email", t_name_without_at_sign_is_the_whole_email},
            {"reader_is_named_invoice_reader", t_reader_is_named_invoice_reader},
            {"name_of_64_bytes_fits_and_65_does_not", t_name_of_64_bytes_fits_and_65_does_not},
            {"name_that_does_not_fit_the_buffer_writes_nothing_past_it",
             t_name_that_does_not_fit_the_buffer_writes_nothing_past_it},
            {"name_appends_to_the_buffer", t_name_appends_to_the_buffer},
            {"name_refuses_a_missing_or_full_buffer", t_name_refuses_a_missing_or_full_buffer})
