#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/calendar/cal/cal.h"

enum {
    CALTOOL_LIMIT_DEFAULT = 20,
    CALTOOL_LIMIT_MIN = 1,
    CALTOOL_LIMIT_MAX = 50,
    CALTOOL_ISO_SIZE = 21
};

typedef struct {
    int64_t limit;
    uint8_t brand;
} caltool_query_t;

void caltool_iso_utc(int64_t unix_seconds, char out[CALTOOL_ISO_SIZE]);

core_str_t caltool_field(const char *bytes, size_t cap);

bool caltool_parse_query(const cal_slice_t *cal, const json_value_t *args, caltool_query_t *query, core_buf_t *message);

typedef enum { CALTOOL_WRITE_OK, CALTOOL_WRITE_OVERFLOW, CALTOOL_WRITE_INVALID_UTF8 } caltool_write_t;

caltool_write_t caltool_write_result(core_buf_t *text, const cal_slice_t *cal, int64_t now_utc, const cal_entry_t *const *events,
                          size_t count);
