#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "tools/parity/golden/initialize.h"
#include "tools/parity/golden/tools_list.h"
#include "tools/parity/new/tests/newkit.h"

enum { ARENA_BYTES = 4194304, ENTRY_BYTES = 262144, PRESENT = 15, BODY_AT = 4 };

static const char *const present_names[PRESENT] = {"calendar", "people", "sync",          "feedback", "money",
                                                   "pos",      "reservations", "shifts", "cash",     "notifications",
                                                   "bank",     "invoices", "books",  "monthend", "labour"};

static _Alignas(16) unsigned char golden_room[ARENA_BYTES];
static _Alignas(16) unsigned char new_room[ARENA_BYTES];
static char golden_entry[ENTRY_BYTES];
static char new_entry[ENTRY_BYTES];

static const json_value_t *tools_of(core_str_t text, unsigned char *room) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    if (!core_arena_init(&arena, room, ARENA_BYTES) || json_parse(&arena, text, NULL, &root, NULL) != JSON_OK) {
        return NULL;
    }
    return json_obj_get(json_obj_get(root, core_str_from_cstr("result")), core_str_from_cstr("tools"));
}

static size_t golden_index(const json_value_t *golden, core_str_t name) {
    core_str_t found;
    for (size_t index = 0; index < json_len(golden); index++) {
        if (json_get_str(json_obj_get(json_at(golden, index), core_str_from_cstr("name")), &found) && core_str_eq(found, name)) {
            return index;
        }
    }
    return SIZE_MAX;
}

static bool written(const json_value_t *value, char *room, core_str_t *text) {
    core_buf_t out;
    if (!core_buf_init(&out, room, ENTRY_BYTES) || !json_write(&out, value)) {
        return false;
    }
    *text = core_buf_str(&out);
    return true;
}

static bool entry_equals_golden(const json_value_t *golden, const json_value_t *entry, size_t *last) {
    core_str_t name;
    core_str_t want;
    core_str_t got;
    size_t index;
    if (!json_get_str(json_obj_get(entry, core_str_from_cstr("name")), &name)) {
        return false;
    }
    index = golden_index(golden, name);
    if (index == SIZE_MAX || (*last != SIZE_MAX && index <= *last)) {
        return false;
    }
    *last = index;
    return written(json_at(golden, index), golden_entry, &want) && written(entry, new_entry, &got) && core_str_eq(want, got);
}

static bool named(const json_value_t *entry, const char *name) {
    core_str_t found;
    return json_get_str(json_obj_get(entry, core_str_from_cstr("name")), &found) && core_str_eq(found, core_str_from_cstr(name));
}

static core_str_t last_reply(void) {
    return core_buf_str(&newkit_runner()->text);
}

static void t_the_first_tools_list_after_complete_equals_the_golden(ctest_t *test) {
    const json_value_t *golden;
    const json_value_t *present;
    size_t last = SIZE_MAX;
    CHECK_EQ_I64(test, newkit_run("case listed\nat 1750000000\ntools/list -\ntools/list token:caller01\n"), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(1) + BODY_AT, newkit_line(2) + BODY_AT);
    golden = tools_of((core_str_t){(const char *)golden_tools_list, golden_tools_list_len}, golden_room);
    present = tools_of(last_reply(), new_room);
    CHECK_EQ_U64(test, json_len(present), PRESENT);
    CHECK_EQ_U64(test, json_len(present), json_len(golden));
    for (size_t index = 0; index < json_len(present) && index < PRESENT; index++) {
        CHECK(test, named(json_at(present, index), present_names[index]));
        CHECK(test, entry_equals_golden(golden, json_at(present, index), &last));
    }
}

static void t_initialize_equals_golden(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run("case started\nat 1750000000\ninitialize\n"), PARITY_NEW_OK);
    CHECK(test, core_str_eq(last_reply(), (core_str_t){(const char *)golden_initialize, golden_initialize_len}));
}

CTEST_SUITE("new_golden",
            {"the_first_tools_list_after_complete_equals_the_golden", t_the_first_tools_list_after_complete_equals_the_golden},
            {"initialize_equals_golden", t_initialize_equals_golden})
