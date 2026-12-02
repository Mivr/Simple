# Review of plan/wave5/host.md (phase 2: host, drivers, HTTP and MCP framework)

*2026-12-02 · independent adversarial review · design at 9fb678c · line numbers are of `plan/wave5/host.md` unless a
file is named*

## Verdict

**Not safe to implement as written.** Six blockers: three let a request or an outside effect be lost or repeated,
one stores a secret when a capture rule misses, and two mean the design cannot be built on runtime.md as written.
Before any task starts:

1. Define one global address for a subsystem (system index and slot). Use it in `call.request`, declaration rows,
   clock wakes, driver bindings and blob streams (B1).
2. Make capture of secrets from answers fail closed (B2).
3. Give the HTTPS driver an absolute "do not start after" time that outcall's `LOST` timer respects (B3).
4. Define what every driver does on `DRV_FULL`, and size the inboxes for it (B4).
5. Let the socket driver name connections itself instead of relying on a sequence number that `evhost_push` cannot
   return (B5).
6. Settle A2, A7 and A8 with runtime.md before its contract header is frozen, and say how a generic module and a
   driver learn the kind numbers of the subsystem they serve (B6).

## Findings

### B1. blocker: "scope" is never defined, and under runtime.md's definition it collides across systems

**Where:** D11 (l.60), §3.4 `call.request` (l.231), §3.5 row identity (l.241), `declare_table_t.scope` (l.1044),
`drv_binding_t`/`drv_input_t.scope` (l.392, 415), clock rule (l.747), Q3 (l.1849); runtime.md decision 4 (l.43): a
kind is `scope × 4096 + index`, with scopes 1 to 5 numbered *per system*.

**Scenario:** Venue's slot 1 (say `people`) and Money's slot 1 (say `money`) both have `scope` 1.

1. `mcpcall` emits `call.request {scope 1, kind K, tool_row 0}` for `people` / `remove`. Per Q3 the envelope goes on
   every Front-to-system link.
2. Money's `unwrap` sees scope 1 as its own. It finds that kind or length differs from its row 0. Per T549 it emits an
   error `reply.rows` for the ticket.
3. Venue's `unwrap` emits `people.remove_asked`, and the person is removed.
4. Both replies route to Front, and the one in the earlier group wins. The client reads an error for a write that
   happened, retries, and the write runs again. If kind and size happen to match, Money runs the request as its own
   tool.
5. The same collision breaks the endpoint table, where a row is keyed by (scope, kind, index): Money's tool row 0
   replaces `people`'s row 0, so one subsystem's tool shadows another's. It also breaks the clock driver ("a new
   `clock.wake` for the same scope replaces the earlier one"): Money's wake cancels Venue's, so Venue's `timer`
   never fires. Venue's 10 s MCP timeouts and its outcall `LOST` deadlines are then never reached.

**Change:** define `subsys_addr_t {uint16_t system; uint16_t slot}` (a system index from the application table and
a slot from 1 to 5). Use it in `call.request`, `declare.row`, `declare.withdrawn`, `drv_binding_t`, `drv_input_t`,
clock wakes and blob stream names.

- **`unwrap`:** stays silent for any address that is not exactly its own, and answers an error only for its own
  address.
- **`endpoints` fold:** keys rows by (address, row kind, index), and refuses a second tool with a name already taken.
- **Route instead of broadcast:** send `call.request` on the one link to the addressed system, not on every link.
- **Test:** a two-system test in which both systems have slot 1, with a call to each.

### B2. blocker: capturing a secret from an answer fails open, and the limits do not fit the real tokens

**Where:** D7 (l.56), HTTPS rules (l.700–706), `SECRETS_TAKEN_VALUE_MAX = 512` (l.868), `cred_take_fuzz`
(l.1765). Today's code: `systems/club/viva/vivawire/README.md` l.52 (`access_token` 1..4,096 bytes);
`systems/club/icash/icashwire/README.md` l.118 (`session_id` must be 1..64 alphanumerics).

The design says what happens when a capture rule matches. It does not say what happens when it does not. Each of
these leaves the raw secret in the body, and the body is then pushed in `https.answered` or written to a blob:

1. **The token is longer than the store.** Viva answers with an `access_token` of 1,200 bytes, which today's code
   accepts. `secrets_take` returns `SECRETS_E_TOO_LONG`.
2. **The field is not where the rule looks.** The answer names it `Session_ID`, gives it twice, nests it under
   `Data`, or writes it with JSON escapes (`A...`). The rule finds nothing, or masks the unescaped bytes while
   the escaped form stays.
3. **The secret is somewhere the rule does not name.** An error body (4xx) or a different field echoes the session
   value.

**Further problem:** if the mask is `*`, icash's own parse rule (alphanumeric only) refuses the masked login answer.
The login then never succeeds.

**Change:**

- **Fail closed in the HTTPS driver.** A request that carries capture rules gets back only the status and a
  per-rule captured or not-captured flag; its body is never stored. If any rule fails, the outcome is `BAD_ANSWER`
  and nothing is captured. This also matches port.md risk 3 ("token answers never stored").
- **Size the store for real tokens:** raise `SECRETS_TAKEN_VALUE_MAX` to 4,096 and keep at least eight slots.
- **Pin the mask** to the secret's name, for example `secret:ICASH_SES`. State which codec rules must accept it.
- **Extend the HTTPS test.** Scan every pushed payload *and every blob file* for the invented secrets, and add cases
  for a too-long value, a value given twice, an escaped value and a value echoed in an error body.

### B3. blocker: outcall can report `LOST`, and the driver sends the request afterwards

**Where:** D14 (l.63), §6.3 steps 2–4 (l.1650–1656), HTTPS rule "deadline as monotonic now plus `budget_ms`"
(l.702), `HTTPS_QUEUE = 8` (l.602), D13 (l.62).

**Scenario:**

1. `outcall` arms `timer.after {G, budget + 5 s}` at the step time of `outcall.go`.
2. The HTTPS driver serves its queue one request per loop turn, and each exchange may block the one thread for up to
   15 s. A `d1` request queued behind one `icash` exchange of 15 s waits 15 s or more.
3. Meanwhile the clock driver pushes `clock.woke`, `outcall` reports `outcall.done {LOST}`, and the sync module plans
   a fresh call.
4. The driver then starts the old exchange with a fresh 10 s deadline counted from *its own* start. The
   `UPDATE`/`INSERT` is performed, and the late answer is "stored and ignored".
5. The fresh call performs the effect a second time.

When the exchange and the wake finish in the same turn, whether the call ends `LOST` or `OK` depends on the order of
the drivers in the loop array. Two clocks are mixed: wall time for the timer, monotonic time for the driver.

**Change:**

- **One absolute deadline.** Put `start_by_us` (wall clock) and `deadline_us` in `https_request_t`, computed by the
  codec from `outcall.go`'s step time.
- **The driver does not start late.** It never starts an exchange after `start_by_us` and answers `HTTPS_TIMEOUT`
  with no exchange instead. It gives the transport `min(deadline_us, now + budget)`.
- **`LOST` comes only after the deadline is impossible:** after `deadline_us + 15 s`.
- **Test:** add to §8.4 "queued past its start-by time: no exchange". The transport counts exchanges per logical
  `outcall.want`, not per `call` value.

### B4. blocker: a driver's push that finds the inbox full is undefined, so requests and answers can be lost

**Where:** `drv_push_rc_t` has `DRV_FULL` (l.400), but no driver rule (l.579–583, 700–706, 747) says what happens
on it. runtime.md l.1143: an inbox only needs room for its largest input, and a push that does not fit is
`EVHOST_FULL` with nothing changed.

**Scenario:**

1. **Two requests in one turn.** The socket driver frames two requests (two of the four slots) in one turn. Front's
   inbox holds one input of about 64 KB, so the second push is `FULL`. The rule "push and zero the buffer" leaves the
   request lost or undefined.
2. **The answer to a performed effect.** The HTTPS driver completes a non-idempotent exchange, and its push of
   `https.answered` (or of `blob.stored`) finds the system's inbox full. The answer is gone. `outcall` reports `LOST`
   and the effect may be repeated (see B3 and M6).
3. **A wake.** A full inbox drops `clock.woke`. The `timer` module believes its wake is still armed and never
   re-arms it.

**Change:**

- **Never drop an input.** On `DRV_FULL` a driver keeps the input and pushes it again on its next turn, in order.
  While it holds one, the socket driver stops accepting connections and the HTTPS driver starts no exchange.
- **Size the inboxes:** Front for `SOCK_CONNECTIONS` × the largest `sock.received` plus the other inputs; each
  system with a codec for `HTTPS_QUEUE` answers.
- **Test:** a full inbox in each driver's tests and in hostsim.

### B5. blocker: `conn` = "the sequence number `push` returns" cannot be implemented

**Where:** D2 (l.51), A3 (l.38), Q5 (l.1851), socket rules (l.580–581), `sock_received_t` has no connection field
(l.172–179); runtime.md decision 7 (l.46: "the input gets its number when the step starts"), `evhost_push` returns
only `evhost_rc` (l.1102).

The number does not exist at push time. Routed records, earlier inbox entries and every committed emit take numbers
before the input's step starts, so the socket driver cannot map its slot to `conn`. Every reply (`sock.send {conn}`)
then has no slot, and every answer is `UNKNOWN`.

**Change:** the driver names the connection.

- **The id.** `sock_received_t` gets `conn_id u64` = `(boot << 32) | counter`, where `boot` is a value the root reads
  from the core at start, such as the number of `host.started` events.
- **Carrying it.** `http`, `mcp.*` and `sock.send` carry `conn_id`. The ticket for cross-system matching can stay the
  Front sequence number, which every handler knows from `head->seq`.
- **No runtime change is needed** for this.

### B6. blocker: four runtime contracts host.md relies on are absent from runtime.md, or contradicted by it

**Where:** A1, A2, A7, A8 (l.36–44), Q1, Q2, Q4 (l.1847–1850), D15 (l.64); runtime.md §3.1 (`ev_out` is `{reserve,
commit, host}` and is frozen once merged), decision 16 (one descriptor per module), decision 31 (no shared module
instances), §3.2 naming rule (l.411: an entry is named `<last part of its catalog>.<word>`), §3.3 canonical text
(l.553: the entry name is hashed), EVWIRE rule 1 (a NULL `fold` is malformed; "a zeroed state is the empty state").

1. **No scratch memory (A2).** `ev_scratch` is not in the frozen contract. `http`, `mcpserve`, `mcpcall` and `argtab`
   need an arena of about 1 MB for `jdom` (`APP_ARENA_CAP`). If phase 1 freezes `evcontract.h` first, phase 2 cannot
   be written.
2. **Entries cannot be shared between catalogs (A7).** One entry cannot appear in several catalogs with one
   identity: its name must carry the catalog prefix, and the name is part of the hash. So `https.answered` in
   `icash` and in `d1` are *different* entries.
3. **Generic modules cannot know their kind numbers.** `timer`, `outcall`, `unwrap` and `declare` are "one instance
   per subsystem", but `ev_handle_fn` has no instance argument. A handler compiled once cannot know its subsystem's
   kind numbers (`timer.fired` sits at a different index in every catalog) or its subsystem's declaration table
   (A8; runtime.md has no constant selector).
4. **Drivers are configured with one kind (l.686, 733, 824–825).** `answered_kind`, `woke_kind`, `stored_kind` and
   `ready_kind` are each a single value, while every subsystem numbers the entry differently. The type names do not
   match either: host.md writes `lib/rt/contract/contract.h`, runtime.md writes `lib/rt/evcontract/evcontract.h`.

**Change:** resolve these with runtime.md *before* T510 merges.

- **Scratch:** add `ev_scratch` to `evcontract.h`, or decide now that the JSON modules are rewritten on spans.
- **Library entries:** reserve fixed indices 0..N of every subsystem catalog for the library-defined entries, under
  one fixed library name prefix (for example `host.`) that the naming rule allows.
- **Deriving kinds:** a generic module and a driver derive their kinds from `head->kind >> 12` and the fixed index.
- **Declaration tables:** reached through a one-line per-subsystem module that passes a `const` table to a library
  function. The other choice is to have runtime.md add constant selectors.
- **Signatures:** write the typed handler with `head` (runtime.md decision 18). §5.2 omits it.

### M1. major: after a restart the key store comes back from the log, so stale or withdrawn keys stay trusted

**Where:** §3.8 `keys.fetched` fold (l.374), `lib/mod/access` (l.134). Today: `systems/club/access/keysync/README.md`
l.9–13 (nothing reaches the log, every process starts with no keys) and `app/README.md` l.375–376 (sessions zeroed at
every open).

**Today:** a restart starts with an empty store. Until the start fetch succeeds every token is `UNCHECKABLE`, and
`admit` refuses the call (fail closed).

**New design:** the store is folded from stored `keys.fetched` events, so after a restart with no network, or with a
failing proxy, keys up to 86,400 s old verify tokens. The proxy may have withdrawn one of them after a compromise;
today's `app_access_test` has a "withdrawn key" case. If `ACCESS_ISSUER` changes between starts, the old team's keys
also stay in the store.

**Change:**

- **Start empty, as today.** The `access` fold ignores every `keys.fetched` from before the latest `host.started`.
- **Tie keys to the issuer.** Store the issuer host in `keys.fetched` and ignore keys of another issuer.
- **Replace, never merge:** a fetch replaces the whole store.
- **Test:** a token signed with a withdrawn key, checked after a restart with the network down.

### M2. major: the caller directory refuses real users, and contradicts port.md

**Where:** D12 (l.61), §3.2 (l.209–214), §6.1 parked path (l.1630–1634); port.md §4.3 (l.277–291). Today:
`app/src/caller.c`, and `systems/club/people/people/README.md` l.13–15 (emails are equal ignoring ASCII case).

1. **Email case.** Nothing says the directory compares emails as `people` does, ignoring ASCII case. A token with
   `Ana@Example.com` for a stored `ana@example.com` misses. `caller.ask` follows, `people` refuses with
   `EMAIL_TAKEN`, and the user gets `could not be added`. Host.md's `caller.refused` has no `EMAIL_TAKEN` and no
   holder; port.md maps `EMAIL_TAKEN(holder)` to "admitted".
2. **Parallel first calls.** A new user's first two calls arrive in parallel (four connections; ChatGPT issues
   parallel calls). Both park and both send `caller.ask`. The second ask finds the email taken and is refused. The
   resume is matched by ticket only, so the first answer's `caller.known` does not release the second call.
3. **Existing people.** After the data conversion (phase 5), or on the first start of a Front next to an existing
   `people` state, the directory is empty. Every existing user then goes through the paths of points 1 and 2.
4. **Two designs.** host.md (`caller.*` events) and port.md (`front/copies/people` plus `callers` with a deadline,
   T554) describe two different caller designs.

**Change:**

- **One design:** pick it and delete the other.
- **Compare as `people` does.** The directory uses `people`'s email equality.
- **Answer an ask for a known email.** `caller.ask` for an email that `people` already holds is answered
  `caller.known` with the holder.
- **Resume by email.** A `caller.known` resumes every call parked on that email, not only the one with the ticket.
- **Seed the directory.** `people` re-sends its whole directory on `host.started` when Front's generation differs,
  or the converter writes the `caller.known` events.

### M3. major: the 10 s timeout answers 500 for writes that do take effect

**Where:** §1.1 difference 3 (l.79), `mcpserve` (l.132), §6.1 step 5 (l.1612–1615); `docs/mcp-clients.md`
l.223 and l.390 (Claude allows 240 s per call; the tunnel allows 125 s).

**Scenario:**

1. `call.request` has already been routed when the timer fires. This can happen when the clock jumps forward, when a
   step takes long, or (see M4) when a 15 s HTTPS turn delays the groups.
2. `mcpserve` answers 500 `-32603` and drops the call from its pending table.
3. The write is applied anyway, and its `reply.rows` is ignored.
4. The client or the model retries a non-idempotent tool (`add_person`, `books submit_lines`) and the write happens
   twice.

Unsynced time has its own problem: a timer armed in a step with `time_us` 0 is due at 10 s after 1970 and fires as
soon as the clock syncs.

**Change:**

- **A longer timeout:** about 100 s, under the tunnel's 125 s.
- **An answer that says the outcome is unknown.** On expiry, answer a tool result with `isError` and a fixed text
  saying the outcome is unknown. Do not answer 500.
- **List it.** Add this to the differences clients see.
- **Unsynced steps.** Define timers for steps with `time_us` 0: refuse them, or arm them from the next synced time.

### M4. major: one blocking thread now interleaves with accepted connections

**Where:** D13 (l.62), socket rules (l.579–583: 10 s from accept, 10 s send, 30 s hold), drvloop turn (l.466–468).
Today: `clubd/src/loop.c` and `conn.c` (a connection is accepted only between exchanges, then read and answered
without interruption).

**Scenario:** the socket driver accepts a connection and reads half of the request. The HTTPS driver's turn then
blocks for 15 s. On the next socket turn the 10 s read deadline has passed, and the connection is closed with no
event and no response. Today the same client waits in the kernel backlog and is served. The same happens to
`sock.send` (the 10 s send deadline) while a reply waits behind an exchange.

**Change:**

- **Do not accept during long exchanges.** Accept no new connection while an HTTPS request is queued.
- **Count only the driver's own time.** Read and send deadlines count only time in which the socket driver could
  act, excluding time spent inside another driver's turn.
- **Test:** a hostsim test with a 15 s exchange during a partial read.

### M5. major: every request is stored durably, unauthenticated ones included, several times over

**Where:** §3.1 (l.199), §3.3 and §3.4 copies (l.220, 228, 231), D4 (l.53), Q3 (l.1849); today `app/README.md` l.248
(reads and refusals write nothing).

**What is stored:** `initialize`, `tools/list` and calls without a sign-in are served, so the endpoint is reachable
past the proxy. Every request is stored with a sync: framed, refused (400/413/431) or forged. That is up to 65 KB of
`sock.received`, the body again in `mcp.received`, again in `mcp.call` and again in `call.request`, plus a `RECEIVED`
copy in every system (Q3). A `tools/list` stores its 61 KB body twice (`mcp.answer` and `sock.send`), about 120 KB
per call. Bodies of strangers' requests, with whatever personal data they hold, stay in the file for good.

**Change:**

- **Store less of refused requests.** For a refused frame, a forged token (enforce mode) and requests over a rate
  limit, store a digest (status, lengths, verdict) without bytes.
- **No body for a 403/404/405.** Do not copy the body into `sock.received` when the answer can only be one of these.
- **Store each body once.** Let `http` emit `sock.send` parts that reference `mcp.answer` instead of copying them.
- **Measure.** Put the measured bytes per request kind into the phase 3 measurement.

### M6. major: no connector is classified, and `UNKNOWN` has no handler

**Where:** D14 (l.63: "Club operations keep `attempts_max` 1, so they behave as today"), §3.7 (l.358–361);
architecture §10 ("each effect type declares what the device supports ... 'Neither' requires an unknown-outcome
handler").

**The claim and today:** "Behaves as today" is not true. Today an `icash` ADD in flight at a crash is lost from
memory. The change is still waiting, so the next tick sends it again, and today's behaviour is at least once.
`UNKNOWN` is a new outcome that none of today's sync modules knows. If a ported module treats it as a failure, it
re-sends, which is today's duplicate. If it does nothing, the change hangs forever.

**The connectors:**

- **`d1` deduplicates by key.** `INSERT` uses the reservation id as key, and updates are guarded by `WHERE id = ? AND
  status = ...` (`d1wire_sql.c`).
- **`icash` can be asked, but does not deduplicate.** ADD, GROUP_ADD and GROUP_UPDATE can be checked by listing
  items or groups, but `add-sale-item-group` creates a new group on every call.
- **`viva` and the key fetch only read.**

`Retry-After` up to 86,400 s (l.1659) holds the service's one in-flight slot that long, and every other want gets
`LIMITED`.

**Change:**

- **A table per operation:** its class (dedupes, can be asked, neither, read) and its `UNKNOWN` handler. For icash
  ADD and GROUP_ADD, the handler lists items or groups before any new add.
- **The simulation counts logical effects.** In §8.4 the scripted transport counts per `outcall.want`.
- **Cap `Retry-After`** at 3,600 s, as `keysync` does, or hand it back to the sync module.

### M7. major: `outcall_want_t.arg` is 48 bytes, and every connector's argument is 56

**Where:** l.309 and l.319. Today: `club_net_wanted_t.arg[CLUB_NET_ARG_BYTES]` with `CLUB_NET_ARG_BYTES = 56`
(`kit.h` l.81). Every codec argument is asserted to be exactly that size: `d1wire.h` l.133–142 (`d1_arg_change_t`
has `notes_hash` at offset 40), `icashwire.h` l.196, `vivawire.h` l.126, `keywire.h` l.81.

**Change:** make `arg` 56 bytes, so `outcall_want_t` and `outcall_go_t` grow to 72. The alternative is to state that
every argument struct is redesigned, which port.md does not plan.

### M8. major: the request templates cannot express two of today's credentials

**Where:** `lib/fmt/cred` (l.118: literal, secret, HMAC, percent-encoding); port.md H6 (l.820).

1. **Basic authorization.** viva's classic API and its token call use `Basic base64(id ":" secret)`. The template
   format has no base64 over a run of segments.
2. **The D1 manage token.** It is `base64url(HMAC-SHA256(hex-decode(D1_MANAGE_KEY), uuid)[0..18))`, written as a
   JSON parameter (`d1wire_text.c` l.159–172, `d1wire_push.c` l.77–83). It is a per-booking capability to manage the
   reservation. Neither host.md nor port.md H6 lists it. Two ways out are open, and both are bad. A codec that
   computes it in a pure module needs the secret, which a module cannot have. If someone "fixes" that by passing the
   derived token in the event, every booking's capability ends up in the raw file and the lake.

**Change:**

- **New segment kinds:** base64, base64url, hex-decode of a secret, truncation and JSON-string escaping, composable
  over a run of segments.
- **One test per real credential:** add the D1 manage token to T538's conformance cases, next to `icash_sign`.

### M9. major: secrets are not bound to the hosts they may be sent to

**Where:** D7 (l.56), HTTPS rules (l.700–702), `secrets_get` by name (l.880).

Any `https.request` may name any secret (`D1_TOKEN`, `VIVA_API_KEY`, `ACCESS_AUDIENCE`) in a template, and the
driver fills it in for any host in the same event. Two kinds of mistake would then send a production credential to
another service: a codec bug, or a host built from data such as setting values or a page link in an answer. A
capture rule may also overwrite a configured secret by naming it.

**Change:**

- **Bind each secret to its hosts.** Each entry of the credentials file (or a fixed table in the root) names the
  hosts it may go to; the driver refuses to fill any other with `HTTPS_NO_SECRET`.
- **Keep two namespaces.** Captured secrets live in their own namespace and can never shadow a loaded key.

### M10. major: who checks arguments is decided in two contradicting ways

**Where:** D6 (l.55), §4.9 field semantics (l.1085–1095); port.md Appendix A H2 (l.816: "leaves every argument check
... to the subsystem: raw values ... strings untrimmed") and risk 1 (l.572: "a generic parser cannot reproduce them
all").

`argtab` has four types and one fixed order. Today's 99 tools have dates, times, amounts, choices, lists of records
and checks that span fields (the people `add` rule "a name and email above 68 bytes together" is one). Each tool's
first failing check decides which text the client sees.

**Change:** pick one design.

- **If `argtab` stays,** it needs, before T532, the measured list of argument formats and cross-field checks from
  inventory.md. Its estimate (700 lines) has to grow to match.
- **If the subsystems check,** remove `failed_check` and `out_of_range` from the wire.

### M11. major: some failures leave the client with no answer at all

**Where:** `reply_emit` (l.1169–1177: "returns false and commits nothing"), §5.2 (l.1517, 1523, 1529: `(void)
reply_emit(...)`); runtime.md decision 15 and EVWIRE rule 9 (a refused step is cut back to its input, and no module
may handle `rt.step_refused`).

1. **A view that overflows emits nothing.** A view whose rows pass 65,488 bytes (a long list) emits nothing, and the
   client gets 500 after 10 s. Today a tool caps its text at `APP_TEXT_CAP`.
2. **A refused Front step leaves the connection silent.** When a Front step is refused (over budget, an undeclared
   emit), `sock.received` is stored and nothing else. No 500 is sent, and the socket closes after 30 s with no
   response. Today such a failure answers 500 (`app/src/serve.c` `failed`).

**Change:**

- **`reply_emit` always answers.** On overflow it emits a fixed error row, or today's truncated text.
- **A refused step still gets a reply.** The socket driver (or `http`, through a non-runtime notice the root pushes
  after `evhost_run` reports a refusal) answers `500` for a connection whose step was refused.

### m1. minor: `argtab_tool_wire_t` is 28 bytes, not the 32 the text says

**Where:** l.246–261 and l.280. 2+2+4+1+1+2 + 6×2 + 4 = 28. The field wires that follow then start at offset 28, so
their `int64_t` members are misaligned when read in place, which the sanitizer reports. **Change:** add 4 reserved
bytes and `_Static_assert` both wire sizes.

### m2. minor: the socket buffer is smaller than the largest valid request

**Where:** `SOCK_READ_BYTES = 73,728` (l.485). A valid request can reach 8,192 (head) + 61,440 (body) + 8,192 (chunk
framing, which `httpsrv` allows) = 77,824 bytes. Today `APP_INBOX_CAP = 2 × 8,192 + body` (`app.h` l.25) covers it.
The design also does not say what happens when the buffer fills before a frame. **Change:** make the buffer 77,824
bytes, and when it fills answer 413 (today's rule).

### m3. minor: client-visible differences missing from §1.1

1. **Status order.** The 503 rule now comes before the framing statuses (D21: "before any other rule"). Today a
   malformed request with an unsynced clock gets 400, 413 or 431; it would now get 503.
2. **Long query strings.** A target with a long query now gets 431, because the request line counts against the
   3,584-byte canonical head. Today `route` ignores the query and serves `/mcp?...`.
3. **Large integer ids.** An integer id outside `int64` cannot be held in `id_number`. Today such ids are echoed
   verbatim.
4. **Half-closed connections.** If an end of file after a framed request counts as `PEER_GONE`, a client that
   half-closes gets no answer.
5. **Parallel first calls and timeouts.** The refusals of M2 and the closes of M4.

Also: strip the query string from the canonical request. `route` never reads it, and a user may have put a key in
the URL.

### m4. minor: the caller block mixes checked and unchecked identities

**Where:** l.1265–1268.

1. **An unchecked email beside a checked one.** In enforce mode the block still stores the *unchecked* `email` claim
   of a forged or uncheckable token, in the same field that holds a verified email. Every later consumer must check
   the verdict before trusting it.
2. **A zeroed block reads as a pass.** A zeroed block reads verdict 0 = `TOKENCHECK_OK` and class `PASS`.

**Change:** store the unchecked claim only in log mode, or in a separate field. Add a `NOT_CHECKED` value, and make
`caller_admit` require identity other than `NONE` for `PASS`.

### m5. minor: any subsystem may declare presentation rows, and a refused row is never sent again

**Where:** §3.5 and D19. `endpoints` accepts `SERVER`, `FAMILY`, `ACTION` and `ENDPOINT` rows from any scope. A
second `SERVER` row can change `service_email`, and with it the reserved-email check. `declare` compares only with its
*own* declared-state selector. A row that Front's fold refused (structural check, capacity) therefore counts as
declared and is never re-sent. **Change:** accept those row kinds only from the application's Front table and at
most one `SERVER` row. Fold the declared state from Front's acceptance event, or re-declare when Front's generation
hash differs.

### m6. minor: the access configuration is checked after the log is written and a network call is made

**Where:** §7.1 steps 3–6 (l.1683–1692). Today `APP_E_ACCESS` is decided in `app_open`, before replay, the log and
any exchange. **Change:** run `app_access_problem_text`'s checks right after `secrets_load`, before the core opens.

### m7. minor: tests and fuzz targets that do not prove their claim

1. **Missing fuzz targets.** Two parsers have none, against the wave's rule: the `setting.values` records (`http`)
   and the `keys.fetched` records (the `access` fold, whose output the RSA check trusts).
2. **The socket driver's token check.** The §8.1 socket row lacks "the token never appears in any pushed payload" and
   "the buffer is zero on every close path": timeout without a frame, a refused frame, drain.
3. **The scope of §8.4.** It proves at most one exchange per `call` value, not per logical effect (see B3 and M6).
4. **The exit check skips enforce mode.** It has no key fetch, so it effectively runs in log mode, and the enforce
   path is never exercised end to end. Seed a `keys.fetched` from `accessfx` and run `sample_calls_the_declared_tool`
   in enforce mode too.

### m8. minor: capacities and mappings the design leaves undefined

- **Capacities:** the pending-call table (with up to 65 KB of arguments kept per parked call), the caller directory
  and the endpoint rows. Architecture §4.5 requires a designed answer at the cap.
- **Outcome mappings:** `HTTPS_NO_SECRET`, `HTTPS_BUSY` and `HTTPS_NO_ROOM` map to no `club_net_outcome_t`.
- **Blob streams:** the `part-<stream>` staging names are not qualified by system, so two systems using the same
  sequence number collide.

### m9. minor: calls parked before a restart run after it

**Where:** §6.1, the parked path. A call parked (or routed but not yet run) before a crash is resumed after restart,
and its write runs for a connection that is gone, so a retrying client applies it twice. **Change:** on
`host.started`, `mcpserve` and `mcpcall` drop pending and parked entries from before the start, and `unwrap` refuses
`call.request` events from an earlier start.

### m10. minor: the design files disagree with each other

- **Paths.** The contract path differs (host.md `lib/rt/contract/contract.h`, runtime.md
  `lib/rt/evcontract/evcontract.h`), and so does the sample's (host.md `systems/sample/...`, runtime.md
  `systems/demo_*`).
- **Task ids.** T550–T557 are used by both host.md and port.md.
- **The clock.** port.md R10 expects a per-second clock event, but host.md has only wakes.
- **The handler signature.** §5.2's typed handlers lack `head`.
- **Module size.** `lib/fmt/mcp` is about 1,430 code lines today; with "+300" it sits close to the 2,000 cap.

## Verified against today's code and found preserved

- `tokencheck`'s checks (issuer, audience, `exp` and `nbf` with 60 s skew, kid form and lookup, 86,400 s key age,
  identity) move unchanged (T535), with the same `now_utc` source: wall seconds at the request.
- Enforce and log semantics, `decide` and `admit_by_class`, and all five refusal texts map one to one onto
  `caller_admit` (l.1268–1270).
- Reader identity: the client id is compared at the edge with `ACCESS_READER_CLIENT_ID` and never stored, and the
  reserved email check ignores ASCII case.
- A forged token in enforce mode gets 403 before origin, path and method, for every method. `initialize` and
  `tools/list` are served to every caller except a forged one.
- `NO_KEYS` and `KID_UNKNOWN` trigger a key fetch, as `trigger()` does today. Its one-a-minute limit lives in port.md,
  not here.
- The RSA check never overlaps a TLS connection: one thread, and `httpsx` connects and closes inside one exchange.
- A replay uses the stored verdict and never checks the token again. Recovery runs no handler.
- The token, `Cookie`, `Authorization` and `Cf-Access-*` headers are dropped by the allowlist. Access log lines never
  hold a token, an email or a claim value.
- The HTTPS transport follows no redirect and returns no answer header but `Retry-After`, so no `Set-Cookie` or
  `Location` reaches an event.
- Budgets (0 is 10 s, above 15 s is 15 s), one call per service, `LIMITED` for a second call, and outcome values 0–8
  are kept.
- Today's credentials file format, limits and refusal texts (no value in any text) are kept in `lib/fmt/credfile`.
- The route rules (origin 403, path 404, method 405 with `Allow: POST`) and the framing statuses come from the same
  `route` and `httpsrv` rules; `Connection: close` is kept.
- Clients see no half-built tool table: the root listens only after the core is idle and `mcp.checked` is ok.
- The struct sizes of §3 (except m1), the event caps and the `sock.received` budget add up as stated.

## Not checked

- `inventory.md` (the measured list of argument formats behind M10).
- The real D1, icash and viva error bodies, so whether they echo request secrets.
- Whether any production client sends integer ids outside `int64`.
