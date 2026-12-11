#ifndef TOOLS_PARITY_OUTSIDE_SRC_OUTSIDE_INTERNAL_H
#define TOOLS_PARITY_OUTSIDE_SRC_OUTSIDE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/parity/outside/parity_outside.h"

extern const char outside_icash_service[];
extern const char outside_d1_service[];
extern const char outside_viva_service[];
extern const char outside_icash_host[];
extern const char outside_d1_host[];
extern const char outside_viva_classic_host[];
extern const char outside_viva_accounts_host[];
extern const char outside_viva_api_host[];

bool outside_form_value(core_str_t body, const char *name, core_str_t *value);
bool outside_route_put(parity_outside_route *route, core_str_t text);
bool outside_route_put_lower(parity_outside_route *route, core_str_t text);
char outside_lower_of(char letter);
bool outside_route_path(const parity_outside_request *request, const char *service, parity_outside_route *route);
bool outside_d1_route(const parity_outside_request *request, parity_outside_route *route);
core_str_t outside_canary(uint32_t index);
uint32_t outside_canary_service(uint32_t index);

#endif
