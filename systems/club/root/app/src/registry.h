#ifndef APP_SRC_REGISTRY_H
#define APP_SRC_REGISTRY_H

#include <stddef.h>

#include "systems/club/base/kit/kit.h"

extern const club_module_t *const app_modules[];
extern const size_t app_n_modules;
extern const club_toolset_t *const app_toolsets[];
extern const size_t app_n_toolsets;
extern const club_adapter_t *const app_adapters[];
extern const size_t app_n_adapters;
extern const mcp_family_t *const app_families;
extern const size_t app_n_families;
#endif
