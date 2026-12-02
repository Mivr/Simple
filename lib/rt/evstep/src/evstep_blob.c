#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static bool named(const unsigned char *payload, uint32_t len, const unsigned char *hash) {
    if (payload == NULL || len < EV_BLOB_HASH_BYTES) return false;
    for (uint32_t position = 0; position <= len - EV_BLOB_HASH_BYTES; position++) {
        if (memcmp(payload + position, hash, EV_BLOB_HASH_BYTES) == 0) return true;
    }
    return false;
}

const unsigned char *evstep_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    const evstep_blob_call *call;
    if (bytes == NULL) return NULL;
    *bytes = 0;
    if (view == NULL || view->host == NULL || hash == NULL) return NULL;
    call = view->host;
    if (call->blobs == NULL || !named(call->payload, call->len, hash)) return NULL;
    return call->blobs(call->context, hash, bytes);
}
