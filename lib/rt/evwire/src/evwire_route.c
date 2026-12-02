#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

uint16_t evwire_route_into(const ev_route *route) {
    return route->into;
}

uint16_t evwire_route_into_kind(const ev_route *route) {
    return route->into_kind;
}
