#ifndef TOOLS_CONVERT_VENUE_TESTS_VENUE_DIRECT_KIT_H
#define TOOLS_CONVERT_VENUE_TESTS_VENUE_DIRECT_KIT_H

#include "lib/rt/evdecl/evdecl.h"
#include "tools/convert/frame/convert.h"

convert_rc convert_venue_kit_direct_convert(const ev_application *application, convert_report *report);
int convert_venue_kit_direct_read(void);

#endif
