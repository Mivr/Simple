#ifndef CAL_SRC_CHECK_H
#define CAL_SRC_CHECK_H

#include "systems/club/calendar/cal/cal.h"

enum { CAL_VALID = 0 };

bool cal_text_is_valid(const char *text, size_t n);
uint8_t cal_core_problem(const cal_slice_t *s, const cal_event_core_t *c);
uint8_t cal_brand_problem(const cal_brand_t *b);
#endif
