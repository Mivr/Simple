#ifndef HTTPSRV_SRC_INTERNAL_H
#define HTTPSRV_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/httpdef/httpdef.h"
#include "lib/fmt/httpsrv/httpsrv.h"

typedef struct hs_parse_t {
    char *buf;
    size_t len;
    size_t max_body;
    httpsrv_req_t *req;
    size_t pos;
    size_t head_end;
    uint64_t content_length;
    uint8_t n_host;
    uint8_t n_chunked;
    bool has_length;
    bool has_coding;
    bool has_other_coding;
    bool asks_close;
    bool asks_keep_alive;
} hs_parse_t;

typedef struct hs_line_t {
    size_t start;
    size_t end;
    size_t next;
} hs_line_t;

typedef bool hs_class_fn(unsigned char c);

bool hs_is_tchar(unsigned char c);
bool hs_is_text(unsigned char c);
bool hs_is_ows(unsigned char c);
bool hs_is_target_char(unsigned char c);
bool hs_is_host_char(unsigned char c);
int hs_hex_value(char c);

size_t hs_span(const char *buf, size_t at, size_t end, hs_class_fn *in_class);
core_str_t hs_view(const char *buf, size_t start, size_t end);
core_str_t hs_trim_ows(core_str_t s);
bool hs_eq_nocase(core_str_t a, core_str_t b);
bool hs_is_named(core_str_t a, const char *name);
bool hs_next_element(core_str_t list, size_t *at, core_str_t *element);

httpsrv_rc_t hs_find_line(const char *buf, size_t start, size_t limit, hs_line_t *line);
bool hs_field_syntax(const char *buf, hs_line_t line, core_str_t *name, core_str_t *value);

httpsrv_rc_t hs_parse_head(hs_parse_t *p);
httpsrv_rc_t hs_check_framing(const hs_parse_t *p);
httpsrv_rc_t hs_parse_body(hs_parse_t *p, size_t *consumed);
#endif
