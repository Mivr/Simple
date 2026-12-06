#ifndef TOOLS_CONVERT_VENUE_TESTS_VENUE_STAFF_KIT_H
#define TOOLS_CONVERT_VENUE_TESTS_VENUE_STAFF_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/catalog/staff_catalog.h"
#include "tools/convert/venue/old/old_staff.h"
#include "tools/convert/venue/tests/venue_kit.h"

enum { ST_NOW = 1767200000, ST_SINCE = 1767100000, ST_DECIDED = 1767150000 };

typedef struct st_stage_shape {
    uint8_t series;
    uint8_t first;
    uint8_t count;
    uint8_t total;
} st_stage_shape;

void st_use(void);
void st_stage(uint32_t corr, const st_stage_shape *shape);
void st_commit(uint32_t corr, uint8_t series, uint8_t total);
void st_event(uint8_t *event, uint8_t seed);
bool st_converted(void);
const unsigned char *st_tail(int index, uint32_t fixed);
void st_planned(uint32_t corr, uint8_t count, uint16_t index);

#endif
