#ifndef SYSTEMS_VENUE_FEEDBACK_FEEDBACK_VIEW_SRC_FEEDBACK_VIEW_GLUE_H
#define SYSTEMS_VENUE_FEEDBACK_FEEDBACK_VIEW_SRC_FEEDBACK_VIEW_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/feedback/feedback_view/feedback_view.h"
#include "systems/venue/feedback/requests/requests.h"
#include "systems/venue/shared/venue_people/venue_people.h"

typedef struct {
    const feedback_answered *answered;
    const requests_book *book;
    const venue_people_people *people;
    core_str_t text;
    int64_t now;
    bool time_known;
} feedback_view_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} feedback_view_plan;

typedef struct {
    size_t first;
    size_t newest;
    size_t total;
} feedback_view_range;

unsigned char *feedback_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const requests_book *feedback_view_read_book(const ev_view *view);
const venue_people_people *feedback_view_read_people(const ev_view *view);

void feedback_view_on_answered(const ev_view *view, const ev_head *head, const feedback_answered *event, ev_out *out);
feedback_view_plan feedback_view_plan_for(const feedback_view_subject *subject, uint32_t tail_bytes);
feedback_view_plan feedback_view_plan_write(const feedback_view_subject *subject);
feedback_view_plan feedback_view_plan_refusal(const feedback_view_subject *subject);
feedback_view_plan feedback_view_plan_read(const feedback_view_subject *subject);
feedback_view_plan feedback_view_broken(void);

void feedback_view_put_id(rows *builder, uint32_t request);
void feedback_view_put_date(rows *builder, int64_t utc);
void feedback_view_put_time(rows *builder, int64_t utc);
void feedback_view_put_name(rows *builder, const venue_people_people *people, uint32_t person);
size_t feedback_view_name_bytes(const venue_people_people *people, uint32_t person);
void feedback_view_put_indented(rows *builder, uint8_t key, core_str_t text);
size_t feedback_view_indented_bytes(core_str_t text);
void feedback_view_put_count(rows *builder, uint64_t count, const char *one, const char *many);
const char *feedback_view_kind_word(uint8_t kind);
const char *feedback_view_status_word(uint8_t kind, uint8_t status);
void feedback_view_put_status_of(rows *builder, const requests_entry *entry);

void feedback_view_put_line(rows *builder, const feedback_view_subject *subject, uint32_t request);
bool feedback_view_recent(const feedback_view_subject *subject, int64_t utc);

void feedback_view_fill_added(rows *builder, const void *subject);
void feedback_view_fill_commented(rows *builder, const void *subject);
void feedback_view_fill_edited(rows *builder, const void *subject);
void feedback_view_fill_withdrawn(rows *builder, const void *subject);
void feedback_view_fill_moved(rows *builder, const void *subject);
void feedback_view_fill_refused(rows *builder, const void *subject);
void feedback_view_fill_nobody(rows *builder, const void *subject);
void feedback_view_fill_bad_arguments(rows *builder, const void *subject);
void feedback_view_fill_broken(rows *builder, const void *subject);
void feedback_view_fill_list(rows *builder, const void *subject);
void feedback_view_fill_offset(rows *builder, const void *subject);
void feedback_view_fill_get(rows *builder, const void *subject);
void feedback_view_fill_comments_from(rows *builder, const void *subject);

bool feedback_view_edit_bits(const feedback_view_subject *subject, uint8_t *edits);
requests_filter feedback_view_filter(const feedback_view_subject *subject);
size_t feedback_view_list_total(const feedback_view_subject *subject);
size_t feedback_view_comment_total(const feedback_view_subject *subject, uint32_t request);
size_t feedback_view_comments_highest(const feedback_view_subject *subject);

void feedback_view_put_history(rows *builder, const feedback_view_subject *subject, uint32_t request);
void feedback_view_put_comments(rows *builder, const feedback_view_subject *subject, uint32_t request);
void feedback_view_put_title_line(rows *builder, const feedback_view_subject *subject, uint32_t request);
void feedback_view_put_title(rows *builder, const feedback_view_subject *subject, uint32_t request);

#endif
