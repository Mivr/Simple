#include "systems/club/books/recon/recon.h"

static core_str_t recon_no_text(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

core_str_t recon_text(const recon_slice_t *slice, uint32_t match, uint8_t field) {
    (void)slice;
    (void)match;
    (void)field;
    return recon_no_text();
}

core_str_t recon_kind_name(uint8_t kind) {
    (void)kind;
    return recon_no_text();
}

bool recon_kind_from_name(core_str_t name, uint8_t *kind) {
    (void)name;
    (void)kind;
    return false;
}

core_str_t recon_reason_name(uint8_t reason) {
    (void)reason;
    return recon_no_text();
}

bool recon_reason_from_name(core_str_t name, uint8_t *reason) {
    (void)name;
    (void)reason;
    return false;
}

core_str_t recon_undocumented_name(uint8_t undocumented) {
    (void)undocumented;
    return recon_no_text();
}

bool recon_undocumented_from_name(core_str_t name, uint8_t *undocumented) {
    (void)name;
    (void)undocumented;
    return false;
}
