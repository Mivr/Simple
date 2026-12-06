/* lib/fmt/httpreq/httpreq.h: the HTTP/1.1 request writer (client side): GET, and GET/POST/PUT with a body.
 * Pure: no sockets, no IO, no allocation. Deps: //lib/base/core:core, //lib/fmt/url:url (http_url_t,
 * http_host_valid), //lib/fmt/httpdef:httpdef (http_status_t).
 */
#ifndef LIB_FMT_HTTPREQ_HTTPREQ_H
#define LIB_FMT_HTTPREQ_HTTPREQ_H

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpdef/httpdef.h"
#include "lib/fmt/url/url.h"

/* Appends exactly
 *   "GET <target> HTTP/1.1\r\nHost: <host>[:<port>]\r\nUser-Agent: <product>/<version>\r\n"
 *   "Accept: <star>/<star>\r\nConnection: close\r\n\r\n"   (<star> is the asterisk; i.e. any media type)
 * (":<port>" only when port != 443). Validated BEFORE anything is appended; any failure other than
 * HTTP_E_OVERFLOW appends nothing:
 *   - `url->host` must satisfy http_host_valid, `url->port` must be non-zero, `url->target` must start
 *     with '/' and consist only of bytes 0x21..0x7E, `product` and `version` must each be 1..64 bytes from
 *     [A-Za-z0-9._+-] (so CR, LF, NUL, space and any control byte in any component are refused) -> HTTP_E_INVALID.
 * HTTP_E_ARG when out or url is NULL, or any of url->host, url->target, product, version is {NULL, len > 0}.
 * Precedence: HTTP_E_ARG, HTTP_E_INVALID, HTTP_E_OVERFLOW. If `out` already has its overflow flag set, a
 * valid call returns HTTP_E_OVERFLOW. */
http_status_t http_request_write(core_buf_t *out, const http_url_t *url, core_str_t product, core_str_t version);

/* ---- http_request_write_with: the same GET request with a caller-chosen product and extra header fields ---- */

#define HTTP_REQ_MAX_FIELDS ((size_t)8)         /* most extra fields per request */
#define HTTP_REQ_MAX_NAME ((size_t)64)          /* longest field name, product and version, in bytes */
#define HTTP_REQ_MAX_VALUE ((size_t)1024)       /* longest field value, in bytes */

/* One extra header field; both slices are borrowed for the duration of the call. */
typedef struct http_field_t {
    core_str_t name;
    core_str_t value;
} http_field_t;

/* Appends exactly
 *   "GET <target> HTTP/1.1\r\nHost: <host>[:<port>]\r\nUser-Agent: <product>/<version>\r\n"
 *   then, for i = 0..n_extra-1 in array order, "<name>: <value>\r\n" (name and value verbatim, one SP after
 *   the colon, also for an empty value),
 *   then "Accept: <star>/<star>\r\nConnection: close\r\n\r\n"   (<star> is the asterisk)
 * (":<port>" only when port != 443). url->host, url->port, url->target obey the rules of http_request_write.
 * Validated BEFORE anything is appended; any failure other than HTTP_E_OVERFLOW appends nothing and leaves the
 * overflow flag of `out` as it was. HTTP_E_INVALID when:
 *   - the url is invalid by the http_request_write rules;
 *   - `product` or `version` is not 1..64 bytes from [A-Za-z0-9._+-];
 *   - n_extra > 8 (HTTP_REQ_MAX_FIELDS);
 *   - a field name is not 1..64 bytes of RFC 9110 token characters
 *     (A-Z a-z 0-9 and ! # $ % & ' * + - . ^ _ ` | ~);
 *   - a field name equals, ASCII case-insensitively, Host, User-Agent, Accept, Connection, Content-Length or
 *     Transfer-Encoding (framing and the fixed fields cannot be duplicated or overridden);
 *   - a field value is longer than 1024 bytes, holds a byte other than 0x21..0x7E, SP and HTAB (so no CR, LF,
 *     NUL, DEL, other control byte or byte >= 0x80), or starts or ends with SP or HTAB. An empty value is valid.
 * HTTP_E_ARG when out or url is NULL, any of url->host, url->target, product, version, a name or a value is
 * {NULL, len > 0}, or extra is NULL with n_extra > 0, or (only when n_extra <= 8) any of the first n_extra fields
 * has a name or value {NULL, len > 0}. A slice {NULL, 0} is empty (an empty name is INVALID, an empty value valid).
 * Precedence: HTTP_E_ARG, HTTP_E_INVALID, HTTP_E_OVERFLOW. If `out` already has its overflow flag set, a valid
 * call returns HTTP_E_OVERFLOW; a valid call that does not fit returns HTTP_E_OVERFLOW (flag set, content
 * unspecified).
 * http_request_write is NOT implemented through this function; with the same product and n_extra == 0 both write
 * the same bytes. */
http_status_t http_request_write_with(core_buf_t *out, const http_url_t *url, core_str_t product, core_str_t version,
                                      const http_field_t *extra, size_t n_extra);

/* ---- http_request_write_req: GET, POST or PUT with a caller-chosen product, extra fields and a body ---- */

#define HTTP_REQ_MAX_CTYPE ((size_t)128)        /* longest Content-Type value, in bytes */
#define HTTP_REQ_MAX_BODY ((size_t)1048576)     /* longest request body, in bytes */

typedef enum http_method_t { HTTP_METHOD_GET = 1, HTTP_METHOD_POST = 2, HTTP_METHOD_PUT = 3 } http_method_t;

/* The request description; every slice is borrowed for the duration of the call. For GET, content_type and body
 * must be empty (len 0, any ptr). */
typedef struct http_req_t {
    http_method_t method;
    core_str_t product, version;
    const http_field_t *extra;
    size_t n_extra;
    core_str_t content_type; /* POST and PUT only */
    core_str_t body;         /* POST and PUT only */
} http_req_t;

/* Appends exactly
 *   "<METHOD> <target> HTTP/1.1\r\nHost: <host>[:<port>]\r\nUser-Agent: <product>/<version>\r\n"
 *   then, for i = 0..n_extra-1 in array order, "<name>: <value>\r\n" (verbatim, one SP after the colon),
 *   then, for POST and PUT only, "Content-Type: <content_type>\r\nContent-Length: <n>\r\n"
 *     (n = number of body bytes in decimal, no leading zeros, "0" for an empty body),
 *   then "Accept: <star>/<star>\r\nConnection: close\r\n\r\n"   (<star> is the asterisk)
 *   then, for POST and PUT only, the body bytes verbatim.
 * <METHOD> is GET, POST or PUT. (":<port>" only when port != 443.) The body is framed by Content-Length and is never
 * scanned: any byte value, NUL included, is allowed in it.
 * Validated BEFORE anything is appended; any failure other than HTTP_E_OVERFLOW appends nothing and leaves the
 * overflow flag of `out` as it was. HTTP_E_INVALID when:
 *   - url, product, version, n_extra or an extra field is invalid by exactly the http_request_write_with rules,
 *     except that the name Content-Type (ASCII case-insensitively) is ALSO refused in `extra` for every method
 *     (http_request_write_with itself is unchanged and still accepts it);
 *   - req->method is none of the three enumerators;
 *   - GET and (content_type.len > 0 or body.len > 0);
 *   - POST or PUT and content_type is not 1..128 bytes (HTTP_REQ_MAX_CTYPE) of 0x21..0x7E, SP and HTAB (so no CR,
 *     LF, NUL, DEL, other control byte or byte >= 0x80) that neither starts nor ends with SP or HTAB;
 *   - POST or PUT and body.len > 1048576 (HTTP_REQ_MAX_BODY). An empty body is valid.
 * HTTP_E_ARG when out, url or req is NULL, any of url->host, url->target, product, version, content_type or body is
 * {NULL, len > 0} (for every method, whatever else is wrong), or extra is NULL with n_extra > 0, or (only when
 * n_extra <= 8) any of the first n_extra fields has a name or value {NULL, len > 0}. A slice {NULL, 0} is empty.
 * Precedence: HTTP_E_ARG, HTTP_E_INVALID, HTTP_E_OVERFLOW. If `out` already has its overflow flag set, a valid call
 * returns HTTP_E_OVERFLOW; a valid call that does not fit returns HTTP_E_OVERFLOW (flag set, content unspecified).
 * http_request_write_with is NOT implemented through this function; for GET with content_type and body empty, both
 * write the same bytes (apart from the Content-Type extra rule above). */
http_status_t http_request_write_req(core_buf_t *out, const http_url_t *url, const http_req_t *req);

#endif
