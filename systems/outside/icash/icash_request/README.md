# outside.icash request

The request builder of the `icash` subsystem of Outside (T672b; `plan/wave5/port.md` 4.1 and the T672b row; rulings T1,
T3, T4, AE1). It is the old builder of `systems/club` as one pure module: on each `outcall.go` of service 1 it emits the
signed `outcall.request` of the call, or answers the go itself with an `outcall.result`. It also holds the iCash session:
it asks for a login with its own `outcall.want` when a call comes without a session, and keeps the nonce.

| Part | Content |
|---|---|
| module | `icash.request`; descriptor `icash_request_module`; C prefix `icash_request` |
| selector | `icash.session` (`icash_request_session`, 80 bytes), the one member of `icash_request_state` |
| handler | `outcall.go` → `outcall.request`, or `outcall.want` + `outcall.result`, or `outcall.result` (each at most one) |
| folds | `outcall.go`, `outcall.want`, `outcall.done`, `rt.started` |
| reads | `icash.session`, `outside.money` |
| service | 1 (the old adapter numbers do not carry over) |

## The request

Every request is `POST https://v5.icash.bg/clientapi/v1/<method>`, content type `application/x-www-form-urlencoded`,
no authorization header. The body starts with the signed head
`api_key=<ICASH_KEY>&nonce=<nonce>&signature=<HEX_UPPER(HMAC_SHA256(ICASH_SECRET, nonce ICASH_WAREHOUSE ICASH_KEY))>`,
written as a `lib/fmt/cred` template so that no secret is in any event (`no_secret_in_any_event`). Then:

| Operation | Method | Fields after the head | `to_blob` |
|---|---|---|---|
| `LOGIN` (0) | `login` | `WareHouseID`, `UserID`; capture `data.session_id`, `status`, `error_message` | no |
| `ITEMS` | `get-sale-items` | `sort=SaleItemID&order=ASC` unless flag 1, `offset`, `count=100` | yes |
| `COMPLETED` | `operations-list` | `NORMAL`, `Sell,ReturnClient`, `OperationCompleteDateFrom`, page by `OperationCompleteDate` | yes |
| `DELETED` | `operations-list` | `DELETED`, `OperationCreateDateFrom`, page by `OperationID` | yes |
| `OPEN` | `operations-list` | `POS_OPEN`, page by `OperationID` | yes |
| `RECEIPT` | `get-operation` | `OperationID` | no |
| `ADD`, `UPDATE` | `add-sale-item`, `update-sale-item` | the change of `outside.money`, as the old builder | no |
| `GROUPS` | `get-sale-item-groups` | page by `SaleItemGroupID` | yes |
| `GROUP_ADD`, `GROUP_UPDATE` | `add-sale-item-group` | the category push of `outside.money`, as the old builder | no |

Every call but the login carries `&ses=<PERCENT(TAKEN data.session_id)>`. Dates are local time (UTC+2 with the EU
summer rule) as `YYYY-MM-DD HH:MM:SS`; a `from_utc` of 0 means `now_utc` minus 7 days (`COMPLETED`) or 1 day
(`DELETED`). The budget is capped at 15 s; `starts` is copied from the go.

A go is answered with one `outcall.result` `REFUSED` (`exchanged` 0, everything else zero, nothing sent) when its
service is not 1, its operation is above 10, its `now_utc` is not positive, a reserved byte of its argument is not
zero, a date is outside `0 < utc < 7258032000`, the nonce cannot advance, the body does not fit, a read is absent or
the scratch is short, or the change or category is not one to send (not `WAITING`, another rev, a local group, the
wrong kind or `pos_id` for the operation, not pushable). Only when the engine refuses the reservation of an output
does a go end with nothing emitted.

## The session (design choice)

The design does not say who logs in. Here the request module does it, so that the sync module stays unchanged:

- A go of `LOGIN` builds the login request. Its done (matched by call number) opens the session when it is `OK` with
  answer `LOGGED_IN`; any other login done closes it.
- A go of another operation with an open session builds the call. Without a session and with no stored failure, the
  module emits `outcall.want` of `LOGIN` (next login call number, 10 s, one attempt, the go's `now_utc`) and answers the
  go with `outcall.result` `REFUSED`, `exchanged` 0, answer `SESSION_LOST` with the flag `LOGIN_ASKED`; the sync module
  tries again at once and does not count it as a relogin (a login that fails is not one in the old builder either).
- A failed login done with an outcome from 0 to 8 is stored with the time of its want, and reported once, as the
  result of the next go without a session: its outcome (`OK` or above 10 becomes `BAD_ANSWER`), http status (above 599 becomes 0) and `done_arg`.
  `UNKNOWN` and `LOST` are not stored, so the next go asks again.
- A go that finds a stored failure whose login was wanted 60 s or more before (`ICASH_REQUEST_STEP_S`, the sync
  module's shortest retry) and no login open belongs to a later step: it wants a login as well and is answered with the
  stored failure. So every step of the sync module's retries logs in, as the old builder did; the failure alone is
  reported only between steps.
- A call done with answer `SESSION_LOST`, or outcome `NOT_CONFIGURED`, closes the session.
- The nonce is `max(last + 1, now_utc)`, advanced by the fold of every go that builds (a refused build or a refused
  step uses one too). Answer `BAD_SIGNATURE` adds 3,600 s (saturating). `rt.started` closes the session and clears the
  stored failure.

## Changes from the old builder

`ICASH_RECEIPTS_FROM` is gone (`from_utc` 0 means 7 days back); the configuration and map checks are gone (the secrets
are the host's); the login is its own call, and the call that needed it is answered `SESSION_LOST`; a login failure is
reported on the next go, and a step of the retries still logs in (F1 of T677a); reserved bytes must be zero; dates
are bounded to 1970–2199; `NOT_CONFIGURED` ends the session.


| Old case (`icashwire`) | Here |
|---|---|
| `login_replaces_the_wanted_op_while_no_session_is_open` | `a_go_without_a_session_asks_for_a_login`, `a_login_go_sends_the_login` |
| `an_open_state_without_a_session_value_logs_in` | none: the session value is the driver's (`TAKEN data.session_id`) |
| `completed_from_zero_uses_local_midnight_of_the_key` | none: `ICASH_RECEIPTS_FROM` is gone |
| `no_secret_reaches_the_session` | `no_secret_in_any_event` |
| `without_a_catalog_slice_a_group_write_is_refused` | `without_a_waiting_category_a_group_write_is_refused` |
| `null_arguments_are_refused`, `a_request_that_does_not_fit_the_scratch_is_refused` | `a_missing_read_or_a_short_scratch_is_refused` |
| `each_missing_required_key_is_refused`, `invalid_credentials_are_refused`, the map and tip cases | none: the secrets are the host's and the builder holds no configuration |
| `signature_*` | the signature is the driver's template; `fx_head` holds the old vector and every build test checks it |
| `local_text_*` | `local_text_writes_wall_time_in_winter_and_summer`, `local_text_refuses_no_room_and_a_time_outside_the_calendar` |
| the other build and group build cases | kept under their names |

## Files

`src/icash_request_plan.c` (checks of a go, plan, nonce), `_fold.c` (the session), `_on.c` (the handler), `_form.c`
(form fields), `_push.c` (changes and categories), `_wire.c` (methods, templates, the fixed part), `_text.c` (local
time), `_glue.c` (the descriptor). Tests: `build`, `groups`, `refuse`, `session`, `conversation`, `module`, `stored`,
`trap`, `text`; the fuzz `icash_request_fuzz` compares the module with a model of its own (`tests/icash_request_model*.c`), on a
direct path for most inputs and through the kit for one in sixteen. It folds up to 7 `outside.money` facts (optionally
after a listed group with a waiting update, to which the go's argument may be tied), a raw session and up to 12 stored
records with extreme fields, then one go, and checks every output and the session after each fold.
