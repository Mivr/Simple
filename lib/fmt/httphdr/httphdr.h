/* lib/fmt/httphdr/httphdr.h: split out of lib/fmt/httpresp: the header and trailer line
 * parser with its framing bookkeeping (Content-Length, Transfer-Encoding), and the end-of-head decision.
 * The wire grammar is the "header line" and "framing" paragraphs of //lib/fmt/httpresp/httpresp.h, unchanged.
 * Pure: no IO, no allocation, no clock. Deps: //lib/base/core:core, //lib/fmt/httpdef:httpdef (http_parser_t,
 * http_status_t). It also owns the response event types (http_event_t and friends, moved from httpresp.h; the
 * event contracts stay documented in httpresp.h). Users: //lib/fmt/httpresp (the pull parser).
 * These functions are the parser's steps: they work on the parser state, not on a caller's buffer, and are not a
 * stand-alone API; call http_parser_next from httpresp.h instead. */
#ifndef LIB_FMT_HTTPHDR_HTTPHDR_H
#define LIB_FMT_HTTPHDR_HTTPHDR_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/fmt/httpdef/httpdef.h"

#define HTTP_MAX_HEADERS 100u         /* header + trailer lines per message */

/* ---- response parser ---------------------------------------------------------------------------------- */

typedef enum http_ev_kind_t {
    HTTP_EV_NONE = 0,    /* no event: more input is needed (the input is fully consumed) */
    HTTP_EV_STATUS,      /* status line: status, minor, reason */
    HTTP_EV_HEADER,      /* one header line: name (ASCII lower-cased), value (trimmed of SP/HTAB) */
    HTTP_EV_HEADERS_END, /* the blank line: framing, content_length */
    HTTP_EV_BODY,        /* data: a non-empty slice */
    HTTP_EV_TRAILER,     /* chunked trailer line: name, value (same rules as HTTP_EV_HEADER) */
    HTTP_EV_END          /* the message is complete */
} http_ev_kind_t;

typedef enum http_framing_t {
    HTTP_FRAMING_NONE = 0, /* 204 and 304: no body */
    HTTP_FRAMING_LENGTH,   /* Content-Length (possibly 0) */
    HTTP_FRAMING_CHUNKED,
    HTTP_FRAMING_CLOSE     /* read until the stream ends */
} http_framing_t;

typedef struct http_event_t {
    http_ev_kind_t kind;
    int status;                /* STATUS: 200..599 */
    int minor;                 /* STATUS: 0 for "HTTP/1.0", 1 for "HTTP/1.1" */
    core_str_t reason;         /* STATUS: bytes after the single SP following the code; may be empty */
    core_str_t name, value;    /* HEADER, TRAILER */
    http_framing_t framing;    /* HEADERS_END */
    uint64_t content_length;   /* HEADERS_END, meaningful only for HTTP_FRAMING_LENGTH (else 0) */
    core_str_t data;           /* BODY */
} http_event_t;

/* True iff every byte of s[0..n) is HTAB, SP, 0x21..0x7E or >= 0x80 (the header value and reason alphabet). */
bool http_text_ok(const unsigned char *s, size_t n);

/* Handles one completed head/trailer line of `n` bytes in p->line (n > 0). Fills *ev for the line's event and
 * does the framing bookkeeping. `trailer` selects trailer rules. */
http_status_t http_header_line(http_parser_t *p, size_t n, bool trailer, http_event_t *ev);

/* Handles the blank line ending the head: fills *ev (HEADERS_END) and picks the next state. */
http_status_t http_headers_end(http_parser_t *p, http_event_t *ev);

#endif
