/* lib/fmt/httpresp/src/internal.h: the parser-step helpers (the
 * state/flag constants are in //lib/fmt/httpdef, http_url_byte_bad and http_authority_parse in //lib/fmt/url,
 * http_chunk_size_line in //lib/fmt/httpchunk, http_header_line and http_headers_end in //lib/fmt/httphdr).
 * Private to this module. */
#ifndef LIB_FMT_HTTPRESP_INTERNAL_H
#define LIB_FMT_HTTPRESP_INTERNAL_H

#include "lib/fmt/httpchunk/httpchunk.h"
#include "lib/fmt/httpdef/httpdef.h"
#include "lib/fmt/httpresp/httpresp.h"

/* Handles a completed status line of `n` bytes in p->line. */
http_status_t http_status_line(http_parser_t *p, size_t n, http_event_t *ev);

#endif
