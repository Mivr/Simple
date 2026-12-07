#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_TESTS_CALENDAR_VIEW_BENCH_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_TESTS_CALENDAR_VIEW_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

enum {
    VB_NOON_DEC_4 = 1796378400,
    VB_START = 1796414400,
    VB_END = 1796443200,
    VB_HOUR = 3600,
    VB_DAY = 86400,
    VB_BOOK_BYTES = 70000,
    VB_TEXT_MAX = 4096,
    VB_SCRATCH_BYTES = sizeof(calendar_view_scratch)
};

typedef struct vb_direct_run {
    unsigned char bytes[VB_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
    bool without_state;
    bool without_scratch;
} vb_direct_run;

typedef struct vb_reply {
    bool is_error;
    const char *text;
} vb_reply;

bool vb_open(void);
bool vb_reset(void);
const evtest *calendar_view_vb_get(void);
bool vb_standard(void);
bool vb_brand(uint8_t brand, const char *name, const char *url_base);
venue_calendar_entry *vb_event(unsigned number, int64_t start_utc, int64_t end_utc, const char *name);
bool vb_published(unsigned number, int64_t start_utc, int64_t end_utc, const char *name);
bool vb_series(unsigned number, const char *name);
bool vb_link(unsigned event, unsigned series);
void vb_event_id(uint8_t identity[16], unsigned number);
void vb_series_id(uint8_t identity[16], unsigned number);
venue_calendar_calendar *vb_staged(void);
evtest_rc calendar_view_vb_publish(void);
void vb_set_now(int64_t seconds);
void vb_set_time_us(int64_t time_us);
int32_t calendar_view_vb_day(const char *text);

calendar_answered calendar_view_vb_answered(uint16_t tool, uint8_t outcome);
calendar_answered vb_upcoming(uint8_t limit, uint8_t brand);
calendar_answered vb_find(const char *from_date, const char *to_date);
calendar_answered vb_date(const char *date);
calendar_answered vb_list_series(void);
evtest_rc calendar_view_vb_deliver(const calendar_answered *answered, const char *tail, bool stored);
evtest_rc calendar_view_vb_deliver_bytes(const calendar_answered *answered, const unsigned char *tail, uint32_t length);
bool calendar_view_vb_rendered(core_str_t *text, bool *is_error);
bool vb_shows(const calendar_answered *answered);
bool vb_shows_stored(const calendar_answered *answered);
const char *calendar_view_vb_text(void);
size_t vb_text_bytes(void);
bool vb_is_error(void);
bool vb_text_is(const char *expected);
bool vb_reply_is(const calendar_answered *answered, const char *tail, const vb_reply *reply);
bool vb_stored_reply_is(const calendar_answered *answered, const char *tail, const vb_reply *reply);
bool vb_payload_is(const unsigned char *payload, uint32_t bytes, const vb_reply *reply, core_str_t text);
size_t vb_lines(void);
bool vb_has(const char *part);
const char *vb_last_line(void);

void calendar_view_vb_direct(const calendar_answered *answered, const char *tail, uint32_t tail_bytes, vb_direct_run *run);
bool calendar_view_vb_direct_text(const vb_direct_run *run, core_str_t *text, bool *is_error);

#endif
