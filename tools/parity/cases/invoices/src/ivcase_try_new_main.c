#include <stdio.h>
#include <string.h>

#include "tools/parity/cases/invoices/ivcase_new.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, CASE_FILE_BYTES = 1048576 };

static ivcase_new_work work;
static char case_room[CASE_FILE_BYTES];

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

static bool seed_of(const char *name, ivcase_seed *seed) {
    for (int index = IVCASE_EMPTY; index <= IVCASE_FULL; index++) {
        if (strcmp(ivcase_seed_names[index], name) == 0) {
            *seed = (ivcase_seed)index;
            return true;
        }
    }
    return false;
}

static size_t read_case(const char *path) {
    FILE *stream = fopen(path, "rb");
    size_t length = 0;
    if (stream == NULL) {
        return 0;
    }
    length = fread(case_room, 1, sizeof case_room, stream);
    return fclose(stream) == 0 ? length : 0;
}

static void explain(const ivcase_new_work *run) {
    const convert_report *report = &run->runner.seeder.report;
    fprintf(stderr, "convert: result %d seq %llu type 0x%04x system %u kind %u field %s value %llu\n", (int)report->result,
            (unsigned long long)report->old_seq, (unsigned)report->old_type, (unsigned)report->system, (unsigned)report->kind,
            report->field == NULL ? "-" : report->field, (unsigned long long)report->value);
    fprintf(stderr, "runner: %s\n", parity_new_rc_text(run->run_result));
}

int main(int count, char **arguments) {
    ivcase_seed seed;
    ivcase_new_rc result;
    size_t length;
    ivcase_block block;
    if (count != 3 || !seed_of(arguments[2], &seed)) {
        return fail("usage: ivcase_try_new <case file> empty|typical|full", "", EXIT_USAGE);
    }
    length = read_case(arguments[1]);
    result = length == 0 ? IVCASE_NEW_ARG : ivcase_new_run_text(&work, seed, (core_str_t){case_room, length});
    if (result != IVCASE_NEW_OK) {
        explain(&work);
        return fail("the new side failed:", ivcase_new_rc_text(result), EXIT_FAILED);
    }
    block = ivcase_new_block(&work);
    printf("== transcript\n%.*s== dump\n%.*s", (int)block.transcript.len, block.transcript.ptr, (int)block.dump.len, block.dump.ptr);
    return 0;
}
