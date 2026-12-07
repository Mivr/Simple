#include <string.h>

#include "ctest/ctest.h"
#include "tools/loggen/loggen.h"
#include "tools/parity/case/case.h"

enum { FILE_ROOM = LOGGEN_FILE_BYTES + 1, WHY_ROOM = 1024, FILL_FILES = 10, FILL_STEPS = 36753 };

static loggen_t generator;
static case_file parsed;
static char file_room[FILE_ROOM];
static char why_room[WHY_ROOM];
static char first_text[FILE_ROOM];
static char second_text[FILE_ROOM];
static char third_text[FILE_ROOM];

static bool read_file(core_buf_t *file) {
    core_buf_t why;
    core_buf_init(&why, why_room, sizeof why_room);
    return case_read(&parsed, core_buf_str(file), &why) == CASE_OK;
}

static loggen_rc next_file(core_buf_t *file) {
    core_buf_init(file, file_room, sizeof file_room);
    return loggen_next_file(&generator, file);
}

static uint32_t count_lines_starting(const core_buf_t *file, const char *start) {
    uint32_t total = 0;
    size_t width = strlen(start);
    const char *line = core_buf_cstr(file);
    while (line != NULL && *line != '\0') {
        total += strncmp(line, start, width) == 0 ? 1u : 0u;
        line = strchr(line, '\n');
        line = line == NULL ? NULL : line + 1;
    }
    return total;
}

static void t_writes_n_days_of_cases(ctest_t *test) {
    loggen_config config = {7, 3, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    core_buf_t file;
    CHECK(test, loggen_start(&generator, &config));
    CHECK_EQ_I64(test, next_file(&file), LOGGEN_OK);
    CHECK(test, read_file(&file));
    CHECK_EQ_U64(test, count_lines_starting(&file, "at "), 4);
    CHECK_EQ_U64(test, count_lines_starting(&file, "ticks 600"), 3);
    CHECK(test, parsed.step_count > 100u);
    CHECK_EQ_I64(test, next_file(&file), LOGGEN_DONE);
    CHECK_EQ_U64(test, loggen_files_made(&generator), 1);
}

static void t_four_hundred_days_make_a_chain(ctest_t *test) {
    loggen_config config = {7, 400, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    core_buf_t file;
    uint32_t steps = 0;
    CHECK(test, loggen_start(&generator, &config));
    while (next_file(&file) == LOGGEN_OK) {
        CHECK(test, read_file(&file));
        CHECK(test, parsed.step_count <= 4096u);
        CHECK(test, core_buf_len(&file) <= 1048576u);
        steps += parsed.step_count;
    }
    CHECK(test, loggen_files_made(&generator) >= 2u);
    CHECK(test, steps > 4096u);
}

static void t_a_fill_chain_fits_the_case_limits(ctest_t *test) {
    loggen_config config = {1, 0, LOGGEN_FILL, LOGGEN_ALL_STAGES};
    core_buf_t file;
    uint32_t steps = 0;
    CHECK(test, loggen_start(&generator, &config));
    while (next_file(&file) == LOGGEN_OK) {
        CHECK(test, read_file(&file));
        CHECK(test, parsed.step_count <= 4096u);
        steps += parsed.step_count;
    }
    CHECK_EQ_U64(test, loggen_files_made(&generator), FILL_FILES);
    CHECK_EQ_U64(test, steps, FILL_STEPS);
}

static void t_the_case_id_names_seed_variant_and_file(ctest_t *test) {
    loggen_config config = {42, 1, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    core_buf_t file;
    CHECK(test, loggen_start(&generator, &config));
    CHECK_EQ_I64(test, next_file(&file), LOGGEN_OK);
    CHECK(test, strncmp(core_buf_cstr(&file), "case loggen-42-normal-0001\nat 1799900000\n", 41) == 0);
}

static size_t generate_text(uint64_t seed, char *into, size_t capacity) {
    loggen_config config = {seed, 5, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    core_buf_t file;
    if (!loggen_start(&generator, &config) || next_file(&file) != LOGGEN_OK || core_buf_len(&file) >= capacity) {
        return 0;
    }
    memcpy(into, core_buf_cstr(&file), core_buf_len(&file) + 1u);
    return core_buf_len(&file);
}

static void t_same_seed_same_files(ctest_t *test) {
    size_t first = generate_text(11, first_text, sizeof first_text);
    size_t second = generate_text(11, second_text, sizeof second_text);
    size_t other = generate_text(12, third_text, sizeof third_text);
    CHECK(test, first > 1000u);
    CHECK_EQ_U64(test, first, second);
    CHECK(test, memcmp(first_text, second_text, first) == 0);
    CHECK(test, other != first || memcmp(first_text, third_text, first) != 0);
}

static void t_a_bad_configuration_is_refused(ctest_t *test) {
    loggen_config none_days = {1, 0, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    loggen_config many_days = {1, 3651, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    loggen_config bad_variant = {1, 1, (loggen_variant)7, LOGGEN_ALL_STAGES};
    CHECK(test, !loggen_start(&generator, &none_days));
    CHECK(test, !loggen_start(&generator, &many_days));
    CHECK(test, !loggen_start(&generator, &bad_variant));
    CHECK(test, !loggen_start(NULL, &none_days));
    CHECK(test, !loggen_start(&generator, NULL));
}

CTEST_SUITE("loggen_files",
            {"writes_n_days_of_cases", t_writes_n_days_of_cases},
            {"four_hundred_days_make_a_chain", t_four_hundred_days_make_a_chain},
            {"a_fill_chain_fits_the_case_limits", t_a_fill_chain_fits_the_case_limits},
            {"the_case_id_names_seed_variant_and_file", t_the_case_id_names_seed_variant_and_file},
            {"same_seed_same_files", t_same_seed_same_files},
            {"a_bad_configuration_is_refused", t_a_bad_configuration_is_refused})
