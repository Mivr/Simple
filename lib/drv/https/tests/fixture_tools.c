#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/tests/fixture.h"

static char lines[FX_LINES_BYTES];
static size_t lines_used;
static bool lines_open;

void fx_template_begin(fx_template *built) {
    memset(built, 0, sizeof *built);
    (void)core_buf_init(&built->buf, (char *)built->bytes, sizeof built->bytes);
    built->writer.out = &built->buf;
}

core_str_t fx_template_end(fx_template *built) {
    if (core_buf_overflow(&built->buf) || built->writer.depth != 0) return (core_str_t){NULL, 0};
    return core_buf_str(&built->buf);
}

core_str_t fx_literal(fx_template *built, const char *text) {
    fx_template_begin(built);
    if (text[0] != '\0') cred_put_literal(&built->writer, core_str_from_cstr(text));
    return fx_template_end(built);
}

core_str_t fx_secret(fx_template *built, const char *name) {
    fx_template_begin(built);
    cred_put_name(&built->writer, CRED_SECRET, core_str_from_cstr(name));
    return fx_template_end(built);
}

core_str_t fx_taken(fx_template *built, const char *name) {
    fx_template_begin(built);
    cred_put_name(&built->writer, CRED_TAKEN, core_str_from_cstr(name));
    return fx_template_end(built);
}

void fx_lines_begin(void) {
    memset(lines, 0, sizeof lines);
    lines_used = 0;
    lines_open = true;
}

const char *fx_lines_end(void) {
    lines_open = false;
    return lines;
}

void https_fx_say(void *context, bool error, core_str_t line) {
    (void)context;
    (void)error;
    if (!lines_open || line.len + 1u > sizeof lines - 1u - lines_used) return;
    memcpy(lines + lines_used, line.ptr, line.len);
    lines_used += line.len;
    lines[lines_used++] = '\n';
}

bool fx_driver_holds(core_str_t secret) {
    return fx_holds_run((const unsigned char *)&fx_driver, sizeof fx_driver, secret);
}

static bool zero_bytes(const unsigned char *bytes, size_t len) {
    static const unsigned char zeros[4096];
    for (size_t done = 0; done < len; done += sizeof zeros) {
        size_t chunk = len - done < sizeof zeros ? len - done : sizeof zeros;
        if (memcmp(bytes + done, zeros, chunk) != 0) return false;
    }
    return true;
}

bool fx_index_zero(void) {
    return zero_bytes((const unsigned char *)&fx_driver.index, sizeof fx_driver.index);
}

bool fx_work_zero(void) {
    return zero_bytes(fx_driver.work, sizeof fx_driver.work) && zero_bytes(fx_driver.answer, sizeof fx_driver.answer);
}
