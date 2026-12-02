#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

enum { FILE_COPY_BYTES = 256 * 1024 };

static unsigned char first_file[FILE_COPY_BYTES];
static unsigned char second_file[FILE_COPY_BYTES];

static uint64_t first_difference(uint64_t first_size, uint64_t second_size) {
    uint64_t shorter = first_size < second_size ? first_size : second_size;
    for (uint64_t offset = 0; offset < shorter; offset++) {
        if (first_file[offset] != second_file[offset]) return offset;
    }
    return first_size == second_size ? UINT64_MAX : shorter;
}

static uint64_t run_and_copy(unsigned char *into, int32_t first_amount) {
    uint64_t size = 0;
    exit_reset();
    exit_scenario[EXIT_ASKS - 1u].amount = first_amount;
    if (exit_open_app(&demo_application, NULL) != EVHOST_OK) return 0;
    if (exit_push_all(exit_scenario, EXIT_ASKS) != EXIT_ASKS) return 0;
    if (exit_run_idle(NULL) != EVHOST_IDLE) return 0;
    evhost_close(&exit_host);
    if (!exit_file_read(into, FILE_COPY_BYTES, &size)) return 0;
    return size;
}

static void t_same_inputs_write_the_same_file(ctest_t *test) {
    int32_t amount;
    uint64_t first_size;
    uint64_t second_size;
    exit_scenario_build();
    amount = exit_scenario[EXIT_ASKS - 1u].amount;
    first_size = run_and_copy(first_file, amount);
    second_size = run_and_copy(second_file, amount);
    CHECK(test, first_size > RAWFILE_HEADER_BYTES);
    CHECK_EQ_U64(test, first_difference(first_size, second_size), UINT64_MAX);
}

static void t_same_inputs_check_changed_input_is_caught(ctest_t *test) {
    int32_t amount;
    uint64_t first_size;
    uint64_t second_size;
    exit_scenario_build();
    amount = exit_scenario[EXIT_ASKS - 1u].amount;
    first_size = run_and_copy(first_file, amount);
    second_size = run_and_copy(second_file, amount == 0 ? 1 : -amount);
    CHECK(test, first_size > RAWFILE_HEADER_BYTES);
    CHECK(test, first_difference(first_size, second_size) != UINT64_MAX);
    CHECK(test, first_difference(first_size, second_size) > RAWFILE_HEADER_BYTES);
}

CTEST_SUITE("same_inputs", {"same_inputs_write_the_same_file", t_same_inputs_write_the_same_file},
            {"same_inputs_check_changed_input_is_caught", t_same_inputs_check_changed_input_is_caught})
