/* lib/rt/sel/sel.h: memoized selectors by version stamps. No malloc, no globals, no recursion.
 *
 * A selector caches "has what I derive from these inputs gone stale?" for a derived value that the CALLER stores and
 * computes. Its inputs are uint32_t version counters (stamps) that state folds bump whenever they change the state
 * they guard. The selector remembers the stamps it saw when the caller last recomputed. It is dirty when it was never
 * recomputed, or when any input's current stamp is NOT EQUAL to the remembered one. Equality is the only test: no
 * ordering, no deep compare, no assumption that stamps grow (they may go down or jump).
 *
 * Use:   if (sel_dirty(&s)) { value = compute(...); sel_mark(&s); }
 *
 * Chaining. A selector has its own version counter, readable through sel_version (a copy) and sel_stamp (a stable
 * pointer to the live counter). sel_stamp(&a) may be listed as an input of another selector b, so A feeds B feeds C:
 * b becomes dirty after a was marked, whether or not a's value changed.
 *
 * Contract.
 *  - After a successful sel_init the selector is dirty (never computed) and its version is 0.
 *  - sel_mark records the current stamp of every input as seen, makes the selector clean, and bumps the selector's
 *    version by exactly one (modulo 2^32), EVERY time it is called, including when no input changed since the last
 *    mark. (A selector that recomputes to an unchanged value may therefore still dirty its dependents; callers that
 *    care compare values themselves.)
 *  - sel_dirty is a pure read: it never changes the selector and may be called any number of times.
 *  - Wrap-around. Stamps are compared for equality in 32 bits. A stamp that moves from UINT32_MAX to 0 differs from
 *    the seen value and is dirty. The one thing NOT promised: an input that changes by an exact multiple of 2^32
 *    bumps between two looks (mark, then look) reads as unchanged. Counters bump by one per change, so this needs
 *    4 294 967 296 changes between two consecutive recomputes, which is impossible in practice. The same holds for
 *    the selector's own version when it is used as another selector's input.
 *  - The `inputs` array (pointers) is NOT copied: it, and every counter it points to, must outlive the selector and
 *    must not move. Counters are only read, never written, by this module. A counter's address may appear in
 *    several selectors, and twice in one array.
 *
 * Argument errors. sel_init returns false and leaves *s unchanged when s is NULL, inputs is NULL, n is 0, n is above
 * SEL_MAX_IN, or any of inputs[0..n) is NULL. Inputs are not dereferenced at init. A zero-initialised selector
 * (`sel_t s = {0};`), and NULL, count as uninitialised: sel_dirty is true, sel_version is 0, sel_stamp is NULL and
 * sel_mark does nothing (so a zero selector stays dirty).
 * Re-initialising a used selector with valid arguments is allowed: it forgets everything (dirty, version 0).
 *
 * Level L3. No dependencies (std headers only). Not thread-safe. Memory: sizeof(sel_t) == 48 bytes per selector on
 * 64-bit targets, plus the caller's pointer array (one pointer per input); values are the caller's.
 * Complexity: sel_init, sel_dirty and sel_mark are O(n) with n <= SEL_MAX_IN; sel_version and sel_stamp are O(1).
 * Typical use: view models derived from state.
 */
#ifndef SEL_H
#define SEL_H

#include <stdbool.h>
#include <stdint.h>

#define SEL_MAX_IN ((uint8_t)8)

/* Treat as opaque; use only through the functions below. */
typedef struct sel_t {
    const uint32_t *const *in_;
    uint32_t seen_[SEL_MAX_IN];
    uint32_t ver_;
    uint8_t n_;
    bool fresh_;
} sel_t;

/* Initialise `s` over `n` input counters, 1 <= n <= SEL_MAX_IN. Returns true on success. */
bool sel_init(sel_t *s, const uint32_t *const *inputs, uint8_t n);

/* True when never marked since init, or when any input's current stamp != its seen stamp. Uninitialised/NULL: true. */
bool sel_dirty(const sel_t *s);

/* The caller has recomputed: seen = current stamps, clean, version += 1 (mod 2^32). No-op if uninitialised/NULL. */
void sel_mark(sel_t *s);

/* The selector's version: 0 after init, +1 per sel_mark. Uninitialised/NULL: 0. */
uint32_t sel_version(const sel_t *s);

/* Pointer to the live version counter, for use as an input of another selector. NULL if uninitialised/NULL.
 * Valid as long as the selector lives and is not re-initialised away; its value follows sel_version. */
const uint32_t *sel_stamp(const sel_t *s);

#endif
