#include "systems/club/access/keywire/keywire.h"

bool keywire_issuer_host(core_str_t issuer, core_str_t *host) {
    (void)issuer;
    (void)host;
    return false;
}

bool keywire_kid_ok(core_str_t kid) {
    (void)kid;
    return false;
}

keywire_doc_rc_t keywire_parse_doc(core_str_t body, void *scratch, size_t scratch_cap, keywire_store_t *out,
                                   keywire_doc_stats_t *stats) {
    (void)body;
    (void)scratch;
    (void)scratch_cap;
    (void)out;
    (void)stats;
    return KEYWIRE_E_ARG;
}

const rs256_key_t *keywire_find(const keywire_store_t *store, core_str_t kid) {
    (void)store;
    (void)kid;
    return NULL;
}

const keywire_store_t *keywire_store(const void *session) {
    (void)session;
    return NULL;
}

bool keywire_build(void *session, const club_config_t *config, const club_slices_t *slices,
                   const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    (void)session;
    (void)config;
    (void)slices;
    (void)wanted;
    (void)scratch;
    (void)request;
    return false;
}

club_net_outcome_t keywire_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status,
                                 core_str_t body, core_arena_t *arena, const club_commands_t *out,
                                 uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    (void)session;
    (void)wanted;
    (void)http_status;
    (void)body;
    (void)arena;
    (void)out;
    (void)done_arg;
    return CLUB_NET_BAD_ANSWER;
}
