#ifndef CALTOOL_TESTS_CTHUB_H
#define CALTOOL_TESTS_CTHUB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/hub/hub.h"
#include "systems/club/calendar/caltool/caltool.h"

enum { CTH_UPCOMING = 0, CTH_FIND = 1, CTH_SERIES = 2, CTH_TEXT_CAP = 32768 };

enum { CTH_EVENT_TAG = 0xE1, CTH_SERIES_TAG = 0x5E };

typedef struct {
    unsigned n;
    int64_t start_utc;
    int64_t end_utc;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t status;
} cth_event_t;

bool cth_open(void);
bool cth_submit(uint16_t type, const void *payload, size_t n);
bool cth_replay(uint16_t type, const void *payload, size_t n);
void cth_id(uint8_t id[CLUB_ID_BYTES], uint8_t tag, unsigned n);
bool cth_brand(uint8_t brand, const char *name);
bool cth_event(const cth_event_t *e);
bool cth_published(unsigned n, int64_t start_utc, int64_t end_utc, const char *name);
bool cth_name(unsigned n, const char *name, size_t len);
bool cth_series(unsigned s, const char *name);
bool cth_in_series(unsigned n, unsigned s);
void cth_set_now(int64_t now_utc);
bool cth_bind(void);
bool cth_call(size_t tool, const char *args_json, size_t text_cap, bool *is_error);
bool cth_call_ctx(size_t tool, void *ctx, const char *args_json, bool *is_error);
const char *cth_text(void);
size_t cth_text_len(void);
const cal_slice_t *cth_slice(void);
caltool_bound_t *cth_bound(void);
club_env_t *cth_env(void);
club_call_t *cth_call_info(void);
#endif
