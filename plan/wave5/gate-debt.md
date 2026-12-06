# The gate's findings on wave5, and the plan to fix them

Owner's decisions (relayed by the gate session, 2026-12-06): structure findings are fixed in code before Simple is
registered with the C gate, with no baseline rows (size rules may be baselined, owner-signed); `strlen`, `strcmp`,
`strchr` stay allowed in pure modules. Lead's plan: fix on wave5; register when wave5 merges (`main` stays untouched).

Measured by the gate's own scanner and judges on wave5 e819ec94 (gate main eb59ec7a; `fnptr-not-constant` from gate
PR #502 and `magic-literal` from #522, not merged there yet). The site lists are kept privately by the lead.
"Kept" excludes `systems/club/**`, `tools/parity/old`, `tools/bench/phase3` and `tools/dump/old` (phase 6 deletes
them). "Fixture" is a graded `c_library` whose sources all lie under `tests/`: **held** until the owner decides
whether test kits get the test exemptions (the gate asked).

| Rule | Kept product findings (sites) |
|---|---|
| magic-literal (#522) | 1,775 (1,381) |
| indirect-cycle-possible | 1,404 (498) |
| unchecked-narrowing-cast | 1,377 (1,362) |
| fnptr-not-constant (#502) | 1,101 (323) |
| duplicate-definition | 694 (694) |
| plain-integer-type | 446 (140) |
| plain-char-arithmetic | 177 (177) |
| identifier-collision | 167 (125) |
| multiple-side-effects | 129 (129) |
| pointer-cast | 113 (112) |
| function-length | 92; parameter-count 66; cyclomatic 33; statement-count 26; nesting 1 |
| side-effect-in-condition | 38 (38) |
| union-not-allowed | 24 (7) |
| platform-asserts-missing | 13 (1) |

Also: 86 compile errors in 61 sources under the gate's current flags (`-ftrivial-auto-var-init=zero` pushes frames
over 512 bytes; `-Wcast-align`; the new tsan mode), 69 uses of denied libc calls, 19 known-answer lines.

A header line counts once for every module that reads it: `lib/rt/evcontract/evcontract.h` lines 74, 78, 82 (calls
through a non-const `ev_out *`) are 1,359 of the fnptr findings, and `ev_reserve`/`ev_commit` are the caller in 666 of
the 1,404 indirect-cycle findings.

## Order
1. **Stop new debt first (T702a):** the merge check runs the gate's structure judge on the packages a change touches
   and refuses any finding not in the committed list of today's findings (a ratchet: the list only shrinks).
   `tools/evlimits.py` disagrees with the gate's counting (92 function-length findings it does not see): the gate's
   count decides; evlimits is changed to count as the gate does, or replaced by the judge.
2. **Compile errors (T703a):** build wave5 with the gate's current flags in every mode the gate builds (release,
   san, msan, tsan, fuzz, cov) and fix each error (a frame over 512 bytes: the buffer moves to the caller's arena or
   a static; a cast to stricter alignment: `memcpy`). Needed before the `gate` pin moves.
3. **The two header fixes (T704a, Opus):** `evcontract.h`'s calls through a pointer to const (the `ev_out` record
   becomes const at the call; the runtime's tables already are), then measure what remains of fnptr and
   indirect-cycle. `ev_out` is not part of the gate's catalog contract (that is `ev_field`, `ev_entry`, `ev_catalog`).
4. **Per-rule tasks by system**, each a mechanical change with every merged test unchanged: narrowing casts through
   the gate's `rt/conv.h` checked helpers; plain integer types; char arithmetic through `unsigned char`; one side
   effect per expression; pointer casts by `memcpy`; unions replaced; external names unique in 31 characters (the glue
   generator's long `<module>_emit_<catalog>_<entry>` names first); duplicate bench helpers in `tests/` made `static`
   or moved into one test kit; size findings split.
5. **magic-literal** last (largest, purely naming), after #522 merges in the gate.
Denied libc calls: each goes into a driver with an owner-signed `deny_exempt`, or goes. Known-answer lines: the owner
signs a suppression per line at registration.
