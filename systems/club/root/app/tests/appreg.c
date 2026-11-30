#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/people/people/people.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/src/registry.h"

enum {
    TALLY_ADD = 0x0B00,
    TALLY_GREEDY = 0x0B01,
    TALLY_ADDED = 0x0B40,
    TALLY_REJECTED = 0x0B41,
    TALLY_SLICE = 40,
    TALLY_CAP = 1000,
    ROOT_RANGE_ID = 0x0F7E
};

typedef struct {
    uint32_t amount;
    uint32_t total;
} tally_pair_t;

typedef struct {
    uint32_t total;
    uint32_t n_added;
    uint32_t n_rejected;
    uint32_t reserved;
} tally_slice_t;

typedef struct {
    club_env_t env;
} tally_ctx_t;

club_module_t fxr_first;
club_module_t fxr_tally;
club_toolset_t fxr_tallytool;
club_toolset_t fxr_spare;

const club_module_t *const app_modules[] = {&fxr_first, &fxr_tally, &keysync_module};
const size_t app_n_modules = sizeof app_modules / sizeof app_modules[0];
const club_toolset_t *const app_toolsets[] = {&fxr_tallytool, &fxr_spare};
const size_t app_n_toolsets = sizeof app_toolsets / sizeof app_toolsets[0];
const club_adapter_t *const app_adapters[] = {&access_adapter};
const size_t app_n_adapters = sizeof app_adapters / sizeof app_adapters[0];

static const ev_type_t k_types[] = {
    {TALLY_ADD, 1, EV_EPHEMERAL, 0, sizeof(tally_pair_t), "tally.add"},
    {TALLY_GREEDY, 1, EV_EPHEMERAL, 0, sizeof(tally_pair_t), "tally.greedy"},
    {TALLY_ADDED, 1, EV_DURABLE, 0, sizeof(tally_pair_t), "tally.added"},
    {TALLY_REJECTED, 1, EV_DURABLE, 0, sizeof(tally_pair_t), "tally.rejected"},
};

static const ev_type_t k_root_range_types[] = {
    {ROOT_RANGE_ID, 1, EV_EPHEMERAL, 0, sizeof(tally_pair_t), "tally.in_the_root_range"},
};

static ev_t pair_event(uint16_t type, uint32_t amount, uint32_t total) {
    tally_pair_t p = {amount, total};
    ev_t e;
    memset(&e, 0, sizeof e);
    for (size_t i = 0; i < sizeof k_types / sizeof k_types[0]; i++) {
        if (k_types[i].id == type && !ev_put(&e, &k_types[i], &p, sizeof p)) {
            memset(&e, 0, sizeof e);
        }
    }
    return e;
}

static tally_pair_t pair_of(const ev_t *e) {
    tally_pair_t p;
    memcpy(&p, e->p.b, sizeof p);
    return p;
}

static void tally_fold(void *slice, const ev_t *e) {
    tally_slice_t *s = slice;
    if (e->h.type == TALLY_ADDED) {
        s->total = pair_of(e).total;
        s->n_added++;
    }
    if (e->h.type == TALLY_REJECTED) {
        s->n_rejected++;
    }
}

static void emit(rx_emit_t *out, uint16_t type, uint32_t amount, uint32_t total) {
    ev_t e = pair_event(type, amount, total);
    (void)rx_emit(out, &e);
}

static void tally_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const tally_slice_t *s = slices[0];
    uint32_t amount = pair_of(e).amount;
    if (e->h.type == TALLY_GREEDY) {
        emit(out, TALLY_ADDED, 1, s->total + 1u);
        emit(out, TALLY_ADDED, 2, s->total + 2u);
        return;
    }
    if (amount == 0) {
        return;
    }
    if (amount > TALLY_CAP - s->total) {
        emit(out, TALLY_REJECTED, amount, s->total);
        return;
    }
    emit(out, TALLY_ADDED, amount, s->total + amount);
}

static const uint16_t k_in[] = {TALLY_ADD, TALLY_GREEDY};
static const uint16_t k_facts[] = {TALLY_ADDED, TALLY_REJECTED};
static const uint8_t k_reads[] = {TALLY_SLICE};
static const club_fold_t k_folds[] = {{TALLY_SLICE, sizeof(tally_slice_t), tally_fold, k_facts, 2, "tally"}};
static const club_reactor_t k_reactors[] = {
    {tally_react, k_in, 2, k_reads, 1, k_facts, 2, 1, CLUB_RANK_DOMAIN, "tally.react"}};
static const club_module_t k_tally = {"tally", k_types, 4, k_folds, 1, k_reactors, 1};
static const club_module_t k_empty = {"empty", NULL, 0, NULL, 0, NULL, 0};

static bool put_text(core_buf_t *text, bool *is_error, bool error, const char *line) {
    core_buf_put_str(text, core_str_from_cstr(line));
    *is_error = error;
    return !core_buf_overflow(text);
}

static club_submit_rc_t submit(tally_ctx_t *c, uint16_t type, uint32_t amount, size_t *n) {
    ev_t command = pair_event(type, amount, 0);
    ev_t facts[1];
    return club_submit(&c->env, &command, facts, 1, n);
}

static bool add_twice(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    size_t n = 0;
    bool ok;
    (void)args;
    ok = submit(ctx, TALLY_ADD, 3, &n) == CLUB_SUBMIT_OK && submit(ctx, TALLY_ADD, 4, &n) == CLUB_SUBMIT_OK;
    return put_text(text, is_error, !ok, ok ? "Added twice." : "Failed: the change could not be recorded.");
}

static bool add_many(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    size_t n = 0;
    bool ok = true;
    (void)args;
    for (unsigned i = 0; i < 300u && ok; i++) {
        ok = submit(ctx, TALLY_ADD, 1, &n) == CLUB_SUBMIT_OK;
    }
    return put_text(text, is_error, !ok, ok ? "Added many." : "Failed: the change could not be recorded.");
}

static bool greedy(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    size_t n = 0;
    bool failed;
    (void)args;
    failed = submit(ctx, TALLY_GREEDY, 0, &n) == CLUB_SUBMIT_FAILED;
    return put_text(text, is_error, failed, failed ? "Failed: the module misbehaved." : "Done.");
}

static bool show(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const tally_ctx_t *c = ctx;
    const tally_slice_t *s = club_slice(&c->env, TALLY_SLICE);
    (void)args;
    if (s == NULL) {
        return put_text(text, is_error, true, "Failed: no tally.");
    }
    core_buf_put_str(text, core_str_from_cstr("Total "));
    core_buf_put_u64(text, s->total);
    return put_text(text, is_error, false, ".");
}

static bool bind_env(void *ctx, const club_env_t *env) {
    tally_ctx_t *c = ctx;
    c->env = *env;
    return true;
}

static bool refuse_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

static const char k_schema[] = "{\"type\":\"object\"}";
static const char k_bad_schema[] = "{\"type\":\"array\"}";

static const mcp_tool_t k_tally_tools[] = {
    {{"add_twice", 9}, {"", 0}, {"", 0}, {k_schema, sizeof k_schema - 1u}, add_twice, 0},
    {{"add_many", 8}, {"", 0}, {"", 0}, {k_schema, sizeof k_schema - 1u}, add_many, 0},
    {{"greedy", 6}, {"", 0}, {"", 0}, {k_schema, sizeof k_schema - 1u}, greedy, 0},
    {{"show_tally", 10}, {"", 0}, {"", 0}, {k_schema, sizeof k_schema - 1u}, show, MCP_TOOL_READ_ONLY},
};

static const mcp_tool_t k_spare_tools[] = {
    {{"spare_tool", 10}, {"", 0}, {"", 0}, {k_schema, sizeof k_schema - 1u}, show, MCP_TOOL_READ_ONLY},
};

static const mcp_tool_t k_duplicate_tools[] = {
    {{"show_tally", 10}, {"", 0}, {"", 0}, {k_schema, sizeof k_schema - 1u}, show, MCP_TOOL_READ_ONLY},
};

static const mcp_tool_t k_bad_schema_tools[] = {
    {{"spare_tool", 10}, {"", 0}, {"", 0}, {k_bad_schema, sizeof k_bad_schema - 1u}, show, MCP_TOOL_READ_ONLY},
};

void fxr_reset(void) {
    fxr_first = people_module;
    fxr_tally = k_tally;
    fxr_tallytool = (club_toolset_t){"tallytool", k_tally_tools, 4, sizeof(tally_ctx_t), bind_env};
    fxr_spare = (club_toolset_t){"spare", k_spare_tools, 1, sizeof(tally_ctx_t), bind_env};
}

void fxr_without_people(void) {
    fxr_first = k_empty;
}

void fxr_tally_in_the_root_range(void) {
    fxr_tally.types = k_root_range_types;
    fxr_tally.n_types = 1;
}

void fxr_spare_refuses_to_bind(void) {
    fxr_spare.bind = refuse_bind;
}

void fxr_spare_needs_too_much_context(void) {
    fxr_spare.ctx_bytes = APP_TOOLCTX_BYTES + 1u;
}

void fxr_spare_repeats_a_name(void) {
    fxr_spare.tools = k_duplicate_tools;
}

void fxr_spare_has_a_bad_schema(void) {
    fxr_spare.tools = k_bad_schema_tools;
}

void fxr_spare_is_empty(void) {
    fxr_spare.tools = NULL;
    fxr_spare.n_tools = 0;
}

const mcp_family_t *const app_families = NULL;
const size_t app_n_families = 0;
