#ifndef LIB_RT_EVCONTRACT_EVCONTRACT_H
#define LIB_RT_EVCONTRACT_EVCONTRACT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    EV_HEAD_BYTES = 32,
    EV_ALIGN = 8,
    EV_MAX_FIXED_BYTES = 256,
    EV_MAX_EVENT_BYTES = 65536,
    EV_MAX_PAYLOAD_BYTES = EV_MAX_EVENT_BYTES - EV_HEAD_BYTES,
    EV_SCOPE_KINDS = 4096,
    EV_SCOPE_SLOT = 14,
    EV_NO_KIND = 0xFFFF,
    EV_BLOB_HASH_BYTES = 32
};

typedef struct ev_head {
    uint32_t len;
    uint16_t kind;
    uint16_t reserved;
    uint64_t seq;
    uint64_t cause;
    int64_t time_us;
} ev_head;

typedef struct ev_bytes {
    const unsigned char *bytes;
    uint32_t len;
    uint32_t reserved;
} ev_bytes;

typedef struct ev_view_read {
    const void *state;
    uint32_t bytes;
    uint32_t reserved;
} ev_view_read;

typedef struct ev_view ev_view;
typedef struct ev_out ev_out;

typedef const unsigned char *(*ev_blob_fn)(const ev_view *view, const unsigned char *hash, uint32_t *bytes);
typedef unsigned char *(*ev_reserve_fn)(ev_out *out, uint16_t kind, uint32_t len);
typedef void (*ev_commit_fn)(ev_out *out);
typedef void *(*ev_scratch_fn)(ev_out *out, uint32_t *bytes);

struct ev_view {
    const ev_view_read *reads;
    const uint16_t *slots;
    const unsigned char *tail;
    ev_blob_fn blob;
    void *host;
    uint32_t read_count;
    uint32_t tail_bytes;
    uint16_t slot_count;
    uint16_t system;
    uint16_t base;
    uint16_t reserved;
};

struct ev_out {
    ev_reserve_fn reserve;
    ev_commit_fn commit;
    ev_scratch_fn scratch;
    void *host;
};

typedef void (*ev_handle_fn)(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
typedef void (*ev_fold_fn)(void *state, const ev_head *head, const unsigned char *payload);

static inline unsigned char *ev_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    return out->reserve(out, kind, len);
}

static inline void ev_commit(ev_out *out) {
    out->commit(out);
}

static inline void *ev_scratch(ev_out *out, uint32_t *bytes) {
    return out->scratch(out, bytes);
}

static inline const void *ev_view_state(const ev_view *view, uint32_t index, uint32_t bytes) {
    if (index >= view->read_count || view->reads[index].bytes != bytes) return NULL;
    return view->reads[index].state;
}

static inline const unsigned char *ev_view_tail(const ev_view *view, uint32_t *bytes) {
    *bytes = view->tail_bytes;
    return view->tail;
}

static inline const unsigned char *ev_view_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    *bytes = 0;
    if (view->blob == NULL) return NULL;
    return view->blob(view, hash, bytes);
}

static inline uint16_t ev_view_kind(const ev_view *view, uint16_t index) {
    if (index >= view->slot_count) return EV_NO_KIND;
    return view->slots[index];
}

static inline uint16_t ev_view_base(const ev_view *view) {
    return view->base;
}

static inline uint16_t ev_view_system(const ev_view *view) {
    return view->system;
}

static inline bool ev_time_known(const ev_head *head) {
    return head->time_us != INT64_MIN;
}

_Static_assert(sizeof(ev_head) == EV_HEAD_BYTES, "the event head is 32 bytes");
_Static_assert(offsetof(ev_head, kind) == 4, "kind is at byte 4");
_Static_assert(offsetof(ev_head, reserved) == 6, "reserved is at byte 6");
_Static_assert(offsetof(ev_head, seq) == 8, "seq is at byte 8");
_Static_assert(offsetof(ev_head, cause) == 16, "cause is at byte 16");
_Static_assert(offsetof(ev_head, time_us) == 24, "time_us is at byte 24");
_Static_assert(EV_MAX_EVENT_BYTES % EV_ALIGN == 0, "the event cap keeps payloads aligned");
_Static_assert(EV_MAX_FIXED_BYTES % EV_ALIGN == 0, "the fixed part cap is aligned");

#endif
