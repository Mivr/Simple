#include <string.h>

#include "ctest/ctest.h"
#include "tools/loggen/tests/loggenkit.h"
#include "tools/loggen/smoke_case.h"
#include "tools/loggen/smoke_transcript.h"

enum { SMOKE_SEED = 7, SMOKE_DAYS = 4, SMOKE_MASK = 13 };

static loggen_t generator;
static char room[LOGGEN_FILE_BYTES + 1];

static void t_the_generator_makes_the_committed_case(ctest_t *test) {
    loggen_config config = {SMOKE_SEED, SMOKE_DAYS, LOGGEN_NORMAL, SMOKE_MASK};
    core_buf_t file;
    core_buf_init(&file, room, sizeof room);
    CHECK(test, loggen_start(&generator, &config));
    CHECK(test, loggen_next_file(&generator, &file) == LOGGEN_OK);
    CHECK_EQ_U64(test, core_buf_len(&file), golden_smoke_case_len);
    CHECK(test, memcmp(core_buf_cstr(&file), golden_smoke_case, golden_smoke_case_len) == 0);
}

static void t_the_old_runner_gives_the_golden_transcript(ctest_t *test) {
    CHECK(test, loggenkit_fresh_empty());
    CHECK(test, loggenkit_run_text((const char *)golden_smoke_case, golden_smoke_case_len));
    CHECK_EQ_U64(test, strlen(loggenkit_transcript()), golden_smoke_transcript_len);
    CHECK(test, memcmp(loggenkit_transcript(), golden_smoke_transcript, golden_smoke_transcript_len) == 0);
}

CTEST_SUITE("loggen_smoke_old",
            {"the_generator_makes_the_committed_case", t_the_generator_makes_the_committed_case},
            {"the_old_runner_gives_the_golden_transcript", t_the_old_runner_gives_the_golden_transcript})
