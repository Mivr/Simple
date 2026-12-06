/* lib/sim/simhost/simhost.h: a deterministic single-OS-thread host that runs an app's thread step functions on
 * virtual time (simclock) with seeded interleaving (simrng), and provides the COOPERATIVE ports_osal_t table
 * on which the real, unchanged `mbox` runs.
 *
 * Level L3. Deps: dset, simclock, simrng, ports (and core). Caller storage only: simhost_slot_t per task (64 bytes),
 * a dset (heap + pos) over the same capacity, an optional schedule log. No allocation, no mutable static data, no
 * recursion in the library itself (a blocking wait nests the scheduler on the C stack, see "Blocking waits").
 * Not thread-safe: everything, including the osal table, is used from the one OS thread that calls run_*.
 * Reuse: every app's simulation tests and the same-seed identity runs (see lib/sim/trace).
 *
 * ---- Tasks and steps ---------------------------------------------------------------------------------------
 * A task is a step function: `step(ctx, now)` runs one slice to completion (it never blocks across slices) and
 * returns the absolute virtual time (ms) of its next slice:
 *   - return 0 or UINT64_MAX (SIMHOST_SLEEP): sleep until simhost_wake(). (0 is PORTS_NO_DEADLINE: "no time".)
 *   - return r with 1 <= r <= now_at_return: runnable again right away (a yield); recorded wake time = now_at_return.
 *   - return r > now_at_return: runnable at virtual time r, or earlier if simhost_wake() is called.
 * `now` is the clock reading when the step was started; a step that blocks (below) can see the clock move.
 * A task is "runnable at time T" if it is registered, not finished, not inside a step, and its wake time <= T.
 * Storage bounds: the host never reads or writes slots[cap..], heap[cap..] or pos[cap..] (spare caller memory past the
 * declared cap is neither consulted nor modified), and an id >= cap is never a task, whatever that memory holds.
 * Task ids are small integers 0,1,2,... in registration order (step tasks and threads share the sequence). Ids of
 * joined threads may be reused; ids of step tasks never are. At most `cap` tasks exist at once.
 *
 * ---- Scheduling rule (exact) -------------------------------------------------------------------------------
 * Let now = the clock reading and R = the tasks runnable at now.
 *   1. R non-empty: one task of R is chosen by a seeded pseudo-random choice (every member equally likely; no
 *      fairness or ordering promise beyond that) and its step is called once. Nothing else happens in between.
 *   2. R empty: the clock is advanced (simclock_advance) to exactly the smallest finite wake time of any task,
 *      then rule 1 applies. If no task has a finite wake time there is nothing to run.
 * The same seed, task set and inputs give the same sequence of steps, clock readings and hash on every run.
 * A task that returns `now` (a yield) forever while others have later wake times never lets time advance: that is
 * the caller's loop. Every step started (also steps started inside blocking waits) is one "step" below.
 *
 * ---- Schedule record ---------------------------------------------------------------------------------------
 * simhost_steps() counts steps started. If cfg.log is non-NULL, the first cfg.log_cap steps are stored there in
 * order: entry i = {task id, clock reading when step i started}; later steps are counted but not stored.
 * simhost_log_count() = min(steps, log_cap). simhost_hash() is FNV-1a 64 (basis 0xcbf29ce484222325, prime
 * 0x100000001b3, per byte h ^= b; h *= prime) over, for EVERY step in order (stored or not), these 10 bytes:
 * the task id as 2 bytes little-endian, then the start clock reading as 8 bytes little-endian. No steps: the basis.
 * Task names (simhost_task_name) are for the caller's reports; threads started through the osal table are named
 * "thread".
 *
 * ---- Running -----------------------------------------------------------------------------------------------
 * simhost_run_until(h, t): while some task is runnable at a time <= t: rule 1/2 (rule 2 only when the earliest wake
 *   time is <= t). Then, if the clock reads less than t, it is advanced to exactly t. Steps due at exactly t DO run.
 *   Returns OK with the clock at max(t, previous reading); if the clock already read more than t, nothing runs.
 *   Idle time (no task has a wake time <= t) is not an error: the clock just moves to t.
 * simhost_run_steps(h, n): starts at most n steps (counted at this level; steps started inside blocking waits do not
 *   count against n), applying rule 2 as needed. Returns OK after n steps (n == 0: OK, nothing happens); IDLE if no
 *   task has a finite wake time before n steps were done (the clock stays where it was after the last step).
 * Either call returns DEADLOCK instead of OK/IDLE if simhost_deadlocks() grew during the call; the call still ran
 *   to its normal end. A step, wake-up or osal call made from inside a running step is legal (steps may add tasks,
 *   wake tasks, post to mailboxes, ...). Limits t and n apply to the top level only: a blocking wait inside a step
 *   keeps scheduling until its own wake-up, so the clock may end past t.
 * simhost_wake(h, id): a registered, not-running, unfinished task whose wake time is in the future (or SLEEP)
 *   becomes runnable at the current time; one already runnable stays as it is. OK in both cases. ARG for an unknown
 *   id, a finished task, or a task inside a step (including the caller itself). Waking never runs anything.
 * simhost_wake_time(h, id, &at): true and the task's wake time (UINT64_MAX when sleeping, never 0) for a registered,
 *   unfinished, not-running task; false otherwise (at untouched).
 *
 * ---- Cooperative osal table (simhost_osal) -----------------------------------------------------------------
 * ctx is the host. Every clause of ports_osal_t holds except where listed here. "Calling task" = the task whose step
 * is running; code outside any step (the test's main, setup code) is the "host context" and may use mutexes, conditions
 * and blocking waits too. simhost_current() gives the calling task id, or SIMHOST_NO_TASK in the host context.
 *  Objects: initialised ones carry a hidden mark. Zero-filled, destroyed or NULL objects are E_ARG in every call
 *   but *_init. Init of a mutex/cond writes it, destroy invalidates it.
 *  Threads. thread_start(t, stack, size, fn, arg): NULL t or fn -> E_ARG; NULL stack or size == 0 -> E_STACK (any
 *   other size is enough: the stack is never used, fn runs on the host's stack); no free task slot -> E_RESOURCE.
 *   Errors leave *t untouched and register nothing. OK: a task "thread" is registered, runnable at the current
 *   time, and *t is its handle. fn is NOT called during thread_start. When the host schedules the task, its single
 *   step calls fn(arg) once, to completion; when fn returns the thread is finished (it never runs again). So a
 *   thread body is a plain C function that may block only through cond_wait_until (and thread_join). A body that
 *   needs to run in several slices must instead be a step task added with simhost_add.
 *  thread_join(t): NULL or never-started, zero-filled or already joined handle -> E_ARG; the calling thread's own
 *   handle -> E_ARG. A finished thread: its slot is released, *t is invalidated, OK. An unfinished one: scheduling
 *   continues exactly like a blocking wait with no deadline (rule 1/2, nested) until the thread is finished, then as
 *   above; if it can never finish (nothing runnable, no finite wake time) the call returns E_FAIL, the handle stays
 *   valid, and a deadlock is counted.
 *  simhost_thread_task(h, t, &id): true and the task id for a valid unjoined handle; false otherwise.
 *  Mutexes (non-recursive; the owner is the calling task, or the host context). mutex_init: OK, *inherited (if
 *   non-NULL) is set to false (no inheritance in the cooperative table). mutex_lock never blocks: unlocked -> OK and
 *   owned; ALREADY LOCKED (by anyone, itself included) -> E_ARG and nothing changes (contention is reported, since
 *   nothing could ever release it while the caller waits). mutex_unlock: held by the caller -> OK; unlocked, or held
 *   by another task -> E_ARG and nothing changes. A mutex may stay locked across step returns. mutex_destroy: a
 *   locked mutex -> E_ARG (stays valid and locked); otherwise OK and invalid.
 *  Conditions. cond_init / cond_destroy as for mutexes; destroy with a waiter -> E_ARG.
 *   cond_wait_until(c, m, deadline): m not held by the caller -> E_ARG (nothing happens). Deadline != 0 and the
 *   clock reads >= it -> E_TIMEOUT at once (m stays held, nothing is scheduled, no time passes). Otherwise the
 *   caller is parked on c and m is released; see "Blocking waits" for how time passes. It ends with
 *     OK        woken by cond_signal/cond_broadcast (see wake-up latency); the clock reads >= the wake-up time.
 *     E_TIMEOUT the deadline is reached (clock >= deadline) and no wake-up was delivered to this waiter.
 *     E_FAIL    deadlock (below), or m could not be re-acquired because another task holds it at that moment.
 *   On every result m is re-acquired for the caller before returning, except in the last E_FAIL case (m is then
 *   NOT held by the caller; the other task keeps it). A wait never returns spuriously.
 *   cond_signal: wakes the OLDEST parked waiter of c (the one that started waiting first), if any; cond_broadcast:
 *   every parked waiter. With no waiter nothing is remembered (a later wait does not see it). Both are OK for a valid
 *   c, with or without m held, and never run anything. A waiter woken once is not woken again by a later signal.
 *  mem_lock: OK. thread_prio_apply / thread_nice: see "Priorities".
 *  Wake-up latency (simhost_set_wake_latency(h, lo, hi), default 0..0): each waiter woken by a signal/broadcast gets
 *   latency L, drawn from the host's seeded stream uniformly in [lo, hi] (no draw when lo == hi), and resumes at
 *   virtual time signal_time + L. Waiters woken by one broadcast draw in the order they started waiting. With
 *   L == 0 the waiter resumes as soon as the step that signalled returns. lo > hi -> ARG, nothing changes.
 *   A signalled waiter returns OK even if its deadline falls before signal_time + L.
 *
 * ---- Blocking waits (the nested scheduler) -----------------------------------------------------------------
 * One OS thread cannot suspend a step, so a parked caller keeps its C frame and the host runs OTHER tasks inside the
 * wait: repeat { (a) if this waiter was signalled and the clock reads >= its wake-up time: return OK. (b) if R
 * (runnable at now, which never contains a task that is mid-step) is non-empty: rule 1. (c) else if the waiter was
 * not signalled and has a deadline and clock >= deadline: return E_TIMEOUT. (d) else advance the clock to the
 * smallest of: finite wake time of any task, this waiter's wake-up time (if signalled), this waiter's deadline (if
 * not signalled and non-zero); (e) if there is none of these: DEADLOCK: count it (simhost_deadlocks) and return
 * E_FAIL; no time passes }. So steps due at exactly the deadline run before the timeout is reported, and a signalled
 * waiter resumes before any other step at its wake-up time.
 * Limit (stack order): waits nest like calls. A waiter beneath another one (its frame is deeper) can only resume
 * after the inner wait returns, even if it was signalled or timed out earlier; it then reports its own result
 * (OK if signalled, else E_TIMEOUT if the clock >= its deadline, observed at the clock reading of that moment).
 * An inner wait never waits on behalf of an outer one, so programs should have at most one blocked task at a time,
 * or block in last-in-first-out order. A task is never scheduled while it is mid-step.
 * A deadlock never hangs: the wait returns E_FAIL (mbox then reports MBOX_OS). A body that retries forever on
 * failure would loop; check results.
 *
 * ---- Priorities --------------------------------------------------------------------------------------------
 * thread_prio_apply(ask) in a task records it for that task and returns OK; in the host context: E_UNSUPPORTED,
 * nothing recorded; NULL ask or kind not in the enum -> E_ARG. Accepted only if it does not lower: FIFO needs
 * value >= 1 (else E_ARG) and >= the task's last FIFO value if any (else E_PERM); NICE needs -20..19 (else E_ARG)
 * and <= the task's current nice, 0 until set (else E_PERM); QOS_UI is always accepted. The range check comes
 * first: an out-of-range value is E_ARG even when it would also lower (NICE 20 is E_ARG, not E_PERM). Refusals change nothing.
 * thread_nice: in a task OK with its current nice (0 until a NICE ask was accepted), in the host context
 * E_UNSUPPORTED (output untouched). simhost_prio(h, id, &ask): true and the LAST accepted ask of that task, or
 * false if the id is unknown or none was accepted.
 *
 * ---- Misc ---------------------------------------------------------------------------------------------------
 * NULL: every function with an `h` that is NULL or not successfully initialised returns ARG / false / 0 / NULL.
 * Zero-filled simhost_t is uninitialised. Initialising twice resets everything (tasks, log, counters).
 */
#ifndef SIMHOST_H
#define SIMHOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/ds/dset/dset.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simrng/simrng.h"

#define SIMHOST_NO_TASK ((uint16_t)0xFFFFu)
#define SIMHOST_SLEEP UINT64_MAX

typedef uint64_t (*simhost_step_fn)(void *task, uint64_t now); /* returns the next wake time; never blocks across slices */

typedef struct simhost_task_t {
    simhost_step_fn step;
    void *ctx;
    const char *name;
} simhost_task_t;

typedef enum simhost_rc_t {
    SIMHOST_OK = 0,
    SIMHOST_IDLE,     /* run_steps: no task with a finite wake time is left */
    SIMHOST_DEADLOCK, /* a blocking wait found nothing that could ever wake it during this call */
    SIMHOST_ARG,      /* NULL/uninitialised host, NULL or invalid argument, unknown or unusable task id */
    SIMHOST_FULL      /* no free task slot */
} simhost_rc_t;

typedef struct simhost_log_entry_t {
    uint16_t task;
    uint64_t at;
} simhost_log_entry_t;

/* Opaque caller storage. */
typedef struct simhost_slot_t {
    uint64_t opaque_[8];
} simhost_slot_t;

typedef struct simhost_t {
    uint64_t opaque_[48];
} simhost_t;

typedef struct simhost_cfg_t {
    simclock_t *clock;      /* the program's virtual clock; the host advances it, and anyone may read it */
    uint64_t seed;          /* any value, 0 included; seeds the scheduling choices and the latency draws */
    simhost_slot_t *slots;  /* cap slots */
    dset_slot_t *heap;      /* cap dset slots   (dset of tasks by wake time, owned by the host after init) */
    uint16_t *pos;          /* cap entries */
    uint16_t cap;           /* 1..DSET_MAX_CAP tasks at once */
    simhost_log_entry_t *log; /* may be NULL: then nothing is stored */
    uint32_t log_cap;       /* entries of `log` (ignored when log is NULL) */
} simhost_cfg_t;

/* ARG: NULL h/cfg/clock/slots/heap/pos, cap == 0 or > DSET_MAX_CAP. Else OK: no tasks, steps 0, hash = basis,
 * latency 0..0. h is untouched on ARG. */
simhost_rc_t simhost_init(simhost_t *h, const simhost_cfg_t *cfg);

/* Registers a step task whose first step runs at max(start_ms, clock now) (0 = now). *id (may be NULL) gets its id.
 * ARG: NULL h/task, task->step or task->name NULL. FULL: no free slot (nothing registered). Legal inside steps. */
simhost_rc_t simhost_add(simhost_t *h, const simhost_task_t *task, uint64_t start_ms, uint16_t *id);
simhost_rc_t simhost_wake(simhost_t *h, uint16_t id);
bool simhost_wake_time(const simhost_t *h, uint16_t id, uint64_t *at);

simhost_rc_t simhost_run_until(simhost_t *h, uint64_t t);
simhost_rc_t simhost_run_steps(simhost_t *h, uint32_t n);

/* Seeded delay in [lo, hi] ms between a cond signal and the waiter's resumption. lo > hi -> ARG. */
simhost_rc_t simhost_set_wake_latency(simhost_t *h, uint32_t lo, uint32_t hi);

uint64_t simhost_steps(const simhost_t *h);
uint64_t simhost_hash(const simhost_t *h);
uint32_t simhost_log_count(const simhost_t *h);
uint32_t simhost_deadlocks(const simhost_t *h);
const char *simhost_task_name(const simhost_t *h, uint16_t id); /* NULL for an unknown id */
uint16_t simhost_current(const simhost_t *h);                   /* calling task id or SIMHOST_NO_TASK */
bool simhost_prio(const simhost_t *h, uint16_t id, ports_os_prio_ask_t *ask);
bool simhost_thread_task(const simhost_t *h, const ports_thread_t *t, uint16_t *id);

/* The cooperative seam value (ops static const, ctx = h). Valid as long as h is. */
ports_osal_t simhost_osal(simhost_t *h);

#endif
