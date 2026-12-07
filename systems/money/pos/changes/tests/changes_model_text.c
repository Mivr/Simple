#include <string.h>

#include "systems/money/pos/changes/tests/changes_model.h"

size_t changes_model_length(const char *text, size_t bytes) {
    size_t length = 0;
    while (length < bytes && text[length] != 0) length++;
    return length;
}

bool changes_model_zero(const void *bytes, size_t count) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

static size_t lead_need(unsigned lead) {
    if (lead < 0x80) return 1;
    if (lead >= 0xC2 && lead <= 0xDF) return 2;
    if (lead >= 0xE0 && lead <= 0xEF) return 3;
    return lead >= 0xF0 && lead <= 0xF4 ? 4u : 0u;
}

static bool second_in_range(unsigned lead, unsigned second) {
    unsigned low = lead == 0xE0 ? 0xA0u : lead == 0xF0 ? 0x90u : 0x80u;
    unsigned high = lead == 0xED ? 0x9Fu : lead == 0xF4 ? 0x8Fu : 0xBFu;
    return second >= low && second <= high;
}

static size_t sequence_length(const unsigned char *cursor, size_t left) {
    size_t need = lead_need(cursor[0]);
    if (need == 0 || need > left) return 0;
    if (need > 1 && !second_in_range(cursor[0], cursor[1])) return 0;
    for (size_t index = 2; index < need; index++) {
        if (cursor[index] < 0x80 || cursor[index] > 0xBF) return 0;
    }
    return need;
}

bool model_valid_text(const char *text, size_t bytes) {
    size_t length = changes_model_length(text, bytes);
    size_t position = 0;
    if (!changes_model_zero(text + length, bytes - length)) return false;
    while (position < length) {
        size_t step = sequence_length((const unsigned char *)text + position, length - position);
        if (step == 0) return false;
        position += step;
    }
    return true;
}

bool model_request_name_ok(const char *name) {
    size_t length = changes_model_length(name, POS_NAME_BYTES);
    if (!model_valid_text(name, POS_NAME_BYTES) || length == 0) return false;
    if (name[0] == 0x20 || name[length - 1u] == 0x20) return false;
    for (size_t index = 0; index < length; index++) {
        if ((unsigned char)name[index] < 0x20 || (unsigned char)name[index] == 0x7F) return false;
    }
    return true;
}

static uint32_t decode(const unsigned char *cursor, size_t *used) {
    *used = 1;
    if (cursor[0] >= 0xC2 && cursor[0] <= 0xDF && (cursor[1] & 0xC0u) == 0x80u) {
        *used = 2;
        return ((uint32_t)(cursor[0] & 0x1Fu) << 6) | (cursor[1] & 0x3Fu);
    }
    return cursor[0];
}

static uint32_t folded(uint32_t point) {
    if (point >= 'A' && point <= 'Z') return point + 0x20u;
    if (point >= 0x410 && point <= 0x42F) return point + 0x20u;
    if (point >= 0x400 && point <= 0x40F) return point + 0x50u;
    return point;
}

bool model_same_name(const char *left, const char *right, size_t bytes) {
    size_t first = changes_model_length(left, bytes), second = changes_model_length(right, bytes);
    size_t from = 0, until = 0, step_left, step_right;
    while (from < first && until < second) {
        uint32_t one = folded(decode((const unsigned char *)left + from, &step_left));
        uint32_t two = folded(decode((const unsigned char *)right + until, &step_right));
        if (one != two) return false;
        from += step_left;
        until += step_right;
    }
    return from == first && until == second;
}

bool model_inv_same(const char *left, const char *right) {
    for (size_t index = 0; index < POS_INV_BYTES; index++) {
        unsigned one = (unsigned char)left[index], two = (unsigned char)right[index];
        if (one >= 'A' && one <= 'Z') one += 0x20u;
        if (two >= 'A' && two <= 'Z') two += 0x20u;
        if (one != two) return false;
    }
    return true;
}
