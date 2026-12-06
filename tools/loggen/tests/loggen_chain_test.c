#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/loggen/loggen.h"
#include "tools/loggen/tests/loggenkit.h"

enum { IMAGE_BYTES = 4194304, TEXT_BYTES = 262144 };

static unsigned char first_image[IMAGE_BYTES];
static unsigned char second_image[IMAGE_BYTES];
static char whole_text[TEXT_BYTES];
static char first_text[TEXT_BYTES];
static char second_text[TEXT_BYTES];
static loggen_t generator;
static char file_room[LOGGEN_FILE_BYTES + 1];

static bool one_day_file(uint32_t days) {
    loggen_config config = {31, days, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    core_buf_t file;
    core_buf_init(&file, file_room, sizeof file_room);
    if (!loggen_start(&generator, &config) || loggen_next_file(&generator, &file) != LOGGEN_OK || core_buf_len(&file) >= TEXT_BYTES) {
        return false;
    }
    memcpy(whole_text, core_buf_cstr(&file), core_buf_len(&file) + 1u);
    return true;
}

static bool split_whole_text(void) {
    const char *day_zero = strstr(strstr(whole_text, "\nat ") + 1, "\nat ");
    const char *second_day = day_zero == NULL ? NULL : strstr(day_zero + 1, "\nat ");
    size_t head = second_day == NULL ? 0 : (size_t)(second_day - whole_text) + 1u;
    const char *clock_line = whole_text + head;
    size_t clock_bytes;
    if (head == 0) {
        return false;
    }
    memcpy(first_text, whole_text, head);
    first_text[head] = '\0';
    clock_bytes = (size_t)(strchr(clock_line, '\n') - clock_line) + 1u;
    snprintf(second_text, sizeof second_text, "case loggen-31-normal-0002\n%s", clock_line);
    return clock_bytes > 3u;
}

static size_t run_single(void) {
    if (!loggenkit_fresh() || !loggenkit_run_text(whole_text, strlen(whole_text))) {
        return 0;
    }
    return loggenkit_log_image(first_image, IMAGE_BYTES);
}

static size_t run_chained(void) {
    if (!loggenkit_fresh() || !loggenkit_run_text(first_text, strlen(first_text))) {
        return 0;
    }
    if (!loggenkit_run_text(second_text, strlen(second_text))) {
        return 0;
    }
    return loggenkit_log_image(second_image, IMAGE_BYTES);
}

static void t_a_chain_of_two_files_equals_one_file(ctest_t *test) {
    size_t single;
    size_t chained;
    CHECK(test, one_day_file(2));
    CHECK(test, split_whole_text());
    single = run_single();
    chained = run_chained();
    CHECK(test, single > 450000u);
    CHECK_EQ_U64(test, chained, single);
    CHECK(test, memcmp(first_image, second_image, single) == 0);
}

CTEST_SUITE("loggen_chain", {"a_chain_of_two_files_equals_one_file", t_a_chain_of_two_files_equals_one_file})
