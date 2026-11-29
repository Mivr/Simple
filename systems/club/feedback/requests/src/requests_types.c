#include "systems/club/feedback/requests/src/requests_internal.h"

const ev_type_t requests_types[] = {
    {REQUESTS_OPEN, REQUESTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(requests_open_t), "requests.open"},
    {REQUESTS_PUT_TEXT, REQUESTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(textparts_part_t), "requests.put_text"},
    {REQUESTS_EDIT, REQUESTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(requests_edit_t), "requests.edit"},
    {REQUESTS_SET_STATUS, REQUESTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(requests_status_t), "requests.set_status"},
    {REQUESTS_COMMENT, REQUESTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(requests_comment_t), "requests.comment"},
    {REQUESTS_OPENED, REQUESTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(requests_open_t), "requests.opened"},
    {REQUESTS_TITLE_PART, REQUESTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "requests.title_part"},
    {REQUESTS_BODY_PART, REQUESTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "requests.body_part"},
    {REQUESTS_EDITED, REQUESTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(requests_edit_t), "requests.edited"},
    {REQUESTS_STATUS_SET, REQUESTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(requests_status_t), "requests.status_set"},
    {REQUESTS_COMMENTED, REQUESTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(requests_comment_t), "requests.commented"},
    {REQUESTS_COMMENT_PART, REQUESTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "requests.comment_part"},
    {REQUESTS_REJECTED, REQUESTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(requests_rejected_t), "requests.rejected"},
};

const size_t requests_n_types = sizeof(requests_types) / sizeof(requests_types[0]);

_Static_assert(sizeof(requests_types) / sizeof(requests_types[0]) == 13, "five commands and eight facts");

const ev_type_t *requests_row(uint16_t id) {
    size_t i;
    for (i = 0; i < sizeof(requests_types) / sizeof(requests_types[0]); i++) {
        if (requests_types[i].id == id) return &requests_types[i];
    }
    return NULL;
}

static const uint16_t list_in[] = {REQUESTS_OPENED,     REQUESTS_TITLE_PART, REQUESTS_EDITED,
                                   REQUESTS_STATUS_SET, REQUESTS_COMMENTED,  REQUESTS_REJECTED};
static const uint16_t bodies_in[] = {REQUESTS_OPENED, REQUESTS_BODY_PART, REQUESTS_EDITED};
static const uint16_t comments_in[] = {REQUESTS_COMMENTED, REQUESTS_COMMENT_PART};
static const uint16_t history_in[] = {REQUESTS_EDITED, REQUESTS_STATUS_SET};

static const uint16_t react_in[] = {REQUESTS_OPEN, REQUESTS_PUT_TEXT, REQUESTS_EDIT, REQUESTS_SET_STATUS,
                                    REQUESTS_COMMENT};
static const uint8_t react_reads[] = {REQUESTS_SLICE_LIST, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS,
                                      REQUESTS_SLICE_HISTORY};
static const uint16_t react_emits[] = {REQUESTS_OPENED,     REQUESTS_TITLE_PART, REQUESTS_BODY_PART,
                                       REQUESTS_EDITED,     REQUESTS_STATUS_SET, REQUESTS_COMMENTED,
                                       REQUESTS_COMMENT_PART, REQUESTS_REJECTED};

static const club_fold_t requests_folds[] = {
    {REQUESTS_SLICE_LIST, sizeof(requests_slice_t), requests_fold_list, list_in,
     (uint8_t)(sizeof list_in / sizeof list_in[0]), "requests.list"},
    {REQUESTS_SLICE_BODIES, sizeof(requests_bodies_t), requests_fold_bodies, bodies_in,
     (uint8_t)(sizeof bodies_in / sizeof bodies_in[0]), "requests.bodies"},
    {REQUESTS_SLICE_COMMENTS, sizeof(requests_comments_t), requests_fold_comments, comments_in,
     (uint8_t)(sizeof comments_in / sizeof comments_in[0]), "requests.comments"},
    {REQUESTS_SLICE_HISTORY, sizeof(requests_history_t), requests_fold_history, history_in,
     (uint8_t)(sizeof history_in / sizeof history_in[0]), "requests.history"},
};

static const club_reactor_t requests_reactors[] = {
    {requests_react, react_in, (uint8_t)(sizeof react_in / sizeof react_in[0]), react_reads,
     (uint8_t)(sizeof react_reads / sizeof react_reads[0]), react_emits,
     (uint8_t)(sizeof react_emits / sizeof react_emits[0]), 1, CLUB_RANK_DOMAIN, "requests.react"},
};

const club_module_t requests_module = {
    "requests",
    requests_types,
    (uint16_t)(sizeof(requests_types) / sizeof(requests_types[0])),
    requests_folds,
    (uint8_t)(sizeof requests_folds / sizeof requests_folds[0]),
    requests_reactors,
    (uint8_t)(sizeof requests_reactors / sizeof requests_reactors[0]),
};
