#include "systems/club/base/kit/kit.h"

const ev_type_t club_root_types[] = {
    {CLUB_TICK, 1, EV_EPHEMERAL, 0, sizeof(club_tick_t), "club.tick"},
    {CLUB_SYNC_NOW, 1, EV_EPHEMERAL, 0, sizeof(club_sync_now_t), "club.sync_now"},
    {CLUB_NET_DONE, 1, EV_EPHEMERAL, 0, sizeof(club_net_done_t), "club.net_done"},
    {CLUB_CALLED, 1, EV_DURABLE, 0, sizeof(club_called_t), "club.called"},
    {CLUB_NET_WANTED, 1, EV_EPHEMERAL, 0, sizeof(club_net_wanted_t), "club.net_wanted"},
};

const size_t club_root_n_types = sizeof(club_root_types) / sizeof(club_root_types[0]);

void club_id_from_u32(uint8_t id[CLUB_ID_BYTES], uint32_t n) {
    (void)id;
    (void)n;
}

bool club_id_to_u32(const uint8_t id[CLUB_ID_BYTES], uint32_t *n) {
    (void)id;
    (void)n;
    return false;
}

bool club_id_from_uuid_text(uint8_t id[CLUB_ID_BYTES], const char *text, size_t len) {
    (void)id;
    (void)text;
    (void)len;
    return false;
}

size_t club_id_to_uuid_text(const uint8_t id[CLUB_ID_BYTES], char *text, size_t cap) {
    (void)id;
    (void)text;
    (void)cap;
    return 0;
}

const void *club_slice(const club_env_t *env, uint8_t slice) {
    (void)env;
    (void)slice;
    return NULL;
}

club_submit_rc_t club_submit(const club_env_t *env, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    (void)env;
    (void)command;
    (void)facts;
    (void)cap;
    (void)n_facts;
    return CLUB_SUBMIT_FAILED;
}
