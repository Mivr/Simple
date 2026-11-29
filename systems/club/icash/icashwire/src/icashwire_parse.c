#include "systems/club/icash/icashwire/icashwire.h"

club_net_outcome_t icash_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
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

bool icash_cents(core_str_t decimal, int64_t *cents) {
    (void)decimal;
    (void)cents;
    return false;
}

bool icash_local_utc(core_str_t text, int64_t *utc) {
    (void)text;
    (void)utc;
    return false;
}

size_t icash_cut_text(core_str_t text, size_t cap) {
    (void)text;
    (void)cap;
    return 0;
}
