/* lib/fmt/httpreq/src/request_priv.h: validation helpers shared by http_request_write_with and
 * http_request_write_req (private to this module). */
#ifndef LIB_FMT_HTTPREQ_SRC_REQUEST_PRIV_H
#define LIB_FMT_HTTPREQ_SRC_REQUEST_PRIV_H

#include "lib/fmt/httpreq/httpreq.h"

/* True for {NULL, len > 0}. */
bool httpreq_slice_arg_bad(core_str_t s);
/* True when the url, product, version or extra fields are NULL-pointer misuse (HTTP_E_ARG rules). */
bool httpreq_args_bad(const http_url_t *url, core_str_t product, core_str_t version, const http_field_t *extra,
                      size_t n_extra);
/* True when the url, product, version or extra fields are invalid (HTTP_E_INVALID rules of _write_with). */
bool httpreq_invalid(const http_url_t *url, core_str_t product, core_str_t version, const http_field_t *extra,
                     size_t n_extra);
/* ASCII case-insensitive equality of n with the already lower-case `lower`. */
bool httpreq_name_is(core_str_t n, core_str_t lower);

#endif
