#ifndef REQTOOL_H
#define REQTOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/kit/kit.h"
#include "systems/club/feedback/requests/requests.h"
#include "systems/club/people/people/people.h"

enum {
    REQTOOL_PAGE = 20,
    REQTOOL_COMMENTS_PAGE = 20,
    REQTOOL_CHANGES_SHOWN = 20,
    REQTOOL_NAME_SHOWN = 64,
    REQTOOL_RECENT_S = 604800
};

enum {
    REQTOOL_REQUEST_FEATURE = 0,
    REQTOOL_REPORT_BUG,
    REQTOOL_LIST_REQUESTS,
    REQTOOL_GET_REQUEST,
    REQTOOL_COMMENT_ON_REQUEST,
    REQTOOL_EDIT_REQUEST,
    REQTOOL_WITHDRAW_REQUEST,
    REQTOOL_SET_REQUEST_STATUS,
    REQTOOL_N_TOOLS
};

typedef struct {
    club_env_t env;
    const requests_slice_t *requests;
    const requests_bodies_t *bodies;
    const requests_comments_t *comments;
    const requests_history_t *history;
    const people_slice_t *people;
} reqtool_ctx_t;

extern const club_toolset_t reqtool_toolset;
#endif
