#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/loggen/smoke_case.h"
#include "tools/loggen/smoke_transcript.h"
#include "tools/parity/case/case.h"
#include "tools/parity/new/parity_new.h"

enum { NEW_FILES = 8, NEW_STORE = PARITY_NEW_KIT_DATA + 65536, NEW_TRANSCRIPT = 262144, NEW_WHY = 1024 };

static simfs_t files;
static parity_new_runner runner;
static case_file parsed;
static _Alignas(16) unsigned char store[NEW_STORE];
static char transcript_room[NEW_TRANSCRIPT];
static char why_room[NEW_WHY];

static bool run_smoke(core_buf_t *transcript) {
    core_buf_t why;
    core_str_t text = {(const char *)golden_smoke_case, golden_smoke_case_len};
    if (!core_buf_init(&why, why_room, sizeof why_room) || !core_buf_init(transcript, transcript_room, sizeof transcript_room)) {
        return false;
    }
    if (!simfs_init(&files, store, sizeof store, NEW_FILES, PARITY_NEW_KIT_DATA) || case_read(&parsed, text, &why) != CASE_OK) {
        return false;
    }
    parity_new_prepare(&runner, simfs_port(&files), (parity_new_bodies){NULL, NULL});
    return parity_new_run(&runner, &parsed, transcript) == PARITY_NEW_OK;
}

static void t_the_new_runner_gives_the_golden_transcript(ctest_t *test) {
    core_buf_t transcript;
    CHECK(test, run_smoke(&transcript));
    CHECK_EQ_U64(test, core_buf_len(&transcript), golden_smoke_transcript_len);
    CHECK(test, memcmp(core_buf_cstr(&transcript), golden_smoke_transcript, golden_smoke_transcript_len) == 0);
}

CTEST_SUITE("loggen_smoke_new", {"the_new_runner_gives_the_golden_transcript", t_the_new_runner_gives_the_golden_transcript})
