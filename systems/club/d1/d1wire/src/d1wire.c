#include "systems/club/d1/d1wire/d1wire.h"

bool d1wire_build(void *session, const club_config_t *config, const club_slices_t *slices,
                  const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    (void)session;
    (void)config;
    (void)slices;
    (void)wanted;
    (void)scratch;
    (void)request;
    return false;
}

club_net_outcome_t d1wire_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
                                core_arena_t *arena, const club_commands_t *out,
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

bool d1wire_change_arg(const resv_outbound_t *change, uint8_t rounds, d1_arg_change_t *out) {
    (void)change;
    (void)rounds;
    (void)out;
    return false;
}
