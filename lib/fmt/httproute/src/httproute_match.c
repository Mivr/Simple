#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/src/httproute_internal.h"

enum { ROUTE_NO_ROW = UINT16_MAX };

bool httproute_origin(const core_str_t *origins, uint8_t count, core_str_t origin) {
    if (count > HTTPROUTE_ORIGINS_MAX || (origins == NULL && count > 0)) {
        return false;
    }
    if (origin.ptr == NULL) {
        return origin.len == 0;
    }
    for (uint8_t index = 0; index < count; index++) {
        if (httproute_same_bytes(origin, origins[index])) {
            return true;
        }
    }
    return false;
}

static bool row_holds(const httproute_row *row, core_str_t path) {
    return row->path.len > 0 && row->path.len <= HTTPROUTE_PATH_MAX && httproute_same_bytes(row->path, path);
}

static uint16_t row_of(const httproute_table *table, core_str_t path) {
    if (table == NULL || table->rows == NULL || table->count > HTTPROUTE_ROWS_MAX) {
        return ROUTE_NO_ROW;
    }
    for (uint16_t index = 0; index < table->count; index++) {
        if (row_holds(&table->rows[index], path)) {
            return index;
        }
    }
    return ROUTE_NO_ROW;
}

httproute_rc httproute_match(const httproute_table *table, core_str_t path, uint8_t verb, uint16_t *row) {
    uint16_t found = row_of(table, path);
    if (row != NULL) {
        *row = found;
    }
    if (found == ROUTE_NO_ROW) {
        return HTTPROUTE_NO_PATH;
    }
    if ((table->rows[found].verbs & httproute_verb_bit(verb)) == 0) {
        return HTTPROUTE_NO_VERB;
    }
    return HTTPROUTE_SERVE;
}
