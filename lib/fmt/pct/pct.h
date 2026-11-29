/* lib/fmt/pct/pct.h: percent-encoding (RFC 3986), split out of //lib/fmt/url. Builds on lib/fmt/url/url.h
 * (the url_status_t codes URL_OK, URL_E_INVALID, URL_E_OVERFLOW, URL_E_ARG and their contract live there; this
 * header includes it). Pure, no allocation, no IO. Deps: //lib/fmt/url:url, //lib/base/core:core.
 *
 * Both functions APPEND to a caller-owned core_buf_t (the buffer may already hold text). Inputs are arbitrary
 * bytes; NUL bytes are ordinary bytes. Errors: see url.h.
 */
#ifndef LIB_FMT_PCT_PCT_H
#define LIB_FMT_PCT_PCT_H

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/url/url.h"

/* Appends the encoding of `in`: the unreserved bytes A-Z a-z 0-9 - . _ ~ are copied; EVERY other byte
 * (space, '+', '/', NUL, bytes >= 0x80, ...) becomes '%' followed by two UPPER-case hex digits.
 * Space is "%20", never '+'. Empty input appends nothing and is URL_OK. Only URL_E_ARG/OVERFLOW possible. */
url_status_t url_pct_encode(core_buf_t *out, core_str_t in);

/* Appends the decoding of `in`: each "%XY" (X, Y hex digits of either case) becomes that byte
 * (including 0x00); every other byte, including '+' and bytes >= 0x80, is copied unchanged ('+' does
 * NOT become a space). A '%' not followed by two hex digits (end of input, one digit, a non-hex digit)
 * is URL_E_INVALID. The decoded bytes are not interpreted further (a decoded "%2F" is just '/'). */
url_status_t url_pct_decode(core_buf_t *out, core_str_t in);

#endif
