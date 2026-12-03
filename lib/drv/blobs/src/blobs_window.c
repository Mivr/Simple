#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/src/blobs_internal.h"

static unsigned char *next_window(blobs_windows *windows) {
    uint32_t index = windows->next % BLOBS_WINDOWS;
    windows->next = (index + 1u) % BLOBS_WINDOWS;
    return windows->content[index];
}

const unsigned char *blobs_window(void *context, const unsigned char *hash, uint32_t *bytes) {
    const blobs *store = context;
    unsigned char digest[IO_HASH_BYTES];
    unsigned char *window;
    blobs_name name;
    size_t got = 0;
    ports_kfs_t files;
    if (bytes != NULL) *bytes = 0;
    if (store == NULL || hash == NULL || bytes == NULL || !store->ready) return NULL;
    files = store->config.files;
    window = next_window(store->config.windows);
    if (files.ops->read_all(files.ctx, blobs_final_name(&name, hash), window, BLOBS_BYTES_MAX, &got) != PORTS_KFS_OK) return NULL;
    if (got > BLOBS_BYTES_MAX || !blobs_hash(window, (uint32_t)got, digest)) return NULL;
    if (memcmp(digest, hash, IO_HASH_BYTES) != 0) return NULL;
    *bytes = (uint32_t)got;
    return window;
}
