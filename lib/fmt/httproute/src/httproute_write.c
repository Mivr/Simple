#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/src/httproute_internal.h"
#include "lib/fmt/httpsrv/httpsrv.h"

enum { ALLOW_ROOM = 64, LIST_SEPARATOR_LENGTH = sizeof ", " - 1 };

static const char allow_name[] = "Allow";
static const char content_type_name[] = "Content-Type";
static const char json_type[] = "application/json";

static void put_allow(core_buf_t *allow, uint8_t allow_verbs) {
    for (uint8_t verb = HTTPROUTE_POST; verb <= HTTPROUTE_PATCH; verb++) {
        if ((allow_verbs & httproute_verb_bit(verb)) == 0) {
            continue;
        }
        if (core_buf_len(allow) > 0) {
            core_buf_put(allow, ", ", LIST_SEPARATOR_LENGTH);
        }
        core_buf_put_str(allow, httproute_verb_name(verb));
    }
}

bool httproute_write_bare(uint16_t status, uint8_t allow_verbs, core_buf_t *answer) {
    char allow_bytes[ALLOW_ROOM];
    core_buf_t allow;
    httpsrv_hdr_t header;
    if (answer == NULL || !core_buf_init(&allow, allow_bytes, sizeof allow_bytes)) {
        return false;
    }
    put_allow(&allow, allow_verbs);
    if (core_buf_overflow(&allow)) {
        return false;
    }
    header = (httpsrv_hdr_t){{allow_name, sizeof allow_name - 1u}, core_buf_str(&allow)};
    return httpsrv_write_response(answer, status, &header, header.value.len > 0 ? 1u : 0u, (core_str_t){NULL, 0}, false);
}

bool httproute_write_json(uint16_t status, core_str_t body, core_buf_t *answer) {
    httpsrv_hdr_t header = {{content_type_name, sizeof content_type_name - 1u}, {json_type, sizeof json_type - 1u}};
    return httpsrv_write_response(answer, status, &header, 1u, body, false);
}
