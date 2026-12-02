#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/src/evcat_internal.h"
#include "mbedtls/sha256.h"

enum { SHA256_NOT_224 = 0 };

static bool hash_lines(const ev_entry *entry, mbedtls_sha256_context *context) {
    evcat_line line;
    for (uint32_t index = 0; evcat_canonical_line(entry, index, &line); index++) {
        if (!line.fits) return false;
        if (mbedtls_sha256_update(context, (const unsigned char *)line.text, line.used) != 0) return false;
    }
    return true;
}

bool evcat_entry_hash(const ev_entry *entry, uint8_t hash[EVCAT_HASH_BYTES]) {
    mbedtls_sha256_context context;
    bool done;
    if (hash == NULL || evcat_entry_check(entry, NULL) != EVCAT_OK) return false;
    mbedtls_sha256_init(&context);
    done = mbedtls_sha256_starts(&context, SHA256_NOT_224) == 0 && hash_lines(entry, &context);
    done = done && mbedtls_sha256_finish(&context, hash) == 0;
    mbedtls_sha256_free(&context);
    return done;
}

static bool chain_name(const ev_catalog *catalog, uint8_t link[EVCAT_HASH_BYTES]) {
    const unsigned char *name = (const unsigned char *)catalog->name;
    return mbedtls_sha256(name, evcat_name_bytes(catalog->name), link, SHA256_NOT_224) == 0;
}

static bool chain_step(const ev_entry *entry, uint8_t link[EVCAT_HASH_BYTES]) {
    uint8_t pair[2 * EVCAT_HASH_BYTES];
    memcpy(pair, link, EVCAT_HASH_BYTES);
    if (!evcat_entry_hash(entry, pair + EVCAT_HASH_BYTES)) return false;
    return mbedtls_sha256(pair, sizeof pair, link, SHA256_NOT_224) == 0;
}

bool evcat_head(const ev_catalog *catalog, uint16_t length, uint8_t head[EVCAT_HASH_BYTES]) {
    uint8_t link[EVCAT_HASH_BYTES];
    if (catalog == NULL || head == NULL || evcat_name_words(catalog->name) == 0) return false;
    if (length > catalog->entry_count || (catalog->entries == NULL && length > 0)) return false;
    if (!chain_name(catalog, link)) return false;
    for (uint16_t index = 0; index < length; index++) {
        if (!chain_step(catalog->entries[index], link)) return false;
    }
    memcpy(head, link, EVCAT_HASH_BYTES);
    return true;
}
