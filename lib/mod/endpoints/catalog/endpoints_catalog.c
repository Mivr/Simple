#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

static const ev_field endpoints_verdict_fields[] = {
    {.name = "address.system", .scalar = EV_U16, .offset = offsetof(endpoints_verdict, address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "address.slot", .scalar = EV_U16, .offset = offsetof(endpoints_verdict, address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "row_kind", .scalar = EV_U8, .offset = offsetof(endpoints_verdict, row_kind), .count = 1,
     .bounded = true, .low = DECLARE_TOOL, .high = DECLARE_ENDPOINT},
    {.name = "verdict", .scalar = EV_U8, .offset = offsetof(endpoints_verdict, verdict), .count = 1,
     .bounded = true, .low = ENDPOINTS_ACCEPTED, .high = ENDPOINTS_MALFORMED},
    {.name = "row", .scalar = EV_U16, .offset = offsetof(endpoints_verdict, row), .count = 1,
     .bounded = true, .low = 0, .high = DECLARE_ROW_MAX},
    {.name = "generation", .scalar = EV_U32, .offset = offsetof(endpoints_verdict, generation), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(endpoints_verdict, reserved), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(endpoints_verdict, hash), .count = ENDPOINTS_HASH_BYTES},
};

const ev_entry endpoints_verdict_entry = {
    .name = "endpoints.verdict", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(endpoints_verdict),
    .fields = endpoints_verdict_fields, .field_count = sizeof endpoints_verdict_fields / sizeof endpoints_verdict_fields[0]};

static const ev_entry *const endpoints_entries[] = {
    &endpoints_verdict_entry,
};

const ev_catalog endpoints_library = {
    .name = "endpoints",
    .scope = EV_SCOPE_LIBRARY,
    .entries = endpoints_entries,
    .entry_count = sizeof endpoints_entries / sizeof endpoints_entries[0],
};

static bool endpoint_fits(const endpoints_endpoint *endpoint) {
    return endpoint->path_bytes <= ENDPOINTS_PATH_MAX;
}

static httproute_row route_row_of(const endpoints_endpoint *endpoint) {
    httproute_row row = {0};
    if (endpoint->accepted == 0) {
        return row;
    }
    row.path.ptr = endpoint->path;
    row.path.len = endpoint->path_bytes;
    row.verbs = endpoint->verbs;
    row.serve = endpoint->serve;
    return row;
}

bool endpoints_route_table(const endpoints_rows *rows, httproute_row *row_space, httproute_table *table) {
    if (rows == NULL || row_space == NULL || table == NULL) {
        return false;
    }
    if (rows->endpoint_count > ENDPOINTS_ROWS_MAX) {
        return false;
    }
    for (uint8_t index = 0; index < rows->endpoint_count; index++) {
        if (!endpoint_fits(&rows->endpoints[index])) {
            return false;
        }
    }
    for (uint8_t index = 0; index < rows->endpoint_count; index++) {
        row_space[index] = route_row_of(&rows->endpoints[index]);
    }
    *table = (httproute_table){.rows = row_space, .count = rows->endpoint_count};
    return true;
}
