#ifndef LIB_DRV_SECRETS_TESTS_SECRETS_KIT_H
#define LIB_DRV_SECRETS_TESTS_SECRETS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/secrets/secrets.h"

enum { KIT_ROOM = CREDFILE_BYTES + 64, KIT_WHY_BYTES = 8192 };

extern const char kit_file_name[];

secrets *kit_store(void);
core_buf_t *kit_why(void);
char *kit_room(void);
ports_kfs_t kit_dir(void);
bool kit_reset_why(size_t capacity);
bool kit_write(const char *bytes, size_t len);
secrets_rc kit_load_named(core_str_t name);
secrets_rc kit_load_bytes(const char *bytes, size_t len);
secrets_rc kit_load(const char *text);
core_str_t kit_view(const char *text);
bool kit_is(core_str_t got, const char *want);
bool kit_empty(core_str_t got);
bool kit_inside_store(core_str_t got);
bool kit_why_is(const char *want);
bool kit_why_hides(const char *secret);
bool kit_why_printable(void);
bool kit_store_holds(const char *needle);
bool kit_store_holds_bytes(core_str_t needle);
bool kit_store_zero(void);
core_str_t kit_for_host(const char *name, const char *host);
core_str_t kit_local(const char *name);
core_str_t kit_taken(const char *name, const char *host);
core_str_t kit_taken_for(const char *name, const char *host);
secrets_rc secrets_kit_take(const char *name, const char *host, const char *value);
core_str_t secrets_kit_walk(const char *host, uint16_t position);
bool kit_walk_is(const char *host, const char *const *values);

#endif
