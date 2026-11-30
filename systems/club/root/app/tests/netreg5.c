#include "systems/club/people/people/people.h"
#include "systems/club/root/app/src/registry.h"
#include "systems/club/root/app/tests/netfx.h"

const club_module_t *const app_modules[] = {&people_module, &fxn_records_module, &fxn_probe_module};
const size_t app_n_modules = sizeof app_modules / sizeof app_modules[0];
const club_toolset_t *const app_toolsets[] = {&fxn_toolset};
const size_t app_n_toolsets = sizeof app_toolsets / sizeof app_toolsets[0];
const club_adapter_t *const app_adapters[] = {&fxn_pull_adapter, &fxn_push_adapter, &fxn_pull_adapter,
                                              &fxn_push_adapter, &fxn_pull_adapter};
const size_t app_n_adapters = sizeof app_adapters / sizeof app_adapters[0];

const mcp_family_t *const app_families = NULL;
const size_t app_n_families = 0;
