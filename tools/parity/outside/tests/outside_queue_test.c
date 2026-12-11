#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/outside/parity_outside.h"

enum { ROOM = 4096 };

static case_file file;
static char why_room[256];
static char out_room[ROOM];
static parity_outside_queue queue;
static parity_outside_setup setup;

static const char case_text_answers[] = "case q\nat 1767225600\nanswer icash login 200 -\nanswer icash login 401 -\n"
                                        "answer viva api.wallets 200 -\nticks 1\n";

static bool read_case(void) {
    core_buf_t why;
    return core_buf_init(&why, why_room, sizeof why_room) &&
           case_read(&file, core_str_from_cstr(case_text_answers), &why) == CASE_OK;
}

static parity_outside_route route_of(const char *service, const char *operation) {
    parity_outside_route route;
    memset(&route, 0, sizeof route);
    route.service = service;
    route.length = strlen(operation);
    memcpy(route.operation, operation, route.length);
    return route;
}

static void t_answers_are_taken_in_order_by_service_and_operation(ctest_t *test) {
    parity_outside_route login = route_of("icash", "login");
    parity_outside_route wallets = route_of("viva", "api.wallets");
    uint32_t taken = 99;
    CHECK(test, read_case());
    parity_outside_queue_clear(&queue);
    for (uint32_t index = 0; index < 3; index++) CHECK(test, parity_outside_queue_add(&queue, index));
    CHECK(test, parity_outside_queue_take(&queue, &file, &wallets, &taken));
    CHECK_EQ_U64(test, taken, 2);
    CHECK(test, parity_outside_queue_take(&queue, &file, &login, &taken));
    CHECK_EQ_U64(test, taken, 0);
    CHECK(test, parity_outside_queue_take(&queue, &file, &login, &taken));
    CHECK_EQ_U64(test, taken, 1);
    CHECK(test, !parity_outside_queue_take(&queue, &file, &login, &taken));
    CHECK_EQ_U64(test, queue.count, 0);
}

static void t_a_full_queue_refuses_more(ctest_t *test) {
    parity_outside_queue_clear(&queue);
    for (uint32_t index = 0; index < PARITY_OUTSIDE_QUEUE; index++) CHECK(test, parity_outside_queue_add(&queue, 0));
    CHECK(test, !parity_outside_queue_add(&queue, 0));
    parity_outside_queue_clear(&queue);
    CHECK(test, !parity_outside_queue_add(&queue, CASE_STEPS));
    CHECK(test, !parity_outside_queue_add(NULL, 0));
}

static void t_the_forms_hold_the_secrets_of_the_services_asked(ctest_t *test) {
    core_buf_t out;
    CHECK(test, parity_outside_setup_venue(&setup, PARITY_OUTSIDE_ICASH, core_str_from_cstr("ICASH_TIP_ITEMS=TIP\n")));
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    CHECK(test, parity_outside_credentials(&out, &setup, PARITY_OUTSIDE_OLD_FORM));
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("ICASH_KEY=")) == 0);
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("_HOSTS=")) == CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("D1_")) == CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("ICASH_TIP_ITEMS=TIP\n")) != CORE_NPOS);
}

static void t_the_new_form_names_the_hosts_a_key_may_go_to(ctest_t *test) {
    core_buf_t out;
    CHECK(test, parity_outside_setup_venue(&setup, PARITY_OUTSIDE_ICASH, core_str_from_cstr("")));
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    CHECK(test, parity_outside_credentials(&out, &setup, PARITY_OUTSIDE_NEW_FORM));
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("ICASH_KEY_HOSTS=v5.icash.bg\n")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("_TAKEN_HOSTS=")) == CORE_NPOS);
    CHECK(test, !parity_outside_setup_venue(&setup, 8, core_str_from_cstr("")));
}

static void t_the_new_form_lets_the_viva_token_pass_to_the_api_host(ctest_t *test) {
    core_buf_t out;
    CHECK(test, parity_outside_setup_venue(&setup, PARITY_OUTSIDE_VIVA, core_str_from_cstr("")));
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    CHECK(test, parity_outside_credentials(&out, &setup, PARITY_OUTSIDE_NEW_FORM));
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("\nVIVA_TAKEN_HOSTS=accounts.vivapayments.com,"
                                                                    "api.vivapayments.com\n")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("\nVIVA_ACCOUNT_CLIENT_SECRET_HOSTS="
                                                                    "accounts.vivapayments.com\n")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("\nVIVA_API_KEY_HOSTS=www.vivapayments.com\n")) !=
                    CORE_NPOS);
}

static void t_the_old_form_has_the_viva_account_client_and_no_hosts(ctest_t *test) {
    core_buf_t out;
    CHECK(test, parity_outside_setup_venue(&setup, PARITY_OUTSIDE_VIVA, core_str_from_cstr("")));
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    CHECK(test, parity_outside_credentials(&out, &setup, PARITY_OUTSIDE_OLD_FORM));
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("_HOSTS=")) == CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("VIVA_ACCOUNT_CLIENT_ID=")) != CORE_NPOS);
}

static void t_services_are_one_digit_from_one_to_seven(ctest_t *test) {
    uint32_t services = 0;
    CHECK(test, parity_outside_services_of("7", &services));
    CHECK_EQ_U64(test, services, 7);
    CHECK(test, parity_outside_services_of("1", &services));
    CHECK_EQ_U64(test, services, 1);
    CHECK(test, !parity_outside_services_of("0", &services));
    CHECK(test, !parity_outside_services_of("8", &services));
    CHECK(test, !parity_outside_services_of("12", &services));
    CHECK(test, !parity_outside_services_of("", &services));
}

static void t_a_log_line_names_the_step_route_and_request(ctest_t *test) {
    parity_outside_call call = {{core_str_from_cstr("POST"), core_str_from_cstr("v5.icash.bg"),
                                 core_str_from_cstr("/clientapi/v1/login"), core_str_from_cstr("a=1\nb")},
                                route_of("icash", "login")};
    core_buf_t out;
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    parity_outside_log(&out, 12, &call, 200);
    parity_outside_log(&out, 12, NULL, 200);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "12 icash login 200 POST /clientapi/v1/login a=1\\nb\n");
}

static void t_the_nonce_and_signature_are_masked(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    parity_outside_mask(core_str_from_cstr("1 icash login 0 POST /x api_key=k&nonce=17&signature=ab12&xnonce=3\n"),
                        &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "1 icash login 0 POST /x api_key=k&nonce=*&signature=*&xnonce=3\n");
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    parity_outside_mask(core_str_from_cstr("nonce=5"), &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "nonce=*");
    CHECK(test, core_buf_init(&out, out_room, sizeof out_room));
    parity_outside_mask(core_str_from_cstr("a nonce=5\nsignature=9 b&nonce="), &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "a nonce=*\nsignature=9 b&nonce=*");
}

static void t_a_canary_is_found_as_bytes_and_as_hex(ctest_t *test) {
    uint32_t which = 99;
    CHECK(test, parity_outside_canary_in(core_str_from_cstr("x paritycanaryvivakey3f9e1d y"), PARITY_OUTSIDE_ALL,
                                         PARITY_OUTSIDE_BYTES, &which));
    CHECK(test, core_str_eq(parity_outside_canary_name(which), core_str_from_cstr("VIVA_API_KEY")));
    CHECK(test, !parity_outside_canary_in(core_str_from_cstr("paritycanaryvivakey3f9e1d"), PARITY_OUTSIDE_ICASH,
                                          PARITY_OUTSIDE_BYTES, &which));
    CHECK(test, parity_outside_canary_in(core_str_from_cstr("0070617269747963616e6172796431746f"
                                                            "6b656e3565376133630a"),
                                         PARITY_OUTSIDE_D1, PARITY_OUTSIDE_HEX, &which));
    CHECK(test, core_str_eq(parity_outside_canary_name(which), core_str_from_cstr("D1_TOKEN")));
    CHECK(test, !parity_outside_canary_in(core_str_from_cstr("41 7 41"), PARITY_OUTSIDE_ALL, PARITY_OUTSIDE_BYTES,
                                          &which));
    CHECK_EQ_U64(test, parity_outside_canary_name(1000).len, 0);
}

CTEST_SUITE("outside_queue",
            {"answers_are_taken_in_order_by_service_and_operation",
             t_answers_are_taken_in_order_by_service_and_operation},
            {"a_full_queue_refuses_more", t_a_full_queue_refuses_more},
            {"the_forms_hold_the_secrets_of_the_services_asked", t_the_forms_hold_the_secrets_of_the_services_asked},
            {"the_new_form_names_the_hosts_a_key_may_go_to", t_the_new_form_names_the_hosts_a_key_may_go_to},
            {"the_new_form_lets_the_viva_token_pass_to_the_api_host",
             t_the_new_form_lets_the_viva_token_pass_to_the_api_host},
            {"the_old_form_has_the_viva_account_client_and_no_hosts",
             t_the_old_form_has_the_viva_account_client_and_no_hosts},
            {"services_are_one_digit_from_one_to_seven", t_services_are_one_digit_from_one_to_seven},
            {"a_log_line_names_the_step_route_and_request", t_a_log_line_names_the_step_route_and_request},
            {"the_nonce_and_signature_are_masked", t_the_nonce_and_signature_are_masked},
            {"a_canary_is_found_as_bytes_and_as_hex", t_a_canary_is_found_as_bytes_and_as_hex})
