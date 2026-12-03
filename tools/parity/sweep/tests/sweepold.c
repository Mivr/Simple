#include "tools/parity/sweep/tests/sweepkit.h"
#include "tools/parity/sweep/tests/sweepold.h"

enum { KIT_FILES = 8, KIT_DATA = 16777216, KIT_STORE = KIT_DATA + 65536, KIT_TRANSCRIPT = 4194304, KIT_WHY = 1024 };

static parity_old_runner runner;
static case_file file;
static simfs_t sim;
static _Alignas(16) unsigned char store[KIT_STORE];
static char transcript_room[KIT_TRANSCRIPT];
static char why_room[KIT_WHY];
static core_buf_t transcript;

static bool read_body(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    (void)path;
    (void)into;
    return false;
}

static bool open_files(void) {
    size_t need = simfs_storage_bytes(KIT_FILES, KIT_DATA);
    return need != 0 && need <= sizeof store && simfs_init(&sim, store, need, KIT_FILES, KIT_DATA);
}

parity_old_rc sweepold_run(const char *name) {
    const char *text = sweepkit_case(name);
    core_buf_t why;
    if (text == NULL || !open_files() || !core_buf_init(&why, why_room, sizeof why_room)) {
        return PARITY_OLD_E_ARG;
    }
    if (!core_buf_init(&transcript, transcript_room, sizeof transcript_room) || case_read(&file, core_str_from_cstr(text), &why) != CASE_OK) {
        return PARITY_OLD_E_ARG;
    }
    parity_old_prepare(&runner, simfs_port(&sim), (parity_old_bodies){NULL, read_body});
    return parity_old_run(&runner, &file, &transcript);
}

const char *sweepold_transcript(void) {
    return core_buf_cstr(&transcript);
}

size_t sweepold_steps(void) {
    return file.step_count;
}

size_t sweepold_lines(void) {
    return sweepkit_lines(core_buf_cstr(&transcript), "");
}
