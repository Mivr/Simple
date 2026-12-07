#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"

enum { WINDOW_BYTES = 40 };

typedef struct blob_store {
    unsigned char window[WINDOW_BYTES];
    const ev_view *seen_view;
    const unsigned char *seen_hash;
    uint32_t *seen_bytes;
    uint32_t bytes_on_entry;
    unsigned calls;
    unsigned missing;
} blob_store;

static const unsigned char *fake_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    blob_store *store = view->host;
    store->calls++;
    store->seen_view = view;
    store->seen_hash = hash;
    store->seen_bytes = bytes;
    store->bytes_on_entry = *bytes;
    if (store->missing) return NULL;
    *bytes = WINDOW_BYTES;
    return store->window;
}

static ev_view view_with_blob(blob_store *store, ev_blob_fn blob) {
    ev_view view;
    memset(store, 0, sizeof *store);
    memset(store->window, 0x3C, sizeof store->window);
    memset(&view, 0, sizeof view);
    view.blob = blob;
    view.host = store;
    return view;
}

static void t_view_blob_without_a_blob_function_is_null_and_zero(ctest_t *test) {
    blob_store store;
    ev_view view = view_with_blob(&store, NULL);
    unsigned char hash[EV_BLOB_HASH_BYTES];
    uint32_t bytes = 1234;
    memset(hash, 0xA7, sizeof hash);
    CHECK(test, ev_view_blob(&view, hash, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, store.calls, 0);
}

static void t_view_blob_without_a_blob_function_ignores_the_hash(ctest_t *test) {
    blob_store store;
    ev_view view = view_with_blob(&store, NULL);
    uint32_t bytes = UINT32_MAX;
    CHECK(test, ev_view_blob(&view, NULL, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
}

static void t_view_blob_reaches_its_function_with_view_hash_and_bytes(ctest_t *test) {
    blob_store store;
    ev_view view = view_with_blob(&store, fake_blob);
    unsigned char hash[EV_BLOB_HASH_BYTES];
    uint32_t bytes = 1234;
    const unsigned char *window;
    memset(hash, 0x51, sizeof hash);
    window = ev_view_blob(&view, hash, &bytes);
    CHECK(test, window == store.window);
    CHECK_EQ_U64(test, bytes, WINDOW_BYTES);
    CHECK_EQ_U64(test, store.calls, 1);
    CHECK(test, store.seen_view == &view);
    CHECK(test, store.seen_hash == hash);
    CHECK(test, store.seen_bytes == &bytes);
}

static void t_view_blob_sets_bytes_to_zero_before_its_function_runs(ctest_t *test) {
    blob_store store;
    ev_view view = view_with_blob(&store, fake_blob);
    unsigned char hash[EV_BLOB_HASH_BYTES];
    uint32_t bytes = 1234;
    memset(hash, 0x52, sizeof hash);
    store.missing = 1;
    CHECK(test, ev_view_blob(&view, hash, &bytes) == NULL);
    CHECK_EQ_U64(test, store.bytes_on_entry, 0);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, store.calls, 1);
}

CTEST_SUITE("evcontract_blob",
    {"view_blob_without_a_blob_function_is_null_and_zero", t_view_blob_without_a_blob_function_is_null_and_zero},
    {"view_blob_without_a_blob_function_ignores_the_hash", t_view_blob_without_a_blob_function_ignores_the_hash},
    {"view_blob_reaches_its_function_with_view_hash_and_bytes", t_view_blob_reaches_its_function_with_view_hash_and_bytes},
    {"view_blob_sets_bytes_to_zero_before_its_function_runs", t_view_blob_sets_bytes_to_zero_before_its_function_runs})
