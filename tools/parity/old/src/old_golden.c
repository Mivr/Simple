#include "tools/parity/old/src/old_internal.h"

enum { GOLDEN_MODE = 0644 };

static const char tools_list_name[] = "tools_list.json";
static const char initialize_name[] = "initialize.json";

parity_old_rc old_write_file(ports_kfs_t files, const char *name, core_str_t bytes) {
    ports_kfs_err_t result = files.ops->replace(files.ctx, core_str_from_cstr(name), bytes.ptr, bytes.len, GOLDEN_MODE);
    return result == PORTS_KFS_OK ? PARITY_OLD_OK : PARITY_OLD_E_WRITE;
}

static parity_old_rc golden_ask(parity_old_runner *runner, old_ask_kind kind, ports_kfs_t golden, const char *name) {
    old_ask ask = {kind, CASE_AS_NONE, {NULL, 0}, {NULL, 0}, {NULL, 0}};
    bool is_error = true;
    parity_old_rc result = old_ask_server(runner, &ask, &is_error);
    if (result != PARITY_OLD_OK) {
        return result;
    }
    return is_error ? PARITY_OLD_E_OPEN : old_write_file(golden, name, core_buf_str(&runner->text));
}

parity_old_rc parity_old_golden(parity_old_runner *runner, ports_kfs_t golden, ports_kfs_t rows) {
    parity_old_rc result;
    if (runner == NULL || golden.ops == NULL || rows.ops == NULL) {
        return PARITY_OLD_E_ARG;
    }
    runner->file = NULL;
    runner->queued = 0;
    result = old_start(runner, PARITY_OLD_GOLDEN_TIME);
    if (result == PARITY_OLD_OK) {
        result = golden_ask(runner, OLD_ASK_TOOLS_LIST, golden, tools_list_name);
    }
    if (result == PARITY_OLD_OK) {
        result = golden_ask(runner, OLD_ASK_INITIALIZE, golden, initialize_name);
    }
    return result == PARITY_OLD_OK ? old_write_rows(runner, rows) : result;
}
