/* lib/sim/simnet/simnet.h: a ports_stream_t whose far end is a peer model on virtual time, with scripted and
 * seed-deterministic faults. Nothing here touches a socket or the OS clock.
 *
 * Level L3. Deps: ports, core, simclock, simrng, ring. Memory: the caller hands in two byte buffers (client to
 * peer, "c2p"; peer to client, "p2c"; SIMNET_BUF_DEFAULT = 64 KiB each is the intended size) plus one simnet_t
 * (sizeof <= SIMNET_STATE_BYTES = 320). No allocation. O(1) per byte. Not thread-safe. Reuse: device and
 * network simulations, simhost scenarios.
 *
 * ---- Model --------------------------------------------------------------------------------------------------
 * One simnet_t is one stream: at most one connection at a time (ports.h, stream). All times are absolute ms on
 * the simclock given at init (the same clock a caller's deadline is read from). The clock moves only inside a
 * simnet call that would otherwise block (read, and a connect hit by CONNECT_DELAY or CONNECT_STALL): it is
 * advanced to the next event, never to or past the connection deadline. write never blocks and never moves
 * the clock; close never moves it.
 * "Client" is the caller of the ports_stream_t; "peer" is the model behind simnet_peer_ops_t.
 *
 * ---- Peer model ---------------------------------------------------------------------------------------------
 * A peer is `void *peer` plus a table of five functions (all required, non-NULL):
 *   accept(peer, host, port, now): a connect is being made at clock reading `now`; accepted = true accepts, false makes
 *     the connect fail with PORTS_STREAM_E_NET. `host`/`port` are exactly the connect arguments.
 *   on_bytes(peer, p, n, now): the client wrote bytes (n >= 1), delivered in order at clock reading `now`.
 *     One write may be delivered as several calls; their concatenation is exactly the bytes written, and
 *     all of them carry the same `now`. Called only inside write.
 *   next_due(peer, now): the absolute time at which the peer next wants to emit, or 0 for "nothing pending".
 *     A value <= now means "bytes are due now". Called only inside read.
 *   emit(peer, now, out, cap): the peer writes up to cap (>= 1) bytes it sends at `now` into out and returns
 *     the count (<= cap); 0 means nothing to send. Called only inside read, and only while next_due(peer, now)
 *     returned a non-zero value <= now. The peer keeps whatever it did not emit (cap is a limit, not a frame
 *     size); it never calls back into the simnet.
 *   on_close(peer): the connection ended (see close). Called once per connection that was accepted.
 * Collecting emissions ("pull", inside read only): while next_due(peer, now) is non-zero and <= now, call
 * emit(peer, now, out, cap) with cap <= the free room in the p2c buffer (and under STALL_AFTER and
 * EOF_AFTER no more than the bytes left before the cut), append what it returns to the peer byte stream S, and stop at the
 * first of: next_due non-zero and > now (or 0); emit returned 0; no room in p2c. So emissions are timestamped
 * with the clock reading of the pull, which is exactly the peer's due time when the read blocked for it.
 *
 * ---- Setup --------------------------------------------------------------------------------------------------
 * simnet_cfg_t: clock (required); ops and peer (ops required, peer may be NULL); c2p_buf/c2p_cap and
 *   p2c_buf/p2c_cap (non-NULL; each cap a power of two in [1, 2^30]; the buffer holds cap bytes); rng (may be
 *   NULL; if non-NULL, simnet takes a COPY of *rng as its private fault stream, so the host's generator is
 *   neither read again nor advanced, and the host can copy the same state to predict the draws).
 * simnet_init returns true and makes the stream "not open" with no faults armed and zero stats. It returns
 * false for an invalid cfg (NULL n/cfg/clock/ops/an ops function/buffer, bad cap) and then leaves *n all-zero.
 * A zero-initialised simnet_t, one whose init failed, and a NULL ctx all behave the same: every stream op
 * returns PORTS_STREAM_E_ARG (including write with len 0 and close), simnet_arm and simnet_arm_random return
 * false, simnet_armed returns 0, simnet_stats returns all zeros.
 * The port: simnet_port(n) returns a ports_stream_t over static const ops with ctx == n (also for NULL).
 *
 * ---- Stream behaviour (ports.h is the base contract; this section fixes what it leaves open) ------------------
 * Unless a rule below says otherwise, every error leaves out-parameters untouched and every non-OK status is
 * exactly the one named.
 * connect(host, port, deadline_ms), checked in this order:
 *   1. host.ptr == NULL, host.len == 0 or port == 0: E_ARG (nothing else happens).
 *   2. a connection exists (open, even if broken): E_NET; it is untouched, armed faults are kept.
 *   3. deadline_ms != 0 and now >= deadline_ms: E_TIMEOUT, clock unchanged, no peer call, armed faults kept.
 *   4. the armed fault list is consumed (emptied) by this attempt, whatever its outcome. Of the connect-phase
 *      faults only the highest precedence one applies: REFUSE, then CONNECT_STALL, then CONNECT_DELAY.
 *      REFUSE: E_NET at once (clock unchanged, no peer call).
 *      CONNECT_STALL: deadline_ms == 0: E_NET, clock unchanged. Otherwise the clock moves to deadline_ms and
 *        the result is E_TIMEOUT.
 *      CONNECT_DELAY(delay_ms): if deadline_ms != 0 and now + delay_ms >= deadline_ms the clock moves to
 *        deadline_ms and the result is E_TIMEOUT. Otherwise the clock moves forward by delay_ms (0 allowed)
 *        and the attempt continues. (Both outcomes are final: no peer call is made on a timeout.)
 *   5. accept(peer, host, port, now) is called once, with `now` the clock reading after any delay. accepted = false: E_NET.
 *   6. OK. The connection is open and fresh (byte counters 0, buffers empty), the deadline is remembered, and
 *      the data-phase faults taken from the list in rule 4 are in effect for this connection only.
 *   Every failure leaves the stream not open (no on_close call). stats.connect_calls counts every call that got
 *   past rule 1; stats.connects counts the OK ones.
 * write(buf, len): in this order: NULL ctx/uninitialised: E_ARG; len == 0: OK, no effect (buf may be NULL,
 *   stream may be closed or broken); buf == NULL: E_ARG; not open: E_CLOSED; broken: E_NET. Then the RESET
 *   check (below). Then the bytes are delivered to the peer through on_bytes at the current clock reading and
 *   counted (stats.bytes_to_peer, and tx for SHORT_WRITE). A write is never limited by the c2p size. write
 *   ignores the deadline (it never blocks) and never moves the clock. Writing after EOF is allowed.
 * read(buf, cap, n): in this order: NULL ctx/uninitialised, buf == NULL, cap == 0 or n == NULL: E_ARG (so E_ARG
 *   wins over E_CLOSED); not open: E_CLOSED; broken: E_NET. Then the RESET check, then:
 *     step 1. EOF: if the EOF_AFTER fault is in effect and exactly its k bytes were already returned: OK with
 *             *n == 0 (and every later read the same).
 *     step 2. pull the peer's emissions (see "Collecting emissions").
 *     step 3. if some bytes are readable (rules below): copy min(cap, readable) bytes, OK, *n = that count.
 *             No clock movement. Bytes come out in the order the peer produced them; a read never returns
 *             bytes from both sides of a cut point (below), so it can be shorter than the bytes buffered.
 *     step 4. otherwise the read would block. Let t be the earliest future event: the peer's next_due value if it
 *             is > now (unless it no longer counts, see STALL_AFTER and EOF_AFTER), the release time of a
 *             LATE_REPLY or PARTIAL_FRAME hold (> now). If there is a deadline and (no event, or t >= deadline_ms): the clock
 *             moves to deadline_ms and the result is E_TIMEOUT (the stream stays open and usable, nothing was
 *             consumed). Else if there is no event and no deadline: E_NET, the stream becomes broken, the
 *             clock is unchanged. Else the clock moves to exactly t and the read restarts at step 1.
 *     A read whose deadline has already passed (now >= deadline_ms) still runs steps 1 to 3 once and returns
 *     E_TIMEOUT if nothing is readable; the clock never moves backwards, so it stays where it is.
 *     An event at exactly the deadline is NOT honoured by a blocked read (t >= deadline_ms times out).
 * close(): NULL ctx/uninitialised: E_ARG; not open: E_CLOSED (nothing else happens); else on_close(peer) is
 *   called once, both buffers are emptied, the connection and its faults are dropped, stats.closes is
 *   incremented and OK is returned, also if the connection was broken. A later connect starts fresh.
 *
 * ---- Faults ---------------------------------------------------------------------------------------------------
 * simnet_fault_t { kind, after_bytes, delay_ms }. Fields a kind does not use are ignored.
 * Arming: simnet_arm appends to the armed list (capacity SIMNET_MAX_FAULTS = 4, in arming order) and returns
 *   true; it returns false (list unchanged) for kind 0 or > SIMNET_FAULT_LAST, a NULL fault, or a full list.
 *   It is allowed while a connection is open: armed faults apply to the NEXT connect attempt that reaches
 *   rule 4, which takes the whole list (one-shot, nothing is sticky). simnet_armed counts the list.
 * On a connection, at most one fault is in effect per class, the first armed of each class (CONNECT_*: by the
 *   precedence above): {REFUSE, CONNECT_STALL, CONNECT_DELAY}, {STALL_AFTER, PARTIAL_FRAME, RESET, EOF_AFTER},
 *   {LATE_REPLY}, {SHORT_WRITE}. Faults of different classes combine; a byte is readable only if every rule
 *   in effect allows it.
 * Counters: rx = bytes of S returned to the client by read OK on this connection; tx = bytes written on this
 *   connection and delivered to the peer. "Cut point k" = the fault's after_bytes in rx.
 *   REFUSE            connect fails E_NET (rule 4).
 *   CONNECT_STALL     connect hangs to the deadline (rule 4).
 *   CONNECT_DELAY     connect takes delay_ms of virtual time (rule 4).
 *   STALL_AFTER(k)    after rx == k no further byte is ever readable: reads at rx == k block (step 4) and end in
 *                     E_TIMEOUT, or E_NET without a deadline. The peer is asked for at most k bytes in total;
 *                     once it has produced k bytes it no longer counts as an event in step 4. rx < k is unaffected, but a read never
 *                     returns more than k - rx bytes. k == 0: nothing is ever readable.
 *   PARTIAL_FRAME(k, d)  the cut: a read at rx < k returns at most k - rx bytes. When rx reaches k (at connect
 *                     completion for k == 0, otherwise at the clock reading of the read that returned byte k),
 *                     the bytes after the k-th are withheld until that instant + d, then flow normally (d == 0:
 *                     readable at once, but still not in the same read as the earlier bytes). A read in the
 *                     window blocks (step 4, the release time is an event).
 *   LATE_REPLY(d)     if the pull that first obtains any peer byte happens at clock reading T, no peer byte is
 *                     readable before T + d (release time is an event); later bytes are unaffected.
 *   RESET(k)          whenever a read or a write gets past its argument and state checks while exactly k bytes
 *                     have been returned (rx == k): the connection becomes broken, stats.resets is incremented
 *                     and that call returns E_NET (nothing delivered or consumed). Reads at rx < k return at most
 *                     k - rx bytes. Broken: every read and write returns E_NET until close. k == 0: the first
 *                     read or write after connect fails.
 *   SHORT_WRITE(k)    a write with tx + len > k delivers exactly k - tx bytes to the peer (0 allowed, one or more
 *                     on_bytes calls), sets tx = k, makes the connection broken, increments stats.resets and
 *                     returns E_NET. A write with tx + len <= k is unaffected (so a write that reaches exactly
 *                     k succeeds and the next non-empty write fails with 0 bytes delivered).
 *   EOF_AFTER(k)      reads at rx < k return at most k - rx bytes; once rx == k reads return OK with n == 0,
 *                     forever, with no blocking. The peer is asked for at most k bytes in total (and, as for
 *                     STALL_AFTER, no longer counts as an event once it produced k). If the peer never produces
 *                     k bytes the read blocks (step 4) as usual.
 * Random faults: simnet_arm_random(n, max_after, max_delay, out) draws from the private fault stream (the copy
 *   of cfg.rng) in exactly this order, with simrng_below semantics (n <= 1 consumes nothing):
 *       kind  = 1 + simrng_below(rng, SIMNET_FAULT_LAST)        (the numeric kinds below, 1..LAST)
 *       after = simrng_below(rng, (uint64_t)max_after + 1)
 *       delay = simrng_below(rng, (uint64_t)max_delay + 1)
 *   It then arms {kind, after, delay} like simnet_arm, writes the fault to *out when out != NULL, and returns
 *   whether it was armed. The three draws happen even when the list is full (return false, *out still set). With
 *   no rng (cfg.rng NULL), or an uninitialised simnet: returns false, draws nothing, *out untouched.
 *   The simnet draws from its stream nowhere else, so the stream state depends only on the draw calls.
 *
 * ---- Stats ----------------------------------------------------------------------------------------------------
 * Cumulative since init, across connections: connect_calls, connects, closes (OK closes), bytes_to_peer (bytes
 * delivered through on_bytes, including the k - tx bytes of a short write), bytes_to_client (sum of n over OK
 * reads), resets (RESET and SHORT_WRITE firings; not the no-deadline E_NET).
 *
 * ---- Determinism ----------------------------------------------------------------------------------------------
 * There is no hidden input: the byte and clock trace of a run is a function of the peer model, the calls made,
 * the clock's start, the armed faults and (for random faults) the rng state copied at init.
 */
#ifndef SIMNET_H
#define SIMNET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simrng/simrng.h"

#define SIMNET_BUF_DEFAULT 65536u
#define SIMNET_STATE_BYTES 320u
#define SIMNET_MAX_FAULTS 4u

enum {
    SIMNET_FAULT_REFUSE = 1,
    SIMNET_FAULT_CONNECT_STALL = 2,
    SIMNET_FAULT_CONNECT_DELAY = 3,
    SIMNET_FAULT_STALL_AFTER = 4,
    SIMNET_FAULT_PARTIAL_FRAME = 5,
    SIMNET_FAULT_LATE_REPLY = 6,
    SIMNET_FAULT_RESET = 7,
    SIMNET_FAULT_SHORT_WRITE = 8,
    SIMNET_FAULT_EOF_AFTER = 9,
    SIMNET_FAULT_LAST = 9
};

typedef struct simnet_fault_t {
    uint8_t kind; /* SIMNET_FAULT_* */
    uint32_t after_bytes;
    uint32_t delay_ms;
} simnet_fault_t;

/* The result of accept. A struct of its own, so that a peer's accept never has the type of a port function
 * (ports_stream_ops_t.connect): a peer cannot reach the port that calls it by a typed call. */
typedef struct simnet_accept_t {
    bool accepted;
} simnet_accept_t;

typedef struct simnet_peer_ops_t {
    simnet_accept_t (*accept)(void *peer, core_str_t host, uint16_t port, uint64_t now);
    void (*on_bytes)(void *peer, const uint8_t *p, size_t n, uint64_t now);
    uint64_t (*next_due)(void *peer, uint64_t now);
    size_t (*emit)(void *peer, uint64_t now, uint8_t *out, size_t cap);
    void (*on_close)(void *peer);
} simnet_peer_ops_t;

typedef struct simnet_cfg_t {
    simclock_t *clock;
    const simnet_peer_ops_t *ops;
    void *peer;
    uint8_t *c2p_buf;
    uint32_t c2p_cap;
    uint8_t *p2c_buf;
    uint32_t p2c_cap;
    const simrng_t *rng;
} simnet_cfg_t;

typedef struct simnet_stats_t {
    uint64_t connect_calls;
    uint64_t connects;
    uint64_t closes;
    uint64_t bytes_to_peer;
    uint64_t bytes_to_client;
    uint64_t resets;
} simnet_stats_t;

/* Opaque; treat as storage only. */
typedef struct simnet_t {
    uint64_t priv_[SIMNET_STATE_BYTES / 8u];
} simnet_t;

bool simnet_init(simnet_t *n, const simnet_cfg_t *cfg);
ports_stream_t simnet_port(simnet_t *n);
bool simnet_arm(simnet_t *n, const simnet_fault_t *f);
bool simnet_arm_random(simnet_t *n, uint32_t max_after_bytes, uint32_t max_delay_ms, simnet_fault_t *out);
uint32_t simnet_armed(const simnet_t *n);
simnet_stats_t simnet_stats(const simnet_t *n);

#endif
