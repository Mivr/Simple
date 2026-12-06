#ifndef LIB_FMT_CREDFILE_TESTS_CREDKIT_H
#define LIB_FMT_CREDFILE_TESTS_CREDKIT_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/fmt/credfile/credfile.h"

enum { CREDKIT_ROOM = CREDFILE_BYTES + 64, CREDKIT_WHY_BYTES = 512 };

typedef struct credkit_refusal {
    const char *text;
    const char *why;
    const char *hidden;
} credkit_refusal;

credfile_rc credkit_load_bytes(const char *bytes, size_t len);
credfile_rc credkit_load(const char *text);
char *credkit_room(void);
const credfile *credkit_file(void);
credfile *credkit_file_to_change(void);
core_buf_t *credkit_why(void);
core_str_t credkit_value(const char *name);
bool credkit_value_is(const char *name, const char *want);
bool credkit_missing(const char *name);
bool credkit_why_is(const char *want);
bool credkit_why_hides(const char *secret);
bool credkit_why_printable(void);
credfile_hosts credkit_hosts(const char *name);
bool credkit_hosts_are(const char *name, const char *joined);
bool credkit_passage_is(uint32_t position, const char *joined);
const char *credkit_refusal_fault(const credkit_refusal *refusal);
size_t credkit_put_keys(char *room, size_t count, const char *line_tail);

#endif
