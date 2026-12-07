#include <stdio.h>
#include <string.h>

#include "tools/loggen/loggen.h"
#include "tools/loggen/loggen_program.h"
#include "tools/loggen/src/loggen_format.h"

enum { PATH_BYTES = 4096, NUMBER_DIGITS_MAX = 19, DECIMAL_BASE = 10 };

static loggen_t generator;
static char file_room[LOGGEN_FILE_BYTES + 1];
static char path_room[PATH_BYTES];

static bool parse_number(const char *text, uint64_t *value) {
    uint64_t result = 0;
    size_t length = strlen(text);
    if (length == 0 || length > NUMBER_DIGITS_MAX) {
        return false;
    }
    for (size_t place = 0; place < length; place++) {
        if (text[place] < '0' || text[place] > '9') {
            return false;
        }
        result = result * DECIMAL_BASE + (uint64_t)(text[place] - '0');
    }
    *value = result;
    return true;
}

static bool parse_variant(const char *text, loggen_variant *variant) {
    if (strcmp(text, "normal") == 0) {
        *variant = LOGGEN_NORMAL;
        return true;
    }
    if (strcmp(text, "fill") == 0) {
        *variant = LOGGEN_FILL;
        return true;
    }
    return false;
}

static bool parse_arguments(char **arguments, loggen_config *config) {
    uint64_t days = 0;
    memset(config, 0, sizeof *config);
    if (!parse_number(arguments[1], &config->seed) || !parse_number(arguments[2], &days) || days > LOGGEN_MAX_DAYS) {
        return false;
    }
    config->days = (uint32_t)days;
    return parse_variant(arguments[3], &config->variant);
}

static bool write_file(const char *directory, uint32_t number, const core_buf_t *file) {
    core_buf_t path;
    FILE *stream;
    bool written;
    core_buf_init(&path, path_room, sizeof path_room);
    core_buf_put_str(&path, core_str_from_cstr(directory));
    core_buf_put_char(&path, '/');
    loggen_put_padded(&path, number, 4);
    core_buf_put_str(&path, core_str_from_cstr(".case"));
    stream = core_buf_overflow(&path) ? NULL : fopen(core_buf_cstr(&path), "wb");
    if (stream == NULL) {
        return false;
    }
    written = fwrite(file->data, 1, core_buf_len(file), stream) == core_buf_len(file);
    return fclose(stream) == 0 && written;
}

static loggen_exit run_chain(const char *directory, core_buf_t *report) {
    core_buf_t file;
    loggen_rc result = LOGGEN_OK;
    while (result == LOGGEN_OK) {
        core_buf_init(&file, file_room, sizeof file_room);
        result = loggen_next_file(&generator, &file);
        if (result == LOGGEN_OK && !write_file(directory, loggen_files_made(&generator), &file)) {
            core_buf_put_str(report, core_str_from_cstr("loggen: cannot write a case file\n"));
            return LOGGEN_EXIT_USAGE;
        }
    }
    if (result != LOGGEN_DONE) {
        core_buf_put_str(report, core_str_from_cstr("loggen: a case file did not fit\n"));
        return LOGGEN_EXIT_FAIL;
    }
    core_buf_put_u64(report, loggen_files_made(&generator));
    core_buf_put_str(report, core_str_from_cstr(" case files\n"));
    return LOGGEN_EXIT_OK;
}

loggen_exit loggen_program(int count, char **arguments, core_buf_t *report) {
    loggen_config config;
    if (count != 5 || !parse_arguments(arguments, &config) || !loggen_start(&generator, &config)) {
        core_buf_put_str(report, core_str_from_cstr("usage: loggen <seed> <days> <normal|fill> <output directory>\n"));
        return LOGGEN_EXIT_USAGE;
    }
    return run_chain(arguments[4], report);
}
