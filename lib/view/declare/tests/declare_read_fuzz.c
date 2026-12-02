#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/declare/declare.h"

enum { TEXTS = 5, HEADER = 16, KIND_CHOICES = 8 };

static char copies[TEXTS][DECLARE_WIRE_MAX + 1];
static unsigned char again[DECLARE_WIRE_MAX];
static declare_tool tool;
static declare_family family;
static declare_action action;
static declare_server server;
static declare_endpoint endpoint;
static const declare_table table = {.tools = &tool, .families = &family, .actions = &action, .server = &server,
                                    .endpoints = &endpoint, .tool_count = 1, .family_count = 1, .action_count = 1,
                                    .endpoint_count = 1};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void copy_texts(const declare_view *view) {
    for (uint8_t index = 0; index < TEXTS; index++) {
        require(view->texts[index].len <= DECLARE_WIRE_MAX);
        if (view->texts[index].len > 0) memcpy(copies[index], view->texts[index].ptr, view->texts[index].len);
        copies[index][view->texts[index].len] = '\0';
    }
}

static void rebuild(const declare_view *view) {
    copy_texts(view);
    tool = (declare_tool){.name = copies[0], .title = copies[1], .description = copies[2], .schema = copies[3],
                          .annotations = view->annotations};
    family = (declare_family){.name = copies[0], .title = copies[1], .summary = copies[2], .order = view->order};
    action = (declare_action){.family = copies[0], .name = copies[1], .summary = copies[2], .tool = copies[3]};
    server = (declare_server){.name = copies[0], .version = copies[1], .instructions = copies[2],
                              .service_email = copies[3], .service_name = copies[4],
                              .has_directory = view->has_directory};
    endpoint = (declare_endpoint){.path = copies[0], .verbs = view->verbs, .serve = view->serve,
                                  .order = view->order};
}

static void check_texts_inside(const declare_view *view, const uint8_t *wire, size_t size) {
    uint64_t total = HEADER;
    for (uint8_t index = 0; index < TEXTS; index++) {
        const uint8_t *start = (const uint8_t *)view->texts[index].ptr;
        total += view->texts[index].len;
        if (view->texts[index].len == 0) continue;
        require(start >= wire + HEADER && start + view->texts[index].len <= wire + size);
    }
    require(total == size);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    declare_view view;
    uint8_t row_kind;
    uint32_t bytes;
    if (size < 1 || size - 1 > UINT32_MAX) return 0;
    row_kind = (uint8_t)(data[0] % KIND_CHOICES);
    if (!declare_wire_read(data + 1, (uint32_t)(size - 1), row_kind, &view)) return 0;
    require(row_kind >= DECLARE_TOOL && row_kind <= DECLARE_ENDPOINT && view.reserved == 0);
    check_texts_inside(&view, data + 1, size - 1);
    rebuild(&view);
    bytes = declare_wire_write(&table, (declare_ref){.row_kind = row_kind, .row = 0}, again, sizeof again);
    require(bytes == size - 1 && memcmp(again, data + 1, bytes) == 0);
    return 0;
}
