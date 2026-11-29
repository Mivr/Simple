#ifndef CLUB_CLUBD_INTERNAL_H
#define CLUB_CLUBD_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/club/root/clubd/clubd.h"

void clubd_say(const clubd_say_t *say, bool error, const char *text);

clubd_exit_t clubd_fail(const clubd_say_t *say, const char *what, const char *why);

app_serve_t clubd_serve_conn(clubd_loop_t *l, uint32_t conn);

#endif
