#ifndef LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_COMPLETE_H
#define LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_COMPLETE_H

#include <stdbool.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/view/declare/declare.h"

bool endpoints_complete(const endpoints_state *state, const declare_table *table);

#endif
