#ifndef ALERTTOOL_H
#define ALERTTOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/people/people/people.h"

enum {
    ALERTTOOL_TEXT_BUDGET = 24000,
    ALERTTOOL_NOT_SHOWN_RESERVE = 128,
    ALERTTOOL_PAGE_LINES = 128,
    ALERTTOOL_FACTS_CAP = 2,
    ALERTTOOL_NEARLY_FULL_PERCENT = 10,
    ALERTTOOL_TOOLCTX_LIMIT = 1048576
};

typedef struct {
    const notify_slice_t *alerts;
    const notify_notes_t *notes;
    const people_slice_t *people;
    club_env_t env;
    uint32_t ids[ALERTTOOL_PAGE_LINES];
    ev_t facts[ALERTTOOL_FACTS_CAP];
    char note[NOTIFY_NOTE_MAX];
} alerttool_ctx_t;

_Static_assert(sizeof(alerttool_ctx_t) <= ALERTTOOL_TOOLCTX_LIMIT, "the context fits the root's tool memory");
_Static_assert(ALERTTOOL_FACTS_CAP >= NOTIFY_MAX_EMIT, "every fact of one command is read back");
_Static_assert(ALERTTOOL_PAGE_LINES <= NOTIFY_CAP, "a page never holds more lines than notifications exist");

extern const club_toolset_t alerttool_toolset;
#endif
