#ifndef SYSTEMS_MONEY_POS_CHANGES_SRC_CHANGES_GLUE_H
#define SYSTEMS_MONEY_POS_CHANGES_SRC_CHANGES_GLUE_H

#include "systems/money/pos/changes/changes.h"
#include "systems/money/pos/changes/src/changes_part.h"

void changes_on_request_add(const ev_view *view, const ev_head *head, const pos_request_add *event, ev_out *out);
void changes_on_request_change(const ev_view *view, const ev_head *head, const pos_request_change *event, ev_out *out);
void changes_on_request_category_add(const ev_view *view, const ev_head *head, const pos_request_category_add *event, ev_out *out);
void changes_on_request_category_change(const ev_view *view, const ev_head *head, const pos_request_category_change *event,
                                        ev_out *out);
void changes_on_request_category_discard(const ev_view *view, const ev_head *head, const pos_request_category_discard *event,
                                         ev_out *out);
void changes_on_change_done(const ev_view *view, const ev_head *head, const pos_change_done *event, ev_out *out);
void changes_on_change_refused(const ev_view *view, const ev_head *head, const pos_failure *event, ev_out *out);
void changes_on_category_done(const ev_view *view, const ev_head *head, const pos_category_done *event, ev_out *out);
void changes_on_category_refused(const ev_view *view, const ev_head *head, const pos_failure *event, ev_out *out);
void changes_on_put_category(const ev_view *view, const ev_head *head, const pos_put_category *event, ev_out *out);
void changes_on_put_category_name(const ev_view *view, const ev_head *head, const pos_group *event, ev_out *out);
void changes_on_categories_complete(const ev_view *view, const ev_head *head, const pos_categories_complete *event, ev_out *out);

#endif
