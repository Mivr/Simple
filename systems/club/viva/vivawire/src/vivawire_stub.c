#include <string.h>

#include "systems/club/viva/vivawire/vivawire.h"

bool viva_build(void *session, const club_config_t *config, const club_slices_t *slices,
                const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    (void)session;
    (void)config;
    (void)slices;
    (void)wanted;
    (void)scratch;
    (void)request;
    return false;
}

club_net_outcome_t viva_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
                              core_arena_t *arena, const club_commands_t *out,
                              uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    (void)session;
    (void)wanted;
    (void)http_status;
    (void)body;
    (void)arena;
    (void)out;
    if (done_arg != NULL) memset(done_arg, 0, CLUB_NET_DONE_ARG_BYTES);
    return CLUB_NET_BAD_ANSWER;
}

bool viva_basic_auth(core_str_t user, core_str_t password, char *out, size_t cap, size_t *len) {
    (void)user;
    (void)password;
    (void)out;
    (void)cap;
    (void)len;
    return false;
}

bool viva_terminals_parse(core_str_t text, uint32_t terminals[VIVA_TERMINALS_MAX], uint8_t *count) {
    (void)text;
    (void)terminals;
    (void)count;
    return false;
}

bool viva_start_day(const club_config_t *config, int64_t now_utc, int32_t *day) {
    (void)config;
    (void)now_utc;
    (void)day;
    return false;
}

bool viva_cents(core_str_t number, int64_t *cents) {
    (void)number;
    (void)cents;
    return false;
}

bool viva_time_utc(core_str_t text, int64_t *utc) {
    (void)text;
    (void)utc;
    return false;
}

size_t viva_local_text(int64_t utc, char *out, size_t cap) {
    (void)utc;
    (void)out;
    (void)cap;
    return 0;
}

size_t viva_offset_text(int64_t utc, char *out, size_t cap) {
    (void)utc;
    (void)out;
    (void)cap;
    return 0;
}

uint8_t viva_status_code(core_str_t status_id) {
    (void)status_id;
    return 0;
}

size_t viva_cut_text(core_str_t text, size_t cap) {
    (void)text;
    (void)cap;
    return 0;
}
