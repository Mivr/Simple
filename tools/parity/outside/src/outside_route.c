#include <string.h>

#include "tools/parity/outside/src/outside_internal.h"

const char outside_icash_host[] = "v5.icash.bg";
const char outside_d1_host[] = "api.cloudflare.com";
const char outside_viva_classic_host[] = "www.vivapayments.com";
const char outside_viva_accounts_host[] = "accounts.vivapayments.com";
const char outside_viva_api_host[] = "api.vivapayments.com";

static const char icash_prefix[] = "/clientapi/v1/";
static const char status_field[] = "OperationStatus";
static const char group_edit_field[] = "EditSaleItemGroupID";
static const char operations_list[] = "operations-list";
static const char group_add[] = "add-sale-item-group";
static const char update_suffix[] = ".update";

static bool same(core_str_t text, const char *literal) { return core_str_eq(text, core_str_from_cstr(literal)); }

static bool starts(core_str_t text, const char *literal, core_str_t *rest) {
    size_t length = strlen(literal);
    if (text.len < length || memcmp(text.ptr, literal, length) != 0) return false;
    *rest = (core_str_t){text.ptr + length, text.len - length};
    return true;
}

static bool put(parity_outside_route *route, core_str_t text) {
    if (text.len > sizeof route->operation - route->length) return false;
    if (text.len > 0) memcpy(route->operation + route->length, text.ptr, text.len);
    route->length += text.len;
    return true;
}

static const char upper_letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const char lower_letters[] = "abcdefghijklmnopqrstuvwxyz";

char outside_lower_of(char letter) {
    const char *found = letter == '\0' ? NULL : strchr(upper_letters, letter);
    return found == NULL ? letter : lower_letters[found - upper_letters];
}

static bool put_lower(parity_outside_route *route, core_str_t text) {
    if (text.len > sizeof route->operation - route->length) return false;
    for (size_t index = 0; index < text.len; index++) route->operation[route->length++] = outside_lower_of(text.ptr[index]);
    return true;
}

static bool field_at(core_str_t body, size_t start, core_str_t name) {
    if (start > 0 && body.ptr[start - 1u] != '&') return false;
    if (body.len - start <= name.len || body.ptr[start + name.len] != '=') return false;
    return memcmp(body.ptr + start, name.ptr, name.len) == 0;
}

bool outside_form_value(core_str_t body, const char *name, core_str_t *value) {
    core_str_t wanted = core_str_from_cstr(name);
    for (size_t start = 0; start + wanted.len < body.len; start++) {
        size_t end;
        if (!field_at(body, start, wanted)) continue;
        start += wanted.len + 1u;
        end = start;
        while (end < body.len && body.ptr[end] != '&') end++;
        *value = (core_str_t){body.ptr + start, end - start};
        return true;
    }
    return false;
}

static bool icash_route(const parity_outside_request *request, parity_outside_route *route) {
    core_str_t method;
    core_str_t value;
    if (!starts(request->path, icash_prefix, &method) || method.len == 0) return false;
    route->service = outside_icash_service;
    if (!put(route, method)) return false;
    if (same(method, operations_list) && outside_form_value(request->body, status_field, &value)) {
        return put(route, (core_str_t){".", 1}) && put_lower(route, value);
    }
    if (same(method, group_add) && outside_form_value(request->body, group_edit_field, &value)) {
        return put(route, core_str_from_cstr(update_suffix));
    }
    return true;
}

static char path_letter(char letter) { return letter == '/' ? '.' : outside_lower_of(letter); }

static bool path_route(const parity_outside_request *request, const char *service, parity_outside_route *route) {
    core_str_t path = request->path;
    for (size_t index = 0; index < path.len; index++) {
        if (path.ptr[index] == '?') path.len = index;
    }
    while (path.len > 0 && path.ptr[0] == '/') path = (core_str_t){path.ptr + 1, path.len - 1u};
    route->service = service;
    if (path.len == 0 || path.len > sizeof route->operation) return false;
    for (size_t index = 0; index < path.len; index++) route->operation[route->length++] = path_letter(path.ptr[index]);
    return true;
}

static bool viva_host(core_str_t host) {
    return same(host, outside_viva_classic_host) || same(host, outside_viva_accounts_host) ||
           same(host, outside_viva_api_host);
}

bool parity_outside_route_of(const parity_outside_request *request, uint32_t services, parity_outside_route *route) {
    if (request == NULL || route == NULL) return false;
    memset(route, 0, sizeof *route);
    if ((services & PARITY_OUTSIDE_ICASH) != 0 && same(request->host, outside_icash_host)) {
        return icash_route(request, route);
    }
    if ((services & PARITY_OUTSIDE_D1) != 0 && same(request->host, outside_d1_host)) {
        return outside_d1_route(request, route);
    }
    if ((services & PARITY_OUTSIDE_VIVA) != 0 && viva_host(request->host)) {
        return path_route(request, outside_viva_service, route);
    }
    return false;
}

core_str_t parity_outside_operation(const parity_outside_route *route) {
    if (route == NULL || route->length > sizeof route->operation) return (core_str_t){NULL, 0};
    return (core_str_t){route->operation, route->length};
}

bool outside_route_put(parity_outside_route *route, core_str_t text) { return put(route, text); }

bool outside_route_put_lower(parity_outside_route *route, core_str_t text) { return put_lower(route, text); }

bool outside_route_path(const parity_outside_request *request, const char *service, parity_outside_route *route) {
    return path_route(request, service, route);
}
