/* lib/fmt/url/url.h: base-URL normalisation, http_url_t, http_host_valid, http_url_split, HTTP_MAX_URL,
 * http_url_byte_bad and http_authority_parse (public because a redirect resolver needs them).
 * Pure, no allocation, no IO. Deps: //lib/base/core:core, //lib/fmt/httpdef:httpdef (http_status_t).
 * Percent-encoding (url_pct_encode, url_pct_decode) is in //lib/fmt/pct, which builds on this header.
 *
 * All encoders APPEND to a caller-owned core_buf_t (so pieces can be composed; the buffer may already
 * hold text). Inputs are arbitrary bytes unless stated; NUL bytes are ordinary bytes.
 *
 * Status codes (url_status_t, for the percent-encoding and base-URL functions):
 *   URL_OK         done.
 *   URL_E_INVALID  an input violates the rule of the function. NOTHING is appended.
 *   URL_E_OVERFLOW the output buffer is too small. The buffer's overflow flag is set (so
 *                  core_buf_overflow() is true); the content appended by this call is unspecified.
 *   URL_E_ARG      a NULL pointer where one is required (`out`, or `ptr == NULL` with `len > 0`),
 *                  or an enum value out of range. NOTHING is appended.
 * Precedence when several apply: URL_E_ARG, then URL_E_INVALID, then URL_E_OVERFLOW. In particular
 * an input is validated completely before the first byte is appended. If `out` already has its
 * overflow flag set, a call whose input is valid returns URL_E_OVERFLOW.
 * The URL splitter returns http_status_t (see httpdef.h).
 */
#ifndef LIB_FMT_URL_URL_H
#define LIB_FMT_URL_URL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpdef/httpdef.h"

typedef enum url_status_t {
    URL_OK = 0,
    URL_E_INVALID,
    URL_E_OVERFLOW,
    URL_E_ARG
} url_status_t;

/* ---- base URL (a configured base domain) ------------------------------------------------------------ */

/* True iff `s` is non-empty and every byte is in [a-z0-9.-] (lower-case only). No other check. */
bool url_base_is_valid(core_str_t s);

/* Appends the normalised base domain for the configured value `raw`:
 *   - empty `raw` (len 0): URL_E_INVALID (there is no built-in default; the caller supplies its own);
 *   - otherwise one leading "http://" or "https://" is removed (exact lower-case; only one scheme), then
 *     ONE trailing '/' is removed, and the rest must satisfy url_base_is_valid, else URL_E_INVALID.
 *   Nothing is trimmed: " x.test", "x.test " and "X.test" are URL_E_INVALID. "https://", "/" and
 *   "https:///" give URL_E_INVALID (nothing left), "x.test//" and "https://http://x.test" too. */
url_status_t url_base_normalize(core_str_t raw, core_buf_t *out);

/* ---- URL split (HTTP/1.1 client) ---------------------------------------------------------------------- */

#define HTTP_MAX_URL ((size_t)8192)   /* longest URL accepted by http_url_split */

typedef struct http_url_t {
    core_str_t host;   /* slice of the input URL, case preserved, no port, no brackets */
    uint16_t port;     /* 1..65535; 443 when the URL has no port */
    core_str_t target; /* slice of the input: from the first '/' after the authority up to (excluding)
                        * a '#' or the end: path plus optional "?query". Always starts with '/'. */
} http_url_t;

/* True iff `s` is a valid host: a DNS name (labels of 1..63 bytes from [A-Za-z0-9-], not starting or
 * ending with '-', separated by single dots, no leading/trailing dot, total length <= 253) or an IPv4
 * literal. If the LAST label is all digits, or is "0x"/"0X" followed by one or more hex digits (the
 * spellings of a number that C resolvers accept), the whole host must be a strict dotted quad: four
 * decimal octets 0..255 without leading zeros ("1.2.3", "1.2.3.256", "01.2.3.4", "1.2.3.4.5", "123",
 * "0x7f.0.0.1", "0x7f.0.0.0x1" and "a.0x1f" are all invalid, "1.2.3.4" and "0.0.0.0" valid; "a.0x", "a.0xg"
 * and "1.2.3.4a" are ordinary DNS names and valid). No IPv6, no userinfo, no port. */
bool http_host_valid(core_str_t s);

/* Splits `url`. Checks, in this order:
 *   1. scheme: must start with "https://" (scheme letters in either case); anything else, including
 *      "http://", is HTTP_E_SCHEME.
 *   2. the whole URL: longer than HTTP_MAX_URL, or any byte <= 0x20, 0x7F, >= 0x80 or '\\' is HTTP_E_URL.
 *   3. authority (up to the first '/', '?' or '#'): '@' (userinfo) is HTTP_E_URL; the host (up to the
 *      first ':') must satisfy http_host_valid; an optional ":port" is 1 to 5 digits, no leading zero,
 *      value 1..65535 (":", ":0", ":0443", ":65536", ":80a" are HTTP_E_URL); "[" is HTTP_E_URL.
 *   4. a '/' must follow the authority: "https://host" and "https://host?x" are HTTP_E_URL.
 * On any error *out is untouched. */
http_status_t http_url_split(core_str_t url, http_url_t *out);

/* True for a byte that no URL may contain: <= 0x20, 0x7F, >= 0x80 or backslash. */
bool http_url_byte_bad(unsigned char c);

/* Validates "host[:port]" (no userinfo, no brackets). Errors are HTTP_E_URL. */
http_status_t http_authority_parse(core_str_t auth, core_str_t *host, uint16_t *port);

#endif
