#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

bool viva_parse_iban_clean(core_str_t raw, char out[BANK_IBAN_MAX], uint8_t *length) {
    char clean[BANK_IBAN_MAX];
    size_t kept = 0;
    if (raw.ptr == NULL || raw.len > VIVA_PARSE_IBAN_RAW_MAX) return false;
    for (size_t place = 0; place < raw.len; place++) {
        char byte = raw.ptr[place];
        if (byte == ' ') continue;
        if (kept == BANK_IBAN_MAX) return false;
        clean[kept++] = byte >= 'a' && byte <= 'z' ? (char)(byte - 'a' + 'A') : byte;
    }
    if (!argcode_iban_valid((core_str_t){clean, kept})) return false;
    memset(out, 0, BANK_IBAN_MAX);
    memcpy(out, clean, kept);
    *length = (uint8_t)kept;
    return true;
}
