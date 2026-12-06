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

typedef enum http_status_t {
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

#define HTTP_MAX_LINE ((size_t)8192)  /* longest line, excluding its CRLF (status, header, chunk-size, trailer) */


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
#define HTTP_F_CR 1u     /* a CR was seen in the current line */
#define HTTP_F_MINOR1 2u /* HTTP/1.1 */
#define HTTP_F_CL 4u     /* a Content-Length line was seen */
#define HTTP_F_TE 8u     /* a Transfer-Encoding line was seen */

#endif
