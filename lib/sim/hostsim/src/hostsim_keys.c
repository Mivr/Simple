#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/https/https.h"
#include "lib/sim/hostsim/src/hostsim_internal.h"
#include "tools/parity/keys/config.h"
#include "tools/parity/keys/jwks.h"
#include "tools/parity/keys/tokens.h"

enum { HOSTSIM_KEYS_STATUS = 200 };

static const char KEYS_PATH[] = "/cdn-cgi/access/certs";
static const char SCHEME[] = "https://";

static bool next_line(core_str_t *rest, core_str_t *line) {
    core_str_t tail;
    if (rest->len == 0) return false;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), line, &tail)) {
        *line = *rest;
        tail = (core_str_t){rest->ptr + rest->len, 0};
    }
    *rest = tail;
    return true;
}

static core_str_t field_after(core_str_t file, core_str_t name, uint32_t skip) {
    core_str_t line;
    while (next_line(&file, &line)) {
        core_str_t key;
        core_str_t value;
        if (!core_str_split_once(line, core_str_from_cstr(" "), &key, &value) || !core_str_eq(key, name)) continue;
        for (uint32_t index = 0; index < skip; index++) {
            if (!core_str_split_once(value, core_str_from_cstr(" "), &key, &value)) return (core_str_t){NULL, 0};
        }
        return value;
    }
    return (core_str_t){NULL, 0};
}

core_str_t hostsim_jwks(void) {
    return (core_str_t){(const char *)parity_jwks, parity_jwks_len};
}

core_str_t hostsim_token(const char *name) {
    core_str_t file = {(const char *)parity_tokens, parity_tokens_len};
    if (name == NULL) return (core_str_t){NULL, 0};
    return field_after(file, core_str_from_cstr(name), 2);
}

core_str_t hostsim_setting(const char *name) {
    core_str_t file = {(const char *)parity_config, parity_config_len};
    if (name == NULL) return (core_str_t){NULL, 0};
    return field_after(file, core_str_from_cstr(name), 0);
}

core_str_t hostsim_issuer_host(void) {
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t scheme = {SCHEME, sizeof SCHEME - 1u};
    if (!core_str_starts_with(issuer, scheme)) return (core_str_t){NULL, 0};
    return (core_str_t){issuer.ptr + scheme.len, issuer.len - scheme.len};
}

uint32_t hostsim_serve_keys(hostsim *sim) {
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = {KEYS_PATH, sizeof KEYS_PATH - 1u},
                             .body = hostsim_jwks(), .status = HOSTSIM_KEYS_STATUS, .outcome = HTTPS_ANSWERED,
                             .exchanged = 1};
    return hostsim_rule_add(sim, &answer);
}
