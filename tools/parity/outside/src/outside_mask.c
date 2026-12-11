#include <string.h>

#include "tools/parity/outside/src/outside_internal.h"

enum { CANARY_MIN = 8 };

static const char *const masked_fields[] = {"nonce=", "signature="};
static const char hex_digits[] = "0123456789abcdef";

static size_t field_at(core_str_t text, size_t start) {
    if (start > 0 && text.ptr[start - 1u] != '&' && text.ptr[start - 1u] != ' ') return 0;
    for (size_t index = 0; index < sizeof masked_fields / sizeof masked_fields[0]; index++) {
        size_t length = strlen(masked_fields[index]);
        if (text.len - start >= length && memcmp(text.ptr + start, masked_fields[index], length) == 0) return length;
    }
    return 0;
}

static size_t value_end(core_str_t text, size_t start) {
    size_t end = start;
    while (end < text.len && text.ptr[end] != '&' && text.ptr[end] != ' ' && text.ptr[end] != '\n') end++;
    return end;
}

void parity_outside_mask(core_str_t text, core_buf_t *out) {
    size_t start = 0;
    if (out == NULL || (text.len > 0 && text.ptr == NULL)) return;
    while (start < text.len) {
        size_t name = field_at(text, start);
        if (name == 0) {
            core_buf_put_char(out, text.ptr[start++]);
            continue;
        }
        core_buf_put_str(out, (core_str_t){text.ptr + start, name});
        core_buf_put_char(out, '*');
        start = value_end(text, start + name);
    }
}

static bool hex_found(core_str_t bytes, core_str_t canary) {
    char hex[2u * PARITY_OUTSIDE_CANARY_BYTES];
    size_t length = 0;
    if (canary.len > PARITY_OUTSIDE_CANARY_BYTES) return false;
    for (size_t index = 0; index < canary.len; index++) {
        unsigned char byte = (unsigned char)canary.ptr[index];
        hex[length++] = hex_digits[byte >> 4u];
        hex[length++] = hex_digits[byte & 0x0fu];
    }
    return core_str_find(bytes, (core_str_t){hex, length}) != CORE_NPOS;
}

static bool found(core_str_t bytes, core_str_t canary, parity_outside_spelling spelling) {
    if (spelling == PARITY_OUTSIDE_HEX) return hex_found(bytes, canary);
    return core_str_find(bytes, canary) != CORE_NPOS;
}

bool parity_outside_canary_in(core_str_t bytes, uint32_t services, parity_outside_spelling spelling, uint32_t *which) {
    for (uint32_t index = 0; outside_canary(index).len > 0; index++) {
        core_str_t canary = outside_canary(index);
        if ((outside_canary_service(index) & services) == 0 || canary.len < CANARY_MIN) continue;
        if (!found(bytes, canary, spelling)) continue;
        if (which != NULL) *which = index;
        return true;
    }
    return false;
}
