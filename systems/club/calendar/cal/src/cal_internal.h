#pragma once

#include "systems/club/calendar/cal/cal.h"

enum { CAL_TYPE_VERSION = 1, CAL_NOT_FOUND = CAL_EVENTS_CAP, CAL_TYPE_ROWS = 11 };

const ev_type_t *cal_row(uint16_t id);
uint32_t cal_find(const cal_slice_t *s, const uint8_t *id);
bool cal_is_full(const cal_slice_t *s);
