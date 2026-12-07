/* lib/fmt/httpdef/httpdef.h: http_status_t, HTTP_MAX_LINE, http_parser_t and the parser state and flag
 * constants. Header-only data module: the types shared by the http modules, so none of them has to depend on a
 * sibling just for a type.
 * Deps: none. Users: //lib/fmt/url (http_status_t), //lib/fmt/httpreq, //lib/fmt/httpchunk and
 * //lib/fmt/httpresp (the parser struct and its states).
 *
 * Status codes. One enum for the whole module. Precedence when several apply (functions that take
 * pointers): HTTP_E_ARG first. `HTTP_E_ARG` means a NULL pointer where one is required, or `ptr == NULL`
 * with `len > 0`, or an enum value out of range.
 */
#ifndef LIB_FMT_HTTPDEF_HTTPDEF_H
#define LIB_FMT_HTTPDEF_HTTPDEF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    HTTP_OK = 0,
    HTTP_E_ARG,                /* see above */
    /* URL / request / redirect */
    HTTP_E_SCHEME,             /* not https (http://, ftp:, javascript:, scheme-less absolute URL, ...) */
    HTTP_E_URL,                /* malformed URL, host, port, userinfo, or forbidden byte */
    HTTP_E_INVALID,            /* request writer: a component holds a forbidden byte or is empty/ill-formed */
    HTTP_E_OVERFLOW,           /* output buffer too small (its overflow flag is set; content unspecified) */
    HTTP_E_REDIRECT,           /* not a redirect status, or empty Location */
    HTTP_E_TOO_MANY_REDIRECTS, /* the counter already holds HTTP_MAX_REDIRECTS */
    /* response parser (all sticky: once returned, every later call returns the same code) */
    HTTP_E_STATUS_LINE,        /* malformed status line, or status outside 200..599 */
    HTTP_E_HEADER,             /* malformed header/trailer line: name, colon, forbidden byte in value */
    HTTP_E_FOLDING,            /* obsolete line folding: a header line starting with SP or HTAB */
    HTTP_E_LINE_ENDING,        /* LF without CR, or CR not followed by LF */
    HTTP_E_LINE_TOO_LONG,      /* a line longer than HTTP_MAX_LINE */
    HTTP_E_TOO_MANY_HEADERS,   /* more than HTTP_MAX_HEADERS header + trailer lines */
    HTTP_E_CONTENT_LENGTH,     /* bad value, overflow, or any second Content-Length */
    HTTP_E_FRAMING,            /* Transfer-Encoding other than exactly "chunked" or repeated, CL together with
                                * TE, TE in an HTTP/1.0 response, framing on 204/304, framing in a trailer */
    HTTP_E_CHUNK,              /* bad chunk-size line, size overflow, missing CRLF after chunk data */
    HTTP_E_EXTRA,              /* bytes after the end of the message */
    HTTP_E_TRUNCATED           /* end of stream before the message was complete */
} http_status_t;

enum { HTTP_MAX_LINE = 8192 }; /* longest line, excluding its CRLF (status, header, chunk-size, trailer) */

enum {
    HTTP_STATUS_FINAL_FIRST = 200,
    HTTP_STATUS_LAST = 599,
    HTTP_STATUS_OK = 200,
    HTTP_STATUS_CREATED = 201,
    HTTP_STATUS_ACCEPTED = 202,
    HTTP_STATUS_NON_AUTHORITATIVE_INFORMATION = 203,
    HTTP_STATUS_NO_CONTENT = 204,
    HTTP_STATUS_RESET_CONTENT = 205,
    HTTP_STATUS_PARTIAL_CONTENT = 206,
    HTTP_STATUS_MULTIPLE_CHOICES = 300,
    HTTP_STATUS_MOVED_PERMANENTLY = 301,
    HTTP_STATUS_FOUND = 302,
    HTTP_STATUS_SEE_OTHER = 303,
    HTTP_STATUS_NOT_MODIFIED = 304,
    HTTP_STATUS_TEMPORARY_REDIRECT = 307,
    HTTP_STATUS_PERMANENT_REDIRECT = 308,
    HTTP_STATUS_BAD_REQUEST = 400,
    HTTP_STATUS_UNAUTHORIZED = 401,
    HTTP_STATUS_FORBIDDEN = 403,
    HTTP_STATUS_NOT_FOUND = 404,
    HTTP_STATUS_METHOD_NOT_ALLOWED = 405,
    HTTP_STATUS_NOT_ACCEPTABLE = 406,
    HTTP_STATUS_REQUEST_TIMEOUT = 408,
    HTTP_STATUS_CONFLICT = 409,
    HTTP_STATUS_GONE = 410,
    HTTP_STATUS_LENGTH_REQUIRED = 411,
    HTTP_STATUS_PRECONDITION_FAILED = 412,
    HTTP_STATUS_CONTENT_TOO_LARGE = 413,
    HTTP_STATUS_URI_TOO_LONG = 414,
    HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE = 415,
    HTTP_STATUS_RANGE_NOT_SATISFIABLE = 416,
    HTTP_STATUS_EXPECTATION_FAILED = 417,
    HTTP_STATUS_MISDIRECTED_REQUEST = 421,
    HTTP_STATUS_UNPROCESSABLE_CONTENT = 422,
    HTTP_STATUS_UPGRADE_REQUIRED = 426,
    HTTP_STATUS_PRECONDITION_REQUIRED = 428,
    HTTP_STATUS_TOO_MANY_REQUESTS = 429,
    HTTP_STATUS_REQUEST_HEADER_FIELDS_TOO_LARGE = 431,
    HTTP_STATUS_INTERNAL_SERVER_ERROR = 500,
    HTTP_STATUS_NOT_IMPLEMENTED = 501,
    HTTP_STATUS_BAD_GATEWAY = 502,
    HTTP_STATUS_SERVICE_UNAVAILABLE = 503,
    HTTP_STATUS_GATEWAY_TIMEOUT = 504,
    HTTP_STATUS_HTTP_VERSION_NOT_SUPPORTED = 505
};

enum {
    HTTP_CRLF_LENGTH = 2,
    HTTP_CONTROL_LIMIT = 0x20,
    HTTP_DELETE_CHARACTER = 0x7F,
    HTTP_VISIBLE_FIRST = HTTP_CONTROL_LIMIT + 1,
    HTTP_VISIBLE_LAST = HTTP_DELETE_CHARACTER - 1,
    HTTPS_DEFAULT_PORT = 443
};


/* Parser state. Fixed size (about 8.3 KiB: too big for a stack frame, so declare it static or in caller-owned
 * memory). Treat every member as private; use only the functions below. */
typedef struct http_parser_t {
    unsigned char line[HTTP_MAX_LINE]; /* the line being collected */
    uint64_t remaining;                /* body or chunk bytes still expected */
    uint64_t content_length;
    size_t line_len;
    unsigned header_count;
    int state;
    int status;
    int err;                           /* sticky http_status_t */
    unsigned flags;
    unsigned aux;
} http_parser_t;

/* Internal to //lib/fmt/httpchunk and //lib/fmt/httpresp. */
/* Parser states (http_parser_t.state). */
enum {
    HTTP_ST_STATUS = 0, /* collecting the status line */
    HTTP_ST_HEADERS,    /* collecting header lines */
    HTTP_ST_BODY_LENGTH,
    HTTP_ST_BODY_CLOSE,
    HTTP_ST_CHUNK_SIZE,
    HTTP_ST_CHUNK_DATA,
    HTTP_ST_CHUNK_CRLF,
    HTTP_ST_TRAILERS,
    HTTP_ST_END_PENDING, /* END is ready, needs no input */
    HTTP_ST_DONE         /* END delivered */
};

/* Parser flag bits (http_parser_t.flags). */
static const uint32_t HTTP_F_CR = 1u;     /* a CR was seen in the current line */
static const uint32_t HTTP_F_MINOR1 = 2u; /* HTTP/1.1 */
static const uint32_t HTTP_F_CL = 4u;     /* a Content-Length line was seen */
static const uint32_t HTTP_F_TE = 8u;     /* a Transfer-Encoding line was seen */

#endif
