#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/tests/routekit.h"

static uint8_t code_of(const char *method) {
    return httproute_verb_of(core_str_from_cstr(method));
}

static bool allowed(const char *origin) {
    routekit_rules rules = routekit_today();
    return httproute_origin(rules.origins, rules.origin_count, core_str_from_cstr(origin));
}

static void t_every_method_name_has_its_code(ctest_t *test) {
    CHECK_EQ_U64(test, code_of("POST"), HTTPROUTE_POST);
    CHECK_EQ_U64(test, code_of("GET"), HTTPROUTE_GET);
    CHECK_EQ_U64(test, code_of("HEAD"), HTTPROUTE_HEAD);
    CHECK_EQ_U64(test, code_of("PUT"), HTTPROUTE_PUT);
    CHECK_EQ_U64(test, code_of("DELETE"), HTTPROUTE_DELETE);
    CHECK_EQ_U64(test, code_of("OPTIONS"), HTTPROUTE_OPTIONS);
    CHECK_EQ_U64(test, code_of("PATCH"), HTTPROUTE_PATCH);
}

static void t_a_method_name_is_case_sensitive(ctest_t *test) {
    static const char *const others[] = {"post", "Post", "pOST", "get", "patch", "Delete"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK_EQ_U64(test, code_of(others[index]), HTTPROUTE_OTHER);
    }
}

static void t_any_other_token_is_other(ctest_t *test) {
    static const char *const others[] = {"TRACE", "CONNECT", "POSTX", "POS", "PO", "GETS", "M-SEARCH", "!", " POST", "POST "};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK_EQ_U64(test, code_of(others[index]), HTTPROUTE_OTHER);
    }
    CHECK_EQ_U64(test, httproute_verb_of((core_str_t){"POST\0", 5}), HTTPROUTE_OTHER);
}

static void t_an_empty_or_unreadable_method_is_other(ctest_t *test) {
    CHECK_EQ_U64(test, httproute_verb_of((core_str_t){NULL, 0}), HTTPROUTE_OTHER);
    CHECK_EQ_U64(test, httproute_verb_of((core_str_t){"", 0}), HTTPROUTE_OTHER);
    CHECK_EQ_U64(test, httproute_verb_of((core_str_t){NULL, 4}), HTTPROUTE_OTHER);
}

static void t_a_method_is_read_only_within_its_span(ctest_t *test) {
    CHECK_EQ_U64(test, httproute_verb_of((core_str_t){"POSTGRES", 4}), HTTPROUTE_POST);
    CHECK_EQ_U64(test, httproute_verb_of((core_str_t){"GETTER", 3}), HTTPROUTE_GET);
}

static void t_an_absent_origin_is_allowed_with_any_list(ctest_t *test) {
    routekit_rules rules = routekit_today();
    CHECK(test, httproute_origin(rules.origins, rules.origin_count, (core_str_t){NULL, 0}));
    CHECK(test, httproute_origin(NULL, 0, (core_str_t){NULL, 0}));
    CHECK(test, httproute_origin(rules.origins, 0, (core_str_t){NULL, 0}));
}

static void t_only_an_exact_origin_is_allowed(ctest_t *test) {
    static const char *const refused[] = {"https://client.exampl",      "https://client.example.evil", "https://client.example:443",
                                          "HTTPS://CLIENT.EXAMPLE",    "https://Client.example",      "https://client.example/",
                                          "http://client.example",     "null",                        "",
                                          " https://client.example"};
    CHECK(test, allowed("https://client.example"));
    CHECK(test, allowed("https://other.example"));
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, !allowed(refused[index]));
    }
}

static void t_a_present_origin_with_an_empty_list_is_refused(ctest_t *test) {
    CHECK(test, !httproute_origin(NULL, 0, core_str_from_cstr("https://client.example")));
    CHECK(test, !httproute_origin(NULL, 0, (core_str_t){"", 0}));
}

static void t_a_list_without_its_array_refuses_every_origin(ctest_t *test) {
    CHECK(test, !httproute_origin(NULL, 2, core_str_from_cstr("https://client.example")));
    CHECK(test, !httproute_origin(NULL, 2, (core_str_t){NULL, 0}));
}

static void t_an_unreadable_origin_is_refused(ctest_t *test) {
    routekit_rules rules = routekit_today();
    CHECK(test, !httproute_origin(rules.origins, rules.origin_count, (core_str_t){NULL, 22}));
}

static void t_an_origin_is_read_only_within_its_span(ctest_t *test) {
    routekit_rules rules = routekit_today();
    CHECK(test, httproute_origin(rules.origins, rules.origin_count, (core_str_t){"https://client.examplex", 22}));
    CHECK(test, !httproute_origin(rules.origins, rules.origin_count, (core_str_t){"https://client.example\0", 23}));
}

static void t_an_empty_allowed_origin_allows_only_an_empty_origin(ctest_t *test) {
    static const core_str_t odd[] = {{NULL, 0}, {NULL, 5}};
    CHECK(test, httproute_origin(odd, 2, (core_str_t){"", 0}));
    CHECK(test, !httproute_origin(odd, 2, core_str_from_cstr("abcde")));
    CHECK(test, !httproute_origin(odd + 1, 1, (core_str_t){"", 0}));
}

static void t_the_count_bounds_the_origins_read(ctest_t *test) {
    routekit_rules rules = routekit_today();
    CHECK(test, !httproute_origin(rules.origins, 1, core_str_from_cstr("https://other.example")));
    CHECK(test, httproute_origin(rules.origins, 1, core_str_from_cstr("https://client.example")));
}

CTEST_SUITE("httproute_verb_origin",
            {"every_method_name_has_its_code", t_every_method_name_has_its_code},
            {"a_method_name_is_case_sensitive", t_a_method_name_is_case_sensitive},
            {"any_other_token_is_other", t_any_other_token_is_other},
            {"an_empty_or_unreadable_method_is_other", t_an_empty_or_unreadable_method_is_other},
            {"a_method_is_read_only_within_its_span", t_a_method_is_read_only_within_its_span},
            {"an_absent_origin_is_allowed_with_any_list", t_an_absent_origin_is_allowed_with_any_list},
            {"only_an_exact_origin_is_allowed", t_only_an_exact_origin_is_allowed},
            {"a_present_origin_with_an_empty_list_is_refused", t_a_present_origin_with_an_empty_list_is_refused},
            {"a_list_without_its_array_refuses_every_origin", t_a_list_without_its_array_refuses_every_origin},
            {"an_unreadable_origin_is_refused", t_an_unreadable_origin_is_refused},
            {"an_origin_is_read_only_within_its_span", t_an_origin_is_read_only_within_its_span},
            {"an_empty_allowed_origin_allows_only_an_empty_origin", t_an_empty_allowed_origin_allows_only_an_empty_origin},
            {"the_count_bounds_the_origins_read", t_the_count_bounds_the_origins_read})
