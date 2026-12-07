#include <string.h>

#include "lib/sim/simfs/simfs.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { FILES = 4, DATA = 1 << 19, STORE = DATA + (1 << 16) };

static hub_t hub_state;
static _Alignas(64) unsigned char memory_state[DUMP_OLD_MEMORY_BYTES];
static simfs_t sim_state;
static _Alignas(16) unsigned char store_state[STORE];
static dump_old_writer writer_state;
static dump_old_report report_state;

static ports_kfs_t directory(void) {
    return simfs_port(&sim_state);
}

void dump_old_fx_start(void) {
    dump_old_fx_reset();
    memset(&report_state, 0, sizeof report_state);
    simfs_init(&sim_state, store_state, simfs_storage_bytes(FILES, DATA), FILES, DATA);
}

bool fx_seal(void) {
    return fx_write_log(directory());
}

dump_old_rc dump_old_fx_run(unsigned families) {
    dump_old_config config = {&hub_state, memory_state, sizeof memory_state, directory(), fx_sink(), &writer_state};
    fx_clear_lines();
    dump_old_families(&writer_state, families);
    return dump_old_run(&config, &report_state);
}

size_t fx_log_image(unsigned char *into, size_t capacity) {
    size_t size = 0;
    ports_kfs_t files = directory();
    return files.ops->read_all(files.ctx, app_log_name(), into, capacity, &size) == PORTS_KFS_OK ? size : 0;
}

const dump_old_report *fx_report(void) {
    return &report_state;
}
