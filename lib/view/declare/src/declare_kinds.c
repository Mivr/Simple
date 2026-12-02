#include <string.h>

#include "lib/view/declare/src/declare_internal.h"

enum { DECLARE_KIND_COUNT = 5 };

static const declare_kind declare_kinds[DECLARE_KIND_COUNT] = {
    {4, DECLARE_HAS_ANNOTATIONS,
     {ENDPOINTS_NAME_MAX, ENDPOINTS_TITLE_MAX, ENDPOINTS_DESCRIPTION_MAX, ENDPOINTS_SCHEMA_MAX, 0}},
    {3, DECLARE_HAS_ORDER, {ENDPOINTS_NAME_MAX, ENDPOINTS_TITLE_MAX, ENDPOINTS_SUMMARY_MAX, 0, 0}},
    {4, 0, {ENDPOINTS_NAME_MAX, ENDPOINTS_NAME_MAX, ENDPOINTS_SUMMARY_MAX, ENDPOINTS_NAME_MAX, 0}},
    {5, DECLARE_HAS_DIRECTORY,
     {ENDPOINTS_NAME_MAX, ENDPOINTS_VERSION_MAX, ENDPOINTS_INSTRUCTIONS_MAX, ENDPOINTS_EMAIL_MAX,
      ENDPOINTS_SERVICE_MAX}},
    {1, DECLARE_HAS_ORDER | DECLARE_HAS_VERBS | DECLARE_HAS_SERVE, {ENDPOINTS_PATH_MAX, 0, 0, 0, 0}},
};

_Static_assert(DECLARE_HEADER_BYTES + ENDPOINTS_NAME_MAX + ENDPOINTS_TITLE_MAX + ENDPOINTS_DESCRIPTION_MAX +
                   ENDPOINTS_SCHEMA_MAX <= DECLARE_WIRE_MAX,
               "a tool row at every cap fits the declare.row tail");
_Static_assert(DECLARE_HEADER_BYTES + ENDPOINTS_NAME_MAX + ENDPOINTS_VERSION_MAX + ENDPOINTS_INSTRUCTIONS_MAX +
                   ENDPOINTS_EMAIL_MAX + ENDPOINTS_SERVICE_MAX <= DECLARE_WIRE_MAX,
               "a server row at every cap fits the declare.row tail");
_Static_assert(DECLARE_HEADER_BYTES + 3 * ENDPOINTS_NAME_MAX + ENDPOINTS_SUMMARY_MAX <= DECLARE_WIRE_MAX,
               "a family or action row at every cap fits the declare.row tail");

const declare_kind *declare_kind_of(uint8_t row_kind) {
    if (row_kind < DECLARE_TOOL || row_kind > DECLARE_ENDPOINT) return NULL;
    return &declare_kinds[row_kind - DECLARE_TOOL];
}

static uint16_t declare_counted(const void *rows, uint16_t count) {
    return rows == NULL ? 0 : count;
}

uint16_t declare_row_count(const declare_table *table, uint8_t row_kind) {
    switch (row_kind) {
    case DECLARE_TOOL: return declare_counted(table->tools, table->tool_count);
    case DECLARE_FAMILY: return declare_counted(table->families, table->family_count);
    case DECLARE_ACTION: return declare_counted(table->actions, table->action_count);
    case DECLARE_SERVER: return declare_counted(table->server, 1);
    case DECLARE_ENDPOINT: return declare_counted(table->endpoints, table->endpoint_count);
    default: return 0;
    }
}

static bool declare_zero(const void *bytes, size_t count) {
    static const unsigned char zeros[8] = {0};
    return count <= sizeof zeros && memcmp(bytes, zeros, count) == 0;
}

static void declare_gather_tool(const declare_tool *tool, declare_gathered *gathered) {
    gathered->texts[0] = tool->name;
    gathered->texts[1] = tool->title;
    gathered->texts[2] = tool->description;
    gathered->texts[3] = tool->schema;
    gathered->view.annotations = tool->annotations;
    gathered->reserved_clear = declare_zero(tool->reserved, sizeof tool->reserved);
}

static void declare_gather_family(const declare_family *family, declare_gathered *gathered) {
    gathered->texts[0] = family->name;
    gathered->texts[1] = family->title;
    gathered->texts[2] = family->summary;
    gathered->view.order = family->order;
    gathered->reserved_clear = declare_zero(family->reserved, sizeof family->reserved);
}

static void declare_gather_action(const declare_action *action, declare_gathered *gathered) {
    gathered->texts[0] = action->family;
    gathered->texts[1] = action->name;
    gathered->texts[2] = action->summary;
    gathered->texts[3] = action->tool;
    gathered->reserved_clear = true;
}

static void declare_gather_server(const declare_server *server, declare_gathered *gathered) {
    gathered->texts[0] = server->name;
    gathered->texts[1] = server->version;
    gathered->texts[2] = server->instructions;
    gathered->texts[3] = server->service_email;
    gathered->texts[4] = server->service_name;
    gathered->view.has_directory = server->has_directory;
    gathered->reserved_clear = declare_zero(server->reserved, sizeof server->reserved);
}

static void declare_gather_endpoint(const declare_endpoint *endpoint, declare_gathered *gathered) {
    gathered->texts[0] = endpoint->path;
    gathered->view.verbs = endpoint->verbs;
    gathered->view.serve = endpoint->serve;
    gathered->view.order = endpoint->order;
    gathered->reserved_clear = declare_zero(endpoint->reserved, sizeof endpoint->reserved);
}

bool declare_gather(const declare_table *table, declare_ref ref, declare_gathered *gathered) {
    *gathered = (declare_gathered){0};
    if (ref.reserved != 0 || ref.row >= declare_row_count(table, ref.row_kind)) return false;
    switch (ref.row_kind) {
    case DECLARE_TOOL: declare_gather_tool(&table->tools[ref.row], gathered); break;
    case DECLARE_FAMILY: declare_gather_family(&table->families[ref.row], gathered); break;
    case DECLARE_ACTION: declare_gather_action(&table->actions[ref.row], gathered); break;
    case DECLARE_SERVER: declare_gather_server(table->server, gathered); break;
    default: declare_gather_endpoint(&table->endpoints[ref.row], gathered); break;
    }
    return true;
}
