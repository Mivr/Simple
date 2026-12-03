#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/parity/golden/initialize.h"
#include "tools/parity/golden/tools_list.h"
#include "tools/parity/old/tests/oldkit.h"

enum { GOLDEN_FILES = 32, GOLDEN_DATA = 2097152, GOLDEN_STORE = GOLDEN_DATA + 65536, READ_BYTES = 262144 };

static simfs_t golden;
static simfs_t rows;
static _Alignas(16) unsigned char golden_store[GOLDEN_STORE];
static _Alignas(16) unsigned char rows_store[GOLDEN_STORE];
static char read_room[READ_BYTES];

static bool fresh(simfs_t *files, unsigned char *store) {
    size_t need = simfs_storage_bytes(GOLDEN_FILES, GOLDEN_DATA);
    return need <= GOLDEN_STORE && simfs_init(files, store, need, GOLDEN_FILES, GOLDEN_DATA);
}

static core_str_t read_file(simfs_t *files, const char *name) {
    ports_kfs_t port = simfs_port(files);
    size_t length = 0;
    if (port.ops->read_all(port.ctx, core_str_from_cstr(name), read_room, sizeof read_room, &length) != PORTS_KFS_OK) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){read_room, length};
}

static bool same(core_str_t written, const unsigned char *bytes, size_t length) {
    return written.ptr != NULL && written.len == length && memcmp(written.ptr, bytes, length) == 0;
}

static void t_writes_golden_tools_list_and_initialize(ctest_t *test) {
    CHECK(test, oldkit_fresh_files() && fresh(&golden, golden_store) && fresh(&rows, rows_store));
    oldkit_prepare();
    CHECK_EQ_I64(test, parity_old_golden(oldkit_runner(), simfs_port(&golden), simfs_port(&rows)), PARITY_OLD_OK);
    CHECK(test, same(read_file(&golden, "tools_list.json"), golden_tools_list, golden_tools_list_len));
    CHECK(test, same(read_file(&golden, "initialize.json"), golden_initialize, golden_initialize_len));
    CHECK_EQ_U64(test, golden_tools_list_len, 61272);
    CHECK(test, core_str_find((core_str_t){(const char *)golden_initialize, golden_initialize_len},
                              core_str_from_cstr("\"serverInfo\":{\"name\":\"simple-club\",\"version\":\"0.2.0\"}")) != CORE_NPOS);
    CHECK(test, core_str_starts_with((core_str_t){(const char *)golden_tools_list, golden_tools_list_len},
                                     core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"tools\":[{\"name\":\"calendar\"")));
    CHECK_EQ_I64(test, parity_old_golden(NULL, simfs_port(&golden), simfs_port(&rows)), PARITY_OLD_E_ARG);
}

CTEST_SUITE("old_golden", {"writes_golden_tools_list_and_initialize", t_writes_golden_tools_list_and_initialize})
