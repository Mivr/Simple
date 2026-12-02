#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { PATTERN = 0x5A, CAP_STEP = 64 };

static const credfx_secret g_secrets[] = {{"A", "SecretValueA", "host.example", false},
                                          {"B", "0123456789abcdef", "host.example", false},
                                          {"ses", "TakenValue", "host.example", true},
                                          {"C", "\xc3\xa9\x01\"\\", "host.example", false},
                                          {"D", "SecretValueD", "other.example", false}};
static const credfx_store g_store = {g_secrets, 5, "host.example"};
static char g_storage[CREDFX_OUT_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool known_rc(cred_rc verdict) {
    return verdict == CRED_OK || verdict == CRED_MALFORMED || verdict == CRED_NO_SECRET || verdict == CRED_TOO_LONG;
}

static void check_result(cred_rc verdict, const core_buf_t *buf, size_t cap, core_str_t template_bytes) {
    size_t used = core_buf_len(buf);
    bool literal_d = template_bytes.ptr != NULL && credfx_holds(template_bytes.ptr, template_bytes.len, "SecretValueD");
    require(known_rc(verdict));
    require(verdict == CRED_OK || used == 0);
    require(used <= CRED_OUT_MAX);
    require(credfx_zero_after(g_storage, used, cap));
    require(literal_d || !credfx_holds(g_storage, cap, "SecretValueD"));
    require(verdict == CRED_OK || !credfx_holds(g_storage, cap, "SecretValueA"));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t buf;
    cred_source source = credfx_source(&g_store);
    size_t cap = size > 0 ? (size_t)data[0] * CAP_STEP + 1 : sizeof g_storage - 1;
    core_str_t template_bytes = {size > 0 ? (const char *)data + 1 : NULL, size > 0 ? size - 1 : 0};
    cred_rc checked = cred_check(template_bytes);
    cred_rc verdict;
    memset(g_storage, PATTERN, sizeof g_storage);
    require(core_buf_init(&buf, g_storage, cap));
    verdict = cred_fill(template_bytes, &source, &buf);
    require(checked == CRED_OK || verdict == checked);
    check_result(verdict, &buf, cap, template_bytes);
    require((unsigned char)g_storage[cap] == PATTERN);
    return 0;
}
