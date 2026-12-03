#ifndef APPS_DEMO_ROOT_TESTS_VARIANT_H
#define APPS_DEMO_ROOT_TESTS_VARIANT_H

#include "lib/drv/root/root.h"

enum { VARIANT_REFUSING_COUNTER = 62, VARIANT_SILENT_COUNTER = 63 };

extern const char VARIANT_FRONT_PATH[];

const root_config *variant_tally_root(void);
const root_config *variant_front_root(void);
const root_config *variant_refusing_front_root(void);

#endif
