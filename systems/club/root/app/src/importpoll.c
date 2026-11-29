#include <string.h>

#include "systems/club/root/app/src/internal.h"

enum { NONCE_DIGITS_MAX = 20, RESULT_MODE = 0600 };

static const char k_request_name[] = "import.request";
static const char k_result_name[] = "import.result";

static const char *const k_rc_texts[] = {
    "done",
    "bad arguments",
    "the event wiring is invalid",
    "the event runtime refused to start",
    "a disk read or write failed",
    "the event log is corrupt",
    "the event log does not replay",
    "no such file in the data directory",
    "not a valid file name in the data directory",
    "the file is not a whole number of 96-byte command records",
    "appending to the event log failed",
    "the modules do not compose into one runtime",
    "a tool module could not be bound",
    "the tool list failed its self-test",
    "the adapters do not fit together",
    "the credentials file was refused",
    "the import request was older than the wait of its client",
    "the access check is not configured",
};

const char *app_rc_text(app_rc_t rc) {
    size_t i = (size_t)rc;
    return i < sizeof k_rc_texts / sizeof k_rc_texts[0] ? k_rc_texts[i] : "unknown error";
}

core_str_t app_import_request_name(void) {
    return (core_str_t){k_request_name, sizeof k_request_name - 1u};
}

core_str_t app_import_result_name(void) {
    return (core_str_t){k_result_name, sizeof k_result_name - 1u};
}

static void put(core_buf_t *b, const char *text) {
    core_buf_put_str(b, core_str_from_cstr(text));
}

bool app_import_line(app_rc_t rc, const app_import_t *counts, core_buf_t *out) {
    if (counts == NULL || out == NULL) {
        return false;
    }
    put(out, rc == APP_OK ? "imported: " : "clubd: import stopped: ");
    if (rc != APP_OK) {
        put(out, app_rc_text(rc));
        put(out, " after ");
    }
    put(out, "commands ");
    core_buf_put_u64(out, counts->commands);
    put(out, ", facts appended ");
    core_buf_put_u64(out, counts->facts);
    put(out, ", rejected ");
    core_buf_put_u64(out, counts->rejected);
    return !core_buf_overflow(out);
}

static bool read_nonce(core_str_t text, uint64_t *nonce, size_t *used) {
    uint64_t v = 0;
    size_t i = 0;
    for (; i < text.len && i < NONCE_DIGITS_MAX && text.ptr[i] >= '0' && text.ptr[i] <= '9'; i++) {
        uint64_t digit = (uint64_t)(text.ptr[i] - '0');
        if (v > (UINT64_MAX - digit) / 10u) {
            return false;
        }
        v = v * 10u + digit;
    }
    *nonce = v;
    *used = i;
    return i > 0 && v > 0 && text.ptr[0] != '0';
}

static bool read_request(core_str_t text, uint64_t *nonce, core_str_t *file) {
    size_t used = 0;
    if (!read_nonce(text, nonce, &used) || used + 2u > text.len || text.ptr[used] != ' ' ||
        text.ptr[text.len - 1u] != '\n') {
        return false;
    }
    *file = (core_str_t){text.ptr + used + 1u, text.len - used - 2u};
    return memchr(file->ptr, '\n', file->len) == NULL;
}

static bool fresh(uint64_t nonce, uint64_t now_ms) {
    return nonce <= now_ms && now_ms - nonce <= APP_IMPORT_WAIT_MS;
}

static app_rc_t write_result(app_t *a, uint64_t nonce, app_rc_t rc, const app_import_t *counts) {
    core_buf_t b;
    ports_kfs_err_t e = PORTS_KFS_E_IO;
    if (core_buf_init(&b, a->import_line_, sizeof a->import_line_)) {
        core_buf_put_u64(&b, nonce);
        core_buf_put_char(&b, ' ');
        if (app_import_line(rc, counts, &b)) {
            core_buf_put_char(&b, '\n');
        }
    }
    if (!core_buf_overflow(&b)) {
        e = a->fs_.ops->replace(a->fs_.ctx, app_import_result_name(), a->import_line_, core_buf_len(&b),
                                RESULT_MODE);
    }
    return e == PORTS_KFS_OK ? APP_OK : APP_E_IO;
}

static app_rc_t take_request(app_t *a, size_t *n) {
    ports_kfs_err_t e = a->fs_.ops->read_all(a->fs_.ctx, app_import_request_name(), a->import_request_,
                                             sizeof a->import_request_, n);
    ports_kfs_err_t gone;
    if (e == PORTS_KFS_E_NOT_FOUND) {
        return APP_E_NOT_FOUND;
    }
    gone = a->fs_.ops->remove(a->fs_.ctx, app_import_request_name());
    if (gone != PORTS_KFS_OK && gone != PORTS_KFS_E_NOT_FOUND) {
        return APP_E_IO;
    }
    return e == PORTS_KFS_OK ? APP_OK : APP_E_FORMAT;
}

app_rc_t app_import_poll(app_t *a, uint64_t now_ms) {
    app_import_t counts = {0, 0, 0};
    uint64_t nonce = 0;
    core_str_t file = {NULL, 0};
    size_t n = 0;
    app_rc_t rc;
    if (a == NULL || !a->open_) {
        return APP_E_ARG;
    }
    rc = take_request(a, &n);
    if (rc != APP_OK) {
        return rc == APP_E_NOT_FOUND ? APP_OK : rc;
    }
    if (!read_request((core_str_t){a->import_request_, n}, &nonce, &file)) {
        return APP_E_FORMAT;
    }
    if (!fresh(nonce, now_ms)) {
        return APP_E_STALE;
    }
    rc = app_import_file(a, file, &counts);
    if (write_result(a, nonce, rc, &counts) != APP_OK && rc != APP_E_LOG) {
        return APP_E_IO;
    }
    return rc == APP_E_LOG ? APP_E_LOG : APP_OK;
}
