#ifndef CLUB_CLUBD_LISFX_H
#define CLUB_CLUBD_LISFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "systems/club/root/clubd/clubd.h"

enum { LISFX_CONNS = 16, LISFX_REPLY = 8192, LISFX_LINES = 512, LISFX_LINE = 160, LISFX_WAITS = 64 };

typedef struct {
    char request[4096];
    size_t len;
    size_t sent;
    uint64_t arrive_ms;
    bool accepted;
    bool closed;
    char reply[LISFX_REPLY];
    size_t reply_len;
} lisfx_conn_t;

void lisfx_reset(void);
plis_t *lisfx_listener(void);
void lisfx_break(void);
lisfx_conn_t *lisfx_arrive(uint64_t at_ms, const char *raw);
size_t lisfx_waits(void);
uint32_t lisfx_wait_asked(size_t i);
clubd_say_t lisfx_say(void);
size_t lisfx_lines(void);
const char *lisfx_line(size_t i);
bool lisfx_line_was_error(size_t i);
bool lisfx_said(const char *text);
size_t lisfx_lines_other_than(const char *prefix);
unsigned lisfx_status(const lisfx_conn_t *c);

#endif
