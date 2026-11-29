/* lib/fmt/httpresp/httpresp.h: the response parser; the parser-step declarations are in httpresp/src/internal.h.
 * Incremental pull parser of HTTP/1.1 responses. The https redirect resolver moved to //lib/fmt/httpredir. Pure: no sockets, no IO,
 * no allocation, no clock. Non-recursive; the parser is a fixed-size struct that never grows with the body.
 * Deps: //lib/base/core:core, //lib/fmt/httpdef:httpdef (http_status_t, http_parser_t),
 * //lib/fmt/httpchunk:httpchunk (chunk-size lines), //lib/fmt/httphdr:httphdr (header lines, framing, event types).
 *
 * Status codes: http_status_t, see //lib/fmt/httpdef/httpdef.h.
 */
#ifndef LIB_FMT_HTTPRESP_HTTPRESP_H
#define LIB_FMT_HTTPRESP_HTTPRESP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpdef/httpdef.h"
#include "lib/fmt/httphdr/httphdr.h"

/* HTTP_MAX_HEADERS, http_ev_kind_t, http_framing_t and http_event_t moved to //lib/fmt/httphdr/httphdr.h (the types
 * shared by httpresp and httphdr); this header includes it, so every name is still available from here. */

/* Prepares `p` for one response. Returns false (touching nothing) for NULL, true otherwise. May be called
 * again to reuse the struct. */
bool http_parser_init(http_parser_t *p);

/* Consumes bytes from the front of `*input` (advancing input->ptr and input->len) until ONE event is
 * ready, and returns it in *ev. *ev is always overwritten first (all fields zero, so kind is NONE).
 *   - HTTP_OK with kind NONE: more input is needed; *input has been consumed completely. (Some events need
 *     no input: after the last body byte, or after HEADERS_END of a bodiless message, call again, even
 *     with an empty input, to receive END.)
 *   - HTTP_OK with another kind: exactly the bytes belonging to that event were consumed and no more
 *     (STATUS/HEADER/TRAILER/HEADERS_END: through their CRLF; BODY: exactly ev->data; END: the blank line
 *     that ends a chunked message, otherwise nothing).
 *   - an error code: sticky; every later call returns it again, consumes nothing and yields no event.
 *     How much was consumed by the failing call is unspecified. HTTP_E_ARG (NULL p, input or ev, or
 *     input->ptr == NULL with len > 0) is NOT sticky and changes nothing.
 * Slices in *ev (reason, name, value) stay valid until the next call; `data` points into the caller's input.
 *
 * Event order: STATUS, (HEADER)*, HEADERS_END, (BODY)*, [for chunked: (TRAILER)*], END.
 * BODY slices are never empty and never span a chunk boundary; each is as long as the input and the
 * framing allow (one BODY per call at most). A zero-length body gives no BODY event.
 * Bytes offered after END: the first call with a non-empty input returns HTTP_E_EXTRA (sticky); with an
 * empty input it returns HTTP_OK with kind NONE.
 *
 * Message grammar (strict CRLF everywhere; every violation is the stated sticky error):
 *   status line  "HTTP/1.0" or "HTTP/1.1", one SP, three digits 200..599, then end of line, or one SP and
 *                a reason made of HTAB, SP, 0x21..0x7E and bytes >= 0x80 (so a reason may be empty)
 *                -> HTTP_E_STATUS_LINE.
 *   header line  token name (!#$%&'*+-.^_`|~ digits letters; non-empty; no space before the colon), ':',
 *                value of HTAB, SP, 0x21..0x7E and >= 0x80 bytes -> HTTP_E_HEADER; a line starting with SP or
 *                HTAB -> HTTP_E_FOLDING; LF without CR / CR without LF -> HTTP_E_LINE_ENDING; more than
 *                HTTP_MAX_LINE bytes before the CRLF -> HTTP_E_LINE_TOO_LONG (raised as soon as byte
 *                HTTP_MAX_LINE+1 of the line arrives); the (HTTP_MAX_HEADERS+1)th header or trailer line
 *                -> HTTP_E_TOO_MANY_HEADERS. A line is checked when its CRLF arrives and, if bad, no event
 *                is emitted for it; the events before it have been delivered.
 *   framing      Content-Length: ASCII digits only (leading zeros allowed), value <= UINT64_MAX; empty,
 *                signed, listed ("5, 5"), overflowing -> HTTP_E_CONTENT_LENGTH, and so is ANY second
 *                Content-Length line, even an identical one. Transfer-Encoding: the value, compared
 *                case-insensitively, must be exactly "chunked"; anything else, a second TE line, TE in an
 *                HTTP/1.0 response, or TE and Content-Length in the same message (either order; raised on
 *                whichever line comes second) -> HTTP_E_FRAMING. For 204 and 304: TE, or Content-Length
 *                other than 0 -> HTTP_E_FRAMING, and the message has no body. Otherwise: chunked, else
 *                Content-Length, else read-until-close.
 *   chunked      "<hex>[;<ext>]CRLF" then <hex> bytes then CRLF; the size is 1+ hex digits (either case,
 *                leading zeros fine) with value <= UINT64_MAX; the extension (after ';') holds no control
 *                byte except HTAB and no 0x7F; anything else after the digits (space, sign, "0x", ...),
 *                an empty size, an overflowing size, a size line with bad bytes, or anything but CRLF after
 *                the data -> HTTP_E_CHUNK. After the "0" chunk: trailer lines (HTTP_EV_TRAILER) and a blank line.
 *                A trailer named content-length or transfer-encoding -> HTTP_E_FRAMING.
 *   body end     Content-Length: after exactly that many bytes. Chunked: after the blank line ending the
 *                trailers. Read-until-close: only via http_parser_eof. */
http_status_t http_parser_next(http_parser_t *p, core_str_t *input, http_event_t *ev);

/* The stream ended. Overwrites *ev (zero) first. Returns:
 *   HTTP_OK with kind END: the message is complete (including a read-until-close body, and a message
 *       whose END was not pulled yet); the parser moves to its finished state.
 *   HTTP_OK with kind NONE: END was already delivered.
 *   HTTP_E_TRUNCATED (sticky): anything else (no or partial head, short Content-Length body, unfinished
 *       chunked body).
 *   the sticky error, if the parser already failed.
 *   HTTP_E_ARG for NULL p or ev. */
http_status_t http_parser_eof(http_parser_t *p, http_event_t *ev);

#endif
