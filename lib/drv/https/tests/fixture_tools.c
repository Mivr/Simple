#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lib/drv/https/tests/fixture.h"

static char lines[FX_LINES_BYTES];
static int saved_error = -1;
static int lines_file = -1;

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
    const char *directory = getenv("TMPDIR");
    static char name[512];
    size_t used = 0;
    memset(lines, 0, sizeof lines);
    if (directory == NULL || strlen(directory) > sizeof name - 32) directory = "/tmp";
    used = strlen(directory);
    memcpy(name, directory, used);
    memcpy(name + used, "/https-lines", sizeof "/https-lines");
    lines_file = open(name, O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (lines_file < 0) return;
    (void)unlink(name);
    saved_error = dup(STDERR_FILENO);
    (void)dup2(lines_file, STDERR_FILENO);
}

const char *fx_lines_end(void) {
    ssize_t got = 0;
    if (lines_file < 0 || saved_error < 0) return lines;
    (void)dup2(saved_error, STDERR_FILENO);
    (void)close(saved_error);
    if (lseek(lines_file, 0, SEEK_SET) == 0) got = read(lines_file, lines, sizeof lines - 1u);
    if (got > 0) lines[got] = '\0';
    (void)close(lines_file);
    lines_file = -1;
    saved_error = -1;
    return lines;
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
