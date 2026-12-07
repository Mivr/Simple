#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/echo.h"
#include "apps/demo/root/tests/kit.h"
#include "lib/base/core/buf.h"
#include "lib/drv/https/https.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"

enum {
    FRONT_NUMBER = KIT_FRONT + 1,
    CREDENTIALS_BYTES = 1024,
    BLOB_BODY_BYTES = HTTPS_INLINE_MAX + 100,
    FILE_BYTES = 4194304,
    RUN_BYTES = 8,
    LISTED = 8
};

const char ECHO_TOKEN[] = "Zq7Lw2Rx9Tn4Vb6Hc1Kd8Mf3Pg5Js0Ya7Ue2Wi4";
const char ECHO_HEX[] = "4f1c9a7e2b6d0835c7e9a1f4b2d6083e";

static const char KEYS_PATH[] = "/cdn-cgi/access/certs";
static char credentials[CREDENTIALS_BYTES];
static char body[BLOB_BODY_BYTES + 1];
static unsigned char file_bytes[FILE_BYTES];

typedef struct echo_walk {
    uint32_t answered;
    uint32_t refused;
    uint32_t stored;
} echo_walk;

static bool credentials_made(void) {
    core_buf_t text;
    core_str_t host = hostsim_issuer_host();
    if (!core_buf_init(&text, credentials, sizeof credentials - 1u)) return false;
    core_buf_put_str(&text, core_str_from_cstr("ACCESS_ISSUER="));
    core_buf_put_str(&text, hostsim_setting("issuer"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_AUDIENCE="));
    core_buf_put_str(&text, hostsim_setting("audience"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_READER_CLIENT_ID="));
    core_buf_put_str(&text, hostsim_setting("reader_client_id"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_MODE=enforce\nSAMPLE_TOKEN="));
    core_buf_put_str(&text, core_str_from_cstr(ECHO_TOKEN));
    core_buf_put_str(&text, core_str_from_cstr("\nSAMPLE_TOKEN_HOSTS="));
    core_buf_put_str(&text, host);
    core_buf_put_str(&text, core_str_from_cstr("\nSAMPLE_KEY="));
    core_buf_put_str(&text, core_str_from_cstr(ECHO_HEX));
    core_buf_put_str(&text, core_str_from_cstr("\nSAMPLE_KEY_HOSTS="));
    core_buf_put_str(&text, host);
    core_buf_put_char(&text, '\n');
    return !core_buf_overflow(&text);
}

static core_str_t body_made(const char *echo, echo_size size) {
    core_buf_t text;
    size_t wanted = size == ECHO_FOR_A_BLOB ? BLOB_BODY_BYTES : 0;
    memset(body, 0, sizeof body);
    if (!core_buf_init(&text, body, BLOB_BODY_BYTES)) return (core_str_t){NULL, 0};
    core_buf_put_str(&text, core_str_from_cstr("{\"error\":\"bad token "));
    core_buf_put_str(&text, core_str_from_cstr(echo));
    core_buf_put_str(&text, core_str_from_cstr("\",\"pad\":\""));
    while (core_buf_len(&text) + 2u < wanted) core_buf_put_char(&text, '.');
    core_buf_put_str(&text, core_str_from_cstr("\"}"));
    return (core_str_t){body, core_buf_len(&text)};
}

static bool echoed_run(const char *echo, echo_size size) {
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = {KEYS_PATH, sizeof KEYS_PATH - 1u},
                             .body = body_made(echo, size), .status = 200, .outcome = HTTPS_ANSWERED,
                             .exchanged = 1};
    if (!credentials_made() || !kit_bare_with(&demo_root_config, credentials)) return false;
    if (hostsim_rule_add(&kit_sim, &answer) != 1) return false;
    return hostsim_start(&kit_sim) == HOSTSIM_RUNNING && kit_quiet() && kit_stopped();
}

static bool sort(void *context, const kit_record *record) {
    echo_walk *walk = context;
    outcall_answered answered;
    if (record->system != FRONT_NUMBER) return true;
    walk->stored += record->kind == MCP_IO_BLOB_STORED ? 1u : 0u;
    if (record->kind != MCP_OUTCALL_ANSWERED || record->payload_bytes < sizeof answered) return true;
    memcpy(&answered, record->payload, sizeof answered);
    walk->answered++;
    walk->refused += answered.outcome == HTTPS_BAD_ANSWER && record->payload_bytes == sizeof answered &&
                             answered.body_bytes == 0 && answered.in_blob == 0 ? 1u : 0u;
    return true;
}

static uint32_t blob_files(void) {
    ports_kfs_t files = hostsim_files(&kit_sim, HOSTSIM_PLACE_BLOBS);
    static ports_kfs_dirent_t listed[LISTED];
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, (core_str_t){"", 0}, listed, LISTED, &count, &more) != PORTS_KFS_OK) return UINT32_MAX;
    return more ? UINT32_MAX : count;
}

static unsigned char folded(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z' ? (unsigned char)(byte + ('a' - 'A')) : byte;
}

static bool window_at(const unsigned char *place, const char *secret) {
    for (uint32_t index = 0; index < RUN_BYTES; index++) {
        if (folded(place[index]) != folded((unsigned char)secret[index])) return false;
    }
    return true;
}

static bool holds_a_run(const unsigned char *bytes, size_t len, const char *secret) {
    size_t secret_len = strlen(secret);
    for (size_t start = 0; start + RUN_BYTES <= secret_len; start++) {
        for (size_t place = 0; place + RUN_BYTES <= len; place++) {
            if (window_at(bytes + place, secret + start)) return true;
        }
    }
    return false;
}

static bool file_holds_a_secret(void) {
    ports_kfs_t files = hostsim_files(&kit_sim, HOSTSIM_PLACE_DATA);
    size_t got = 0;
    core_str_t name = core_str_from_cstr("events.raw");
    if (files.ops->read_all(files.ctx, name, file_bytes, sizeof file_bytes, &got) != PORTS_KFS_OK) return true;
    return holds_a_run(file_bytes, got, ECHO_TOKEN) || holds_a_run(file_bytes, got, ECHO_HEX);
}

void echo_check(ctest_t *test, const char *echo, echo_size size) {
    echo_walk walk = {0, 0, 0};
    CHECK(test, echoed_run(echo, size));
    CHECK(test, demo_root_kit_records(sort, &walk));
    CHECK(test, walk.answered >= 1 && walk.refused == walk.answered);
    CHECK_EQ_U64(test, walk.stored, 0);
    CHECK_EQ_U64(test, blob_files(), 0);
    CHECK(test, !file_holds_a_secret());
    CHECK(test, demo_root_kit_said(ECHO_TOKEN) == 0 && demo_root_kit_said(ECHO_HEX) == 0);
    CHECK(test, kit_keys() == NULL);
    CHECK(test, kit_replays_same());
}
