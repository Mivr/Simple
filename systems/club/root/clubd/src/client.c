#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/root/clubd/src/internal.h"

enum { REQUEST_MODE = 0600, CONTROL_BELOW = 0x20, CONTROL_DELETE = 0x7f };

static const char k_no_answer[] =
    "clubd: the running service did not answer within 300 s; is clubd serve running on this directory?";

static uint64_t now_ms(const clubd_client_t *c) {
    return c->mono.ops->now_ms(c->mono.ctx);
}

static bool sendable(core_str_t file) {
    if (file.len == 0 || file.len > PORTS_KFS_NAME_MAX) {
        return false;
    }
    for (size_t i = 0; i < file.len; i++) {
        unsigned char b = (unsigned char)file.ptr[i];
        if (b < CONTROL_BELOW || b == CONTROL_DELETE) {
            return false;
        }
    }
    return true;
}

static clubd_exit_t say_unsendable(clubd_client_t *c) {
    app_import_t none = {0, 0, 0};
    core_buf_t b;
    if (core_buf_init(&b, c->result, sizeof c->result) && app_import_line(APP_E_NAME, &none, &b)) {
        clubd_say(&c->say, true, core_buf_cstr(&b));
    }
    return CLUBD_EXIT_FAIL;
}

static bool removed(const clubd_client_t *c, core_str_t name) {
    ports_kfs_err_t e = c->fs.ops->remove(c->fs.ctx, name);
    return e == PORTS_KFS_OK || e == PORTS_KFS_E_NOT_FOUND;
}

static bool write_request(clubd_client_t *c, uint64_t nonce, core_str_t file) {
    core_buf_t b;
    if (!core_buf_init(&b, c->request, sizeof c->request)) {
        return false;
    }
    core_buf_put_u64(&b, nonce);
    core_buf_put_char(&b, ' ');
    core_buf_put_str(&b, file);
    core_buf_put_char(&b, '\n');
    return !core_buf_overflow(&b) && c->fs.ops->replace(c->fs.ctx, app_import_request_name(), c->request,
                                                        core_buf_len(&b), REQUEST_MODE) == PORTS_KFS_OK;
}

static bool answer_line(clubd_client_t *c, uint64_t nonce, core_str_t *line) {
    char mem[32];
    core_buf_t prefix;
    size_t n = 0;
    core_str_t got;
    if (c->fs.ops->read_all(c->fs.ctx, app_import_result_name(), c->result, sizeof c->result - 1u, &n) !=
            PORTS_KFS_OK ||
        !core_buf_init(&prefix, mem, sizeof mem)) {
        return false;
    }
    core_buf_put_u64(&prefix, nonce);
    core_buf_put_char(&prefix, ' ');
    got = (core_str_t){c->result, n};
    if (!core_str_starts_with(got, core_buf_str(&prefix)) || n == 0 || c->result[n - 1u] != '\n') {
        return false;
    }
    c->result[n - 1u] = '\0';
    *line = (core_str_t){c->result + core_buf_len(&prefix), n - 1u - core_buf_len(&prefix)};
    return true;
}

static clubd_exit_t print_answer(clubd_client_t *c, core_str_t line) {
    bool imported = core_str_starts_with(line, core_str_from_cstr("imported:"));
    clubd_say(&c->say, !imported, line.ptr);
    (void)removed(c, app_import_result_name());
    return imported ? CLUBD_EXIT_OK : CLUBD_EXIT_FAIL;
}

static clubd_exit_t wait_for_answer(clubd_client_t *c, uint64_t nonce) {
    uint64_t deadline = nonce + APP_IMPORT_WAIT_MS;
    uint64_t now = now_ms(c);
    core_str_t line = {NULL, 0};
    while (now < deadline) {
        uint64_t next = now + APP_IMPORT_POLL_MS;
        c->wait_until(c->wait_ctx, next < deadline ? next : deadline);
        if (answer_line(c, nonce, &line)) {
            return print_answer(c, line);
        }
        now = now_ms(c);
    }
    (void)removed(c, app_import_request_name());
    clubd_say(&c->say, true, k_no_answer);
    return CLUBD_EXIT_FAIL;
}

clubd_exit_t clubd_import(clubd_client_t *c, core_str_t file) {
    uint64_t nonce;
    if (!sendable(file)) {
        return say_unsendable(c);
    }
    if (!removed(c, app_import_result_name())) {
        return clubd_fail(&c->say, "cannot remove import.result in the data directory", "a disk write failed");
    }
    nonce = now_ms(c);
    if (!write_request(c, nonce, file)) {
        return clubd_fail(&c->say, "cannot write import.request in the data directory", "a disk write failed");
    }
    return wait_for_answer(c, nonce);
}
