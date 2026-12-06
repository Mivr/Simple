#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/mod/io/catalog/io_catalog.h"

static bool console_take(void *self, const evhost_delivery *delivery) {
    const root_console *console = self;
    const root_world *world = console->world;
    const void *text;
    io_line fixed;
    if (delivery == NULL || delivery->again || delivery->payload == NULL) return true;
    if (delivery->head.len < IO_LINE_BYTES) return true;
    memcpy(&fixed, delivery->payload, sizeof fixed);
    if (fixed.bytes > IO_LINE_MAX || fixed.bytes > delivery->head.len - IO_LINE_BYTES) return true;
    if (fixed.stream != IO_STREAM_OUT && fixed.stream != IO_STREAM_ERROR) return true;
    text = delivery->payload + IO_LINE_BYTES;
    world->say(world->context, fixed.stream == IO_STREAM_ERROR, (core_str_t){text, fixed.bytes});
    return true;
}

void root_console_init(root_console *console, const root_world *world) {
    console->world = world;
}

drv root_console_driver(root_console *console) {
    drv driver = root_idle_driver();
    driver.self = console;
    driver.take = console_take;
    return driver;
}

const void *root_state_named(root_memory *memory, const char *name, uint32_t bytes) {
    uint16_t selector = evhost_selector(&memory->host, memory->access.front, name);
    uint32_t found = 0;
    const void *state;
    if (selector == EVHOST_NONE) return NULL;
    state = evhost_state(&memory->host, memory->access.front, selector, &found);
    return found == bytes ? state : NULL;
}
