#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum {
    OPS = 8,
    CHANGES = 4,
    HEAD_BYTES = 4,
    EDIT_BYTES = 2,
    REAL_ARG = 1,
    ROUNDS_SHIFT = 3,
    PAGE_SHIFT = 4,
    FROM_INPUT_KEYS = 5,
    VALUE_ROOM = 512,
    SCRATCH_ROOM = 16384,
    SMALL_SCRATCH = 200,
    SMALL_STEP = 40,
    JDOM_ROOM = 262144,
    ARRIVAL_LATE = 1335,
    PARTY_TWO = 2,
    FILL = 0xA5
};

static const char host[] = "api.cloudflare.com";
static const char notes[] = "Тиха маса";

typedef struct {
    bool built;
    club_request_t request;
    size_t scratch_len;
} build_t;

static uint32_t g_change[CHANGES];
static bool g_ready;
static char g_values[FROM_INPUT_KEYS][VALUE_ROOM];
static char g_scratch[SCRATCH_ROOM];
static char g_again_scratch[SCRATCH_ROOM];
static char g_path[VALUE_ROOM * 2];
static char g_auth[VALUE_ROOM];
static _Alignas(64) uint8_t g_jdom[JDOM_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool good) {
    if (!good) abort();
}

static resv_request_t request_of(uint8_t kind, const char *resv) {
    resv_request_t request;
    memset(&request, 0, sizeof request);
    request.at_utc = D1FX_NOW + 60;
    request.person = D1FX_PERSON;
    request.kind = kind;
    if (resv != NULL) d1fx_id(resv, request.resv);
    if (kind == RESV_UPDATE) {
        request.fields = RESV_F_TABLE | RESV_F_ARRIVAL | RESV_F_NOTES;
        request.texts = RESV_T_NOTES;
        request.arrival_min = ARRIVAL_LATE;
        memcpy(request.table, "C7", 2);
    }
    if (kind == RESV_CANCEL || kind == RESV_REINSTATE) request.fields = RESV_F_STATUS;
    if (kind == RESV_CANCEL) request.texts = RESV_T_REASON;
    return request;
}

static resv_request_t booking(void) {
    resv_request_t request = request_of(RESV_BOOK, NULL);
    d1fx_id(d1fx_event_a, request.event);
    memcpy(request.table, "A1", 2);
    memcpy(request.lang, "bg", 2);
    request.fields = RESV_F_BOOK;
    request.texts = RESV_T_NAME;
    request.party = PARTY_TWO;
    request.arrival_min = ARRIVAL_LATE;
    return request;
}

static void prepare(void) {
    const char *texts[RESV_TEXT_FIELDS] = {"Иван Пример", NULL, NULL, notes, "Гостът се обади"};
    const char *resv_c = d1fx_numbered_id("2b7e1516-28ae-4d2a-9f15-88094f3c", 3);
    static resv_request_t requests[CHANGES];
    d1fx_reset();
    require(d1fx_prepare());
    require(d1fx_put_resv(d1fx_resv_a, d1fx_event_a, RESV_ACTIVE));
    require(d1fx_put_resv(d1fx_resv_b, d1fx_event_b, RESV_CANCELLED));
    require(d1fx_put_resv(resv_c, d1fx_event_a, RESV_ACTIVE));
    requests[0] = request_of(RESV_UPDATE, d1fx_resv_a);
    requests[1] = request_of(RESV_REINSTATE, d1fx_resv_b);
    requests[2] = request_of(RESV_CANCEL, resv_c);
    requests[3] = booking();
    for (size_t pos = 0; pos < CHANGES; pos++) {
        g_change[pos] = d1fx_request(&requests[pos], texts);
        require(g_change[pos] != 0);
    }
    require(d1fx_rejections() == 0);
    g_ready = true;
}

static bool is_change_op(uint16_t operation) { return operation == D1_OP_CHECK || operation == D1_OP_PUSH; }

static club_net_wanted_t real_wanted(uint16_t operation, uint8_t mode) {
    static resv_outbound_t outbound;
    d1_arg_change_t arg;
    d1_arg_page_t page;
    if (!is_change_op(operation)) {
        memset(&page, 0, sizeof page);
        page.flags = (uint8_t)((mode >> 1) & (D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK));
        page.page = (uint16_t)(mode >> PAGE_SHIFT);
        return d1fx_wanted(operation, &page, sizeof page);
    }
    memset(&arg, 0, sizeof arg);
    require(resv_outbound(d1fx_resv(), d1fx_texts(), g_change[(mode >> 1) % CHANGES], &outbound));
    require(d1wire_change_arg(&outbound, (uint8_t)(mode >> ROUNDS_SHIFT), &arg));
    return d1fx_wanted(operation, &arg, sizeof arg);
}

static size_t wanted_of(const uint8_t *data, size_t size, club_net_wanted_t *wanted) {
    uint16_t operation = (uint16_t)(data[1] % OPS);
    uint8_t mode = data[2];
    size_t left = size - HEAD_BYTES;
    size_t used;
    if ((mode & REAL_ARG) == 0) {
        used = left < CLUB_NET_ARG_BYTES ? left : CLUB_NET_ARG_BYTES;
        *wanted = d1fx_wanted(operation, data + HEAD_BYTES, used);
        return used;
    }
    *wanted = real_wanted(operation, mode);
    if (left < EDIT_BYTES) return 0;
    wanted->arg[data[HEAD_BYTES] % CLUB_NET_ARG_BYTES] ^= data[HEAD_BYTES + 1];
    return EDIT_BYTES;
}

static void take_values(uint8_t mask, const uint8_t *bytes, size_t count) {
    d1fx_config_t *config = d1fx_config_values();
    size_t pos = 0;
    config->value[D1FX_ACCOUNT] = d1fx_account;
    config->value[D1FX_DATABASE] = d1fx_database;
    config->value[D1FX_TOKEN] = d1fx_token;
    config->value[D1FX_MANAGE_KEY] = d1fx_manage_key;
    config->value[D1FX_BRAND_1] = d1fx_brand_1;
    config->n_asked = 0;
    for (size_t key = 0; key < FROM_INPUT_KEYS; key++) {
        size_t len = 0;
        if ((mask & 1u << key) == 0) continue;
        while (pos < count && bytes[pos] != 0 && len + 1 < VALUE_ROOM) g_values[key][len++] = (char)bytes[pos++];
        g_values[key][len] = 0;
        if (pos < count) pos++;
        config->value[key] = g_values[key];
    }
}

static bool text_is(core_str_t got, const char *want, size_t len) {
    return got.len == len && got.ptr != NULL && memcmp(got.ptr, want, len) == 0;
}

static bool inside(core_str_t text, const char *room, size_t cap) {
    return text.ptr >= room && text.ptr + text.len <= room + cap;
}

static size_t joined(char *out, size_t cap, const char *const parts[], size_t count) {
    core_buf_t buf;
    require(core_buf_init(&buf, out, cap));
    for (size_t pos = 0; pos < count; pos++) core_buf_put_str(&buf, d1fx_str(parts[pos]));
    require(!core_buf_overflow(&buf));
    return core_buf_len(&buf);
}

static void require_shape(const club_request_t *request) {
    const d1fx_config_t *config = d1fx_config_values();
    const char *path[5] = {"/client/v4/accounts/", config->value[D1FX_ACCOUNT], "/d1/database/",
                           config->value[D1FX_DATABASE], "/query"};
    const char *auth[2] = {"Bearer ", config->value[D1FX_TOKEN]};
    require(text_is(request->method, "POST", 4));
    require(text_is(request->host, host, strlen(host)));
    require(text_is(request->content_type, "application/json", strlen("application/json")));
    require(text_is(request->path, g_path, joined(g_path, sizeof g_path, path, 5)));
    require(text_is(request->authorization, g_auth, joined(g_auth, sizeof g_auth, auth, 2)));
    require(inside(request->path, g_scratch, sizeof g_scratch));
    require(inside(request->authorization, g_scratch, sizeof g_scratch));
    require(inside(request->body, g_scratch, sizeof g_scratch));
}

static const char *statement_of(uint16_t operation, const club_net_wanted_t *wanted) {
    const char *reads[D1_OP_CHECK] = {d1fx_sql_resv_changed, d1fx_sql_resv_all, d1fx_sql_missing,
                                      d1fx_sql_events,       d1fx_sql_series,   d1fx_sql_check};
    d1_arg_change_t arg;
    require(operation >= D1_OP_RESV_CHANGED && operation <= D1_OP_PUSH);
    if (operation != D1_OP_PUSH) return reads[operation - 1];
    memcpy(&arg, wanted->arg, sizeof arg);
    if (arg.kind == RESV_UPDATE) return d1fx_sql_update;
    if (arg.kind == RESV_CANCEL) return d1fx_sql_cancel;
    if (arg.kind == RESV_REINSTATE) return d1fx_sql_reinstate;
    return d1fx_sql_book;
}

static bool param_ok(const json_value_t *param) {
    json_type_t type = json_type(param);
    return type == JSON_STRING || type == JSON_NULL || type == JSON_NUMBER;
}

static void require_body(uint16_t operation, const club_net_wanted_t *wanted, core_str_t body) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *params;
    core_str_t sql = {NULL, 0};
    const char *want = statement_of(operation, wanted);
    size_t offset = 0;
    require(core_arena_init(&arena, g_jdom, sizeof g_jdom));
    require(json_parse(&arena, body, NULL, &root, &offset) == JSON_OK);
    require(json_len(root) == 2 && json_get_str(json_obj_get(root, d1fx_str("sql")), &sql));
    require(text_is(sql, want, strlen(want)));
    params = json_obj_get(root, d1fx_str("params"));
    require(json_type(params) == JSON_ARRAY);
    for (size_t pos = 0; pos < json_len(params); pos++) require(param_ok(json_at(params, pos)));
}

static void require_secrets_kept(core_str_t body) {
    const d1fx_config_t *config = d1fx_config_values();
    if (config->value[D1FX_TOKEN] == d1fx_token) require(!d1fx_contains(body.ptr, body.len, d1fx_token));
    if (config->value[D1FX_MANAGE_KEY] == d1fx_manage_key) {
        require(!d1fx_contains(body.ptr, body.len, d1fx_manage_key));
    }
}

static build_t build_in(char *room, size_t cap, const club_net_wanted_t *wanted) {
    club_config_t config = d1fx_config();
    club_slices_t slices = d1fx_slices();
    core_buf_t scratch;
    build_t build;
    memset(&build.request, FILL, sizeof build.request);
    memset(d1fx_session(), 0, sizeof(d1wire_session_t));
    require(core_buf_init(&scratch, room, cap));
    build.built = d1wire_build(d1fx_session(), &config, &slices, wanted, &scratch, &build.request);
    build.scratch_len = core_buf_len(&scratch);
    require(!core_buf_overflow(&scratch));
    return build;
}

static void require_untouched(const build_t *build) {
    static club_request_t untouched;
    memset(&untouched, FILL, sizeof untouched);
    require(memcmp(&build->request, &untouched, sizeof untouched) == 0 && build->scratch_len == 0);
}

static bool same_bytes(core_str_t first, core_str_t again) {
    return first.len == again.len && memcmp(first.ptr, again.ptr, first.len) == 0;
}

static void require_same(const build_t *first, const club_net_wanted_t *wanted, size_t cap) {
    static build_t again;
    again = build_in(g_again_scratch, cap, wanted);
    require(again.built == first->built);
    if (!first->built) return;
    require(same_bytes(first->request.path, again.request.path));
    require(same_bytes(first->request.authorization, again.request.authorization));
    require(same_bytes(first->request.body, again.request.body));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    club_net_wanted_t wanted;
    build_t build;
    size_t used, cap;
    if (!g_ready) prepare();
    if (size < HEAD_BYTES) return 0;
    used = wanted_of(data, size, &wanted);
    take_values(data[0], data + HEAD_BYTES + used, size - HEAD_BYTES - used);
    cap = data[3] < SMALL_SCRATCH ? sizeof g_scratch : (size_t)data[3] * SMALL_STEP;
    build = build_in(g_scratch, cap, &wanted);
    require_same(&build, &wanted, cap);
    if (!build.built) {
        require_untouched(&build);
        return 0;
    }
    require_shape(&build.request);
    require_body(wanted.op, &wanted, build.request.body);
    require_secrets_kept(build.request.body);
    return 0;
}
