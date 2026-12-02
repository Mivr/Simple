#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/edge/access/tests/edgekit.h"
#include "lib/fmt/claims/claims.h"

enum { BUILD_BYTES = 81920 + 4096, TOKEN_BYTES = 2048, SIGNATURE_BACK = 10, CHUNK_BYTES = 4096 };

static char g_build[BUILD_BYTES];
static char g_bad[3][TOKEN_BYTES];
static const char *const header_names[3] = {"MCP-Protocol-Version: ", "Mcp-Method: ", "Mcp-Name: "};
static const char header_letters[3] = {'v', 'm', 'n'};

static core_str_t bad_signature(int slot, const char *token) {
    size_t len = strlen(token);
    char *copy = g_bad[slot];
    memset(copy, 0, TOKEN_BYTES);
    memcpy(copy, token, len);
    copy[len - SIGNATURE_BACK] = copy[len - SIGNATURE_BACK] == 'A' ? 'B' : 'A';
    return (core_str_t){copy, len};
}

core_str_t edgekit_token_text(edgekit_token token) {
    static const char *const texts[EDGEKIT_TOKENS] = {
        NULL, edgekit_token_ok, edgekit_token_reader, edgekit_token_other_service, NULL, NULL, NULL,
        edgekit_token_no_email, edgekit_token_unknown_kid, edgekit_token_alg_none, "not.a.token", edgekit_token_both,
        edgekit_token_reserved_email};
    if (token == EDGEKIT_PERSON_BAD) {
        return bad_signature(0, edgekit_token_ok);
    }
    if (token == EDGEKIT_READER_BAD) {
        return bad_signature(1, edgekit_token_reader);
    }
    if (token == EDGEKIT_OTHER_BAD) {
        return bad_signature(2, edgekit_token_other_service);
    }
    if ((unsigned int)token >= EDGEKIT_TOKENS || texts[token] == NULL) {
        return (core_str_t){NULL, 0};
    }
    return core_str_from_cstr(texts[token]);
}

static void put_repeated(core_buf_t *out, char letter, size_t count) {
    for (size_t index = 0; index < count; index++) {
        core_buf_put_char(out, letter);
    }
}

static void put_line(core_buf_t *out, const edgekit_form *form) {
    if (form->line != NULL) {
        core_buf_put_str(out, core_str_from_cstr(form->line));
        return;
    }
    core_buf_put_str(out, core_str_from_cstr("POST /"));
    put_repeated(out, 'p', form->path_bytes - 1u);
    core_buf_put_str(out, core_str_from_cstr(" HTTP/1.1"));
}

static void put_generated(core_buf_t *out, const edgekit_form *form) {
    for (int index = 0; index < 3; index++) {
        if (form->mcp_bytes[index] > 0) {
            core_buf_put_str(out, core_str_from_cstr(header_names[index]));
            put_repeated(out, header_letters[index], form->mcp_bytes[index]);
            core_buf_put_str(out, core_str_from_cstr("\r\n"));
        }
    }
    for (int index = 0; index < form->extra_lines; index++) {
        core_buf_put_str(out, core_str_from_cstr("X-Extra: 1\r\n"));
    }
    if (form->pad_bytes > 0) {
        core_buf_put_str(out, core_str_from_cstr("X-Pad: "));
        put_repeated(out, 'q', form->pad_bytes);
        core_buf_put_str(out, core_str_from_cstr("\r\n"));
    }
}

static void put_headers(core_buf_t *out, const edgekit_form *form, edgekit_token token) {
    core_str_t text = edgekit_token_text(token);
    core_buf_put_str(out, core_str_from_cstr("\r\n"));
    if (!form->no_host) {
        core_buf_put_str(out, core_str_from_cstr("Host: club.example.net\r\n"));
    }
    if (text.ptr != NULL) {
        core_buf_put_str(out, core_str_from_cstr("Cf-Access-Jwt-Assertion: "));
        core_buf_put_str(out, text);
        core_buf_put_str(out, core_str_from_cstr("\r\n"));
    }
    if (form->headers != NULL) {
        core_buf_put_str(out, core_str_from_cstr(form->headers));
    }
    put_generated(out, form);
}

static void put_chunked(core_buf_t *out, uint32_t bytes) {
    static const char hex[] = "0123456789abcdef";
    uint32_t left = bytes;
    core_buf_put_str(out, core_str_from_cstr("Transfer-Encoding: chunked\r\n\r\n"));
    while (left > 0) {
        uint32_t piece = left < CHUNK_BYTES ? left : CHUNK_BYTES;
        char size[4] = {hex[piece >> 12 & 0xFu], hex[piece >> 8 & 0xFu], hex[piece >> 4 & 0xFu], hex[piece & 0xFu]};
        core_buf_put(out, size, sizeof size);
        core_buf_put_str(out, core_str_from_cstr("\r\n"));
        put_repeated(out, 'b', piece);
        core_buf_put_str(out, core_str_from_cstr("\r\n"));
        left -= piece;
    }
    core_buf_put_str(out, core_str_from_cstr("0\r\n\r\n"));
}

static void put_body(core_buf_t *out, const edgekit_form *form) {
    if (form->chunked) {
        put_chunked(out, form->body_bytes);
        return;
    }
    if (!form->no_length) {
        core_buf_put_str(out, core_str_from_cstr("Content-Length: "));
        core_buf_put_u64(out, form->body_bytes);
        core_buf_put_str(out, core_str_from_cstr("\r\n"));
    }
    core_buf_put_str(out, core_str_from_cstr("\r\n"));
    put_repeated(out, 'b', form->body_bytes);
}

bool edgekit_build(const edgekit_form *form, edgekit_token token) {
    edge_frame *frame = edgekit_frame();
    core_buf_t out;
    size_t len;
    if (!core_buf_init(&out, g_build, sizeof g_build)) {
        return false;
    }
    put_line(&out, form);
    put_headers(&out, form, token);
    put_body(&out, form);
    len = core_buf_len(&out) - (form->cut < core_buf_len(&out) ? form->cut : core_buf_len(&out));
    frame->capacity = form->capacity > 0 ? form->capacity : EDGEKIT_READ_BYTES;
    frame->len = (uint32_t)(len < frame->capacity ? len : frame->capacity);
    frame->peer_done = form->peer_done != 0;
    memset(frame->bytes, 0, EDGEKIT_READ_BYTES);
    memcpy(frame->bytes, g_build, frame->len);
    return !core_buf_overflow(&out);
}

bool edgekit_build_case(const edgekit_case *item) {
    if (item->form >= edgekit_form_count || !edgekit_setup((edgekit_variant)item->variant, item->mode)) {
        return false;
    }
    return edgekit_build(&edgekit_forms[item->form], (edgekit_token)item->token);
}
