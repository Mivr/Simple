/* lib/sim/simfs/simfs.h: an in-memory ports_kfs_t with a durability model and scripted faults.
 *
 * simfs is a simulation of ONE directory (a ports_kfs_t, see lib/base/ports/ports.h; that contract is honoured
 * clause by clause and is not repeated here). It models a disk the way SQLite's test VFS does: every file has
 * a VISIBLE state (what read_all and list report) and a DURABLE state (what survives a crash). The kfs
 * calls are walked as the internal STEPS their contract promises, so a scripted fault or a crash can land
 * between two steps. No randomness, no clock, no allocation, no globals: the same calls and the same faults
 * give the same results. Level L3. Depends on //lib/base/ports:ports and //lib/base/core:core.
 * Not thread-safe (one thread per simfs_t). O(n) per call in files and bytes.
 *
 * ---- Storage ---------------------------------------------------------------------------------------------
 * The caller hands in `storage`, `simfs_storage_bytes(nfiles, data_cap)` bytes or more, 16-byte aligned, that
 * must outlive the simfs_t. The module uses nothing else. At most `nfiles` files exist at once; the sum of the
 * sizes of all files ("used") never exceeds `data_cap` bytes. Names and contents are the module's own copies.
 * A `simfs_t` is opaque (fixed size, 16-aligned); a zero-filled one is "uninitialised" (see below).
 *
 * ---- States ----------------------------------------------------------------------------------------------
 * Between two calls the visible state equals the durable state: every call either completes with all its
 * promises (OK: durable), or fails and leaves the visible and the durable state as they were before the call
 * ("rolled back"), with exactly two exceptions: a torn append (fault TORN_APPEND) and a crash point (fault
 * CRASH). A crash happens only inside a call, at a crash point: it drops every non-durable effect, so the
 * visible state becomes the durable state and temp files vanish. There is no public crash call: a crash
 * between two calls would change nothing. Temp files exist only inside a call; none is ever listed, none
 * outlives the call, none counts in `used`.
 *
 * ---- Steps (the sequences a call walks) -------------------------------------------------------------------
 * Each step is counted by simfs_steps when it is attempted (a step that fails is counted). An fsync step is
 * also counted by simfs_fsyncs. Durable effects happen only at the fsync steps, as follows.
 *   replace(name, p, n, mode), always 4 steps, 2 fsyncs:
 *     1 write temp   : a temp file with p[0..n) exists; not visible, not durable.
 *     2 fsync temp   : (fsync) the temp content is durable, but no name refers to it.
 *     3 rename       : visible content and mode of `name` become the new ones (created if missing).
 *     4 fsync dir    : (fsync) the rename (new content, new mode, or the new name) becomes durable.
 *   append_sync(name, p, n):
 *     1 append       : p[0..n) is added to the visible end of `name`; a missing file is created (mode 0600).
 *     2 fsync file   : (fsync) the file content is durable.
 *     3 fsync dir    : (fsync) only when this call created the file: the new name becomes durable.
 *     So 2 steps (1 fsync) for an existing file, 3 steps (2 fsyncs) when it creates the file. An append of
 *     n == 0 to an EXISTING file is an OK no-op with 0 steps; n == 0 on a missing file creates it (3 steps).
 *   truncate(name, size), always 2 steps, 1 fsync (also when size equals the current size):
 *     1 truncate     : the visible content of `name` becomes its first `size` bytes; not durable.
 *     2 fsync file   : (fsync) the new length is durable.
 *   remove(name), always 2 steps, 1 fsync:
 *     1 unlink       : the name disappears from the visible state.
 *     2 fsync dir    : (fsync) the removal becomes durable.
 *   read_all, read_at, list, free_bytes: 0 steps, 0 fsyncs, and they cannot fail except by their argument rules.
 *   A call that fails before its first step (E_ARG, E_NAME, NOT_FOUND, NO_SPACE) has 0 steps and changes
 *   nothing.
 * A crash drops every non-durable effect: after a crash at a given point the durable state is
 *     replace of an existing name : old content and old mode after step 1, 2 or 3; new content and mode after 4.
 *     replace of a missing name   : absent after steps 1, 2 or 3; present with the new content after 4.
 *     append to an existing file  : old content after step 1; old plus p[0..n) after step 2.
 *     append that creates a file  : absent after steps 1 and 2; present with p[0..n) after step 3.
 *     remove                      : present with its old content after step 1; absent after step 2.
 *     truncate                    : old content (old length) after step 1; the first `size` bytes after step 2.
 * Unsynced bytes are dropped whole: no crash ever leaves a partial append (only the TORN_APPEND fault does).
 *
 * ---- Errors ----------------------------------------------------------------------------------------------
 * Argument rules (checked before anything else; when several apply, which one is reported is unspecified):
 *   - a name is valid exactly as the kfs contract says (1..PORTS_KFS_NAME_MAX bytes, no '/', NUL or control byte
 *     (< 0x20, 0x7f), not "." or "..", no leading '.'; bytes >= 0x80 are ordinary); invalid is E_NAME for
 *     read_all, replace, append_sync and remove. `after` of list is NOT a name: any byte string is allowed.
 *   - read_at: `offset` has no range limit (offset >= size is an OK read of 0 bytes). E_ARG for a NULL `n`, buf == NULL
 *     with cap > 0 and cap > SIMFS_MAX_IO; cap == 0 with a NULL buf is valid. truncate: `size` larger than the
 *     current size is E_ARG (0 steps, nothing changes); it never extends and never creates; a missing name is
 *     NOT_FOUND (0 steps). Neither can be NO_SPACE.
 *   - a core_str_t with ptr NULL and len > 0 is E_ARG; ptr NULL with len 0 is the empty string.
 *   - E_ARG also for: a NULL output pointer (read_all `n`; list `out`, `n`, `more`; free_bytes `out`),
 *     buf == NULL with cap > 0, p == NULL with n > 0, list cap == 0, and any size n (or cap) greater than
 *     SIMFS_MAX_IO (checked before p or buf is touched). A NULL ctx, an uninitialised simfs_t, or a
 *     simfs_t whose init has never succeeded also gives E_ARG from every table function.
 *   On E_ARG, E_NAME and NOT_FOUND no output is touched, except as read_all's TOO_BIG says.
 * NO_SPACE (nothing changes, 0 steps): creating a name while `nfiles` files exist; replace when
 *   used + n > limit; append_sync when used + n > limit (except n == 0 on an existing file, which is the OK
 *   no-op whatever the limit). `used` is the sum of the visible file sizes before the
 *   call, so a replace needs room for the new content next to the old one (the temp file). `limit` is data_cap,
 *   or the NO_SPACE fault's byte limit when that is smaller.
 * E_IO comes only from faults (below) and from a crash point.
 * free_bytes: limit - used, 0 when used is not below limit. Fresh: data_cap.
 * mode: replace applies (mode & 0777) to the new file, so a replace of an existing name also changes its mode;
 *   append_sync creates with 0600 and leaves the mode of an existing file alone. simfs_mode reads it.
 *
 * ---- Faults ----------------------------------------------------------------------------------------------
 * simfs_fault arms one fault; at most one per kind is armed (arming a kind replaces its previous one). Counts
 * are relative to the moment of arming and run across calls. Every kind except NO_SPACE is one-shot: it is
 * disarmed when it fires. Kind NONE disarms every fault. simfs_init disarms all. A crash point keeps the other armed faults.
 *   NO_SPACE  arg = limit in bytes (>= 0). Persistent: `limit` = min(data_cap, arg) until disarmed or re-armed.
 *   FSYNC_IO  arg = k >= 1. The k-th fsync step attempted after arming fails: the call returns E_IO and is
 *             rolled back (truncate: the old content stays; replace: temp discarded, old content and mode stay, a
 *             rename already done is undone;
 *             append: truncated back to the previous size and a file this call created is removed; remove: the
 *             name is back). No later step of the call runs.
 *   RENAME_IO arg = r >= 1. The r-th rename step attempted after arming fails: E_IO, rolled back (old content
 *             and mode stay, temp discarded). The 2 steps before it ran (3 steps, 1 fsync counted).
 *   TORN_APPEND arg = j >= 0 bytes. Fires on the next append_sync with n > j (calls with n <= j run normally
 *             and leave it armed). Only p[0..j) reaches the visible AND durable state (a missing file is
 *             created, mode 0600, name durable, even for j == 0); the call returns E_IO and does not truncate
 *             back. It counts 1 step and 0 fsyncs.
 *   CRASH     arg = k >= 1. The k-th step attempted after arming completes, then a crash is applied, the
 *             call returns E_IO and runs no more steps. This holds for the last step of a call too (the call
 *             still returns E_IO). Afterwards the visible state is the durable state.
 * Two armed faults hitting the same step: which wins is unspecified. Every fault is checked after the
 * argument, name, NOT_FOUND and NO_SPACE rules (a call that fails those has no steps and fires nothing).
 */
#ifndef SIMFS_H
#define SIMFS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

/* Largest n (and cap, and data_cap) any call accepts; above it a call is E_ARG. */
#define SIMFS_MAX_IO ((size_t)0x7fffffffu)

/* Opaque state; use only through the functions below. */
#define SIMFS_STATE_SIZE 256u
typedef struct simfs_t {
    _Alignas(16) unsigned char opaque_[SIMFS_STATE_SIZE];
} simfs_t;

typedef enum {
    SIMFS_FAULT_NONE = 0, /* disarm everything */
    SIMFS_FAULT_NO_SPACE,
    SIMFS_FAULT_FSYNC_IO,
    SIMFS_FAULT_RENAME_IO,
    SIMFS_FAULT_TORN_APPEND,
    SIMFS_FAULT_CRASH,
    SIMFS_FAULT_DIE
} simfs_fault_kind_t;

typedef struct simfs_fault_t {
    simfs_fault_kind_t kind;
    uint64_t arg; /* meaning per kind: see "Faults" */
} simfs_fault_t;

/* Bytes of storage needed for up to `nfiles` files and `data_cap` bytes of content: at least
 * nfiles * 64 + data_cap (the module may add a per-file or fixed overhead). 0 when nfiles is 0 or above 65535,
 * or data_cap is above SIMFS_MAX_IO. Pure. */
size_t simfs_storage_bytes(uint32_t nfiles, size_t data_cap);

/* Makes `fs` an empty, fault-free directory over storage[0..bytes). Fresh counters (0). Returns false, and
 * leaves `fs` as it was, when fs or storage is NULL, storage is not 16-aligned, bytes is below
 * simfs_storage_bytes(nfiles, data_cap), or that is 0. Calling it again on a live simfs_t starts over (all
 * files and faults are dropped). The previous contents of storage are irrelevant. */
bool simfs_init(simfs_t *fs, void *storage, size_t bytes, uint32_t nfiles, size_t data_cap);

/* The kfs table over `fs`: ops is a static const table with every entry non-NULL, ctx is `fs`. The result
 * stays valid as long as `fs` is. fs == NULL gives a table with ctx NULL (every call E_ARG). */
ports_kfs_t simfs_port(simfs_t *fs);

typedef struct simfs_read {
    void *buffer;
    size_t capacity;
    size_t *bytes;
} simfs_read;

ports_kfs_err_t simfs_read_all(simfs_t *fs, core_str_t name, const simfs_read *read);
ports_kfs_err_t simfs_append_sync(simfs_t *fs, core_str_t name, const void *bytes, size_t count);
ports_kfs_err_t simfs_truncate(simfs_t *fs, core_str_t name, uint64_t size);
ports_kfs_err_t simfs_remove(simfs_t *fs, core_str_t name);
ports_kfs_err_t simfs_free_bytes(simfs_t *fs, uint64_t *free_bytes);

/* Arms one fault (see "Faults"). Returns false and arms nothing for NULL fs or f, an uninitialised fs, an
 * unknown kind, or arg == 0 for FSYNC_IO, RENAME_IO, CRASH. */
bool simfs_fault(simfs_t *fs, const simfs_fault_t *f);

bool simfs_revive(simfs_t *fs);

/* Total steps / fsync steps attempted since simfs_init (see "Steps"). 0 for NULL or uninitialised fs.
 * A crash point does not reset them. */
uint64_t simfs_steps(const simfs_t *fs);
uint64_t simfs_fsyncs(const simfs_t *fs);

/* The visible permission bits (0..0777) of file `name`. false, *mode untouched, when fs or mode is NULL, the
 * name is invalid or there is no such file. */
bool simfs_mode(const simfs_t *fs, core_str_t name, uint16_t *mode);

#endif
