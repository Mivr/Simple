#pragma once

#include <stdint.h>

#include "lib/base/core/str.h"

enum { CLUBD_ORIGINS_MAX = 8, CLUBD_ARG_MAX = 4096 };

typedef enum { CLUBD_USAGE = 0, CLUBD_SERVE, CLUBD_IMPORT } clubd_mode_t;

typedef struct {
    clubd_mode_t mode;
    const char *dir;
    core_str_t file;
    uint16_t port;
    uint8_t n_origins;
    core_str_t origins[CLUBD_ORIGINS_MAX];
} clubd_args_t;

clubd_mode_t clubd_parse_args(int argc, const char *const *argv, clubd_args_t *out);
