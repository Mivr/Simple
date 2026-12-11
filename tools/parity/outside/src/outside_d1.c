#include <string.h>

#include "tools/parity/outside/src/outside_internal.h"

static const char sql_key[] = "\"sql\"";
static const char query_name[] = "query";
static const char query_suffix[] = "/query";

static bool letter(char text) {
    return (text >= 'a' && text <= 'z') || (text >= 'A' && text <= 'Z');
}

static bool blank(char text) { return text == ' ' || text == '\t' || text == '\n' || text == '\r'; }

static size_t past_blanks(core_str_t body, size_t place) {
    while (place < body.len && blank(body.ptr[place])) place++;
    return place;
}

static core_str_t first_word(core_str_t body) {
    size_t place = core_str_find(body, core_str_from_cstr(sql_key));
    size_t end;
    if (place == CORE_NPOS) return (core_str_t){NULL, 0};
    place = past_blanks(body, place + sizeof sql_key - 1u);
    if (place >= body.len || body.ptr[place] != ':') return (core_str_t){NULL, 0};
    place = past_blanks(body, place + 1u);
    if (place >= body.len || body.ptr[place] != '"') return (core_str_t){NULL, 0};
    place = past_blanks(body, place + 1u);
    end = place;
    while (end < body.len && letter(body.ptr[end])) end++;
    return (core_str_t){body.ptr + place, end - place};
}

static bool ends_with(core_str_t text, const char *literal) {
    size_t length = strlen(literal);
    return text.len >= length && memcmp(text.ptr + text.len - length, literal, length) == 0;
}

bool outside_d1_route(const parity_outside_request *request, parity_outside_route *route) {
    core_str_t word = first_word(request->body);
    route->service = outside_d1_service;
    if (!ends_with(request->path, query_suffix)) return false;
    if (!outside_route_put(route, core_str_from_cstr(query_name))) return false;
    if (word.len == 0) return true;
    return outside_route_put(route, (core_str_t){".", 1}) && outside_route_put_lower(route, word);
}
