#include "systems/club/root/synctool/synctool.h"

#include <string.h>

#include "systems/club/root/synctool/src/synctool_impl.h"

static const char status_name[] = "get_sync_status";
static const char status_title[] = "Show sync status of outside systems";
static const char status_description[] =
    "Shows, for each outside system this server mirrors (for example the point of sale), when data was last pulled "
    "from it successfully, when a call to it last failed and why, how many changes made here are still waiting to "
    "be sent or have failed, how many outside records were skipped as invalid (only when there are any), and "
    "whether a call is running now. Times are local time as YYYY-MM-DD HH:MM, for example 2026-12-05 22:00. "
    "Read-only: it changes nothing and calls no outside system.";
static const char status_schema[] = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";

static const char now_name[] = "sync_now";
static const char now_title[] = "Sync outside systems now";
static const char now_description[] =
    "Asks the server to pull from and push to its outside systems now instead of waiting for the next scheduled "
    "sync. Give system (a name that get_sync_status lists) to sync one system, or leave it out to sync all. The "
    "sync runs in the background a few seconds later: this tool does not wait for it and does not report its "
    "result, so call get_sync_status afterwards. Asking again while a sync runs does no harm.";
static const char now_schema[] =
    "{\"type\":\"object\",\"properties\":{\"system\":{\"type\":\"string\",\"description\":\"Name of one outside "
    "system as get_sync_status lists it. Leave out to sync all.\"}},\"additionalProperties\":false}";

const mcp_tool_t synctool_tools[] = {
    {
        .name = {status_name, sizeof status_name - 1u},
        .title = {status_title, sizeof status_title - 1u},
        .description = {status_description, sizeof status_description - 1u},
        .input_schema = {status_schema, sizeof status_schema - 1u},
        .call = synctool_get_sync_status,
        .flags = MCP_TOOL_READ_ONLY,
    },
    {
        .name = {now_name, sizeof now_name - 1u},
        .title = {now_title, sizeof now_title - 1u},
        .description = {now_description, sizeof now_description - 1u},
        .input_schema = {now_schema, sizeof now_schema - 1u},
        .call = synctool_sync_now,
        .flags = MCP_TOOL_IDEMPOTENT,
    },
};

const size_t synctool_n_tools = sizeof synctool_tools / sizeof synctool_tools[0];

static bool bind(void *ctx, const club_env_t *env) {
    synctool_ctx_t *c = ctx;
    if (c == NULL || env == NULL) return false;
    c->env = *env;
    return true;
}

const club_toolset_t synctool_toolset = {
    "synctool", synctool_tools, sizeof synctool_tools / sizeof synctool_tools[0], sizeof(synctool_ctx_t), bind,
};

static bool adapter_usable(const club_adapter_t *adapter) {
    return adapter != NULL && adapter->name != NULL && adapter->status != NULL;
}

static bool all_usable(const club_adapter_t *const *adapters, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (!adapter_usable(adapters[i])) return false;
    }
    return true;
}

static bool names_unique(const club_adapter_t *const *adapters, size_t n) {
    size_t i, j;
    for (i = 0; i < n; i++) {
        for (j = i + 1u; j < n; j++) {
            if (synctool_same_name(adapters[i]->name, core_str_from_cstr(adapters[j]->name))) return false;
        }
    }
    return true;
}

bool synctool_use_adapters(void *ctx, const club_adapter_t *const *adapters, size_t n) {
    synctool_ctx_t *c = ctx;
    size_t i;
    if (c == NULL || (adapters == NULL && n > 0) || n > SYNCTOOL_ADAPTERS_MAX) return false;
    if (!all_usable(adapters, n) || !names_unique(adapters, n)) return false;
    memset(c->adapters, 0, sizeof c->adapters);
    for (i = 0; i < n; i++) c->adapters[i] = adapters[i];
    c->n_adapters = n;
    c->bound = true;
    return true;
}
