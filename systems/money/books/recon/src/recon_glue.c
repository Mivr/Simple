#include <stddef.h>
#include <string.h>

#include "systems/money/books/recon/src/recon_glue.h"

static void recon_matches_thunk_member_added(void *state, const ev_head *head, const unsigned char *payload) {
    books_recon_member_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    recon_matches_on_member_added(state, head, &event, tail);
}

static void recon_matches_thunk_dissolved(void *state, const ev_head *head, const unsigned char *payload) {
    books_recon_dissolved event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    recon_matches_on_dissolved(state, head, &event, tail);
}

static void recon_matches_thunk_text_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_recon_text_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    recon_matches_on_text_set(state, head, &event, tail);
}

static void recon_matches_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    books_recon_rejected event;
    memcpy(&event, payload, sizeof event);
    recon_matches_on_rejected(state, head, &event);
}

static const ev_fold recon_matches_folds[] = {
    {.kind = BOOKS_RECON_MEMBER_ADDED, .least = sizeof(books_recon_member_added),
     .entry = &books_recon_member_added_entry, .fold = recon_matches_thunk_member_added},
    {.kind = BOOKS_RECON_DISSOLVED, .least = sizeof(books_recon_dissolved), .entry = &books_recon_dissolved_entry,
     .fold = recon_matches_thunk_dissolved},
    {.kind = BOOKS_RECON_TEXT_SET, .least = sizeof(books_recon_text_set), .entry = &books_recon_text_set_entry,
     .fold = recon_matches_thunk_text_set},
    {.kind = BOOKS_RECON_REJECTED, .least = sizeof(books_recon_rejected), .entry = &books_recon_rejected_entry,
     .fold = recon_matches_thunk_rejected},
};

static const ev_selector recon_selectors[] = {
    {.name = "books.matches", .offset = offsetof(recon_state, matches), .bytes = sizeof(recon_matches),
     .folds = recon_matches_folds, .fold_count = sizeof recon_matches_folds / sizeof recon_matches_folds[0]},
};

const ev_module recon_module = {
    .name = "books.recon",
    .selectors = recon_selectors,
    .selector_count = sizeof recon_selectors / sizeof recon_selectors[0],
    .state_bytes = sizeof(recon_state),
};
