#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_VIEW_PEOPLE_VIEW_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_VIEW_PEOPLE_VIEW_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { PEOPLE_VIEW_SHAPE_HEAD = 1, PEOPLE_VIEW_SHAPE_PERSON = 2, PEOPLE_VIEW_SHAPE_TEXT = 3 };

enum {
    PEOPLE_VIEW_KEY_PERSON = 1,
    PEOPLE_VIEW_KEY_NAME = 2,
    PEOPLE_VIEW_KEY_EMAIL = 3,
    PEOPLE_VIEW_KEY_COUNT = 4,
    PEOPLE_VIEW_KEY_ACTIVE = 5,
    PEOPLE_VIEW_KEY_REMOVED = 6,
    PEOPLE_VIEW_KEY_HOLDER = 7,
    PEOPLE_VIEW_KEY_CAP = 8,
    PEOPLE_VIEW_KEY_TEXT = 9
};

extern const ev_module people_view_module;

#endif
