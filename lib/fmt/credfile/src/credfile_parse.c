#include <string.h>

#include "lib/fmt/credfile/src/credfile_internal.h"

_Static_assert(CREDFILE_BYTES < UINT16_MAX, "offsets and line numbers fit 16 bits");
_Static_assert(CREDFILE_KEY_MAX <= UINT8_MAX, "a key length fits 8 bits");

typedef struct credfile_scan {
    credfile *file;
    core_str_t bytes;
    core_buf_t *why;
    size_t start;
    size_t end;
    size_t equals;
    uint64_t number;
} credfile_scan;

static core_str_t line_key(const credfile_scan *scan) {
    return (core_str_t){scan->bytes.ptr + scan->start, scan->equals - scan->start};
}

static core_str_t line_value(const credfile_scan *scan) {
    return (core_str_t){scan->bytes.ptr + scan->equals + 1u, scan->end - scan->equals - 1u};
}

static bool refuse_line(const credfile_scan *scan, credfile_why reason) {
    credfile_place place = {scan->number, {NULL, 0}};
    credfile_refuse(scan->why, &place, reason);
    return false;
}

static bool refuse_key(const credfile_scan *scan, credfile_why reason) {
    credfile_place place = {scan->number, line_key(scan)};
    credfile_refuse(scan->why, &place, reason);
    return false;
}

static bool key_byte(char byte, bool first) {
    bool letter = byte >= 'A' && byte <= 'Z';
    return first ? letter : letter || (byte >= '0' && byte <= '9') || byte == '_';
}

static bool find_key(credfile_scan *scan) {
    const char *bytes = scan->bytes.ptr;
    for (scan->equals = scan->start; scan->equals < scan->end && bytes[scan->equals] != '='; scan->equals++) {
        if (!key_byte(bytes[scan->equals], scan->equals == scan->start)) {
            return false;
        }
    }
    return scan->equals < scan->end && scan->equals > scan->start && scan->equals - scan->start <= CREDFILE_KEY_MAX;
}

static bool has_byte(const credfile_scan *scan, size_t from, char byte) {
    return from < scan->end && memchr(scan->bytes.ptr + from, byte, scan->end - from) != NULL;
}

static bool check_value(const credfile_scan *scan) {
    size_t len = scan->end - scan->equals - 1u;
    if (len == 0) {
        return refuse_key(scan, CREDFILE_WHY_EMPTY);
    }
    if (len > CREDFILE_VALUE_MAX) {
        return refuse_key(scan, CREDFILE_WHY_TOO_LONG);
    }
    if (has_byte(scan, scan->equals + 1u, '\0')) {
        return refuse_key(scan, CREDFILE_WHY_NUL);
    }
    if (credfile_find(scan->file, line_key(scan)) != CREDFILE_NONE) {
        return refuse_key(scan, CREDFILE_WHY_TWICE);
    }
    return scan->file->count < CREDFILE_KEYS || refuse_line(scan, CREDFILE_WHY_TOO_MANY);
}

static bool check_hosts(const credfile_scan *scan, credfile_kind kind) {
    credfile_why reason = CREDFILE_WHY_HOST_BAD;
    return kind != CREDFILE_HOST_LINE || credfile_hosts_ok(line_value(scan), &reason) || refuse_key(scan, reason);
}

static void keep_line(const credfile_scan *scan, credfile_kind kind) {
    credfile_entry *entry = &scan->file->entry[scan->file->count];
    entry->key_at = (uint16_t)scan->start;
    entry->value_at = (uint16_t)(scan->equals + 1u);
    entry->value_len = (uint16_t)(scan->end - scan->equals - 1u);
    entry->line = (uint16_t)scan->number;
    entry->key_len = (uint8_t)(scan->equals - scan->start);
    entry->kind = (uint8_t)kind;
    scan->file->count++;
}

static bool take_line(credfile_scan *scan) {
    credfile_kind kind = CREDFILE_SECRET;
    if (has_byte(scan, scan->start, '\r')) {
        return refuse_line(scan, CREDFILE_WHY_CARRIAGE_RETURN);
    }
    if (scan->start == scan->end || scan->bytes.ptr[scan->start] == '#') {
        return true;
    }
    if (!find_key(scan)) {
        return refuse_line(scan, CREDFILE_WHY_NOT_KEY_VALUE);
    }
    if (credfile_names_hosts(line_key(scan))) {
        kind = CREDFILE_HOST_LINE;
    }
    if (!check_value(scan) || !check_hosts(scan, kind)) {
        return false;
    }
    keep_line(scan, kind);
    return true;
}

static bool take_all(credfile_scan *scan) {
    const char *bytes = scan->bytes.ptr;
    size_t len = scan->bytes.len;
    while (scan->start < len) {
        const char *feed = memchr(bytes + scan->start, '\n', len - scan->start);
        scan->end = feed == NULL ? len : (size_t)(feed - bytes);
        if (!take_line(scan)) {
            return false;
        }
        scan->start = scan->end + 1u;
        scan->number++;
    }
    return true;
}

credfile_rc credfile_parse(credfile *file, core_str_t bytes, core_buf_t *why) {
    credfile_scan scan = {file, bytes, why, 0, 0, 0, 1};
    if (file == NULL || why == NULL || (bytes.ptr == NULL && bytes.len > 0)) {
        return CREDFILE_E_ARG;
    }
    credfile_forget(file);
    if (bytes.len > CREDFILE_BYTES) {
        credfile_put_too_large(why);
        return CREDFILE_E_TOO_LARGE;
    }
    file->bytes = bytes.ptr;
    if (take_all(&scan) && credfile_bindings_ok(file, why)) {
        return CREDFILE_OK;
    }
    credfile_forget(file);
    return CREDFILE_E_INVALID;
}
