#include "lib/view/declare/tests/kit.h"

#include <string.h>

enum { KIT_GUARD_FILL = 0xA5, KIT_AREA_BYTES = KIT_GUARD_BYTES + DECLARE_WIRE_MAX + KIT_GUARD_BYTES };

static char kit_slots[KIT_SLOTS][KIT_SLOT_BYTES];
static unsigned char kit_area[KIT_AREA_BYTES];
static unsigned char kit_read_copy[DECLARE_WIRE_MAX];

const char *view_declare_kit_filled(uint8_t slot, char fill, size_t count) {
    if (slot >= KIT_SLOTS || count >= KIT_SLOT_BYTES) return "";
    memset(kit_slots[slot], fill, count);
    kit_slots[slot][count] = '\0';
    return kit_slots[slot];
}

declare_ref kit_ref(uint8_t row_kind, uint16_t row) {
    return (declare_ref){.row_kind = row_kind, .reserved = 0, .row = row};
}

static bool kit_untouched(size_t start, size_t end) {
    for (size_t place = start; place < end; place++) {
        if (kit_area[place] != KIT_GUARD_FILL) return false;
    }
    return true;
}

uint32_t kit_write_guarded(const declare_table *table, declare_ref ref, uint32_t capacity, bool *intact) {
    uint32_t bytes = 0;
    if (capacity > DECLARE_WIRE_MAX) capacity = DECLARE_WIRE_MAX;
    memset(kit_area, KIT_GUARD_FILL, sizeof kit_area);
    bytes = declare_wire_write(table, ref, kit_area + KIT_GUARD_BYTES, capacity);
    *intact = kit_untouched(0, KIT_GUARD_BYTES) && kit_untouched(KIT_GUARD_BYTES + bytes, sizeof kit_area);
    return bytes;
}

const unsigned char *kit_wire(void) {
    return kit_area + KIT_GUARD_BYTES;
}

static bool kit_same(core_str_t seen, const char *expected) {
    size_t length = expected == NULL ? 0 : strlen(expected);
    return seen.len == length && (length == 0 ? seen.ptr == NULL : memcmp(seen.ptr, expected, length) == 0);
}

static bool kit_texts_match(const declare_view *view, const char *const *texts, uint8_t count) {
    for (uint8_t index = 0; index < 5; index++) {
        if (!kit_same(view->texts[index], index < count ? texts[index] : NULL)) return false;
    }
    return true;
}

static bool kit_fields_match(const declare_view *view, const declare_view *expected) {
    return view->order == expected->order && view->annotations == expected->annotations &&
           view->has_directory == expected->has_directory && view->verbs == expected->verbs &&
           view->serve == expected->serve && view->reserved == 0;
}

static bool kit_tool_matches(const declare_tool *tool, const declare_view *view) {
    const char *const texts[] = {tool->name, tool->title, tool->description, tool->schema};
    declare_view expected = {.annotations = tool->annotations};
    return kit_texts_match(view, texts, 4) && kit_fields_match(view, &expected);
}

static bool kit_family_matches(const declare_family *family, const declare_view *view) {
    const char *const texts[] = {family->name, family->title, family->summary};
    declare_view expected = {.order = family->order};
    return kit_texts_match(view, texts, 3) && kit_fields_match(view, &expected);
}

static bool kit_action_matches(const declare_action *action, const declare_view *view) {
    const char *const texts[] = {action->family, action->name, action->summary, action->tool};
    declare_view expected = {0};
    return kit_texts_match(view, texts, 4) && kit_fields_match(view, &expected);
}

static bool kit_server_matches(const declare_server *server, const declare_view *view) {
    const char *const texts[] = {server->name, server->version, server->instructions, server->service_email,
                                 server->service_name};
    declare_view expected = {.has_directory = server->has_directory};
    return kit_texts_match(view, texts, 5) && kit_fields_match(view, &expected);
}

static bool kit_endpoint_matches(const declare_endpoint *endpoint, const declare_view *view) {
    const char *const texts[] = {endpoint->path};
    declare_view expected = {.order = endpoint->order, .verbs = endpoint->verbs, .serve = endpoint->serve};
    return kit_texts_match(view, texts, 1) && kit_fields_match(view, &expected);
}

bool kit_view_matches(const declare_table *table, declare_ref ref, const declare_view *view) {
    switch (ref.row_kind) {
    case DECLARE_TOOL: return kit_tool_matches(&table->tools[ref.row], view);
    case DECLARE_FAMILY: return kit_family_matches(&table->families[ref.row], view);
    case DECLARE_ACTION: return kit_action_matches(&table->actions[ref.row], view);
    case DECLARE_SERVER: return kit_server_matches(table->server, view);
    case DECLARE_ENDPOINT: return kit_endpoint_matches(&table->endpoints[ref.row], view);
    default: return false;
    }
}

bool kit_round_trip(const declare_table *table, declare_ref ref) {
    bool intact = false;
    declare_view view;
    uint32_t bytes = kit_write_guarded(table, ref, DECLARE_WIRE_MAX, &intact);
    if (bytes == 0 || !intact || bytes != declare_wire_bytes(table, ref)) return false;
    memcpy(kit_read_copy, kit_wire(), bytes);
    if (!declare_wire_read(kit_read_copy, bytes, ref.row_kind, &view)) return false;
    return kit_view_matches(table, ref, &view);
}
