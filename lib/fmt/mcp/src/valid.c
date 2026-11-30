#include "lib/fmt/mcp/src/internal.h"

bool mcpi_str_valid(core_str_t s) { return s.ptr != NULL || s.len == 0; }

static bool flags_valid(uint8_t flags) {
    return flags == 0 || flags == MCP_TOOL_READ_ONLY || flags == MCP_TOOL_DESTRUCTIVE ||
           flags == MCP_TOOL_IDEMPOTENT || flags == (MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT);
}

static bool tool_valid(const mcp_tool_t *t) {
    return mcpi_str_valid(t->name) && mcpi_str_valid(t->title) && mcpi_str_valid(t->description) &&
           mcpi_str_valid(t->input_schema) && flags_valid(t->flags);
}

static bool toolset_valid(const mcp_toolset_t *set) {
    if (set->tools == NULL && set->n_tools > 0) {
        return false;
    }
    for (size_t k = 0; k < set->n_tools; k++) {
        if (!tool_valid(&set->tools[k])) {
            return false;
        }
    }
    return true;
}

static bool toolset_names(const mcp_toolset_t *set, size_t before, core_str_t name) {
    for (size_t k = 0; k < before; k++) {
        if (core_str_eq(set->tools[k].name, name)) {
            return true;
        }
    }
    return false;
}

static bool named_earlier(const mcp_server_t *srv, size_t set, size_t tool) {
    core_str_t name = srv->toolsets[set].tools[tool].name;
    for (size_t s = 0; s < set; s++) {
        if (toolset_names(&srv->toolsets[s], srv->toolsets[s].n_tools, name)) {
            return true;
        }
    }
    return toolset_names(&srv->toolsets[set], tool, name);
}

static bool names_unique(const mcp_server_t *srv) {
    for (size_t s = 0; s < srv->n_toolsets; s++) {
        for (size_t k = 0; k < srv->toolsets[s].n_tools; k++) {
            if (named_earlier(srv, s, k)) {
                return false;
            }
        }
    }
    return true;
}

bool mcpi_server_valid(const mcp_server_t *srv) {
    if (!mcpi_str_valid(srv->name) || !mcpi_str_valid(srv->version) || !mcpi_str_valid(srv->instructions)) {
        return false;
    }
    if (srv->toolsets == NULL && srv->n_toolsets > 0) {
        return false;
    }
    for (size_t s = 0; s < srv->n_toolsets; s++) {
        if (!toolset_valid(&srv->toolsets[s])) {
            return false;
        }
    }
    return names_unique(srv) && mcpi_families_valid(srv);
}
