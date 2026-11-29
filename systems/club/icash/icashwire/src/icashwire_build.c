#include "systems/club/icash/icashwire/icashwire.h"

bool icash_build(void *session, const club_config_t *config, const club_slices_t *slices,
                 const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    (void)session;
    (void)config;
    (void)slices;
    (void)wanted;
    (void)scratch;
    (void)request;
    return false;
}

bool icash_map_load(const club_config_t *config, icash_map_t *out) {
    (void)config;
    (void)out;
    return false;
}

bool icash_sign(core_str_t secret, int64_t nonce, core_str_t warehouse, core_str_t key, char hex[64]) {
    (void)secret;
    (void)nonce;
    (void)warehouse;
    (void)key;
    (void)hex;
    return false;
}

size_t icash_local_text(int64_t utc, char *out, size_t cap) {
    (void)utc;
    (void)out;
    (void)cap;
    return 0;
}
