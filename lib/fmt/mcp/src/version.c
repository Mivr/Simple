#include "lib/fmt/mcp/src/internal.h"

enum { VERSIONS_SERVED = 4, MODERN_AT = 0, NEWEST_LEGACY_AT = 1 };

static const core_str_t k_versions[VERSIONS_SERVED] = {
    {"2026-07-28", 10},
    {"2025-11-25", 10},
    {"2025-06-18", 10},
    {"2025-03-26", 10},
};

const core_str_t *mcpi_versions(size_t *n) {
    *n = VERSIONS_SERVED;
    return k_versions;
}

bool mcpi_version_served(core_str_t v) {
    for (size_t k = 0; k < VERSIONS_SERVED; k++) {
        if (core_str_eq(v, k_versions[k])) {
            return true;
        }
    }
    return false;
}

bool mcpi_version_modern(core_str_t v) { return core_str_eq(v, k_versions[MODERN_AT]); }

bool mcpi_version_legacy(core_str_t v) { return mcpi_version_served(v) && !mcpi_version_modern(v); }

core_str_t mcpi_version_for_initialize(const json_value_t *params) {
    core_str_t asked = {NULL, 0};
    if (json_get_str(json_obj_get(params, mcpi_s("protocolVersion")), &asked) && mcpi_version_legacy(asked)) {
        return asked;
    }
    return k_versions[NEWEST_LEGACY_AT];
}
