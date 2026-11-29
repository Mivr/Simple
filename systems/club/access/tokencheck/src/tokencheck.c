#include "systems/club/access/tokencheck/tokencheck.h"

bool tokencheck_config_ok(const tokencheck_config_t *config) {
    (void)config;
    return false;
}

tokencheck_verdict_t tokencheck_run(core_str_t token, const keywire_store_t *keys, int64_t now_utc,
                                    const tokencheck_config_t *config, void *scratch, size_t scratch_cap,
                                    tokencheck_result_t *out) {
    (void)token;
    (void)keys;
    (void)now_utc;
    (void)config;
    (void)scratch;
    (void)scratch_cap;
    (void)out;
    return TOKENCHECK_E_ARG;
}

tokencheck_class_t tokencheck_class(tokencheck_verdict_t verdict) {
    (void)verdict;
    return TOKENCHECK_FORGED;
}

const char *tokencheck_word(tokencheck_verdict_t verdict) {
    (void)verdict;
    return "arg";
}
