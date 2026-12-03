#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

static const char KEYS_PATH[] = "/cdn-cgi/access/certs";
static const char ECHOED[] = "{\"note\":\"Zeta-Token-Va9x7\"}";
static char credentials[1024];

static core_str_t setting(const char *name) {
    return hostsim_setting(name);
}

static bool init_with_secret(void) {
    core_str_t host = hostsim_issuer_host();
    hostsim_config config = {.root = &fix_root, .credentials = credentials};
    if (!fix_init()) return false;
    (void)snprintf(credentials, sizeof credentials,
                   "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\nACCESS_MODE=enforce\n"
                   "ECHO_TOKEN=Zeta-Token-Va9x7\nECHO_TOKEN_HOSTS=%.*s\n",
                   (int)setting("issuer").len, setting("issuer").ptr, (int)setting("audience").len, setting("audience").ptr,
                   (int)setting("reader_client_id").len, setting("reader_client_id").ptr, (int)host.len, host.ptr);
    return hostsim_init(&fix_sim, &config);
}

static uint32_t echoing_rule(void) {
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = core_str_from_cstr(KEYS_PATH),
                             .body = core_str_from_cstr(ECHOED), .status = 200, .outcome = HTTPS_ANSWERED, .exchanged = 1};
    return hostsim_rule_add(&fix_sim, &answer);
}

static void t_an_answer_refused_by_the_echo_check_is_said_once(ctest_t *test) {
    CHECK(test, init_with_secret());
    CHECK_EQ_U64(test, echoing_rule(), 1);
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "answer refused"), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: https: "), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "Zeta-Token"), 0);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "it shares a run with a secret held for the host"), 1);
}

CTEST_SUITE("hostsim_echo",
            {"an_answer_refused_by_the_echo_check_is_said_once", t_an_answer_refused_by_the_echo_check_is_said_once})
