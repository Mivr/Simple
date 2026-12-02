#include "lib/view/declare/tests/examples.h"

static const char people_list_description[] =
    "Lists the people of the venue (staff and owners) in id order, one line each: id, name, email (or no email) and "
    "whether the person is active or removed. Removed people are left out unless include_removed is true. Use the "
    "ids with update_person and remove_person. Read-only.";

static const char people_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"include_removed\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Also "
    "list removed people.\"}},\"additionalProperties\":false}";

static const char people_add_description[] =
    "Adds a person (a staff member or an owner) to the venue's list of people and returns the new id. name is "
    "required: at most 64 bytes, about 32 Cyrillic letters. email is optional: the address the person signs in with, "
    "at most 64 ASCII bytes; leave it out for people who never sign in. An email can belong to only one active "
    "person, whatever the case of its letters. People who sign in for the first time are added automatically, so use "
    "this for people who do not sign in, or to add someone before their first sign-in. The change is immediate and "
    "stays inside this server.";

static const char people_add_schema[] =
    "{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\",\"description\":\"Display name, for example "
    "Ana Example.\"},\"email\":{\"type\":\"string\",\"description\":\"Sign-in email address; leave out when the "
    "person does not sign in.\"}},\"required\":[\"name\"],\"additionalProperties\":false}";

static const char people_update_description[] =
    "Changes the name or the sign-in email of an active person, given by id (see list_people). Give name to rename; "
    "give email to set the address, or an empty string to clear it; give both to change both. An email can belong to "
    "only one active person. Removed people cannot be changed. The change is immediate and stays inside this server.";

static const char people_update_schema[] =
    "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"The "
    "person's id.\"},\"name\":{\"type\":\"string\",\"description\":\"New display "
    "name.\"},\"email\":{\"type\":\"string\",\"description\":\"New sign-in email; an empty string clears "
    "it.\"}},\"required\":[\"person\"],\"additionalProperties\":false}";

static const char people_remove_description[] =
    "Removes a person, given by id, from the list of active people. The person is not erased: the id and the name "
    "stay, so older records still show who it was, and list_people shows the person as removed when include_removed "
    "is true. A removed person cannot be changed or brought back, and their email no longer finds them: if they sign "
    "in again they are added as a new person. The change is immediate and stays inside this server.";

static const char people_remove_schema[] =
    "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"The "
    "person's id.\"}},\"required\":[\"person\"],\"additionalProperties\":false}";

static const declare_tool people_tools[] = {
    {.name = "list_people", .title = "List people", .description = people_list_description,
     .schema = people_list_schema, .annotations = DECLARE_READ_ONLY},
    {.name = "add_person", .title = "Add a person", .description = people_add_description,
     .schema = people_add_schema, .annotations = 0},
    {.name = "update_person", .title = "Update a person", .description = people_update_description,
     .schema = people_update_schema, .annotations = DECLARE_IDEMPOTENT},
    {.name = "remove_person", .title = "Remove a person", .description = people_remove_description,
     .schema = people_remove_schema, .annotations = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT},
};

const declare_table examples_people_table = {.tools = people_tools, .tool_count = 4};
