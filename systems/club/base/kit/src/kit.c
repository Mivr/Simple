#include <string.h>

#include "systems/club/base/kit/kit.h"

const ev_type_t club_root_types[] = {
    {CLUB_TICK, 1, EV_EPHEMERAL, 0, sizeof(club_tick_t), "club.tick"},
    {CLUB_SYNC_NOW, 1, EV_EPHEMERAL, 0, sizeof(club_sync_now_t), "club.sync_now"},
    {CLUB_NET_DONE, 1, EV_EPHEMERAL, 0, sizeof(club_net_done_t), "club.net_done"},
    {CLUB_CALLED, 1, EV_DURABLE, 0, sizeof(club_called_t), "club.called"},
    {CLUB_NET_WANTED, 1, EV_EPHEMERAL, 0, sizeof(club_net_wanted_t), "club.net_wanted"},
};

const size_t club_root_n_types = sizeof(club_root_types) / sizeof(club_root_types[0]);

enum { NUMBER_BYTES = 4, UUID_TEXT_BYTES = 36, NOT_HEX = 16 };

static const uint8_t k_text_at[CLUB_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t k_dash_at[] = {8, 13, 18, 23};
static const char k_hex_digits[] = "0123456789abcdef";

void club_id_from_u32(uint8_t id[CLUB_ID_BYTES], uint32_t n) {
    size_t i;
    if (id == NULL) return;
    memset(id, 0, CLUB_ID_BYTES);
    for (i = 0; i < NUMBER_BYTES; i++) id[i] = (uint8_t)(n >> (8u * i));
}

bool club_id_to_u32(const uint8_t id[CLUB_ID_BYTES], uint32_t *n) {
    uint32_t value = 0;
    size_t i;
    if (id == NULL || n == NULL) return false;
    for (i = NUMBER_BYTES; i < CLUB_ID_BYTES; i++) {
        if (id[i] != 0) return false;
    }
    for (i = 0; i < NUMBER_BYTES; i++) value |= (uint32_t)id[i] << (8u * i);
    if (value == 0) return false;
    *n = value;
    return true;
}

static uint8_t hex_value(char c) {
    if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
    if (c >= 'a' && c <= 'f') return (uint8_t)(c - 'a' + 10);
    if (c >= 'A' && c <= 'F') return (uint8_t)(c - 'A' + 10);
    return NOT_HEX;
}

static bool dashes_in_place(const char *text) {
    size_t i;
    for (i = 0; i < sizeof k_dash_at; i++) {
        if (text[k_dash_at[i]] != '-') return false;
    }
    return true;
}

bool club_id_from_uuid_text(uint8_t id[CLUB_ID_BYTES], const char *text, size_t len) {
    uint8_t bytes[CLUB_ID_BYTES];
    uint8_t high, low;
    size_t i;
    if (id == NULL || text == NULL || len != UUID_TEXT_BYTES || !dashes_in_place(text)) return false;
    for (i = 0; i < CLUB_ID_BYTES; i++) {
        high = hex_value(text[k_text_at[i]]);
        low = hex_value(text[k_text_at[i] + 1u]);
        if (high == NOT_HEX || low == NOT_HEX) return false;
        bytes[i] = (uint8_t)((high << 4) | low);
    }
    memcpy(id, bytes, CLUB_ID_BYTES);
    return true;
}

size_t club_id_to_uuid_text(const uint8_t id[CLUB_ID_BYTES], char *text, size_t cap) {
    size_t i;
    if (id == NULL || text == NULL || cap <= UUID_TEXT_BYTES) return 0;
    for (i = 0; i < sizeof k_dash_at; i++) text[k_dash_at[i]] = '-';
    for (i = 0; i < CLUB_ID_BYTES; i++) {
        text[k_text_at[i]] = k_hex_digits[id[i] >> 4];
        text[k_text_at[i] + 1u] = k_hex_digits[id[i] & 0x0Fu];
    }
    text[UUID_TEXT_BYTES] = '\0';
    return UUID_TEXT_BYTES;
}

const void *club_slice(const club_env_t *env, uint8_t slice) {
    if (env == NULL || env->slices.slice == NULL) return NULL;
    return env->slices.slice(env->slices.ctx, slice);
}

club_submit_rc_t club_submit(const club_env_t *env, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    if (env == NULL || env->sink.submit == NULL) {
        if (n_facts != NULL) *n_facts = 0;
        return CLUB_SUBMIT_FAILED;
    }
    return env->sink.submit(env->sink.ctx, command, facts, cap, n_facts);
}
