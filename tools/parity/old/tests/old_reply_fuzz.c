#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/parity/old/parity_old.h"

enum { ARENA_BYTES = 16777216, TEXT_BYTES = 4194304 };

static _Alignas(16) unsigned char arena_room[ARENA_BYTES];
static char text_room[TEXT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool starts_with_status(core_str_t text) {
    return text.len >= 6 && memcmp(text.ptr, "http ", 5) == 0 && text.ptr[5] >= '0' && text.ptr[5] <= '9';
}

static void read_once(core_str_t response, bool tool_call) {
    core_arena_t arena;
    core_buf_t text;
    bool is_error;
    require(core_arena_init(&arena, arena_room, sizeof arena_room));
    require(core_buf_init(&text, text_room, sizeof text_room));
    is_error = parity_old_reply(response, tool_call, &arena, &text);
    require(!core_buf_overflow(&text) || response.len >= TEXT_BYTES - 64u);
    require(core_buf_len(&text) <= response.len + 16u);
    if (!core_str_starts_with(response, core_str_from_cstr("HTTP/1.1 200"))) {
        require(is_error && starts_with_status(core_buf_str(&text)));
    }
    if (!tool_call && !is_error) {
        require(core_buf_len(&text) > 0 && core_buf_len(&text) < response.len);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t response = {(const char *)data, size};
    read_once(response, true);
    read_once(response, false);
    return 0;
}
