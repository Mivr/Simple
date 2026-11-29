#include "systems/club/people/peopletool/src/peopletool_impl.h"

static const char list_name[] = "list_people";
static const char list_title[] = "List people";
static const char list_description[] =
    "Lists the people of the venue (staff and owners) in id order, one line each: id, name, email (or no email) and "
    "whether the person is active or removed. Removed people are left out unless include_removed is true. Use the "
    "ids with update_person and remove_person. Read-only.";
static const char list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"include_removed\":{\"type\":\"boolean\",\"default\":false,"
    "\"description\":\"Also list removed people.\"}},\"additionalProperties\":false}";

static const char add_name[] = "add_person";
static const char add_title[] = "Add a person";
static const char add_description[] =
    "Adds a person (a staff member or an owner) to the venue's list of people and returns the new id. name is "
    "required: at most 64 bytes, about 32 Cyrillic letters. email is optional: the address the person signs in with, "
    "at most 64 ASCII bytes; leave it out for people who never sign in. An email can belong to only one active "
    "person, whatever the case of its letters. People who sign in for the first time are added automatically, so use "
    "this for people who do not sign in, or to add someone before their first sign-in. The change is immediate and "
    "stays inside this server.";
static const char add_schema[] =
    "{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\",\"description\":\"Display name, for example "
    "Ana Example.\"},\"email\":{\"type\":\"string\",\"description\":\"Sign-in email address; leave out when the "
    "person does not sign in.\"}},\"required\":[\"name\"],\"additionalProperties\":false}";

static const char update_name[] = "update_person";
static const char update_title[] = "Update a person";
static const char update_description[] =
    "Changes the name or the sign-in email of an active person, given by id (see list_people). Give name to rename; "
    "give email to set the address, or an empty string to clear it; give both to change both. An email can belong to "
    "only one active person. Removed people cannot be changed. The change is immediate and stays inside this server.";
static const char update_schema[] =
    "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"The "
    "person's id.\"},\"name\":{\"type\":\"string\",\"description\":\"New display name.\"},\"email\":{\"type\":"
    "\"string\",\"description\":\"New sign-in email; an empty string clears it.\"}},\"required\":[\"person\"],"
    "\"additionalProperties\":false}";

static const char remove_name[] = "remove_person";
static const char remove_title[] = "Remove a person";
static const char remove_description[] =
    "Removes a person, given by id, from the list of active people. The person is not erased: the id and the name "
    "stay, so older records still show who it was, and list_people shows the person as removed when include_removed "
    "is true. A removed person cannot be changed or brought back, and their email no longer finds them: if they sign "
    "in again they are added as a new person. The change is immediate and stays inside this server.";
static const char remove_schema[] =
    "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"The "
    "person's id.\"}},\"required\":[\"person\"],\"additionalProperties\":false}";

static const mcp_tool_t peopletool_tools[] = {
    {{list_name, sizeof list_name - 1u},
     {list_title, sizeof list_title - 1u},
     {list_description, sizeof list_description - 1u},
     {list_schema, sizeof list_schema - 1u},
     peopletool_list_people,
     MCP_TOOL_READ_ONLY},
    {{add_name, sizeof add_name - 1u},
     {add_title, sizeof add_title - 1u},
     {add_description, sizeof add_description - 1u},
     {add_schema, sizeof add_schema - 1u},
     peopletool_add_person,
     0},
    {{update_name, sizeof update_name - 1u},
     {update_title, sizeof update_title - 1u},
     {update_description, sizeof update_description - 1u},
     {update_schema, sizeof update_schema - 1u},
     peopletool_update_person,
     MCP_TOOL_IDEMPOTENT},
    {{remove_name, sizeof remove_name - 1u},
     {remove_title, sizeof remove_title - 1u},
     {remove_description, sizeof remove_description - 1u},
     {remove_schema, sizeof remove_schema - 1u},
     peopletool_remove_person,
     MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT},
};

static bool peopletool_bind(void *ctx, const club_env_t *env) {
    peopletool_ctx_t *tool = ctx;
    if (tool == NULL || env == NULL) return false;
    tool->env = *env;
    return true;
}

const club_toolset_t peopletool_toolset = {
    "people", peopletool_tools, sizeof peopletool_tools / sizeof peopletool_tools[0], sizeof(peopletool_ctx_t),
    peopletool_bind,
};
