#ifndef LIB_FMT_CRED_TESTS_CREDFX_H
#define LIB_FMT_CRED_TESTS_CREDFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"

enum { CREDFX_TEMPLATE_MAX = 20000, CREDFX_OUT_ROOM = 16384 };

typedef struct {
    const char *name;
    const char *value;
    const char *host;
    bool taken;
} credfx_secret;

typedef struct {
    const credfx_secret *secrets;
    size_t count;
    const char *host;
} credfx_store;

typedef struct {
    unsigned char bytes[CREDFX_TEMPLATE_MAX];
    size_t len;
} credfx_template;

typedef struct {
    char storage[CREDFX_OUT_ROOM];
    core_buf_t buf;
} credfx_filled;

core_str_t credfx_view(const char *text);
core_str_t credfx_lookup(const void *context, core_str_t name, bool taken);
cred_source credfx_source(const credfx_store *store);

void credfx_clear(credfx_template *built);
void credfx_op(credfx_template *built, uint8_t kind, uint8_t operands, uint16_t bytes);
void credfx_text(credfx_template *built, uint8_t kind, const char *text);
void credfx_raw(credfx_template *built, uint8_t kind, core_str_t text);
core_str_t credfx_str(const credfx_template *built);

cred_rc credfx_fill(credfx_filled *filled, core_str_t template_bytes, const credfx_store *store);
core_str_t credfx_output(const credfx_filled *filled);
bool credfx_output_is(const credfx_filled *filled, const char *expected);
bool credfx_zero_after(const char *storage, size_t from, size_t cap);
bool credfx_holds(const char *storage, size_t cap, const char *needle);

#endif
