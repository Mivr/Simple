#include "systems/club/d1/d1wire/d1wire.h"

uint64_t d1wire_notes_hash(core_str_t notes) {
    (void)notes;
    return 0;
}

bool d1wire_time_ms(core_str_t text, int64_t *ms) {
    (void)text;
    (void)ms;
    return false;
}

bool d1wire_key_ms(core_str_t text, int64_t *ms) {
    (void)text;
    (void)ms;
    return false;
}

size_t d1wire_key_text(int64_t ms, char out[D1_KEY_TEXT_BYTES]) {
    (void)ms;
    (void)out;
    return 0;
}

bool d1wire_arrival(core_str_t text, uint16_t *minutes) {
    (void)text;
    (void)minutes;
    return false;
}

size_t d1wire_slug(core_str_t name, int32_t local_day, char out[CAL_TEXT]) {
    (void)name;
    (void)local_day;
    (void)out;
    return 0;
}

bool d1wire_manage_token(core_str_t key_hex, const uint8_t id[16], char out[D1_TOKEN_TEXT_BYTES]) {
    (void)key_hex;
    (void)id;
    (void)out;
    return false;
}

size_t d1wire_normalized_email(core_str_t email, char *out, size_t cap) {
    (void)email;
    (void)out;
    (void)cap;
    return 0;
}

uint8_t d1wire_error_verdict(core_str_t message, int64_t code, uint16_t http_status, uint8_t kind,
                             char reason[RESV_REASON_BYTES]) {
    (void)message;
    (void)code;
    (void)http_status;
    (void)kind;
    (void)reason;
    return D1_DONE_NONE;
}
