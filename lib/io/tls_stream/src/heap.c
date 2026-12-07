/* tls_stream/src/heap.c: the arena allocator handed to mbedTLS (no malloc), and the slot that says which object
 * is connected. mbedtls_platform_set_calloc_free() takes plain functions, so the active object is a global. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "mbedtls/platform.h"

#include "lib/io/tls_stream/src/internal.h"

#define ALIGN 16u

typedef struct block_t {
    size_t size; /* the whole block, header included; a multiple of ALIGN */
    size_t is_free;
} block_t;

_Static_assert(sizeof(block_t) == ALIGN, "the block header keeps payloads aligned");

static tls_obj_t *g_active;

static block_t block_at(const unsigned char *at)
{
    block_t block;
    memcpy(&block, at, sizeof block);
    return block;
}

static void block_put(unsigned char *at, size_t size, size_t is_free)
{
    block_t block;
    block.size = size;
    block.is_free = is_free;
    memcpy(at, &block, sizeof block);
}

static unsigned char *block_next(const tls_heap_t *h, unsigned char *at)
{
    unsigned char *next = at + block_at(at).size;
    return next < h->base + h->size ? next : NULL;
}

void tls_heap_setup(tls_heap_t *h, void *mem, size_t size)
{
    size_t skew = (size_t) ((ALIGN - ((uintptr_t) mem % ALIGN)) % ALIGN);
    h->base = (unsigned char *) mem + skew;
    h->size = (size - skew) / ALIGN * ALIGN;
    h->used = 0;
    h->peak = 0;
    h->failed = false;
    block_put(h->base, h->size, 1);
}

static unsigned char *find_fit(const tls_heap_t *h, size_t need)
{
    unsigned char *at = h->base;
    while (at != NULL && !(block_at(at).is_free != 0U && block_at(at).size >= need)) {
        at = block_next(h, at);
    }
    return at;
}

static size_t split(unsigned char *at, size_t need)
{
    block_t head = block_at(at);
    if (head.size - need < 2U * ALIGN) {
        return head.size;
    }
    block_put(at + need, head.size - need, 1);
    block_put(at, need, head.is_free);
    return need;
}

static void *heap_calloc(size_t count, size_t size)
{
    tls_heap_t *h;
    unsigned char *at;
    size_t need;
    if (g_active == NULL) {
        return NULL;
    }
    h = &g_active->heap;
    /* need = the payload rounded up to ALIGN, plus the header; both steps refuse a size_t overflow */
    if (__builtin_mul_overflow(count, size, &need) || __builtin_add_overflow(need, 2U * ALIGN - 1U, &need)) {
        h->failed = true;
        return NULL;
    }
    need = need / ALIGN * ALIGN;
    at = find_fit(h, need);
    if (at == NULL) {
        h->failed = true;
        return NULL;
    }
    need = split(at, need);
    block_put(at, need, 0);
    h->used += need;
    h->peak = h->used > h->peak ? h->used : h->peak;
    memset(at + ALIGN, 0, need - ALIGN);
    return at + ALIGN;
}

static void merge_free(const tls_heap_t *h)
{
    unsigned char *at = h->base;
    while (at != NULL) {
        unsigned char *next = block_next(h, at);
        block_t head = block_at(at);
        if (head.is_free != 0U && next != NULL && block_at(next).is_free != 0U) {
            block_put(at, head.size + block_at(next).size, 1);
        } else {
            at = next;
        }
    }
}

static void heap_free(void *p)
{
    unsigned char *at;
    size_t size;
    if (p == NULL || g_active == NULL) {
        return;
    }
    at = (unsigned char *) p - ALIGN;
    size = block_at(at).size;
    g_active->heap.used -= size;
    block_put(at, size, 1);
    merge_free(&g_active->heap);
}

bool tls_claim(tls_obj_t *o)
{
    if (g_active != NULL) {
        return false;
    }
    /* always 0 in mbedtls 3.6.7 (platform.c): the hook cannot fail to install */
    (void) mbedtls_platform_set_calloc_free(heap_calloc, heap_free);
    g_active = o;
    return true;
}

void tls_release(tls_obj_t *o)
{
    if (g_active == o) {
        g_active = NULL;
    }
}

const tls_obj_t *tls_active(void)
{
    return g_active;
}
