#ifndef SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_SRC_NOTIFY_VIEW_GLUE_H
#define SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_SRC_NOTIFY_VIEW_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/notify_view/notify_view.h"
#include "systems/front/shared/front_people/front_people.h"

typedef struct {
    const notify_answered *answered;
    const alerts_list *list;
    const front_people_people *people;
    core_str_t text;
} notify_view_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} notify_view_plan;

unsigned char *notify_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const alerts_list *notify_view_read_list(const ev_view *view);
const front_people_people *notify_view_read_people(const ev_view *view);

void notify_view_on_answered(const ev_view *view, const ev_head *head, const notify_answered *event, ev_out *out);
notify_view_plan notify_view_plan_for(const notify_view_subject *subject, uint32_t tail_bytes);
notify_view_plan notify_view_plan_broken(void);
alerts_filter notify_view_filter(const notify_answered *answered);
bool notify_view_filter_valid(const notify_answered *answered);

void notify_view_put_date(rows *builder, int64_t day);
void notify_view_put_time(rows *builder, int64_t utc);
void notify_view_put_cents(rows *builder, int64_t cents);
void notify_view_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void notify_view_put_person(rows *builder, const front_people_people *people, uint32_t person);
void notify_view_put_subject(rows *builder, const alerts_record *record);
void notify_view_put_line(rows *builder, const notify_view_subject *subject, uint32_t notification);
void notify_view_put_open_left(rows *builder, const alerts_list *list);

void notify_view_fill_list(rows *builder, const void *subject);
void notify_view_fill_done(rows *builder, const void *subject);
void notify_view_fill_unchanged(rows *builder, const void *subject);
void notify_view_fill_refused(rows *builder, const void *subject);
void notify_view_fill_bad_arguments(rows *builder, const void *subject);
void notify_view_fill_broken(rows *builder, const void *subject);

#endif
