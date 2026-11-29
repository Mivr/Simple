#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

enum { ARGS_BYTES = 65536, SCRAP_BYTES = 16384, SCRAPS = 16, EXPECT_BYTES = 65536 };

typedef struct {
    core_buf_t args;
    char args_bytes[ARGS_BYTES];
    bool args_first;
    char scraps[SCRAPS][SCRAP_BYTES];
    size_t next_scrap;
    core_buf_t expect;
    char expect_bytes[EXPECT_BYTES];
} words_t;

static words_t g_words;

static char *next_scrap(void) {
    char *scrap = g_words.scraps[g_words.next_scrap];
    g_words.next_scrap = (g_words.next_scrap + 1) % SCRAPS;
    return scrap;
}

const char *rvtfx_uuid(const uint8_t id[16]) {
    char *scrap = next_scrap();
    if (club_id_to_uuid_text(id, scrap, SCRAP_BYTES) == 0) scrap[0] = '\0';
    return scrap;
}

static void put_escaped(core_buf_t *out, const char *value, size_t len) {
    static const char hex[] = "0123456789abcdef";
    size_t at;
    for (at = 0; at < len; at++) {
        unsigned char byte = (unsigned char)value[at];
        if (byte == '"' || byte == '\\') {
            core_buf_put_char(out, '\\');
            core_buf_put_char(out, (char)byte);
        } else if (byte < 0x20) {
            core_buf_put_str(out, core_str_from_cstr("\\u00"));
            core_buf_put_char(out, hex[byte >> 4]);
            core_buf_put_char(out, hex[byte & 15]);
        } else {
            core_buf_put_char(out, (char)byte);
        }
    }
}

void rvtfx_args_begin(void) {
    core_buf_init(&g_words.args, g_words.args_bytes, sizeof g_words.args_bytes);
    core_buf_put_char(&g_words.args, '{');
    g_words.args_first = true;
}

static void put_key(const char *key) {
    if (!g_words.args_first) core_buf_put_char(&g_words.args, ',');
    g_words.args_first = false;
    core_buf_put_char(&g_words.args, '"');
    put_escaped(&g_words.args, key, strlen(key));
    core_buf_put_str(&g_words.args, core_str_from_cstr("\":"));
}

void rvtfx_args_text(const char *key, const char *value, size_t len) {
    put_key(key);
    core_buf_put_char(&g_words.args, '"');
    put_escaped(&g_words.args, value, len);
    core_buf_put_char(&g_words.args, '"');
}

void rvtfx_args_str(const char *key, const char *value) {
    rvtfx_args_text(key, value, strlen(value));
}

void rvtfx_args_raw(const char *key, const char *json) {
    put_key(key);
    core_buf_put_str(&g_words.args, core_str_from_cstr(json));
}

const char *rvtfx_args_end(void) {
    core_buf_put_char(&g_words.args, '}');
    return core_buf_overflow(&g_words.args) ? NULL : core_buf_cstr(&g_words.args);
}

void rvtfx_expect_begin(const char *first) {
    core_buf_init(&g_words.expect, g_words.expect_bytes, sizeof g_words.expect_bytes);
    core_buf_put_str(&g_words.expect, core_str_from_cstr(first));
}

void rvtfx_expect_add(const char *more) {
    core_buf_put_str(&g_words.expect, core_str_from_cstr(more));
}

const char *rvtfx_expected(void) {
    return core_buf_overflow(&g_words.expect) ? "(expected text overflowed)" : core_buf_cstr(&g_words.expect);
}

const char *rvtfx_repeat(const char *unit, size_t times) {
    char *scrap = next_scrap();
    size_t len = strlen(unit), at, used = 0;
    for (at = 0; at < times && used + len < SCRAP_BYTES; at++) {
        memcpy(scrap + used, unit, len);
        used += len;
    }
    scrap[used] = '\0';
    return scrap;
}

const char *rvtfx_number(uint64_t number) {
    char *scrap = next_scrap();
    core_buf_t out;
    core_buf_init(&out, scrap, SCRAP_BYTES);
    core_buf_put_u64(&out, number);
    return scrap;
}
