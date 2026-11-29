#include "lib/io/rs256/rs256.h"

rs256_rc_t rs256_key_set(rs256_key_t *key, const uint8_t *n, size_t n_len, const uint8_t *e, size_t e_len) {
    (void)key;
    (void)n;
    (void)n_len;
    (void)e;
    (void)e_len;
    return RS256_E_ARG;
}

bool rs256_key_ok(const rs256_key_t *key) {
    (void)key;
    return false;
}

rs256_rc_t rs256_verify(const rs256_key_t *key, const uint8_t *msg, size_t msg_len, const uint8_t *sig,
                        size_t sig_len, void *work, size_t work_cap, size_t *work_used) {
    (void)key;
    (void)msg;
    (void)msg_len;
    (void)sig;
    (void)sig_len;
    (void)work;
    (void)work_cap;
    if (work_used != NULL) {
        *work_used = 0;
    }
    return RS256_E_ARG;
}
