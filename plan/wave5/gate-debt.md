# The gate's findings on wave5, and the plan to fix them

Owner's decisions (relayed by the gate session, 2026-12-06): structure findings are fixed in code before Simple is
registered with the C gate, with no baseline rows (size rules may be baselined, owner-signed); `strlen`, `strcmp`,
`strchr` stay allowed in pure modules. Lead's plan: fix on wave5; register when wave5 merges (`main` stays untouched).

Measured by the gate's own scanner and judges on wave5 e819ec94 (gate main eb59ec7a; `fnptr-not-constant` from gate
PR #502 and `magic-literal` from #522, not merged there yet). The site lists are kept privately by the lead.
"Kept" excludes `systems/club/**`, `tools/parity/old`, `tools/bench/phase3` and `tools/dump/old` (phase 6 deletes
them). "Fixture" is a graded `c_library` whose sources all lie under `tests/`: graded fully (owner, 2026-12-06; see Updates)
(the gate had asked whether test kits get the test exemptions; they do not).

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
   Built: `tools/debtcheck.sh <base-rev>` is the sixth check of `tools/wave5-check.sh`. It finds the packages (directories with a
   `BUCK`) of `lib/`, `apps/`, `systems/` that hold a file changed between the base and the work tree (committed, uncommitted,
   untracked; a rename counts both sides; a deleted package is skipped), runs the gate's `tools/debt.sh` on them against
   `tools/debt/baseline.tsv`, and exits 1 on any finding beyond it, 2 when the toolchain is missing. What it cannot see, and
   how the lead's full run covers it, is in `tools/debt/README.md`.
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

## Updates (2026-12-06, from the gate session)

- **Fixture libraries are graded fully** (owner): a `c_library` whose sources all lie under `tests/` gets no test
  exemption. Their findings are fixed like any other (kept fixture column: 4,887 findings).
- **Compile errors, complete** (gate lane 1, every C mode, wave5 e819ec94): `-Wcast-align` at 34 places in 15
  files; `-Wframe-larger-than=512` at 52 places in release and 73 in tsan (frames of 520 to 712 bytes); release 70
  failing compiles, tsan 65, san and msan 15 each, fuzz 14. None at the current pin. A unit failing `-Wcast-align`
  is not checked for frame size, so fixing casts can reveal more frame errors. **Frame fixes may not move buffers
  into writable statics** (the gate's `symbols` check refuses `mutable-data` and `mutable-global-export`; only
  `static const` passes): the buffer comes from the caller's arena, the engine scratch, or a buffer the caller passes.
- **indirect-cycle-possible (T704a), from the gate source:** a call through a function pointer reaches every
  address-taken function whose canonical type is compatible with the pointer's type; `const`, typedef names,
  parameter names and integer spellings do not separate types. A parameter of an UNTAGGED struct typedef makes the
  type unknown, and an unknown type matches everything. `ev_head`, `ev_bytes` and `ev_view_read` in
  `lib/rt/evcontract/evcontract.h` are untagged, so every handler's type (`const ev_head *` is a parameter) is
  unknown and every indirect call can reach every handler. T704a: give every struct typedef a tag (`typedef struct
  ev_head {...} ev_head;`: source-compatible, the typedef names unchanged; a lead ruling records the change to the
  frozen header's bytes), first in `evcontract.h`, then the other 426 untagged struct typedefs of `lib/rt` and
  `lib/mod` headers and the rest of the tree; no function-pointer casts, unions holding function pointers, `memcpy`
  of structs holding them, or variadic types; then measure with the gate's info finding `indirect-untyped-fallback`
  (its `reason` names each call site that falls back), which must reach zero. Calls through `ev_out` then reach only
  functions of `ev_reserve_fn`'s own type. `const` on the `ev_out` record does not help the cycle rule; it is for
  `fnptr-not-constant` (#502), a separate rule.
- **Confirmed by the gate (scanner source):** `typedef struct ev_head {...} ev_head;` and the forward form are
  read as tagged. A signature turns unknown through ANY untagged aggregate or array typedef in its return type, its
  parameters, or the parameters of a function-pointer parameter, through typedef chains (array typedefs such as
  `typedef uint8_t x[16]` used as `const x *` too; a plain `T a[N]` parameter is fine); one typedef name with two
  different definitions in a translation unit is unknown. A function-pointer cast, a union holding the pointer, a
  `memcpy` of a struct holding it, or `va_arg` makes both types untyped whatever the tags. Tagging makes types
  readable, not distinct: where a port and a handler canonicalise to the same type, the cycle finding stays until
  the port's signature differs (a distinct tagged first parameter).
- **Old header debt in a new target (ruling CE3, T702b):** the gate keys a finding with its including target, so a NEW
  target that includes an old header with debt (`lib/io/posix_listen/posix_listen.h`'s 185-character line, already in
  the baseline seven times) failed `tools/debtcheck.sh`. The check now credits a finding printed beyond the baseline
  when the baseline holds its key without the target (rule, file, function, detail) for some target, its count in its
  own target (the baseline's count there plus the printed ones) is at most the largest count any baseline target has
  for it, and its value at most the largest value. It prints each credited finding with the baseline target that holds
  it, and exits 1 only when a finding remains. `duplicate-definition` and `indirect-cycle-possible` are never credited
  (their keys hold locations and paths; ruling CC2). The baseline is not edited.
- **Duplicates seen in part (ruling CE4, T702c):** a `duplicate-definition` key holds its location list, and a scan of
  the touched packages sees only part of the list the full baseline run made (T703a: 120 old duplicates reported as
  new). `tools/debtcheck.sh` now credits a `duplicate-definition` finding when the baseline holds a
  `duplicate-definition` of the same name whose location list holds every location of the finding, and prints the
  baseline list that covers it. A location the baseline does not list for that name, or a name it does not hold,
  still fails. `indirect-cycle-possible` is still never credited.
- **Duplicates the full baseline missed (ruling CE5, T702c):** the full baseline run judges 40 targets a batch, and a
  rule across targets sees only its batch, so the baseline misses duplicates whose targets fell in different batches;
  a touched scan, with other batches, then finds them. On T703a's scan: 120 duplicate findings, every location file
  unchanged since the base; 42 of the names are not in the baseline at all, 76 more only with other location lists.
  `tools/debtcheck.sh` now also credits a `duplicate-definition` finding when none of its location files and none of
  the BUCK files of their packages changed against `DEBTCHECK_BASE` (printed `unchanged since <base>`); moving an
  unchanged file into another target is a BUCK change and still fails. T710a (unique test-kit names tree-wide) removes
  these duplicates at the root.

## Notes from T704a (2026-12-06)

- **Tags.** `tools/tagtypedefs.py lib apps systems tools` gives every untagged struct and union typedef its own name
  as tag; it is idempotent, refuses a name the tree uses as another type's tag, reports pointer-only or array-only
  aggregate typedefs and array typedefs, never reads `gate/`, `systems/club/` or `tools/tests/fixtures/`, and
  `--check` exits 1 while one is left (re-run it after merging other branches). Tagged: 3,749, of which `evcontract.h`
  3 (`ev_head`, `ev_bytes`, `ev_view_read`, ruling BZ1; no test pins the header's bytes: sha256 `6e22c9ae…ef3e`
  becomes `64467120…993a`; section 3.1 of runtime.md takes the same tags, ruling CB1; the tool fixture copy keeps the
  untagged text), lib 1,311, apps 67, systems 2,012, tools 356 (24 of them added by wave5 up to f297bcbb). Refused 0;
  no array typedef and no pointer-or-array typedef in the tree. Enum typedefs stay untagged: at f297bcbb the 262 enum
  tags changed no indirect-call count (43 and 95 with and without them) but re-spelled 50 `unchecked-narrowing-cast`
  findings (`x` to `enum x`), new keys to `tools/debtcheck.sh`. 237 names are typedef'd in more than one file (test
  kits): each copy has the same tag, which the gate reads as one type across the target, adding edges, never removing
  one. To pass the debt check, ask_labour's 23 test helpers became `labour_*` and venue_calendar's 8 `calendar_*`:
  judged in one run with ask_shifts, resv and resv_change, their same-named helpers were 31 `duplicate-definition`
  keys the baseline holds with other location sets.
- **The fallbacks were not the tags.** Every `indirect-untyped-fallback` of f8db1b62 came from a conversion the
  scanner could not type, and one untyped conversion makes every pointer call of its target untyped. The causes:
  14 `memset`/`memcpy`/`memcmp` of a two-dimensional array (the decayed pointer to an array is a type the scanner
  cannot read; each now goes row by row, one in product code, `venue_money_fold.c`), one `&` of an array
  (`edgetoken_closed_test.c`), the argpick test kit and fuzz holding six reader types in a union (now a struct), and
  `posix_fs.c` copying its seam table into `void (*[18])(void)` (now checks the 18 entries by name). No function
  pointer cast and no `va_arg` was found outside club.
- **Measured** (debt.sh on task/T704a, against the lead's f8db1b62 run): `indirect-untyped-fallback` 140 → 43, all
  43 in `systems/club`; `indirect-cycle-possible` 284 → 95 (club 24 → 24; outside club 260 → 71). Every other rule
  is unchanged but `union-not-allowed` 95 → 94 and one `plain-char-arithmetic` from T618c. The 71 left, by cause:
  - a walker whose visitor type is the rule-table type (`evwire_rule` and the per-system rule are both
    `evwire_finding (evwire_walk *)`): evwire 25, evreach 5; view_report `view_report_each_shift` 1, viva_parse
    `field_of` 1. Fix: give the visitor a distinct tagged first parameter (a signature change, for the lead).
  - a decorator of a port that calls the port it wraps (same type by design): rawfile fixture `tear_*` 8, httpsx
    `memo_*` 9, blobs kit 4, evhost kit 3, root 4 (`counted`, `hold_held`, `https_say`, `shim_connect`), demo
    exit 2, demo root 1, socket kit 1, osal `op_thread_nice` 1, posix_rand `fill_inst`/`fill_real` 2. A wrapper
    cannot differ from what it wraps; these need the cycle accepted or the inner call made direct.
  - callbacks handed to libc (`signal`, `pthread_create`): 2, untyped by the gate's design.
  - a call into a module outside the graded target (`outside_venue_record_ids` from d1_request and d1_sync): 2.

## T703a: the compile errors under the gate's current flags (2026-12-06)

Re-measured on wave5 09ca84e7 with the gate submodule at gate main 55303333 (`//...`, every mode the toolchains cell defines:
release, tsan, msan, san, fuzz). Outside `systems/club`: `-Wcast-align` at 31 places in 12 files (29 in fuzz),
`-Wframe-larger-than=512` at 38 places in release and 67 in tsan (msan has no frame limit; san and fuzz had none). After: 0 in
every mode outside `systems/club`. All fixed, with every merged test expectation unchanged:
- casts: a header or a record is read and written through `memcpy` into a typed local (`tls_stream` heap blocks, `rxindex` header,
  the books fuzz targets, the outside sync fuzz models, `money_ledger_test`), or the buffer gets its type (`view_lines_fuzz`);
- frames: buffers leave the frame for a buffer the caller passes or a function of their own (no writable static or global was added);
  test functions are split so their locals live apart; in three modules a part moves into a file of its own so that it is not
  inlined into the large frame (`contracts_peek.c`, `view_devices_verdict.c`, `view_match_candidate.c`); `https_capture.c`,
  `https_fill.c`, `claims.c`, `cred_capture.c` and `evcat_lock_check.c` scope their locals in place; `HTTPS_LINE_BYTES` is
  400, the proven bound of the longest operator line, asserted at compile time. The wipe tests' probe areas are 384 bytes with
  one or two levels more, so they reach as deep as before. No public header, catalog, lock or event changed.
- Still failing, out of scope: `systems/club` (26 rows in release, 17 in tsan, 2 cast rows in msan and san; phase 6 deletes it), and
  the cov frame errors at `-O0` (322 rows in lane 1's list, 91 of them club), which fail at the current pin too.
- Seen, not fixed (ruling 5): with the gate's `-ftrivial-auto-var-init=zero` the probe areas of the six wipe tests start zeroed,
  so each control test `the_probe_finds_bytes_a_function_leaves_behind` fails in release with the gate at main (on wave5 as it is
  too); at the pin they pass. The gate session adds a c_test flag for them; the tests are left as they are.
- The merge check on the touched packages showed `fx_save` in `lib/drv/https/tests/fixture_host.c` (23 lines, 21 statements):
  hidden debt, since the full run measures only one of the two `fx_save` functions; it is split under the limits (ruling 3).
  The mbedTLS config header line is credited by T702b. The duplicate-definition pairs that differ from the baseline's are a
  ratchet artifact, fixed in tools by T702c (ruling 2); nothing is renamed for them.

## Notes from T704b (2026-12-07)

Ruling CB2: the cycles T704a left outside `systems/club`, and `tagtypedefs --check` as the merge check's seventh check.

- **Measured** (debt.sh on `lib apps systems`, exactly as T704a, at 5947d6fa and at task/T704b): `indirect-cycle-possible`
  92 → 38, outside club 68 → 14 (club 24 → 24); `indirect-untyped-fallback` 43 → 43, all in club. By cause, outside club:
  walker visitors 32 → 0 (evwire 25, evreach 5, view_report 1, viva_parse 1); wrappers of a port 32 → 10 (rawfile 8,
  httpsx 9, blobs 4, evhost 3, root 1, demo exit 2, demo root 1, socket 1, osal 1, posix_rand 2; root's `counted`,
  `hold_held` and `https_say` had already gone with P723's split, so 32 at the base, not 35); callbacks handed to libc
  2 → 2; calls out of the graded target (d1) 2 → 2. Every other rule is unchanged but `parameter-count` 741 → 738 (the
  rawfile fixture's three pure forwards are gone) and `pointer-cast` 161 → 159 (their `tear_state` casts).
- **Walkers.** The visitor of each walker takes a tagged context (`const evwire_visit *`, `const evreach_visit *`), so
  it no longer has the rule table's type `evwire_finding (evwire_walk *)`. view_report's one nested walk (the person
  page's shifts, whose visitor sums each week through a second walk) loops in place over `view_report_shift_load` and
  `view_report_shift_take` and calls `take_shift` directly; viva_parse reads the nested `TransactionType` object with
  `viva_parse_member_next` and calls `type_field` directly instead of through the row table.
- **Wrappers.** Where the wrapped port is fixed, the wrapper calls it by name: simfs offers its table calls by name
  (`simfs_read_all` with a `simfs_read`, `simfs_append_sync`, `simfs_truncate`, `simfs_remove`, `simfs_free_bytes`),
  simclock `simclock_wall_now`, posix_fs `posix_fs_libc_fsync`; the rawfile, evhost, blobs and exit kits, the socket kit
  and the exit bench use them; the blobs kit calls `blobs_take`, the demo variant `counts_ask_on_call_asked`. The rawfile
  tear port now overrides only `read_all` and `append_sync` of simfs's table, like the evhost kit (its three other allow
  entries in `tools/evscopes.toml` were stale and are removed). root no longer wraps the net's `connect` to learn whether
  an exchange connected: `httpsx_connect_began` reports it. A seam whose type matched the port op that calls it gets a
  type of its own: posix_rand's `get` takes `uint8_t *`, osal's `nice_get` an `osal_nice`.
- **Left, with the reason.** httpsx `memo_*` 9: the memo wraps the configured `pnet_sys_t` and must be a `pnet_sys_t`
  itself (`pnet_init`); the configured net could take a type of its own only through `httpsx_config_t.net`, which
  `systems/club/root/clubd` fills with `&pnet_sys_libc` and which this task may not edit (an internal relay table of
  another type would only hide the cycle). The evhost kit's `kit_deliver` 1: the kit runs `evhost_run` from inside a
  delivery on purpose (the re-entry is what its tests check), so the cycle is real and evhost's guard is what stops it.
  `signal`, `pthread_create` and d1's `outside_venue_record_ids` need nothing (CB2).
- **Seventh check.** `tools/wave5-check.sh` runs `tools/tagtypedefs.py --check lib apps systems tools` last and ends with
  `wave5-check: 7 of 7 checks passed against <base>`; the sample tree under `tools/tests/fixtures/demo` is tagged so it
  passes, and an untagged struct or union fails only the seventh check.
