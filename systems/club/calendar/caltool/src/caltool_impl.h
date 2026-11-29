#ifndef CALTOOL_SRC_IMPL_H
#define CALTOOL_SRC_IMPL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/calendar/caltool/caltool.h"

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

bool caltool_list_upcoming_events(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

bool caltool_lower_equal(core_str_t a, core_str_t b);

uint8_t caltool_brand_by_name(const cal_slice_t *cal, core_str_t name);

enum { CALTOOL_TEXT_BUDGET = 24000, CALTOOL_LAST_DAY = 84005, CALTOOL_UUID_TEXT = 36 };

typedef struct {
    int32_t from_night;
    int32_t to_night;
    bool range;
    uint8_t brand;
    bool by_series;
    uint8_t series[CLUB_ID_BYTES];
    int64_t offset;
} caltool_find_query_t;

bool caltool_parse_find(const cal_slice_t *cal, const json_value_t *args, caltool_find_query_t *query,
                        core_buf_t *message);

bool caltool_find_events(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

bool caltool_list_series(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

bool caltool_tool_error(core_buf_t *text, bool *is_error, const char *message);

bool caltool_tool_unavailable(core_buf_t *text, bool *is_error);

const caltool_bound_t *caltool_ready(const void *ctx);

bool caltool_tool_finish(core_buf_t *text, bool *is_error, size_t start, caltool_write_t rc);

bool caltool_put_plain(core_buf_t *b, core_str_t text);

void caltool_put_day(core_buf_t *b, int32_t day);

void caltool_put_span(core_buf_t *b, int64_t start_utc, int64_t end_utc);

void caltool_put_id(core_buf_t *b, const uint8_t id[CLUB_ID_BYTES]);

void caltool_put_count(core_buf_t *b, uint64_t n, const char *one, const char *many);
#endif
