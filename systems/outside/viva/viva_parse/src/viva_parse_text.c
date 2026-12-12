#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

static bool is_letter(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
}

uint8_t viva_parse_status_code(core_str_t status_id) {
    static const char letters[] = "FEARX";
    const char *found;
    if (status_id.ptr == NULL || status_id.len == 0) return 0;
    if (status_id.ptr[0] == 'M' && (status_id.len == 1 || (status_id.len == 2 && is_letter(status_id.ptr[1])))) {
        return BANK_SALE_DISPUTED;
    }
    if (status_id.len != 1 || status_id.ptr[0] == '\0') return BANK_SALE_OTHER;
    found = strchr(letters, status_id.ptr[0]);
    return found == NULL ? BANK_SALE_OTHER : (uint8_t)(BANK_SALE_FINISHED + (found - letters));
}
