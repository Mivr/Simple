#include "lib/fmt/mcp/src/internal.h"

static bool named(core_str_t text) { return mcpi_str_valid(text) && text.len > 0; }

static bool action_valid(const mcp_server_t *srv, const mcp_action_t *action) {
    mcpi_found_t found = {0, 0, NULL, NULL};
    return named(action->name) && mcpi_str_valid(action->summary) && named(action->tool) &&
           mcpi_tool_named(srv, action->tool, &found);
}

static bool action_named_earlier(const mcp_family_t *family, size_t index) {
    for (size_t earlier = 0; earlier < index; earlier++) {
        if (core_str_eq(family->actions[earlier].name, family->actions[index].name)) {
            return true;
        }
    }
    return false;
}

static bool family_valid(const mcp_server_t *srv, const mcp_family_t *family) {
    if (!named(family->name) || !mcpi_str_valid(family->title) || !mcpi_str_valid(family->summary)) {
        return false;
    }
    if (family->actions == NULL || family->n_actions == 0) {
        return false;
    }
    for (size_t index = 0; index < family->n_actions; index++) {
        if (!action_valid(srv, &family->actions[index]) || action_named_earlier(family, index)) {
            return false;
        }
    }
    return true;
}

static bool family_named_earlier(const mcp_server_t *srv, size_t index) {
    for (size_t earlier = 0; earlier < index; earlier++) {
        if (core_str_eq(srv->families[earlier].name, srv->families[index].name)) {
            return true;
        }
    }
    return false;
}

static size_t actions_running(const mcp_server_t *srv, core_str_t tool) {
    size_t count = 0;
    for (size_t index = 0; index < srv->n_families; index++) {
        const mcp_family_t *family = &srv->families[index];
        for (size_t action = 0; action < family->n_actions; action++) {
            count += core_str_eq(family->actions[action].tool, tool) ? 1u : 0u;
        }
    }
    return count;
}

static bool every_tool_runs_once(const mcp_server_t *srv) {
    for (size_t set = 0; set < srv->n_toolsets; set++) {
        const mcp_toolset_t *toolset = &srv->toolsets[set];
        for (size_t tool = 0; tool < toolset->n_tools; tool++) {
            if (actions_running(srv, toolset->tools[tool].name) != 1) {
                return false;
            }
        }
    }
    return true;
}

bool mcpi_families_valid(const mcp_server_t *srv) {
    if (srv->n_families == 0) {
        return true;
    }
    if (srv->families == NULL) {
        return false;
    }
    for (size_t index = 0; index < srv->n_families; index++) {
        if (!family_valid(srv, &srv->families[index]) || family_named_earlier(srv, index)) {
            return false;
        }
    }
    return every_tool_runs_once(srv);
}
