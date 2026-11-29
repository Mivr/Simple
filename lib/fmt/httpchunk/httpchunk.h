/* lib/fmt/httpchunk/httpchunk.h: the chunk-size-line step of the response parser: the framing of a chunked body
 * ("<hex>[;<ext>]CRLF" then <hex> bytes then CRLF, see //lib/fmt/httpresp). Content-Length framing and the
 * body byte counting stay in the parser (//lib/fmt/httpresp), which is its only caller.
 * Deps: //lib/fmt/httpdef:httpdef (http_parser_t and its states).
 */
#ifndef LIB_FMT_HTTPCHUNK_HTTPCHUNK_H
#define LIB_FMT_HTTPCHUNK_HTTPCHUNK_H

#include <stddef.h>

#include "lib/fmt/httpdef/httpdef.h"

/* Handles a completed chunk-size line of `n` bytes in p->line; sets remaining and the next state. */
http_status_t http_chunk_size_line(http_parser_t *p, size_t n);

#endif
