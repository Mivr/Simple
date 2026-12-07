#ifndef SYSTEMS_FRONT_NOTIFY_ALERTS_SRC_ALERTS_GLUE_H
#define SYSTEMS_FRONT_NOTIFY_ALERTS_SRC_ALERTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/catalog/notify_catalog.h"

enum { ALERTS_ALREADY_DONE = 255, ALERTS_MICROSECONDS = 1000000 };

typedef struct alerts_fields {
    uint16_t kind;
    int32_t night;
    const uint8_t *subject;
    core_str_t title;
} alerts_fields;

typedef struct alerts_mark {
    const notify_mark_done *event;
    core_str_t note;
} alerts_mark;

const alerts_list *alerts_read_list(const ev_view *view);

unsigned char *alerts_emit_notify_opened(ev_out *out, const notify_opened *event, uint32_t tail_bytes);
bool alerts_emit_notify_rejected(ev_out *out, const notify_rejected *event);
bool alerts_emit_notify_refused(ev_out *out, const notify_refused *event);
unsigned char *alerts_emit_notify_done(ev_out *out, const notify_done *event, uint32_t tail_bytes);
unsigned char *alerts_emit_notify_answered(ev_out *out, const notify_answered *event, uint32_t tail_bytes);

void alerts_on_raise(const ev_view *view, const ev_head *head, const notify_raise *event, ev_out *out);
void alerts_on_mark_done(const ev_view *view, const ev_head *head, const notify_mark_done *event, ev_out *out);
void alerts_list_on_opened(alerts_list *state, const ev_head *head, const notify_opened *event, ev_bytes tail);
void alerts_list_on_done(alerts_list *state, const ev_head *head, const notify_done *event, ev_bytes tail);
void alerts_list_on_rejected(alerts_list *state, const ev_head *head, const notify_rejected *event);
void alerts_list_on_refused(alerts_list *state, const ev_head *head, const notify_refused *event);

bool alerts_call_holds(const call_request *call);
core_str_t alerts_view_text(const ev_view *view, uint32_t declared);
int64_t alerts_seconds_of(int64_t time_us);
bool alerts_all_zero(const uint8_t *bytes, size_t count);
bool alerts_title_ok(core_str_t title);
uint8_t alerts_fields_problem(const alerts_fields *fields);
uint8_t alerts_mark_problem(const alerts_list *list, const alerts_mark *mark);

uint32_t alerts_index_find(const alerts_list *list, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
void alerts_index_insert(alerts_list *list, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES],
                         uint16_t notification);

bool alerts_say_new(ev_out *out, const notify_raise *raise, core_str_t title);
bool alerts_record_fits(const alerts_record *record);
bool alerts_say_existing(ev_out *out, const alerts_record *record);
bool alerts_reject(ev_out *out, const notify_raise *raise, uint8_t reason);
bool alerts_say_done(ev_out *out, const alerts_mark *mark);
bool alerts_say_refused(ev_out *out, const alerts_mark *mark, uint8_t reason);
bool alerts_answer(ev_out *out, const alerts_mark *mark, uint8_t outcome, uint8_t reason);

#endif
