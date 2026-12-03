#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "lib/drv/https/src/https_internal.h"

static const char *const OUTPUT_NAMES[HTTPS_OUTPUTS] = {"path", "authorization", "body"};

static void *(*const volatile wipe_with)(void *, int, size_t) = memset;

void https_wipe(void *bytes, size_t len) {
    if (bytes != NULL && len > 0) (void)wipe_with(bytes, 0, len);
}

static const char *cred_code_name(cred_rc code) {
    switch (code) {
    case CRED_OK: return "ok";
    case CRED_MALFORMED: return "malformed";
    case CRED_NO_SECRET: return "no secret";
    case CRED_TOO_LONG: return "too long";
    case CRED_NOT_FOUND: return "not found";
    case CRED_TWICE: return "twice";
    }
    return "unknown";
}

static const char *secrets_code_name(secrets_rc code) {
    switch (code) {
    case SECRETS_OK: return "ok";
    case SECRETS_E_ARG: return "refused";
    case SECRETS_E_FILE: return "file";
    case SECRETS_E_FULL: return "full";
    case SECRETS_E_TOO_LONG: return "too long";
    }
    return "unknown";
}

static void put_printable(core_buf_t *line, core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        core_buf_put_char(line, byte >= 0x21 && byte <= 0x7E ? (char)byte : '?');
    }
}

static void put_text(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

static void line_begin(core_buf_t *line, char *storage, core_str_t host) {
    (void)core_buf_init(line, storage, HTTPS_LINE_BYTES);
    put_text(line, "https: ");
    put_printable(line, host);
    put_text(line, ": ");
}

static void line_end(core_buf_t *line) {
    core_str_t text;
    size_t written = 0;
    put_text(line, "\n");
    text = core_buf_str(line);
    while (written < text.len) {
        ssize_t wrote = write(STDERR_FILENO, text.ptr + written, text.len - written);
        if (wrote < 0 && errno == EINTR) continue;
        if (wrote <= 0) return;
        written += (size_t)wrote;
    }
}

void https_line_refused(core_str_t host, size_t bytes) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "answer refused (");
    core_buf_put_u64(&line, bytes);
    put_text(&line, " bytes): it shares a run with a secret held for the host");
    line_end(&line);
}

void https_line_fill(core_str_t host, const https_filled *filled, cred_rc code) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "the ");
    put_text(&line, OUTPUT_NAMES[filled->failed < HTTPS_OUTPUTS ? filled->failed : HTTPS_OUT_BODY]);
    put_text(&line, " could not be filled (");
    put_text(&line, cred_code_name(code));
    put_text(&line, filled->name_len > 0 ? "); last secret asked: " : "); no secret was asked");
    put_printable(&line, (core_str_t){.ptr = filled->name, .len = filled->name_len});
    line_end(&line);
}

void https_line_capture(core_str_t host, cred_rc code) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "the capture rules were not met (");
    put_text(&line, cred_code_name(code));
    put_text(&line, "); nothing captured");
    line_end(&line);
}

void https_line_take(core_str_t host, secrets_rc code) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    line_begin(&line, storage, host);
    put_text(&line, "a captured value could not be kept (");
    put_text(&line, secrets_code_name(code));
    put_text(&line, "); captured is 0");
    line_end(&line);
}

void https_line_dropped(uint16_t system, uint16_t kind, const char *why) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    (void)core_buf_init(&line, storage, sizeof storage);
    put_text(&line, "https: a request of system ");
    core_buf_put_u64(&line, system);
    put_text(&line, " kind ");
    core_buf_put_u64(&line, kind);
    put_text(&line, " was dropped: ");
    put_text(&line, why);
    line_end(&line);
}

void https_line_malformed(uint16_t system) {
    char storage[HTTPS_LINE_BYTES];
    core_buf_t line;
    (void)core_buf_init(&line, storage, sizeof storage);
    put_text(&line, "https: a request of system ");
    core_buf_put_u64(&line, system);
    put_text(&line, " is malformed; answered as no secret");
    line_end(&line);
}
