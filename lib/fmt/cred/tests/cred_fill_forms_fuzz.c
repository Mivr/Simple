#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { CAP_STEP = 128, HEADER = 2, MOSTS = 8 };

static const uint32_t g_all_bits = 0xFFFFFFFFu;

static const uint32_t g_mosts[MOSTS] = {CRED_PATH_MAX,  CRED_AUTHORIZATION_MAX, CRED_BODY_MAX, 1, 32, 64, 0,
                                        CRED_BODY_MAX + 1};
static const credfx_secret g_secrets[] = {{"A", "SecretValueA", "host.example", false},
                                          {"B", "0123456789abcdef", "host.example", false},
                                          {"data.ses", "TakenValue", "host.example", true},
                                          {"C", "\xc3\xa9\x01\"\\", "host.example", false},
                                          {"D", "SecretValueD", "other.example", false}};
static const credfx_store g_store = {g_secrets, 5, "host.example"};
static credfx_filled g_plain;
static credfx_filled g_marked;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool same_fill(void) {
    return credfx_same_layout(&g_plain, &g_marked) && memcmp(g_plain.storage, g_marked.storage, sizeof g_plain.storage) == 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    cred_source source = credfx_source(&g_store);
    core_str_t template_bytes;
    size_t cap;
    uint32_t most;
    uint32_t forms = g_all_bits;
    cred_rc plain_rc;
    cred_rc marked_rc;
    if (size < HEADER) {
        return 0;
    }
    cap = (size_t)data[0] * CAP_STEP + 1;
    most = g_mosts[data[1] % MOSTS];
    template_bytes = (core_str_t){(const char *)data + HEADER, size - HEADER};
    credfx_prepare(&g_plain, cap, most);
    credfx_prepare(&g_marked, cap, most);
    plain_rc = cred_fill(template_bytes, &source, &g_plain.filled);
    marked_rc = cred_fill_forms(template_bytes, &source, &g_marked.filled, &forms);
    require(plain_rc == marked_rc && same_fill());
    require(marked_rc == CRED_OK || forms == 0);
    require(g_marked.filled.spans >= CRED_SEGMENTS || (forms >> g_marked.filled.spans) == 0);
    return 0;
}
