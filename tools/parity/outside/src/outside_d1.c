#include "tools/parity/outside/src/outside_internal.h"

bool outside_d1_route(const parity_outside_request *request, parity_outside_route *route) {
    return outside_route_path(request, outside_d1_service, route);
}
